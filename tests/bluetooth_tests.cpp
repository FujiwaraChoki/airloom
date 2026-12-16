#include "backend.h"
#include "theme.h"
#include <QDBusVirtualObject>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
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
    QString failOn;
    QStringList commands;
    QVariantList arguments;
    bool empty = false;
    QString introspect(const QString &) const override { return {}; }
    bool handleMessage(const QDBusMessage &call, const QDBusConnection &bus) override {
        if (call.member() == "GetManagedObjects") {
            const Objects objects{
                {QDBusObjectPath("/org/bluez/hci0"), {{"org.bluez.Adapter1", {{"Powered", true}}}}},
                {pod,
                 {{device,
                   {{"Name", "AirPods Pro"}, {"Alias", "Studio"}, {"Paired", true}, {"Connected", true}}},
                  {battery, {{"Percentage", quint8(67)}}}}}};
            auto reply = objects;
            if (empty)
                reply.remove(pod);
            return bus.send(call.createReply(QVariant::fromValue(reply)));
        }
        lastCommand = call.member();
        commands << lastCommand;
        arguments = call.arguments();
        if (lastCommand == failOn)
            return bus.send(call.createErrorReply("org.bluez.Error.AuthenticationFailed", "Rejected"));
        return bus.send(call.createReply());
    }
};

class BluetoothTests : public QObject {
    Q_OBJECT
  private slots:
    void panelControls() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto bus = QDBusConnection::sessionBus();
        MockBlueZ fake;
        fake.empty = true;
        QVERIFY(bus.registerVirtualObject("/", &fake, QDBusConnection::SubPath));
        QVERIFY(bus.registerService("org.bluez"));
        Backend backend;
        backend.enableManagement(dir.filePath("settings.ini"), false);
        backend.listen();
        QTRY_COMPARE(backend.state(), "ready");
        Theme theme(dir.path());
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowExposed(window));
        auto click = [window](const QString &label) {
            // Look up each button again after a device update rebuilds the rows.
            QTest::qWait(80);
            QList<QQuickItem *> items{window->contentItem()};
            while (!items.empty()) {
                auto *item = items.takeFirst();
                if (!item->isVisible() || !item->isEnabled())
                    continue;
                if (item->inherits("QQuickAbstractButton") &&
                    (item->property("text") == label || item->objectName() == label)) {
                    const auto pos = item->mapToScene(item->boundingRect().center()).toPoint();
                    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, pos);
                    return true;
                }
                items.append(item->childItems());
            }
            return false;
        };
        QVERIFY(click("Add AirPods"));
        QTRY_COMPARE(fake.lastCommand, "StartDiscovery");
        backend.update(path, device, {{"Name", "AirPods Pro"}, {"RSSI", -36}});
        fake.commands.clear();
        QVERIFY(click("Pair"));
        QTRY_COMPARE(fake.commands, QStringList({"StopDiscovery", "Pair", "Set", "Connect"}));
        QTRY_VERIFY(!backend.busy());
        backend.update(path, device, {{"Paired", true}, {"Connected", true}});
        QVERIFY(click("Auto-connect"));
        QVERIFY(backend.devices().first().toMap()["preferred"].toBool());
        QVERIFY(click("routingSwitch"));
        QVERIFY(!backend.routing());
        QVERIFY(click("Disconnect"));
        QTRY_COMPARE(fake.lastCommand, "Disconnect");
        QTRY_VERIFY(!backend.busy());
        backend.update(path, device, {{"Connected", false}});
        QVERIFY(click("Forget…"));
        QVERIFY(click("Cancel"));
        QCOMPARE(fake.lastCommand, "Disconnect");
        QVERIFY(click("Forget…"));
        QVERIFY(click("Forget"));
        QTRY_COMPARE(fake.lastCommand, "RemoveDevice");
        QTRY_VERIFY(!backend.busy());
        bus.unregisterService("org.bluez");
        bus.unregisterObject("/");
    }

    void discoveryPairTrustAndReconnect() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto bus = QDBusConnection::sessionBus();
        MockBlueZ fake;
        fake.empty = true;
        QVERIFY(bus.registerVirtualObject("/", &fake, QDBusConnection::SubPath));
        QVERIFY(bus.registerService("org.bluez"));
        Backend backend;
        const auto ini = dir.filePath("settings.ini");
        backend.enableManagement(ini, false);
        backend.listen();
        QTRY_COMPARE(backend.state(), "ready");
        QTRY_COMPARE(fake.lastCommand, "RegisterAgent");
        QCOMPARE(fake.arguments.last().toString(), "NoInputNoOutput");
        const QString adapter = "/org/bluez/hci0";
        backend.update(adapter, "org.bluez.Adapter1", {{"Powered", false}});
        backend.powerOn();
        QTRY_COMPARE(fake.lastCommand, "Set");
        QCOMPARE(fake.arguments.at(1).toString(), "Powered");
        QTRY_VERIFY(!backend.busy());
        backend.update(adapter, "org.bluez.Adapter1", {{"Powered", true}});
        backend.update(path, device, {{"Name", "AirPods Max"}, {"Paired", false}});
        backend.pair(path);
        QVERIFY(!backend.busy());
        backend.scan();
        QTRY_COMPARE(fake.lastCommand, "StartDiscovery");
        QVERIFY(backend.scanning());
        QVERIFY(backend.devices().isEmpty());
        backend.update(adapter + "/dev_11", device, {{"Name", "Keyboard"}, {"RSSI", -35}});
        QVERIFY(backend.devices().isEmpty());
        backend.update(path, device, {{"RSSI", -40}});
        QCOMPARE(backend.devices().size(), 1);
        fake.failOn = "Pair";
        backend.pair(path);
        QTRY_VERIFY(!backend.busy());
        QVERIFY(!backend.scanning());
        QVERIFY(backend.error().contains("Rejected"));
        QCOMPARE(fake.commands.last(), "Pair");
        fake.failOn.clear();
        backend.scan();
        QTRY_COMPARE(fake.lastCommand, "StartDiscovery");
        backend.update(path, device, {{"RSSI", -39}});
        fake.commands.clear();
        QSignalSpy banners(&backend, &Backend::notify);
        backend.pair(path);
        backend.update(path, device, {{"Connected", true}});
        QCOMPARE(banners.size(), 0);
        QTRY_VERIFY(!backend.busy());
        QCOMPARE(fake.commands, QStringList({"StopDiscovery", "Pair", "Set", "Connect"}));
        backend.update(path, device, {{"Paired", true}});
        QCOMPARE(banners.size(), 1);
        backend.autoConnect(path, true);
        QVERIFY(backend.devices().first().toMap()["preferred"].toBool());
        backend.toggleConnection(path);
        QTRY_COMPARE(fake.lastCommand, "Disconnect");
        QTRY_VERIFY(!backend.busy());
        backend.update(path, device, {{"Connected", false}});
        auto timeout = QDBusMessage::createSignal(path, device, "Disconnected");
        timeout << QString("org.bluez.Reason.Timeout") << QString("Link lost");
        QVERIFY(bus.send(timeout));
        QTest::qWait(1800);
        QCOMPARE(fake.lastCommand, "Disconnect");
        backend.toggleConnection(path);
        QTRY_COMPARE(fake.lastCommand, "Connect");
        QTRY_VERIFY(!backend.busy());
        backend.update(path, device, {{"Connected", true}});
        fake.commands.clear();
        backend.update(path, device, {{"Connected", false}});
        QVERIFY(bus.send(timeout));
        QTRY_COMPARE(fake.commands, QStringList{"Connect"});
        QTRY_VERIFY(!backend.busy());
        backend.forget(path);
        QTRY_COMPARE(fake.lastCommand, "RemoveDevice");
        QTRY_VERIFY(!backend.busy());
        QVERIFY(!backend.devices().first().toMap()["preferred"].toBool());
        bus.unregisterService("org.bluez");
        bus.unregisterObject("/");
    }

    void bluezLifecycle() {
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

int main(int argc, char **argv) {
    if (!qEnvironmentVariableIsSet("AIRLOOM_TEST_BUS") || qgetenv("DBUS_SESSION_BUS_ADDRESS").isEmpty())
        return 1;
    qputenv("DBUS_SYSTEM_BUS_ADDRESS", qgetenv("DBUS_SESSION_BUS_ADDRESS"));
    QGuiApplication app(argc, argv);
    QQuickStyle::setStyle("Material");
    BluetoothTests tests;
    return QTest::qExec(&tests, argc, argv);
}
#include "bluetooth_tests.moc"
