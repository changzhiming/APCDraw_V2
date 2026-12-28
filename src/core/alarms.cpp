#include "alarms.h"
#include <QDateTime>
#include <algorithm>
#include "users.h"

Alarms::Alarms(const Users &users, QObject *parent) : QObject(parent), m_users(users)
{
    m_notify.setSingleShot(true);
    m_notify.setInterval(50);
    connect(&m_notify, &QTimer::timeout, this, &Alarms::changed);
}

void Alarms::check(const QString &tag, double value)
{
    const auto rules = m_rules.constFind(tag);
    if (rules == m_rules.constEnd())
        return;
    for (const AlarmRule &rule : *rules) {
        const auto it = m_alarms.constFind(rule.name);
        const double deadband = it != m_alarms.constEnd() && it->active ? rule.deadband : 0;
        bool active = false;
        switch (rule.type) {
        case AlarmRule::High: active = value >= rule.limit - deadband; break;
        case AlarmRule::Low: active = value <= rule.limit + deadband; break;
        case AlarmRule::State: active = qAbs(value - rule.limit) < 1e-9; break;
        }
        set(rule, active);
    }
}

void Alarms::set(const AlarmRule &rule, bool active)
{
    auto it = m_alarms.find(rule.name);
    if ((it != m_alarms.end() && it->active) == active)
        return;
    if (it == m_alarms.end()) {
        it = m_alarms.insert(rule.name, Alarm());
        it->rule = rule;
    }
    m_notify.start();
    if (it->shelved) {
        it->active = active;
    } else if (active) {
        raise(*it);
    } else {
        it->active = false;
        emit logged(QString("[%1] %2 恢复").arg(rule.level, rule.message));
        if (it->acked)
            m_alarms.erase(it);
    }
}

void Alarms::raise(Alarm &alarm)
{
    alarm.active = true;
    alarm.acked = false;
    alarm.time = QDateTime::currentMSecsSinceEpoch();
    //报警脚本可能改变报警表, 发信号后不能再用 alarm
    const AlarmRule rule = alarm.rule;
    emit logged(QString("[%1] %2 产生").arg(rule.level, rule.message));
    emit raised(rule.name, rule.script);
}

void Alarms::acknowledge(const QString &name)
{
    auto it = m_alarms.find(name);
    if (!m_users.canOperate() || it == m_alarms.end() || it->acked)
        return;
    it->acked = true;
    emit logged("确认 " + it->rule.message);
    if (!it->active && !it->shelved)
        m_alarms.erase(it);
    m_notify.start();
}

void Alarms::shelve(const QString &name, bool on)
{
    auto it = m_alarms.find(name);
    if (!m_users.canOperate() || it == m_alarms.end() || it->shelved == on)
        return;
    it->shelved = on;
    emit logged((on ? "屏蔽 " : "解除屏蔽 ") + it->rule.message);
    m_notify.start();
    if (on)
        return;
    if (it->active)
        raise(*it);
    else
        m_alarms.erase(it);
}

QVariantList Alarms::list() const
{
    QList<Alarm> sorted = m_alarms.values();
    std::sort(sorted.begin(), sorted.end(), [](const Alarm &a, const Alarm &b) { return a.time > b.time; });
    QVariantList result;
    for (const Alarm &alarm : sorted) {
        result.append(QVariantMap{
            {"name", alarm.rule.name}, {"level", alarm.rule.level}, {"message", alarm.rule.message},
            {"time", QDateTime::fromMSecsSinceEpoch(alarm.time).toString("MM-dd hh:mm:ss")},
            {"active", alarm.active}, {"acked", alarm.acked}, {"shelved", alarm.shelved}});
    }
    return result;
}

int Alarms::unacked() const
{
    return int(std::count_if(m_alarms.cbegin(), m_alarms.cend(),
                             [](const Alarm &a) { return !a.acked && !a.shelved; }));
}
