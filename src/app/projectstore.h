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
    Q_INVOKABLE bool create(const QString &path);
    Q_INVOKABLE bool saveAs(const QString &path);

    Q_INVOKABLE QStringList read(const QString &kind) const;
    Q_INVOKABLE bool write(const QString &kind, const QStringList &names, const QStringList &data);

    Q_INVOKABLE bool snapshot() { return m_db.snapshot(); }
    Q_INVOKABLE QVariantList snapshots() const { return m_db.snapshots(); }
    Q_INVOKABLE bool restore(double id) { return m_db.restore(qint64(id)); }

    //图片存入工程, 返回 "asset:名称"
    Q_INVOKABLE QString importImage(const QUrl &source);
    Q_INVOKABLE QUrl imageUrl(const QString &source) const;

signals:
    void pathChanged();

private:
    bool switchTo(const QString &path);

    ProjectDb m_db;
    mutable QHash<QString, QUrl> m_images;
};

#endif // PROJECTSTORE_H
