#include "storage.h"
#include <QTimer>

Storage::Storage(const QString &path, int keepDays)
    : m_worker(new QObject), m_history(new History(path))
{
    m_thread.setObjectName("storage");
    m_worker->moveToThread(&m_thread);
    m_thread.start();
    QMetaObject::invokeMethod(m_worker, [this, keepDays]() {
        QTimer *timer = new QTimer(m_worker);
        connect(timer, &QTimer::timeout, m_worker, [this, keepDays]() {
            const bool ok = m_history->flush();
            if (ok)
                m_history->cleanup(keepDays);
            if (ok != m_ok)
                emit failed(ok ? "历史数据恢复写入" : "历史数据写入失败, 请检查磁盘");
            m_ok = ok;
        });
        timer->start(1000);
        m_history->open();
    });
}

Storage::~Storage()
{
    QMetaObject::invokeMethod(m_worker, [this]() {
        m_history->flush();
        delete m_history;
        delete m_worker->findChild<QTimer *>();
    }, Qt::BlockingQueuedConnection);
    m_thread.quit();
    m_thread.wait();
    delete m_worker;
}

QHash<QString, double> Storage::retained()
{
    QHash<QString, double> result;
    QMetaObject::invokeMethod(m_worker, [this, &result]() { result = m_history->retained(); }, Qt::BlockingQueuedConnection);
    return result;
}

void Storage::post(const std::function<void(History &)> &job)
{
    QMetaObject::invokeMethod(m_worker, [this, job]() { job(*m_history); }, Qt::QueuedConnection);
}
