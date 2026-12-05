#include <QApplication>
#include <QDateTime>
#include <QEasingCurve>
#include <QElapsedTimer>
#include <QFile>
#include <QFontDatabase>
#include <QLockFile>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QScreen>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <cmath>
#include <memory>
#include "mainwindow.h"
#include "uitheme.h"

namespace {
LogManager *logs = nullptr;

void qtLogHandler(QtMsgType type, const QMessageLogContext &, const QString &message) {
    if (logs) {
        const char *level = type == QtCriticalMsg || type == QtFatalMsg ? "CRITICAL" :
                            type == QtWarningMsg ? "WARNING" : type == QtInfoMsg ? "INFO" : "DEBUG";
        logs->log(QStringLiteral("[%1] %2").arg(QString::fromLatin1(level), message));
    }
}

class Splash final : public QWidget {
public:
    static constexpr int duration = 1630;
    explicit Splash(bool dark) : QWidget(nullptr, Qt::SplashScreen | Qt::FramelessWindowHint),
        colors(Ui::theme(dark)), mark(Ui::logo().pixmap(QSize(91, 91), devicePixelRatioF())) {
        setAttribute(Qt::WA_TranslucentBackground);
        resize(300, 280);
        if (auto *screen = QGuiApplication::primaryScreen()) move(screen->availableGeometry().center() - rect().center());
        frame.setTimerType(Qt::PreciseTimer);
        frame.setInterval(16);
        connect(&frame, &QTimer::timeout, this, qOverload<>(&QWidget::update));
    }
    void begin() { time.start(); frame.start(); show(); }
    void finish() { frame.stop(); hide(); }
protected:
    void mousePressEvent(QMouseEvent *) override {}
    void paintEvent(QPaintEvent *) override {
        const auto progress = [now = time.elapsed()](int a, int b) { return qBound<qreal>(0., (now - a) / qreal(b - a), 1.); };
        const auto eased = [](qreal t, QEasingCurve::Type curve) { return QEasingCurve(curve).valueForProgress(t); };
        const qreal enter = eased(progress(0, 235), QEasingCurve::OutCubic);
        const qreal fade = 1 - progress(1440, duration);
        constexpr qreal center = 150, logoY = 105, ground = 180, pi = 3.141592653589793;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.setOpacity(enter * fade);
        p.setPen(QPen(colors.border, 1));
        p.setBrush(colors.window);
        p.drawRoundedRect(QRectF(17, 12, 266, 249), 33, 33);
        QRadialGradient halo(QPointF(center, logoY), 98);
        halo.setColorAt(0, colors.tint);
        halo.setColorAt(1, Qt::transparent);
        p.setPen(Qt::NoPen);
        p.setBrush(halo);
        p.drawEllipse(QPointF(center, logoY), 98, 87);
        p.drawPixmap(QPointF(center - 45.5, logoY - 45.5 - 6 * (1 - enter)), mark);
        p.setPen(colors.text);
        QFont font = p.font(); font.setPixelSize(24); font.setBold(true); p.setFont(font);
        p.drawText(QRectF(25, 186, 250, 31), Qt::AlignCenter, QStringLiteral("Y Live"));
        font.setPixelSize(11); font.setBold(false); font.setLetterSpacing(QFont::AbsoluteSpacing, 2.);
        p.setFont(font); p.setPen(colors.muted);
        p.drawText(QRectF(25, 218, 250, 19), Qt::AlignCenter, QStringLiteral("LIVE WORKSPACE"));

        const auto orbit = [](qreal t) {
            const qreal angle = 2 * pi * (t + .25);
            return QPointF(center + std::cos(angle) * 59, logoY + std::sin(angle) * 51);
        };
        const qreal revolution = eased(progress(130, 990), QEasingCurve::InOutSine);
        const qreal fall = eased(progress(990, 1220), QEasingCurve::InQuad);
        const qreal hit = progress(1220, 1570);
        if (hit > 0) {
            for (int i = 0; i < 2; ++i) {
                qreal ripple = qBound<qreal>(0., (hit - .18 * i) / (1 - .18 * i), 1.);
                if (ripple <= 0.) continue;
                ripple = eased(ripple, QEasingCurve::OutCubic);
                QColor water("#58a7f4"); water.setAlphaF((1 - ripple) * .7 * fade);
                p.setPen(QPen(water, 1.5)); p.setBrush(Qt::NoBrush);
                p.drawEllipse(QPointF(center, ground), 4. + ripple * 40, 1.5 + ripple * 7);
            }
        }
        if (hit < .57) {
            QPointF point = orbit(revolution) + QPointF(0, 17 * fall);
            point.ry() -= 7 * std::sin(hit / .57 * pi);
            p.setOpacity(enter * fade * (1 - hit / .57));
            for (int i = 3; i >= 1 && fall == 0; --i) {
                if (revolution < .012 * i) continue;
                QColor trail("#58a7f4"); trail.setAlpha(100 - 22 * i);
                p.setPen(Qt::NoPen); p.setBrush(trail);
                p.drawEllipse(orbit(revolution - .012 * i), 4. - i * .7, 4. - i * .7);
            }
            const qreal squash = std::sin(qBound<qreal>(0., hit * 3., 1.) * pi);
            p.save(); p.translate(point);
            p.scale(1 - .14 * fall + .57 * squash, 1 + .23 * fall - .58 * squash);
            QPainterPath drop;
            drop.moveTo(0, -10); drop.cubicTo(3, -3, 7.6, 0, 7.6, 5);
            drop.cubicTo(7.6, 14, -7.6, 14, -7.6, 5); drop.cubicTo(-7.6, 0, -3, -3, 0, -10);
            p.setPen(Qt::NoPen); p.setBrush(QColor("#53a6ef")); p.drawPath(drop);
            p.setBrush(QColor(255, 255, 255, 160)); p.drawEllipse(QPointF(-2.2, 2.5), 1.7, 2.4);
            p.restore();
        }
    }
private:
    Ui::Theme colors;
    QPixmap mark;
    QElapsedTimer time;
    QTimer frame;
};
}

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    QApplication::setOrganizationName("YanYangStudio");
    QApplication::setApplicationName("YLive");
    QApplication::setApplicationDisplayName(QStringLiteral("Y Live"));
    QApplication::setApplicationVersion(YLIVE_VERSION);
    QApplication::setStyle("Fusion");
    QApplication::setWindowIcon(Ui::logo());
    // Prefer the platform's interface font; use the bundled CJK face as fallback on bare Linux desktops.
    const QStringList families = QFontDatabase::families();
    if (!families.contains("Microsoft YaHei UI") && !families.contains("PingFang SC") &&
        !families.contains("Noto Sans CJK SC")) {
        const int id = QFontDatabase::addApplicationFont(AppPaths::asset("fonts/SourceHanSansCN-Bold.otf"));
        const auto localFamilies = QFontDatabase::applicationFontFamilies(id);
        if (!localFamilies.isEmpty()) {
            QFont font = app.font();
            if (QGuiApplication::platformName() == "offscreen" && families.contains("Microsoft YaHei"))
                font.setFamilies({"Segoe UI", "Microsoft YaHei"});
            else {
                auto preferred = font.families();
                preferred.append(localFamilies.constFirst());
                font.setFamilies(preferred);
            }
            app.setFont(font);
        }
    }
    const bool smoke = app.arguments().contains("--smoke-test");
    const bool skipSplash = smoke || app.arguments().contains("--no-splash");
    std::unique_ptr<QTemporaryDir> temporarySettings;
    if (smoke) {
        temporarySettings = std::make_unique<QTemporaryDir>();
        if (!temporarySettings->isValid()) return 3;
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, temporarySettings->path());
        QStandardPaths::setTestModeEnabled(true);
        if (Ui::logo().isNull()) return 3;
    }

    const QString data = AppPaths::data();
    QLockFile instance(data + "/.instance-lock");
    if (!smoke && !instance.tryLock(0)) return 1;
    const QString markerPath = data + "/.session-active";
    const bool previousCrash = !smoke && QFile::exists(markerPath);
    QFile marker(markerPath);
    if (!smoke && marker.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        marker.write(QDateTime::currentDateTime().toString(Qt::ISODate).toUtf8());
        marker.close();
    }

    MainWindow window(previousCrash);
    logs = window.logger();
    if (!smoke) qInstallMessageHandler(qtLogHandler);
    if (auto *screen = QGuiApplication::primaryScreen()) {
        const QRect area = screen->availableGeometry();
        if (QGuiApplication::platformName() != "offscreen")
            window.resize(window.size().boundedTo(area.size()));
        window.move(area.center() - window.rect().center());
    }
    Splash splash(window.configuration().darkTheme);
    if (skipSplash || !window.configuration().animations) window.showWorkspace();
    else {
        splash.begin();
        QTimer::singleShot(Splash::duration, &app, [&] { window.showWorkspace(); splash.finish(); });
    }
    if (smoke) QTimer::singleShot(750, &app, [&] {
        const int index = app.arguments().indexOf("--screenshots");
        const QString folder = index >= 0 ? app.arguments().value(index + 1) : QString();
        app.exit(window.smokeTest(folder) ? 0 : 4);
    });
    const int result = app.exec();
    qInstallMessageHandler(nullptr);
    logs = nullptr;
    if (!smoke) QFile::remove(markerPath);
    return result;
}
