#ifndef APPSETUP_H
#define APPSETUP_H

#include <QApplication>

//两个程序共用的启动设置
inline void setupApplication(const QString &name)
{
    QCoreApplication::setOrganizationName("汇科智控");
    QCoreApplication::setOrganizationDomain("组态");
    QCoreApplication::setApplicationName(name);
    qSetMessagePattern("[%{time h:mm:ss.zzz} %{type}] %{file}:%{line} : %{message}");
}

#endif // APPSETUP_H
