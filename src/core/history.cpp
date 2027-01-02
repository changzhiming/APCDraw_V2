#include "history.h"
#include <QDateTime>
#include <QDebug>
#include <QFile>
#include <QMutexLocker>
#include <QSqlError>
#include <QSqlQuery>
#include <QTextStream>
#include <QUuid>

History::History(const QString &path) : m_path(path), m_connection(QUuid::createUuid().toString()) {}

History::~History()
{
    close();
}

QStringList History::schema(const QString &database)
{
    return {QString("CREATE TABLE IF NOT EXISTS %1.history(tag TEXT, time INTEGER, value REAL)").arg(database),
            QString("CREATE INDEX IF NOT EXISTS %1.history_tag_time ON history(tag, time)").arg(database),
            QString("CREATE TABLE IF NOT EXISTS %1.log(time INTEGER, category TEXT, user TEXT, text TEXT)").arg(database),
            QString("CREATE TABLE IF NOT EXISTS %1.retain(tag TEXT PRIMARY KEY, value REAL)").arg(database)};
}

void History::close()
{
    if (!m_db.isValid())
        return;
    m_db.close();
    m_db = QSqlDatabase();
    QSqlDatabase::removeDatabase(m_connection);
}

bool History::open()
{
    for (int attempt = 0; attempt < 2; ++attempt) {
        close();
        m_db = QSqlDatabase::addDatabase("QSQLITE", m_connection);
        m_db.setDatabaseName(m_path);
        m_db.setConnectOptions("QSQLITE_BUSY_TIMEOUT=5000");
        QSqlError error;
        if (m_db.open()) {
            QSqlQuery query(m_db);
            query.exec("PRAGMA journal_mode=WAL");
            query.exec("PRAGMA synchronous=NORMAL");
            query.exec("PRAGMA cache_size=-16000");
            query.exec("PRAGMA temp_store=MEMORY");
            bool ok = true;
            for (const QString &statement : schema())
                ok = ok && query.exec(statement);
            if (ok)
                return true;
            error = query.lastError();
        } else {
            error = m_db.lastError();
        }
        qWarning() << "历史数据库打开失败:" << m_path << error.text();
        close();
        //SQLITE_CORRUPT, SQLITE_NOTADB
        if (error.nativeErrorCode() != "11" && error.nativeErrorCode() != "26")
            break;
        QFile::rename(m_path, m_path + ".broken-" + QDateTime::currentDateTime().toString("yyyyMMdd-hhmmss"));
        QFile::remove(m_path + "-wal");
        QFile::remove(m_path + "-shm");
    }
    return false;
}

void History::add(const QString &tag, qint64 time, double value)
{
    QMutexLocker lock(&m_mutex);
    m_samples.append({tag, time, value});
}

void History::log(const QString &category, const QString &user, const QString &text)
{
    QMutexLocker lock(&m_mutex);
    m_entries.append({QDateTime::currentMSecsSinceEpoch(), category, user, text});
}

void History::retain(const QString &tag, double value)
{
    QMutexLocker lock(&m_mutex);
    m_retain.insert(tag, value);
}

QHash<QString, double> History::retained()
{
    flush();
    QHash<QString, double> result;
    QSqlQuery query(m_db);
    query.exec("SELECT tag, value FROM retain");
    while (query.next())
        result.insert(query.value(0).toString(), query.value(1).toDouble());
    return result;
}

bool History::flush()
{
    QVector<Sample> samples;
    QVector<Entry> entries;
    QHash<QString, double> retain;
    {
        QMutexLocker lock(&m_mutex);
        samples.swap(m_samples);
        entries.swap(m_entries);
        retain.swap(m_retain);
    }
    if (samples.isEmpty() && entries.isEmpty() && retain.isEmpty())
        return m_db.isOpen() || open();

    bool ok = (m_db.isOpen() || open()) && m_db.transaction();
    if (ok) {
        QSqlQuery query(m_db);
        query.prepare("INSERT INTO history VALUES(?, ?, ?)");
        for (int i = 0; ok && i < samples.size(); ++i) {
            query.addBindValue(samples[i].tag);
            query.addBindValue(samples[i].time);
            query.addBindValue(samples[i].value);
            ok = query.exec();
        }
        query.prepare("INSERT INTO log VALUES(?, ?, ?, ?)");
        for (int i = 0; ok && i < entries.size(); ++i) {
            query.addBindValue(entries[i].time);
            query.addBindValue(entries[i].category);
            query.addBindValue(entries[i].user);
            query.addBindValue(entries[i].text);
            ok = query.exec();
        }
        query.prepare("INSERT OR REPLACE INTO retain VALUES(?, ?)");
        for (auto it = retain.cbegin(); ok && it != retain.cend(); ++it) {
            query.addBindValue(it.key());
            query.addBindValue(it.value());
            ok = query.exec();
        }
        if (!ok)
            qWarning() << "历史数据写入失败:" << query.lastError().text();
        query.finish();
        ok = ok && m_db.commit();
        if (!ok)
            m_db.rollback();
    }
    if (ok)
        return true;

    //放回缓冲下次重试; 磁盘长期不可写时丢弃, 防止内存耗尽
    QMutexLocker lock(&m_mutex);
    if (samples.size() < 1000000)
        m_samples = samples + m_samples;
    if (entries.size() < 10000)
        m_entries = entries + m_entries;
    for (auto it = retain.cbegin(); it != retain.cend(); ++it) {
        if (!m_retain.contains(it.key()))       //期间写入的新值优先
            m_retain.insert(it.key(), it.value());
    }
    return false;
}

void History::cleanup(int keepDays)
{
    if (keepDays <= 0 || !m_db.isOpen())
        return;
    const qint64 limit = QDateTime::currentDateTime().addDays(-keepDays).toMSecsSinceEpoch();
    QSqlQuery query(m_db);
    for (const char *table : {"history", "log"}) {
        //rowid 按写入顺序递增, 最前面的就是最旧的
        if (!query.exec(QString("SELECT time FROM %1 ORDER BY rowid LIMIT 1").arg(table)) || !query.next()
                || query.value(0).toLongLong() >= limit)
            continue;
        query.finish();
        query.prepare(QString("DELETE FROM %1 WHERE time < ? AND rowid IN "
                              "(SELECT rowid FROM %1 ORDER BY rowid LIMIT 5000)").arg(table));
        query.addBindValue(limit);
        query.exec();
    }
}

QVariantList History::query(const QString &tag, qint64 from, qint64 to, int maxPoints, bool previous)
{
    flush();
    QVariantList points;
    if (!m_db.isOpen() || to <= from)
        return points;
    points.reserve(qMin(maxPoints + 2, 4096));

    const qint64 bucket = qMax<qint64>(1, (to - from) / qMax(1, maxPoints / 2));
    QSqlQuery query(m_db);
    query.setForwardOnly(true);
    if (previous) {
        query.prepare("SELECT value FROM history WHERE tag=? AND time<? ORDER BY time DESC LIMIT 1");
        query.addBindValue(tag);
        query.addBindValue(from);
        if (query.exec() && query.next() && !query.value(0).isNull())
            points.append(QVariant(QVariantList{from, query.value(0).toDouble()}));
    }
    query.prepare("SELECT time, value FROM history WHERE tag=? AND time BETWEEN ? AND ? ORDER BY time");
    query.addBindValue(tag);
    query.addBindValue(from);
    query.addBindValue(to);
    query.exec();

    qint64 current = -1, minTime = 0, maxTime = 0;
    double min = 0, max = 0;
    auto emitBucket = [&]() {
        if (current < 0)
            return;
        const QVariant low = QVariant(QVariantList{minTime, min});
        const QVariant high = QVariant(QVariantList{maxTime, max});
        if (minTime == maxTime)
            points.append(low);
        else if (minTime < maxTime)
            points << low << high;
        else
            points << high << low;
    };
    while (query.next()) {
        const qint64 time = query.value(0).toLongLong();
        const QVariant raw = query.value(1);
        if (raw.isNull()) {
            emitBucket();
            current = -1;
            points.append(QVariant(QVariantList{time, QVariant()}));
            continue;
        }
        const double value = raw.toDouble();
        const qint64 index = (time - from) / bucket;
        if (index != current) {
            emitBucket();
            current = index;
            min = max = value;
            minTime = maxTime = time;
        } else if (value < min) {
            min = value;
            minTime = time;
        } else if (value > max) {
            max = value;
            maxTime = time;
        }
    }
    emitBucket();
    return points;
}

QVariantList History::logs(const QString &category, int limit)
{
    flush();
    QVariantList result;
    QSqlQuery query(m_db);
    query.prepare("SELECT time, category, user, text FROM log WHERE (?='' OR category=?) ORDER BY time DESC LIMIT ?");
    query.addBindValue(category.isNull() ? QString("") : category);
    query.addBindValue(category.isNull() ? QString("") : category);
    query.addBindValue(limit);
    query.exec();
    while (query.next()) {
        result.append(QVariantMap{
            {"time", QDateTime::fromMSecsSinceEpoch(query.value(0).toLongLong()).toString("yyyy-MM-dd hh:mm:ss")},
            {"category", query.value(1)},
            {"user", query.value(2)},
            {"text", query.value(3)}});
    }
    return result;
}

bool History::exportCsv(const QStringList &tags, qint64 from, qint64 to, const QString &path)
{
    flush();
    QFile file(path);
    if (!m_db.isOpen() || !file.open(QIODevice::WriteOnly))
        return false;
    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);
    out.setGenerateByteOrderMark(true);
    out << "时间,变量,值\n";
    for (const QString &tag : tags) {
        //原始数据, 不做抽稀; 空值表示中断, 不导出
        QSqlQuery query(m_db);
        query.setForwardOnly(true);
        query.prepare("SELECT time, value FROM history WHERE tag=? AND time BETWEEN ? AND ? AND value IS NOT NULL ORDER BY time");
        query.addBindValue(tag);
        query.addBindValue(from);
        query.addBindValue(to);
        if (!query.exec())
            return false;
        while (query.next()) {
            out << QDateTime::fromMSecsSinceEpoch(query.value(0).toLongLong()).toString("yyyy-MM-dd hh:mm:ss.zzz")
                << ",\"" << QString(tag).replace('"', "\"\"") << "\"," << query.value(1).toDouble() << "\n";
        }
    }
    out.flush();
    return file.error() == QFile::NoError;
}
