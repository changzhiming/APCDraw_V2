#ifndef RUNTIME_H
#define RUNTIME_H

#include <QHash>
#include <QJSValue>
#include <QMetaMethod>
#include <QObject>
#include <QSet>
#include <QThread>
#include <QTimer>
#include <QUrl>
#include "engine.h"
#include "users.h"

class Runtime;

//供界面绑定的变量. 读取总是得到当前值; 只有正被界面绑定时才发变化通知
class TagItem : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariant value READ value NOTIFY valueChanged)   //无效值为 undefined
    Q_PROPERTY(QString quality READ quality NOTIFY valueChanged)
    Q_PROPERTY(QVariant time READ time NOTIFY timeChanged)      //最近一次采集成功的时间, 从未成功为 undefined
    Q_PROPERTY(QString unit READ unit CONSTANT)

public:
    TagItem(const QString &name, const QString &unit, Runtime *runtime);

    QVariant value() const;
    QString quality() const;
    QVariant time() const;
    QString unit() const { return m_unit; }
    bool watched() const;
    void refresh();

signals:
    void valueChanged();
    void timeChanged();

protected:
    void connectNotify(const QMetaMethod &signal) override;

private:
    const QString m_name, m_unit;
    Runtime *m_runtime;
    TagState m_last;
    bool m_changed = false;     //有新绑定读到了与 m_last 不同的值, 下次刷新必须通知
};

//界面访问引擎的唯一入口 (QML 中的 Rt). 引擎在采集线程运行, 界面卡住时采集, 报警和存储照常进行
class Runtime : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList alarms READ alarms NOTIFY alarmsChanged)
    Q_PROPERTY(int unacked READ unacked NOTIFY alarmsChanged)
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)     //[{name, state}]
    Q_PROPERTY(bool hasUsers READ hasUsers CONSTANT)
    Q_PROPERTY(QString userName READ userName NOTIFY userChanged)
    Q_PROPERTY(int level READ level NOTIFY userChanged)
    Q_PROPERTY(int refreshInterval READ refreshInterval WRITE setRefreshInterval)   //界面刷新周期, 毫秒

public:
    explicit Runtime(QObject *parent = nullptr);
    ~Runtime() override;

    bool load(const QString &project, const QString &pluginDir);
    QString error() const { return m_error; }
    void start();
    void stop();

    QVariantList alarms() const { return m_alarms; }
    int unacked() const { return m_unacked; }
    QVariantList devices() const { return m_devices; }
    bool hasUsers() const { return m_users.enabled(); }
    QString userName() const { return m_users.name(); }
    int level() const { return m_users.level(); }
    int refreshInterval() const { return m_refresh.interval(); }
    void setRefreshInterval(int ms);
    TagState state(const QString &tag) const { return m_engine ? m_engine->state(tag) : TagState(); }

    Q_INVOKABLE TagItem *tag(const QString &name);      //不存在时为 null
    Q_INVOKABLE QStringList tagNames() const { return m_engine ? m_engine->tagNames() : QStringList(); }
    Q_INVOKABLE int watchedCount() const;               //正在刷新的变量数
    Q_INVOKABLE QString statistics();

    //返回空串表示已提交, 否则为错误原因. 设备应答后调用 callback(错误原因), 空串为成功; 没有 callback 时失败会发 failed
    //automatic: 定时/报警等自动脚本发起, 不检查登录权限
    Q_INVOKABLE QString write(const QString &tag, const QVariant &value, bool automatic = false,
                              const QJSValue &callback = QJSValue());

    Q_INVOKABLE bool login(const QString &name, const QString &password) { return m_users.login(name, password); }
    Q_INVOKABLE void logout() { m_users.logout(); }
    Q_INVOKABLE void acknowledge(const QString &alarm);
    Q_INVOKABLE void shelve(const QString &alarm, bool on);

    //查询在存储线程执行, 完成后调用 callback(结果)
    Q_INVOKABLE void history(const QStringList &tags, double from, double to, int maxPoints, const QJSValue &callback);
    Q_INVOKABLE void exportHistory(const QStringList &tags, double from, double to, const QUrl &file, const QJSValue &callback);
    Q_INVOKABLE void logs(const QString &category, const QJSValue &callback);

signals:
    void alarmsChanged();
    void devicesChanged();
    void userChanged();
    void alarmRaised(const QString &script);
    void failed(const QString &message);

private:
    friend class TagItem;
    void setWatched(TagItem *item, bool watched);
    //在采集线程执行并等待完成. 采集线程从不等待界面, 不会死锁
    template<typename F> void call(F job) { QMetaObject::invokeMethod(m_context, job, Qt::BlockingQueuedConnection); }
    void invoke(int id, const QVariant &result);
    void query(const std::function<QVariant(History &)> &job, const QJSValue &callback);

    QThread m_thread;
    QObject *m_context = nullptr;
    Engine *m_engine = nullptr;
    Users m_users;
    QHash<QString, TagItem *> m_items;
    mutable QSet<TagItem *> m_watched;
    QHash<int, QJSValue> m_callbacks;
    int m_nextId = 1;           //查询和写入的编号
    QTimer m_refresh;
    QVariantList m_alarms, m_devices;
    int m_unacked = 0;
    QString m_error;
};

#endif // RUNTIME_H
