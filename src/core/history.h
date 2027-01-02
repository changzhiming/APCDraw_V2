#ifndef HISTORY_H
#define HISTORY_H

#include <QHash>
#include <QMutex>
#include <QSqlDatabase>
#include <QVariantList>
#include <QVector>

//历史数据与日志, 保存在工程旁边的 <工程名>.history.db
//add 和 log 只写内存, 可在任意线程调用; 其余函数都在存储线程调用
class History
{
public:
    explicit History(const QString &path);
    ~History();

    void add(const QString &tag, qint64 time, double value);
    void log(const QString &category, const QString &user, const QString &text);
    void retain(const QString &tag, double value);  //退出后保留的变量值, 同样先写内存
    QHash<QString, double> retained();

    bool open();    //文件损坏时改名保留并新建
    bool flush();   //失败时数据留在内存, 下次重试
    //每次只删一小批最旧的记录, 需要周期调用
    void cleanup(int keepDays);

    //返回 [[毫秒时间, 值], ...], 点数过多时按时间分段保留最小值和最大值
    //值为无效 QVariant 表示数据中断; previous: 带上起点之前的最后一个值
    QVariantList query(const QString &tag, qint64 from, qint64 to, int maxPoints, bool previous = false);
    QVariantList logs(const QString &category, int limit);
    bool exportCsv(const QStringList &tags, qint64 from, qint64 to, const QString &file);

    //建表语句, 旧工程迁移时也用到
    static QStringList schema(const QString &database = "main");

private:
    struct Sample {
        QString tag;
        qint64 time;
        double value;
    };
    struct Entry {
        qint64 time;
        QString category, user, text;
    };

    void close();

    const QString m_path;
    const QString m_connection;
    QSqlDatabase m_db;
    QMutex m_mutex;                 //保护下面三个缓冲
    QVector<Sample> m_samples;
    QVector<Entry> m_entries;
    QHash<QString, double> m_retain;
};

#endif // HISTORY_H
