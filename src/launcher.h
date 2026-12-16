#pragma once
#include <QObject>

// The launcher and background service share one owner of Bluetooth and audio.
class Launcher : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.omarchy.Airloom")
  public slots:
    void Show() { emit requested(); }
  signals:
    void requested();
};
