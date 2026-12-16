#include "backend.h"

#include <QDBusMetaType>
#include <QDBusPendingReply>
#include <QProcess>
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
    refresh();
}

void Backend::reset() {
    ++m_generation;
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
            if (reply.error().type() != QDBusError::ServiceUnknown &&
                reply.error().name() != "org.freedesktop.DBus.Error.NameHasNoOwner")
                qWarning() << "BlueZ snapshot failed" << reply.error().message();
            return;
        }
        m_available = true;
        // Startup is a snapshot, so logging in will not replay old connections.
        const auto snapshot = reply.value();
        for (auto obj = snapshot.cbegin(); obj != snapshot.cend(); ++obj)
            for (auto it = obj->cbegin(); it != obj->cend(); ++it)
                update(obj.key().path(), it.key(), it.value(), {}, true);
        emit changed();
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
        m_devices.remove(key);
        m_battery.remove(key);
    }
    if (interfaces.contains(battery))
        update(key, battery, {}, {"Percentage"});
    if (interfaces.contains(adapter))
        m_power.remove(key);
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
    } else if (interface == battery) {
        const int before = m_battery.value(path, -1);
        bool valid = false;
        int level = values.value("Percentage", before).toInt(&valid);
        if (!valid || invalid.contains("Percentage") || level < 0 || level > 100)
            level = -1;
        m_battery[path] = level;
        const auto info = m_devices.value(path);
        if (!initial && level != before && info.value("Connected").toBool() && !modelFor(info).isEmpty()) {
            emit batteryChanged(path, level);
            if (before > 20 && level >= 0 && level <= 20)
                emit notify(path, label(info), modelFor(info), level, "low");
        }
    } else if (interface == device) {
        auto &info = m_devices[path];
        // Frequent RSSI and manufacturer data changes must not rebuild the panel.
        static const QStringList fields{"Name", "Alias", "Modalias", "Connected", "Paired"};
        const auto previous = info;
        for (const auto &field : fields)
            if (values.contains(field))
                info.insert(field, values.value(field));
        for (const auto &key : invalid)
            info.remove(key);
        if (info == previous)
            return;
        const bool known = !modelFor(previous).isEmpty();
        const bool wasConnected = previous.value("Connected").toBool() && known;
        const QString model = modelFor(info);
        if (model.isEmpty()) {
            if (known && !initial)
                emit changed();
            return;
        }
        const bool connected = info.value("Connected").toBool();
        if (!initial && connected != wasConnected) {
            emit notify(path, label(info), model, connected ? m_battery.value(path, -1) : -1,
                        connected ? "connected" : "disconnected");
            if (!connected)
                m_battery.remove(path);
        }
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
        if (!model.isEmpty() && (connected || it->value("Paired").toBool()))
            result << QVariantMap{{"path", it.key()},
                                  {"name", label(*it)},
                                  {"model", model},
                                  {"connected", connected},
                                  {"busy", !m_pending.isEmpty()},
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

void Backend::toggleConnection(const QString &path) {
    if (!m_pending.isEmpty() || modelFor(m_devices.value(path)).isEmpty())
        return;
    m_error.clear();
    m_pending = path;
    const bool connected = m_devices.value(path).value("Connected").toBool();
    auto request = QDBusMessage::createMethodCall(bluez, path, device, connected ? "Disconnect" : "Connect");
    auto *watch = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(request, 45000), this);
    connect(watch, &QDBusPendingCallWatcher::finished, this, [this, watch, epoch = m_generation] {
        watch->deleteLater();
        if (epoch != m_generation)
            return;
        m_pending.clear();
        if (watch->isError())
            m_error = watch->error().message();
        emit changed();
    });
    emit changed();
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
