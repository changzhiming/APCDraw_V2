#include "history.h"
#include <QDateTime>
#include <QDebug>
#include <QSqlError>
#include <QSqlQuery>
#include "projectdb.h"

void History::add(const QString &tag, qint64 time, double value)
{
    m_pending.append({tag, time, value});
}

void History::log(const QString &category, const QString &user, const QString &text)
{
    m_entries.append({QDateTime::currentMSecsSinceEpoch(), category, user, text});
}

void History::flush()
{
    if ((m_pending.isEmpty() && m_entries.isEmpty()) || !m_project.isOpen())
        return;
    QSqlDatabase db = m_project.database();
    bool ok = db.transaction();
    QSqlQuery query(db);
    query.prepare("INSERT INTO history VALUES(?, ?, ?)");
    for (int i = 0; ok && i < m_pending.size(); ++i) {
        query.addBindValue(m_pending[i].tag);
        query.addBindValue(m_pending[i].time);
        query.addBindValue(m_pending[i].value);
        ok = query.exec();
    }
    query.prepare("INSERT INTO log VALUES(?, ?, ?, ?)");
    for (int i = 0; ok && i < m_entries.size(); ++i) {
        query.addBindValue(m_entries[i].time);
        query.addBindValue(m_entries[i].category);
        query.addBindValue(m_entries[i].user);
        query.addBindValue(m_entries[i].text);
        ok = query.exec();
    }
    query.finish();
    if (ok && db.commit()) {
        m_pending.clear();
        m_entries.clear();
        return;
    }
    //留在内存里下次重试; 磁盘长期不可写时丢弃, 防止内存耗尽
    qWarning() << "历史数据写入失败:" << db.lastError().text() << query.lastError().text();
    db.rollback();
    if (m_pending.size() > 1000000)
        m_pending.clear();
    if (m_entries.size() > 10000)
        m_entries.clear();
}

void History::cleanup(int keepDays)
{
    if (keepDays <= 0 || !m_project.isOpen())
        return;
    const qint64 limit = QDateTime::currentDateTime().addDays(-keepDays).toMSecsSinceEpoch();
    QSqlQuery query(m_project.database());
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
    if (!m_project.isOpen() || to <= from)
        return points;

    const qint64 bucket = qMax<qint64>(1, (to - from) / qMax(1, maxPoints / 2));
    QSqlQuery query(m_project.database());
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
        const double value = query.value(1).toDouble();
        if (query.value(1).isNull()) {
            emitBucket();
            current = -1;
            points.append(QVariant(QVariantList{time, QVariant()}));
            continue;
        }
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
    QSqlQuery query(m_project.database());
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
