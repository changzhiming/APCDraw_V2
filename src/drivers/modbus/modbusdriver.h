#ifndef MODBUSDRIVER_H
#define MODBUSDRIVER_H

#include <QElapsedTimer>
#include <QHash>
#include <QModbusDataUnit>
#include <QModbusTcpClient>
#include <QQueue>
#include <QTimer>
#include "core/driver.h"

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

    void buildBlocks(const QVector<TagDef> &tags);
    void connectDevice();
    void onClientState(QModbusDevice::State state);
    void pump();
    void read(int index);
    void splitBlock(int index);
    void refresh(const QString &tag);
    void sendWrite(const Write &write);
    void sendUnit(const Write &write, const QModbusDataUnit &unit);
    void finishWrite(int id, const QString &error);
    void finished(QModbusReply *reply);
    void setState(State state);

    QModbusTcpClient m_client;
    QTimer m_tick;
    QTimer m_reconnect;
    QTimer m_connectTimeout;
    QElapsedTimer m_clock;
    QVector<Block> m_blocks;
    QHash<QString, TagDef> m_tags;
    QQueue<Write> m_writes;
    int m_writing = 0;          //已发给设备, 等待应答的写入编号; 0 为无
    int m_unit;
    bool m_wordSwap;
    bool m_running = false;
    bool m_busy = false;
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
    QString protocol() const override { return "Modbus TCP"; }
    Driver *create(const QVariantMap &config, const QVector<TagDef> &tags, QObject *parent) override
    {
        return new ModbusDriver(config, tags, parent);
    }
};

#endif // MODBUSDRIVER_H
