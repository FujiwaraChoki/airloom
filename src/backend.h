#pragma once

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusServiceWatcher>
#include "audio.h"
#include "agent.h"
#include <QSettings>
#include <QSet>
#include <QObject>
#include <functional>
#include <memory>
#include <QVariantMap>

using Interfaces = QMap<QString, QVariantMap>;
using Objects = QMap<QDBusObjectPath, Interfaces>;

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList devices READ devices NOTIFY changed)
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(bool scanning READ scanning NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool routing READ routing NOTIFY changed)
  public:
    Backend();
    void enableManagement(const QString &settingsPath, bool audio = true);
    bool scanning() const { return !m_scan.isEmpty(); }
    bool busy() const { return !m_pending.isEmpty(); }
    bool routing() const { return m_routing; }
    Q_INVOKABLE void powerOn();
    Q_INVOKABLE void scan();
    Q_INVOKABLE void stopScan();
    Q_INVOKABLE void pair(const QString &path);
    Q_INVOKABLE void forget(const QString &path);
    Q_INVOKABLE void autoConnect(const QString &path, bool on);
    Q_INVOKABLE void routeAutomatically(bool on);
    Q_INVOKABLE void useOutput(const QString &path);
    Q_INVOKABLE void dismissError();

    void listen();
    QVariantList devices() const;
    QString state() const;
    QString error() const { return m_error; }
    Q_INVOKABLE void toggleConnection(const QString &path);
    Q_INVOKABLE void settings();
    Q_INVOKABLE void preview(const QString &model);
    static QString modelFor(const QVariantMap &device);
    void update(const QString &path, const QString &interface, const QVariantMap &values,
                const QStringList &invalid = {}, bool initial = false);
  signals:
    void changed();
    void notify(QString path, QString name, QString model, int battery, QString event);
    void batteryChanged(QString path, int battery);
    void previewRequested(QString path, QString name, QString model, int battery, QString event);

  private slots:
    void disconnected(const QString &reason, const QString &message, const QDBusMessage &event);
    void sleepChanged(bool sleeping);
    void added(const QDBusObjectPath &path, const Interfaces &interfaces);
    void removed(const QDBusObjectPath &path, const QStringList &interfaces);
    void properties(const QString &interface, const QVariantMap &values, const QStringList &invalid,
                    const QDBusMessage &message);

  private:
    using Completion = std::function<void(QString)>;
    void call(const QString &path, const QString &iface, const QString &method, QVariantList args,
              Completion done, int timeout = 12000);
    void finish(const QString &error = {});
    QString address(const QString &path) const;
    void scheduleReconnect();
    void reconnect();
    void connectDevice(const QString &path, bool automatic);
    void registerAgent();
    void runPowerCommand(const QString &action);
    void refresh();
    void reset();
    QDBusServiceWatcher m_service;
    QMap<QString, QVariantMap> m_devices;
    QMap<QString, int> m_battery;
    QMap<QString, bool> m_power;
    QString m_error, m_pending;
    int m_generation = 0;
    bool m_available = false;
    PairingAgent m_agent;
    Audio m_audio;
    std::unique_ptr<QSettings> m_settings;
    QString m_scan, m_preferred, m_operation;
    QSet<QString> m_seen;
    QTimer m_scanTimeout, m_reconnect;
    int m_tries = 0, m_scanId = 0;
    bool m_routing = true, m_useAudio = false, m_paused = false, m_sleeping = false;
};
