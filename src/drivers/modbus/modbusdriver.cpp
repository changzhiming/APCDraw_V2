#include "modbusdriver.h"
#include <QModbusReply>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

static bool isBitArea(QModbusDataUnit::RegisterType type)
{
    return type == QModbusDataUnit::Coils || type == QModbusDataUnit::DiscreteInputs;
}

static QModbusDataUnit::RegisterType areaType(const QString &area)
{
    if (area == "线圈") return QModbusDataUnit::Coils;
    if (area == "离散输入") return QModbusDataUnit::DiscreteInputs;
    if (area == "输入寄存器") return QModbusDataUnit::InputRegisters;
    return QModbusDataUnit::HoldingRegisters;
}

static int registerCount(const QString &type)
{
    if (type == "Int32" || type == "UInt32" || type == "Float") return 2;
    if (type == "Int64" || type == "UInt64" || type == "Double") return 4;
    return 1;
}

static double decode(const TagDef &tag, QVector<quint16> words, bool wordSwap)
{
    if (wordSwap)
        std::reverse(words.begin(), words.end());
    quint64 bits = 0;
    for (quint16 word : words)
        bits = (bits << 16) | word;

    if (tag.type == "Bool") return (bits >> tag.bit) & 1;
    if (tag.type == "Byte") return quint8(bits);
    if (tag.type == "SByte") return qint8(bits);
    if (tag.type == "Int16") return qint16(bits);
    if (tag.type == "Int32") return qint32(bits);
    if (tag.type == "Int64") return double(qint64(bits));
    if (tag.type == "Float") {
        const quint32 low = quint32(bits);
        float value;
        std::memcpy(&value, &low, sizeof value);
        return double(value);
    }
    if (tag.type == "Double") {
        double value;
        std::memcpy(&value, &bits, sizeof value);
        return value;
    }
    return double(bits);
}

template <typename T>
static bool toBits(double value, quint64 &bits)
{
    const double rounded = std::round(value);
    //上限用 < max+1, 避免 64 位最大值转 double 后进位导致溢出
    if (!(rounded >= double(std::numeric_limits<T>::min())
          && rounded < std::ldexp(1.0, std::numeric_limits<T>::digits)))
        return false;
    bits = quint64(static_cast<T>(rounded));
    return true;
}

static bool encode(const TagDef &tag, double value, bool wordSwap, QVector<quint16> &words)
{
    quint64 bits = 0;
    bool ok = true;
    if (tag.type == "Byte") ok = toBits<quint8>(value, bits);
    else if (tag.type == "SByte") ok = toBits<qint8>(value, bits);
    else if (tag.type == "Int16") ok = toBits<qint16>(value, bits);
    else if (tag.type == "UInt16") ok = toBits<quint16>(value, bits);
    else if (tag.type == "Int32") ok = toBits<qint32>(value, bits);
    else if (tag.type == "UInt32") ok = toBits<quint32>(value, bits);
    else if (tag.type == "Int64") ok = toBits<qint64>(value, bits);
    else if (tag.type == "UInt64") ok = toBits<quint64>(value, bits);
    else if (tag.type == "Float") {
        const float f = float(value);
        quint32 low;
        std::memcpy(&low, &f, sizeof low);
        bits = low;
    } else if (tag.type == "Double") {
        std::memcpy(&bits, &value, sizeof bits);
    } else {
        ok = false;
    }

    words.clear();
    for (int i = registerCount(tag.type) - 1; i >= 0; --i)
        words.append(quint16(bits >> (16 * i)));
    if (wordSwap)
        std::reverse(words.begin(), words.end());
    return ok;
}

ModbusDriver::ModbusDriver(const QVariantMap &config, const QVector<TagDef> &tags, QObject *parent)
    : Driver(parent)
{
    m_unit = config.value("unitId", 1).toInt();
    m_wordSwap = config.value("wordOrder").toString() == "低字在前";

    m_client.setConnectionParameter(QModbusDevice::NetworkAddressParameter, config.value("url").toString().trimmed());
    m_client.setConnectionParameter(QModbusDevice::NetworkPortParameter,
                                    config.value("port").toString().isEmpty() ? 502 : config.value("port").toInt());
    m_client.setTimeout(qMax(100, config.value("timeout", 1000).toInt()));
    m_client.setNumberOfRetries(0);

    m_reconnect.setSingleShot(true);
    m_reconnect.setInterval(qMax(100, config.value("reconnect", 3000).toInt()));
    m_connectTimeout.setSingleShot(true);
    m_connectTimeout.setInterval(qMax(500, m_client.timeout()));
    m_tick.setInterval(20);

    connect(&m_client, &QModbusDevice::stateChanged, this, &ModbusDriver::onClientState);
    connect(&m_reconnect, &QTimer::timeout, this, &ModbusDriver::connectDevice);
    connect(&m_connectTimeout, &QTimer::timeout, &m_client, &QModbusDevice::disconnectDevice);
    connect(&m_tick, &QTimer::timeout, this, &ModbusDriver::pump);

    buildBlocks(tags);
}

ModbusDriver::~ModbusDriver()
{
    m_running = false;
    m_client.disconnect(this);
    m_client.disconnectDevice();
}

//相同区域和周期的连续地址合并为一次批量读
void ModbusDriver::buildBlocks(const QVector<TagDef> &tags)
{
    QVector<TagDef> sorted = tags;
    std::sort(sorted.begin(), sorted.end(), [](const TagDef &a, const TagDef &b) {
        if (a.area != b.area) return a.area < b.area;
        if (a.period != b.period) return a.period < b.period;
        return a.address < b.address;
    });

    for (const TagDef &tag : sorted) {
        m_tags.insert(tag.name, tag);
        const QModbusDataUnit::RegisterType type = areaType(tag.area);
        const int count = isBitArea(type) ? 1 : registerCount(tag.type);
        const int limit = isBitArea(type) ? 2000 : 125;
        const int period = qMax(20, tag.period);

        if (!m_blocks.isEmpty()) {
            Block &last = m_blocks.last();
            const int end = qMax(last.start + last.count, tag.address + count);
            if (last.type == type && last.period == period && tag.address <= last.start + last.count
                    && end - last.start <= limit) {
                last.count = end - last.start;
                last.tags.append(tag);
                continue;
            }
        }
        m_blocks.append(Block{type, tag.address, count, period, 0, false, {tag}});
    }
}

void ModbusDriver::start()
{
    m_running = true;
    m_clock.start();
    connectDevice();
}

void ModbusDriver::stop()
{
    m_running = false;
    m_tick.stop();
    m_reconnect.stop();
    m_client.disconnectDevice();
}

void ModbusDriver::connectDevice()
{
    if (!m_running || m_client.state() != QModbusDevice::UnconnectedState)
        return;
    m_connectTimeout.start();
    if (!m_client.connectDevice()) {
        m_connectTimeout.stop();
        setState(Reconnecting);
        m_reconnect.start();
    }
}

void ModbusDriver::onClientState(QModbusDevice::State state)
{
    if (state == QModbusDevice::ConnectedState) {
        m_connectTimeout.stop();
        m_timeouts = 0;
        m_busy = false;
        for (Block &block : m_blocks)
            block.due = 0;
        setState(Online);
        m_tick.start();
    } else if (state == QModbusDevice::UnconnectedState) {
        m_connectTimeout.stop();
        m_tick.stop();
        //断线期间的写操作不能在重连后补发
        if (m_writing)
            finishWrite(m_writing, "通讯中断, 无法确认是否写入");
        while (!m_writes.isEmpty())
            finishWrite(m_writes.dequeue().id, "设备离线");
        for (const TagDef &tag : m_tags)
            emit tagBad(tag.name, QualityOffline);
        if (m_running) {
            setState(Reconnecting);
            m_reconnect.start();
        } else {
            setState(Offline);
        }
    }
}

void ModbusDriver::setState(State state)
{
    if (m_state == state)
        return;
    m_state = state;
    emit stateChanged(state);
}

QString ModbusDriver::write(const QString &name, double raw, int id)
{
    if (!m_tags.contains(name))
        return "标签不存在";
    const TagDef tag = m_tags.value(name);
    const QModbusDataUnit::RegisterType type = areaType(tag.area);
    if (type != QModbusDataUnit::Coils && type != QModbusDataUnit::HoldingRegisters)
        return "该数据区只读";
    if (m_client.state() != QModbusDevice::ConnectedState)
        return "设备离线";
    QVector<quint16> words;
    if (type == QModbusDataUnit::HoldingRegisters && tag.type != "Bool" && !encode(tag, raw, m_wordSwap, words))
        return "数值超出数据类型范围";

    m_writes.enqueue({tag, raw, id});
    pump();
    return QString();
}

void ModbusDriver::pump()
{
    if (m_busy || m_client.state() != QModbusDevice::ConnectedState)
        return;
    if (!m_writes.isEmpty()) {
        sendWrite(m_writes.dequeue());
        return;
    }
    const qint64 now = m_clock.elapsed();
    int next = -1;
    for (int i = 0; i < m_blocks.size(); ++i) {
        if (m_blocks[i].due <= now && (next < 0 || m_blocks[i].due < m_blocks[next].due))
            next = i;
    }
    if (next >= 0)
        read(next);
}

void ModbusDriver::read(int index)
{
    Block &block = m_blocks[index];
    block.due = m_clock.elapsed() + block.period;
    ++m_requests;
    QModbusReply *reply = m_client.sendReadRequest(QModbusDataUnit(block.type, block.start, quint16(block.count)), m_unit);
    if (!reply) {
        ++m_errors;
        return;
    }
    m_busy = true;
    connect(reply, &QModbusReply::finished, this, [this, reply, index]() {
        Block &block = m_blocks[index];
        const bool ok = reply->error() == QModbusDevice::NoError;
        block.bad = !ok;
        if (ok) {
            const QModbusDataUnit unit = reply->result();
            for (const TagDef &tag : block.tags) {
                const int at = tag.address - block.start;
                if (isBitArea(block.type))
                    emit valueRead(tag.name, unit.value(at) ? 1 : 0);
                else
                    emit valueRead(tag.name, decode(tag, unit.values().mid(at, registerCount(tag.type)), m_wordSwap));
            }
        } else {
            const bool address = reply->error() == QModbusDevice::ProtocolError
                    && reply->rawResult().exceptionCode() == QModbusPdu::IllegalDataAddress;
            if (address && block.tags.size() > 1) {
                splitBlock(index);
            } else {
                const int quality = address ? QualityAddress
                        : reply->error() == QModbusDevice::ProtocolError ? QualityDevice : QualityOffline;
                for (const TagDef &tag : block.tags)
                    emit tagBad(tag.name, quality);
            }
        }
        finished(reply);
    });
}

//合并读取时一个非法地址会让整块失败, 对半拆开直到只剩有问题的标签
void ModbusDriver::splitBlock(int index)
{
    const Block whole = m_blocks[index];
    const int half = whole.tags.size() / 2;
    Block parts[2] = {whole, whole};
    parts[0].tags = whole.tags.mid(0, half);
    parts[1].tags = whole.tags.mid(half);
    for (Block &part : parts) {
        part.start = part.tags.first().address;     //标签已按地址排序
        int end = part.start;
        for (const TagDef &tag : part.tags)
            end = qMax(end, tag.address + (isBitArea(part.type) ? 1 : registerCount(tag.type)));
        part.count = end - part.start;
        part.due = 0;
    }
    m_blocks[index] = parts[0];
    m_blocks.append(parts[1]);
}

//写入后立即回读所在的块
void ModbusDriver::refresh(const QString &tag)
{
    for (Block &block : m_blocks) {
        if (std::any_of(block.tags.cbegin(), block.tags.cend(), [&tag](const TagDef &t) { return t.name == tag; }))
            block.due = 0;
    }
}

void ModbusDriver::finishWrite(int id, const QString &error)
{
    if (id == m_writing)
        m_writing = 0;
    emit writeFinished(id, error);
}

void ModbusDriver::sendWrite(const Write &write)
{
    const TagDef &tag = write.tag;
    const QModbusDataUnit::RegisterType type = areaType(tag.area);
    m_writing = write.id;

    if (type == QModbusDataUnit::Coils) {
        sendUnit(write, QModbusDataUnit(type, tag.address, QVector<quint16>{quint16(write.raw != 0)}));
    } else if (tag.type != "Bool") {
        QVector<quint16> words;
        encode(tag, write.raw, m_wordSwap, words);
        sendUnit(write, QModbusDataUnit(type, tag.address, words));
    } else {
        //寄存器中的位: 先读出原值再改写
        ++m_requests;
        QModbusReply *reply = m_client.sendReadRequest(QModbusDataUnit(type, tag.address, quint16(1)), m_unit);
        if (!reply) {
            ++m_errors;
            finishWrite(write.id, m_client.errorString());
            return;
        }
        m_busy = true;
        connect(reply, &QModbusReply::finished, this, [this, reply, write, type]() {
            if (reply->error() != QModbusDevice::NoError) {
                if (m_writing == write.id)
                    finishWrite(write.id, reply->errorString());
                finished(reply);
                return;
            }
            const int bit = write.tag.bit;
            quint16 word = reply->result().value(0);
            word = write.raw != 0 ? quint16(word | (1u << bit)) : quint16(word & ~(1u << bit));
            reply->deleteLater();
            m_busy = false;
            sendUnit(write, QModbusDataUnit(type, write.tag.address, QVector<quint16>{word}));
        });
    }
}

void ModbusDriver::sendUnit(const Write &write, const QModbusDataUnit &unit)
{
    ++m_requests;
    QModbusReply *reply = m_client.sendWriteRequest(unit, m_unit);
    if (!reply) {
        ++m_errors;
        finishWrite(write.id, m_client.errorString());
        return;
    }
    m_busy = true;
    connect(reply, &QModbusReply::finished, this, [this, reply, write]() {
        const bool ok = reply->error() == QModbusDevice::NoError;
        if (ok)
            refresh(write.tag.name);
        //断线时可能已经按失败处理过
        if (m_writing == write.id)
            finishWrite(write.id, ok ? QString() : reply->errorString());
        finished(reply);
    });
}

void ModbusDriver::finished(QModbusReply *reply)
{
    reply->deleteLater();
    m_busy = false;

    const QModbusDevice::Error error = reply->error();
    if (error != QModbusDevice::NoError)
        ++m_errors;
    m_timeouts = error == QModbusDevice::TimeoutError ? m_timeouts + 1 : 0;

    if (m_client.state() != QModbusDevice::ConnectedState)
        return;
    //连续超时认为链路已断
    if (m_timeouts >= 3) {
        m_client.disconnectDevice();
        return;
    }
    const bool faulty = std::any_of(m_blocks.cbegin(), m_blocks.cend(), [](const Block &b) { return b.bad; });
    setState(faulty ? Faulty : Online);
    QTimer::singleShot(0, this, &ModbusDriver::pump);
}
