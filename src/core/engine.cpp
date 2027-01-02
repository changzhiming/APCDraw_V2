#include "engine.h"
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPluginLoader>
#include <QRegularExpression>
#include <QSet>
#include <cmath>
#include "projectdb.h"

static QJsonObject parseObject(const QString &json)
{
    return QJsonDocument::fromJson(json.toUtf8()).object();
}

//表格编辑器和 CSV 导入的数值可能是字符串
static double number(const QJsonObject &obj, QLatin1String key, double fallback)
{
    const QJsonValue v = obj.value(key);
    if (v.isDouble())
        return v.toDouble();
    if (v.isString()) {
        bool ok = false;
        const double value = v.toString().toDouble(&ok);
        return ok ? value : fallback;
    }
    return fallback;
}

static QString text(const QJsonObject &obj, QLatin1String key, const QString &fallback = QString())
{
    const QString value = obj.value(key).toString();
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
    loadTasks(project);     //会写日志, 放在 m_storage 之后
    return true;
}

void Engine::loadTags(const ProjectDb &project)
{
    const QVector<ProjectDb::Row> rows = project.read("tag");
    m_tags.reserve(rows.size());
    m_order.reserve(rows.size());
    for (const ProjectDb::Row &row : rows) {
        const QJsonObject obj = parseObject(row.data);
        Tag tag;
        TagDef &def = tag.def;
        def.name = text(obj, QLatin1String("name"));
        if (def.name.isEmpty() || m_tags.contains(def.name))
            continue;
        def.type = text(obj, QLatin1String("type"), def.type);
        def.device = text(obj, QLatin1String("device"));
        def.area = text(obj, QLatin1String("area"), def.area);
        def.address = qBound(0, int(number(obj, QLatin1String("address"), 0)), 65535);
        def.bit = qBound(0, int(number(obj, QLatin1String("bit"), 0)), 15);
        def.period = qMax(20, int(number(obj, QLatin1String("period"), 1000)));
        def.writable = text(obj, QLatin1String("access"), QStringLiteral("读写")) != QStringLiteral("只读");
        tag.read.text = text(obj, QLatin1String("readExpr")).trimmed();
        tag.write.text = text(obj, QLatin1String("writeExpr")).trimmed();
        tag.retain = obj.value(QLatin1String("retain")).toVariant().toBool();
        //旧工程的换算系数和偏移, 转成公式
        double scale = number(obj, QLatin1String("scale"), 1);
        if (scale == 0)
            scale = 1;
        const double offset = number(obj, QLatin1String("offset"), 0);
        if (tag.read.empty() && tag.write.empty() && !def.device.isEmpty() && def.type != "Bool"
                && (scale != 1 || offset != 0)) {
            const QString k = QString::number(scale, 'g', 17), b = QString::number(offset, 'g', 17);
            tag.read.text = QStringLiteral("{值} * %1 + %2").arg(k, b);
            tag.write.text = QStringLiteral("({值} - %2) / %1").arg(k, b);
        }
        def.deadband = number(obj, QLatin1String("deadband"), 0);
        def.history = text(obj, QLatin1String("history"), def.history);
        def.historyPeriod = qMax(100, int(number(obj, QLatin1String("historyPeriod"), 1000)));
        def.unit = text(obj, QLatin1String("unit"));

        m_order.append(def.name);
        m_tags.insert(def.name, std::move(tag));
    }
    compileFormulas();
}

void Engine::compile(Formula &formula)
{
    static const QRegularExpression reference(QStringLiteral("\\{([^{}]*)\\}"));
    if (formula.empty())
        return;
    QString body;
    qsizetype end = 0;
    for (auto it = reference.globalMatch(formula.text); it.hasNext();) {
        const QRegularExpressionMatch match = it.next();
        body += formula.text.mid(end, match.capturedStart() - end) + QString("v[%1]").arg(formula.refs.size());
        formula.refs.append(match.captured(1).trimmed());
        end = match.capturedEnd();
    }
    body += formula.text.mid(end);
    formula.function = m_js.evaluate("(function(v){\"use strict\";return (" + body + "\n)})");
    if (!formula.function.isCallable())
        qWarning() << "公式写法错误:" << formula.text;
}

void Engine::compileFormulas()
{
    for (const QString &name : std::as_const(m_order)) {
        Tag &tag = m_tags[name];
        compile(tag.read);
        compile(tag.write);
        for (const QString &ref : std::as_const(tag.read.refs)) {
            auto source = m_tags.find(ref);
            if (source != m_tags.end() && !source->dependents.contains(name))
                source->dependents.append(name);
        }
    }
    //去掉循环引用, 否则会无限递归
    for (const QString &name : std::as_const(m_order)) {
        QStringList pending = m_tags[name].dependents;
        QSet<QString> seen;
        while (!pending.isEmpty()) {
            const QString next = pending.takeLast();
            if (next == name) {
                qWarning() << "变量" << name << "的显示公式循环引用";
                m_tags[name].read.function = QJSValue();
                break;
            }
            if (!seen.contains(next)) {
                seen.insert(next);
                pending += m_tags[next].dependents;
            }
        }
    }
}

bool Engine::evaluate(const Formula &formula, double self, double &result, int &quality)
{
    quality = QualityFormula;
    if (!formula.function.isCallable())
        return false;
    QJSValue values = m_js.newArray(quint32(formula.refs.size()));
    for (int i = 0; i < formula.refs.size(); ++i) {
        const QString &ref = formula.refs[i];
        if (ref == QStringLiteral("值")) {
            values.setProperty(quint32(i), self);
            continue;
        }
        const auto it = m_tags.constFind(ref);
        if (it == m_tags.constEnd())
            return false;
        if (!it->good()) {
            quality = it->quality;
            return false;
        }
        values.setProperty(quint32(i), it->value);
    }
    const QJSValue output = QJSValue(formula.function).call({values});
    if (!output.isNumber() && !output.isBool())
        return false;
    result = output.toNumber();
    return std::isfinite(result);
}

//按显示公式计算当前值; 引用的变量无效时本变量同样无效
void Engine::compute(Tag &tag)
{
    if (tag.computing)
        return;
    if (!tag.def.device.isEmpty()
            && (!tag.hasRaw || m_clock.elapsed() - tag.updated > qMax(5000, 5 * tag.def.period)))
        return;
    tag.computing = true;
    double result = 0;
    int quality = QualityFormula;
    if (evaluate(tag.read, tag.raw, result, quality))
        apply(tag, result);
    else
        setBad(tag, quality);
    tag.computing = false;
}

void Engine::updateDependents(const Tag &tag)
{
    for (const QString &name : tag.dependents)
        compute(m_tags[name]);
}

void Engine::loadAlarms(const ProjectDb &project)
{
    for (const ProjectDb::Row &row : project.read("alarm")) {
        const QJsonObject obj = parseObject(row.data);
        const QString tag = text(obj, QLatin1String("tag"));
        const QString type = text(obj, QLatin1String("type"), QStringLiteral("高限"));
        AlarmRule rule;
        rule.name = text(obj, QLatin1String("name"));
        rule.type = type.contains(QStringLiteral("高")) ? AlarmRule::High
                  : type.contains(QStringLiteral("低")) ? AlarmRule::Low : AlarmRule::State;
        rule.level = text(obj, QLatin1String("level"), QStringLiteral("一般"));
        rule.message = text(obj, QLatin1String("message"), rule.name);
        rule.script = text(obj, QLatin1String("script"));
        rule.limit = number(obj, QLatin1String("limit"), 0);
        rule.deadband = qAbs(number(obj, QLatin1String("deadband"), 0));
        if (m_tags.contains(tag))
            m_alarms.addRule(tag, rule);
        else
            qWarning() << "报警" << rule.name << "引用了不存在的变量" << tag;
    }
}

void Engine::loadTasks(const ProjectDb &project)
{
    const auto list = [](const QJsonObject &obj, const char *key) {
        return QJsonDocument::fromJson(obj.value(QLatin1String(key)).toString().toUtf8()).array();
    };
    const auto formula = [this](const QJsonObject &obj, const char *key) {
        Formula result;
        result.text = obj.value(QLatin1String(key)).toVariant().toString().trimmed();
        compile(result);
        return result;
    };
    for (const ProjectDb::Row &row : project.read("task")) {
        const QJsonObject obj = parseObject(row.data);
        if (text(obj, QLatin1String("state")) == QStringLiteral("停用"))
            continue;
        Task task;
        task.name = text(obj, QLatin1String("name"));
        task.any = text(obj, QLatin1String("join")) == QStringLiteral("任一满足");
        task.extra = formula(obj, "extra");
        task.deadband = qAbs(number(obj, QLatin1String("deadband"), 0));
        task.period = qMax(50, int(number(obj, QLatin1String("period"), 1000)));
        task.hold = qMax(0, int(number(obj, QLatin1String("hold"), 0)));
        const QString mode = text(obj, QLatin1String("mode"));
        task.mode = mode == QStringLiteral("满足期间保持") ? Task::Keep
                  : mode == QStringLiteral("每个周期都写") ? Task::Always : Task::Once;
        bool valid = true;
        for (const QJsonValue &item : list(obj, "conditions")) {
            const QJsonObject source = item.toObject();
            TaskCondition condition;
            condition.tag = text(source, QLatin1String("tag"));
            condition.compare = text(source, QLatin1String("compare"), QStringLiteral("大于"));
            condition.value = formula(source, "value");
            valid = valid && m_tags.contains(condition.tag);
            task.conditions.append(condition);
        }
        for (const QJsonValue &item : list(obj, "actions")) {
            const QJsonObject source = item.toObject();
            TaskAction action;
            action.tag = text(source, QLatin1String("tag"));
            action.on = formula(source, "on");
            action.off = formula(source, "off");
            valid = valid && m_tags.contains(action.tag);
            task.actions.append(action);
        }
        //少了条件会误动作, 整条任务不执行
        if (valid)
            m_tasks.append(task);
        else
            log("任务", task.name + " 引用了不存在的变量, 未执行");
    }
}

//返回 false 表示有变量读不到, 无法判断
bool Engine::checkTask(const Task &task, bool &met)
{
    const double band = task.active ? task.deadband : 0;
    int quality = QualityGood;
    bool known = true;
    met = !task.any || task.conditions.isEmpty();
    for (const TaskCondition &condition : task.conditions) {
        const Tag &source = m_tags[condition.tag];
        double limit = 0;
        if (!source.good() || !evaluate(condition.value, 0, limit, quality)) {
            known = false;
            continue;
        }
        const double value = source.value;
        const QString &compare = condition.compare;
        const bool equal = std::abs(value - limit) <= 1e-6;
        const bool result = compare == QStringLiteral("大于") ? value > limit - band
                          : compare == QStringLiteral("大于等于") ? value >= limit - band
                          : compare == QStringLiteral("小于") ? value < limit + band
                          : compare == QStringLiteral("小于等于") ? value <= limit + band
                          : compare == QStringLiteral("不等于") ? !equal : equal;
        //已能确定结果时, 其他条件读不到也没关系
        if (result == task.any) {
            met = task.any;
            known = true;
            break;
        }
    }
    if (!known)
        return false;
    if (met && !task.extra.empty()) {
        double result = 0;
        if (!evaluate(task.extra, 0, result, quality))
            return false;
        met = result != 0;
    }
    return true;
}

void Engine::runTask(Task &task)
{
    //读不到时保持原状态, 不当作成立或恢复
    bool met = false;
    if (!checkTask(task, met)) {
        task.since = -1;
        return;
    }
    int quality = QualityGood;

    const qint64 now = m_clock.elapsed();
    if (!met)
        task.since = -1;
    else if (task.since < 0)
        task.since = now;
    if (met != task.active && (!met || now - task.since >= task.hold)) {
        task.active = met;
        log("任务", task.name + (met ? " 条件满足" : " 条件恢复"));
        for (TaskAction &action : task.actions) {
            action.pending = met || !action.off.empty();
            action.rejected = false;
        }
    }

    for (TaskAction &action : task.actions) {
        const bool keep = task.active && task.mode != Task::Once;
        if ((!action.pending && !keep) || m_writes.contains(action.writeId))
            continue;
        const Tag &target = m_tags[action.tag];
        //设备离线时等恢复后再写
        if (!target.def.device.isEmpty() && !target.good())
            continue;
        double output = 0;
        if (!evaluate(task.active ? action.on : action.off, 0, output, quality))
            continue;
        if (!action.pending && task.mode == Task::Keep && target.good()
                && std::abs(target.value - (target.def.type == "Bool" ? double(output != 0) : output)) <= 1e-6)
            continue;
        action.pending = false;
        action.writeId = --m_taskWriteId;
        const QString error = write(action.tag, output, "任务:" + task.name, true, action.writeId);
        if (!error.isEmpty() && !action.rejected)
            log("任务", task.name + " 写入 " + action.tag + " 失败: " + error);
        action.rejected = !error.isEmpty();
    }
}

void Engine::loadDevices(const ProjectDb &project, const QString &pluginDir)
{
    QHash<QString, DriverPlugin *> plugins;
    const QDir dir(pluginDir);
    for (const QString &file : dir.entryList(QDir::Files)) {
        QPluginLoader loader(dir.absoluteFilePath(file));
        if (DriverPlugin *plugin = qobject_cast<DriverPlugin *>(loader.instance())) {
            for (const QString &protocol : plugin->protocols())
                plugins.insert(protocol, plugin);
        }
    }

    QHash<QString, QVector<TagDef>> tags;
    for (const QString &name : std::as_const(m_order)) {
        const TagDef &def = m_tags[name].def;
        if (!def.device.isEmpty())
            tags[def.device].append(def);
    }

    for (const ProjectDb::Row &row : project.read("device")) {
        Device device;
        device.name = row.name;
        const QJsonObject obj = parseObject(row.data);
        const QVariantMap config = obj.toVariantMap();
        const QString protocol = text(obj, QLatin1String("protocol"), QStringLiteral("Modbus TCP"));
        if (DriverPlugin *plugin = plugins.value(protocol)) {
            device.driver = plugin->create(config, tags.take(device.name), this);
            connect(device.driver, SIGNAL(stateChanged(int)), this, SLOT(onDriverState(int)));
            connect(device.driver, SIGNAL(valueRead(QString,double)), this, SLOT(onValueRead(QString,double)));
            connect(device.driver, SIGNAL(tagBad(QString,int)), this, SLOT(onTagBad(QString,int)));
            connect(device.driver, SIGNAL(writeFinished(int,QString)), this, SLOT(onWriteFinished(int,QString)));
        } else {
            qWarning() << "设备" << device.name << "没有可用的驱动:" << protocol;
            device.state = QStringLiteral("异常");
            for (const TagDef &def : tags.take(device.name))
                m_tags[def.name].quality = QualityConfig;
        }
        m_deviceIndex.insert(device.name, m_devices.size());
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
    const QHash<QString, double> retained = m_storage->retained();
    for (const QString &name : m_order) {
        Tag &tag = m_tags[name];
        //内存变量初始为 0, 退出保存的恢复上次的值
        if (tag.def.device.isEmpty() && tag.read.empty())
            apply(tag, tag.retain ? retained.value(name, 0) : 0);
    }
    for (const QString &name : m_order) {
        Tag &tag = m_tags[name];
        if (tag.def.device.isEmpty() && !tag.read.empty())
            compute(tag);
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
    for (Task &task : m_tasks) {
        QTimer *timer = new QTimer(this);
        connect(timer, &QTimer::timeout, this, [this, &task]() { runTask(task); });
        timer->start(task.period);
        m_periodic.append(timer);
    }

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
    if (it == m_tags.end())
        return;
    it->raw = raw;
    it->hasRaw = true;
    it->updated = m_clock.elapsed();
    if (it->read.empty())
        apply(*it, raw);
    else
        compute(*it);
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
    }
    if (tag.retain && tag.def.device.isEmpty() && tag.read.empty() && m_running)
        m_storage->retain(name, tag.value);
    if (tag.def.history == "变化" && (!tag.hasStored || std::abs(value - tag.stored) > tag.def.deadband)) {
        tag.hasStored = true;
        tag.stored = value;
        m_storage->add(name, now, value);
    }
    //死区只影响显示和存储, 报警按实际值判断
    m_alarms.check(name, value);
    updateDependents(tag);
}

void Engine::onTagBad(const QString &name, int quality)
{
    auto it = m_tags.find(name);
    if (it == m_tags.end())
        return;
    it->hasRaw = false;
    setBad(*it, quality);
}

void Engine::setBad(Tag &tag, int quality)
{
    if (tag.quality == quality)
        return;
    const bool wasGood = tag.good();
    {
        QWriteLocker lock(&m_lock);
        tag.quality = quality;
    }
    if (wasGood)
        markGap(tag);
    updateDependents(tag);
}

//驱动没有报错但很久没有新数据, 不能继续当作当前值
void Engine::checkStale()
{
    const qint64 now = m_clock.elapsed();
    for (const Tag &tag : std::as_const(m_tags)) {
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
    if (it->def.device.isEmpty() && !it->read.empty())
        return name + " 是公式计算的变量, 不能写入";

    bool ok = false;
    double value = 0;
    const int tid = input.typeId();
    if (tid == QMetaType::Bool) {
        value = double(input.toBool());
        ok = true;
    } else if (tid == QMetaType::Double || tid == QMetaType::Float || tid == QMetaType::Int
               || tid == QMetaType::UInt || tid == QMetaType::LongLong || tid == QMetaType::ULongLong) {
        value = input.toDouble(&ok);
    } else {
        value = input.toString().trimmed().toDouble(&ok);
    }
    if (!ok || !std::isfinite(value))
        return QStringLiteral("不是有效的数值");
    if (it->def.type == QLatin1String("Bool"))
        value = value != 0;

    //周期任务反复写同一个值时不重复记录
    const bool logged = !automatic || !it->good() || it->value != value;
    if (it->def.device.isEmpty()) {
        apply(*it, value);
        if (logged)
            log(QStringLiteral("操作"),
                QString(automatic ? "自动写入 %1 = %2" : "写入 %1 = %2").arg(name).arg(value), user);
        emit writeFinished(id, name, QString());
        return QString();
    }
    double raw = value;
    if (!it->write.empty()) {
        int quality = QualityFormula;
        if (!evaluate(it->write, value, raw, quality))
            return name + " 的写入公式无法计算";
    } else if (!it->read.empty()) {
        return name + " 设置了显示公式但没有写入公式, 不能写入";
    }
    m_writes.insert(id, {name, user, QString(automatic ? "自动写入 %1 = %2" : "写入 %1 = %2").arg(name).arg(value), logged});
    QString error = QStringLiteral("设备不存在: ") + it->def.device;
    const int devIdx = m_deviceIndex.value(it->def.device, -1);
    if (devIdx >= 0 && m_devices[devIdx].driver)
        error = m_devices[devIdx].driver->write(name, raw, id);
    if (!error.isEmpty()) {
        const Write write = m_writes.take(id);
        log(QStringLiteral("操作"), write.text + QStringLiteral(" 失败: ") + error, user);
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
