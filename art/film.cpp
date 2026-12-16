// Motion design for the Airloom launch film. Coordinates are in full HD pixels.
#include <QFile>
#include <QGuiApplication>
#include <QIcon>
#include <QPainter>
#include <QPainterPath>
#include <cmath>
#include <algorithm>

namespace {
double clip(double x) { return std::clamp(x, 0., 1.); }
double ease(double x) {
    x = clip(x);
    return x * x * x * (10 + x * (-15 + 6 * x));
}
double out(double x) { return 1 - std::pow(1 - clip(x), 4); }
double mix(double a, double b, double k) { return a + (b - a) * k; }
QColor ink(const char *s, double alpha = 1) {
    QColor c(s);
    c.setAlphaF(clip(alpha));
    return c;
}

void glow(QPainter &p, int x, int y, int radius, QColor color) {
    QRadialGradient g(x, y, radius);
    g.setColorAt(0, color);
    color.setAlpha(0);
    g.setColorAt(1, color);
    p.fillRect(QRect(x - radius, y - radius, 2 * radius, 2 * radius), g);
}

void silk(QPainter &p, double t, int shot) {
    const bool day = shot == 2;
    const bool red = shot == 3;
    p.fillRect(0, 0, 1920, 1080, day ? QColor("#eff0ff") : red ? QColor("#160d1b") : QColor("#09091b"));
    const double phase = t * 1.07;
    if (day) {
        glow(p, 420, 450, 920, ink("#8e8def", .92));
        glow(p, 1600, 1100, 930, ink("#8bacef", .61));
    } else {
        glow(p, shot == 0 ? 1420 : 1040, shot == 0 ? 540 : 890, 1090,
             ink(red ? "#c73d60" : "#6641dd", red ? .39 : .67));
        glow(p, 70, 980, 910, ink(red ? "#662057" : "#244acf", .48));
        glow(p, 1790, 850, 800, ink(red ? "#d94326" : "#384ec3", .38));
    }
    // Two independent bundles cross out of phase and catch the light at their folds.
    p.save();
    p.setCompositionMode(day ? QPainter::CompositionMode_Multiply : QPainter::CompositionMode_Plus);
    for (int bundle = 0; bundle < 2; ++bundle) {
        QLinearGradient color(0, 0, 1920, 0);
        color.setColorAt(0, ink(day ? "#7f78eb" : red ? "#e94594" : "#4e78ff"));
        color.setColorAt(.43 + .14 * sin(phase * .4), ink(day ? "#a080ff" : red ? "#ff542f" : "#ac58ff"));
        color.setColorAt(1, ink(day ? "#769cff" : red ? "#ff9952" : "#48cef7"));
        for (int i = 0; i < 58; ++i) {
            const double f = i / 57.;
            QPainterPath path;
            for (int x = -16; x <= 1938; x += 12) {
                double u = x / 1920.;
                double a = u * 5 + phase * .72 + bundle * 2.6;
                double y = 845 + 125 * sin(a + f * 1.15) + 82 * cos(u * 8 - phase * .44 + bundle * 2 + f) +
                           (f - .5) * (228 + 186 * cos(4 * u + phase * .51)) + 135 * bundle;
                if (shot == 0)
                    y += 160 * (1 - u) - 200 * std::pow(u, 2);
                if (shot == 1 || shot == 5)
                    y += 125;
                if (shot == 2)
                    y += 240 * (u - .62);
                if (shot == 4)
                    y -= 150 * u;
                if (x == -16)
                    path.moveTo(x, y);
                else
                    path.lineTo(x, y);
            }
            p.setOpacity((.055 + .10 * std::pow(cos(3.14 * f), 6)) * (bundle ? .6 : 1.));
            p.setPen(QPen(color, 1.7 + 2.6 * std::pow(f, 4)));
            p.drawPath(path);
        }
    }
    p.restore();
}

QImage grab(const QString &folder, int frame) {
    QImage img(QString("build/film/%1/%2.png").arg(folder).arg(frame, 3, 10, QChar('0')));
    if (img.isNull())
        qFatal("Missing film element %s at %d", qPrintable(folder), frame);
    return img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

void image(QPainter &p, const QImage &img, double x, double y, double w, double opacity = 1) {
    double h = w * img.height() / img.width();
    p.save();
    p.setOpacity(p.opacity() * clip(opacity));
    p.drawImage(QRectF(x - w * .5, y - h * .5, w, h), img);
    p.restore();
}

QFont display(int size, int weight = 600) {
    QFont f("Inter Display");
    f.setPixelSize(size);
    f.setWeight(QFont::Weight(weight));
    f.setLetterSpacing(QFont::AbsoluteSpacing, -.035 * size);
    f.setHintingPreference(QFont::PreferNoHinting);
    return f;
}
void line(QPainter &p, QString text, int size, double x, double y, QColor color, double appear = 1,
          bool center = false, int weight = 600) {
    auto font = display(size, weight);
    p.save();
    p.setFont(font);
    p.setOpacity(p.opacity() * clip(appear));
    p.setPen(color);
    if (center)
        x -= QFontMetricsF(font).horizontalAdvance(text) * .5;
    p.drawText(QPointF(x, y + 58 * (1 - appear)), text);
    p.restore();
}

void banner(QPainter &p, const QString &scene, int frame, double x, double y, double factor, double alpha = 1) {
    // The banner center is 54 logical pixels below the top of the transparent layer.
    image(p, grab(scene, frame), x, y + 13 * factor, 428 * factor, alpha);
}

QImage compose(int frame) {
    QImage img(1920, 1080, QImage::Format_RGB32);
    QPainter p(&img);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
    const int shot = frame / 240, i = frame % 240;
    const double time = frame / 60., t = i / 60.;
    const double exit = ease((t - 3.49) / .51);
    const double enter = out(t / .93);
    silk(p, time, shot);
    const auto white = ink("#fcfbff");
    const auto blue = ink("#c0b7ff");
    const auto night = ink("#201b43");
    if (shot == 0) {
        const double k = out(t / 1.33);
        const double w = mix(1760, 890, k) + 30 * sin(1.55 * t);
        image(p, grab("pro", i), mix(1020, 1395, k) - 430 * exit, 512 - 420 * exit, w * (1 - .89 * exit),
              1 - ease((t - 3.82) / .18));
        p.setOpacity(1 - exit);
        line(p, "Airloom", 208, 139, 548, white, out((t - .23) / .95));
        line(p, "AirPods for Omarchy", 62, 151, 653, blue, out((t - .57) / .94), false, 500);
    } else if (shot == 1) {
        const auto zoom = ease((t - .38) / 1.15);
        const auto factor = mix(1.95, 3.85, zoom);
        banner(p, "connection", i, 960, mix(54 * 1.95, 401, zoom) - 455 * exit, factor, 1 - exit);
        const QString copy = "Your window keeps focus.";
        auto font = display(77, 500);
        const auto count = std::clamp(int((t - .92) * 18), 0, int(copy.size()));
        const auto typed = copy.left(count);
        QFontMetricsF m(font);
        const double x = 960 - m.horizontalAdvance(copy) * .5;
        p.setOpacity(1 - exit);
        line(p, typed, 77, x, 694, white, 1, false, 500);
        if (t > .76 && (t < 2.5 || fmod(t, .8) < .45))
            p.fillRect(QRectF(x + m.horizontalAdvance(typed) + 9, 631, 5, 77), blue);
    } else if (shot == 2) {
        image(p, grab("max", i), 457 - 90 * (1 - enter), 545, 876 + 280 * (1 - enter) + 30 * sin(t), 1 - exit);
        p.setOpacity(1 - exit);
        line(p, "Battery at", 125, 985, 414, night, enter);
        line(p, "a glance.", 125, 985, 541, night, out((t - .12) / .85));
        const double appear = out((t - .36) / .65);
        banner(p, "charge", std::max(0, i - 22), 1331, 728, 2.45, appear);
    } else if (shot == 3) {
        p.setOpacity(1 - exit);
        const double level = mix(0, .20, out(t / .96));
        p.save();
        p.translate(516, 530);
        p.scale(.81 + .19 * enter, .81 + .19 * enter);
        QRectF box(-296, -296, 592, 592);
        p.setPen(QPen(ink("#ffffff", .12), 48));
        p.drawEllipse(box);
        p.setPen(QPen(ink("#ff6559"), 48, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(box, 90 * 16, int(-5760 * level));
        line(p, "20%", 171, 0, 59, white, enter, true);
        p.restore();
        line(p, "Low battery", 120, 980, 440, white, enter);
        line(p, "alert", 120, 980, 559, ink("#ff918c"), out((t - .13) / .86));
        banner(p, "low", std::max(0, i - 24), 1328, 732, 2.48, out((t - .4) / .45));
    } else if (shot == 4) {
        p.setOpacity(1 - exit);
        const auto click = out((t - 2) / .23);
        const auto screen = grab("panel", t < 2 ? 0 : 1);
        const double x = 1371 + 202 * (1 - enter);
        const double w = 824;
        const double y = 539;
        p.save();
        p.setOpacity(enter * (1 - exit));
        const double h = w * screen.height() / screen.width();
        p.setPen(QPen(ink("#d9d6ff", .47), 2));
        p.drawRect(QRectF(x - w * .5 - 1, y - h * .5 - 1, w + 2, h + 2));
        image(p, screen, x, y, w);
        p.restore();
        line(p, "Reconnect", 116, 133, 491, white, enter);
        line(p, "in one click.", 116, 133, 615, blue, out((t - .15) / .83));
        const double move = ease((t - .9) / .96);
        p.save();
        p.translate(x + 287 - 421 * (1 - move), y - 137 + 286 * (1 - move));
        p.setOpacity((1 - exit) * ease((t - .71) / .33) * (1 - ease((t - 2.16) / .55)));
        if (t > 2) {
            p.setPen(QPen(ink("#c3aaff", 1 - click), 5));
            p.drawEllipse(QPointF(0, 0), 54 * click, 54 * click);
        }
        const double press = 1 - .22 * exp(-std::pow((t - 2) * 15, 2));
        p.scale(press, press);
        p.setBrush(white);
        p.setPen(QPen(ink("#100e22"), 3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolygon(QPolygonF{{0, 0}, {3, 43}, {14, 33}, {23, 51}, {32, 46}, {23, 29}, {39, 28}});
        p.restore();
    } else {
        static const auto icon = QIcon(":/airloom.svg").pixmap(512).toImage();
        image(p, icon, 960, 288 + 78 * (1 - enter), 172 * enter, enter);
        line(p, "Airloom", 180, 960, 564, white, out((t - .12) / .72), true);
        line(p, "AirPods for Omarchy", 60, 960, 663, blue, out((t - .32) / .75), true, 500);
        line(p, "Open source  ·  MIT License", 36, 960, 782, white, out((t - .65) / .76), true, 500);
    }
    p.setOpacity(1);
    if (frame < 10 || frame > 1410)
        p.fillRect(img.rect(), ink("#080815", frame < 10 ? 1 - ease(frame / 10.) : ease((frame - 1410) / 28.)));
    p.end();
    return img;
}
} // namespace

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    if (argc > 1) {
        for (int i = 1; i < argc; ++i) {
            const int f = QString(argv[i]).toInt();
            if (!compose(f).save(QString("build/film/still-%1.png").arg(f, 4, 10, QChar('0'))))
                return 1;
        }
        return 0;
    }
    QFile output;
    if (!output.open(stdout, QIODevice::WriteOnly))
        return 1;
    for (int frame = 0; frame < 1440; ++frame) {
        auto image = compose(frame);
        if (output.write(reinterpret_cast<const char *>(image.constBits()), image.sizeInBytes()) !=
            image.sizeInBytes())
            return 1;
    }
    return 0;
}
