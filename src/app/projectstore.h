#ifndef PROJECTSTORE_H
#define PROJECTSTORE_H

#include <QHash>
#include <QObject>
#include <QUrl>
#include "core/projectdb.h"

//QML 访问当前工程的接口
class ProjectStore : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString path READ path NOTIFY pathChanged)

public:
    using QObject::QObject;

    QString path() const { return m_db.path(); }

    Q_INVOKABLE bool open(const QString &path);
    Q_INVOKABLE QString error() const { return m_error; }     //open 失败的原因
    Q_INVOKABLE bool create(const QString &path);
    Q_INVOKABLE bool saveAs(const QString &path);

    Q_INVOKABLE QStringList read(const QString &kind) const;
    //{类别: {names: [], data: []}}, 要么全部写入要么都不改
    Q_INVOKABLE bool write(const QVariantMap &all);

    Q_INVOKABLE bool snapshot() { return m_db.snapshot(); }
    Q_INVOKABLE QVariantList snapshots() const { return m_db.snapshots(); }
    Q_INVOKABLE bool restore(double id) { return m_db.restore(qint64(id)); }

    //图片存入工程, 返回 "asset:名称"
    Q_INVOKABLE QString importImage(const QUrl &source);
    Q_INVOKABLE QUrl imageUrl(const QString &source) const;
    QByteArray assetData(const QString &name) const { return m_db.asset(name); }
    void setUseImageProvider(bool enable) { m_useProvider = enable; }

signals:
    void pathChanged();

private:
    bool switchTo(const QString &path);

    ProjectDb m_db;
    QString m_error;
    mutable QHash<QString, QUrl> m_images;
    quint64 m_generation = 0;
    bool m_useProvider = false;
};

#endif // PROJECTSTORE_H
