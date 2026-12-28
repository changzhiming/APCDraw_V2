#ifndef ENGINE_H
#define ENGINE_H

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QReadWriteLock>
#include <QTimer>
#include <QVariant>
#include <memory>
#include "alarms.h"
#include "driver.h"
#include "storage.h"

class ProjectDb;

struct TagState
{
    QVariant value;                 //质量不是 Good 时为无效 QVariant
    int quality = QualityConfig;
    qint64 time = 0;                //最近一次采集成功的时间, 0 为从未成功
};

//运行引擎: 管理驱动, 标签, 报警和历史, 不涉及界面. 在采集线程创建和运行, 界面通过 Runtime 访问
class Engine : public QObject
{
    Q_OBJECT
public:
    explicit Engine(QObject *parent = nullptr);
    ~Engine() override;

    bool load(const QString &project, const QString &pluginDir);
    QString error() const { return m_error; }
    void start();
    void stop();

    //以下五个可在任意线程调用 (加载后标签定义不再变化)
    TagState state(const QString &tag) const;
    QVariant value(const QString &tag) const { return state(tag).value; }
    const TagDef *definition(const QString &tag) const; //不存在时为 null
    QStringList tagNames() const { return m_order; }
    Storage &storage() { return *m_storage; }

    Alarms &alarms() { return m_alarms; }
    QVariantList devices() const;
    QString statistics() const;

    //返回空串表示已提交, 设备应答后发 writeFinished(id); 否则为错误原因. 权限由 Runtime 检查
    QString write(const QString &tag, const QVariant &value, const QString &user, bool automatic, int id);

signals:
    void alarmsChanged(const QVariantList &list, int unacked);
    void alarmRaised(const QString &script);
    void devicesChanged(const QVariantList &devices);
    void writeFinished(int id, const QString &tag, const QString &error);
    void failed(const QString &message);

private slots:
    void onDriverState(int state);
    void onValueRead(const QString &tag, double raw);
    void onTagBad(const QString &tag, int quality);
    void onWriteFinished(int id, const QString &error);

private:
    struct Tag {
        TagDef def;
        double value = 0;       //value, quality, time 的修改由 m_lock 保护
        int quality = QualityWaiting;
        qint64 time = 0;
        qint64 updated = 0;     //同 time, 但用不受改系统时间影响的时钟, 判断过期用
        double stored = 0;
        bool hasStored = false;

        bool good() const { return quality == QualityGood; }
    };
    struct Write {
        QString tag, user, text;
        bool logged;
    };
    struct Device {
        QString name;
        Driver *driver = nullptr;
        QString state = "离线";
    };

    void loadTags(const ProjectDb &project);
    void loadAlarms(const ProjectDb &project);
    void loadDevices(const ProjectDb &project, const QString &pluginDir);
    void apply(Tag &tag, double value);
    void markGap(Tag &tag);
    void checkStale();
    void log(const QString &category, const QString &text, const QString &user = QString());

    mutable QReadWriteLock m_lock;
    std::unique_ptr<Storage> m_storage;
    Alarms m_alarms;
    QHash<QString, Tag> m_tags;
    QStringList m_order;
    QVector<Device> m_devices;
    QVector<QTimer *> m_periodic;
    QHash<int, Write> m_writes;     //等待设备应答
    QElapsedTimer m_clock;
    QString m_error;
    bool m_running = false;
};

#endif // ENGINE_H
