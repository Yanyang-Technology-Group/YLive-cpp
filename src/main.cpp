#include <QApplication>
#include <QDateTime>
#include <QEasingCurve>
#include <QElapsedTimer>
#include <QFile>
#include <QFontDatabase>
#include <QLockFile>
#include <QPainter>
#include <QScreen>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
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
    static constexpr int duration = 860;
    explicit Splash(bool dark) : QWidget(nullptr, Qt::SplashScreen | Qt::FramelessWindowHint),
        colors(Ui::theme(dark)), mark(Ui::logo().pixmap(QSize(91, 91), devicePixelRatioF())) {
        setAttribute(Qt::WA_TranslucentBackground);
        resize(300, 242);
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
        const auto progress = [now = time.elapsed()](int a, int b) {
            return qBound(0., double(now - a) / (b - a), 1.);
        };
        const qreal entering = QEasingCurve(QEasingCurve::OutBack).valueForProgress(progress(0, 475));
        const qreal leaving = QEasingCurve(QEasingCurve::InCubic).valueForProgress(progress(640, duration));
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.setOpacity(progress(0, 180) * (1 - leaving));
        p.translate(150, 120 + 18 * (1 - entering) - 9 * leaving);
        p.rotate(-5 * (1 - entering));
        const qreal scale = .92 + .08 * entering;
        p.scale(scale, scale);
        QLinearGradient surface(-132, -99, 132, 102);
        surface.setColorAt(0, colors.window);
        surface.setColorAt(1, colors.heroStart);
        p.setPen(QPen(colors.border, 1));
        p.setBrush(surface);
        p.drawRoundedRect(QRectF(-133, -99, 266, 198), 22, 22);
        p.drawPixmap(QPointF(-45.5, -72), mark);
        p.setPen(colors.text);
        QFont font = p.font();
        font.setPixelSize(27);
        font.setBold(true);
        p.setFont(font);
        p.drawText(QRectF(-112, 26, 224, 38), Qt::AlignCenter, QStringLiteral("YLive"));
        const qreal sweep = QEasingCurve(QEasingCurve::OutCubic).valueForProgress(progress(110, 640));
        p.setPen(Qt::NoPen);
        p.setBrush(colors.border);
        p.drawRoundedRect(QRectF(-35, 75, 70, 4), 2, 2);
        p.setBrush(colors.blue);
        p.drawRoundedRect(QRectF(-35, 75, 70 * sweep, 4), 2, 2);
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
    QApplication::setApplicationDisplayName(QStringLiteral("YLive"));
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
    const bool mediaSmoke = app.arguments().contains("--media-smoke-test");
    const bool smoke = mediaSmoke || app.arguments().contains("--smoke-test");
    const bool skipSplash = smoke || app.arguments().contains("--no-splash");
    std::unique_ptr<QTemporaryDir> temporarySettings;
    if (smoke) {
        temporarySettings = std::make_unique<QTemporaryDir>();
        if (!temporarySettings->isValid()) return 3;
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, temporarySettings->path());
        QStandardPaths::setTestModeEnabled(true);
        app.setProperty("yliveDataDirectory", temporarySettings->filePath("data"));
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
        app.exit((mediaSmoke ? window.mediaSmokeTest() : window.smokeTest(folder)) ? 0 : 4);
    });
    const int result = app.exec();
    qInstallMessageHandler(nullptr);
    logs = nullptr;
    if (!smoke) QFile::remove(markerPath);
    return result;
}
