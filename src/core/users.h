#ifndef USERS_H
#define USERS_H

#include <QObject>
#include <QVariantMap>
#include <QVector>

//运行时用户登录. 等级: 0 访客, 1 操作员, 2 工程师, 3 管理员; 没有配置用户时不限制
class Users : public QObject
{
    Q_OBJECT
public:
    using QObject::QObject;

    void add(const QVariantMap &user);
    bool enabled() const { return !m_users.isEmpty(); }
    QString name() const { return m_name; }
    int level() const { return m_level; }
    bool canOperate() const { return m_level >= 1; }

    bool login(const QString &name, const QString &password);
    void logout();

    static QString hashPassword(const QString &password, const QString &salt);

signals:
    void changed();
    void logged(const QString &user, const QString &text);

private:
    struct User {
        QString name, salt, hash;
        int level;
    };
    QVector<User> m_users;
    QString m_name;
    int m_level = 3;
};

#endif // USERS_H
