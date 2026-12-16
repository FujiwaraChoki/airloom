// Capture the real windows with a deterministic clock and local device fixtures.
#include "backend.h"
#include "theme.h"
#include "translator.h"
#include <QAnimationDriver>
#include <QDir>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>

class Clock : public QAnimationDriver {
  public:
    qint64 time = 0;
    qint64 elapsed() const override { return time; }
};

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    QQuickStyle::setStyle("Material");
    QTemporaryDir temp;
    if (!temp.isValid())
        return 1;
    Translator translator(temp.filePath("language"));
    Clock clock;
    clock.install();
    if (argc != 2)
        return 1;
    const QString scene = argv[1];
    {
        const bool panel = scene == "panel";
        const QString out = "build/film/" + scene;
        if (!QDir().mkpath(out))
            return 1;
        QDir().mkpath(temp.filePath("theme"));
        QFile config(temp.filePath("theme/colors.toml"));
        if (!config.open(QFile::WriteOnly))
            return 1;
        config.write(scene == "charge"
                         ? "mode = \"light\"\nbackground = \"#ffffff\"\n"
                         : "background = \"#19162a\"\nforeground = \"#f7f5ff\"\naccent = \"#c1b3ff\"\n");
        config.close();
        Theme theme(temp.path());
        Backend backend;
        backend.update("/org/bluez/hci0", "org.bluez.Adapter1", {{"Powered", true}});
        backend.update("/org/bluez/hci0/dev_AA_BB_CC_DD_EE_FF", "org.bluez.Device1", {{"Name", "AirPods"}, {"Paired", true}});
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl(panel ? "qrc:/Main.qml" : "qrc:/Banner.qml"));
        if (engine.rootObjects().isEmpty())
            return 1;
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        if (scene == "low")
            backend.previewRequested("demo", "AirPods Max", "max", 20, "low");
        else if (!panel)
            backend.preview(scene == "charge" ? "max" : "pro");
        app.processEvents();
        const auto start = clock.time;
        for (int i = 0; i < (panel ? 2 : 240); ++i) {
            if (panel && i == 1) {
                backend.update("/org/bluez/hci0/dev_AA_BB_CC_DD_EE_FF", "org.bluez.Device1", {{"Connected", true}});
                backend.update("/org/bluez/hci0/dev_AA_BB_CC_DD_EE_FF", "org.bluez.Battery1", {{"Percentage", quint8(78)}});
            }
            clock.time = start + (panel ? i * 500 : i * 1000 / 60);
            clock.advance();
            app.processEvents();
            app.processEvents();
            const QImage frame = window->grabWindow();
            if (!frame.save(out + QString("/%1.png").arg(i, 3, 10, QChar('0')), "PNG", 10))
                return 1;
        }
    }
    clock.uninstall();
}
