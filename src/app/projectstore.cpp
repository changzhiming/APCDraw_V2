#include "projectstore.h"
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>

bool ProjectStore::switchTo(const QString &path)
{
    m_images.clear();
    const bool ok = m_db.open(path);
    emit pathChanged();
    return ok;
}

bool ProjectStore::open(const QString &path)
{
    //打开失败时保留原工程
    {
        ProjectDb probe;
        if (!probe.open(path)) {
            m_error = probe.error();
            return false;
        }
    }
    return switchTo(path);
}

bool ProjectStore::create(const QString &path)
{
    if (QFileInfo(path).absoluteFilePath() == this->path())
        m_db.close();
    {
        ProjectDb fresh;
        if (!fresh.create(path))
            return false;
    }
    return switchTo(path);
}

bool ProjectStore::saveAs(const QString &path)
{
    if (QFileInfo(path).absoluteFilePath() == this->path())
        return true;
    return m_db.copyTo(path) && switchTo(path);
}

QStringList ProjectStore::read(const QString &kind) const
{
    QStringList result;
    for (const ProjectDb::Row &row : m_db.read(kind))
        result.append(row.data);
    return result;
}

bool ProjectStore::write(const QVariantMap &all)
{
    QHash<QString, QVector<ProjectDb::Row>> kinds;
    for (auto it = all.cbegin(); it != all.cend(); ++it) {
        const QVariantMap map = it.value().toMap();
        const QStringList names = map.value("names").toStringList(), data = map.value("data").toStringList();
        if (names.size() != data.size())
            return false;
        QVector<ProjectDb::Row> rows;
        for (int i = 0; i < names.size(); ++i)
            rows.append({names[i], data[i]});
        kinds.insert(it.key(), rows);
    }
    return m_db.write(kinds);
}

QString ProjectStore::importImage(const QUrl &source)
{
    if (!m_db.isOpen() || !source.isLocalFile())
        return source.toString();

    QFile file(source.toLocalFile());
    if (!file.open(QIODevice::ReadOnly))
        return source.toString();
    const QByteArray data = file.readAll();
    const QString name = QString("%1.%2")
            .arg(QString(QCryptographicHash::hash(data, QCryptographicHash::Md5).toHex()))
            .arg(QFileInfo(file).suffix());
    return m_db.putAsset(name, data) ? "asset:" + name : source.toString();
}

QUrl ProjectStore::imageUrl(const QString &source) const
{
    if (!source.startsWith("asset:"))
        return QUrl();

    auto it = m_images.find(source);
    if (it == m_images.end()) {
        const QByteArray data = m_db.asset(source.mid(6));
        if (data.isEmpty())
            return QUrl();
        const QString suffix = QFileInfo(source).suffix().toLower();
        const QString type = suffix == "svg" ? "svg+xml" : suffix == "jpg" ? "jpeg" : suffix;
        it = m_images.insert(source, QUrl("data:image/" + type + ";base64," + data.toBase64()));
    }
    return it.value();
}
