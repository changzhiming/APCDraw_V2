#include <QApplication>
#include <QQmlApplicationEngine>
#include "appsetup.h"
#include "projectstore.h"
#include "system.h"

int main(int argc, char *argv[])
{
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication app(argc, argv);
    setupApplication("APCDraw");

    registerQmlTypes();
    QQmlApplicationEngine engine;
    engine.load(QUrl("qrc:/editor/Main.qml"));
    return engine.rootObjects().isEmpty() ? -1 : app.exec();
}
