#include "engine.h"
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPluginLoader>
#include <cmath>
#include "projectdb.h"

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
    connect(&m_alarms, &Alarms::logged, this, [this](const QString &user, const QString &text) { log("报警", text, user); });
    connect(&m_alarms, &Alarms::changed, this, [this]() { emit alarmsChanged(m_alarms.list(), m_alarms.unacked()); });
    connect(&m_alarms, &Alarms::raised, this, &Engine::alarmRaised);
    m_clock.start();
}

Engine::~Engine()
{
    stop();
}

void Engine::log(const QString &category, const QString &text, const QString &user)
{
    m_storage->log(category, user, text);
}

bool Engine::load(const QString &path, const QString &pluginDir)
{
    //加载完就关闭工程文件, 运行期间不占用
    ProjectDb project;
    if (!project.open(path)) {
        m_error = project.error();
        return false;
    }
    loadTags(project);
    loadAlarms(project);
    loadDevices(project, pluginDir);

    const int days = project.meta("historyDays").toInt();
    m_storage.reset(new Storage(ProjectDb::historyPath(path), days > 0 ? days : 90));
    connect(m_storage.get(), &Storage::failed, this, &Engine::failed);
    return true;
}

void Engine::loadTags(const ProjectDb &project)
{
    for (const ProjectDb::Row &row : project.read("tag")) {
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
        def.unit = text(map, "unit");

        m_order.append(def.name);
        m_tags.insert(def.name, tag);
    }
}

void Engine::loadAlarms(const ProjectDb &project)
{
    for (const ProjectDb::Row &row : project.read("alarm")) {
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
            qWarning() << "报警" << rule.name << "引用了不存在的变量" << tag;
    }
}

void Engine::loadDevices(const ProjectDb &project, const QString &pluginDir)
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

    for (const ProjectDb::Row &row : project.read("device")) {
        Device device;
        device.name = row.name;
        const QVariantMap config = parse(row.data);
        const QString protocol = text(config, "protocol", "Modbus TCP");
        if (DriverPlugin *plugin = plugins.value(protocol)) {
            device.driver = plugin->create(config, tags.take(device.name), this);
            connect(device.driver, SIGNAL(stateChanged(int)), this, SLOT(onDriverState(int)));
            connect(device.driver, SIGNAL(valueRead(QString,double)), this, SLOT(onValueRead(QString,double)));
            connect(device.driver, SIGNAL(tagBad(QString,int)), this, SLOT(onTagBad(QString,int)));
            connect(device.driver, SIGNAL(writeFinished(int,QString)), this, SLOT(onWriteFinished(int,QString)));
        } else {
            qWarning() << "设备" << device.name << "没有可用的驱动:" << protocol;
            device.state = "异常";
            for (const TagDef &def : tags.take(device.name))
                m_tags[def.name].quality = QualityConfig;
        }
        m_devices.append(device);
    }
    for (auto it = tags.cbegin(); it != tags.cend(); ++it) {
        qWarning() << it->size() << "个变量引用了不存在的设备" << it.key();
        for (const TagDef &def : *it)
            m_tags[def.name].quality = QualityConfig;
    }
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
    //相同周期的变量共用一个定时器
    for (auto it = periodic.cbegin(); it != periodic.cend(); ++it) {
        QTimer *timer = new QTimer(this);
        const QStringList names = it.value();
        connect(timer, &QTimer::timeout, this, [this, names]() {
            const qint64 now = QDateTime::currentMSecsSinceEpoch();
            for (const QString &name : names) {
                const Tag &tag = m_tags[name];
                if (tag.good())
                    m_storage->add(name, now, tag.value);
            }
        });
        timer->start(it.key());
        m_periodic.append(timer);
    }
    QTimer *stale = new QTimer(this);
    connect(stale, &QTimer::timeout, this, &Engine::checkStale);
    stale->start(1000);
    m_periodic.append(stale);

    for (const Device &device : m_devices) {
        if (device.driver)
            device.driver->start();
    }
    m_running = true;
    log("系统", "运行引擎启动");
}

void Engine::stop()
{
    if (!m_running)
        return;
    m_running = false;
    qDeleteAll(m_periodic);
    m_periodic.clear();
    for (Tag &tag : m_tags) {
        if (tag.good())
            markGap(tag);
    }
    for (Device &device : m_devices) {
        if (device.driver) {
            device.driver->disconnect(this);
            device.driver->stop();
        }
    }
    for (int id : m_writes.keys())
        onWriteFinished(id, "程序退出, 无法确认是否写入");
    log("系统", "运行引擎停止");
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
    emit devicesChanged(devices());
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
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    {
        QWriteLocker lock(&m_lock);
        if (!tag.good() || std::abs(value - tag.value) > tag.def.deadband)
            tag.value = value;
        tag.quality = QualityGood;
        tag.time = now;
        tag.updated = m_clock.elapsed();
    }
    if (tag.def.history == "变化" && (!tag.hasStored || std::abs(value - tag.stored) > tag.def.deadband)) {
        tag.hasStored = true;
        tag.stored = value;
        m_storage->add(name, now, value);
    }
    //死区只影响显示和存储, 报警按实际值判断
    m_alarms.check(name, value);
}

void Engine::onTagBad(const QString &name, int quality)
{
    auto it = m_tags.find(name);
    if (it == m_tags.end() || it->quality == quality)
        return;
    const bool wasGood = it->good();
    {
        QWriteLocker lock(&m_lock);
        it->quality = quality;
    }
    if (wasGood)
        markGap(*it);
}

//驱动没有报错但很久没有新数据, 不能继续当作当前值
void Engine::checkStale()
{
    const qint64 now = m_clock.elapsed();
    for (const Tag &tag : qAsConst(m_tags)) {
        if (tag.good() && !tag.def.device.isEmpty() && now - tag.updated > qMax(5000, 5 * tag.def.period))
            onTagBad(tag.def.name, QualityStale);
    }
}

TagState Engine::state(const QString &name) const
{
    TagState state;
    QReadLocker lock(&m_lock);
    const auto it = m_tags.constFind(name);
    if (it != m_tags.constEnd()) {
        state.quality = it->quality;
        state.time = it->time;
        if (it->good())
            state.value = it->value;
    }
    return state;
}

const TagDef *Engine::definition(const QString &name) const
{
    const auto it = m_tags.constFind(name);
    return it != m_tags.constEnd() ? &it->def : nullptr;
}

//空值表示数据中断, 曲线在此断开
void Engine::markGap(Tag &tag)
{
    if (tag.def.history == "不存储")
        return;
    tag.hasStored = false;
    m_storage->add(tag.def.name, QDateTime::currentMSecsSinceEpoch(), qQNaN());
}

void Engine::onWriteFinished(int id, const QString &error)
{
    if (!m_writes.contains(id))
        return;
    const Write write = m_writes.take(id);
    if (!error.isEmpty())
        log("操作", write.text + " 失败: " + error, write.user);
    else if (write.logged)
        log("操作", write.text, write.user);
    emit writeFinished(id, write.tag, error);
}

QString Engine::write(const QString &name, const QVariant &input, const QString &user, bool automatic, int id)
{
    auto it = m_tags.find(name);
    if (it == m_tags.end())
        return "变量不存在: " + name;
    if (!it->def.writable)
        return name + " 是只读变量";

    bool ok = false;
    double value = input.type() == QVariant::Bool ? double(input.toBool()) : input.toString().trimmed().toDouble(&ok);
    if ((!ok && input.type() != QVariant::Bool) || !std::isfinite(value))
        return "不是有效的数值";
    if (it->def.type == "Bool")
        value = value != 0;

    //周期脚本反复写同一个值时不重复记录
    m_writes.insert(id, {name, user, QString(automatic ? "脚本写入 %1 = %2" : "写入 %1 = %2").arg(name).arg(value),
                         !automatic || !it->good() || it->value != value});
    if (it->def.device.isEmpty()) {
        apply(*it, value);
        onWriteFinished(id, QString());
        return QString();
    }
    QString error = "设备不存在: " + it->def.device;
    for (const Device &device : m_devices) {
        if (device.name == it->def.device && device.driver) {
            const double raw = it->def.type == "Bool" ? value : (value - it->def.offset) / it->def.scale;
            error = device.driver->write(name, raw, id);
        }
    }
    if (!error.isEmpty()) {
        const Write write = m_writes.take(id);
        log("操作", write.text + " 失败: " + error, user);
    }
    return error;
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
