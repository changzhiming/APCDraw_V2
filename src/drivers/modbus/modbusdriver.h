#ifndef MODBUSDRIVER_H
#define MODBUSDRIVER_H

#include <QElapsedTimer>
#include <QHash>
#include <QModbusClient>
#include <QPointer>
#include <QQueue>
#include <QTimer>
#include "core/driver.h"

//Modbus TCP 和 Modbus RTU. 同一串口上的多个从站共用一个 QModbusRtuSerialClient
class ModbusDriver : public Driver
{
    Q_OBJECT
public:
    ModbusDriver(const QVariantMap &config, const QVector<TagDef> &tags, QObject *parent);
    ~ModbusDriver() override;

    void start() override;
    void stop() override;
    QString write(const QString &tag, double raw, int id) override;
    int requestCount() const override { return m_requests; }
    int errorCount() const override { return m_errors; }

private:
    struct Block {
        QModbusDataUnit::RegisterType type;
        int start;
        int count;
        int period;
        qint64 due;
        bool bad;
        QVector<TagDef> tags;
    };
    struct Write {
        TagDef tag;
        double raw;
        int id;
    };

    void createClient(const QVariantMap &config, QObject *shared);
    void buildBlocks(const QVector<TagDef> &tags);
    void connectDevice();
    void onClientState(QModbusDevice::State state);
    void pump();
    void read(int index);
    void splitBlock(int index);
    static bool hasGap(const Block &block);
    void refresh(const QString &tag);
    void sendWrite(const Write &write);
    void sendUnit(const Write &write, const QModbusDataUnit &unit);
    void finished(QModbusReply *reply);
    void loseSlave();
    void failWrites(const QString &queued);
    void finishWrite(int id, const QString &error);
    void setState(State state);

    QPointer<QModbusClient> m_client;       //RTU 时由引擎持有, 可能先于驱动销毁
    QTimer m_tick;
    QTimer m_reconnect;
    QTimer m_connectTimeout;
    QElapsedTimer m_clock;
    QVector<Block> m_blocks;
    QHash<QString, TagDef> m_tags;
    QQueue<Write> m_writes;
    int m_writing = 0;          //已发给设备, 等待应答的写入编号; 0 为无
    int m_unit = 1;
    bool m_rtu = false;
    bool m_wordSwap = false;
    bool m_running = false;
    bool m_busy = false;
    bool m_lost = false;        //RTU 从站无应答: 串口保持打开, 暂停一段时间再试
    qint64 m_pauseUntil = 0;
    int m_timeouts = 0;
    int m_requests = 0;
    int m_errors = 0;
    State m_state = Offline;
};

class ModbusPlugin : public QObject, public DriverPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID DriverPlugin_iid)
    Q_INTERFACES(DriverPlugin)
public:
    QStringList protocols() const override { return {QStringLiteral("Modbus TCP"), QStringLiteral("Modbus RTU")}; }
    Driver *create(const QVariantMap &config, const QVector<TagDef> &tags, QObject *parent) override
    {
        return new ModbusDriver(config, tags, parent);
    }
};

#endif // MODBUSDRIVER_H
