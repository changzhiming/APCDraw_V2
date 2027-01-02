#ifndef MODBUSTCPSERVER_H
#define MODBUSTCPSERVER_H

#include <QHash>
#include <QTcpServer>
#include <QTcpSocket>
#include <QVector>
#include <QtEndian>

// 测试用轻量 Modbus TCP 从站 (不依赖 QtSerialBus)
class TestModbusServer : public QObject
{
    Q_OBJECT
public:
    enum RegisterType {
        Coils = 1,
        DiscreteInputs = 2,
        HoldingRegisters = 3,
        InputRegisters = 4
    };

    explicit TestModbusServer(QObject *parent = nullptr) : QObject(parent)
    {
        connect(&m_server, &QTcpServer::newConnection, this, &TestModbusServer::onNewConnection);
    }
    ~TestModbusServer() override { disconnectDevice(); }

    void setRegisterCount(RegisterType type, int count)
    {
        m_data[type] = QVector<quint16>(count, 0);
    }

    void setPort(quint16 port) { m_port = port; }
    int requestCount() const { return m_requests; }

    bool listen()
    {
        return m_server.listen(QHostAddress::LocalHost, m_port);
    }

    void disconnectDevice()
    {
        m_server.close();
        for (QTcpSocket *socket : std::as_const(m_clients)) {
            socket->disconnect(this);
            socket->abort();
            socket->deleteLater();
        }
        m_clients.clear();
        m_buffers.clear();
    }

    bool data(RegisterType type, quint16 address, quint16 *value) const
    {
        const auto it = m_data.constFind(type);
        if (it == m_data.constEnd() || address >= it->size())
            return false;
        *value = it->at(address);
        return true;
    }

    bool setData(RegisterType type, quint16 address, quint16 value)
    {
        auto it = m_data.find(type);
        if (it == m_data.end() || address >= it->size())
            return false;
        (*it)[address] = value;
        return true;
    }

private:
    void onNewConnection()
    {
        while (QTcpSocket *socket = m_server.nextPendingConnection()) {
            socket->setSocketOption(QAbstractSocket::LowDelayOption, 1);
            m_clients.append(socket);
            connect(socket, &QTcpSocket::readyRead, this, [this, socket]() { onReadyRead(socket); });
            connect(socket, &QTcpSocket::disconnected, this, [this, socket]() {
                m_clients.removeAll(socket);
                m_buffers.remove(socket);
                socket->deleteLater();
            });
        }
    }

    void onReadyRead(QTcpSocket *socket)
    {
        QByteArray &buf = m_buffers[socket];
        buf.append(socket->readAll());
        while (buf.size() >= 8) {
            const uchar *raw = reinterpret_cast<const uchar *>(buf.constData());
            const quint16 txId = qFromBigEndian<quint16>(raw);
            const quint16 length = qFromBigEndian<quint16>(raw + 4);
            if (length < 2 || buf.size() < 6 + length)
                return;
            const quint8 unitId = raw[6];
            const QByteArray pdu(buf.constData() + 7, length - 1);
            buf.remove(0, 6 + length);

            ++m_requests;
            const QByteArray respPdu = processPdu(reinterpret_cast<const uchar *>(pdu.constData()), pdu.size());
            QByteArray frame(7 + respPdu.size(), '\0');
            uchar *out = reinterpret_cast<uchar *>(frame.data());
            qToBigEndian(txId, out);
            qToBigEndian(quint16(0), out + 2);
            qToBigEndian(quint16(1 + respPdu.size()), out + 4);
            out[6] = unitId;
            std::memcpy(out + 7, respPdu.constData(), size_t(respPdu.size()));
            socket->write(frame);
        }
    }

    static QByteArray exceptionPdu(quint8 fc, quint8 code)
    {
        QByteArray resp(2, '\0');
        resp[0] = char(fc | 0x80);
        resp[1] = char(code);
        return resp;
    }

    QByteArray processPdu(const uchar *pdu, int len)
    {
        if (len < 5)
            return exceptionPdu(pdu[0], 0x03);
        const quint8 fc = pdu[0];
        const quint16 addr = qFromBigEndian<quint16>(pdu + 1);
        const quint16 param = qFromBigEndian<quint16>(pdu + 3);

        if (fc == 0x01 || fc == 0x02) {
            const RegisterType type = fc == 0x01 ? Coils : DiscreteInputs;
            const auto it = m_data.constFind(type);
            if (it == m_data.constEnd() || param == 0 || addr + param > it->size())
                return exceptionPdu(fc, 0x02);
            const int byteCount = (param + 7) / 8;
            QByteArray resp(2 + byteCount, '\0');
            resp[0] = char(fc);
            resp[1] = char(byteCount);
            for (int i = 0; i < param; ++i) {
                if (it->at(addr + i))
                    resp[2 + i / 8] = char(uchar(resp[2 + i / 8]) | (1u << (i % 8)));
            }
            return resp;
        }
        if (fc == 0x03 || fc == 0x04) {
            const RegisterType type = fc == 0x03 ? HoldingRegisters : InputRegisters;
            const auto it = m_data.constFind(type);
            if (it == m_data.constEnd() || param == 0 || addr + param > it->size())
                return exceptionPdu(fc, 0x02);
            QByteArray resp(2 + param * 2, '\0');
            resp[0] = char(fc);
            resp[1] = char(param * 2);
            uchar *out = reinterpret_cast<uchar *>(resp.data()) + 2;
            for (int i = 0; i < param; ++i)
                qToBigEndian(it->at(addr + i), out + i * 2);
            return resp;
        }
        if (fc == 0x05) {
            auto it = m_data.find(Coils);
            if (it == m_data.end() || addr >= it->size())
                return exceptionPdu(fc, 0x02);
            (*it)[addr] = (param == 0xFF00) ? 1 : 0;
            return QByteArray(reinterpret_cast<const char *>(pdu), 5);
        }
        if (fc == 0x06) {
            auto it = m_data.find(HoldingRegisters);
            if (it == m_data.end() || addr >= it->size())
                return exceptionPdu(fc, 0x02);
            (*it)[addr] = param;
            return QByteArray(reinterpret_cast<const char *>(pdu), 5);
        }
        if (fc == 0x10) {
            auto it = m_data.find(HoldingRegisters);
            if (it == m_data.end() || param == 0 || addr + param > it->size() || len < 6 + param * 2)
                return exceptionPdu(fc, 0x02);
            for (int i = 0; i < param; ++i)
                (*it)[addr + i] = qFromBigEndian<quint16>(pdu + 6 + i * 2);
            return QByteArray(reinterpret_cast<const char *>(pdu), 5);
        }
        return exceptionPdu(fc, 0x01);
    }

    QTcpServer m_server;
    quint16 m_port = 15020;
    int m_requests = 0;
    QHash<int, QVector<quint16>> m_data;
    QList<QTcpSocket *> m_clients;
    QHash<QTcpSocket *, QByteArray> m_buffers;
};

#endif // MODBUSTCPSERVER_H
