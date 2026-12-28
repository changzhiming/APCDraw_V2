#ifndef HISTORY_H
#define HISTORY_H

#include <QVariantList>
#include <QVector>

class ProjectDb;

//历史数据与日志, 保存在工程文件里
class History
{
public:
    explicit History(ProjectDb &project) : m_project(project) {}

    void add(const QString &tag, qint64 time, double value);
    void log(const QString &category, const QString &user, const QString &text);
    void flush();
    //每次只删一小批最旧的记录, 需要周期调用; 避免长时间占用界面线程
    void cleanup(int keepDays);

    //返回 [[毫秒时间, 值], ...], 点数过多时按时间分段保留最小值和最大值
    //值为无效 QVariant 表示数据中断; previous: 带上起点之前的最后一个值
    QVariantList query(const QString &tag, qint64 from, qint64 to, int maxPoints, bool previous = false);
    QVariantList logs(const QString &category, int limit);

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

    ProjectDb &m_project;
    QVector<Sample> m_pending;
    QVector<Entry> m_entries;
};

#endif // HISTORY_H
