#include "backend.h"

#include <QDBusMetaType>
#include <QDBusPendingReply>
#include <QProcess>
#include <QDir>
#include <QRegularExpression>

namespace {
const QString bluez = "org.bluez";
const QString manager = "org.freedesktop.DBus.ObjectManager";
const QString device = "org.bluez.Device1";
const QString battery = "org.bluez.Battery1";
const QString adapter = "org.bluez.Adapter1";

QString label(const QVariantMap &info) {
    const QString alias = info.value("Alias").toString().simplified();
    return alias.isEmpty() ? info.value("Name").toString().simplified() : alias;
}
} // namespace

QString Backend::modelFor(const QVariantMap &info) {
    // BlueZ retains the remote name when a local alias is assigned.
    static const QRegularExpression apple("^(?:bluetooth:v004c|usb:v05ac)p([0-9a-f]{4})",
                                          QRegularExpression::CaseInsensitiveOption);
    const auto id = apple.match(info.value("Modalias").toString()).captured(1).toLower();
    static const QMap<QString, QString> models{
        {"2002", "pods"}, {"200f", "pods"}, {"2013", "pods"}, {"2019", "pods"}, {"201b", "pods"}, {"200e", "pro"},
        {"2014", "pro"},  {"2024", "pro"},  {"2027", "pro"},  {"200a", "max"},  {"201f", "max"}};
    if (models.contains(id))
        return models.value(id);
    static const QRegularExpression name("air[ -]?pods(?:[ -]*(max|pro))?",
                                         QRegularExpression::CaseInsensitiveOption);
    QString fallback;
    for (const auto &field : {"Name", "Alias"}) {
        const auto match = name.match(info.value(field).toString());
        if (!match.captured(1).isEmpty())
            return match.captured(1).toLower();
        if (match.hasMatch())
            fallback = "pods";
    }
    return fallback;
}

void Backend::listen() {
    qDBusRegisterMetaType<Interfaces>();
    qDBusRegisterMetaType<Objects>();
    auto bus = QDBusConnection::systemBus();
    m_service.setConnection(bus);
    m_service.setWatchMode(QDBusServiceWatcher::WatchForOwnerChange);
    m_service.addWatchedService(bluez);
    connect(&m_service, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString &, const QString &, const QString &owner) {
                reset();
                if (!owner.isEmpty())
                    refresh();
            });
    bus.connect(bluez, "/", manager, "InterfacesAdded", this, SLOT(added(QDBusObjectPath, Interfaces)));
    bus.connect(bluez, "/", manager, "InterfacesRemoved", this, SLOT(removed(QDBusObjectPath, QStringList)));
    bus.connect(bluez, {}, "org.freedesktop.DBus.Properties", "PropertiesChanged", this,
                SLOT(properties(QString, QVariantMap, QStringList, QDBusMessage)));
    if (m_settings) {
        bus.registerObject("/org/omarchy/Airloom/Agent", &m_agent, QDBusConnection::ExportAllSlots);
        bus.connect(bluez, {}, device, "Disconnected", this, SLOT(disconnected(QString, QString, QDBusMessage)));
        bus.connect("org.freedesktop.login1", "/org/freedesktop/login1", "org.freedesktop.login1.Manager",
                    "PrepareForSleep", this, SLOT(sleepChanged(bool)));
    }
    refresh();
}

void Backend::reset() {
    ++m_generation;
    m_reconnect.stop();
    m_scanTimeout.stop();
    ++m_scanId;
    m_seen.clear();
    m_scan.clear();
    m_agent.target.clear();
    m_operation.clear();
    if (m_useAudio) {
        m_audio.cancel();
        m_audio.release(m_audio.selected());
    }
    m_available = false;
    m_power.clear();
    m_devices.clear();
    m_battery.clear();
    m_pending.clear();
    m_error.clear();
    emit changed();
}

void Backend::refresh() {
    auto request = QDBusMessage::createMethodCall(bluez, "/", manager, "GetManagedObjects");
    request.setAutoStartService(false);
    auto *watch = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(request), this);
    connect(watch, &QDBusPendingCallWatcher::finished, this, [this, watch, epoch = m_generation] {
        watch->deleteLater();
        if (epoch != m_generation)
            return;
        QDBusPendingReply<Objects> reply = *watch;
        if (reply.isError()) {
            if (m_settings && QDir("/sys/class/bluetooth").entryList({"hci*"}, QDir::Dirs).isEmpty()) {
                m_available = true;
                emit changed();
            }
            if (reply.error().type() != QDBusError::ServiceUnknown &&
                reply.error().name() != "org.freedesktop.DBus.Error.NameHasNoOwner")
                qWarning() << "BlueZ snapshot failed" << reply.error().message();
            return;
        }
        m_available = true;
        registerAgent();
        // Startup is a snapshot, so logging in will not replay old connections.
        const auto snapshot = reply.value();
        for (auto obj = snapshot.cbegin(); obj != snapshot.cend(); ++obj)
            for (auto it = obj->cbegin(); it != obj->cend(); ++it)
                update(obj.key().path(), it.key(), it.value(), {}, true);
        emit changed();
        scheduleReconnect();
    });
}

void Backend::added(const QDBusObjectPath &path, const Interfaces &interfaces) {
    for (auto it = interfaces.cbegin(); it != interfaces.cend(); ++it)
        update(path.path(), it.key(), it.value());
}

void Backend::removed(const QDBusObjectPath &path, const QStringList &interfaces) {
    const QString key = path.path();
    if (interfaces.contains(device)) {
        update(key, device, {{"Connected", false}});
        m_seen.remove(key);
        m_devices.remove(key);
        m_battery.remove(key);
    }
    if (interfaces.contains(battery))
        update(key, battery, {}, {"Percentage"});
    if (interfaces.contains(adapter)) {
        m_power.remove(key);
        if (key == m_scan)
            stopScan();
    }
    emit changed();
}

void Backend::properties(const QString &interface, const QVariantMap &values, const QStringList &invalid,
                         const QDBusMessage &message) {
    update(message.path(), interface, values, invalid);
}

void Backend::update(const QString &path, const QString &interface, const QVariantMap &values,
                     const QStringList &invalid, bool initial) {
    if (interface == adapter && values.contains("Powered")) {
        m_available = true;
        m_power[path] = values.value("Powered").toBool();
        if (!m_power[path] && m_scan == path)
            stopScan();
        if (!initial && m_power[path])
            scheduleReconnect();
    } else if (interface == battery) {
        const int before = m_battery.value(path, -1);
        bool valid = false;
        int level = values.value("Percentage", before).toInt(&valid);
        if (!valid || invalid.contains("Percentage") || level < 0 || level > 100)
            level = -1;
        if (before == level)
            return;
        m_battery[path] = level;
        const auto info = m_devices.value(path);
        if (!initial && info.value("Paired").toBool() && info.value("Connected").toBool() &&
            !modelFor(info).isEmpty()) {
            emit batteryChanged(path, level);
            if (before > 20 && level >= 0 && level <= 20)
                emit notify(path, label(info), modelFor(info), level, "low");
        }
    } else if (interface == device) {
        auto &info = m_devices[path];
        // Frequent RSSI and manufacturer data changes must not rebuild the panel.
        static const QStringList fields{"Name", "Alias", "Modalias", "Connected", "Paired", "Address", "Trusted"};
        const auto previous = info;
        for (const auto &field : fields)
            if (values.contains(field))
                info.insert(field, values.value(field));
        for (const auto &key : invalid)
            info.remove(key);
        const auto model = modelFor(info);
        const bool paired = info.value("Paired").toBool();
        if (scanning() && !initial && !paired && !model.isEmpty() && path.startsWith(m_scan + "/") &&
            !m_seen.contains(path) &&
            (values.contains("RSSI") || values.contains("Name") || values.contains("Alias"))) {
            m_seen.insert(path);
            emit changed();
        }
        if (!initial && path == m_preferred && values.contains("RSSI") && !previous.contains("RSSI"))
            scheduleReconnect();
        const bool unchanged = info == previous;
        if (values.contains("RSSI"))
            info["RSSI"] = true;
        if (unchanged)
            return;
        const bool known = !modelFor(previous).isEmpty();
        const bool wasConnected =
            previous.value("Connected").toBool() && known && previous.value("Paired").toBool();
        const bool connected = info.value("Connected").toBool() && paired && !model.isEmpty();
        if (!initial && connected != wasConnected) {
            if (connected) {
                m_reconnect.stop();
                if (path == m_preferred)
                    m_paused = false;
                if (m_routing && m_useAudio)
                    useOutput(path);
            } else {
                if (m_useAudio)
                    m_audio.release(address(path));
                m_battery.remove(path);
            }
            emit notify(path, label(connected ? info : previous), connected ? model : modelFor(previous),
                        connected ? m_battery.value(path, -1) : -1, connected ? "connected" : "disconnected");
        }
        if (!initial && path == m_preferred && paired && !previous.value("Paired").toBool() && !connected)
            scheduleReconnect();
        if (model.isEmpty() && !known)
            return;
    } else {
        return;
    }
    if (!initial)
        emit changed();
}

QVariantList Backend::devices() const {
    QVariantList result;
    for (auto it = m_devices.cbegin(); it != m_devices.cend(); ++it) {
        const QString model = modelFor(*it);
        const bool connected = it->value("Connected").toBool();
        const bool paired = it->value("Paired").toBool();
        if (model.isEmpty() || (!paired && !m_seen.contains(it.key()) && it.key() != m_pending))
            continue;
        const auto addr = address(it.key());
        result << QVariantMap{{"path", it.key()},
                              {"name", label(*it)},
                              {"model", model},
                              {"paired", paired},
                              {"connected", connected && paired},
                              {"address", addr},
                              {"busy", busy()},
                              {"operation", it.key() == m_pending ? m_operation : QString()},
                              {"powered", m_power.value(it.key().section('/', 0, -2))},
                              {"preferred", m_preferred == it.key()},
                              {"audio", m_audio.selected() == addr},
                              {"waiting", m_audio.pending() == addr},
                              {"level", connected ? m_battery.value(it.key(), -1) : -1}};
    }
    return result;
}

QString Backend::state() const {
    if (!m_available)
        return "offline";
    if (m_power.isEmpty())
        return "missing";
    return m_power.values().contains(true) ? "ready" : "off";
}

void Backend::settings() {
    auto *command = new QProcess(this);
    auto finish = [this, command](bool success) {
        command->deleteLater();
        m_error = success ? QString() : tr("Could not open Bluetooth settings");
        emit changed();
    };
    connect(command, &QProcess::errorOccurred, this, [finish](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            finish(false);
    });
    connect(command, &QProcess::finished, this, [finish](int code, QProcess::ExitStatus status) {
        finish(status == QProcess::NormalExit && code == 0);
    });
    command->start("omarchy", {"shell", "shell", "toggle", "omarchy.bluetooth"});
}

void Backend::preview(const QString &model) {
    const QString name = model == "max" ? "AirPods Max" : model == "pro" ? "AirPods Pro 2" : "AirPods";
    emit previewRequested("demo", name, model, model == "max" ? 92 : 86, "connected");
}
