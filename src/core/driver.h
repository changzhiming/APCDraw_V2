#ifndef DRIVER_H
#define DRIVER_H

#include <QObject>
#include <QStringList>
#include <QVariantMap>
#include <QVector>
#include <QtPlugin>

//变量质量. 只有 Good 时数值有效
enum TagQuality {
    QualityGood,
    QualityWaiting,     //还没有采集到数据
    QualityOffline,     //设备断线或无应答
    QualityAddress,     //设备拒绝: 地址不存在
    QualityDevice,      //设备返回其他异常
    QualityStale,       //长时间没有更新
    QualityConfig,      //设备或驱动不存在
    QualityFormula      //公式写法错误或算不出有效数值
};

struct TagDef
{
    QString name;
    QString type = "UInt16";
    QString unit;
    QString device;             //空: 内存变量
    QString area = "保持寄存器";
    int address = 0;
    int bit = 0;                //寄存器中的位 (Bool)
    int period = 1000;
    bool writable = true;
    double deadband = 0;
    QString history = "变化";   //不存储 / 周期 / 变化
    int historyPeriod = 1000;
};

//驱动插件和主程序各自编译 moc, 信号必须用 SIGNAL()/SLOT() 字符串方式连接
class Driver : public QObject
{
    Q_OBJECT
public:
    enum State { Offline, Online, Reconnecting, Faulty };

    using QObject::QObject;

    virtual void start() = 0;
    virtual void stop() = 0;
    //raw 是换算前的设备值. 返回空串表示已接收, 之后必须发一次 writeFinished(id); 否则为错误原因
    virtual QString write(const QString &tag, double raw, int id) = 0;
    virtual int requestCount() const = 0;
    virtual int errorCount() const = 0;

signals:
    void stateChanged(int state);
    void valueRead(const QString &tag, double raw);
    void tagBad(const QString &tag, int quality);
    void writeFinished(int id, const QString &error);       //设备已应答; 空串为成功
};

class DriverPlugin
{
public:
    virtual ~DriverPlugin() {}
    virtual QStringList protocols() const = 0;
    //config 里的 protocol 为 protocols() 之一; parent 下的设备可以共用资源 (如串口)
    virtual Driver *create(const QVariantMap &config, const QVector<TagDef> &tags, QObject *parent) = 0;
};

//TagDef 或接口有改动时升级版本号, 旧插件会被拒绝加载而不是崩溃
#define DriverPlugin_iid "apc.DriverPlugin/6.0"
Q_DECLARE_INTERFACE(DriverPlugin, DriverPlugin_iid)

#endif // DRIVER_H
