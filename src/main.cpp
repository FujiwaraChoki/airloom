#include <QCommandLineParser>
#include <LayerShellQt/Window>

#include <QGuiApplication>
#include <QIcon>
#include <QKeySequence>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <QUrl>

#include "backend.h"
#include "launcher.h"
#include <QStandardPaths>
#include <QDBusReply>
#include "theme.h"
#include "translator.h"

int main(int argc, char *argv[]) {
    for (int i = 1; i < argc; ++i) {
        if (QStringList{"--help", "-h", "--version", "-v"}.contains(argv[i]))
            qputenv("QT_QPA_PLATFORM", "offscreen");
    }
    QGuiApplication app(argc, argv);
    app.setApplicationName("airloom");
    app.setApplicationVersion(AIRLOOM_VERSION);

    // Matches the window to airloom.desktop, so the compositor (Wayland app_id)
    // and the launcher pick up the installed icon. The compiled-in copy covers
    // a run from build/, and needs qt6-svg's icon engine.
    app.setDesktopFileName("airloom");
    app.setWindowIcon(QIcon::fromTheme("airloom", QIcon(":/airloom.svg")));

    QQuickStyle::setStyle("Material");

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator;
    app.installTranslator(&translator);

    QCommandLineParser parser;
    parser.setApplicationDescription("AirPods connection manager for Omarchy");
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption({"watch", "Listen for Bluetooth events without opening the panel."});
    parser.addOption({"preview", "Play a sample banner (pods, pro, max).", "model"});
    parser.process(app);
    const bool watch = parser.isSet("watch");
    const QString demo = parser.value("preview");
    if (!parser.positionalArguments().isEmpty() ||
        (parser.isSet("preview") && (watch || !QStringList{"pods", "pro", "max"}.contains(demo))))
        parser.showHelp(1);
    if (app.platformName() != "wayland" && app.platformName() != "offscreen") {
        qCritical() << "Airloom requires Wayland with layer shell. Try QT_QPA_PLATFORM=wayland.";
        return 1;
    }
    const bool panel = !watch && demo.isEmpty();
    app.setQuitOnLastWindowClosed(panel);
    const bool live = demo.isEmpty() && !qEnvironmentVariableIsSet("OMARCHY_LOOK_SCREENSHOT");
    auto session = QDBusConnection::sessionBus();
    Launcher launcher;
    if (live && panel) {
        auto show = QDBusMessage::createMethodCall("org.omarchy.Airloom", "/org/omarchy/Airloom",
                                                   "org.omarchy.Airloom", "Show");
        show.setAutoStartService(false);
        if (session.call(show, QDBus::Block, 2500).type() == QDBusMessage::ReplyMessage)
            return 0;
    }
    if (live && (!session.registerObject("/org/omarchy/Airloom", &launcher, QDBusConnection::ExportAllSlots) ||
                 !session.registerService("org.omarchy.Airloom"))) {
        qWarning() << "Cannot register Airloom on the session bus. Is it already running?";
        return 1;
    }

    Theme theme;
    Backend backend;

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    if (panel) {
        engine.load(QUrl("qrc:/Main.qml"));
        if (engine.rootObjects().isEmpty())
            return 1;
    }
    engine.load(QUrl("qrc:/Banner.qml"));
    if (engine.rootObjects().size() != (panel ? 2 : 1))
        return 1;
    auto *banner = qobject_cast<QQuickWindow *>(engine.rootObjects().last());
    if (app.platformName() == "wayland") {
        using Layer = LayerShellQt::Window;
        auto *surface = Layer::get(banner);
        surface->setScope("airloom");
        surface->setLayer(Layer::LayerOverlay);
        surface->setAnchors(Layer::AnchorTop);
        surface->setKeyboardInteractivity(Layer::KeyboardInteractivityNone);
        surface->setActivateOnShow(false);
        surface->setExclusiveZone(0);
        surface->setWantsToBeOnActiveScreen(true);
    }
    QQuickWindow *mainWindow = panel ? qobject_cast<QQuickWindow *>(engine.rootObjects().first()) : nullptr;
    QObject::connect(&launcher, &Launcher::requested, &engine, [&] {
        if (!mainWindow) {
            engine.load(QUrl("qrc:/Main.qml"));
            if (engine.rootObjects().size() < 2)
                return;
            mainWindow = qobject_cast<QQuickWindow *>(engine.rootObjects().last());
        }
        mainWindow->show();
        mainWindow->requestActivate();
    });
    if (live)
        QObject::connect(&backend, &Backend::notify, &backend, &Backend::previewRequested);
    if (!demo.isEmpty()) {
        QObject::connect(banner, &QWindow::visibleChanged, &app, [](bool visible) {
            if (!visible)
                QCoreApplication::quit();
        });
        backend.preview(demo);
    } else if (!qEnvironmentVariableIsSet("OMARCHY_LOOK_SCREENSHOT")) {
        backend.enableManagement(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) +
                                 "/settings.ini");
        backend.listen();
    }

    // `omarchy agent look app` runs the app offscreen with these set, to see
    // the window without a display: size it to OMARCHY_LOOK_SIZE when given,
    // press the keys in OMARCHY_LOOK_KEYS through the window's Shortcuts,
    // save it once it has settled, and quit.
    if (const QString shot = qEnvironmentVariable("OMARCHY_LOOK_SCREENSHOT"); !shot.isEmpty()) {
        const QStringList size = qEnvironmentVariable("OMARCHY_LOOK_SIZE").split('x');
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
            window && size.size() == 2)
            window->resize(size[0].toInt(), size[1].toInt());
        const QStringList keys = qEnvironmentVariable("OMARCHY_LOOK_KEYS").split(' ', Qt::SkipEmptyParts);
        for (int i = 0; i < keys.size(); ++i) {
            QTimer::singleShot(800 + i * 300, &app, [&engine, key = QKeySequence(keys[i])] {
                for (QObject *shortcut : engine.rootObjects().constFirst()->findChildren<QObject *>()) {
                    if (qstrcmp(shortcut->metaObject()->className(), "QQuickShortcut") == 0 &&
                        shortcut->property("enabled").toBool() &&
                        QKeySequence(shortcut->property("sequence").toString()) == key) {
                        QMetaObject::invokeMethod(shortcut, "activated");
                        break;
                    }
                }
            });
        }
        const int delay = qEnvironmentVariableIsSet("OMARCHY_LOOK_DELAY_MS")
                              ? qEnvironmentVariableIntValue("OMARCHY_LOOK_DELAY_MS")
                              : 1500;
        QTimer::singleShot(800 + keys.size() * 300 + delay, &app, [&engine, shot] {
            if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()))
                window->grabWindow().save(shot);
            QCoreApplication::quit();
        });
    }

    return app.exec();
}
