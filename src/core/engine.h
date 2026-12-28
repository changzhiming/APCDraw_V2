#ifndef ENGINE_H
#define ENGINE_H

#include <QHash>
#include <QObject>
#include <QTimer>
#include <QVariant>
#include "alarms.h"
#include "driver.h"
#include "history.h"
#include "projectdb.h"
#include "users.h"

//供界面绑定的标签, 只为界面用到的标签创建
class TagItem : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariant value READ value NOTIFY valueChanged)   //无效值为 undefined
    Q_PROPERTY(QString unit READ unit CONSTANT)

public:
    TagItem(const QVariant &value, const QString &unit, QObject *parent)
        : QObject(parent), m_value(value), m_unit(unit) {}

    QVariant value() const { return m_value; }
    QString unit() const { return m_unit; }
    void setValue(const QVariant &value)
    {
        m_value = value;
        emit valueChanged();
    }

signals:
    void valueChanged();

private:
    QVariant m_value;
    QString m_unit;
};

//运行引擎: 加载工程, 管理驱动和标签, 分发数据给界面, 报警和历史
class Engine : public QObject
{
    Q_OBJECT
    Q_PROPERTY(Alarms *alarms READ alarms CONSTANT)
    Q_PROPERTY(Users *users READ users CONSTANT)
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)     //[{name, state}]

public:
    explicit Engine(QObject *parent = nullptr);
    ~Engine() override;

    bool load(const QString &project, const QString &pluginDir);
    bool hasPages() const { return !m_project.read("page").isEmpty(); }
    void start();
    void stop();

    Alarms *alarms() { return &m_alarms; }
    Users *users() { return &m_users; }
    QVariantList devices() const;
    QVariant value(const QString &tag) const;

    Q_INVOKABLE TagItem *tag(const QString &name);      //不存在时为 null
    Q_INVOKABLE QStringList tagNames() const { return m_order; }
    Q_INVOKABLE QString statistics() const;

    //返回空串表示成功, 否则为错误原因
    //automatic: 定时/报警等自动脚本发起, 不检查登录权限
    Q_INVOKABLE QString write(const QString &tag, const QVariant &value, bool automatic = false);

    Q_INVOKABLE QVariantList history(const QString &tag, double from, double to, int maxPoints = 600);
    Q_INVOKABLE bool exportHistory(const QStringList &tags, double from, double to, const QUrl &file);
    Q_INVOKABLE QVariantList logs(const QString &category = QString(), int limit = 200);

signals:
    void devicesChanged();
    void failed(const QString &message);

private slots:
    void onDriverState(int state);
    void onValueRead(const QString &tag, double raw);
    void onTagBad(const QString &tag);
    void onWriteFailed(const QString &tag, const QString &error);

private:
    struct Tag {
        TagDef def;
        QString unit;
        double value = 0;
        bool good = false;
        double stored = 0;
        bool hasStored = false;
        TagItem *item = nullptr;
    };
    struct Device {
        QString name;
        Driver *driver = nullptr;
        QString state = "离线";
    };

    void loadTags();
    void loadAlarms();
    void loadDevices(const QString &pluginDir);
    void apply(Tag &tag, double value);
    void markGap(Tag &tag);
    void log(const QString &category, const QString &text);

    ProjectDb m_project;
    History m_history{m_project};
    Users m_users;
    Alarms m_alarms{m_users};
    QHash<QString, Tag> m_tags;
    QStringList m_order;
    QVector<Device> m_devices;
    int m_keepDays = 90;
    QTimer m_flush;
    QVector<QTimer *> m_periodic;
};

#endif // ENGINE_H
