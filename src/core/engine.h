#ifndef ENGINE_H
#define ENGINE_H

#include <QElapsedTimer>
#include <QHash>
#include <QJSEngine>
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

//运行引擎: 管理驱动, 变量, 报警和历史, 不涉及界面. 在采集线程创建和运行, 界面通过 Runtime 访问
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

    //以下五个可在任意线程调用 (加载后变量定义不再变化)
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
    //编译后的公式: {值} 为原始值或写入值, {名称} 为其他变量
    struct Formula {
        QString text;
        QJSValue function;
        QStringList refs;       //按出现顺序, 对应函数参数数组
        bool empty() const { return text.isEmpty(); }
    };
    struct Tag {
        TagDef def;
        Formula read, write;
        QStringList dependents;     //显示公式引用了本变量的变量
        double raw = 0;             //最近一次设备原始值
        bool hasRaw = false;
        bool retain = false;        //内存变量退出后保留
        bool computing = false;     //防止循环引用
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
    //后台任务: 周期检查条件, 成立和恢复时写变量
    struct TaskCondition {
        QString tag, compare;
        Formula value;
    };
    struct TaskAction {
        QString tag;
        Formula on, off;        //成立时和恢复时写入的值; off 为空则恢复时不写
        bool pending = false;
        bool rejected = false;  //上次写入被拒绝 (如超出范围), 避免重复记录日志
        int writeId = 0;
    };
    struct Task {
        enum Mode { Once, Keep, Always };   //执行一次, 被改掉时重写, 每个周期都写
        QString name;
        QVector<TaskCondition> conditions;  //为空时一直成立
        bool any = false;       //任一条件满足即可
        Formula extra;          //附加条件, 可为空
        double deadband = 0;
        int period = 1000, hold = 0;
        Mode mode = Once;
        QVector<TaskAction> actions;
        bool active = false;
        qint64 since = -1;      //条件开始成立的时间
    };

    void loadTags(const ProjectDb &project);
    void loadAlarms(const ProjectDb &project);
    void loadTasks(const ProjectDb &project);
    void loadDevices(const ProjectDb &project, const QString &pluginDir);
    void compile(Formula &formula);
    void compileFormulas();
    bool checkTask(const Task &task, bool &met);
    void runTask(Task &task);
    bool evaluate(const Formula &formula, double self, double &result, int &quality);
    void compute(Tag &tag);
    void apply(Tag &tag, double value);
    void setBad(Tag &tag, int quality);
    void updateDependents(const Tag &tag);
    void markGap(Tag &tag);
    void checkStale();
    void log(const QString &category, const QString &text, const QString &user = QString());

    mutable QReadWriteLock m_lock;
    std::unique_ptr<Storage> m_storage;
    Alarms m_alarms;
    QJSEngine m_js;
    QHash<QString, Tag> m_tags;
    QStringList m_order;
    QVector<Device> m_devices;
    QHash<QString, int> m_deviceIndex;
    QVector<QTimer *> m_periodic;
    QVector<Task> m_tasks;          //加载后不再增减
    int m_taskWriteId = 0;          //任务的写入编号为负数, 不与界面的重复
    QHash<int, Write> m_writes;     //等待设备应答
    QElapsedTimer m_clock;
    QString m_error;
    bool m_running = false;
};

#endif // ENGINE_H
