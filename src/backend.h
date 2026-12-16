#pragma once

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusServiceWatcher>
#include <QObject>
#include <QVariantMap>

using Interfaces = QMap<QString, QVariantMap>;
using Objects = QMap<QDBusObjectPath, Interfaces>;

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList devices READ devices NOTIFY changed)
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
  public:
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
    void added(const QDBusObjectPath &path, const Interfaces &interfaces);
    void removed(const QDBusObjectPath &path, const QStringList &interfaces);
    void properties(const QString &interface, const QVariantMap &values, const QStringList &invalid,
                    const QDBusMessage &message);

  private:
    void refresh();
    void reset();
    QDBusServiceWatcher m_service;
    QMap<QString, QVariantMap> m_devices;
    QMap<QString, int> m_battery;
    QMap<QString, bool> m_power;
    QString m_error, m_pending;
    int m_generation = 0;
    bool m_available = false;
};
