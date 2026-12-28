#include <QApplication>
#include <QCommandLineParser>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QStandardPaths>
#include <QTextStream>
#include "appsetup.h"
#include "core/runtime.h"
#include "projectstore.h"
#include "system.h"

int main(int argc, char *argv[])
{
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication app(argc, argv);
    setupApplication("apcrun");

    QCommandLineParser parser;
    parser.setApplicationDescription("运行 APCDraw 保存的组态工程");
    parser.addHelpOption();
    const QCommandLineOption debugOption("debug", "调试模式: 显示标签监视");
    parser.addOption(debugOption);
    parser.addPositionalArgument("project", "工程文件 (*.apc)", "[project]");
    parser.process(app);

    QString path = parser.positionalArguments().value(0);
    if (path.isEmpty()) {
        path = QFileDialog::getOpenFileName(nullptr, "打开工程",
                                            QStandardPaths::writableLocation(QStandardPaths::DesktopLocation),
                                            "工程 (*.apc);;All files (*)");
        if (path.isEmpty())
            return 0;
    }
    path = QFileInfo(path).absoluteFilePath();

    //runtime 必须比 QML 引擎活得久
    Runtime runtime;
    if (!runtime.load(path, app.applicationDirPath() + "/drivers")) {
        QTextStream(stderr) << "无法运行工程: " << runtime.error() << ": " << path << "\n";
        if (parser.positionalArguments().isEmpty())
            QMessageBox::critical(nullptr, "无法运行工程", runtime.error());
        return 1;
    }

    //先启动采集, 不受界面加载和首页脚本影响
    runtime.start();

    registerQmlTypes();
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("startProject", path);
    engine.rootContext()->setContextProperty("debugMode", parser.isSet(debugOption));
    engine.rootContext()->setContextProperty("Rt", &runtime);
    engine.load(QUrl("qrc:/runtime/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return -1;

    const int result = app.exec();
    runtime.stop();
    return result;
}
