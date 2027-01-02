#include "system.h"
#include <QBuffer>
#include <QCoreApplication>
#include <QCursor>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QPointer>
#include <QProcess>
#include <QQmlEngine>
#include <QQuickImageProvider>
#include <QRandomGenerator>
#include <QSerialPortInfo>
#include <QSettings>
#include <QStringDecoder>
#ifdef Q_OS_WIN
#include <windows.h>
#endif
#include "core/users.h"
#include "projectstore.h"

namespace {

class AssetImageProvider : public QQuickImageProvider
{
public:
    explicit AssetImageProvider(ProjectStore *store)
        : QQuickImageProvider(QQuickImageProvider::Image), m_store(store) {}

    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override
    {
        if (!m_store)
            return QImage();
        const int slash = id.indexOf(QLatin1Char('/'));
        const QString name = slash >= 0 ? id.mid(slash + 1) : id;
        QByteArray data = m_store->assetData(name);
        if (data.isEmpty())
            return QImage();

        QBuffer buffer(&data);
        buffer.open(QIODevice::ReadOnly);
        QImageReader reader(&buffer);
        const QSize natural = reader.size();
        if (size)
            *size = natural;
        if (requestedSize.width() > 0 && requestedSize.height() > 0)
            reader.setScaledSize(natural.isValid() ? natural.scaled(requestedSize, Qt::KeepAspectRatio) : requestedSize);
        return reader.read();
    }

private:
    QPointer<ProjectStore> m_store;
};

} // namespace

void registerQmlTypes()
{
    qmlRegisterSingletonType<ProjectStore>("App.Native", 1, 0, "Store",
                                           [](QQmlEngine *, QJSEngine *) -> QObject * { return new ProjectStore; });
    qmlRegisterSingletonType<System>("App.Native", 1, 0, "System",
                                     [](QQmlEngine *, QJSEngine *) -> QObject * { return new System; });
}

void setupQmlEngine(QQmlEngine &engine)
{
    if (auto *store = engine.singletonInstance<ProjectStore *>("App.Native", "Store")) {
        store->setUseImageProvider(true);
        engine.addImageProvider(QStringLiteral("apc"), new AssetImageProvider(store));
    }
}

QStringList System::recentProjects() const
{
    QStringList result;
    for (const QString &path : QSettings().value("recent").toStringList()) {
        if (path.endsWith(QLatin1String(".apc")) && QFileInfo(path).isFile())
            result.append(path);
    }
    return result;
}

void System::addRecentProject(const QString &path)
{
    QStringList recent = recentProjects();
    recent.removeAll(path);
    recent.prepend(path);
    QSettings().setValue("recent", QStringList(recent.mid(0, 8)));
}

bool System::runProject(const QString &path) const
{
    return QProcess::startDetached(QCoreApplication::applicationDirPath() + "/apcrun", {path});
}

QStringList System::imageFiles(const QUrl &folder) const
{
    QStringList result;
    if (folder.toLocalFile().isEmpty())
        return result;
    QDirIterator it(folder.toLocalFile(), {"*.png", "*.jpg", "*.jpeg", "*.bmp", "*.gif", "*.svg"},
                    QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext())
        result.append(QUrl::fromLocalFile(it.next()).toString());
    result.sort();
    return result;
}

QPoint System::cursorPos() const
{
    return QCursor::pos();
}

QString System::readText(const QUrl &url) const
{
    QFile file(url.toLocalFile());
    if (!file.open(QIODevice::ReadOnly))
        return QString();
    const QByteArray data = file.readAll();
    QStringDecoder utf8(QStringDecoder::Utf8);
    const QString text = utf8.decode(data);
    if (!utf8.hasError())
        return text;
    //中文版 Excel 导出的 CSV 通常是 GB18030 / GBK
#ifdef Q_OS_WIN
    const int len = MultiByteToWideChar(54936, 0, data.constData(), int(data.size()), nullptr, 0);
    if (len > 0) {
        QString decoded(len, Qt::Uninitialized);
        MultiByteToWideChar(54936, 0, data.constData(), int(data.size()),
                            reinterpret_cast<wchar_t *>(decoded.data()), len);
        return decoded;
    }
#endif
    QStringDecoder local(QStringDecoder::System);
    return local.decode(data);
}

bool System::writeText(const QUrl &url, const QString &text) const
{
    QFile file(url.toLocalFile());
    if (!file.open(QIODevice::WriteOnly))
        return false;
    const QByteArray data = QByteArray("\xEF\xBB\xBF") + text.toUtf8();
    return file.write(data) == data.size();
}

QStringList System::serialPorts() const
{
    QStringList names;
    const QList<QSerialPortInfo> ports = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &port : ports)
        names.append(port.portName());
    return names;
}

QString System::randomSalt() const
{
    quint32 words[4];
    QRandomGenerator::system()->fillRange(words);
    return QString::fromLatin1(QByteArray(reinterpret_cast<const char *>(words), sizeof words).toHex());
}

QString System::hashPassword(const QString &password, const QString &salt) const
{
    return Users::hashPassword(password, salt);
}
