#include "mainwindow.h"

#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QCheckBox>
#include <QComboBox>
#include <QGraphicsDropShadowEffect>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkInterface>
#include <QNetworkReply>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSaveFile>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStyle>
#include <QTimer>
#include <QUuid>

namespace {
QString localAddress() {
    const auto addresses = QNetworkInterface::allAddresses();
    for (const auto &ip : addresses)
        if (ip.protocol() == QAbstractSocket::IPv4Protocol && ip.toString().startsWith("192.168.")) return ip.toString();
    for (const auto &ip : addresses)
        if (ip.protocol() == QAbstractSocket::IPv4Protocol && !ip.isLoopback()) return ip.toString();
    return "127.0.0.1";
}

QString processName(ProcessManager::Kind kind) {
    switch (kind) {
    case ProcessManager::Engine: return "MediaMTX";
    case ProcessManager::Transcoder: return "FFmpeg";
    case ProcessManager::Tunnel: return "FRP";
    default: return QStringLiteral("子进程");
    }
}

void badge(QLabel *label, const QString &text, const QString &tone = {}) {
    label->setText(text);
    if (label->property("tone").toString() == tone) return;
    label->setProperty("tone", tone);
    label->style()->unpolish(label);
    label->style()->polish(label);
}

QString clean(QString text, const QString &key) {
    if (!key.isEmpty()) text.replace(key, QStringLiteral("[推流码已隐藏]"));
    return text;
}
}

MainWindow::MainWindow(bool crashed, QWidget *parent)
    : QMainWindow(parent), previousCrash(crashed) {
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint | Qt::WindowSystemMenuHint |
                   Qt::WindowMinMaxButtonsHint | Qt::WindowCloseButtonHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setMinimumSize(740, 550);
    resize(1024, 680);
    setWindowTitle(QStringLiteral("Y Live"));
    cfg.load();
    logMgr = new LogManager(AppPaths::data() + "/logs", this);
    procMgr = new ProcessManager(this);
    network = new QNetworkAccessManager(this);
    apiTimer = new QTimer(this);
    apiTimer->setInterval(1800);
    connect(apiTimer, &QTimer::timeout, this, &MainWindow::pollMediaApi);
    connect(logMgr, &LogManager::logEmitted, this, &MainWindow::appendLog);
    connect(procMgr, &ProcessManager::output, this, [this](ProcessManager::Kind kind, const QString &line) {
        logMgr->log(QStringLiteral("[%1] %2").arg(processName(kind), clean(line, cfg.streamKey)));
    });
    connect(procMgr, &ProcessManager::started, this, [this](ProcessManager::Kind kind) {
        if (kind == ProcessManager::Engine && engineRunning) apiTimer->start();
    });
    connect(procMgr, &ProcessManager::error, this, &MainWindow::processCrashed);
    connect(procMgr, &ProcessManager::stopped, this, [this](ProcessManager::Kind kind, int code) {
        if (kind == ProcessManager::Engine) {
            engineRunning = obsConnected = false;
            apiTimer->stop();
            stopTranscode();
        } else if (kind == ProcessManager::Transcoder) {
            transcoding = false;
        } else if (kind == ProcessManager::Tunnel) {
            frpStartButton->setEnabled(true);
            frpStopButton->setEnabled(false);
        }
        updateStatus();
        logMgr->log(QStringLiteral("[%1] 进程结束，状态码 %2").arg(processName(kind)).arg(code));
    });
    setupUI();
    applyConfiguration();
    applyTheme(cfg.darkTheme);
    updateStatus();
    updateUrls();
    checkDependencies();
    logMgr->log(QStringLiteral("Y Live 已启动。"));
}

MainWindow::~MainWindow() { stopArrival(); logMgr->flush(); }

void MainWindow::closeEvent(QCloseEvent *event) {
    cfg.save();
    stopTranscode();
    stopRtmp();
    stopFrp();
    logMgr->flush();
    event->accept();
}

void MainWindow::applyConfiguration() {
    streamNameEdit->setText(cfg.streamName);
    rtmpPortEdit->setValue(cfg.rtmpPort);
    hlsPortEdit->setValue(cfg.hlsPort);
    apiPortEdit->setValue(cfg.apiPort);
    webRtcPortEdit->setValue(cfg.webRtcPort);
    icePortEdit->setValue(cfg.icePort);
    bitrateEdit->setValue(cfg.videoBitrate);
    presetCombo->setCurrentText(cfg.encoderPreset);
    frpPathEdit->setText(cfg.frpConfigPath);
    const QSignalBlocker textBlocker(captionTextEdit), fontBlocker(fontSizeEdit),
        shadowBlocker(shadowBox), motionBlocker(motionBox);
    captionTextEdit->setPlainText(cfg.subtitleText);
    fontSizeEdit->setValue(cfg.fontSize);
    shadowBox->setChecked(cfg.shadowEnabled);
    motionBox->setChecked(cfg.animations);
    if (!cfg.animations) stopArrival();
    updateThemeSelection();
    refreshSubtitlePreview();
}

void MainWindow::updateStatus() {
    badge(serverStatus, engineRunning ? QStringLiteral("服务已启动") : QStringLiteral("服务未启动"), engineRunning ? "ok" : "");
    const QString obs = transcoding ? QStringLiteral("字幕转码中") : obsConnected ? QStringLiteral("OBS 推流中") : QStringLiteral("等待 OBS");
    badge(obsStatus, obs, obsConnected ? "ok" : "");
    footerStatus->setText(engineRunning ? QStringLiteral("●  直播服务运行中") : QStringLiteral("○  直播服务待命"));
    startButton->setText(engineRunning ? QStringLiteral("停止直播服务") : QStringLiteral("启动直播服务"));
    startButton->setEnabled(engineRunning || !procMgr->active(ProcessManager::Engine));
    transcodeButton->setText(transcoding ? QStringLiteral("停止字幕转码") : QStringLiteral("启动字幕转码"));
    transcodeButton->setEnabled(transcoding || (obsConnected && !procMgr->active(ProcessManager::Transcoder)));
}

void MainWindow::refreshSubtitlePreview() {
    if (!previewText) return;
    previewText->setText(cfg.subtitleText.isEmpty() ? QStringLiteral("直播字幕预览") : cfg.subtitleText);
    previewText->setStyleSheet(QStringLiteral("color:%1; font-size:%2px; font-weight:700;")
        .arg(QColor(cfg.fontColor).name()).arg(qBound(12, cfg.fontSize, 56)));
    if (cfg.shadowEnabled && !previewText->graphicsEffect()) {
        auto *effect = new QGraphicsDropShadowEffect(previewText);
        effect->setBlurRadius(7);
        effect->setOffset(1, 2);
        effect->setColor(QColor(0, 0, 0, 192));
        previewText->setGraphicsEffect(effect);
    } else if (!cfg.shadowEnabled && previewText->graphicsEffect()) {
        previewText->setGraphicsEffect(nullptr);
    }
    fontName->setText(cfg.fontPath.isEmpty() ? QStringLiteral("尚未选择字体") : QFileInfo(cfg.fontPath).fileName());
}

void MainWindow::appendLog(const QString &timestamp, const QString &message) {
    if (logArea) logArea->appendPlainText(QStringLiteral("[%1]  %2").arg(timestamp, clean(message, cfg.streamKey)));
}

void MainWindow::checkDependencies() {
    const bool media = !AppPaths::executable("mediamtx", "libs/mediamtx").isEmpty();
    const bool ffmpeg = !AppPaths::executable("ffmpeg", "libs/ffmpeg").isEmpty();
    const bool frp = !AppPaths::executable("frpc", "libs/frp").isEmpty();
    badge(engineHealth, media ? QStringLiteral("就绪") : QStringLiteral("未安装"), media ? "ok" : "warn");
    badge(encoderHealth, ffmpeg ? QStringLiteral("就绪") : QStringLiteral("未安装"), ffmpeg ? "ok" : "warn");
    badge(tunnelHealth, frp ? QStringLiteral("就绪") : QStringLiteral("可选"), frp ? "ok" : "");
    logMgr->log(QStringLiteral("组件检查：MediaMTX %1，FFmpeg %2，FRP %3。").arg(
        media ? QStringLiteral("就绪") : QStringLiteral("未找到"), ffmpeg ? QStringLiteral("就绪") : QStringLiteral("未找到"),
        frp ? QStringLiteral("就绪") : QStringLiteral("未找到")));
}

bool MainWindow::writeMediaConfig() {
    QDir().mkpath(AppPaths::data() + "/runtime");
    QSaveFile file(AppPaths::data() + "/runtime/mediamtx.yml");
    const auto data = mediaMtxConfig(cfg);
    if (file.open(QIODevice::WriteOnly) && file.write(data) == data.size() && file.commit()) return true;
    logMgr->log(file.errorString());
    return false;
}

void MainWindow::startRtmp() {
    if (procMgr->active(ProcessManager::Engine)) return;
    const QString error = cfg.validate();
    if (!error.isEmpty()) { QMessageBox::warning(this, QStringLiteral("请检查直播设置"), error); return; }
    const QString exe = AppPaths::executable("mediamtx", "libs/mediamtx");
    if (exe.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("找不到 MediaMTX"), QStringLiteral("请将 MediaMTX 放入 libs/mediamtx，或添加到系统 PATH。"));
        return;
    }
    if (!writeMediaConfig()) {
        QMessageBox::warning(this, QStringLiteral("无法启动服务"), QStringLiteral("无法保存 MediaMTX 配置。详见运行日志。"));
        return;
    }
    engineRunning = true;
    obsConnected = false;
    if (!procMgr->start(ProcessManager::Engine, exe, {AppPaths::data() + "/runtime/mediamtx.yml"}, QFileInfo(exe).absolutePath()))
        engineRunning = false;
    updateStatus();
}

void MainWindow::stopRtmp() {
    engineRunning = obsConnected = false;
    apiTimer->stop();
    stopTranscode();
    procMgr->stop(ProcessManager::Engine);
    updateStatus();
}

void MainWindow::pollMediaApi() {
    if (!engineRunning || !network->findChildren<QNetworkReply *>().isEmpty()) return;
    const QUrl url(QString("http://127.0.0.1:%1/v3/paths/list").arg(cfg.apiPort));
    QNetworkRequest request(url);
    request.setTransferTimeout(2500);
    auto *reply = network->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (!engineRunning || reply->error() != QNetworkReply::NoError) return;
        const auto payload = QJsonDocument::fromJson(reply->readAll());
        bool active = false;
        for (const auto &item : payload.object().value("items").toArray()) {
            const auto path = item.toObject();
            if (path.value("name").toString() == cfg.sourcePath()) { active = path.value("ready").toBool(); break; }
        }
        if (active == obsConnected) return;
        obsConnected = active;
        updateStatus();
        logMgr->log(active ? QStringLiteral("OBS 已开始推流。") : QStringLiteral("OBS 已停止推流。"));
    });
}

void MainWindow::getStreamKey() {
    if (procMgr->active(ProcessManager::Engine)) {
        QMessageBox::information(this, QStringLiteral("服务正在运行"), QStringLiteral("请先停止直播服务，再生成新推流码。"));
        return;
    }
    if (QMessageBox::question(this, QStringLiteral("更换推流码"), QStringLiteral("新推流码会使旧码失效。需要在 OBS 中更新推流码。继续吗？")) != QMessageBox::Yes)
        return;
    cfg.streamKey = QUuid::createUuid().toString(QUuid::Id128);
    cfg.save();
    updateUrls();
    showNotice(QStringLiteral("已生成新推流码，请更新 OBS"));
}

void MainWindow::startTranscode() {
    if (!engineRunning || !obsConnected || procMgr->active(ProcessManager::Transcoder)) return;
    const QString ffmpeg = AppPaths::executable("ffmpeg", "libs/ffmpeg");
    if (ffmpeg.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("找不到 FFmpeg"), QStringLiteral("请将 FFmpeg 放入 libs/ffmpeg，或添加到系统 PATH。"));
        return;
    }
    if (!QFileInfo(cfg.fontPath).isFile()) {
        QMessageBox::warning(this, QStringLiteral("请选择字体"), QStringLiteral("字幕转码需要有效的字体文件。"));
        navigate(Captions);
        return;
    }
    const QString runtime = AppPaths::data() + "/runtime";
    const QString input = QString("http://127.0.0.1:%1/%2/index.m3u8").arg(cfg.hlsPort).arg(cfg.sourcePath());
    const QString output = QString("rtmp://127.0.0.1:%1/%2").arg(cfg.rtmpPort).arg(cfg.outputPath());
    QSaveFile textFile(runtime + "/subtitle.txt");
    const QByteArray text = cfg.subtitleText.toUtf8();
    if (!textFile.open(QIODevice::WriteOnly) || textFile.write(text) != text.size() || !textFile.commit()) {
        logMgr->log(textFile.errorString());
        QMessageBox::warning(this, QStringLiteral("无法启动字幕转码"), QStringLiteral("无法保存字幕文件。详见运行日志。"));
        return;
    }
    // Use a fixed relative name; FFmpeg's two filter escaping layers then never see host paths.
    const QString font = runtime + "/subtitle-font";
    if (QFile::exists(font) && !QFile::remove(font)) {
        QMessageBox::warning(this, QStringLiteral("无法替换字幕字体"), font);
        return;
    }
    if (!QFile::copy(cfg.fontPath, font)) {
        QMessageBox::warning(this, QStringLiteral("无法复制字幕字体"), cfg.fontPath);
        return;
    }
    const QString filter = QString("drawtext=textfile=subtitle.txt:fontfile=%1:expansion=none:x=20:y=h-th-36:fontcolor=%2:fontsize=%3%4")
        .arg(QFileInfo(font).fileName(), QColor(cfg.fontColor).name()).arg(cfg.fontSize)
        .arg(cfg.shadowEnabled ? QStringLiteral(":shadowcolor=black@0.75:shadowx=2:shadowy=2") : QString());
    const QStringList arguments{"-hide_banner", "-loglevel", "warning", "-i", input, "-vf", filter,
        "-c:v", "libx264", "-preset", cfg.encoderPreset, "-b:v", QString::number(cfg.videoBitrate) + "k",
        "-c:a", "aac", "-b:a", "128k", "-f", "flv", output};
    transcoding = true;
    if (!procMgr->start(ProcessManager::Transcoder, ffmpeg, arguments, runtime)) transcoding = false;
    updateStatus();
}

void MainWindow::stopTranscode() {
    procMgr->stop(ProcessManager::Transcoder);
    transcoding = false;
    updateStatus();
}

void MainWindow::startFrp() {
    const QFileInfo config(cfg.frpConfigPath);
    if (!config.isFile()) {
        QMessageBox::warning(this, QStringLiteral("请选择 FRP 配置"), QStringLiteral("先选择有效的 frpc.toml。"));
        return;
    }
    const QString exe = AppPaths::executable("frpc", "libs/frp");
    if (exe.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("找不到 FRP"), QStringLiteral("请将 frpc 放入 libs/frp，或添加到系统 PATH。"));
        return;
    }
    frpStartButton->setEnabled(false);
    frpStopButton->setEnabled(true);
    if (!procMgr->start(ProcessManager::Tunnel, exe, {"-c", config.absoluteFilePath()}, config.absolutePath())) {
        frpStartButton->setEnabled(true);
        frpStopButton->setEnabled(false);
    }
}

void MainWindow::stopFrp() { procMgr->stop(ProcessManager::Tunnel); }

void MainWindow::browseFrpConfig() {
    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("选择 FRP 配置"), QDir::homePath(), "TOML (*.toml)");
    if (path.isEmpty()) return;
    cfg.frpConfigPath = path;
    frpPathEdit->setText(path);
    cfg.save();
}

void MainWindow::browseFont() {
    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("选择字幕字体"), QDir::homePath(), QStringLiteral("字体 (*.ttf *.otf *.ttc)"));
    if (path.isEmpty()) return;
    cfg.fontPath = path;
    cfg.save();
    refreshSubtitlePreview();
}

void MainWindow::copyToClipboard(const QString &value, const QString &name) {
    QApplication::clipboard()->setText(value);
    showNotice(QStringLiteral("已复制%1").arg(name));
}

QString MainWindow::pushUrl() const {
    return QString("rtmp://%1:%2/%3").arg(localAddress()).arg(cfg.rtmpPort).arg(cfg.streamName);
}

QString MainWindow::playbackUrl(bool webRtc, bool withCaptions) const {
    return QString("http://%1:%2/%3%4").arg(localAddress()).arg(webRtc ? cfg.webRtcPort : cfg.hlsPort)
        .arg(withCaptions ? cfg.outputPath() : cfg.sourcePath(), webRtc ? QString() : QString("/index.m3u8"));
}

void MainWindow::updateUrls() {
    pushAddress->setText(pushUrl());
    playbackPushAddress->setText(pushAddress->text());
    streamKeyField->setText(cfg.streamKey);
    const bool withCaptions = playbackSource->currentIndex() == 1;
    hlsAddress->setText(playbackUrl(false, withCaptions));
    webRtcAddress->setText(playbackUrl(true, withCaptions));
    for (auto *field : {pushAddress, playbackPushAddress, hlsAddress, webRtcAddress}) field->setCursorPosition(0);
}

QString MainWindow::configJson() const {
    const QJsonObject config{{"schemaVersion", 1}, {"rtmpPort", cfg.rtmpPort}, {"hlsPort", cfg.hlsPort},
        {"apiPort", cfg.apiPort}, {"webRtcPort", cfg.webRtcPort}, {"icePort", cfg.icePort},
        {"streamName", cfg.streamName}, {"streamKey", cfg.streamKey}, {"subtitleText", cfg.subtitleText},
        {"fontPath", cfg.fontPath}, {"fontSize", cfg.fontSize}, {"fontColor", cfg.fontColor},
        {"shadowEnabled", cfg.shadowEnabled}, {"videoBitrate", cfg.videoBitrate},
        {"encoderPreset", cfg.encoderPreset}, {"darkTheme", cfg.darkTheme}, {"animations", cfg.animations},
        {"frpConfigPath", cfg.frpConfigPath}};
    return QString::fromUtf8(QJsonDocument(config).toJson(QJsonDocument::Indented));
}

bool MainWindow::exportConfig(const QString &path) const {
    QSaveFile file(path);
    const auto json = configJson().toUtf8();
    return file.open(QIODevice::WriteOnly) && file.write(json) == json.size() && file.commit();
}

bool MainWindow::readConfigJson(const QByteArray &bytes, Config *candidate, QString *error) const {
    const auto json = QJsonDocument::fromJson(bytes);
    if (!json.isObject()) { *error = QStringLiteral("文件不是有效的 JSON 配置。"); return false; }
    const auto object = json.object();
    if (object.value("schemaVersion").toInt() != 1) { *error = QStringLiteral("配置版本不受支持。"); return false; }
    Config c;
    c.rtmpPort = object.value("rtmpPort").toInt(c.rtmpPort);
    c.hlsPort = object.value("hlsPort").toInt(c.hlsPort);
    c.apiPort = object.value("apiPort").toInt(c.apiPort);
    c.webRtcPort = object.value("webRtcPort").toInt(c.webRtcPort);
    c.icePort = object.value("icePort").toInt(c.icePort);
    c.streamName = object.value("streamName").toString(c.streamName);
    c.streamKey = object.value("streamKey").toString();
    c.subtitleText = object.value("subtitleText").toString(c.subtitleText);
    c.fontPath = object.value("fontPath").toString();
    if (!QFileInfo(c.fontPath).isFile()) c.fontPath = AppPaths::asset("fonts/SourceHanSansCN-Bold.otf");
    c.fontSize = object.value("fontSize").toInt(c.fontSize);
    c.fontColor = object.value("fontColor").toString(c.fontColor);
    c.shadowEnabled = object.value("shadowEnabled").toBool(c.shadowEnabled);
    c.videoBitrate = object.value("videoBitrate").toInt(c.videoBitrate);
    c.encoderPreset = object.value("encoderPreset").toString(c.encoderPreset);
    c.darkTheme = object.value("darkTheme").toBool(c.darkTheme);
    c.animations = object.value("animations").toBool(c.animations);
    c.frpConfigPath = object.value("frpConfigPath").toString();
    *error = c.validate();
    if (!error->isEmpty()) return false;
    *candidate = c;
    return true;
}

bool MainWindow::importConfig(const QString &path) {
    if (procMgr->active(ProcessManager::Engine) || procMgr->active(ProcessManager::Tunnel)) {
        QMessageBox::warning(this, QStringLiteral("服务正在运行"), QStringLiteral("请先停止直播服务和 FRP，再导入配置。"));
        return false;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) { QMessageBox::warning(this, QStringLiteral("导入失败"), file.errorString()); return false; }
    if (file.size() > 1024 * 1024) { QMessageBox::warning(this, QStringLiteral("导入失败"), QStringLiteral("配置文件过大。")); return false; }
    Config draft;
    QString error;
    if (!readConfigJson(file.readAll(), &draft, &error)) { QMessageBox::warning(this, QStringLiteral("导入失败"), error); return false; }
    cfg = draft;
    cfg.save();
    logMgr->log(QStringLiteral("已导入配置文件。"));
    return true;
}

void MainWindow::processCrashed(ProcessManager::Kind kind, const QString &details) {
    const QString name = processName(kind);
    logMgr->log(QStringLiteral("%1 异常：%2").arg(name, clean(details, cfg.streamKey)));
    if (showingCrashNotice) return;
    showingCrashNotice = true;
    QTimer::singleShot(0, this, [this, name] {
        QMessageBox notice(QMessageBox::Critical, QStringLiteral("%1 崩溃了").arg(name),
            QStringLiteral("%1 崩溃了。请尝试将日志文件发送给技术人员查看。").arg(name), QMessageBox::NoButton, this);
        auto *open = notice.addButton(QStringLiteral("打开日志目录"), QMessageBox::ActionRole);
        notice.addButton(QStringLiteral("忽略"), QMessageBox::RejectRole);
        notice.exec();
        showingCrashNotice = false;
        if (notice.clickedButton() == open) QDesktopServices::openUrl(QUrl::fromLocalFile(logMgr->logDirectory()));
    });
}
