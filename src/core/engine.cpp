#include "engine.h"
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPluginLoader>
#include <QTextStream>
#include <QUrl>
#include <cmath>

static QVariantMap parse(const QString &json)
{
    return QJsonDocument::fromJson(json.toUtf8()).object().toVariantMap();
}

//表格编辑器和 CSV 导入的数值可能是字符串
static double number(const QVariantMap &map, const QString &key, double fallback)
{
    bool ok = false;
    const double value = map.value(key).toString().toDouble(&ok);
    return ok ? value : fallback;
}

static QString text(const QVariantMap &map, const QString &key, const QString &fallback = QString())
{
    const QString value = map.value(key).toString();
    return value.isEmpty() ? fallback : value;
}

Engine::Engine(QObject *parent) : QObject(parent)
{
    qRegisterMetaType<TagItem *>();     //tag() 的返回值给 QML 用
    m_flush.setInterval(1000);
    connect(&m_flush, &QTimer::timeout, this, [this]() {
        m_history.flush();
        m_history.cleanup(m_keepDays);
    });
    connect(&m_alarms, &Alarms::logged, this, [this](const QString &text) { log("报警", text); });
    connect(&m_users, &Users::logged, this, [this](const QString &user, const QString &text) {
        m_history.log("登录", user, text);
    });
}

Engine::~Engine()
{
    stop();
}

void Engine::log(const QString &category, const QString &text)
{
    m_history.log(category, m_users.name(), text);
}

bool Engine::load(const QString &project, const QString &pluginDir)
{
    if (!m_project.open(project))
        return false;
    loadTags();
    loadAlarms();
    for (const ProjectDb::Row &row : m_project.read("user"))
        m_users.add(parse(row.data));
    loadDevices(pluginDir);

    const int days = m_project.meta("historyDays").toInt();
    if (days > 0)
        m_keepDays = days;
    return true;
}

void Engine::loadTags()
{
    for (const ProjectDb::Row &row : m_project.read("tag")) {
        const QVariantMap map = parse(row.data);
        Tag tag;
        TagDef &def = tag.def;
        def.name = text(map, "name");
        if (def.name.isEmpty() || m_tags.contains(def.name))
            continue;
        def.type = text(map, "type", def.type);
        def.device = text(map, "device");
        def.area = text(map, "area", def.area);
        def.address = qBound(0, int(number(map, "address", 0)), 65535);
        def.bit = qBound(0, int(number(map, "bit", 0)), 15);
        def.period = qMax(20, int(number(map, "period", 1000)));
        def.writable = text(map, "access", "读写") != "只读";
        def.scale = number(map, "scale", 1);
        if (def.scale == 0)
            def.scale = 1;
        def.offset = number(map, "offset", 0);
        def.deadband = number(map, "deadband", 0);
        def.history = text(map, "history", def.history);
        def.historyPeriod = qMax(100, int(number(map, "historyPeriod", 1000)));
        tag.unit = text(map, "unit");

        m_order.append(def.name);
        m_tags.insert(def.name, tag);
    }
}

void Engine::loadAlarms()
{
    for (const ProjectDb::Row &row : m_project.read("alarm")) {
        const QVariantMap map = parse(row.data);
        const QString tag = text(map, "tag");
        const QString type = text(map, "type", "高限");
        AlarmRule rule;
        rule.name = text(map, "name");
        rule.type = type.contains("高") ? AlarmRule::High : type.contains("低") ? AlarmRule::Low : AlarmRule::State;
        rule.level = text(map, "level", "一般");
        rule.message = text(map, "message", rule.name);
        rule.script = text(map, "script");
        rule.limit = number(map, "limit", 0);
        rule.deadband = qAbs(number(map, "deadband", 0));
        if (m_tags.contains(tag))
            m_alarms.addRule(tag, rule);
        else
            qWarning() << "报警" << rule.name << "引用了不存在的标签" << tag;
    }
}

void Engine::loadDevices(const QString &pluginDir)
{
    QHash<QString, DriverPlugin *> plugins;
    const QDir dir(pluginDir);
    for (const QString &file : dir.entryList(QDir::Files)) {
        QPluginLoader loader(dir.absoluteFilePath(file));
        if (DriverPlugin *plugin = qobject_cast<DriverPlugin *>(loader.instance()))
            plugins.insert(plugin->protocol(), plugin);
    }

    QHash<QString, QVector<TagDef>> tags;
    for (const QString &name : m_order) {
        const TagDef &def = m_tags[name].def;
        if (!def.device.isEmpty())
            tags[def.device].append(def);
    }

    for (const ProjectDb::Row &row : m_project.read("device")) {
        Device device;
        device.name = row.name;
        const QVariantMap config = parse(row.data);
        const QString protocol = text(config, "protocol", "Modbus TCP");
        if (DriverPlugin *plugin = plugins.value(protocol)) {
            device.driver = plugin->create(config, tags.take(device.name), this);
            connect(device.driver, SIGNAL(stateChanged(int)), this, SLOT(onDriverState(int)));
            connect(device.driver, SIGNAL(valueRead(QString,double)), this, SLOT(onValueRead(QString,double)));
            connect(device.driver, SIGNAL(tagBad(QString)), this, SLOT(onTagBad(QString)));
            connect(device.driver, SIGNAL(writeFailed(QString,QString)), this, SLOT(onWriteFailed(QString,QString)));
        } else {
            qWarning() << "设备" << device.name << "没有可用的驱动:" << protocol;
            device.state = "异常";
            tags.remove(device.name);
        }
        m_devices.append(device);
    }
    for (auto it = tags.cbegin(); it != tags.cend(); ++it)
        qWarning() << it->size() << "个标签引用了不存在的设备" << it.key();
}

void Engine::start()
{
    QMap<int, QStringList> periodic;
    for (const QString &name : m_order) {
        Tag &tag = m_tags[name];
        //内存变量初始为 0
        if (tag.def.device.isEmpty())
            apply(tag, 0);
        if (tag.def.history == "周期")
            periodic[tag.def.historyPeriod].append(name);
    }
    //相同周期的标签共用一个定时器
    for (auto it = periodic.cbegin(); it != periodic.cend(); ++it) {
        QTimer *timer = new QTimer(this);
        const QStringList names = it.value();
        connect(timer, &QTimer::timeout, this, [this, names]() {
            const qint64 now = QDateTime::currentMSecsSinceEpoch();
            for (const QString &name : names) {
                const Tag &tag = m_tags[name];
                if (tag.good)
                    m_history.add(name, now, tag.value);
            }
        });
        timer->start(it.key());
        m_periodic.append(timer);
    }
    for (const Device &device : m_devices) {
        if (device.driver)
            device.driver->start();
    }
    m_flush.start();
    log("系统", "运行引擎启动");
}

void Engine::stop()
{
    if (!m_flush.isActive())
        return;
    m_flush.stop();
    qDeleteAll(m_periodic);
    m_periodic.clear();
    for (Tag &tag : m_tags) {
        if (tag.good)
            markGap(tag);
    }
    for (Device &device : m_devices) {
        if (device.driver) {
            device.driver->disconnect(this);
            device.driver->stop();
        }
    }
    log("系统", "运行引擎停止");
    m_history.flush();
}

void Engine::onDriverState(int state)
{
    static const char *const names[] = {"离线", "在线", "重连中", "异常"};
    for (Device &device : m_devices) {
        if (device.driver != sender())
            continue;
        device.state = QString::fromUtf8(names[qBound(0, state, 3)]);
        log("通讯", device.name + " " + device.state);
        AlarmRule rule;
        rule.name = "通讯:" + device.name;
        rule.level = "严重";
        rule.message = device.name + " 通讯中断";
        m_alarms.set(rule, state == Driver::Offline || state == Driver::Reconnecting);
    }
    emit devicesChanged();
}

void Engine::onValueRead(const QString &name, double raw)
{
    auto it = m_tags.find(name);
    if (it != m_tags.end())
        apply(*it, it->def.type == "Bool" ? raw : raw * it->def.scale + it->def.offset);
}

void Engine::apply(Tag &tag, double value)
{
    const QString name = tag.def.name;
    const bool changed = !tag.good || std::abs(value - tag.value) > tag.def.deadband;
    tag.good = true;
    if (changed)
        tag.value = value;
    if (tag.def.history == "变化" && (!tag.hasStored || std::abs(value - tag.stored) > tag.def.deadband)) {
        tag.hasStored = true;
        tag.stored = value;
        m_history.add(name, QDateTime::currentMSecsSinceEpoch(), value);
    }
    if (changed && tag.item)
        tag.item->setValue(value);
    //死区只影响显示和存储, 报警按实际值判断
    m_alarms.check(name, value);
}

void Engine::onTagBad(const QString &name)
{
    auto it = m_tags.find(name);
    if (it == m_tags.end() || !it->good)
        return;
    it->good = false;
    markGap(*it);
    if (it->item)
        it->item->setValue(QVariant());
}

QVariant Engine::value(const QString &name) const
{
    const auto it = m_tags.constFind(name);
    return it != m_tags.constEnd() && it->good ? QVariant(it->value) : QVariant();
}

TagItem *Engine::tag(const QString &name)
{
    auto it = m_tags.find(name);
    if (it == m_tags.end())
        return nullptr;
    if (!it->item)
        it->item = new TagItem(value(name), it->unit, this);
    return it->item;
}

//空值表示数据中断, 曲线在此断开
void Engine::markGap(Tag &tag)
{
    if (tag.def.history == "不存储")
        return;
    tag.hasStored = false;
    m_history.add(tag.def.name, QDateTime::currentMSecsSinceEpoch(), qQNaN());
}

void Engine::onWriteFailed(const QString &tag, const QString &error)
{
    log("操作", QString("写入 %1 失败: %2").arg(tag, error));
    emit failed(QString("写入 %1 失败: %2").arg(tag, error));
}

QString Engine::write(const QString &name, const QVariant &input, bool automatic)
{
    auto it = m_tags.find(name);
    if (it == m_tags.end())
        return "标签不存在: " + name;
    if (!automatic && !m_users.canOperate())
        return "权限不足, 请先登录";
    if (!it->def.writable)
        return name + " 是只读标签";

    bool ok = false;
    double value = input.type() == QVariant::Bool ? double(input.toBool()) : input.toString().trimmed().toDouble(&ok);
    if ((!ok && input.type() != QVariant::Bool) || !std::isfinite(value))
        return "不是有效的数值";
    if (it->def.type == "Bool")
        value = value != 0;

    //周期脚本反复写同一个值时不重复记录
    if (!automatic || !it->good || it->value != value)
        log("操作", QString(automatic ? "脚本写入 %1 = %2" : "写入 %1 = %2").arg(name).arg(value));
    if (it->def.device.isEmpty()) {
        apply(*it, value);
        return QString();
    }
    for (const Device &device : m_devices) {
        if (device.name == it->def.device && device.driver) {
            const double raw = it->def.type == "Bool" ? value : (value - it->def.offset) / it->def.scale;
            return device.driver->write(name, raw);
        }
    }
    return "设备不存在: " + it->def.device;
}

QVariantList Engine::history(const QString &tag, double from, double to, int maxPoints)
{
    return m_history.query(tag, qint64(from), qint64(to), maxPoints, true);
}

bool Engine::exportHistory(const QStringList &tags, double from, double to, const QUrl &url)
{
    QFile file(url.toLocalFile());
    if (!file.open(QIODevice::WriteOnly))
        return false;
    QTextStream out(&file);
    out.setCodec("UTF-8");
    out.setGenerateByteOrderMark(true);
    out << "时间,标签,值\n";
    for (const QString &tag : tags) {
        //导出原始数据, 不做抽稀
        for (const QVariant &point : m_history.query(tag, qint64(from), qint64(to), 2000000000)) {
            const QVariantList pair = point.toList();
            if (!pair[1].isValid())
                continue;
            out << QDateTime::fromMSecsSinceEpoch(pair[0].toLongLong()).toString("yyyy-MM-dd hh:mm:ss.zzz")
                << ",\"" << QString(tag).replace('"', "\"\"") << "\"," << pair[1].toDouble() << "\n";
        }
    }
    return true;
}

QVariantList Engine::logs(const QString &category, int limit)
{
    return m_history.logs(category, limit);
}

QVariantList Engine::devices() const
{
    QVariantList result;
    for (const Device &device : m_devices)
        result.append(QVariantMap{{"name", device.name}, {"state", device.state}});
    return result;
}

QString Engine::statistics() const
{
    QStringList result;
    for (const Device &device : m_devices) {
        if (device.driver)
            result.append(QString("%1: 请求 %2, 异常 %3").arg(device.name)
                          .arg(device.driver->requestCount()).arg(device.driver->errorCount()));
    }
    return result.join("    ");
}
