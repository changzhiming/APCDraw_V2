#include <QApplication>
#include <QDirIterator>
#include <QJsonDocument>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>
#include "appsetup.h"
#include "core/projectdb.h"
#include "core/runtime.h"
#include "modbustcpserver.h"
#include "system.h"

//编辑器和运行界面的端到端测试. 设置环境变量 APC_SHOTS=目录 可保存截图
class TestUi : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    TestModbusServer m_server;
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
    //拖动无边框窗口: 程序按屏幕鼠标位置计算, 模拟事件不移动指针, 需要一起移动
    static void dragFrame(QQuickWindow *window, const QPoint &from, const QPoint &offset)
    {
        const QPoint start = window->mapToGlobal(from);
        QCursor::setPos(start);
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, from, 600);
        QCursor::setPos(start + offset);
        QTest::mouseMove(window, window->mapFromGlobal(start + offset));
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, window->mapFromGlobal(start + offset), 50);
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
        m_server.data(TestModbusServer::HoldingRegisters, quint16(address), &value);
        return value;
    }
    static QQuickWindow *load(QQmlApplicationEngine &engine, const QString &url)
    {
        setupQmlEngine(engine);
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
    //每项测试从默认的界面状态开始
    void init() { QSettings().clear(); }

    //重新启动后恢复两侧面板
    void rememberPanels()
    {
        for (int run = 0; run < 2; ++run) {
            QQmlApplicationEngine engine;
            QQuickWindow *window = load(engine, "qrc:/editor/Main.qml");
            QVERIFY(window);
            QCOMPARE(window->property("leftTab").toString(), QString(run ? "devices" : ""));
            QCOMPARE(window->property("rightTab").toString(), QString(run ? "properties" : ""));
            window->setProperty("leftTab", "devices");
            window->setProperty("rightTab", "properties");
        }
    }

    void initTestCase()
    {
        m_server.setRegisterCount(TestModbusServer::HoldingRegisters, 100);
        m_server.setPort(15022);
        QVERIFY(m_server.listen());
        m_server.setData(TestModbusServer::HoldingRegisters, 0, 72);
        m_project = m_dir.filePath("demo.apc");
        registerQmlTypes();
    }

    void editor()
    {
        QQmlApplicationEngine engine;
        QQuickWindow *window = load(engine, "qrc:/editor/Main.qml");
        QVERIFY(window);
        window->resize(1440, 900);
        window->setProperty("rightTab", "properties");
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
        //停在边和角上时光标变为拉伸样式, 包括不是中点的位置
        const auto cursorAt = [&](qreal x, qreal y) {
            QTest::mouseMove(window, at(button, x, y) + QPoint(1, 1));
            QTest::qWait(50);
            QTest::mouseMove(window, at(button, x, y));
            QTest::qWait(50);
            return window->cursor().shape();
        };
        QCOMPARE(cursorAt(40, button->height()), Qt::SizeVerCursor);
        QCOMPARE(cursorAt(button->width(), 20), Qt::SizeHorCursor);
        QCOMPARE(cursorAt(button->width(), button->height()), Qt::SizeFDiagCursor);
        QCOMPARE(cursorAt(button->width(), 0), Qt::SizeBDiagCursor);
        QCOMPARE(cursorAt(button->width() / 2, button->height() / 2), Qt::SizeAllCursor);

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

        //设备, 变量, 报警
        QObject *device = object(window, "deviceDialog");
        call(device, "edit", "");
        QObject *tables = object(window, "tableEditor");
        QMetaObject::invokeMethod(device, "close");
        {
            call(device, "edit", "");
            shot(window, "device");
            call(device, "submit");
        }
        QCOMPARE(stored(m_project, "device").size(), 0);     //保存工程前不写文件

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
        QCOMPARE(stored(m_project, "tag").size(), 0);
        //变量也能撤销和重做
        QObject *sidebar = window->findChild<QObject *>("sidebar");
        QVERIFY(sidebar);
        call(editor, "undo");
        call(editor, "undo");
        QCOMPARE(list(sidebar, "devices").size(), 0);
        call(editor, "redo");
        QCOMPARE(list(sidebar, "devices").size(), 1);
        call(editor, "redo");
        page = item(editor->property("current"));
        for (const QVariant &value : list(page, "controls")) {
            if (item(value)->property("type").toString() == "按钮")
                button = item(value);
        }
        call(window, "editAlarms");
        call(tables, "add", QVariantMap{{"name", "高液位"}, {"tag", "液位1"}, {"limit", "70"}, {"level", "紧急"}, {"message", "液位过高"}});
        call(tables, "submit");

        //属性面板: 绑定变量, 窗口改名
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
        QCOMPARE(stored(m_project, "device").size(), 1);
        QCOMPARE(stored(m_project, "tag").size(), 5);
        QVERIFY(stored(m_project, "tag").value(0).contains("液位1"));
        QVERIFY(stored(m_project, "tag").value(4).contains("\"period\":\"500\""));
        QCOMPARE(stored(m_project, "alarm").size(), 1);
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
        //加一个不显示的窗口
        {
            ProjectDb db;
            QVERIFY(db.open(m_project));
            QVector<ProjectDb::Row> pages = db.read("page");
            pages.append(ProjectDb::Row{"第二页", R"({"pageInfo":{"pageName":"第二页","windowType":"嵌入式窗口","refreshInterval":500},"childItems":[
                {"type":"文本","x":10,"y":10,"width":200,"height":40,"binding":{"tag":"进水温度1"}}]})"});
            pages[0].data.replace("\"writeMode\":\"写值\"", "\"confirm\":\"true\",\"writeMode\":\"写值\"");
            QVERIFY(db.write("page", pages));
            //设备端口指向模拟从站
            QVector<ProjectDb::Row> devices = db.read("device");
            devices[0].data.replace("\"502\"", "\"15022\"");
            QVERIFY(db.write("device", devices));
        }
        Runtime rt;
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
        QTRY_COMPARE(rt.unacked(), 1);
        //刷新周期跟随显示的窗口
        QCOMPARE(rt.refreshInterval(), 100);
        QMetaObject::invokeMethod(window, "openPage", Q_ARG(QVariant, "第二页"), Q_ARG(QVariant, true));
        QCOMPARE(rt.refreshInterval(), 500);
        QMetaObject::invokeMethod(window, "openPage", Q_ARG(QVariant, "主页"), Q_ARG(QVariant, true));
        QCOMPARE(rt.refreshInterval(), 100);
        //触发变量读不到时不写入, 但仍然跳转
        const QVariant saved = button->property("binding");
        button->setProperty("binding", QVariantMap{{"tag", "读不到"}, {"targetPage", "第二页"}});
        QMetaObject::invokeMethod(button, "click");
        QCOMPARE(item(window->property("currentPage"))->property("pageName").toString(), QString("第二页"));
        QMetaObject::invokeMethod(window, "openPage", Q_ARG(QVariant, "主页"), Q_ARG(QVariant, true));
        button->setProperty("binding", saved);
        //需要确认的按钮: 取消不写, 确认后写入并显示结果
        QObject *confirm = object(window, "confirmDialog");
        click(window, at(button, 20, 20));
        QTRY_VERIFY(confirm->property("opened").toBool());
        shot(window, "confirm");
        QMetaObject::invokeMethod(confirm, "close");
        QTRY_VERIFY(!confirm->property("visible").toBool());
        QTest::qWait(200);
        QCOMPARE(reg(0), quint16(72));
        click(window, at(button, 20, 20));
        QTRY_VERIFY(confirm->property("opened").toBool());
        QMetaObject::invokeMethod(confirm, "close");
        confirm->property("action").value<QJSValue>().call();
        QCOMPARE(button->property("writeState").toString(), QString("写入中"));
        QTRY_COMPARE(button->property("writeState").toString(), QString("成功"));
        QTRY_COMPARE(reg(0), quint16(40));
        QTRY_COMPARE(lamp->property("display").toString(), QString("40 %"));
        QTest::qWait(1200);
        shot(window, "runtime");
        //值超出范围: 明确显示失败
        button->setProperty("binding", QVariantMap{{"tag", "液位1"}, {"writeMode", "写值"}, {"writeValue", "99999"}});
        click(window, at(button, 20, 20));
        QTRY_COMPARE(button->property("writeState").toString(), QString("失败"));
        shot(window, "failed");
        QMetaObject::invokeMethod(window->findChild<QObject *>("monitor"), "open");
        shot(window, "monitor");
        QMetaObject::invokeMethod(window->findChild<QObject *>("monitor"), "close");
        QTest::qWait(300);

        //只有显示的窗口刷新, 其他窗口打开时才创建
        TagItem *level = rt.tag("液位1"), *other = rt.tag("进水温度1");
        QVERIFY(level->watched());
        QVERIFY(!other->watched());
        call(window, "openPage", "第二页", false);
        QVERIFY(other->watched());
        QVERIFY(!level->watched());
        QCOMPARE(lamp->property("display").toString(), QString("---"));
        m_server.setData(TestModbusServer::HoldingRegisters, 0, 55);
        QTRY_COMPARE(level->value().toDouble(), 55.0);
        call(window, "openPage", "主页", false);
        QCOMPARE(lamp->property("display").toString(), QString("55 %"));
        QVERIFY(!other->watched());
        QTRY_VERIFY(!list(trend->childItems().first()->childItems().first(), "series").isEmpty());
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
        QObject *library = object(window, "imageLibrary");
        call(library, "importUrls", QVariantList{QUrl::fromLocalFile(source).toString()}, "测试");
        call(editor, "setProperty", "imageSource", library->property("selected"));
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

    //图库导入文件夹, 图片按变量值切换, 数据无效时不显示状态图片
    void imageStates()
    {
        QDir(m_dir.path()).mkpath("lib/泵");
        const QList<QPair<QString, Qt::GlobalColor>> pictures{{"停止", Qt::gray}, {"运行", Qt::green}, {"故障", Qt::red}, {"无效", Qt::yellow}};
        for (const auto &picture : pictures) {
            QImage image(64, 64, QImage::Format_RGB32);
            image.fill(picture.second);
            QVERIFY(image.save(m_dir.filePath("lib/泵/" + picture.first + ".png")));
        }
        const QString project = m_dir.filePath("images.apc");
        {
            QQmlApplicationEngine engine;
            QQuickWindow *window = load(engine, "qrc:/editor/Main.qml");
            QVERIFY(window);
            window->resize(1440, 900);
            window->setProperty("rightTab", "properties");
            call(window, "createPath", project);
            QObject *editor = object(window, "editor");
            call(editor, "addPage", false);
            call(window, "editTags");
            QObject *tables = object(window, "tableEditor");
            call(tables, "add", QVariantMap{{"name", "状态"}, {"device", ""}});
            call(tables, "submit");

            QObject *library = object(window, "imageLibrary");
            QMetaObject::invokeMethod(library, "manage");
            const QString folder = QUrl::fromLocalFile(m_dir.filePath("lib")).toString();
            QCOMPARE(call(library, "importFolder", folder).toInt(), 4);
            QCOMPARE(call(library, "importFolder", folder).toInt(), 0);
            shot(window, "library");
            QMetaObject::invokeMethod(library, "close");

            QStringList sources;
            call(editor, "addControl", QVariantMap{{"type", "图片"}, {"x", 100}, {"y", 100}, {"width", 160}, {"height", 160}});
            for (const auto &picture : pictures) {
                QDirIterator it(m_dir.filePath("lib"), {picture.first + ".png"}, QDir::Files, QDirIterator::Subdirectories);
                call(library, "importUrls", QVariantList{QUrl::fromLocalFile(it.next()).toString()}, "泵");
                sources.append(library->property("selected").toString());
            }
            const QString states = QString(R"([{"when":"0","image":"%1"},{"when":"1","image":"%2"},{"when":">=2","image":"%3"}])")
                    .arg(sources[0], sources[1], sources[2]);
            call(editor, "setProperty", "tag", "状态1");
            call(editor, "setProperty", "stateImages", states);
            call(editor, "setProperty", "badImage", sources[3]);
            shot(window, "image-states");

            //在选图框里给状态换图
            QObject *panel = window->findChild<QObject *>("properties");
            QVERIFY(panel);
            QObject *form = panel->findChild<QObject *>("form");
            QVERIFY(form);
            QTest::qWait(50);      //属性面板是延后刷新的
            call(form, "pickState", "stateImages", 0);
            QTRY_VERIFY(library->property("opened").toBool());
            shot(window, "pick");
            library->setProperty("selected", sources[3]);
            QMetaObject::invokeMethod(library, "accept");
            QQuickItem *control = item(list(editor, "selection").first());
            QCOMPARE(control->property("stateImages").value<QJSValue>().property(0).property("image").toString(), sources[3]);
            call(editor, "undo");
            QVERIFY(call(window, "save").toBool());
        }
        QCOMPARE(stored(project, "image").size(), 4);
        QVERIFY(stored(project, "image").first().contains("泵"));
        const QJsonObject data = storedPage(project)["childItems"].toArray().first().toObject();
        const QJsonArray states = data["stateImages"].toArray();
        QCOMPARE(states.size(), 3);
        const QString stopped = states[0].toObject()["image"].toString();
        QVERIFY(stopped != data["badImage"].toString());

        Runtime rt;
        QVERIFY2(rt.load(project, QString()), qPrintable(rt.error()));
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("startProject", project);
        engine.rootContext()->setContextProperty("debugMode", false);
        engine.rootContext()->setContextProperty("Rt", &rt);
        rt.start();
        QQuickWindow *window = load(engine, "qrc:/runtime/Main.qml");
        QVERIFY(window);
        QQuickItem *control = item(list(item(window->property("currentPage")), "controls").first());
        QQuickItem *visual = control->childItems().first()->childItems().first();
        QTRY_COMPARE(visual->property("shown").toString(), stopped);
        for (int i = 1; i <= 2; ++i) {
            QCOMPARE(rt.write("状态1", i), QString());
            QTRY_COMPARE(visual->property("shown").toString(), states[i].toObject()["image"].toString());
        }
        shot(window, "image-runtime");
        QCOMPARE(rt.write("状态1", 0.5), QString());      //UInt16 内存变量: 不匹配任何状态时显示默认图片
        QTRY_COMPARE(visual->property("shown").toString(), QString());
        window->close();
        rt.stop();
    }

    //新控件都能创建; 状态规则, 显示/联锁条件, 写入范围, 增减和跳转
    void widgetsAndRules()
    {
        const QString project = m_dir.filePath("widgets.apc");
        const QStringList types{"文本", "按钮", "输入", "滑块", "下拉选择", "时钟", "矩形", "圆形", "多边形", "线条",
                                "指示灯", "开关", "状态文本", "数值卡", "仪表盘", "进度条", "数码管", "趋势图", "报警列表",
                                "电机", "水泵", "风机", "阀门", "流动管道", "传送带", "储罐", "液位计", "温度计"};
        {
            QQmlApplicationEngine engine;
            QQuickWindow *window = load(engine, "qrc:/editor/Main.qml");
            QVERIFY(window);
            window->resize(1440, 900);
            call(window, "createPath", project);
            QObject *editor = object(window, "editor");
            call(editor, "addPage", false);
            call(window, "editTags");
            QObject *tables = object(window, "tableEditor");
            call(tables, "add", QVariantMap{{"name", "值"}, {"device", ""}});
            call(tables, "add", QVariantMap{{"name", "手动"}, {"device", ""}});
            call(tables, "submit");

            for (int i = 0; i < types.size(); ++i) {
                const bool wide = types[i] == "趋势图" || types[i] == "报警列表";
                call(editor, "addControl", QVariantMap{{"type", types[i]}, {"x", 10 + i % 6 * 165}, {"y", 10 + i / 6 * 110},
                                                       {"width", wide ? 160 : types[i] == "滑块" ? 150 : 100},
                                                       {"height", types[i] == "滑块" ? 40 : 90},
                                                       {"binding", QVariantMap{{"tag", "值1"}}}});
                QCOMPARE(list(editor, "selection").size(), 1);
            }
            //边缘标签: 点击展开, 再点收起
            QQuickItem *canvas = item(window->property("canvas"));
            const qreal wide = canvas->width();
            const auto clickTab = [&](const QString &key) {
                QList<QQuickItem *> items{window->contentItem()};
                QQuickItem *tab = nullptr;
                while (!tab && !items.isEmpty()) {
                    QQuickItem *next = items.takeFirst();
                    if (next->objectName() == "tab-" + key)
                        tab = next;
                    items += next->childItems();
                }
                QVERIFY(tab);
                QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                                  tab->mapToScene(QPointF(tab->width() / 2, tab->height() / 2)).toPoint());
            };
            shot(window, "tabs-closed");

            //无边框窗口: 拖动标题栏移动, 拖动右下角缩放, 最大化按钮
            QVERIFY(window->flags() & Qt::FramelessWindowHint);
            const QPoint position = window->position();
            const QSize size = window->size();
            dragFrame(window, QPoint(700, 18), QPoint(40, 30));
            QTRY_COMPARE(window->position(), position + QPoint(40, 30));
            window->setPosition(position);
            dragFrame(window, QPoint(size.width() - 3, size.height() - 3), QPoint(-40, -20));
            QTRY_COMPARE(window->size(), size - QSize(40, 20));
            window->resize(size);
            QTest::qWait(100);
            QTest::keyClick(window, Qt::Key_F, Qt::AltModifier);
            QTest::qWait(200);
            shot(window, "menu");
            QTest::keyClick(window, Qt::Key_Escape);
            QTest::qWait(200);
            clickTab("library");
            QTRY_COMPARE(canvas->width(), wide - 250);
            shot(window, "tabs-library");
            clickTab("properties");
            QTRY_COMPARE(canvas->width(), wide - 250 - 320);
            clickTab("tags");
            QCOMPARE(window->property("leftTab").toString(), QString("tags"));
            QObject *sidebar = window->findChild<QObject *>("sidebar");
            call(sidebar, "bindTag", "手动1");
            QCOMPARE(item(list(editor, "selection").first())->property("binding").value<QJSValue>().property("tag").toString(),
                     QString("手动1"));
            shot(window, "tabs-tags");
            call(sidebar, "bindTag", "值1");
            clickTab("tags");
            QCOMPARE(window->property("leftTab").toString(), QString());
            shot(window, "widgets");
            for (double zoom : {1.331, 2.1436, 0.5}) {      //滚轮缩放后的网格
                call(canvas, "setZoom", zoom);
                shot(window, "zoom-" + QString::number(qRound(zoom * 100)));
            }
            call(canvas, "setZoom", 1.0);

            //属性面板修改状态规则和绑定
            const auto select = [&](const QString &type) {
                QVariantList controls = list(item(window->property("editor").value<QObject *>()->property("current")), "controls");
                call(editor, "setSelection", QVariantList{controls.at(types.indexOf(type))});
                return item(controls.at(types.indexOf(type)));
            };
            QQuickItem *lamp = select("指示灯");
            call(editor, "setProperty", "rules", "[{\"when\":\">=5\",\"color\":\"#dc2626\"}]");
            call(editor, "setProperty", "visibleWhen", "<50");
            call(editor, "setProperty", "blinkWhen", ">=5");
            QCOMPARE(lamp->property("rules").value<QJSValue>().property("length").toInt(), 1);
            QTest::qWait(50);
            shot(window, "rules-panel");
            select("状态文本");
            QTest::qWait(50);
            shot(window, "state-panel");
            select("按钮");
            call(editor, "setProperty", "writeMode", "加");
            call(editor, "setProperty", "writeValue", "4");
            call(editor, "setProperty", "writeMax", "6");
            call(editor, "setProperty", "enableExpr", "tag('手动1') == 1");
            call(editor, "setProperty", "targetPage", "窗口1");
            QQuickItem *button = item(list(editor, "selection").first());
            call(editor, "setProperty", "showTag", "手动1");
            call(editor, "setProperty", "decimals", "1");
            QCOMPARE(button->property("caption").toString(), QString("##"));     //默认文字不显示
            call(editor, "setProperty", "text", "设定");
            QCOMPARE(button->property("caption").toString(), QString("设定  ##"));
            //变量改名时跟着改
            const auto bound = [&](const QString &key) {
                return button->property("binding").value<QJSValue>().property(key).toString();
            };
            call(editor, "renameTags", QVariantMap{{"手动1", "联锁"}});
            QCOMPARE(bound("showTag"), QString("联锁"));
            call(editor, "renameTags", QVariantMap{{"联锁", "手动1"}});
            QTest::qWait(300);
            shot(window, "button-panel");

            //变量列表: 双击打开编辑并定位, 不改绑定; 单击绑定
            clickTab("tags");
            QTest::qWait(500);
            QQuickItem *tagRow = nullptr;
            QList<QQuickItem *> pending{item(QVariant::fromValue(sidebar))};
            while (!tagRow && !pending.isEmpty()) {
                QQuickItem *next = pending.takeFirst();
                if (next->isVisible() && QString(next->metaObject()->className()).startsWith("ListRow")
                        && next->property("text").toString() == "手动1")
                    tagRow = next;
                pending += next->childItems();
            }
            QVERIFY(tagRow);
            const QPoint rowCenter = at(tagRow, 60, tagRow->height() / 2);
            QTest::mouseDClick(window, Qt::LeftButton, Qt::NoModifier, rowCenter);
            QTRY_VERIFY(tables->property("opened").toBool());
            QTest::qWait(700);
            QCOMPARE(bound("tag"), QString("值1"));
            const int selectedRow = list(tables, "selection").value(0, -1).toInt();
            QCOMPARE(list(tables, "rows").at(selectedRow).toMap()["name"].toString(), QString("手动1"));
            shot(window, "tag-double-click");
            QMetaObject::invokeMethod(tables, "close");
            QTRY_VERIFY(!tables->property("visible").toBool());
            click(window, rowCenter);
            QTRY_COMPARE(bound("tag"), QString("手动1"));
            call(sidebar, "bindTag", "值1");
            clickTab("tags");
            select("输入");
            call(editor, "setProperty", "writeMin", "0");
            call(editor, "setProperty", "writeMax", "10");
            call(editor, "setSelection", QVariantList());
            //后台任务: 配置不全时不能提交; 变量改名时同步
            call(window, "editTasks");
            call(tables, "add", QVariantMap{{"name", "联动"}, 
                {"conditions", R"([{"tag":"值1","compare":"大于","value":"100"}])"}, {"actions", R"([{"tag":"手动1","on":"","off":""}])"}});
            call(tables, "submit");
            QVERIFY(tables->property("visible").toBool());
            QTest::qWait(300);
            QList<QQuickItem *> lists, queue{item(tables->property("contentItem"))};
            while (!queue.isEmpty()) {
                QQuickItem *next = queue.takeFirst();
                if (QString(next->metaObject()->className()).startsWith("ListField"))
                    lists.append(next);
                queue += next->childItems();
            }
            QCOMPARE(lists.size(), 2);
            const auto change = [](QObject *list, int row, const QString &key, const QString &value) {
                QVERIFY(QMetaObject::invokeMethod(list, "change", Q_ARG(QVariant, row), Q_ARG(QVariant, key), Q_ARG(QVariant, value)));
            };
            change(lists[1], 0, "on", "{值1} > 200 ? 2 : 1");
            for (int i = 1; i <= 4; ++i) {
                call(lists[1], "add");
                change(lists[1], i, "tag", "手动1");
                change(lists[1], i, "on", QString::number(i));
            }
            call(lists[1], "remove", 4);
            call(lists[0], "add");
            change(lists[0], 1, "tag", "手动1");
            change(lists[0], 1, "value", "{值1}");
            QTest::qWait(300);
            shot(window, "tasks");
            call(tables, "submit");
            QTRY_VERIFY(!tables->property("visible").toBool());
            call(window, "editTags");
            call(tables, "locate", "手动1");
            call(tables, "setValue", "name", "联锁");
            call(tables, "submit");
            QTRY_VERIFY(!tables->property("visible").toBool());
            call(window, "editTags");
            call(tables, "locate", "联锁");
            call(tables, "setValue", "name", "手动1");
            call(tables, "submit");
            QTRY_VERIFY(!tables->property("visible").toBool());

            //左侧任务面板: 单击打开并定位, 复制, 删除要确认, 新建
            clickTab("tasks");
            call(sidebar, "copyRow", "task", "联动1");
            QTest::qWait(500);
            shot(window, "task-list");
            QQuickItem *taskRow = nullptr;
            pending = {item(QVariant::fromValue(sidebar))};
            while (!taskRow && !pending.isEmpty()) {
                QQuickItem *next = pending.takeFirst();
                if (next->isVisible() && QString(next->metaObject()->className()).startsWith("ListRow")
                        && next->property("text").toString().startsWith("联动11"))
                    taskRow = next;
                pending += next->childItems();
            }
            QVERIFY(taskRow);
            click(window, at(taskRow, 60, taskRow->height() / 2));
            QTRY_VERIFY(tables->property("opened").toBool());
            QCOMPARE(list(tables, "selection").value(0, -1).toInt(), 1);
            call(tables, "removeSelection");
            call(tables, "submit");
            QTRY_VERIFY(!tables->property("visible").toBool());
            clickTab("alarms");
            QMetaObject::invokeMethod(sidebar, "addRow", Q_ARG(QString, "alarm"));
            QTRY_VERIFY(tables->property("opened").toBool());
            QCOMPARE(list(tables, "rows").size(), 1);
            QMetaObject::invokeMethod(tables, "close");
            QTRY_VERIFY(!tables->property("visible").toBool());
            clickTab("alarms");

            call(editor, "setProperty", "pageName", "总览");
            call(editor, "setProperty", "refreshInterval", "10");
            QCOMPARE(object(editor, "current")->property("refreshInterval").toInt(), 50);      //不低于下限
            QTest::qWait(300);
            shot(window, "page-panel");
            QCOMPARE(select("按钮")->property("binding").value<QJSValue>().property("targetPage").toString(), QString("总览"));
            QVERIFY(call(window, "save").toBool());
            const QStringList tasks = stored(project, "task");
            QCOMPARE(tasks.size(), 1);
            QCOMPARE(QJsonDocument::fromJson(tasks[0].toUtf8()).object()["actions"].toString().count("\"手动1\""), 4);
            QVERIFY(tasks[0].contains("{值1} > 200"));
        }

        Runtime rt;
        QVERIFY2(rt.load(project, QString()), qPrintable(rt.error()));
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("startProject", project);
        engine.rootContext()->setContextProperty("debugMode", false);
        engine.rootContext()->setContextProperty("Rt", &rt);
        rt.start();
        QQuickWindow *window = load(engine, "qrc:/runtime/Main.qml");
        QVERIFY(window);
        const QVariantList controls = list(item(window->property("currentPage")), "controls");
        QCOMPARE(controls.size(), types.size());
        const auto control = [&](const QString &type) { return item(controls.at(types.indexOf(type))); };
        const auto value = [&]() { return rt.state("值1").value.toDouble(); };

        //联锁不满足时不能操作
        QTRY_VERIFY(!control("按钮")->isEnabled());
        QCOMPARE(rt.write("手动1", 1), QString());
        QTRY_VERIFY(control("按钮")->isEnabled());
        QMetaObject::invokeMethod(control("按钮"), "click");
        QTRY_COMPARE(value(), 4.0);
        QTRY_COMPARE(control("按钮")->property("value").toDouble(), 4.0);
        QMetaObject::invokeMethod(control("按钮"), "click");
        QTRY_COMPARE(value(), 6.0);         //限制在写入上限

        QTRY_COMPARE(control("指示灯")->property("ruleColor").toString(), QString("#dc2626"));
        QVERIFY(control("指示灯")->property("blinking").toBool());

        QMetaObject::invokeMethod(control("输入"), "submit", Q_ARG(QVariant, "11"), Q_ARG(QVariant, true));
        QCOMPARE(value(), 6.0);             //超出范围不写入
        QMetaObject::invokeMethod(control("输入"), "submit", Q_ARG(QVariant, "2"), Q_ARG(QVariant, true));
        QTRY_COMPARE(value(), 2.0);
        QTRY_COMPARE(control("状态文本")->property("ruleColor").toString(), QString("#dc2626"));
        QTRY_COMPARE(control("状态文本")->property("caption").toString(), QString("故障"));
        QTRY_COMPARE(control("按钮")->property("caption").toString(), QString("设定  1.0"));
        QVERIFY(!control("指示灯")->property("blinking").toBool());
        shot(window, "widgets-runtime");

        QCOMPARE(rt.write("值1", 60), QString());
        QTRY_VERIFY(!control("指示灯")->isVisible());

        //点动按住期间联锁失效, 仍要写回 0
        QQuickItem *button = control("按钮");
        QVariantMap binding = button->property("binding").value<QJSValue>().toVariant().toMap();
        binding["writeMode"] = "点动";
        binding.remove("targetPage");
        button->setProperty("binding", binding);
        const QPoint center = button->mapToScene(QPointF(button->width() / 2, button->height() / 2)).toPoint();
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, center);
        QTRY_COMPARE(value(), 1.0);
        QCOMPARE(rt.write("手动1", 0), QString());
        QTRY_VERIFY(!button->isEnabled());
        QTRY_COMPARE(value(), 0.0);
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, center);
        window->close();
        rt.stop();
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
