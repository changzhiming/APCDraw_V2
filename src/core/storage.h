#ifndef STORAGE_H
#define STORAGE_H

#include <QObject>
#include <QThread>
#include <functional>
#include "history.h"

//存储线程: 每秒写一次历史数据和日志, 并执行查询. 磁盘慢或查询久时不影响采集和界面
class Storage : public QObject
{
    Q_OBJECT
public:
    Storage(const QString &path, int keepDays);
    ~Storage() override;    //写完剩余数据后返回

    void add(const QString &tag, qint64 time, double value) { m_history->add(tag, time, value); }
    void log(const QString &category, const QString &user, const QString &text) { m_history->log(category, user, text); }
    void retain(const QString &tag, double value) { m_history->retain(tag, value); }
    QHash<QString, double> retained();      //等待存储线程读完


    //在存储线程执行, 可在任意线程调用
    void post(const std::function<void(History &)> &job);

signals:
    void failed(const QString &message);

private:
    QThread m_thread;
    QObject *m_worker;
    History *m_history;
    bool m_ok = true;       //只在存储线程访问
};

#endif // STORAGE_H
