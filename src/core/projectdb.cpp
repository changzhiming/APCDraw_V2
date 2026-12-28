#include "projectdb.h"
#include <QDateTime>
#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

static const char *const kinds[] = {"page", "device", "tag", "alarm", "user"};

ProjectDb::ProjectDb() : m_connection(QUuid::createUuid().toString()) {}

ProjectDb::~ProjectDb()
{
    close();
}

bool ProjectDb::connect(const QString &path)
{
    close();
    m_db = QSqlDatabase::addDatabase("QSQLITE", m_connection);
    m_db.setDatabaseName(QFileInfo(path).absoluteFilePath());
    //编辑器和运行程序可能同时打开同一工程
    m_db.setConnectOptions("QSQLITE_BUSY_TIMEOUT=5000");
    return m_db.open();
}

bool ProjectDb::open(const QString &path)
{
    if (!QFileInfo(path).isFile() || !connect(path) || meta("format") != "apcdraw" || !prepare()) {
        close();
        return false;
    }
    return true;
}

bool ProjectDb::create(const QString &path)
{
    close();
    for (const char *suffix : {"", "-wal", "-shm"}) {
        const QString file = path + suffix;
        if (QFile::exists(file) && !QFile::remove(file))
            return false;
    }
    if (path.isEmpty() || !connect(path) || !prepare()) {
        close();
        return false;
    }
    QSqlQuery query(m_db);
    return query.exec("INSERT OR REPLACE INTO meta VALUES('format', 'apcdraw')");
}

bool ProjectDb::prepare()
{
    QSqlQuery query(m_db);
    query.exec("PRAGMA journal_mode=WAL");
    query.exec("PRAGMA synchronous=NORMAL");
    const char *const schema[] = {
        "CREATE TABLE IF NOT EXISTS meta(key TEXT PRIMARY KEY, value TEXT)",
        "CREATE TABLE IF NOT EXISTS item(kind TEXT, name TEXT, seq INTEGER, data TEXT, PRIMARY KEY(kind, name))",
        "CREATE TABLE IF NOT EXISTS asset(name TEXT PRIMARY KEY, data BLOB)",
        "CREATE TABLE IF NOT EXISTS snapshot(id INTEGER PRIMARY KEY AUTOINCREMENT, time INTEGER, data TEXT)",
        "CREATE TABLE IF NOT EXISTS history(tag TEXT, time INTEGER, value REAL)",
        "CREATE INDEX IF NOT EXISTS history_tag_time ON history(tag, time)",
        "CREATE TABLE IF NOT EXISTS log(time INTEGER, category TEXT, user TEXT, text TEXT)"};
    for (const char *statement : schema) {
        if (!query.exec(statement)) {
            qWarning() << "工程文件初始化失败:" << query.lastError().text();
            return false;
        }
    }
    return true;
}

void ProjectDb::close()
{
    if (!m_db.isValid())
        return;
    m_db.close();
    m_db = QSqlDatabase();
    QSqlDatabase::removeDatabase(m_connection);
}

QVector<ProjectDb::Row> ProjectDb::read(const QString &kind) const
{
    QVector<Row> rows;
    QSqlQuery query(m_db);
    query.prepare("SELECT name, data FROM item WHERE kind=? ORDER BY seq");
    query.addBindValue(kind);
    query.exec();
    while (query.next())
        rows.append({query.value(0).toString(), query.value(1).toString()});
    return rows;
}

bool ProjectDb::write(const QString &kind, const QVector<Row> &rows)
{
    if (!isOpen() || !m_db.transaction())
        return false;
    QSqlQuery query(m_db);
    query.prepare("DELETE FROM item WHERE kind=?");
    query.addBindValue(kind);
    bool ok = query.exec();
    query.prepare("INSERT INTO item VALUES(?, ?, ?, ?)");
    for (int i = 0; ok && i < rows.size(); ++i) {
        query.addBindValue(kind);
        query.addBindValue(rows[i].name);
        query.addBindValue(i);
        query.addBindValue(rows[i].data);
        ok = query.exec();
    }
    query.finish();
    if (ok && m_db.commit())
        return true;
    qWarning() << "工程文件写入失败:" << kind << query.lastError().text();
    m_db.rollback();
    return false;
}

QString ProjectDb::meta(const QString &key) const
{
    QSqlQuery query(m_db);
    query.prepare("SELECT value FROM meta WHERE key=?");
    query.addBindValue(key);
    return query.exec() && query.next() ? query.value(0).toString() : QString();
}

QByteArray ProjectDb::asset(const QString &name) const
{
    QSqlQuery query(m_db);
    query.prepare("SELECT data FROM asset WHERE name=?");
    query.addBindValue(name);
    return query.exec() && query.next() ? query.value(0).toByteArray() : QByteArray();
}

bool ProjectDb::putAsset(const QString &name, const QByteArray &data)
{
    QSqlQuery query(m_db);
    query.prepare("INSERT OR IGNORE INTO asset VALUES(?, ?)");
    query.addBindValue(name);
    query.addBindValue(data);
    return query.exec();
}

bool ProjectDb::snapshot()
{
    if (!isOpen())
        return false;
    QJsonObject all;
    for (const char *kind : kinds) {
        QJsonArray rows;
        for (const Row &row : read(kind))
            rows.append(QJsonArray{row.name, row.data});
        all.insert(kind, rows);
    }
    const QString data = QJsonDocument(all).toJson(QJsonDocument::Compact);

    QSqlQuery query(m_db);
    //内容没有变化时不重复保存
    if (query.exec("SELECT data FROM snapshot ORDER BY id DESC LIMIT 1") && query.next()
            && query.value(0).toString() == data)
        return true;
    query.prepare("INSERT INTO snapshot(time, data) VALUES(?, ?)");
    query.addBindValue(QDateTime::currentMSecsSinceEpoch());
    query.addBindValue(data);
    if (!query.exec())
        return false;
    return query.exec("DELETE FROM snapshot WHERE id NOT IN (SELECT id FROM snapshot ORDER BY id DESC LIMIT 50)");
}

QVariantList ProjectDb::snapshots() const
{
    QVariantList result;
    QSqlQuery query(m_db);
    query.exec("SELECT id, time FROM snapshot ORDER BY id DESC");
    while (query.next()) {
        result.append(QVariantMap{
            {"id", query.value(0)},
            {"time", QDateTime::fromMSecsSinceEpoch(query.value(1).toLongLong()).toString("yyyy-MM-dd hh:mm:ss")}});
    }
    return result;
}

bool ProjectDb::restore(qint64 id)
{
    QString data;
    {
        QSqlQuery query(m_db);
        query.prepare("SELECT data FROM snapshot WHERE id=?");
        query.addBindValue(id);
        if (!query.exec() || !query.next())
            return false;
        data = query.value(0).toString();
    }
    snapshot();     //恢复前保留当前版本
    const QJsonObject all = QJsonDocument::fromJson(data.toUtf8()).object();
    for (const char *kind : kinds) {
        QVector<Row> rows;
        for (const QJsonValue &value : all.value(kind).toArray())
            rows.append({value.toArray().at(0).toString(), value.toArray().at(1).toString()});
        if (!write(kind, rows))
            return false;
    }
    return true;
}

bool ProjectDb::copyTo(const QString &path) const
{
    ProjectDb target;
    if (!isOpen() || !target.create(path))
        return false;
    for (const char *kind : kinds) {
        if (!target.write(kind, read(kind)))
            return false;
    }
    //逐表复制其余内容
    for (const QString &table : {QString("meta"), QString("asset"), QString("snapshot")}) {
        QSqlQuery from(m_db);
        if (!from.exec("SELECT * FROM " + table))
            return false;
        while (from.next()) {
            QSqlQuery to(target.m_db);
            const int columns = table == "snapshot" ? 3 : 2;
            to.prepare(QString("INSERT OR REPLACE INTO %1 VALUES(%2)").arg(table, columns == 3 ? "?, ?, ?" : "?, ?"));
            for (int i = 0; i < columns; ++i)
                to.addBindValue(from.value(i));
            if (!to.exec())
                return false;
        }
    }
    return true;
}
