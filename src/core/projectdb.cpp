#include "projectdb.h"
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include "history.h"

static const int formatVersion = 3;
static const char *const kinds[] = {"page", "device", "tag", "alarm", "task", "user", "image"};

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

QString ProjectDb::historyPath(const QString &project)
{
    const QFileInfo info(project);
    return info.absoluteDir().filePath(info.completeBaseName() + ".history.db");
}

bool ProjectDb::open(const QString &path)
{
    m_error.clear();
    if (!QFileInfo(path).isFile())
        m_error = "文件不存在";
    else if (!connect(path) || meta("format") != "apcdraw")
        m_error = "不是 apc 工程文件";
    else if (meta("version").toInt() > formatVersion)
        m_error = "工程由更新版本的软件保存, 请升级软件后再打开";
    else if (!prepare() || !upgrade())
        m_error = "工程文件无法写入或已损坏";
    if (m_error.isEmpty())
        return true;
    close();
    return false;
}

bool ProjectDb::create(const QString &path)
{
    close();
    if (path.isEmpty())
        return false;
    //同名旧工程的历史数据不能混进新工程
    const QString history = historyPath(path);
    const QString kept = history + "." + QDateTime::currentDateTime().toString("yyyyMMdd-hhmmss");
    for (const char *suffix : {"", "-wal", "-shm"}) {
        if (QFile::exists(path + suffix) && !QFile::remove(path + suffix))
            return false;
        if (QFile::exists(history + suffix) && !QFile::rename(history + suffix, kept + suffix))
            return false;
    }
    if (!connect(path) || !prepare()) {
        close();
        return false;
    }
    QSqlQuery query(m_db);
    return query.exec("INSERT OR REPLACE INTO meta VALUES('format', 'apcdraw')")
        && query.exec(QString("INSERT OR REPLACE INTO meta VALUES('version', '%1')").arg(formatVersion));
}

//按版本逐级升级. 修改格式时把 formatVersion 加一, 并在这里补上对应的步骤
bool ProjectDb::upgrade()
{
    const int version = qMax(1, meta("version").toInt());
    if (version == formatVersion)
        return true;
    QSqlQuery query(m_db);
    auto run = [&query](const QString &statement) {
        if (query.exec(statement))
            return true;
        qWarning() << "工程升级失败:" << query.lastError().text() << statement;
        return false;
    };

    if (version < 2) {
        //历史数据和日志移到单独的文件. 先完整复制再删除, 中途断电可以重来
        query.exec("SELECT count(*) FROM sqlite_master WHERE type='table' AND name IN ('history', 'log')");
        const bool hasHistory = query.next() && query.value(0).toInt() == 2;
        query.finish();
        if (hasHistory) {
            QString target = historyPath(path());
            if (!run("ATTACH '" + target.replace("'", "''") + "' AS target"))
                return false;
            bool ok = m_db.transaction();
            for (const QString &statement : History::schema("target"))
                ok = ok && run(statement);
            for (const char *table : {"history", "log"}) {
                ok = ok && run(QString("INSERT INTO target.%1 SELECT * FROM main.%1 "
                                       "WHERE NOT EXISTS (SELECT 1 FROM target.%1)").arg(table));
            }
            ok = ok && m_db.commit();
            if (!ok)
                m_db.rollback();
            query.finish();
            if (!run("DETACH target") || !ok)
                return false;
        }
    }

    if (!m_db.transaction())
        return false;
    bool ok = true;
    if (version < 2) {
        ok = run("DROP TABLE IF EXISTS history") && run("DROP TABLE IF EXISTS log");
        //早期拼写错误的字段名. 历史版本里的 JSON 多一层转义
        const char *const names[][2] = {
            {"windowWith", "windowWidth"}, {"windowheight", "windowHeight"}, {"levealJS", "leaveJS"},
            {"childsTimerInteral", "controlInterval"}, {"timerInteral", "timerInterval"}, {"runjs", "runJS"},
            {"pressjs", "pressJS"}, {"returnjs", "returnJS"}, {"fontsize", "fontSize"},
            {"fontbold", "fontBold"}, {"fontfamily", "fontFamily"}};
        for (const auto &name : names) {
            ok = ok && run(QString("UPDATE item SET data=replace(data, '\"%1\":', '\"%2\":') WHERE kind='page'")
                           .arg(name[0], name[1]))
                    && run(QString("UPDATE snapshot SET data=replace(data, '\\\"%1\\\":', '\\\"%2\\\":')")
                           .arg(name[0], name[1]));
        }
    }
    ok = ok && run(QString("INSERT OR REPLACE INTO meta VALUES('version', '%1')").arg(formatVersion));
    query.finish();
    if (!ok || !m_db.commit()) {
        m_db.rollback();
        return false;
    }
    query.exec("VACUUM");
    return true;
}

bool ProjectDb::prepare()
{
    QSqlQuery query(m_db);
    query.exec("PRAGMA journal_mode=WAL");
    query.exec("PRAGMA synchronous=NORMAL");
    query.exec("PRAGMA cache_size=-16000");
    query.exec("PRAGMA temp_store=MEMORY");
    const char *const schema[] = {
        "CREATE TABLE IF NOT EXISTS meta(key TEXT PRIMARY KEY, value TEXT)",
        "CREATE TABLE IF NOT EXISTS item(kind TEXT, name TEXT, seq INTEGER, data TEXT, PRIMARY KEY(kind, name))",
        "CREATE TABLE IF NOT EXISTS asset(name TEXT PRIMARY KEY, data BLOB)",
        "CREATE TABLE IF NOT EXISTS snapshot(id INTEGER PRIMARY KEY AUTOINCREMENT, time INTEGER, data TEXT)"};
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

//早期的任务只有一个条件和三个写入变量, 转成条件列表和写入列表
static QString upgradeTask(const QString &data)
{
    QJsonObject task = QJsonDocument::fromJson(data.toUtf8()).object();
    if (task.contains("actions") || !task.contains("tag"))
        return data;
    const QString tag = task.take("tag").toString();
    const auto take = [&](const QString &key) {
        return task.take(key).toVariant().toString().replace("{值}", "{" + tag + "}");
    };
    const auto json = [](const QJsonArray &list) {
        return QString::fromUtf8(QJsonDocument(list).toJson(QJsonDocument::Compact));
    };
    const QString compare = take("compare");
    const QJsonArray conditions{QJsonObject{{"tag", tag}, {"compare", compare.isEmpty() ? QString("大于") : compare}, {"value", take("limit")}}};
    QJsonArray actions;
    for (const QString index : {"1", "2", "3"}) {
        const QJsonObject action{{"tag", task.take("tag" + index).toString()}, {"on", take("value" + index)}, {"off", take("restore" + index)}};
        if (!action["tag"].toString().isEmpty())
            actions.append(action);
    }
    task["extra"] = take("extra");
    task["conditions"] = json(conditions);
    task["actions"] = json(actions);
    return QString::fromUtf8(QJsonDocument(task).toJson(QJsonDocument::Compact));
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
    if (kind == "task") {
        for (Row &row : rows)
            row.data = upgradeTask(row.data);
    }
    return rows;
}

bool ProjectDb::write(const QHash<QString, QVector<Row>> &all)
{
    if (!isOpen() || !m_db.transaction())
        return false;
    QSqlQuery query(m_db);
    bool ok = true;
    for (auto it = all.cbegin(); ok && it != all.cend(); ++it) {
        const QVector<Row> &rows = it.value();
        query.prepare("DELETE FROM item WHERE kind=?");
        query.addBindValue(it.key());
        ok = query.exec();
        query.prepare("INSERT INTO item VALUES(?, ?, ?, ?)");
        for (int i = 0; ok && i < rows.size(); ++i) {
            query.addBindValue(it.key());
            query.addBindValue(rows[i].name);
            query.addBindValue(i);
            query.addBindValue(rows[i].data);
            ok = query.exec();
        }
    }
    const QString error = query.lastError().text();
    query.finish();
    if (ok && m_db.commit())
        return true;
    qWarning() << "工程文件写入失败:" << error << m_db.lastError().text();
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
    QHash<QString, QVector<Row>> restored;
    for (const char *kind : kinds) {
        if (!all.contains(kind))
            continue;       //早期的历史版本没有这一类, 保持现状
        QVector<Row> rows;
        for (const QJsonValue &value : all.value(kind).toArray())
            rows.append({value.toArray().at(0).toString(), value.toArray().at(1).toString()});
        restored.insert(kind, rows);
    }
    return write(restored);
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
    //逐表复制其余内容 (单事务 + 预编译语句)
    if (!target.m_db.transaction())
        return false;
    bool ok = true;
    for (const QString &table : {QStringLiteral("meta"), QStringLiteral("asset"), QStringLiteral("snapshot")}) {
        QSqlQuery from(m_db);
        from.setForwardOnly(true);
        if (!from.exec("SELECT * FROM " + table)) {
            ok = false;
            break;
        }
        QSqlQuery to(target.m_db);
        const int columns = table == QLatin1String("snapshot") ? 3 : 2;
        to.prepare(QString("INSERT OR REPLACE INTO %1 VALUES(%2)").arg(table, columns == 3 ? "?, ?, ?" : "?, ?"));
        while (ok && from.next()) {
            for (int i = 0; i < columns; ++i)
                to.addBindValue(from.value(i));
            ok = to.exec();
        }
        if (!ok)
            break;
    }
    if (ok && target.m_db.commit())
        return true;
    target.m_db.rollback();
    return false;
}
