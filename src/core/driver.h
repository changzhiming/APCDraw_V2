#ifndef DRIVER_H
#define DRIVER_H

#include <QObject>
#include <QVariantMap>
#include <QVector>
#include <QtPlugin>

struct TagDef
{
    QString name;
    QString type = "UInt16";
    QString device;             //空: 内存变量
    QString area = "保持寄存器";
    int address = 0;
    int bit = 0;                //寄存器中的位 (Bool)
    int period = 1000;
    bool writable = true;
    double scale = 1;
    double offset = 0;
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
    //raw 是换算前的设备值; 返回空串表示已接收, 否则为错误原因
    virtual QString write(const QString &tag, double raw) = 0;
    virtual int requestCount() const = 0;
    virtual int errorCount() const = 0;

signals:
    void stateChanged(int state);
    void valueRead(const QString &tag, double raw);
    void tagBad(const QString &tag);
    void writeFailed(const QString &tag, const QString &error);
};

class DriverPlugin
{
public:
    virtual ~DriverPlugin() {}
    virtual QString protocol() const = 0;
    virtual Driver *create(const QVariantMap &config, const QVector<TagDef> &tags, QObject *parent) = 0;
};

#define DriverPlugin_iid "apc.DriverPlugin/1.0"
Q_DECLARE_INTERFACE(DriverPlugin, DriverPlugin_iid)

#endif // DRIVER_H
