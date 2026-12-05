#include "mainwindow.h"
#include "gstreamer.h"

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
#include <QJsonDocument>
#include <QJsonObject>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QNetworkInterface>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSaveFile>
#include <QStandardPaths>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStyle>
#include <QTimer>
#include <QUuid>
#include <QUrlQuery>
#include <QCryptographicHash>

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
    case ProcessManager::Engine: return "ZLMediaKit";
    case ProcessManager::Transcoder: return "GStreamer";
    case ProcessManager::RtcSource: return QStringLiteral("GStreamer · WebRTC");
    case ProcessManager::RtcCaptions: return QStringLiteral("GStreamer · WebRTC 字幕");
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
    setMinimumSize(880, 550);
    resize(1020, 648);
    setWindowTitle(QStringLiteral("YLive"));
    cfg.load();
    logMgr = new LogManager(AppPaths::data() + "/logs", this);
    procMgr = new ProcessManager(this);
    connect(logMgr, &LogManager::logEmitted, this, &MainWindow::appendLog);
    connect(procMgr, &ProcessManager::output, this, [this](ProcessManager::Kind kind, const QString &line) {
        if (kind == ProcessManager::Engine && line.startsWith("YLIVE_RTC_RELAY_PORT ")) {
            if (engineStarting) rtcRelayPort = line.section(' ', 1, 1).toUShort();
            return;
        }
        if (kind == ProcessManager::Engine && line == "YLIVE_READY") {
            if (engineStarting) {
                engineStarting = false;
                engineRunning = true;
                updateStatus();
            }
            return;
        }
        if (kind == ProcessManager::Engine && engineRunning &&
            (line == "YLIVE_SOURCE_ONLINE" || line == "YLIVE_SOURCE_OFFLINE")) {
            obsConnected = line == "YLIVE_SOURCE_ONLINE";
            if (obsConnected) {
                startRtcRelay(false);
            } else {
                procMgr->stop(ProcessManager::RtcSource);
                stopTranscode();
            }
            updateStatus();
            logMgr->log(obsConnected ? QStringLiteral("OBS 已开始推流。") : QStringLiteral("OBS 已停止推流。"));
            return;
        }
        if (kind == ProcessManager::Engine && engineRunning && transcoding && line == "YLIVE_CAPTIONS_ONLINE") {
            startRtcRelay(true);
            return;
        }
        logMgr->log(QStringLiteral("[%1] %2").arg(processName(kind), clean(line, cfg.streamKey)));
    });
    connect(procMgr, &ProcessManager::error, this, &MainWindow::processCrashed);
    connect(procMgr, &ProcessManager::stopped, this, [this](ProcessManager::Kind kind, int code) {
        if (kind == ProcessManager::Engine) {
            engineStarting = engineRunning = obsConnected = false;
            rtcRelayPort = 0;
            procMgr->stop(ProcessManager::RtcSource);
            stopTranscode();
        } else if (kind == ProcessManager::Transcoder) {
            transcoding = false;
            procMgr->stop(ProcessManager::RtcCaptions);
        } else if (kind == ProcessManager::Tunnel) {
            frpStartButton->setEnabled(true);
            frpStopButton->setEnabled(false);
        }
        if (kind == ProcessManager::Engine) refreshPortReservations();
        updateStatus();
        logMgr->log(QStringLiteral("[%1] 进程结束，状态码 %2").arg(processName(kind)).arg(code));
    });
    setupUI();
    applyConfiguration();
    applyTheme(cfg.darkTheme);
    updateStatus();
    updateUrls();
    checkDependencies();
    logMgr->log(QStringLiteral("YLive 已启动。"));
}

MainWindow::~MainWindow() { stopArrival(); logMgr->flush(); }

void MainWindow::closeEvent(QCloseEvent *event) {
    closing = true;
    portReservations.retain({});
    cfg.save();
    stopTranscode();
    stopRtmp();
    stopFrp();
    logMgr->flush();
    event->accept();
}

void MainWindow::applyConfiguration() {
    streamNameEdit->setText(cfg.streamName);
    for (const auto &field : portFields) {
        const QSignalBlocker blocked(field.input);
        field.input->setText(QString::number(cfg.*field.setting));
        if (field.toggle) {
            const QSignalBlocker toggleBlocker(field.toggle);
            field.toggle->setChecked(cfg.*field.enabled);
        }
    }
    refreshPortReservations();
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
    badge(serverStatus, engineRunning ? QStringLiteral("服务已启动") : engineStarting ? QStringLiteral("正在启动") : QStringLiteral("服务未启动"), engineRunning ? "ok" : "");
    const QString obs = !cfg.rtmpEnabled ? QStringLiteral("RTMP 已关闭") : transcoding ? QStringLiteral("字幕转码中") : obsConnected ? QStringLiteral("OBS 推流中") : QStringLiteral("等待 OBS");
    badge(obsStatus, obs, obsConnected ? "ok" : "");
    footerStatus->setText(engineRunning ? QStringLiteral("●  直播服务运行中") : QStringLiteral("○  直播服务待命"));
    startButton->setText((engineRunning || engineStarting) ? QStringLiteral("停止直播服务") : QStringLiteral("启动直播服务"));
    startButton->setEnabled(engineStarting || engineRunning || !procMgr->active(ProcessManager::Engine));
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
    const bool media = !AppPaths::executable("MediaServer", "libs/zlmediakit").isEmpty();
    const bool encoder = !GStreamer::executable().isEmpty();
    const bool frp = !AppPaths::executable("frpc", "libs/frp").isEmpty();
    badge(engineHealth, media ? QStringLiteral("就绪") : QStringLiteral("未安装"), media ? "ok" : "warn");
    badge(encoderHealth, encoder ? QStringLiteral("就绪") : QStringLiteral("未安装"), encoder ? "ok" : "warn");
    badge(tunnelHealth, frp ? QStringLiteral("就绪") : QStringLiteral("未安装"), frp ? "ok" : "warn");
    logMgr->log(QStringLiteral("组件检查：ZLMediaKit %1，GStreamer %2，FRP %3。").arg(
        media ? QStringLiteral("就绪") : QStringLiteral("未找到"), encoder ? QStringLiteral("就绪") : QStringLiteral("未找到"),
        frp ? QStringLiteral("就绪") : QStringLiteral("未找到")));
}

bool MainWindow::writeMediaConfig() {
    const auto runtime = AppPaths::data() + "/runtime";
    const auto webRoot = runtime + "/hls";
    if (!QDir().mkpath(webRoot)) return false;
    QSaveFile file(runtime + "/zlmediakit.ini");
    const auto data = mediaServerConfig(cfg, webRoot, QUuid::createUuid().toString(QUuid::Id128));
    if (file.open(QIODevice::WriteOnly) && file.write(data) == data.size() && file.commit()) return true;
    logMgr->log(file.errorString());
    return false;
}

void MainWindow::startRtmp() {
    if (procMgr->active(ProcessManager::Engine)) return;
    const QString error = cfg.validate();
    if (!error.isEmpty()) { QMessageBox::warning(this, QStringLiteral("请检查直播设置"), error); return; }
    if (!cfg.rtmpEnabled && !cfg.hlsEnabled && !cfg.webRtcEnabled && !cfg.apiEnabled) {
        showNotice(QStringLiteral("请在设置中启用至少一项服务"));
        return;
    }
    const QString exe = AppPaths::executable("MediaServer", "libs/zlmediakit");
    if (exe.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("找不到 ZLMediaKit"), QStringLiteral("请检查软件包中的 libs/zlmediakit 目录。"));
        return;
    }
    const QString occupied = reserveConfiguredPorts();
    if (!occupied.isEmpty()) {
        refreshPortReservations();
        QMessageBox::warning(this, QStringLiteral("直播端口不可用"), occupied);
        return;
    }
    if (!writeMediaConfig()) {
        QMessageBox::warning(this, QStringLiteral("无法启动服务"), QStringLiteral("无法保存 ZLMediaKit 配置。详见运行日志。"));
        return;
    }
    portReservations.retain({});
    obsConnected = false;
    rtcRelayPort = 0;
    const QString runtime = AppPaths::data() + "/runtime";
    engineStarting = procMgr->start(ProcessManager::Engine, exe, {"-c", runtime + "/zlmediakit.ini", "-l", "2", "-t", "2", "--log-dir", AppPaths::data() + "/logs/zlmediakit"}, runtime);
    refreshPortReservations();
    updateStatus();
}

void MainWindow::stopRtmp() {
    engineStarting = engineRunning = obsConnected = false;
    procMgr->stop(ProcessManager::RtcSource);
    stopTranscode();
    procMgr->stop(ProcessManager::Engine);
    updateStatus();
}

void MainWindow::changeStreamKey(bool generate) {
    if (procMgr->active(ProcessManager::Engine)) {
        QMessageBox::information(this, QStringLiteral("服务正在运行"), QStringLiteral("请先停止直播服务，再修改推流码。"));
        return;
    }
    QString key;
    if (generate) {
        if (QMessageBox::question(this, QStringLiteral("更换推流码"),
                QStringLiteral("新推流码会使旧码失效。需要在 OBS 中更新推流码。继续吗？")) != QMessageBox::Yes)
            return;
        key = QUuid::createUuid().toString(QUuid::Id128);
    } else {
        QInputDialog dialog(this);
        dialog.setWindowTitle(QStringLiteral("自定义推流码"));
        dialog.setLabelText(QStringLiteral("输入 6–64 位英文字母、数字、下划线或短横线。保存后请同步更新 OBS。"));
        dialog.setTextEchoMode(QLineEdit::PasswordEchoOnEdit);
        dialog.setTextValue(cfg.streamKey);
        dialog.setOkButtonText(QStringLiteral("保存推流码"));
        dialog.setCancelButtonText(QStringLiteral("取消"));
        while (dialog.exec() == QDialog::Accepted) {
            key = dialog.textValue();
            if (Config::isValidStreamKey(key)) break;
            QMessageBox::warning(&dialog, QStringLiteral("推流码无效"), dialog.labelText());
            key.clear();
        }
    }
    if (key.isEmpty() || key == cfg.streamKey) return;
    cfg.streamKey = key;
    cfg.save();
    updateUrls();
    showNotice(QStringLiteral("推流码已更新，请同步更新 OBS"));
}

void MainWindow::startTranscode() {
    if (!engineRunning || !obsConnected || procMgr->active(ProcessManager::Transcoder)) return;
    const QString gst = GStreamer::executable();
    if (gst.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("找不到 GStreamer"), QStringLiteral("请检查软件包中的 libs/gstreamer 目录。"));
        return;
    }
    if (cfg.subtitleText.trimmed().isEmpty()) {
        navigate(Captions);
        showNotice(QStringLiteral("请输入字幕内容"));
        return;
    }
    const QString runtime = AppPaths::data() + "/runtime";
    if (!GStreamer::renderSubtitle(cfg, runtime + "/subtitle.png")) {
        QMessageBox::warning(this, QStringLiteral("无法生成字幕"), QStringLiteral("请检查字幕字体和数据目录。"));
        return;
    }
    transcoding = true;
    if (!procMgr->start(ProcessManager::Transcoder, gst, GStreamer::subtitlePipeline(cfg), runtime, GStreamer::environment())) transcoding = false;
    updateStatus();
}

void MainWindow::stopTranscode() {
    procMgr->stop(ProcessManager::RtcCaptions);
    procMgr->stop(ProcessManager::Transcoder);
    transcoding = false;
    updateStatus();
}

void MainWindow::startRtcRelay(bool captions) {
    if (!rtcRelayPort) return;
    const auto gst = GStreamer::executable();
    const auto kind = captions ? ProcessManager::RtcCaptions : ProcessManager::RtcSource;
    if (gst.isEmpty() || procMgr->active(kind)) return;
    procMgr->start(kind, gst, GStreamer::rtcPipeline(cfg, rtcRelayPort, captions),
        AppPaths::data() + "/runtime", GStreamer::environment());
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
    if (value.isEmpty() || value == QStringLiteral("已关闭")) return;
    QApplication::clipboard()->setText(value);
    showNotice(QStringLiteral("已复制%1").arg(name));
}

QString MainWindow::pushUrl() const {
    if (!cfg.rtmpEnabled) return {};
    return QString("rtmp://%1:%2/%3").arg(localAddress()).arg(cfg.rtmpPort).arg(cfg.streamName);
}

QString MainWindow::playbackUrl(bool webRtc, bool withCaptions) const {
    if (!(webRtc ? cfg.webRtcEnabled : cfg.hlsEnabled)) return {};
    if (!webRtc) return QString("http://%1:%2/%3/hls.m3u8").arg(localAddress()).arg(cfg.hlsPort)
        .arg(withCaptions ? cfg.outputPath() : cfg.sourcePath());
    QUrl url(QString("http://%1:%2/player.html").arg(localAddress()).arg(cfg.webRtcPort));
    QUrlQuery stream;
    stream.addQueryItem("app", cfg.streamName);
    stream.addQueryItem("stream", cfg.streamKey + (withCaptions ? "-sub-rtc" : "-rtc"));
    url.setQuery(stream);
    return url.toString();
}

void MainWindow::updateUrls() {
    const auto display = [](const QString &url) { return url.isEmpty() ? QStringLiteral("已关闭") : url; };
    pushAddress->setText(display(pushUrl()));
    playbackPushAddress->setText(pushAddress->text());
    streamKeyField->setText(cfg.streamKey);
    const bool withCaptions = playbackSource->currentIndex() == 1;
    hlsAddress->setText(display(playbackUrl(false, withCaptions)));
    webRtcAddress->setText(display(playbackUrl(true, withCaptions)));
    for (auto *field : {pushAddress, playbackPushAddress, hlsAddress, webRtcAddress}) field->setCursorPosition(0);
}

bool MainWindow::exportConfig(const QString &path, QString *error) const {
    constexpr auto maxConfigSize = 1024 * 1024;
    QJsonObject config{{"schemaVersion", 1}, {"rtmpPort", cfg.rtmpPort}, {"hlsPort", cfg.hlsPort},
        {"apiPort", cfg.apiPort}, {"webRtcPort", cfg.webRtcPort}, {"icePort", cfg.icePort},
        {"rtmpEnabled", cfg.rtmpEnabled}, {"hlsEnabled", cfg.hlsEnabled}, {"webRtcEnabled", cfg.webRtcEnabled},
        {"apiEnabled", cfg.apiEnabled}, {"streamName", cfg.streamName}, {"streamKey", cfg.streamKey},
        {"subtitleText", cfg.subtitleText}, {"fontPath", cfg.fontPath}, {"fontSize", cfg.fontSize},
        {"fontColor", cfg.fontColor}, {"shadowEnabled", cfg.shadowEnabled}, {"videoBitrate", cfg.videoBitrate},
        {"encoderPreset", cfg.encoderPreset}, {"darkTheme", cfg.darkTheme}, {"animations", cfg.animations},
        {"frpConfigPath", cfg.frpConfigPath}};
    if (!cfg.frpConfigPath.isEmpty()) {
        QFile frp(cfg.frpConfigPath);
        if (!frp.open(QIODevice::ReadOnly)) {
            *error = QStringLiteral("无法读取 FRP 配置文件：%1").arg(frp.errorString());
            return false;
        }
        const auto content = frp.read(maxConfigSize + 1);
        if (frp.error() != QFileDevice::NoError) {
            *error = QStringLiteral("无法读取 FRP 配置文件：%1").arg(frp.errorString());
            return false;
        }
        config.insert("frpConfigBase64", QString::fromLatin1(content.toBase64()));
    }
    const auto json = QJsonDocument(config).toJson(QJsonDocument::Indented);
    if (json.size() > maxConfigSize) {
        *error = QStringLiteral("配置备份超过 1 MiB，无法导出。");
        return false;
    }
    QSaveFile file(path);
    if (file.open(QIODevice::WriteOnly) && file.write(json) == json.size() && file.commit()) return true;
    *error = file.errorString();
    return false;
}

bool MainWindow::readConfigJson(const QByteArray &bytes, Config *candidate, QByteArray *frpContent, QString *error) const {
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
    c.rtmpEnabled = object.value("rtmpEnabled").toBool(c.rtmpEnabled);
    c.hlsEnabled = object.value("hlsEnabled").toBool(c.hlsEnabled);
    c.webRtcEnabled = object.value("webRtcEnabled").toBool(c.webRtcEnabled);
    c.apiEnabled = object.value("apiEnabled").toBool(c.apiEnabled);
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
    if (object.contains("frpConfigBase64")) {
        const auto encoded = object.value("frpConfigBase64");
        const auto decoded = QByteArray::fromBase64Encoding(encoded.toString().toLatin1(), QByteArray::AbortOnBase64DecodingErrors);
        if (!encoded.isString() || !decoded) {
            *error = QStringLiteral("备份中的 FRP 配置数据无效。");
            return false;
        }
        *frpContent = decoded.decoded.isNull() ? QByteArray("") : decoded.decoded;
    }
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
    const auto json = file.read(1024 * 1024 + 1);
    if (json.size() > 1024 * 1024 || file.error() != QFileDevice::NoError) {
        QMessageBox::warning(this, QStringLiteral("导入失败"), QStringLiteral("配置文件过大或读取失败。"));
        return false;
    }
    Config draft;
    QString error;
    QByteArray frpContent;
    if (!readConfigJson(json, &draft, &frpContent, &error)) {
        QMessageBox::warning(this, QStringLiteral("导入失败"), error);
        return false;
    }
    if (!frpContent.isNull()) {
        const auto hash = QCryptographicHash::hash(frpContent, QCryptographicHash::Sha256).toHex();
        const auto directory = AppPaths::data() + "/frp/" + QString::fromLatin1(hash);
        const auto restored = directory + "/frpc.toml";
        QSaveFile frp(restored);
        if (!QDir().mkpath(directory) || !frp.open(QIODevice::WriteOnly) ||
            frp.write(frpContent) != frpContent.size() || !frp.commit()) {
            QMessageBox::warning(this, QStringLiteral("导入失败"), QStringLiteral("无法恢复 FRP 配置文件。"));
            return false;
        }
        draft.frpConfigPath = restored;
    }
    cfg = draft;
    cfg.save();
    logMgr->log(QStringLiteral("已导入配置文件。"));
    return true;
}

void MainWindow::processCrashed(ProcessManager::Kind kind, const QString &details) {
    const QString name = processName(kind);
    logMgr->log(QStringLiteral("%1 异常：%2").arg(name, clean(details, cfg.streamKey)));
    if (showingCrashNotice || QStandardPaths::isTestModeEnabled()) return;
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
