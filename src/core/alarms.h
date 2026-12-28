#ifndef ALARMS_H
#define ALARMS_H

#include <QHash>
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QVector>

class Users;

struct AlarmRule
{
    enum Type { High, Low, State };

    QString name, level, message, script;
    Type type = High;
    double limit = 0;
    double deadband = 0;
};

//报警判断, 确认和屏蔽
class Alarms : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList list READ list NOTIFY changed)
    Q_PROPERTY(int unacked READ unacked NOTIFY changed)

public:
    explicit Alarms(const Users &users, QObject *parent = nullptr);

    void addRule(const QString &tag, const AlarmRule &rule) { m_rules[tag].append(rule); }
    void check(const QString &tag, double value);
    void set(const AlarmRule &rule, bool active);

    QVariantList list() const;
    int unacked() const;

    Q_INVOKABLE void acknowledge(const QString &name);
    //屏蔽期间只跟踪状态, 不提示不记录; 解除时条件仍成立则重新报警
    Q_INVOKABLE void shelve(const QString &name, bool on);

signals:
    void changed();
    void raised(const QString &name, const QString &script);
    void logged(const QString &text);

private:
    struct Alarm {
        AlarmRule rule;
        qint64 time = 0;
        bool active = false;
        bool acked = false;
        bool shelved = false;
    };
    void raise(Alarm &alarm);

    const Users &m_users;
    QHash<QString, QVector<AlarmRule>> m_rules;     //按标签
    QHash<QString, Alarm> m_alarms;
    QTimer m_notify;                                //大量报警同时变化时合并刷新
};

#endif // ALARMS_H
