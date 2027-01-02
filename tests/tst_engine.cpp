#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlQuery>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QtTest>
#include "core/history.h"
#include "core/projectdb.h"
#include "core/runtime.h"
#include "modbustcpserver.h"

//用内置的 Modbus TCP 从站模拟设备
class TestEngine : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    TestModbusServer m_server;

    static ProjectDb::Row row(const QJsonObject &object)
    {
        return {object["name"].toString(), QJsonDocument(object).toJson(QJsonDocument::Compact)};
    }
    static QJsonObject tag(const QString &name, const QString &type, int address, const QString &area = "保持寄存器")
    {
        return {{"name", name}, {"type", type}, {"device", "plc"}, {"area", area}, {"address", address}, {"period", 50}};
    }
    quint16 reg(int address)
    {
        quint16 value = 0;
        m_server.data(TestModbusServer::HoldingRegisters, quint16(address), &value);
        return value;
    }
    void setReg(int address, quint16 value)
    {
        m_server.setData(TestModbusServer::HoldingRegisters, quint16(address), value);
    }
    bool listen()
    {
        return m_server.listen();
    }

private slots:
    void initTestCase()
    {
        for (auto type : {TestModbusServer::Coils, TestModbusServer::DiscreteInputs,
                          TestModbusServer::InputRegisters, TestModbusServer::HoldingRegisters})
            m_server.setRegisterCount(type, 100);
        m_server.setPort(15020);
        QVERIFY(listen());

        ProjectDb project;
        QVERIFY(project.create(m_dir.filePath("p.apc")));
        QVERIFY(project.write("device", {row({{"name", "plc"}, {"protocol", "Modbus TCP"}, {"url", "127.0.0.1"},
            {"port", "15020"}, {"unitId", 1}, {"timeout", 500}, {"reconnect", 200}})}));

        QJsonObject temp = tag("temp", "Int16", 0);
        temp["scale"] = "0.1";
        QJsonObject bit = tag("bit3", "Bool", 10);
        bit["bit"] = 3;
        QVERIFY(project.write("tag", {row(temp), row(tag("flow", "Float", 1)), row(tag("total", "UInt32", 3)),
                                      row(bit), row(tag("coil", "Bool", 0, "线圈")), row(tag("ro", "UInt16", 0, "输入寄存器")),
                                      row(tag("missing", "UInt16", 500)),
                                      row(tag("last", "UInt16", 98)), row(tag("last2", "UInt16", 99)), row(tag("beyond", "UInt16", 100)),
                                      row({{"name", "mem"}, {"type", "Double"}})}));
        QVERIFY(project.write("alarm", {row({{"name", "hot"}, {"tag", "temp"}, {"type", "高限"},
                                             {"limit", "50"}, {"deadband", "5"}, {"message", "温度高"}})}));
        const QString hash = Users::hashPassword("123", "s");
        QVERIFY(project.write("user", {row({{"name", "op"}, {"role", "操作员"}, {"salt", "s"}, {"hash", hash}})}));
    }

    //公式变量随引用的变量更新, 内存变量退出后保留
    void formulasAndRetain()
    {
        const QString path = m_dir.filePath("formula.apc");
        {
            ProjectDb project;
            QVERIFY(project.create(path));
            const auto memory = [](const QString &name, const QString &formula, bool retain) {
                return row({{"name", name}, {"type", "Double"}, {"readExpr", formula}, {"retain", retain ? "true" : "false"}});
            };
            QVERIFY(project.write("tag", {memory("变量1", "", true), memory("变量2", "", false),
                                          memory("商", "{变量1} / {变量2}", false), memory("两倍", "{商} * 2", false),
                                          memory("环a", "{环b}", false), memory("环b", "{环a}", false)}));
        }
        int id = 0;
        {
            Engine engine;
            QVERIFY(engine.load(path, QString()));
            engine.start();
            QCOMPARE(engine.state("商").quality, int(QualityFormula));     //除数为 0
            QCOMPARE(engine.write("变量1", 9, "", false, ++id), QString());
            QCOMPARE(engine.write("变量2", 3, "", false, ++id), QString());
            QCOMPARE(engine.value("商").toDouble(), 3.0);
            QCOMPARE(engine.value("两倍").toDouble(), 6.0);
            QVERIFY(!engine.write("商", 1, "", false, ++id).isEmpty());
            QCOMPARE(engine.state("环a").quality, int(QualityFormula));
        }
        Engine engine;
        QVERIFY(engine.load(path, QString()));
        engine.start();
        QCOMPARE(engine.value("变量1").toDouble(), 9.0);
        QCOMPARE(engine.value("变量2").toDouble(), 0.0);
    }

    //后台任务: 触发, 回差, 恢复, 执行一次与保持, 附加条件, 持续时间
    void tasks()
    {
        const QString path = m_dir.filePath("task.apc");
        {
            ProjectDb project;
            QVERIFY(project.create(path));
            QVector<ProjectDb::Row> tags;
            for (const char *name : {"变量1", "变量2", "变量3", "保持", "手动", "延时", "计数", "a1", "a2", "a3", "a4", "a5"})
                tags.append(row({{"name", name}, {"type", "Double"}}));
            QVERIFY(project.write("tag", tags));
            const QJsonObject when{{"tag", "变量1"}, {"compare", "大于"}, {"limit", "100"}, {"period", "50"}};
            const auto task = [&](const QString &name, const QJsonObject &extra) {
                QJsonObject object = when;
                object["name"] = name;
                for (auto it = extra.begin(); it != extra.end(); ++it)
                    object[it.key()] = it.value();
                return row(object);
            };
            QVERIFY(project.write("task", {
                task("联动", {{"deadband", "10"}, {"tag1", "变量2"}, {"value1", "1"}, {"restore1", "0"},
                              {"tag2", "变量3"}, {"value2", "{值} * 2"}}),
                task("保持", {{"mode", "满足期间保持"}, {"extra", "{手动} == 0"}, {"tag1", "保持"}, {"value1", "5"}}),
                task("延时", {{"hold", "600"}, {"tag1", "延时"}, {"value1", "1"}}),
                task("停用", {{"state", "停用"}, {"tag1", "手动"}, {"value1", "1"}}),
                //以上为旧格式, 以下为条件和写入不限条数的格式
                row({{"name", "任一"}, {"period", "50"}, {"join", "任一满足"},
                     {"conditions", R"([{"tag":"变量1","compare":"大于","value":"1000"},{"tag":"变量1","compare":"大于等于","value":"{变量3}"}])"},
                     {"actions", R"([{"tag":"a1","on":"1"},{"tag":"a2","on":"2"},{"tag":"a3","on":"3"},{"tag":"a4","on":"{变量1} + 4","off":"-1"}])"}}),
                row({{"name", "全部"}, {"period", "50"},
                     {"conditions", R"([{"tag":"变量1","compare":"大于","value":"100"},{"tag":"手动","compare":"等于","value":"1"}])"},
                     {"actions", R"([{"tag":"a5","on":"1","off":"0"}])"}}),
                row({{"name", "累计"}, {"period", "50"}, {"mode", "每个周期都写"}, {"conditions", "[]"},
                     {"actions", R"([{"tag":"计数","on":"{计数} + 1"}])"}}),
                row({{"name", "缺变量"}, {"period", "50"}, {"conditions", R"([{"tag":"没有","compare":"大于","value":"0"}])"},
                     {"actions", R"([{"tag":"a5","on":"9"}])"}})}));
        }
        Engine engine;
        QVERIFY(engine.load(path, QString()));
        engine.start();
        int id = 0;
        const auto set = [&](const QString &name, double value) { QCOMPARE(engine.write(name, value, "", false, ++id), QString()); };
        const auto get = [&](const QString &name) { return engine.value(name).toDouble(); };
        QTest::qWait(150);
        QCOMPARE(get("变量2"), 0.0);
        QTRY_VERIFY(get("计数") >= 3);
        QTRY_COMPARE(get("a4"), 4.0);       //0 >= {变量3}
        QCOMPARE(get("a1") + get("a2") + get("a3"), 6.0);
        set("变量1", 150);
        QTRY_COMPARE(get("变量2"), 1.0);
        QCOMPARE(get("变量3"), 300.0);
        QTRY_COMPARE(get("保持"), 5.0);
        QCOMPARE(get("延时"), 0.0);
        set("变量3", 7);
        set("保持", 7);
        QTRY_COMPARE(get("保持"), 5.0);     //保持方式重新写入
        QTest::qWait(150);
        QCOMPARE(get("变量3"), 7.0);        //执行一次的不再写
        QTRY_COMPARE(get("延时"), 1.0);
        QCOMPARE(get("a5"), 0.0);
        set("手动", 1);
        QTRY_COMPARE(get("a5"), 1.0);
        QTest::qWait(150);
        set("保持", 8);
        QTest::qWait(150);
        QCOMPARE(get("保持"), 8.0);         //附加条件不成立
        set("变量1", 95);
        QTest::qWait(150);
        QCOMPARE(get("变量2"), 1.0);        //在回差内
        set("变量1", 80);
        QTRY_COMPARE(get("变量2"), 0.0);
        QCOMPARE(get("手动"), 1.0);
        QTRY_COMPARE(get("a5"), 0.0);
    }

    //屏蔽: 恢复后仍能解除; 解除时条件成立则重新报警
    void alarmShelving()
    {
        Alarms alarms;
        QSignalSpy raised(&alarms, &Alarms::raised);
        AlarmRule rule;
        rule.name = "a";
        rule.limit = 10;
        alarms.addRule("t", rule);
        alarms.check("t", 20);
        QCOMPARE(raised.count(), 1);
        alarms.shelve("a", true, "op");
        QCOMPARE(alarms.unacked(), 0);
        alarms.acknowledge("a", "op");
        alarms.check("t", 0);
        QCOMPARE(alarms.list().size(), 1);
        alarms.check("t", 20);
        QCOMPARE(raised.count(), 1);
        alarms.shelve("a", false, "op");
        QCOMPARE(raised.count(), 2);
        QCOMPARE(alarms.unacked(), 1);
        alarms.shelve("a", true, "op");
        alarms.check("t", 0);
        alarms.shelve("a", false, "op");
        QVERIFY(alarms.list().isEmpty());
    }

    void historyCleanup()
    {
        History history(m_dir.filePath("h.history.db"));
        QVERIFY(history.open());
        const qint64 now = QDateTime::currentMSecsSinceEpoch(), old = now - 10 * 86400000LL;
        for (int i = 0; i < 6000; ++i)
            history.add("t", old + i, i);
        history.add("t", now, 1);
        QCOMPARE(history.query("t", old, old + 6000, 1000000).size(), 6000);
        history.cleanup(5);
        history.cleanup(5);
        QVERIFY(history.query("t", old, old + 6000, 1000000).isEmpty());
        QCOMPARE(history.query("t", now - 10, now + 1, 1000000).size(), 1);
    }

    //历史库损坏: 改名保留, 新建后继续记录
    void historyBroken()
    {
        const QString path = m_dir.filePath("broken.history.db");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QByteArray(8192, 'x'));
        file.close();
        History history(path);
        QVERIFY(history.open());
        history.log("系统", "", "x");
        QVERIFY(history.flush());
        QCOMPARE(history.logs("", 10).size(), 1);
        QCOMPARE(QDir(m_dir.path()).entryList({"broken.history.db.broken-*"}).size(), 1);
    }

    //版本 1 的工程: 历史和日志在工程文件里, 有拼错的字段名
    void upgrade()
    {
        const QString path = m_dir.filePath("old.apc");
        const QString page = "{\"pageInfo\":{\"windowWith\":900,\"levealJS\":\"x\"}}";
        {
            ProjectDb db;
            QVERIFY(db.create(path));
            QVERIFY(db.write("page", {{"a", page}}) && db.snapshot());
            QSqlQuery query(db.database());
            QVERIFY(query.exec("DELETE FROM meta WHERE key='version'"));
            for (const QString &statement : History::schema())
                QVERIFY(query.exec(statement));
            QVERIFY(query.exec("INSERT INTO history VALUES('t', 1000, 5)"));
            QVERIFY(query.exec("INSERT INTO log VALUES(1000, '系统', '', 'old')"));
        }
        ProjectDb db;
        QVERIFY2(db.open(path), qPrintable(db.error()));
        QVERIFY(db.read("page").first().data.contains("\"windowWidth\":900"));
        QVERIFY(db.read("page").first().data.contains("\"leaveJS\""));
        QVERIFY(db.restore(db.snapshots().first().toMap().value("id").toLongLong()));
        QVERIFY(db.read("page").first().data.contains("\"windowWidth\":900"));
        QVERIFY(!db.database().tables().contains("history") && !db.database().tables().contains("log"));
        {
            History history(ProjectDb::historyPath(path));
            QVERIFY(history.open());
            QCOMPARE(history.query("t", 0, 2000, 100).size(), 1);
            QCOMPARE(history.logs("", 10).size(), 1);
        }

        //更新版本保存的工程拒绝打开
        QVERIFY(QSqlQuery(db.database()).exec("UPDATE meta SET value='999' WHERE key='version'"));
        QVERIFY(!db.open(path));
        QVERIFY(db.error().contains("更新版本"));

        //新建同名工程: 旧历史改名保留
        QVERIFY(db.create(path));
        QVERIFY(!QFile::exists(ProjectDb::historyPath(path)));
        QCOMPARE(QDir(m_dir.path()).entryList({"old.history.db.*"}).size(), 1);
    }

    //界面线程卡住时, 采集, 报警和存储照常
    void uiBlocked()
    {
        const QString path = m_dir.filePath("ui.apc");
        QVERIFY(QFile::copy(m_dir.filePath("p.apc"), path));
        {
            ProjectDb db;
            QVERIFY(db.open(path));
            QVERIFY(db.write("page", {{"a", "{}"}}));
        }
        setReg(0, 100);
        Runtime runtime;
        QVERIFY2(runtime.load(path, QCoreApplication::applicationDirPath() + "/drivers"), qPrintable(runtime.error()));
        runtime.start();
        TagItem *item = runtime.tag("temp");
        QVERIFY(item && item == runtime.tag("temp") && !runtime.tag("nothing"));
        QTRY_COMPARE(item->value().toDouble(), 10.0);

        //从站放在测试线程, 会一起卡住, 所以用内存变量验证
        QCOMPARE(runtime.write("mem", 1, true), QString());
        QThread::msleep(1500);
        QFile history(ProjectDb::historyPath(path));
        QVERIFY(history.exists());
        {
            History reader(history.fileName());
            QVERIFY(reader.open());
            QVERIFY(!reader.query("mem", 0, QDateTime::currentMSecsSinceEpoch(), 100).isEmpty());
        }

        //权限, 写入, 只刷新被引用的变量
        QVERIFY(!runtime.write("temp", 1).isEmpty());
        QVERIFY(!runtime.login("op", "bad"));
        QVERIFY(runtime.login("op", "123"));
        //从站随测试线程一起卡住过, 引擎应已发现断线, 随后自动重连
        QTRY_VERIFY(item->value().isValid() && runtime.devices().first().toMap()["state"] != "重连中");
        runtime.acknowledge("通讯:plc");
        QTRY_COMPARE(runtime.unacked(), 0);
        QCOMPARE(runtime.watchedCount(), 0);
        {
            QSignalSpy spy(item, &TagItem::valueChanged);
            QCOMPARE(runtime.watchedCount(), 1);
            QCOMPARE(runtime.write("temp", 60), QString());
            QTRY_COMPARE(spy.count(), 1);
            QTRY_COMPARE(runtime.unacked(), 1);
        }
        QCOMPARE(runtime.watchedCount(), 0);
        runtime.acknowledge("hot");
        QTRY_COMPARE(runtime.unacked(), 0);
        runtime.stop();
        QVERIFY(!runtime.write("mem", 1, true).isEmpty());
        QVERIFY(!QFile::exists(history.fileName() + "-wal"));
    }

    //驱动没有新数据也没有报错: 数据过期
    void stale()
    {
        //只应答第一次请求, 之后连接还在但不再应答
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 15021));
        bool answered = false;
        connect(&server, &QTcpServer::newConnection, this, [&]() {
            QTcpSocket *socket = server.nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, this, [socket, &answered]() {
                const QByteArray request = socket->readAll();
                if (!answered)
                    socket->write(request.left(2) + QByteArray("\0\0\0\5\1\3\2\0\7", 9));
                answered = true;
            });
        });
        const QString path = m_dir.filePath("stale.apc");
        {
            ProjectDb db;
            QVERIFY(db.create(path));
            QVERIFY(db.write("device", {row({{"name", "plc"}, {"url", "127.0.0.1"}, {"port", "15021"}, {"timeout", 60000}})}));
            QVERIFY(db.write("tag", {row(tag("a", "UInt16", 0)), row({{"name", "orphan"}, {"device", "没有"}})}));
        }
        Engine engine;
        QVERIFY(engine.load(path, QCoreApplication::applicationDirPath() + "/drivers"));
        engine.start();
        QCOMPARE(engine.state("orphan").quality, int(QualityConfig));
        QTRY_VERIFY(engine.value("a").isValid());
        QTRY_COMPARE_WITH_TIMEOUT(engine.state("a").quality, int(QualityStale), 10000);
        QVERIFY(!engine.value("a").isValid());
        QVERIFY(engine.state("a").time > 0);
    }

    //大量变量的加载时间不能随数量平方增长
    void manyTags()
    {
        const int count = 100000;
        QVector<ProjectDb::Row> tags, alarms;
        for (int i = 0; i < count; ++i) {
            const QString name = QString("t%1").arg(i);
            tags.append(row({{"name", name}, {"type", "Double"}}));
            if (i % 10 == 0)
                alarms.append(row({{"name", "a" + name}, {"tag", name}, {"limit", "1e9"}}));
        }
        {
            ProjectDb db;
            QVERIFY(db.create(m_dir.filePath("many.apc")));
            QVERIFY(db.write("tag", tags) && db.write("alarm", alarms));
        }
        QElapsedTimer timer;
        timer.start();
        Engine engine;
        QVERIFY(engine.load(m_dir.filePath("many.apc"), QString()));
        engine.start();
        const qint64 load = timer.restart();
        for (int i = 0; i < count; ++i)
            engine.write(QString("t%1").arg(i), i + 1, QString(), true, i + 1);
        const qint64 update = timer.restart();
        engine.stop();
        qInfo() << count << "个变量: 加载" << load << "ms, 全部更新" << update << "ms, 存盘" << timer.elapsed() << "ms";
        QVERIFY(load < 20000);
        QVERIFY(update < 10000);
    }

    //版本备份与另存
    void projectFile()
    {
        const QString path = m_dir.filePath("v.apc");
        ProjectDb db;
        QVERIFY(db.create(path));
        QVERIFY(db.write("page", {{"a", "1"}}));
        QVERIFY(db.putAsset("x.png", "data"));
        QVERIFY(db.snapshot());
        QVERIFY(db.snapshot());
        QCOMPARE(db.snapshots().size(), 1);
        QVERIFY(db.write("page", {{"b", "2"}}));
        QVERIFY(db.restore(db.snapshots().first().toMap().value("id").toLongLong()));
        QCOMPARE(db.read("page").first().name, QString("a"));
        QCOMPARE(db.snapshots().size(), 2);
        QVERIFY(!db.write("page", {{"dup", "1"}, {"dup", "2"}}));
        QCOMPARE(db.read("page").size(), 1);

        QVERIFY(db.copyTo(m_dir.filePath("copy.apc")));
        ProjectDb copy;
        QVERIFY(copy.open(m_dir.filePath("copy.apc")));
        QCOMPARE(copy.asset("x.png"), QByteArray("data"));
        QCOMPARE(copy.read("page").first().data, QString("1"));
        QCOMPARE(copy.snapshots().size(), 2);

        //关闭后只剩一个文件, 打开无关文件不改动它
        db.close();
        QVERIFY(!QFile::exists(path + "-wal"));
        QFile other(m_dir.filePath("other.txt"));
        QVERIFY(other.open(QIODevice::WriteOnly));
        other.write("hello");
        other.close();
        QVERIFY(!db.open(other.fileName()));
        QVERIFY(other.open(QIODevice::ReadOnly));
        QCOMPARE(other.readAll(), QByteArray("hello"));
    }

    //小空缺合并成一次读取; 空缺里有非法地址时在空缺处拆开
    void gapMerge()
    {
        const QString path = m_dir.filePath("gap.apc");
        auto slow = [](const QString &name, int address) {
            QJsonObject object = tag(name, "UInt16", address);
            object["period"] = 60000;
            return row(object);
        };
        {
            ProjectDb db;
            QVERIFY(db.create(path));
            QVERIFY(db.write("device", {row({{"name", "plc"}, {"url", "127.0.0.1"}, {"port", "15020"}, {"unitId", 1}})}));
            QVERIFY(db.write("tag", {slow("a", 20), slow("b", 30), slow("c", 40)}));
        }
        setReg(20, 1);
        setReg(30, 2);
        setReg(40, 3);
        {
            Engine engine;
            QVERIFY(engine.load(path, QCoreApplication::applicationDirPath() + "/drivers"));
            const int before = m_server.requestCount();
            engine.start();
            QTRY_COMPARE(engine.value("c").toDouble(), 3.0);
            QCOMPARE(engine.value("a").toDouble(), 1.0);
            QCOMPARE(engine.value("b").toDouble(), 2.0);
            QCOMPARE(m_server.requestCount() - before, 1);
        }
        {
            ProjectDb db;
            QVERIFY(db.open(path));
            QVERIFY(db.write("tag", {slow("in", 90), slow("in2", 91), slow("out", 105)}));
        }
        setReg(90, 4);
        setReg(91, 5);
        Engine engine;
        QVERIFY(engine.load(path, QCoreApplication::applicationDirPath() + "/drivers"));
        const int before = m_server.requestCount();
        engine.start();
        QTRY_COMPARE(engine.state("out").quality, int(QualityAddress));
        QTRY_COMPARE(engine.value("in2").toDouble(), 5.0);
        QCOMPARE(engine.value("in").toDouble(), 4.0);
        QCOMPARE(m_server.requestCount() - before, 3);
    }

    //RTU 串口打不开: 同一串口的两个从站都进入重连, 写入被拒绝
    void rtuNoPort()
    {
        const QString path = m_dir.filePath("rtu.apc");
        auto device = [](const QString &name, int unit) {
            return row({{"name", name}, {"protocol", "Modbus RTU"}, {"serialPort", "COM250"}, {"baudRate", "9600"},
                        {"unitId", unit}, {"reconnect", 100}});
        };
        QJsonObject second = tag("b", "UInt16", 0);
        second["device"] = "slave2";
        QJsonObject first = tag("a", "UInt16", 0);
        first["device"] = "slave1";
        {
            ProjectDb db;
            QVERIFY(db.create(path));
            QVERIFY(db.write("device", {device("slave1", 1), device("slave2", 2)}));
            QVERIFY(db.write("tag", {row(first), row(second)}));
        }
        Engine engine;
        QVERIFY(engine.load(path, QCoreApplication::applicationDirPath() + "/drivers"));
        engine.start();
        QTRY_COMPARE(engine.state("b").quality, int(QualityOffline));
        QCOMPARE(engine.state("a").quality, int(QualityOffline));
        QTest::qWait(350);      //经过几次重连
        for (const QVariant &value : engine.devices())
            QCOMPARE(value.toMap().value("state").toString(), QString("重连中"));
        QVERIFY(!engine.write("a", 1, "op", false, 1).isEmpty());
        engine.stop();
    }

    void modbus()
    {
        setReg(0, quint16(qint16(-123)));
        setReg(1, 0x4148);   //12.5f
        setReg(2, 0x0000);
        setReg(3, 0x0001);
        setReg(4, 0x0002);
        setReg(10, 0x0001);

        Engine engine;
        QVERIFY(engine.load(m_dir.filePath("p.apc"), QCoreApplication::applicationDirPath() + "/drivers"));
        engine.start();

        QTRY_COMPARE(engine.value("temp").toDouble(), -12.3);
        QTRY_COMPARE(engine.value("flow").toDouble(), 12.5);
        QTRY_COMPARE(engine.value("total").toDouble(), 65538.0);
        QTRY_COMPARE(engine.devices().first().toMap().value("state").toString(), QString("异常"));
        QVERIFY(!engine.value("missing").isValid());

        //与非法地址相邻的变量不受影响
        setReg(98, 7);
        QTRY_COMPARE(engine.value("last").toDouble(), 7.0);
        QTRY_VERIFY(engine.value("last2").isValid());
        QVERIFY(!engine.value("beyond").isValid());
        QTRY_COMPARE(engine.state("beyond").quality, int(QualityAddress));
        QCOMPARE(engine.state("temp").quality, int(QualityGood));
        const qint64 sampled = engine.state("temp").time;
        QTRY_VERIFY(engine.state("temp").time > sampled);   //值不变也更新时间

        int id = 0;
        QSignalSpy finishedWrites(&engine, &Engine::writeFinished);
        QCOMPARE(engine.write("temp", 60, "op", false, ++id), QString());
        QCOMPARE(finishedWrites.count(), 0);
        QTRY_COMPARE(finishedWrites.count(), 1);
        QCOMPARE(finishedWrites.first()[0].toInt(), 1);
        QCOMPARE(finishedWrites.first()[2].toString(), QString());
        QTRY_COMPARE(reg(0), quint16(600));
        QTRY_COMPARE(engine.alarms().unacked(), 1);
        QCOMPARE(engine.write("flow", -1.5, "op", false, ++id), QString());
        QTRY_COMPARE(engine.value("flow").toDouble(), -1.5);
        QCOMPARE(engine.write("bit3", true, "op", false, ++id), QString());
        QTRY_COMPARE(reg(10), quint16(0x0009));
        QCOMPARE(engine.write("coil", 1, "op", false, ++id), QString());
        QTRY_COMPARE(engine.value("coil").toDouble(), 1.0);
        QVERIFY(!engine.write("ro", 1, "op", false, ++id).isEmpty());
        QVERIFY(!engine.write("temp", 100000, "op", false, ++id).isEmpty());
        QVERIFY(!engine.write("temp", "abc", "op", false, ++id).isEmpty());
        QCOMPARE(engine.write("mem", 7, "op", false, ++id), QString());
        QCOMPARE(engine.value("mem").toDouble(), 7.0);

        //报警死区与确认
        setReg(0, 470);
        QTRY_COMPARE(engine.value("temp").toDouble(), 47.0);
        QVERIFY(engine.alarms().list().first().toMap().value("active").toBool());
        setReg(0, 400);
        QTRY_VERIFY(!engine.alarms().list().first().toMap().value("active").toBool());
        engine.alarms().acknowledge("hot", "op");
        QVERIFY(engine.alarms().list().isEmpty());

        //历史
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        int samples = 0, logs = 0;
        QSemaphore done;
        engine.storage().post([&](History &history) {
            samples = history.query("temp", now - 60000, now + 1000, 600).size();
            logs = history.logs("操作", 200).size();
            done.release();
        });
        QVERIFY(done.tryAcquire(1, 5000));
        QVERIFY(samples >= 3);
        QVERIFY(logs > 0);

        //断线重连
        m_server.disconnectDevice();
        QTRY_VERIFY(!engine.value("temp").isValid());
        QCOMPARE(engine.state("temp").quality, int(QualityOffline));
        QTRY_VERIFY(engine.alarms().unacked() > 0);
        QVERIFY(!engine.write("temp", 1, "op", false, ++id).isEmpty());
        QVERIFY(listen());
        setReg(0, 100);
        QTRY_COMPARE_WITH_TIMEOUT(engine.value("temp").toDouble(), 10.0, 10000);
        engine.stop();
    }
};

QTEST_GUILESS_MAIN(TestEngine)
#include "tst_engine.moc"
