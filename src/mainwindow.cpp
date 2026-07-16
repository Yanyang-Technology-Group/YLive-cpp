#include "mainwindow.h"
#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QNetworkInterface>
#include <QProcess>
#include <QSaveFile>
#include <QTimer>
#include <QUrl>
#include <QTcpServer>
#include <QFontDatabase>
#include <QColorDialog>
#include <QPalette>
#include <QGridLayout>
#include <QNetworkReply>

// ──────── project path helpers ────────
QString MainWindow::projectRoot() {
    QDir dir(QCoreApplication::applicationDirPath());
    if (dir.dirName() == "build") dir.cdUp();
    return dir.absolutePath();
}
QString MainWindow::appPath(const QString &rel) { return projectRoot() + "/" + rel; }

// ═══════════════════════════════════════════
//  Construction / Destruction
// ═══════════════════════════════════════════

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    setWindowTitle("Y Live v1.0.1");
    resize(1200, 800);
    setMinimumSize(960, 680);

    cfg.livegoDir = appPath("libs/livego");
    cfg.hlsDir    = appPath("hls");
    cfg.fontPath  = appPath("fonts/SourceHanSansCN-Bold.otf");

    logMgr    = new LogManager(appPath("logs"), this);
    procMgr   = new ProcessManager(this);
    netMgr    = new QNetworkAccessManager(this);
    httpServer = new HttpServer(cfg.hlsDir, cfg.httpPort, this);

    // ── Forward LogManager output as signal ──
    connect(logMgr, &LogManager::logEmitted, this,
            [this](const QString &ts, const QString &s) { emit logMessage(ts, s); });

    // ── Process output → logs ──
    connect(procMgr, &ProcessManager::livegoOutput, this, [this](const QString &l) {
        logMgr->log("[livego] " + l);
        if (!rtmpRunning) return;
        if (l.contains("publish", Qt::CaseInsensitive)) {
            if (!obsConnected) {
                obsConnected = true;
                emit rtmpStatusChanged(true, "Online", "OBS 已连接");
                logMgr->log("OBS 推流已连接");
            }
        } else if (l.contains("unpublish", Qt::CaseInsensitive) ||
                   l.contains("delete", Qt::CaseInsensitive)) {
            if (obsConnected) {
                obsConnected = false;
                emit rtmpStatusChanged(true, "Online", "OBS 已断开");
                logMgr->log("OBS 推流已断开");
            }
        }
    });
    connect(procMgr, &ProcessManager::ffmpegOutput, this, [this](const QString &l) {
        if (l.contains("error", Qt::CaseInsensitive))
            logMgr->log("[FFmpeg] error " + l);
        else if (l.contains("frame="))
            logMgr->log("[FFmpeg] " + l);
    });
    connect(procMgr, &ProcessManager::livegoError,
            this, [this](const QString &m) { logMgr->log("livego error " + m); });
    connect(procMgr, &ProcessManager::ffmpegError,
            this, [this](const QString &m) { logMgr->log("FFmpeg error " + m); });

    // ── FRP events ──
    connect(procMgr, &ProcessManager::frpcOutput, this, [this](const QString &l) {
        logMgr->log("[FRP] " + l);
        if (l.contains("proxy", Qt::CaseInsensitive) &&
            (l.contains("start", Qt::CaseInsensitive) ||
             l.contains("success", Qt::CaseInsensitive))) {
            emit frpStatusChanged("Connected");
        }
    });
    connect(procMgr, &ProcessManager::frpcError,
            this, [this](const QString &m) { logMgr->log("FRP error " + m); });
    connect(procMgr, &ProcessManager::frpcStopped, this, [this]() {
        if (!frpRunning) return;
        frpRunning = false;
        QTimer::singleShot(0, this, [this]() {
            emit frpStatusChanged("Disconnected");
        });
    });

    // ── livego stopped ──
    connect(procMgr, &ProcessManager::livegoStopped, this, [this]() {
        obsMonitorTimer->stop();
        if (!rtmpRunning) return;
        rtmpRunning  = false;
        obsConnected = false;
        QTimer::singleShot(0, this, [this]() {
            emit rtmpStatusChanged(false, "Offline", "已停止");
        });
    });

    // ── OBS connection monitor (checks ESTABLISHED TCP connections via ss/netstat) ──
    obsMonitorTimer = new QTimer(this);
    connect(obsMonitorTimer, &QTimer::timeout, this, [this]() {
        if (!rtmpRunning) { obsMonitorTimer->stop(); return; }
        auto *proc = new QProcess(this);
        connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                this, [this, proc](int, QProcess::ExitStatus) {
            proc->deleteLater();
            if (!rtmpRunning) return;
            QString out = proc->readAllStandardOutput().trimmed();
            int count = out.isEmpty() ? 0 : out.toInt();
            bool hasConn = (count > 0);
            if (hasConn && !obsConnected) {
                obsConnected = true;
                emit rtmpStatusChanged(true, "Online", "OBS 已连接");
                logMgr->log("OBS 推流已连接");
            } else if (!hasConn && obsConnected) {
                obsConnected = false;
                emit rtmpStatusChanged(true, "Online", "OBS 已断开");
                logMgr->log("OBS 推流已断开");
            }
        });
        QString cmd = QString(
            "ss -tn state established sport = :%1 2>/dev/null | tail -n +2 | wc -l || "
            "netstat -tn 2>/dev/null | grep -c ':%1 .*ESTABLISHED'")
            .arg(cfg.rtmpPort);
        proc->start("sh", {"-c", cmd});
    });

    // ── HTTP server events ──
    connect(httpServer, &HttpServer::started, this, [this]() {
        logMgr->log("HTTP 服务器已启动 端口:" + QString::number(cfg.httpPort));
    });
    connect(httpServer, &HttpServer::error, this, [this](const QString &m) {
        logMgr->log("HTTP 服务器错误:" + m);
    });

    // Init checks
    loadFont();
    checkLivego();
    checkSystemFonts();
    updateUrls();
    logMgr->log("Y Live v1.0.1 启动成功");
    logMgr->log("本地IP: " + localIP());

    setupUI();
}

MainWindow::~MainWindow() {
    stopTranscode();
    stopRtmp();
    stopFrp();
    httpServer->stop();
}

// ═══════════════════════════════════════════
//  Font & System Checks
// ═══════════════════════════════════════════

void MainWindow::loadFont() {
    for (auto &fp : {appPath("fonts/SourceHanSansCN-Bold.otf")}) {
        if (!QFile::exists(fp)) continue;
        int id = QFontDatabase::addApplicationFont(fp);
        if (id == -1) continue;
        auto fs = QFontDatabase::applicationFontFamilies(id);
        if (!fs.isEmpty()) { logMgr->log("Loaded font: " + fs.first()); return; }
    }
    logMgr->log("No bundled font found, using system font.");
}

void MainWindow::checkLivego() {
    QString exe = cfg.livegoDir + "/livego";
    if (QFile::exists(exe)) logMgr->log("livego ready: " + exe);
    else logMgr->log("livego NOT found: " + exe);
}

void MainWindow::checkSystemFonts() {
    QStringList paths;
#ifdef Q_OS_WIN
    paths << "C:/Windows/Fonts/msyh.ttf" << "C:/Windows/Fonts/SimHei.ttf";
#else
    paths << "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc"
          << "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc"
          << "/usr/share/fonts/truetype/wqy/wqy-microhei.ttc"
          << "/System/Library/Fonts/PingFang.ttc";
#endif
    for (auto &p : paths) {
        if (QFile::exists(p)) {
            cfg.fontPath = p;
            logMgr->log("System font found: " + QFileInfo(p).fileName());
            return;
        }
    }
    logMgr->log("No CJK system font found; using default.");
}

// ═══════════════════════════════════════════
//  RTMP Management
// ═══════════════════════════════════════════

void MainWindow::startRtmp() {
    if (rtmpRunning) return;
    if (cfg.rtmpPort <= 0) { logMgr->log("Invalid RTMP port"); return; }
    if (!checkPortAvailable(cfg.rtmpPort)) {
        logMgr->log("RTMP port " + QString::number(cfg.rtmpPort) + " already in use");
        QMessageBox::warning(this, "Port Conflict",
                             "RTMP port " + QString::number(cfg.rtmpPort) + " is already in use");
        return;
    }
    const QString livegoConfig = createLivegoConfigFile();
    if (livegoConfig.isEmpty()) return;
    procMgr->startLivego(cfg.rtmpPort, cfg.hlsPort, cfg.flvPort,
                         cfg.apiPort, cfg.livegoDir, cfg.streamName, livegoConfig);
    QTimer::singleShot(1500, this, [this]() {
        if (procMgr->isLivegoRunning()) {
            rtmpRunning = true;
            obsConnected = false;
            obsMonitorTimer->start(3000);
            updateUrls();
            emit rtmpStatusChanged(true, "Online", "Waiting for OBS...");
            logMgr->log("RTMP server started on port:" + QString::number(cfg.rtmpPort));
            logMgr->log("Push URL: " + _pushUrl);
        } else {
            logMgr->log("Failed to start livego");
            emit rtmpStatusChanged(false, "Offline", "");
        }
    });
}

void MainWindow::stopRtmp() {
    if (!rtmpRunning) return;
    stopTranscode();
    rtmpRunning = false;
    obsMonitorTimer->stop();
    logMgr->log("Stopping RTMP server...");
    obsConnected = false;
    procMgr->stopLivego();
    logMgr->log("RTMP server stopped");
    QTimer::singleShot(0, this, [this]() {
        emit rtmpStatusChanged(false, "Offline", "已停止");
    });
}

void MainWindow::getStreamKey() {
    if (!rtmpRunning) {
        logMgr->log("Start RTMP service first");
        return;
    }
    logMgr->log("Fetching stream key...");
    QNetworkReply *r = netMgr->get(QNetworkRequest(
        QUrl(QString("http://127.0.0.1:%1/control/get?room=%2")
                 .arg(cfg.apiPort).arg(cfg.streamName))));
    connect(r, &QNetworkReply::finished, this, [this, r]() {
        r->deleteLater();
        if (r->error() != QNetworkReply::NoError) {
            logMgr->log("Stream key fetch failed: " + r->errorString());
            QMessageBox::warning(this, "Failed",
                                 "Cannot get stream key. Check livego.");
            return;
        }
        QByteArray d = r->readAll();
        logMgr->log("API response: " + QString::fromUtf8(d));
        QString k;
        QJsonDocument doc = QJsonDocument::fromJson(d);
        if (doc.isObject()) {
            QJsonObject o = doc.object();
            k = o["data"].toString();
            if (k.isEmpty()) k = o["key"].toString();
        }
        if (k.isEmpty()) {
            logMgr->log("No stream key in API response");
            QMessageBox::warning(this, "Failed", "Cannot parse stream key.");
            return;
        }
        currentStreamKey = k;
        emit streamKeyReady(k);
        logMgr->log("Stream key obtained: " + k);
        logMgr->log("Push URL: " + _pushUrl);
    });
}

// ═══════════════════════════════════════════
//  Transcoding
// ═══════════════════════════════════════════

void MainWindow::startTranscode() {
    if (transcoding) return;
    if (!rtmpRunning) {
        logMgr->log("Start RTMP service first");
        QMessageBox::information(this, "Hint", "Start RTMP service first");
        return;
    }
    if (cfg.subtitleText.isEmpty()) {
        logMgr->log("Enter subtitle text first");
        return;
    }
    if (!QDir().mkpath(cfg.hlsDir)) {
        logMgr->log("Cannot create HLS output directory: " + cfg.hlsDir);
        return;
    }
    QStringList args = buildFFmpegCommand();
    if (args.isEmpty()) return;
    httpServer->start();

    QString exe = appPath("libs/FFmpeg/bin/ffmpeg");
#ifdef Q_OS_WIN
    if (!QFile::exists(exe)) exe = appPath("libs/FFmpeg/bin/ffmpeg.exe");
    if (!QFile::exists(exe)) exe = "ffmpeg.exe";
#else
    if (!QFile::exists(exe)) exe = "ffmpeg";
#endif
    if (!procMgr->startFFmpeg(exe, args, ".")) {
        logMgr->log("FFmpeg start failed");
        return;
    }
    transcoding = true;
    emit transcodeStatusChanged(true);
    logMgr->log("Transcoding started");
    logMgr->log("Output: " + _hlsUrl);
}

void MainWindow::stopTranscode() {
    if (!transcoding) return;
    transcoding = false;
    logMgr->log("Stopping transcode...");
    procMgr->stopFFmpeg();
    httpServer->stop();
    logMgr->log("Transcode stopped");
    QTimer::singleShot(0, this, [this]() {
        emit transcodeStatusChanged(false);
    });
}

QStringList MainWindow::buildFFmpegCommand() {
    const QString subtitleFile = createSubtitleTextFile();
    if (subtitleFile.isEmpty()) return {};
    if (!QFile::exists(cfg.fontPath)) {
        logMgr->log("Subtitle font not found: " + cfg.fontPath);
        return {};
    }

    auto escapeFilterValue = [](QString value) {
        value.replace("\\", "\\\\");
        value.replace(":", "\\:");
        value.replace("'", "\\'");
        value.replace(",", "\\,");
        value.replace("[", "\\[");
        value.replace("]", "\\]");
        return value;
    };

    const QString filter =
        QString("drawtext=textfile='%1':fontfile='%2':x=10:y=H-th-30:fontcolor=%3:fontsize=%4%5")
            .arg(escapeFilterValue(subtitleFile), escapeFilterValue(cfg.fontPath), cfg.fontColor)
            .arg(cfg.fontSize)
            .arg(cfg.shadowEnabled ? ":shadowx=2:shadowy=2" : "");

    QStringList c;
    c << "-re" << "-i"
      << QString("http://127.0.0.1:%1/%2/%2.flv").arg(cfg.flvPort).arg(cfg.streamName);

    c << "-vf" << filter << "-c:v" << "libx264" << "-preset" << "veryfast"
      << "-c:a" << "aac" << "-b:a" << "128k"
      << "-f" << "hls" << "-hls_time" << "4" << "-hls_list_size" << "6"
      << "-hls_flags" << "delete_segments"
      << "-hls_segment_filename" << (cfg.hlsDir + "/segment_%03d.ts")
      << (cfg.hlsDir + "/" + cfg.streamName + ".m3u8");
    return c;
}

QString MainWindow::createSubtitleTextFile() {
    const QString subtitleFile = QDir(cfg.hlsDir).filePath("subtitle.txt");
    QSaveFile file(subtitleFile);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        logMgr->log("Cannot create subtitle file: " + subtitleFile);
        return {};
    }

    file.write(cfg.subtitleText.toUtf8());
    if (!file.commit()) {
        logMgr->log("Cannot save subtitle file: " + subtitleFile);
        return {};
    }
    return subtitleFile;
}

// ═══════════════════════════════════════════
//  FRP
// ═══════════════════════════════════════════

void MainWindow::browseFrpConfig() {
    QString p = QFileDialog::getOpenFileName(this, "Select FRP Config",
                                             QString(), "TOML (*.toml);;All (*)");
    if (!p.isEmpty()) {
        cfg.frpConfigPath = p;
        logMgr->log("FRP config selected: " + QFileInfo(p).fileName());
    }
}

void MainWindow::startFrp() {
    if (frpRunning) return;
    if (cfg.frpConfigPath.isEmpty() || !QFile::exists(cfg.frpConfigPath)) {
        logMgr->log("Invalid FRP config file");
        QMessageBox::warning(this, "Hint", "Select frpc.toml first");
        return;
    }
    logMgr->log("Starting FRP...");
    logMgr->log("Config: " + cfg.frpConfigPath);
    procMgr->startFrpc(cfg.frpConfigPath, appPath("libs/frpc"));
    frpRunning = true;
    emit frpStatusChanged("Connecting...");
}

void MainWindow::stopFrp() {
    if (!frpRunning) return;
    frpRunning = false;
    logMgr->log("Stopping FRP...");
    procMgr->stopFrpc();
    logMgr->log("FRP stopped");
    QTimer::singleShot(0, this, [this]() {
        emit frpStatusChanged("Disconnected");
    });
}

// ═══════════════════════════════════════════
//  Subtitle / Font helpers
// ═══════════════════════════════════════════

void MainWindow::browseFont() {
    QString p = QFileDialog::getOpenFileName(this, "Select Font", QString(),
                                             "Fonts (*.ttf *.otf)");
    if (!p.isEmpty()) {
        cfg.fontPath = p;
        logMgr->log("Font selected: " + QFileInfo(p).fileName());
        refreshSubtitlePreview();
    }
}

void MainWindow::previewSubtitle() {
    if (cfg.subtitleText.isEmpty()) {
        QMessageBox::information(this, "Hint", "Enter subtitle text");
        return;
    }
    refreshSubtitlePreview();
    logMgr->log("Subtitle preview updated");
}

void MainWindow::copyToClipboard(const QString &text, const QString &label) {
    QApplication::clipboard()->setText(text);
    logMgr->log("Copied " + label + ": " + text);
    QMessageBox::information(this, "Copied", label + ":\n" + text);
}

// ═══════════════════════════════════════════
//  URL builder
// ═══════════════════════════════════════════

void MainWindow::updateUrls() {
    QString ip = localIP();
    _pushUrl = QString("rtmp://%1:%2/%3").arg(ip).arg(cfg.rtmpPort).arg(cfg.streamName);
    if (cfg.useBuiltInPlayer) {
        _hlsUrl = QString("http://%1:%2/player?src=/%3.m3u8")
                      .arg(ip)
                      .arg(cfg.httpPort)
                      .arg(cfg.streamName);
    } else {
        _hlsUrl = QString("http://%1:%2/%3.m3u8")
                      .arg(ip)
                      .arg(cfg.httpPort)
                      .arg(cfg.streamName);
    }
    _flvUrl  = QString("http://%1:%2/%3/%3.flv").arg(ip).arg(cfg.flvPort).arg(cfg.streamName);
    emit urlsUpdated(_pushUrl, _hlsUrl, _flvUrl);
}

QString MainWindow::createLivegoConfigFile() {
    QString appName = cfg.streamName;
    appName.replace("\\", "\\\\");
    appName.replace("\"", "\\\"");

    const QString configFile = appPath("livego.yaml");
    QSaveFile file(configFile);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        logMgr->log("Cannot create livego config: " + configFile);
        return {};
    }

    const QString content = QString(
        "level: info\n"
        "rtmp_addr: \":%1\"\n"
        "httpflv_addr: \":%2\"\n"
        "api_addr: \":%3\"\n"
        "server:\n"
        "  - appname: \"%4\"\n"
        "    live: true\n"
        "    hls: false\n"
        "    api: true\n"
        "    flv: true\n")
        .arg(cfg.rtmpPort)
        .arg(cfg.flvPort)
        .arg(cfg.apiPort)
        .arg(appName);

    file.write(content.toUtf8());
    if (!file.commit()) {
        logMgr->log("Cannot save livego config: " + configFile);
        return {};
    }
    return configFile;
}

// ═══════════════════════════════════════════
//  Network helpers
// ═══════════════════════════════════════════

bool MainWindow::checkPortAvailable(int port) {
    QTcpServer s;
    return s.listen(QHostAddress::LocalHost, port);
}

QString MainWindow::localIP() {
    for (auto &iface : QNetworkInterface::allInterfaces()) {
        if (iface.flags().testFlag(QNetworkInterface::IsLoopBack)) continue;
        if (!iface.flags().testFlag(QNetworkInterface::IsUp)) continue;
        for (auto &e : iface.addressEntries()) {
            QHostAddress a = e.ip();
            if (a.protocol() == QAbstractSocket::IPv4Protocol &&
                !a.isLoopback() && !a.isLinkLocal())
                return a.toString();
        }
    }
    return "127.0.0.1";
}

QString MainWindow::lblStyle(const QString &color) {
    return QString("color: %1; background: transparent;").arg(color);
}

QString MainWindow::inputStyle() {
    return "color: #EDEDEF; background-color: #1A1A28; "
           "border: 1px solid rgba(255,255,255,0.08); "
           "border-radius: 8px; padding: 8px 12px; min-height: 22px;";
}

QString MainWindow::greenGradient() {
    return "QPushButton { border-radius: 8px; padding: 10px 20px; font-weight: bold; "
           "border: none; min-height: 24px; color: white; "
           "background-color: qlineargradient(x1:0,y1:0,x2:1,y2:1, "
           "stop:0 #22C55E, stop:1 #16A34A); }"
           "QPushButton:hover { background-color: qlineargradient(x1:0,y1:0,x2:1,y2:1, "
           "stop:0 #2ED76A, stop:1 #22C55E); }"
           "QPushButton:disabled { background-color: #1A3A1A; color: #6B7280; }";
}

QString MainWindow::redGradient() {
    return "QPushButton { border-radius: 8px; padding: 10px 20px; font-weight: bold; "
           "border: none; min-height: 24px; color: white; "
           "background-color: qlineargradient(x1:0,y1:0,x2:1,y2:1, "
           "stop:0 #EF4444, stop:1 #DC2626); }"
           "QPushButton:hover { background-color: qlineargradient(x1:0,y1:0,x2:1,y2:1, "
           "stop:0 #F87171, stop:1 #EF4444); }"
           "QPushButton:disabled { background-color: #3A1A1A; color: #6B7280; }";
}

QString MainWindow::blueGradient() {
    return "QPushButton { border-radius: 8px; padding: 10px 20px; font-weight: bold; "
           "border: none; min-height: 24px; color: white; "
           "background-color: qlineargradient(x1:0,y1:0,x2:1,y2:1, "
           "stop:0 #5E6AD2, stop:1 #4338CA); }"
           "QPushButton:hover { background-color: qlineargradient(x1:0,y1:0,x2:1,y2:1, "
           "stop:0 #7C85E0, stop:1 #5E6AD2); }"
           "QPushButton:disabled { background-color: #1A1A3A; color: #6B7280; }";
}

QString MainWindow::indigoGradient() {
    return "QPushButton { border-radius: 8px; padding: 10px 20px; font-weight: bold; "
           "border: none; min-height: 24px; color: white; "
           "background-color: qlineargradient(x1:0,y1:0,x2:1,y2:1, "
           "stop:0 #6366F1, stop:1 #4F46E5); }"
           "QPushButton:hover { background-color: qlineargradient(x1:0,y1:0,x2:1,y2:1, "
           "stop:0 #818CF8, stop:1 #6366F1); }"
           "QPushButton:disabled { background-color: #1A1A3A; color: #6B7280; }";
}

void MainWindow::setupUI() {
    auto *cw = new QWidget(this);
    setCentralWidget(cw);
    cw->setAutoFillBackground(true);
    QPalette pal;
    pal.setColor(QPalette::Window, QColor("#0A0A0F"));
    cw->setPalette(pal);

    auto *mainLayout = new QHBoxLayout(cw);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    auto *sidebar = new QWidget;
    sidebar->setFixedWidth(200);
    sidebar->setStyleSheet("background-color: #0D0D1A;");
    auto *sideLayout = new QVBoxLayout(sidebar);
    sideLayout->setContentsMargins(0, 0, 0, 0);
    sideLayout->setSpacing(0);

    auto *logoLabel = new QLabel("Y Live");
    logoLabel->setStyleSheet(
        "color: #A5B4FC; background: transparent; font-size: 20px; font-weight: bold; "
        "padding: 20px 16px 16px 16px;");
    logoLabel->setAlignment(Qt::AlignCenter);
    sideLayout->addWidget(logoLabel);

    navList = new QListWidget;
    navList->setStyleSheet(
        "QListWidget { background: transparent; border: none; outline: none; padding: 8px; }"
        "QListWidget::item { color: #9CA3AF; background: transparent; "
        "border-radius: 8px; padding: 10px 14px; margin: 2px 4px; }"
        "QListWidget::item:hover { background: rgba(255,255,255,0.05); color: #D1D5DB; }"
        "QListWidget::item:selected { background: rgba(165,180,252,0.12); color: #A5B4FC; "
        "border-left: 3px solid #A5B4FC; padding-left: 11px; }");
    navList->addItem("RTMP 服务");
    navList->addItem("字幕配置");
    navList->addItem("推流信息");
    navList->addItem("FRP 穿透");
    navList->addItem("转码控制");
    navList->addItem("设置");
    sideLayout->addWidget(navList, 1);

    auto *verLabel = new QLabel("v1.0.1");
    verLabel->setStyleSheet(
        "color: #6B7280; background: transparent; font-size: 11px; "
        "padding: 12px 16px 16px 16px;");
    verLabel->setAlignment(Qt::AlignCenter);
    sideLayout->addWidget(verLabel);

    mainLayout->addWidget(sidebar);

    auto *rightPanel = new QWidget;
    auto *rightLayout = new QVBoxLayout(rightPanel);
    rightLayout->setContentsMargins(20, 16, 20, 12);
    rightLayout->setSpacing(0);

    auto *headerLabel = new QLabel("Y Live v1.0.1");
    headerLabel->setStyleSheet("color: #EDEDEF; background: transparent; "
                                "font-size: 18px; font-weight: bold; padding-bottom: 12px;");
    rightLayout->addWidget(headerLabel);

    pages = new QStackedWidget;
    pages->setStyleSheet("background: transparent;");
    pages->addWidget(createRtmpPage());
    pages->addWidget(createSubtitlePage());
    pages->addWidget(createPushInfoPage());
    pages->addWidget(createFrpPage());
    pages->addWidget(createTranscodePage());
    pages->addWidget(createSettingsPage());
    rightLayout->addWidget(pages, 1);

    auto *logGroup = new QGroupBox("日志");
    logGroup->setStyleSheet(
        "QGroupBox { color: #9CA3AF; background: transparent; "
        "border: 1px solid rgba(255,255,255,0.06); border-radius: 8px; "
        "margin-top: 12px; padding-top: 16px; font-weight: bold; }"
        "QGroupBox::title { subcontrol-origin: margin; left: 12px; padding: 0 6px; }");
    auto *logLayout = new QVBoxLayout(logGroup);
    logLayout->setContentsMargins(8, 8, 8, 8);

    logArea = new QTextEdit;
    logArea->setReadOnly(true);
    logArea->setFont(QFont("Courier New", 12));
    logArea->setStyleSheet(
        "color: #22C55E; background: #0D0D1A; "
        "border: 1px solid rgba(255,255,255,0.05); "
        "border-radius: 8px; padding: 8px;");
    logLayout->addWidget(logArea);

    auto *logBtnRow = new QHBoxLayout;
    logBtnRow->addStretch();
    auto *clearLogBtn = new QPushButton("清空");
    clearLogBtn->setStyleSheet(
        "QPushButton { color: #9CA3AF; background-color: #27273B; "
        "border: 1px solid rgba(255,255,255,0.06); border-radius: 6px; "
        "padding: 4px 14px; }"
        "QPushButton:hover { color: #D1D5DB; background-color: #32324E; }");
    connect(clearLogBtn, &QPushButton::clicked, logArea, &QTextEdit::clear);
    logBtnRow->addWidget(clearLogBtn);

    auto *saveLogBtn = new QPushButton("保存");
    saveLogBtn->setStyleSheet(clearLogBtn->styleSheet());
    connect(saveLogBtn, &QPushButton::clicked, this, [this]() {
        QString fp = QFileDialog::getSaveFileName(this, "Save Log", "ylive.log",
                                                   "Log (*.log *.txt);;All (*)");
        if (!fp.isEmpty()) {
            QFile f(fp);
            if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
                f.write(logArea->toPlainText().toUtf8());
            }
        }
    });
    logBtnRow->addWidget(saveLogBtn);
    logLayout->addLayout(logBtnRow);

    rightLayout->addWidget(logGroup, 2);

    auto *footerLabel = new QLabel("c 2026 晏阳技术组  GPLv3");
    footerLabel->setStyleSheet(
        "color: #6B7280; background: transparent; font-size: 11px; "
        "padding-top: 8px;");
    footerLabel->setAlignment(Qt::AlignCenter);
    rightLayout->addWidget(footerLabel);

    mainLayout->addWidget(rightPanel, 1);

    connect(this, &MainWindow::logMessage, this,
            [this](const QString &ts, const QString &msg) {
        logArea->append(QString("[%1] %2").arg(ts, msg));
    });

    connect(navList, &QListWidget::currentRowChanged,
            pages, &QStackedWidget::setCurrentIndex);
    navList->setCurrentRow(0);
}

QWidget *MainWindow::createRtmpPage() {
    auto *page = new QWidget;
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(12);

    auto *sectionLabel = new QLabel("RTMP 服务参数配置");
    sectionLabel->setStyleSheet(lblStyle("#A5B4FC") +
                                 "font-size: 15px; font-weight: bold; padding-bottom: 4px;");
    lay->addWidget(sectionLabel);

    auto *grid = new QGridLayout;
    grid->setVerticalSpacing(10);
    grid->setHorizontalSpacing(12);

    auto addRow = [&](int r, const QString &title, QWidget *w) {
        auto *l = new QLabel(title);
        l->setStyleSheet(lblStyle());
        grid->addWidget(l, r, 0, Qt::AlignRight | Qt::AlignVCenter);
        grid->addWidget(w, r, 1);
    };

    rtmpPortEdit = new QLineEdit(QString::number(cfg.rtmpPort));
    rtmpPortEdit->setStyleSheet(inputStyle());
    addRow(0, "RTMP 端口", rtmpPortEdit);

    streamNameEdit = new QLineEdit(cfg.streamName);
    streamNameEdit->setStyleSheet(inputStyle());
    addRow(1, "流名", streamNameEdit);

    hlsPortEdit = new QLineEdit(QString::number(cfg.hlsPort));
    hlsPortEdit->setStyleSheet(inputStyle());
    addRow(2, "HLS 端口", hlsPortEdit);

    flvPortEdit = new QLineEdit(QString::number(cfg.flvPort));
    flvPortEdit->setStyleSheet(inputStyle());
    addRow(3, "FLV 端口", flvPortEdit);

    apiPortEdit = new QLineEdit(QString::number(cfg.apiPort));
    apiPortEdit->setStyleSheet(inputStyle());
    addRow(4, "API 端口", apiPortEdit);

    lay->addLayout(grid);

    auto connectPort = [this](QLineEdit *edit, int Config::*field) {
        connect(edit, &QLineEdit::textChanged, this, [this, field](const QString &v) {
            cfg.*field = v.toInt();
            updateUrls();
        });
    };
    connectPort(rtmpPortEdit, &Config::rtmpPort);
    connectPort(hlsPortEdit, &Config::hlsPort);
    connectPort(flvPortEdit, &Config::flvPort);
    connectPort(apiPortEdit, &Config::apiPort);
    connect(streamNameEdit, &QLineEdit::textChanged, this, [this](const QString &v) {
        cfg.streamName = v;
        updateUrls();
    });

    auto *statusGrid = new QGridLayout;
    statusGrid->setVerticalSpacing(6);

    auto *rsLabel = new QLabel("服务器状态:");
    rsLabel->setStyleSheet(lblStyle());
    statusGrid->addWidget(rsLabel, 0, 0);
    rtmpStatusValue = new QLabel("Offline");
    rtmpStatusValue->setStyleSheet(lblStyle("#EF4444") + "font-weight: bold;");
    statusGrid->addWidget(rtmpStatusValue, 0, 1);

    auto *obsLabel = new QLabel("OBS 连接:");
    obsLabel->setStyleSheet(lblStyle());
    statusGrid->addWidget(obsLabel, 1, 0);
    obsStatusValue = new QLabel("--");
    obsStatusValue->setStyleSheet(lblStyle("#6B7280"));
    statusGrid->addWidget(obsStatusValue, 1, 1);
    statusGrid->setColumnStretch(2, 1);

    lay->addLayout(statusGrid);

    auto *btnRow = new QHBoxLayout;
    btnRow->setSpacing(10);

    startRtmpBtn = new QPushButton("启动 RTMP");
    startRtmpBtn->setStyleSheet(greenGradient());
    connect(startRtmpBtn, &QPushButton::clicked, this, &MainWindow::startRtmp);
    btnRow->addWidget(startRtmpBtn);

    stopRtmpBtn = new QPushButton("停止 RTMP");
    stopRtmpBtn->setStyleSheet(redGradient());
    stopRtmpBtn->setEnabled(false);
    connect(stopRtmpBtn, &QPushButton::clicked, this, &MainWindow::stopRtmp);
    btnRow->addWidget(stopRtmpBtn);

    getKeyBtn = new QPushButton("获取推流码");
    getKeyBtn->setStyleSheet(blueGradient());
    getKeyBtn->setEnabled(false);
    connect(getKeyBtn, &QPushButton::clicked, this, &MainWindow::getStreamKey);
    btnRow->addWidget(getKeyBtn);

    btnRow->addStretch();
    lay->addLayout(btnRow);

    auto *keyRow = new QHBoxLayout;
    auto *keyLabel = new QLabel("推流码:");
    keyLabel->setStyleSheet(lblStyle());
    keyRow->addWidget(keyLabel);

    streamKeyValue = new QLabel("--");
    streamKeyValue->setStyleSheet(lblStyle("#A5B4FC") + "font-weight: bold;");
    streamKeyValue->setTextInteractionFlags(Qt::TextSelectableByMouse);
    keyRow->addWidget(streamKeyValue);

    copyKeyBtn = new QPushButton("复制");
    copyKeyBtn->setStyleSheet(
        "QPushButton { color: #D1D5DB; background-color: #27273B; "
        "border: 1px solid rgba(255,255,255,0.06); border-radius: 6px; "
        "padding: 4px 14px; }"
        "QPushButton:hover { background-color: #32324E; }");
    copyKeyBtn->setEnabled(false);
    connect(copyKeyBtn, &QPushButton::clicked, this, [this]() {
        copyToClipboard(currentStreamKey, "Stream Key");
    });
    keyRow->addWidget(copyKeyBtn);
    keyRow->addStretch();
    lay->addLayout(keyRow);

    lay->addStretch();

    connect(this, &MainWindow::rtmpStatusChanged, this,
            [this](bool running, const QString &status, const QString &conn) {
        startRtmpBtn->setEnabled(!running);
        stopRtmpBtn->setEnabled(running);
        getKeyBtn->setEnabled(running);

        rtmpStatusValue->setText(status);
        rtmpStatusValue->setStyleSheet(
            running ? lblStyle("#22C55E") + "font-weight: bold;"
                    : lblStyle("#EF4444") + "font-weight: bold;");
        obsStatusValue->setText(conn);
        if (conn.contains("已连接"))
            obsStatusValue->setStyleSheet(lblStyle("#22C55E"));
        else if (conn.contains("断开"))
            obsStatusValue->setStyleSheet(lblStyle("#EF4444"));
        else
            obsStatusValue->setStyleSheet(lblStyle("#FBBF24"));
    });

    connect(this, &MainWindow::streamKeyReady, this, [this](const QString &key) {
        streamKeyValue->setText(key);
        copyKeyBtn->setEnabled(true);
    });

    return page;
}

QWidget *MainWindow::createSubtitlePage() {
    auto *page = new QWidget;
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(14);

    auto *sectionLabel = new QLabel("字幕配置");
    sectionLabel->setStyleSheet(lblStyle("#A5B4FC") +
                                 "font-size: 15px; font-weight: bold; padding-bottom: 4px;");
    lay->addWidget(sectionLabel);

    auto *grid = new QGridLayout;
    grid->setVerticalSpacing(10);
    grid->setHorizontalSpacing(12);

    auto addLabel = [&](int r, const QString &t) {
        auto *l = new QLabel(t);
        l->setStyleSheet(lblStyle());
        grid->addWidget(l, r, 0, Qt::AlignRight | Qt::AlignVCenter);
    };

    subtitleTextEdit = new QLineEdit(cfg.subtitleText);
    subtitleTextEdit->setStyleSheet(inputStyle());
    addLabel(0, "字幕文字");
    grid->addWidget(subtitleTextEdit, 0, 1);
    connect(subtitleTextEdit, &QLineEdit::textChanged, this, [this](const QString &v) {
        cfg.subtitleText = v;
        refreshSubtitlePreview();
    });

    fontPathEdit = new QLineEdit(cfg.fontPath);
    fontPathEdit->setReadOnly(true);
    fontPathEdit->setStyleSheet(inputStyle());
    addLabel(1, "字体文件");
    grid->addWidget(fontPathEdit, 1, 1);

    auto *browseFontBtn = new QPushButton("浏览");
    browseFontBtn->setStyleSheet(
        "QPushButton { color: #D1D5DB; background-color: #27273B; "
        "border: 1px solid rgba(255,255,255,0.06); border-radius: 6px; "
        "padding: 8px 16px; }"
        "QPushButton:hover { background-color: #32324E; }");
    connect(browseFontBtn, &QPushButton::clicked, this, [this]() {
        browseFont();
        fontPathEdit->setText(cfg.fontPath);
    });
    grid->addWidget(browseFontBtn, 1, 2);

    addLabel(2, "字号");
    auto *sliderRow = new QHBoxLayout;
    fontSizeSlider = new QSlider(Qt::Horizontal);
    fontSizeSlider->setRange(12, 72);
    fontSizeSlider->setValue(cfg.fontSize);
    fontSizeSlider->setStyleSheet(
        "QSlider::groove:horizontal { background: #27273B; height: 6px; "
        "border-radius: 3px; }"
        "QSlider::handle:horizontal { background: #5E6AD2; width: 16px; height: 16px; "
        "margin: -5px 0; border-radius: 8px; }"
        "QSlider::sub-page:horizontal { background: #5E6AD2; border-radius: 3px; }");
    fontSizeSlider->setFixedWidth(200);
    sliderRow->addWidget(fontSizeSlider);

    fontSizeValue = new QLabel(QString::number(cfg.fontSize));
    fontSizeValue->setStyleSheet(lblStyle("#EDEDEF") + "font-weight: bold; min-width: 30px;");
    sliderRow->addWidget(fontSizeValue);
    sliderRow->addStretch();
    grid->addLayout(sliderRow, 2, 1);

    connect(fontSizeSlider, &QSlider::valueChanged, this, [this](int v) {
        cfg.fontSize = v;
        fontSizeValue->setText(QString::number(v));
        refreshSubtitlePreview();
    });

    addLabel(3, "字体颜色");
    colorBtn = new QPushButton;
    colorBtn->setFixedSize(36, 36);
    colorBtn->setStyleSheet(
        QString("background-color: %1; border: 2px solid rgba(255,255,255,0.12); "
                "border-radius: 8px;").arg(cfg.fontColor));
    connect(colorBtn, &QPushButton::clicked, this, [this]() {
        QColor c = QColorDialog::getColor(QColor(cfg.fontColor), this, "选择字幕颜色");
        if (c.isValid()) {
            cfg.fontColor = c.name();
            colorBtn->setStyleSheet(
                QString("background-color: %1; border: 2px solid rgba(255,255,255,0.12); "
                        "border-radius: 8px;").arg(cfg.fontColor));
            refreshSubtitlePreview();
        }
    });
    grid->addWidget(colorBtn, 3, 1, Qt::AlignLeft);

    addLabel(4, "文字阴影");
    shadowCheck = new QCheckBox;
    shadowCheck->setChecked(cfg.shadowEnabled);
    shadowCheck->setStyleSheet(
        "QCheckBox { color: #D1D5DB; background: transparent; spacing: 8px; }"
        "QCheckBox::indicator { width: 18px; height: 18px; border-radius: 4px; "
        "border: 2px solid rgba(255,255,255,0.12); background: #1A1A28; }"
        "QCheckBox::indicator:checked { background: #5E6AD2; border-color: #5E6AD2; }");
    connect(shadowCheck, &QCheckBox::toggled, this, [this](bool v) {
        cfg.shadowEnabled = v;
        refreshSubtitlePreview();
    });
    grid->addWidget(shadowCheck, 4, 1, Qt::AlignLeft);

    grid->setColumnStretch(3, 1);
    lay->addLayout(grid);

    auto *previewLabel = new QLabel("字幕预览");
    previewLabel->setStyleSheet(lblStyle("#A5B4FC") + "font-size: 15px; font-weight: bold;");
    lay->addWidget(previewLabel);

    subtitlePreviewCanvas = new QWidget;
    subtitlePreviewCanvas->setMinimumHeight(250);
    subtitlePreviewCanvas->setStyleSheet(
        "background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #27314A, stop:1 #101522); "
        "border: 1px solid #3B4663; border-radius: 10px;");
    auto *previewLayout = new QVBoxLayout(subtitlePreviewCanvas);
    previewLayout->setContentsMargins(20, 20, 20, 20);
    previewLayout->addStretch();
    auto *subtitleRow = new QHBoxLayout;
    subtitlePreviewText = new QLabel;
    subtitlePreviewText->setWordWrap(true);
    subtitlePreviewText->setStyleSheet("background: transparent;");
    subtitleShadowEffect = new QGraphicsDropShadowEffect(subtitlePreviewText);
    subtitleShadowEffect->setBlurRadius(3);
    subtitleShadowEffect->setOffset(2, 2);
    subtitleShadowEffect->setColor(Qt::black);
    subtitlePreviewText->setGraphicsEffect(subtitleShadowEffect);
    subtitleRow->addWidget(subtitlePreviewText, 0, Qt::AlignLeft | Qt::AlignBottom);
    subtitleRow->addStretch();
    previewLayout->addLayout(subtitleRow);
    lay->addWidget(subtitlePreviewCanvas);

    previewBtn = new QPushButton("刷新预览");
    previewBtn->setStyleSheet(indigoGradient());
    previewBtn->setFixedWidth(160);
    connect(previewBtn, &QPushButton::clicked, this, &MainWindow::previewSubtitle);
    lay->addWidget(previewBtn);

    refreshSubtitlePreview();

    lay->addStretch();
    return page;
}

void MainWindow::refreshSubtitlePreview() {
    if (!subtitlePreviewText) return;

    QFont font;
    const int fontId = QFontDatabase::addApplicationFont(cfg.fontPath);
    if (fontId != -1) {
        const QStringList families = QFontDatabase::applicationFontFamilies(fontId);
        if (!families.isEmpty()) font.setFamily(families.first());
    }
    font.setPixelSize(qMax(16, cfg.fontSize * 2));
    font.setBold(true);
    subtitlePreviewText->setFont(font);
    subtitlePreviewText->setText(cfg.subtitleText.isEmpty() ? "字幕文字" : cfg.subtitleText);
    subtitlePreviewText->setStyleSheet(QString("color: %1; background: transparent;").arg(cfg.fontColor));
    subtitleShadowEffect->setEnabled(cfg.shadowEnabled);
}

QWidget *MainWindow::createPushInfoPage() {
    auto *page = new QWidget;
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(12);

    auto *sectionLabel = new QLabel("推流信息");
    sectionLabel->setStyleSheet(lblStyle("#A5B4FC") +
                                 "font-size: 15px; font-weight: bold; padding-bottom: 4px;");
    lay->addWidget(sectionLabel);

    auto *infoGrid = new QGridLayout;
    infoGrid->setVerticalSpacing(12);
    infoGrid->setHorizontalSpacing(12);

    auto addInfoRow = [&](int r, const QString &title, QLabel *&val, QPushButton *&btn) {
        auto *tl = new QLabel(title);
        tl->setStyleSheet(lblStyle());
        infoGrid->addWidget(tl, r, 0, Qt::AlignRight | Qt::AlignVCenter);

        val = new QLabel("--");
        val->setStyleSheet(lblStyle("#EDEDEF"));
        val->setTextInteractionFlags(Qt::TextSelectableByMouse);
        val->setWordWrap(true);
        infoGrid->addWidget(val, r, 1);

        btn = new QPushButton("复制");
        btn->setStyleSheet(
            "QPushButton { color: #D1D5DB; background-color: #27273B; "
            "border: 1px solid rgba(255,255,255,0.06); border-radius: 6px; "
            "padding: 6px 14px; }"
            "QPushButton:hover { background-color: #32324E; }");
        infoGrid->addWidget(btn, r, 2);
    };

    addInfoRow(0, "RTMP 推流地址:", pushUrlValue, copyPushBtn);
    addInfoRow(1, "HLS 播放地址:", hlsUrlValue, copyHlsBtn);
    addInfoRow(2, "FLV 播放地址:", flvUrlValue, copyFlvBtn);

    infoGrid->setColumnStretch(1, 1);
    infoGrid->setColumnStretch(3, 1);
    lay->addLayout(infoGrid);

    auto *statusRow = new QHBoxLayout;
    auto *srvLabel = new QLabel("服务器状态:");
    srvLabel->setStyleSheet(lblStyle());
    statusRow->addWidget(srvLabel);
    serverInfoValue = new QLabel("Offline");
    serverInfoValue->setStyleSheet(lblStyle("#EF4444") + "font-weight: bold;");
    statusRow->addWidget(serverInfoValue);
    statusRow->addStretch();
    lay->addLayout(statusRow);

    lay->addStretch();

    connect(this, &MainWindow::urlsUpdated, this,
            [this](const QString &push, const QString &hls, const QString &flv) {
        pushUrlValue->setText(push);
        hlsUrlValue->setText(hls);
        flvUrlValue->setText(flv);
    });

    connect(copyPushBtn, &QPushButton::clicked, this, [this]() {
        copyToClipboard(_pushUrl, "RTMP 推流地址");
    });
    connect(copyHlsBtn, &QPushButton::clicked, this, [this]() {
        copyToClipboard(_hlsUrl, "HLS 播放地址");
    });
    connect(copyFlvBtn, &QPushButton::clicked, this, [this]() {
        copyToClipboard(_flvUrl, "FLV 播放地址");
    });

    connect(this, &MainWindow::rtmpStatusChanged, this,
            [this](bool running, const QString &status, const QString &) {
        serverInfoValue->setText(status);
        serverInfoValue->setStyleSheet(
            running ? lblStyle("#22C55E") + "font-weight: bold;"
                    : lblStyle("#EF4444") + "font-weight: bold;");
    });

    return page;
}

QWidget *MainWindow::createFrpPage() {
    auto *page = new QWidget;
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(14);

    auto *sectionLabel = new QLabel("FRP 内网穿透");
    sectionLabel->setStyleSheet(lblStyle("#A5B4FC") +
                                 "font-size: 15px; font-weight: bold; padding-bottom: 4px;");
    lay->addWidget(sectionLabel);

    auto *statusRow = new QHBoxLayout;
    auto *sLabel = new QLabel("连接状态:");
    sLabel->setStyleSheet(lblStyle());
    statusRow->addWidget(sLabel);
    frpStatusValue = new QLabel("Disconnected");
    frpStatusValue->setStyleSheet(lblStyle("#EF4444") + "font-weight: bold;");
    statusRow->addWidget(frpStatusValue);
    statusRow->addStretch();
    lay->addLayout(statusRow);

    auto *cfgRow = new QHBoxLayout;
    auto *cfgLabel = new QLabel("配置文件:");
    cfgLabel->setStyleSheet(lblStyle());
    cfgRow->addWidget(cfgLabel);

    frpConfigPathEdit = new QLineEdit(cfg.frpConfigPath);
    frpConfigPathEdit->setReadOnly(true);
    frpConfigPathEdit->setStyleSheet(inputStyle());
    frpConfigPathEdit->setPlaceholderText("未选择");
    cfgRow->addWidget(frpConfigPathEdit, 1);

    auto *browseCfgBtn = new QPushButton("选择");
    browseCfgBtn->setStyleSheet(
        "QPushButton { color: #D1D5DB; background-color: #27273B; "
        "border: 1px solid rgba(255,255,255,0.06); border-radius: 6px; "
        "padding: 8px 16px; }"
        "QPushButton:hover { background-color: #32324E; }");
    connect(browseCfgBtn, &QPushButton::clicked, this, [this]() {
        browseFrpConfig();
        frpConfigPathEdit->setText(cfg.frpConfigPath);
    });
    cfgRow->addWidget(browseCfgBtn);
    lay->addLayout(cfgRow);

    auto *btnRow = new QHBoxLayout;
    btnRow->setSpacing(10);

    startFrpBtn = new QPushButton("启动穿透");
    startFrpBtn->setStyleSheet(greenGradient());
    connect(startFrpBtn, &QPushButton::clicked, this, &MainWindow::startFrp);
    btnRow->addWidget(startFrpBtn);

    stopFrpBtn = new QPushButton("停止穿透");
    stopFrpBtn->setStyleSheet(redGradient());
    stopFrpBtn->setEnabled(false);
    connect(stopFrpBtn, &QPushButton::clicked, this, &MainWindow::stopFrp);
    btnRow->addWidget(stopFrpBtn);
    btnRow->addStretch();
    lay->addLayout(btnRow);

    auto *hintLabel = new QLabel(
        "提示: 使用 FRP 需要先在服务器端部署 frps 服务，\n"
        "然后在本地配置 frpc.toml 文件指向服务器地址。");
    hintLabel->setStyleSheet(lblStyle("#6B7280") + "padding-top: 8px;");
    hintLabel->setWordWrap(true);
    lay->addWidget(hintLabel);

    lay->addStretch();

    connect(this, &MainWindow::frpStatusChanged, this, [this](const QString &status) {
        frpStatusValue->setText(status);
        bool connected = (status == "Connected");
        startFrpBtn->setEnabled(!connected && status != "Connecting...");
        stopFrpBtn->setEnabled(connected || status == "Connecting...");

        if (connected)
            frpStatusValue->setStyleSheet(lblStyle("#22C55E") + "font-weight: bold;");
        else if (status == "Connecting...")
            frpStatusValue->setStyleSheet(lblStyle("#FBBF24") + "font-weight: bold;");
        else
            frpStatusValue->setStyleSheet(lblStyle("#EF4444") + "font-weight: bold;");
    });

    return page;
}

QWidget *MainWindow::createTranscodePage() {
    auto *page = new QWidget;
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(14);

    auto *sectionLabel = new QLabel("转码控制");
    sectionLabel->setStyleSheet(lblStyle("#A5B4FC") +
                                 "font-size: 15px; font-weight: bold; padding-bottom: 4px;");
    lay->addWidget(sectionLabel);

    auto *btnRow = new QHBoxLayout;
    btnRow->setSpacing(10);

    startTransBtn = new QPushButton("启动转码");
    startTransBtn->setStyleSheet(greenGradient());
    connect(startTransBtn, &QPushButton::clicked, this, &MainWindow::startTranscode);
    btnRow->addWidget(startTransBtn);

    stopTransBtn = new QPushButton("停止转码");
    stopTransBtn->setStyleSheet(redGradient());
    stopTransBtn->setEnabled(false);
    connect(stopTransBtn, &QPushButton::clicked, this, &MainWindow::stopTranscode);
    btnRow->addWidget(stopTransBtn);
    btnRow->addStretch();
    lay->addLayout(btnRow);

    auto *descLabel = new QLabel(
        "转码功能将 RTMP 流转码为 HLS 格式，并叠加字幕水印。\n"
        "转码依赖 FFmpeg，请确保 libs/FFmpeg/bin/ffmpeg 可执行。\n"
        "启动转码前需先启动 RTMP 服务并配置字幕参数。");
    descLabel->setStyleSheet(lblStyle("#6B7280") + "padding-top: 8px;");
    descLabel->setWordWrap(true);
    lay->addWidget(descLabel);

    lay->addStretch();

    connect(this, &MainWindow::transcodeStatusChanged, this, [this](bool running) {
        startTransBtn->setEnabled(!running);
        stopTransBtn->setEnabled(running);
    });

    return page;
}

QWidget *MainWindow::createSettingsPage() {
    auto *page = new QWidget;
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(10);

    auto *sectionLabel = new QLabel("设置");
    sectionLabel->setStyleSheet(lblStyle("#A5B4FC") +
                                 "font-size: 15px; font-weight: bold; padding-bottom: 4px;");
    lay->addWidget(sectionLabel);

    auto *card = new QWidget;
    card->setStyleSheet(
        "background-color: rgba(255,255,255,0.03); "
        "border: 1px solid rgba(255,255,255,0.06); border-radius: 12px; "
        "padding: 20px;");
    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setSpacing(8);

    auto addInfo = [&](const QString &k, const QString &v) {
        auto *row = new QHBoxLayout;
        auto *kl = new QLabel(k);
        kl->setStyleSheet(lblStyle("#9CA3AF"));
        kl->setFixedWidth(100);
        row->addWidget(kl);
        auto *vl = new QLabel(v);
        vl->setStyleSheet(lblStyle("#EDEDEF"));
        row->addWidget(vl);
        row->addStretch();
        cardLayout->addLayout(row);
    };

    addInfo("应用版本", "v1.0.1");
    addInfo("技术栈", "Qt6 C++ / livego / FFmpeg / FRP");
    addInfo("开源协议", "GPLv3");
    addInfo("开发团队", "晏阳技术组");

    auto *embeddedPlayerCheck = new QCheckBox("使用内置播放器打开 HLS 地址");
    embeddedPlayerCheck->setChecked(cfg.useBuiltInPlayer);
    embeddedPlayerCheck->setStyleSheet(
        "QCheckBox { color: #D1D5DB; background: transparent; spacing: 8px; }"
        "QCheckBox::indicator { width: 18px; height: 18px; border-radius: 4px; "
        "border: 2px solid rgba(255,255,255,0.12); background: #1A1A28; }"
        "QCheckBox::indicator:checked { background: #5E6AD2; border-color: #5E6AD2; }");
    connect(embeddedPlayerCheck, &QCheckBox::toggled, this, [this](bool enabled) {
        cfg.useBuiltInPlayer = enabled;
        updateUrls();
    });
    cardLayout->addWidget(embeddedPlayerCheck);

    auto *embeddedPlayerHint = new QLabel("关闭后将提供原始 .m3u8 地址。");
    embeddedPlayerHint->setStyleSheet(lblStyle("#6B7280"));
    cardLayout->addWidget(embeddedPlayerHint);

    auto *copyRow = new QHBoxLayout;
    auto *copyLabel = new QLabel("版权信息");
    copyLabel->setStyleSheet(lblStyle("#9CA3AF"));
    copyLabel->setFixedWidth(100);
    copyRow->addWidget(copyLabel);
    auto *copyValue = new QLabel("c 2026 晏阳技术组");
    copyValue->setStyleSheet(lblStyle("#EDEDEF"));
    copyRow->addWidget(copyValue);
    copyRow->addStretch();
    cardLayout->addLayout(copyRow);

    lay->addWidget(card);
    lay->addStretch();
    return page;
}
