#include "users.h"
#include <QCryptographicHash>

void Users::add(const QVariantMap &user)
{
    static const QStringList roles{"访客", "操作员", "工程师", "管理员"};
    m_users.append({user.value("name").toString(), user.value("salt").toString(), user.value("hash").toString(),
                    int(qMax<qsizetype>(0, roles.indexOf(user.value("role").toString())))});
    m_level = 0;
}

bool Users::login(const QString &name, const QString &password)
{
    for (const User &user : m_users) {
        if (user.name != name || user.hash.isEmpty() || user.hash != hashPassword(password, user.salt))
            continue;
        m_name = name;
        m_level = user.level;
        emit logged(m_name, "登录成功");
        emit changed();
        return true;
    }
    emit logged(name, "登录失败");
    return false;
}

void Users::logout()
{
    if (!enabled() || m_name.isEmpty())
        return;
    emit logged(m_name, "退出登录");
    m_name.clear();
    m_level = 0;
    emit changed();
}

QString Users::hashPassword(const QString &password, const QString &salt)
{
    const QByteArray saltBytes = salt.toUtf8();
    QByteArray hash = saltBytes + password.toUtf8();
    QCryptographicHash hasher(QCryptographicHash::Sha256);
    for (int i = 0; i < 10000; ++i) {
        hasher.reset();
        hasher.addData(hash);
        hasher.addData(saltBytes);
        hash = hasher.result();
    }
    return QString::fromLatin1(hash.toHex());
}
