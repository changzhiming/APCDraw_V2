#ifndef SYSTEM_H
#define SYSTEM_H

#include <QObject>
#include <QPoint>
#include <QStringList>
#include <QUrl>

//与工程无关的系统功能: 最近工程, 文本文件, 密码, 鼠标位置
class System : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    Q_INVOKABLE QStringList recentProjects() const;
    Q_INVOKABLE void addRecentProject(const QString &path);

    //用同目录的 apcrun 正式运行工程
    Q_INVOKABLE bool runProject(const QString &path) const;

    //文件夹 (含子文件夹) 里的图片, 返回 file: 地址
    Q_INVOKABLE QStringList imageFiles(const QUrl &folder) const;

    Q_INVOKABLE QString localPath(const QUrl &url) const { return url.toLocalFile(); }
    Q_INVOKABLE QString readText(const QUrl &url) const;
    Q_INVOKABLE bool writeText(const QUrl &url, const QString &text) const;

    //鼠标的屏幕坐标, 拖动和缩放无边框窗口用
    Q_INVOKABLE QPoint cursorPos() const;

    //本机可用的串口名
    Q_INVOKABLE QStringList serialPorts() const;

    Q_INVOKABLE QString randomSalt() const;
    Q_INVOKABLE QString hashPassword(const QString &password, const QString &salt) const;
};

class QQmlEngine;

//注册 QML 单例 App.Native 1.0: Store, System
void registerQmlTypes();
//为 QML 引擎注册工程图片直出 provider (image://apc/...), 避免 Base64 内存开销
void setupQmlEngine(QQmlEngine &engine);

#endif // SYSTEM_H
