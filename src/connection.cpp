#include "backend.h"
#include <QDBusPendingReply>
#include <QProcess>

namespace {
const QString device = "org.bluez.Device1";
const QString adapter = "org.bluez.Adapter1";
const QString props = "org.freedesktop.DBus.Properties";
const QString agentPath = "/org/omarchy/Airloom/Agent";
QString controller(const QString &path) { return path.section('/', 0, -2); }
} // namespace

Backend::Backend() {
    m_scanTimeout.setSingleShot(true);
    m_scanTimeout.setInterval(25000);
    connect(&m_scanTimeout, &QTimer::timeout, this, [this] {
        const bool empty = m_seen.isEmpty();
        stopScan();
        if (empty) {
            m_error = tr("No new AirPods found. Check for a flashing white light and try again.");
            emit changed();
        }
    });
    m_reconnect.setSingleShot(true);
    connect(&m_reconnect, &QTimer::timeout, this, &Backend::reconnect);
    connect(&m_audio, &Audio::changed, this, &Backend::changed);
    connect(&m_audio, &Audio::failure, this, [this](const QString &message) {
        m_error = message;
        emit changed();
    });
}

void Backend::enableManagement(const QString &settingsPath, bool audio) {
    m_settings = std::make_unique<QSettings>(settingsPath, QSettings::IniFormat);
    m_preferred = m_settings->value("preferred").toString();
    m_routing = m_settings->value("route", true).toBool();
    m_useAudio = audio;
    if (audio)
        m_audio.start();
}

void Backend::call(const QString &path, const QString &iface, const QString &method, QVariantList args,
                   Completion done, int timeout) {
    auto msg = QDBusMessage::createMethodCall("org.bluez", path, iface, method);
    msg.setArguments(args);
    auto *watch = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(msg, timeout), this);
    connect(watch, &QDBusPendingCallWatcher::finished, this, [this, watch, epoch = m_generation, done] {
        watch->deleteLater();
        if (epoch != m_generation)
            return;
        const auto err = watch->error();
        QString message;
        if (err.isValid())
            message = err.message().isEmpty() ? err.name() : err.message();
        if (err.name() == "org.bluez.Error.AlreadyConnected")
            message.clear();
        done(message);
    });
}

void Backend::registerAgent() {
    if (!m_settings)
        return;
    call("/org/bluez", "org.bluez.AgentManager1", "RegisterAgent",
         {QVariant::fromValue(QDBusObjectPath(agentPath)), "NoInputNoOutput"}, [](QString error) {
             if (!error.isEmpty())
                 qWarning() << "Using desktop pairing agent:" << error;
         });
}

void Backend::dismissError() {
    m_error.clear();
    emit changed();
}

void Backend::finish(const QString &error) {
    m_agent.target.clear();
    m_operation.clear();
    m_pending.clear();
    m_error = error;
    emit changed();
}

QString Backend::address(const QString &path) const {
    const QString address = m_devices.value(path).value("Address").toString().toUpper();
    if (!address.isEmpty())
        return address;
    return path.section("/dev_", -1).replace('_', ':').toUpper();
}

void Backend::powerOn() {
    if (busy() || (state() != "off" && state() != "offline"))
        return;
    m_pending = "power";
    m_error.clear();
    emit changed();
    if (state() == "offline") {
        runPowerCommand("start");
        return;
    }
    call(m_power.firstKey(), props, "Set", {adapter, "Powered", QVariant::fromValue(QDBusVariant(true))},
         [this](QString err) {
             if (err.isEmpty())
                 finish();
             else
                 runPowerCommand("on");
         });
}

void Backend::runPowerCommand(const QString &action) {
    // Omarchy may have explicitly soft-blocked Bluetooth. Its own helper
    // knows how to undo that state after the user presses Turn on.
    auto *power = new QProcess(this);
    auto complete = [this, power, epoch = m_generation](bool ok) {
        power->deleteLater();
        if (epoch != m_generation)
            return;
        finish(ok ? QString() : tr("Bluetooth is unavailable."));
    };
    connect(power, &QProcess::errorOccurred, this, [complete](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            complete(false);
    });
    connect(power, &QProcess::finished, this, [complete](int code, QProcess::ExitStatus status) {
        complete(!code && status == QProcess::NormalExit);
    });
    power->start("omarchy", {"bluetooth", action});
    power->closeWriteChannel();
}

void Backend::scan() {
    if (scanning() || busy() || state() != "ready")
        return;
    m_reconnect.stop();
    m_error.clear();
    m_seen.clear();
    m_scan = m_power.key(true);
    const int id = ++m_scanId;
    emit changed();
    // AirPods audio pairing uses classic Bluetooth. Avoid presenting rotating BLE addresses.
    QVariantMap filter{{"Transport", "bredr"}, {"DuplicateData", false}};
    call(m_scan, adapter, "SetDiscoveryFilter", {filter}, [this, id](QString error) {
        if (m_scanId != id)
            return;
        if (!error.isEmpty()) {
            m_scan.clear();
            m_error = error;
            emit changed();
            return;
        }
        call(m_scan, adapter, "StartDiscovery", {}, [this, id](QString err) {
            if (id != m_scanId)
                return;
            if (!err.isEmpty()) {
                m_scan.clear();
                m_error = err;
                emit changed();
                return;
            }
            m_scanTimeout.start();
        });
    });
}

void Backend::stopScan() {
    if (!scanning())
        return;
    ++m_scanId;
    m_scanTimeout.stop();
    const auto path = m_scan;
    m_scan.clear();
    m_seen.clear();
    call(path, adapter, "StopDiscovery", {}, [](QString) {});
    emit changed();
}

void Backend::pair(const QString &path) {
    if (busy() || !scanning() || !m_seen.contains(path) || controller(path) != m_scan ||
        modelFor(m_devices.value(path)).isEmpty() || m_devices.value(path).value("Paired").toBool())
        return;
    m_pending = path;
    m_operation = "pair";
    m_agent.target = path;
    m_error.clear();
    stopScan();
    call(
        path, device, "Pair", {},
        [this, path](QString error) {
            if (!error.isEmpty()) {
                finish(tr("Pairing failed. %1").arg(error));
                return;
            }
            if (!m_devices.contains(path)) {
                finish(tr("Device unavailable."));
                return;
            }
            call(path, props, "Set", {device, "Trusted", QVariant::fromValue(QDBusVariant(true))},
                 [this, path](QString err) {
                     if (!err.isEmpty()) {
                         finish(err);
                         return;
                     }
                     if (!m_devices.contains(path)) {
                         finish(tr("Device unavailable."));
                         return;
                     }
                     connectDevice(path, false);
                 });
        },
        60000);
}

void Backend::connectDevice(const QString &path, bool automatic) {
    m_pending = path;
    m_operation = "connect";
    m_error.clear();
    emit changed();
    call(
        path, device, "Connect", {},
        [this, path, automatic](QString err) {
            bool retry = automatic && !err.isEmpty() && m_preferred == path && m_tries < 3 && !m_paused;
            finish(retry ? QString() : err);
            if (retry && !m_sleeping && !scanning())
                m_reconnect.start(m_tries == 1 ? 5000 : 15000);
        },
        45000);
}

void Backend::toggleConnection(const QString &path) {
    auto info = m_devices.value(path);
    if (busy() || modelFor(info).isEmpty() || !info.value("Paired").toBool() || !m_power.value(controller(path)))
        return;
    stopScan();
    m_reconnect.stop();
    m_paused = true;
    if (!info.value("Connected").toBool()) {
        m_paused = m_preferred != path;
        connectDevice(path, false);
        return;
    }
    m_pending = path;
    m_operation = "disconnect";
    m_error.clear();
    emit changed();
    call(path, device, "Disconnect", {}, [this](QString err) { finish(err); });
}

void Backend::forget(const QString &path) {
    const auto info = m_devices.value(path);
    if (busy() || modelFor(info).isEmpty() || !info.value("Paired").toBool())
        return;
    m_reconnect.stop();
    m_pending = path;
    m_operation = "forget";
    emit changed();
    call(controller(path), adapter, "RemoveDevice", {QVariant::fromValue(QDBusObjectPath(path))},
         [this, path](QString err) {
             if (err.isEmpty() && m_preferred == path)
                 autoConnect(path, false);
             finish(err);
         });
}

void Backend::autoConnect(const QString &path, bool on) {
    if (on && (!m_devices.value(path).value("Paired").toBool() || modelFor(m_devices.value(path)).isEmpty()))
        return;
    m_preferred = on ? path : QString();
    if (m_settings) {
        m_settings->setValue("preferred", m_preferred);
        m_settings->sync();
    }
    m_paused = false;
    m_reconnect.stop();
    if (on)
        scheduleReconnect();
    emit changed();
}

void Backend::scheduleReconnect() {
    if (!m_settings || m_preferred.isEmpty() || m_paused || m_sleeping || scanning() || m_reconnect.isActive())
        return;
    m_tries = 0;
    m_reconnect.start(1600);
}

void Backend::reconnect() {
    const auto info = m_devices.value(m_preferred);
    if (busy() || scanning() || m_sleeping || m_paused || m_preferred.isEmpty() ||
        !m_power.value(controller(m_preferred)) || !info.value("Paired").toBool() || modelFor(info).isEmpty())
        return;
    for (const auto &entry : m_devices)
        if (entry.value("Connected").toBool() && !modelFor(entry).isEmpty())
            return;
    ++m_tries;
    connectDevice(m_preferred, true);
}

void Backend::disconnected(const QString &reason, const QString &, const QDBusMessage &event) {
    if (event.path() != m_preferred || m_sleeping)
        return;
    if (reason == "org.bluez.Reason.Timeout" || reason == "org.bluez.Reason.Unknown")
        scheduleReconnect();
    else
        m_reconnect.stop();
}

void Backend::sleepChanged(bool sleeping) {
    m_sleeping = sleeping;
    if (sleeping) {
        m_reconnect.stop();
        stopScan();
    } else
        scheduleReconnect();
}

void Backend::useOutput(const QString &path) {
    const auto info = m_devices.value(path);
    if (!m_useAudio || !info.value("Connected").toBool() || !info.value("Paired").toBool() ||
        modelFor(info).isEmpty())
        return;
    m_error.clear();
    m_audio.select(address(path));
}

void Backend::routeAutomatically(bool on) {
    m_routing = on;
    if (m_settings) {
        m_settings->setValue("route", on);
        m_settings->sync();
    }
    if (!on)
        m_audio.cancel();
    emit changed();
}
