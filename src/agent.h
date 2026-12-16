#pragma once
#include <QDBusContext>
#include <QDBusObjectPath>
#include <QObject>

// This agent is scoped to the app. It never becomes the system's default.
class PairingAgent : public QObject, protected QDBusContext {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.bluez.Agent1")
  public:
    QString target;
  public slots:
    void Release() {}
    void Cancel() {}
    void RequestAuthorization(const QDBusObjectPath &device) {
        if (target.isEmpty() || target != device.path())
            sendErrorReply("org.bluez.Error.Rejected", "No pairing request for this device");
    }
    void AuthorizeService(const QDBusObjectPath &device, const QString &uuid) {
        const QStringList audio{"1108", "110a", "110b", "110c", "110d", "110e", "110f", "1112", "111e", "111f"};
        if (!audio.contains(uuid.mid(4, 4).toLower()) || !uuid.endsWith("-0000-1000-8000-00805f9b34fb")) {
            sendErrorReply("org.bluez.Error.Rejected", "Not a Bluetooth audio profile");
            return;
        }
        RequestAuthorization(device);
    }
};
