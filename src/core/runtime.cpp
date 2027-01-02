#include "runtime.h"
#include <QDateTime>
#include <QDebug>
#include <QJSEngine>
#include <QJsonDocument>
#include <QJsonObject>
#include "projectdb.h"

TagItem::TagItem(const QString &name, const QString &unit, Runtime *runtime)
    : QObject(runtime), m_name(name), m_unit(unit), m_runtime(runtime), m_last(runtime->state(name)) {}

QVariant TagItem::value() const
{
    return m_runtime->state(m_name).value;
}

QString TagItem::quality() const
{
    static const QString names[] = {
        QStringLiteral("正常"), QStringLiteral("等待数据"), QStringLiteral("通讯中断"),
        QStringLiteral("地址错误"), QStringLiteral("设备异常"), QStringLiteral("数据过期"),
        QStringLiteral("配置错误"), QStringLiteral("计算错误")
    };
    return names[qBound(0, m_runtime->state(m_name).quality, 7)];
}

QVariant TagItem::time() const
{
    const qint64 time = m_runtime->state(m_name).time;
    return time ? QVariant(QDateTime::fromMSecsSinceEpoch(time)) : QVariant();
}

bool TagItem::watched() const
{
    return receivers(SIGNAL(valueChanged())) > 0 || receivers(SIGNAL(timeChanged())) > 0;
}

void TagItem::connectNotify(const QMetaMethod &signal)
{
    QObject::connectNotify(signal);
    static const QMetaMethod valueSig = QMetaMethod::fromSignal(&TagItem::valueChanged);
    static const QMetaMethod timeSig = QMetaMethod::fromSignal(&TagItem::timeChanged);
    if (signal == valueSig || signal == timeSig) {
        const TagState now = m_runtime->state(m_name);
        if (now.quality != m_last.quality || now.value != m_last.value || now.time != m_last.time)
            m_changed = true;
        m_runtime->setWatched(this, true);
    }
}

void TagItem::refresh()
{
    const TagState last = m_last;
    const bool changed = m_changed;
    m_changed = false;
    m_last = m_runtime->state(m_name);
    if (changed || m_last.quality != last.quality || m_last.value != last.value)
        emit valueChanged();
    if (changed || m_last.time != last.time)
        emit timeChanged();
}

Runtime::Runtime(QObject *parent) : QObject(parent)
{
    qRegisterMetaType<TagItem *>();     //tag() 的返回值给 QML 用
    m_thread.setObjectName("engine");
    m_refresh.setInterval(100);
    connect(&m_refresh, &QTimer::timeout, this, [this]() {
        //只遍历曾被界面绑定的变量, 已解绑的惰性清理
        const QList<TagItem *> list = m_watched.values();
        for (TagItem *item : list) {
            if (item->watched())
                item->refresh();
            else
                m_watched.remove(item);
        }
    });
    connect(&m_users, &Users::changed, this, &Runtime::userChanged);
    connect(&m_users, &Users::logged, this, [this](const QString &user, const QString &text) {
        if (m_engine)
            m_engine->storage().log("登录", user, text);
    });
}

Runtime::~Runtime()
{
    stop();
}

bool Runtime::load(const QString &project, const QString &pluginDir)
{
    m_context = new QObject;
    m_context->moveToThread(&m_thread);
    m_thread.start();

    //引擎和驱动的定时器, 套接字都要在采集线程里创建
    Engine *engine = nullptr;
    call([&]() {
        engine = new Engine;
        if (engine->load(project, pluginDir))
            return;
        m_error = engine->error();
        delete engine;
        engine = nullptr;
    });
    ProjectDb db;
    if (engine && (!db.open(project) || db.read("page").isEmpty()))
        m_error = "工程里没有任何窗口";
    m_engine = engine;
    if (!m_error.isEmpty()) {
        stop();
        return false;
    }
    for (const ProjectDb::Row &row : db.read("user"))
        m_users.add(QJsonDocument::fromJson(row.data.toUtf8()).object().toVariantMap());
    m_devices = m_engine->devices();

    //跨线程信号, 在界面线程执行
    connect(m_engine, &Engine::alarmsChanged, this, [this](const QVariantList &list, int unacked) {
        m_alarms = list;
        m_unacked = unacked;
        emit alarmsChanged();
    });
    connect(m_engine, &Engine::devicesChanged, this, [this](const QVariantList &devices) {
        m_devices = devices;
        emit devicesChanged();
    });
    connect(m_engine, &Engine::alarmRaised, this, &Runtime::alarmRaised);
    connect(m_engine, &Engine::failed, this, &Runtime::failed);
    connect(m_engine, &Engine::writeFinished, this, [this](int id, const QString &tag, const QString &error) {
        if (m_callbacks.contains(id))
            invoke(id, error);
        else if (!error.isEmpty())
            emit failed(QString("写入 %1 失败: %2").arg(tag, error));
    });
    return true;
}

void Runtime::start()
{
    call([this]() { m_engine->start(); });
    m_refresh.start();
}

void Runtime::stop()
{
    if (!m_context)
        return;
    m_refresh.stop();
    call([this]() {
        if (m_engine)
            m_engine->stop();
        delete m_engine;
    });
    m_engine = nullptr;
    m_callbacks.clear();
    m_thread.quit();
    m_thread.wait();
    delete m_context;
    m_context = nullptr;
}

void Runtime::setRefreshInterval(int ms)
{
    ms = qBound(50, ms, 60000);
    if (ms != m_refresh.interval())
        m_refresh.setInterval(ms);
}

TagItem *Runtime::tag(const QString &name)
{
    const auto it = m_items.constFind(name);
    if (it != m_items.constEnd())
        return *it;
    const TagDef *def = m_engine ? m_engine->definition(name) : nullptr;
    if (!def)
        return nullptr;
    return m_items.insert(name, new TagItem(name, def->unit, this)).value();
}

void Runtime::setWatched(TagItem *item, bool watched)
{
    if (watched)
        m_watched.insert(item);
    else
        m_watched.remove(item);
}

int Runtime::watchedCount() const
{
    for (auto it = m_watched.begin(); it != m_watched.end(); ) {
        if ((*it)->watched())
            ++it;
        else
            it = m_watched.erase(it);
    }
    return m_watched.size();
}

QString Runtime::statistics()
{
    QString text;
    if (m_engine)
        call([&]() { text = m_engine->statistics(); });
    return text + QString("    界面刷新变量 %1").arg(watchedCount());
}

QString Runtime::write(const QString &name, const QVariant &value, bool automatic, const QJSValue &callback)
{
    if (!m_engine)
        return "运行引擎已停止";
    if (!automatic && !m_users.canOperate())
        return "权限不足, 请先登录";
    const int id = m_nextId++;
    QString error;
    call([&]() { error = m_engine->write(name, value, m_users.name(), automatic, id); });
    if (!error.isEmpty())
        return error;
    //writeFinished 是排队送达的, 一定在这之后
    if (callback.isCallable())
        m_callbacks.insert(id, callback);
    //内存变量立即生效
    TagItem *item = m_items.value(name);
    if (item && item->watched())
        item->refresh();
    return QString();
}

void Runtime::acknowledge(const QString &alarm)
{
    if (m_engine && m_users.canOperate())
        call([&]() { m_engine->alarms().acknowledge(alarm, m_users.name()); });
}

void Runtime::shelve(const QString &alarm, bool on)
{
    if (m_engine && m_users.canOperate())
        call([&]() { m_engine->alarms().shelve(alarm, on, m_users.name()); });
}

void Runtime::invoke(int id, const QVariant &result)
{
    QJSValue callback = m_callbacks.take(id);
    QJSEngine *js = qjsEngine(this);
    if (!callback.isCallable() || !js)
        return;
    const QJSValue returned = callback.call({js->toScriptValue(result)});
    if (returned.isError())
        qWarning() << "回调错误:" << returned.toString();
}

void Runtime::query(const std::function<QVariant(History &)> &job, const QJSValue &callback)
{
    if (!m_engine)
        return;
    //JS 对象只能在界面线程使用, 传递编号
    const int id = m_nextId++;
    m_callbacks.insert(id, callback);
    m_engine->storage().post([this, id, job](History &history) {
        const QVariant result = job(history);
        QMetaObject::invokeMethod(this, [this, id, result]() { invoke(id, result); }, Qt::QueuedConnection);
    });
}

void Runtime::history(const QStringList &tags, double from, double to, int maxPoints, const QJSValue &callback)
{
    query([=](History &history) {
        QVariantList result;
        for (const QString &tag : tags)
            result.append(QVariant(history.query(tag, qint64(from), qint64(to), maxPoints, true)));
        return QVariant(result);
    }, callback);
}

void Runtime::exportHistory(const QStringList &tags, double from, double to, const QUrl &file, const QJSValue &callback)
{
    query([=](History &history) {
        return QVariant(history.exportCsv(tags, qint64(from), qint64(to), file.toLocalFile()));
    }, callback);
}

void Runtime::logs(const QString &category, const QJSValue &callback)
{
    query([=](History &history) { return QVariant(history.logs(category, 200)); }, callback);
}
