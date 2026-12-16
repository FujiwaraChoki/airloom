#include "backend.h"
#include <QDBusVirtualObject>
#include <QtTest>

namespace {
const QString device = "org.bluez.Device1";
const QString battery = "org.bluez.Battery1";
const QString manager = "org.freedesktop.DBus.ObjectManager";
const QString path = "/org/bluez/hci0/dev_AA_BB_CC_DD_EE_FF";
const QDBusObjectPath pod(path);
} // namespace

class MockBlueZ : public QDBusVirtualObject {
  public:
    QString lastCommand;
    QString introspect(const QString &) const override { return {}; }
    bool handleMessage(const QDBusMessage &call, const QDBusConnection &bus) override {
        if (call.member() == "GetManagedObjects") {
            const Objects objects{
                {QDBusObjectPath("/org/bluez/hci0"), {{"org.bluez.Adapter1", {{"Powered", true}}}}},
                {pod,
                 {{device, {{"Name", "AirPods Pro"}, {"Alias", "Studio"}, {"Paired", true}, {"Connected", true}}},
                  {battery, {{"Percentage", quint8(67)}}}}}};
            return bus.send(call.createReply(QVariant::fromValue(objects)));
        }
        lastCommand = call.member();
        return bus.send(call.createReply());
    }
};

class BluetoothTests : public QObject {
    Q_OBJECT
  private slots:
    void bluezLifecycle() {
        QVERIFY(qEnvironmentVariableIsSet("AIRLOOM_TEST_BUS"));
        qputenv("DBUS_SYSTEM_BUS_ADDRESS", qgetenv("DBUS_SESSION_BUS_ADDRESS"));
        auto bus = QDBusConnection::sessionBus();
        MockBlueZ fake;
        QVERIFY(bus.registerVirtualObject("/", &fake, QDBusConnection::SubPath));
        QVERIFY(bus.registerService("org.bluez"));
        Backend backend;
        QSignalSpy banners(&backend, &Backend::notify);
        QSignalSpy levels(&backend, &Backend::batteryChanged);
        backend.listen();
        QTRY_COMPARE(backend.state(), "ready");
        QCOMPARE(backend.devices().size(), 1);
        QCOMPARE(backend.devices().first().toMap()["level"].toInt(), 67);
        QVERIFY(banners.isEmpty());
        auto update = [&](const QString &interface, const QVariantMap &values) {
            auto msg = QDBusMessage::createSignal(path, "org.freedesktop.DBus.Properties", "PropertiesChanged");
            msg << interface << values << QStringList{};
            QVERIFY(bus.send(msg));
        };
        backend.toggleConnection(path);
        QTRY_COMPARE(fake.lastCommand, "Disconnect");
        update(device, {{"Connected", false}});
        QTRY_COMPARE(banners.size(), 1);
        QCOMPARE(banners.last().last().toString(), "disconnected");
        backend.toggleConnection(path);
        QTRY_COMPARE(fake.lastCommand, "Connect");
        update(device, {{"Connected", true}});
        QTRY_COMPARE(banners.size(), 2);
        QCOMPARE(banners.last().at(1).toString(), "Studio");
        QCOMPARE(banners.last().at(2).toString(), "pro");
        QCOMPARE(banners.last().at(3).toInt(), -1);
        auto added = QDBusMessage::createSignal("/", manager, "InterfacesAdded");
        added << pod << QVariant::fromValue(Interfaces{{battery, {{"Percentage", quint8(73)}}}});
        QVERIFY(bus.send(added));
        QTRY_COMPARE(levels.size(), 1);
        QCOMPARE(levels.last().last().toInt(), 73);
        update(battery, {{"Percentage", quint8(20)}});
        QTRY_COMPARE(banners.size(), 3);
        QCOMPARE(banners.last().last().toString(), "low");
        auto removed = QDBusMessage::createSignal("/", manager, "InterfacesRemoved");
        removed << pod << QStringList{device, battery};
        QVERIFY(bus.send(removed));
        QTRY_VERIFY(backend.devices().isEmpty());
        QCOMPARE(banners.size(), 4);
        QVERIFY(bus.unregisterService("org.bluez"));
        QTRY_COMPARE(backend.state(), "offline");
        QVERIFY(bus.registerService("org.bluez"));
        QTRY_COMPARE(backend.state(), "ready");
        QCOMPARE(backend.devices().size(), 1);
        QCOMPARE(banners.size(), 4);
        bus.unregisterService("org.bluez");
        bus.unregisterObject("/");
    }
};

QTEST_GUILESS_MAIN(BluetoothTests)
#include "bluetooth_tests.moc"
