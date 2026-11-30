#include <QApplication>
#include <QElapsedTimer>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QIcon>
#include <QPixmap>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QRegularExpression>
#include <QPropertyAnimation>
#include <QScreen>
#include <QStandardPaths>
#include <QTimer>
#include <QWidget>
#include "mainwindow.h"

namespace {
LogManager *logs = nullptr;
void qtLogHandler(QtMsgType type, const QMessageLogContext &context, const QString &message) {
    Q_UNUSED(context);
    if (logs) {
        const QString level = type == QtCriticalMsg || type == QtFatalMsg ? "CRITICAL" :
                              type == QtWarningMsg ? "WARNING" :
                              type == QtInfoMsg ? "INFO" : "DEBUG";
        logs->log(QString("[%1] %2").arg(level, message));
    }
    if (type == QtFatalMsg) abort();
}

class StartupSplash final : public QWidget {
public:
    explicit StartupSplash() : QWidget(nullptr,
        Qt::SplashScreen | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint) {
        setAttribute(Qt::WA_TranslucentBackground);
        resize(350, 320);
        if (auto *screen = QGuiApplication::primaryScreen())
            move(screen->availableGeometry().center() - rect().center());
        clock.start();
        timer.setInterval(16);
        connect(&timer, &QTimer::timeout, this, [this] { update(); });
    }
    void begin() { show(); timer.start(); }
    void finish() { timer.stop(); close(); }
    bool complete() const { return clock.elapsed() >= 1850; }
protected:
    void paintEvent(QPaintEvent *) override {
        const qreal t = qMin<qreal>(1, clock.elapsed() / 1850.0);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(), QColor(20, 21, 25, 244));
        const QPointF c(width() / 2.0, height() / 2.0 - 12);
        QRadialGradient glow(c, 100);
        glow.setColorAt(0, QColor(232, 95, 69, 36));
        glow.setColorAt(1, QColor(232, 95, 69, 0));
        p.setPen(Qt::NoPen); p.setBrush(glow); p.drawEllipse(c, 100, 100);
        p.setBrush(QColor("#E85F45")); p.drawEllipse(c, 43, 43);
        p.setPen(QPen(Qt::white, 5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        QPainterPath yl;
        yl.moveTo(c.x()-17,c.y()-19); yl.lineTo(c.x(),c.y()-2); yl.lineTo(c.x()+17,c.y()-19);
        yl.moveTo(c.x(),c.y()-2); yl.lineTo(c.x(),c.y()+15); yl.lineTo(c.x()+17,c.y()+15);
        p.drawPath(yl);
        p.setPen(QColor("#F6F1EC")); p.setFont(QFont("Segoe UI",20,QFont::DemiBold));
        p.drawText(QRect(0,204,width(),32),Qt::AlignCenter,QStringLiteral("Y Live"));
        p.setPen(QColor("#A5A1A0"));p.setFont(QFont("Segoe UI",10));
        p.drawText(QRect(0,238,width(),24),Qt::AlignCenter,QStringLiteral("让开播变得更简单"));
        const QPointF orbit=c+QPointF(55*qCos(t*2*M_PI-M_PI_2),55*qSin(t*2*M_PI-M_PI_2));
        const qreal fall=qBound<qreal>(0,(t-.72)/.28,1);
        const QPointF drop=t<.72?orbit:QPointF(orbit.x(),c.y()+85*fall);
        QPainterPath water;water.moveTo(drop.x(),drop.y()-8);
        water.cubicTo(drop.x()+12,drop.y()+8,drop.x()+9,drop.y()+14,drop.x(),drop.y()+14);
        water.cubicTo(drop.x()-9,drop.y()+14,drop.x()-12,drop.y()+8,drop.x(),drop.y()-8);
        p.setPen(Qt::NoPen);p.setBrush(QColor("#F2997C"));p.drawPath(water);
        if(t>.93){p.setBrush(Qt::NoBrush);p.setPen(QPen(QColor(242,153,124,int(150*(1-(t-.93)/.07))),2));p.drawEllipse(QPointF(c.x(),c.y()+88),20*(t-.93)/.07,4*(t-.93)/.07);}
    }
private:
    QElapsedTimer clock; QTimer timer;
};
}

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    QApplication::setOrganizationName("YanYangStudio");
    QApplication::setApplicationName("YLive");
    QApplication::setApplicationDisplayName(QStringLiteral("Y Live"));
    QApplication::setApplicationVersion(YLIVE_VERSION);
    QPixmap logo(128,128);logo.fill(Qt::transparent);
    {QPainter p(&logo);p.setRenderHint(QPainter::Antialiasing);p.setBrush(QColor("#202127"));p.setPen(Qt::NoPen);p.drawEllipse(2,2,124,124);p.setBrush(QColor("#E85F45"));p.drawEllipse(9,9,110,110);p.setPen(QPen(Qt::white,8,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));QPainterPath path;path.moveTo(34,37);path.lineTo(64,65);path.lineTo(94,37);path.moveTo(64,64);path.lineTo(64,96);path.lineTo(96,96);p.drawPath(path);}
    QApplication::setWindowIcon(QIcon(logo));

    const QString data = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    QDir().mkpath(data);
    const QString markerPath = data + "/.session-active";
    const bool previousCrash = QFile::exists(markerPath);
    QFile marker(markerPath);
    if (!marker.open(QIODevice::WriteOnly | QIODevice::Truncate)) return 2;
    marker.write(QDateTime::currentDateTime().toString(Qt::ISODate).toUtf8());
    marker.flush();

    MainWindow window(previousCrash);
    logs = window.logger();
    qInstallMessageHandler(qtLogHandler);
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &app, [&marker] {
        qInstallMessageHandler(nullptr);
        marker.close();
        QFile::remove(marker.fileName());
    });

    StartupSplash splash;
    splash.begin();
    QTimer reveal;
    reveal.setInterval(20);
    QObject::connect(&reveal, &QTimer::timeout, &app, [&] {
        if (!splash.complete()) return;
        reveal.stop();
        splash.finish();
        window.show();
        const QRect end = window.geometry();
        QRect start=end; start.setSize(QSize(end.width()-30,end.height()-20));
        start.moveCenter(end.center());
        window.setGeometry(start);
        auto *animation=new QPropertyAnimation(&window,"geometry",&window);
        animation->setDuration(460);
        animation->setStartValue(start);
        animation->setEndValue(end);
        animation->setEasingCurve(QEasingCurve::OutBack);
        animation->start(QAbstractAnimation::DeleteWhenStopped);
    });
    reveal.start();
    return app.exec();
}
