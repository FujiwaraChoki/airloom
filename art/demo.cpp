// Capture the real overlay against a synthetic desktop, away from personal data.
#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QPainter>
#include <QTimer>
#include "backend.h"
#include "theme.h"
#include "translator.h"

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    Theme theme;
    Translator translator;
    Backend backend;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.load(QUrl("qrc:/Banner.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());

    QImage wallpaper(1040, 380, QImage::Format_RGB32);
    QPainter paint(&wallpaper);
    QLinearGradient gradient(0, 0, 1040, 380);
    gradient.setColorAt(0, QColor("#292753"));
    gradient.setColorAt(.42, QColor("#787ec1"));
    gradient.setColorAt(.75, QColor("#6d639f"));
    gradient.setColorAt(1, QColor("#363063"));
    paint.fillRect(wallpaper.rect(), gradient);
    paint.setRenderHint(QPainter::Antialiasing);
    paint.setPen(Qt::NoPen);
    for (int i = 0; i < 3; ++i) {
        QLinearGradient streak(0, 240, 0, 390);
        streak.setColorAt(0, QColor("#6cb0ccff"));
        streak.setColorAt(1, QColor("#00191852"));
        paint.setBrush(streak);
        paint.save();
        paint.translate(520, 740 + i * 35);
        paint.rotate(-17 + i * 13);
        paint.drawEllipse(QPointF(0, 0), 1100, 448);
        paint.restore();
    }
    paint.end();
    QFile output;
    if (!output.open(stdout, QIODevice::WriteOnly))
        return 1;
    QTimer timer;
    timer.setTimerType(Qt::PreciseTimer);
    QElapsedTimer elapsed;
    elapsed.start();
    int frame = 0;
    QObject::connect(&timer, &QTimer::timeout, &app, [&] {
        const int target = elapsed.elapsed() * 60 / 1000;
        if (target < frame)
            return;
        if (frame == 10)
            backend.preview("pro");
        if (frame == 294)
            backend.preview("max");
        QImage image = wallpaper.copy();
        if (window->isVisible()) {
            QPainter p(&image);
            p.drawImage(QRect(92, 0, 856, 268), window->grabWindow());
        }
        do {
            output.write(reinterpret_cast<const char *>(image.constBits()), image.sizeInBytes());
            ++frame;
        } while (frame <= target && frame != 10 && frame != 294);
        if (frame >= 577)
            app.quit();
    });
    timer.start(5);
    return app.exec();
}
