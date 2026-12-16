#include "audio.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStandardPaths>

namespace {
QProcessEnvironment environment() {
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert("LC_ALL", "C");
    return env;
}

int indexOf(const QJsonArray &sinks, const QString &name) {
    for (const auto &item : sinks) {
        const auto sink = item.toObject();
        if (sink["name"].toString() == name)
            return sink["index"].toInt(-1);
    }
    return -1;
}
} // namespace

Audio::Audio(QObject *parent) : QObject(parent) {
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(90);
    connect(&m_debounce, &QTimer::timeout, this, &Audio::refresh);
    m_deadline.setSingleShot(true);
    m_deadline.setInterval(15000);
    connect(&m_deadline, &QTimer::timeout, this,
            [this] { fail(tr("Audio output unavailable. Try Use for audio again.")); });
    connect(&m_monitor, &QProcess::readyReadStandardOutput, this, [this] {
        while (m_monitor.canReadLine()) {
            const auto line = m_monitor.readLine();
            if (line.contains(" on sink ") || line.contains(" on server "))
                m_debounce.start();
        }
    });
    connect(&m_monitor, &QProcess::started, this, &Audio::refresh);
    connect(&m_monitor, &QProcess::finished, this, [this] {
        // A restart of pipewire-pulse closes the subscription.
        QTimer::singleShot(5000, this, &Audio::start);
    });
}

Audio::~Audio() {
    m_monitor.disconnect();
    if (m_monitor.state() != QProcess::NotRunning) {
        m_monitor.kill();
        m_monitor.waitForFinished(500);
    }
}

void Audio::start() {
    if (m_monitor.state() != QProcess::NotRunning)
        return;
    if (QStandardPaths::findExecutable("pactl").isEmpty()) {
        emit failure(tr("Install libpulse to control playback."));
        return;
    }
    m_monitor.setProcessEnvironment(environment());
    m_monitor.start("pactl", {"subscribe"});
}

QString Audio::match(const QJsonArray &sinks, const QString &address) {
    static const QRegularExpression mac("^(?:[0-9A-F]{2}:){5}[0-9A-F]{2}$");
    if (!mac.match(address.toUpper()).hasMatch())
        return {};
    const auto prefix = "bluez_output." + QString(address).replace(':', '_').toUpper();
    QString result;
    for (const auto &item : sinks) {
        const auto sink = item.toObject();
        const auto name = sink["name"].toString();
        const auto props = sink["properties"].toObject();
        const bool byName =
            name.compare(prefix, Qt::CaseInsensitive) == 0 || name.startsWith(prefix + ".", Qt::CaseInsensitive);
        const bool byProperty = props["api.bluez5.address"].toString().compare(address, Qt::CaseInsensitive) == 0;
        if (!byName && !byProperty)
            continue;
        if (props["api.bluez5.profile"].toString().startsWith("a2dp"))
            return name;
        result = name;
    }
    return result;
}

void Audio::run(QStringList args, std::function<void(QByteArray)> success) {
    auto *job = new QProcess(this);
    job->setProcessEnvironment(environment());
    auto done = [this, job, epoch = m_epoch, success](bool ok) {
        job->deleteLater();
        if (epoch != m_epoch)
            return;
        if (!ok) {
            // Playback streams can finish while the output is switching.
            if (job->arguments().value(0) == "move-sink-input")
                return;
            fail(tr("Could not change playback. Check PipeWire."));
            return;
        }
        success(job->readAllStandardOutput());
    };
    connect(job, &QProcess::finished, this,
            [done](int code, QProcess::ExitStatus status) { done(!code && status == QProcess::NormalExit); });
    connect(job, &QProcess::errorOccurred, this, [done](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            done(false);
    });
    QTimer::singleShot(3500, job, [job] {
        if (job->state() != QProcess::NotRunning)
            job->kill();
    });
    job->start("pactl", args);
}

void Audio::cancel() {
    ++m_epoch;
    m_deadline.stop();
    m_target.clear();
    m_refreshing = m_again = m_routing = m_restore = false;
    emit changed();
}

void Audio::fail(const QString &reason) {
    bool requested = !m_target.isEmpty() || m_restore;
    cancel();
    if (requested)
        emit failure(reason);
}

void Audio::select(const QString &address) {
    if (address.isEmpty())
        return;
    cancel();
    m_target = address;
    m_deadline.start();
    emit changed();
    refresh();
}

void Audio::release(const QString &address) {
    if (address.isEmpty())
        return;
    if (m_target == address)
        cancel();
    if (m_owned != address || !m_target.isEmpty())
        return;
    m_restore = true;
    m_deadline.start();
    refresh();
}

void Audio::refresh() {
    if (m_refreshing || m_routing) {
        m_again = true;
        return;
    }
    m_refreshing = true;
    run({"-f", "json", "list", "sinks"}, [this](QByteArray data) {
        m_sinks = QJsonDocument::fromJson(data).array();
        run({"get-default-sink"}, [this](QByteArray response) {
            m_refreshing = false;
            auto current = QString::fromUtf8(response).trimmed();
            const auto oldName = match(m_sinks, m_owned);
            // A user choosing a different output takes precedence over a later fallback.
            if (!m_owned.isEmpty() && !oldName.isEmpty() && oldName != current) {
                m_owned.clear();
                m_previous.clear();
            }
            const auto previousActive = m_active;
            m_active.clear();
            for (const auto &value : m_sinks) {
                const auto sink = value.toObject();
                if (sink["name"].toString() != current)
                    continue;
                m_active = sink["properties"].toObject()["api.bluez5.address"].toString().toUpper();
                if (m_active.isEmpty() && current.startsWith("bluez_output."))
                    m_active = current.section('.', 1, 1).replace('_', ':').toUpper();
            }
            if (m_active != previousActive)
                emit changed();
            const int source = indexOf(m_sinks, current);
            if (m_restore) {
                const auto prev = m_previous;
                const bool restore = !m_owned.isEmpty() && indexOf(m_sinks, prev) >= 0 && current != prev;
                m_previous.clear();
                m_owned.clear();
                m_restore = false;
                if (restore) {
                    route(prev, oldName == current ? source : -1);
                    return;
                }
                m_deadline.stop();
            }
            if (!m_target.isEmpty()) {
                const auto name = match(m_sinks, m_target);
                if (!name.isEmpty()) {
                    if (current != name) {
                        if (m_owned.isEmpty())
                            m_previous = current;
                        route(name, source);
                        return;
                    }
                    m_active = m_target;
                    m_target.clear();
                    m_deadline.stop();
                    emit changed();
                }
            }
            if (m_again) {
                m_again = false;
                m_debounce.start();
            }
        });
    });
}

void Audio::route(const QString &name, int source) {
    m_routing = true;
    // Only transfer streams playing on the former default. Leave apps that
    // explicitly use a different interface alone.
    run({"-f", "json", "list", "sink-inputs"}, [this, name, source](QByteArray bytes) {
        const auto inputs = QJsonDocument::fromJson(bytes).array();
        run({"set-default-sink", name}, [this, name, source, inputs](QByteArray) {
            m_owned = m_target;
            m_active = m_target;

            m_target.clear();
            m_routing = false;
            m_deadline.stop();
            for (const auto &item : inputs) {
                const auto stream = item.toObject();
                int id = stream["index"].toInt(-1);
                if (source >= 0 && id >= 0 && stream["sink"].toInt(-1) == source)
                    run({"move-sink-input", QString::number(id), name}, [](QByteArray) {});
            }
            m_debounce.start();
            emit changed();
        });
    });
}
