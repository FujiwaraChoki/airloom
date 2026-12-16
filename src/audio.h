#pragma once

#include <QProcess>
#include <QTimer>
#include <QJsonArray>
#include <functional>

// PipeWire exposes Bluetooth outputs through its PulseAudio server. A Bluetooth
// connection often precedes the output by several seconds.
class Audio : public QObject {
    Q_OBJECT
  public:
    explicit Audio(QObject *parent = nullptr);
    ~Audio() override;
    void start();
    void select(const QString &address);
    void release(const QString &address);
    void cancel();
    QString selected() const { return m_active; }
    QString pending() const { return m_target; }
    static QString match(const QJsonArray &sinks, const QString &address);
  signals:
    void changed();
    void failure(QString reason);

  private:
    void refresh();
    void route(const QString &name, int source);
    void run(QStringList args, std::function<void(QByteArray)> success);
    void fail(const QString &message);
    QProcess m_monitor;
    QTimer m_deadline, m_debounce;
    QString m_target, m_active, m_previous, m_owned;
    QJsonArray m_sinks;
    bool m_routing = false, m_refreshing = false, m_again = false, m_restore = false;
    int m_epoch = 0;
};
