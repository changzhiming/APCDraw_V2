#include "system.h"
#include <QCoreApplication>
#include <QCursor>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QQmlEngine>
#include <QRandomGenerator>
#include <QSettings>
#include <QTextCodec>
#include "core/users.h"
#include "projectstore.h"

void registerQmlTypes()
{
    qmlRegisterSingletonType<ProjectStore>("App.Native", 1, 0, "Store",
                                           [](QQmlEngine *, QJSEngine *) -> QObject * { return new ProjectStore; });
    qmlRegisterSingletonType<System>("App.Native", 1, 0, "System",
                                     [](QQmlEngine *, QJSEngine *) -> QObject * { return new System; });
}

QStringList System::recentProjects() const
{
    QStringList result;
    for (const QString &path : QSettings().value("recent").toStringList()) {
        if (path.endsWith(".apc") && QFileInfo(path).isFile())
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
    QTextCodec::ConverterState state;
    const QString text = QTextCodec::codecForName("UTF-8")->toUnicode(data.constData(), data.size(), &state);
    if (state.invalidChars == 0)
        return text;
    //中文版 Excel 导出的 CSV 通常是 GBK
    return QTextCodec::codecForName("GB18030")->toUnicode(data);
}

bool System::writeText(const QUrl &url, const QString &text) const
{
    QFile file(url.toLocalFile());
    if (!file.open(QIODevice::WriteOnly))
        return false;
    const QByteArray data = QByteArray("\xEF\xBB\xBF") + text.toUtf8();
    return file.write(data) == data.size();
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
