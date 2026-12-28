#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QModbusTcpServer>
#include <QTemporaryDir>
#include <QtTest>
#include "core/engine.h"
#include "core/projectdb.h"

//用内置的 Modbus TCP 从站模拟设备
class TestEngine : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    QModbusTcpServer m_server;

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
        m_server.data(QModbusDataUnit::HoldingRegisters, quint16(address), &value);
        return value;
    }
    void setReg(int address, quint16 value)
    {
        m_server.setData(QModbusDataUnit::HoldingRegisters, quint16(address), value);
    }
    bool listen()
    {
        return m_server.connectDevice();
    }

private slots:
    void initTestCase()
    {
        QModbusDataUnitMap map;
        for (auto type : {QModbusDataUnit::Coils, QModbusDataUnit::DiscreteInputs,
                          QModbusDataUnit::InputRegisters, QModbusDataUnit::HoldingRegisters})
            map.insert(type, {type, 0, 100});
        m_server.setMap(map);
        m_server.setConnectionParameter(QModbusDevice::NetworkAddressParameter, "127.0.0.1");
        m_server.setConnectionParameter(QModbusDevice::NetworkPortParameter, 15020);
        m_server.setServerAddress(1);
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

    //屏蔽: 恢复后仍能解除; 解除时条件成立则重新报警
    void alarmShelving()
    {
        Users users;
        Alarms alarms(users);
        QSignalSpy raised(&alarms, &Alarms::raised);
        AlarmRule rule;
        rule.name = "a";
        rule.limit = 10;
        alarms.addRule("t", rule);
        alarms.check("t", 20);
        QCOMPARE(raised.count(), 1);
        alarms.shelve("a", true);
        QCOMPARE(alarms.unacked(), 0);
        alarms.acknowledge("a");
        alarms.check("t", 0);
        QCOMPARE(alarms.list().size(), 1);
        alarms.check("t", 20);
        QCOMPARE(raised.count(), 1);
        alarms.shelve("a", false);
        QCOMPARE(raised.count(), 2);
        QCOMPARE(alarms.unacked(), 1);
        alarms.shelve("a", true);
        alarms.check("t", 0);
        alarms.shelve("a", false);
        QVERIFY(alarms.list().isEmpty());
    }

    void historyCleanup()
    {
        ProjectDb db;
        QVERIFY(db.create(m_dir.filePath("h.apc")));
        History history(db);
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

    //大量标签的加载时间不能随数量平方增长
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
            engine.write(QString("t%1").arg(i), i + 1, true);
        const qint64 update = timer.restart();
        engine.stop();
        qInfo() << count << "个标签: 加载" << load << "ms, 全部更新" << update << "ms, 存盘" << timer.elapsed() << "ms";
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

        //与非法地址相邻的标签不受影响
        setReg(98, 7);
        QTRY_COMPARE(engine.value("last").toDouble(), 7.0);
        QTRY_VERIFY(engine.value("last2").isValid());
        QVERIFY(!engine.value("beyond").isValid());

        //权限
        QVERIFY(!engine.write("temp", 1).isEmpty());
        QVERIFY(!engine.users()->login("op", "bad"));
        QVERIFY(engine.users()->login("op", "123"));

        QCOMPARE(engine.write("temp", 60), QString());
        QTRY_COMPARE(reg(0), quint16(600));
        QTRY_COMPARE(engine.alarms()->unacked(), 1);
        QCOMPARE(engine.write("flow", -1.5), QString());
        QTRY_COMPARE(engine.value("flow").toDouble(), -1.5);
        QCOMPARE(engine.write("bit3", true), QString());
        QTRY_COMPARE(reg(10), quint16(0x0009));
        QCOMPARE(engine.write("coil", 1), QString());
        QTRY_COMPARE(engine.value("coil").toDouble(), 1.0);
        QVERIFY(!engine.write("ro", 1).isEmpty());
        QVERIFY(!engine.write("temp", 100000).isEmpty());
        QVERIFY(!engine.write("temp", "abc").isEmpty());
        QCOMPARE(engine.write("mem", 7), QString());
        QCOMPARE(engine.value("mem").toDouble(), 7.0);

        //界面绑定对象
        TagItem *item = engine.tag("mem");
        QVERIFY(item && item == engine.tag("mem") && !engine.tag("nothing"));
        QSignalSpy spy(item, &TagItem::valueChanged);
        QCOMPARE(engine.write("mem", 8), QString());
        QCOMPARE(spy.count(), 1);
        QCOMPARE(item->value().toDouble(), 8.0);

        //报警死区与确认
        setReg(0, 470);
        QTRY_COMPARE(engine.value("temp").toDouble(), 47.0);
        QVERIFY(engine.alarms()->list().first().toMap().value("active").toBool());
        setReg(0, 400);
        QTRY_VERIFY(!engine.alarms()->list().first().toMap().value("active").toBool());
        engine.alarms()->acknowledge("hot");
        QVERIFY(engine.alarms()->list().isEmpty());

        //历史
        const double now = double(QDateTime::currentMSecsSinceEpoch());
        QVERIFY(engine.history("temp", now - 60000, now + 1000).size() >= 3);
        QVERIFY(!engine.logs("操作").isEmpty());

        //断线重连
        m_server.disconnectDevice();
        QTRY_VERIFY(!engine.value("temp").isValid());
        QTRY_VERIFY(engine.alarms()->unacked() > 0);
        QVERIFY(!engine.write("temp", 1).isEmpty());
        QVERIFY(listen());
        setReg(0, 100);
        QTRY_COMPARE_WITH_TIMEOUT(engine.value("temp").toDouble(), 10.0, 10000);
        engine.stop();
    }
};

QTEST_GUILESS_MAIN(TestEngine)
#include "tst_engine.moc"
