#include <QApplication>
#include <QJsonDocument>
#include <QModbusTcpServer>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest>
#include "appsetup.h"
#include "core/engine.h"
#include "core/projectdb.h"
#include "system.h"

//编辑器和运行界面的端到端测试. 设置环境变量 APC_SHOTS=目录 可保存截图
class TestUi : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    QModbusTcpServer m_server;
    QString m_project;

    static QVariant call(QObject *object, const char *method, const QVariant &a = QVariant(), const QVariant &b = QVariant())
    {
        QVariant result;
        bool ok;
        if (b.isValid())
            ok = QMetaObject::invokeMethod(object, method, Q_RETURN_ARG(QVariant, result), Q_ARG(QVariant, a), Q_ARG(QVariant, b));
        else if (a.isValid())
            ok = QMetaObject::invokeMethod(object, method, Q_RETURN_ARG(QVariant, result), Q_ARG(QVariant, a));
        else
            ok = QMetaObject::invokeMethod(object, method, Q_RETURN_ARG(QVariant, result));
        if (!ok)
            qWarning() << "调用失败" << method;
        return result;
    }
    static QObject *object(QObject *owner, const char *property) { return owner->property(property).value<QObject *>(); }
    static QVariantList list(QObject *owner, const char *property)
    {
        const QVariant value = owner->property(property);
        return value.userType() == qMetaTypeId<QJSValue>() ? value.value<QJSValue>().toVariant().toList() : value.toList();
    }
    static QQuickItem *item(const QVariant &value) { return qobject_cast<QQuickItem *>(value.value<QObject *>()); }
    static QQuickItem *findField(QQuickItem *root, const QString &text)
    {
        for (QQuickItem *child : root->childItems()) {
            if (child->isVisible() && QString(child->metaObject()->className()).startsWith("AppField")
                    && child->property("text").toString() == text)
                return child;
            if (QQuickItem *found = findField(child, text))
                return found;
        }
        return nullptr;
    }
    static QPoint at(QQuickItem *in, qreal x, qreal y) { return in->mapToScene(QPointF(x, y)).toPoint(); }
    static void click(QQuickWindow *window, const QPoint &point, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
    {
        QTest::qWait(30);
        QTest::mouseClick(window, Qt::LeftButton, modifiers, point, 600);
    }
    static void drag(QQuickWindow *window, const QPoint &from, const QPoint &to)
    {
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, from, 600);
        QTest::mouseMove(window, (from + to) / 2);
        QTest::mouseMove(window, to);
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, to, 50);
    }
    static void shot(QQuickWindow *window, const QString &name)
    {
        const QString dir = qEnvironmentVariable("APC_SHOTS");
        if (dir.isEmpty())
            return;
        QTest::qWait(400);
        window->grabWindow().save(dir + "/" + name + ".png");
    }
    static QStringList stored(const QString &project, const QString &kind)
    {
        ProjectDb db;
        QStringList result;
        if (db.open(project)) {
            for (const ProjectDb::Row &row : db.read(kind))
                result.append(row.data);
        }
        return result;
    }
    static QJsonObject storedPage(const QString &project)
    {
        return QJsonDocument::fromJson(stored(project, "page").value(0).toUtf8()).object();
    }
    quint16 reg(int address)
    {
        quint16 value = 0;
        m_server.data(QModbusDataUnit::HoldingRegisters, quint16(address), &value);
        return value;
    }
    static QQuickWindow *load(QQmlApplicationEngine &engine, const QString &url)
    {
        engine.load(QUrl(url));
        if (engine.rootObjects().isEmpty())
            return nullptr;
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        window->requestActivate();
        if (!QTest::qWaitForWindowExposed(window))
            return nullptr;
        return window;
    }

private slots:
    void initTestCase()
    {
        QModbusDataUnitMap map;
        map.insert(QModbusDataUnit::HoldingRegisters, {QModbusDataUnit::HoldingRegisters, 0, 100});
        m_server.setMap(map);
        m_server.setConnectionParameter(QModbusDevice::NetworkAddressParameter, "127.0.0.1");
        m_server.setConnectionParameter(QModbusDevice::NetworkPortParameter, 15022);
        m_server.setServerAddress(1);
        QVERIFY(m_server.connectDevice());
        m_server.setData(QModbusDataUnit::HoldingRegisters, 0, 72);
        m_project = m_dir.filePath("demo.apc");
        registerQmlTypes();
    }

    void editor()
    {
        QQmlApplicationEngine engine;
        QQuickWindow *window = load(engine, "qrc:/editor/Main.qml");
        QVERIFY(window);
        window->resize(1440, 900);
        QObject *editor = object(window, "editor");
        call(window, "createPath", m_project);
        call(editor, "addPage", false);
        QQuickItem *page = item(editor->property("current"));
        QVERIFY(page);
        QTest::qWait(100);

        //拖出一个按钮
        editor->setProperty("tool", "按钮");
        drag(window, at(page, 100, 100), at(page, 220, 150));
        QCOMPARE(list(editor, "selection").size(), 1);
        QQuickItem *button = item(list(editor, "selection").first());
        QCOMPARE(button->position(), QPointF(100, 100));
        QCOMPARE(button->width(), 120.0);
        QCOMPARE(button->height(), 50.0);

        //移动和缩放
        editor->setProperty("tool", "");
        drag(window, at(button, 60, 25), at(button, 100, 85));
        QCOMPARE(button->position(), QPointF(140, 160));
        drag(window, at(button, button->width(), button->height()), at(button, button->width() + 30, button->height() + 20));
        QCOMPARE(button->width(), 150.0);
        QCOMPARE(button->height(), 70.0);
        drag(window, at(button, 0, 35), at(button, -20, 35));
        QCOMPARE(button->x(), 120.0);
        QCOMPARE(button->width(), 170.0);

        //框选, Ctrl 多选, 复制粘贴删除, 方向键
        editor->setProperty("tool", "文本");
        drag(window, at(page, 400, 100), at(page, 500, 140));
        editor->setProperty("tool", "");
        click(window, at(page, 700, 600));
        QCOMPARE(list(editor, "selection").size(), 0);
        drag(window, at(page, 50, 50), at(page, 600, 300));
        QCOMPARE(list(editor, "selection").size(), 2);
        click(window, at(button, 20, 20), Qt::ControlModifier);
        QCOMPARE(list(editor, "selection").size(), 1);
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
        QCOMPARE(list(page, "controls").size(), 3);
        QTest::keyClick(window, Qt::Key_Delete);
        QCOMPARE(list(page, "controls").size(), 2);
        click(window, at(button, 20, 20));
        QTest::keyClick(window, Qt::Key_Right);
        QCOMPARE(button->x(), 121.0);

        //撤销和重做
        const int undoCount = list(page, "controls").size();
        QTest::keyClick(window, Qt::Key_Delete);
        QCOMPARE(list(page, "controls").size(), undoCount - 1);
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
        page = item(editor->property("current"));
        QCOMPARE(list(page, "controls").size(), undoCount);
        QTest::keyClick(window, Qt::Key_Y, Qt::ControlModifier);
        page = item(editor->property("current"));
        QCOMPARE(list(page, "controls").size(), undoCount - 1);
        call(editor, "undo");
        page = item(editor->property("current"));
        for (const QVariant &value : list(page, "controls")) {
            if (item(value)->property("type").toString() == "按钮")
                button = item(value);
        }
        QCOMPARE(button->x(), 121.0);
        QTest::qWait(50);

        //在属性框里按删除键和方向键只编辑文字, 不能动到控件
        click(window, at(button, 20, 20));
        QTest::qWait(50);
        QQuickItem *field = findField(window->contentItem(), "按钮");
        QVERIFY(field);
        click(window, at(field, 10, 10));
        QVERIFY(field->hasActiveFocus());
        for (Qt::Key key : {Qt::Key_Up, Qt::Key_Down, Qt::Key_Home, Qt::Key_Right, Qt::Key_Left, Qt::Key_Delete})
            QTest::keyClick(window, key);
        QCOMPARE(field->property("text").toString(), QString("钮"));
        QCOMPARE(list(page, "controls").size(), undoCount);
        QCOMPARE(button->position(), QPointF(121, 160));
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(button->property("text").toString(), QString("钮"));
        call(editor, "setProperty", "text", "按钮");

        //设备, 标签, 报警
        QObject *device = object(window, "deviceDialog");
        call(device, "edit", "");
        QObject *tables = object(window, "tableEditor");
        QMetaObject::invokeMethod(device, "close");
        {
            call(device, "edit", "");
            shot(window, "device");
            call(device, "submit");
        }
        //改端口指向模拟从站
        QObject *store = engine.singletonInstance<QObject *>(qmlTypeId("App.Native", 1, 0, "Store"));
        QVERIFY(store);
        QStringList devices = stored(m_project, "device");
        QCOMPARE(devices.size(), 1);
        bool written;
        QMetaObject::invokeMethod(store, "write", Q_RETURN_ARG(bool, written), Q_ARG(QString, "device"),
                                  Q_ARG(QStringList, QStringList{"设备1"}),
                                  Q_ARG(QStringList, QStringList{devices[0].replace("\"502\"", "\"15022\"")}));
        QVERIFY(written);

        call(window, "editTags");
        call(tables, "add", QVariantMap{{"name", "液位"}, {"device", "设备1"}, {"period", "100"}, {"unit", "%"}, {"group", "一车间/水箱"}, {"description", "清水池液位"}});
        const QStringList more{"进水温度", "出水压力", "水泵运行", "累计流量"};
        for (const QString &name : more)
            call(tables, "add", QVariantMap{{"name", name}, {"device", "设备1"}, {"address", "1"}, {"group", "一车间/水泵"}});
        //批量修改
        call(tables, "select", QVariantList{1, 2, 3, 4});
        call(tables, "setValue", "period", "500");
        shot(window, "tags-batch");
        call(tables, "select", QVariantList{0});
        shot(window, "tags");
        call(tables, "submit");
        QVERIFY(stored(m_project, "tag").value(0).contains("液位1"));
        QCOMPARE(stored(m_project, "tag").size(), 5);
        QVERIFY(stored(m_project, "tag").value(4).contains("\"period\":\"500\""));
        call(window, "editAlarms");
        call(tables, "add", QVariantMap{{"name", "高液位"}, {"tag", "液位1"}, {"limit", "70"}, {"level", "紧急"}, {"message", "液位过高"}});
        call(tables, "submit");

        //属性面板: 绑定标签, 窗口改名
        click(window, at(button, 20, 20));
        call(editor, "setProperty", "tag", "液位1");
        call(editor, "setProperty", "writeMode", "写值");
        call(editor, "setProperty", "writeValue", "40");
        click(window, at(page, 700, 600));
        call(editor, "setProperty", "pageName", "主页");
        QCOMPARE(page->property("pageName").toString(), QString("主页"));

        //铺一排工业组件
        const QStringList types{"指示灯", "开关", "电机", "水泵", "阀门", "仪表盘", "液位计", "温度计", "数码管", "矩形", "多边形", "线条", "输入", "图片", "趋势图"};
        for (int i = 0; i < types.size(); ++i) {
            const bool trend = types[i] == "趋势图";
            QVariantMap data{{"type", types[i]}, {"x", trend ? 20 : 20 + (i % 7) * 130}, {"y", trend ? 560 : 240 + (i / 7) * 150}};
            if (!trend) {
                data["width"] = 110;
                data["height"] = 110;
            } else {
                data["width"] = 860;
                data["height"] = 220;
            }
            if (!QStringList{"矩形", "多边形", "线条", "图片"}.contains(types[i]))
                data["binding"] = QVariantMap{{"tag", "液位1"}};
            call(editor, "addControl", data);
        }
        QCOMPARE(list(page, "controls").size(), 2 + types.size());
        click(window, at(page, 700, 20));
        click(window, at(button, 20, 20));
        shot(window, "editor");

        QVERIFY(editor->property("modified").toBool());
        QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
        QVERIFY(!editor->property("modified").toBool());
        QCOMPARE(stored(m_project, "page").size(), 1);
        QCOMPARE(storedPage(m_project)["childItems"].toArray().size(), 2 + types.size());
        QCOMPARE(storedPage(m_project)["pageInfo"].toObject()["pageName"].toString(), QString("主页"));
        QObject *snapshots = object(window, "snapshotDialog");
        QVERIFY(snapshots);
        QMetaObject::invokeMethod(snapshots, "show");
        shot(window, "snapshots");
        QMetaObject::invokeMethod(snapshots, "close");
        window->close();
    }

    void runtime()
    {
        Engine rt;
        QVERIFY(rt.load(m_project, QCoreApplication::applicationDirPath() + "/drivers"));
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("startProject", m_project);
        engine.rootContext()->setContextProperty("debugMode", true);
        engine.rootContext()->setContextProperty("Rt", &rt);
        QQuickWindow *window = load(engine, "qrc:/runtime/Main.qml");
        QVERIFY(window);
        rt.start();

        QQuickItem *page = item(window->property("currentPage"));
        QVERIFY(page);
        QQuickItem *button = nullptr, *lamp = nullptr, *trend = nullptr;
        for (const QVariant &value : list(page, "controls")) {
            QQuickItem *control = item(value);
            const QString type = control->property("type").toString();
            if (type == "按钮") button = control;
            if (type == "指示灯") lamp = control;
            if (type == "趋势图") trend = control;
        }
        QVERIFY(button && lamp && trend);
        QTRY_COMPARE(lamp->property("display").toString(), QString("72 %"));
        QTRY_COMPARE(rt.alarms()->unacked(), 1);
        click(window, at(button, 20, 20));
        QTRY_COMPARE(reg(0), quint16(40));
        QTRY_COMPARE(lamp->property("display").toString(), QString("40 %"));
        QTest::qWait(1200);
        shot(window, "runtime");
        QMetaObject::invokeMethod(window->findChild<QObject *>("alarmDialog"), "open");
        window->close();
        rt.stop();
    }

    //图片存进工程文件, 另存后仍然完整; 只有一个文件
    void projectFile()
    {
        QImage picture(16, 16, QImage::Format_RGB32);
        picture.fill(Qt::red);
        const QString source = m_dir.filePath("picture.png");
        QVERIFY(picture.save(source));

        QQmlApplicationEngine engine;
        QQuickWindow *window = load(engine, "qrc:/editor/Main.qml");
        QVERIFY(window);
        call(window, "openPath", m_project);
        QObject *editor = object(window, "editor");
        QVERIFY(call(editor, "addControl", QVariantMap{{"type", "图片"}, {"x", 900}, {"y", 20}}).isValid());
        call(editor, "setProperty", "imageSource", QUrl::fromLocalFile(source).toString());
        QVERIFY(call(window, "save").toBool());
        QVERIFY(QFile::remove(source));

        const QJsonArray children = storedPage(m_project)["childItems"].toArray();
        const QString asset = children.last().toObject()["imageSource"].toString();
        QVERIFY(asset.startsWith("asset:"));

        //另存: 未保存的修改只进入新文件
        call(editor, "setProperty", "x", 777);
        call(window, "saveAs", m_dir.filePath("other.apc"));
        QCOMPARE(storedPage(m_project)["childItems"].toArray(), children);
        ProjectDb copy;
        QVERIFY(copy.open(m_dir.filePath("other.apc")));
        QVERIFY(!copy.asset(asset.mid(6)).isEmpty());
        QCOMPARE(storedPage(m_dir.filePath("other.apc"))["childItems"].toArray().last().toObject()["x"].toInt(), 777);
        QVERIFY(QDir(m_dir.path()).entryList(QDir::Dirs | QDir::NoDotAndDotDot).isEmpty());

        //有未保存修改时关闭窗口要先询问
        call(editor, "setProperty", "width", 120);
        window->close();
        QVERIFY(window->isVisible());
    }
};

int main(int argc, char *argv[])
{
    //不读写用户自己的设置
    QTemporaryDir config;
    qputenv("XDG_CONFIG_HOME", config.path().toUtf8());
    QApplication app(argc, argv);
    setupApplication("tst_ui");
    TestUi test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_ui.moc"
