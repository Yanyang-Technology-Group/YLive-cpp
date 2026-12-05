#include "config.h"
#include <QCoreApplication>
#include <QColor>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSettings>
#include <QSet>
#include <QStandardPaths>
#include <QUuid>

bool Config::isValidStreamKey(const QString &key) {
    static const QRegularExpression pattern("\\A[A-Za-z0-9_-]{6,64}\\z");
    return pattern.match(key).hasMatch();
}

QString Config::validate() const {
    QSet<int> activePorts;
    const std::pair<int, bool> ports[]{{rtmpPort, rtmpEnabled}, {hlsPort, hlsEnabled}, {apiPort, apiEnabled},
        {webRtcPort, webRtcEnabled}, {icePort, webRtcEnabled}};
    for (const auto &[port, enabled] : ports) {
        if (port < 1024 || port > 65535) return QStringLiteral("端口须为 1024–65535。");
        if (!enabled) continue;
        if (activePorts.contains(port)) return QStringLiteral("已启用的服务请使用不同的端口。");
        activePorts.insert(port);
    }
    if (!QRegularExpression("^[A-Za-z0-9_-]{1,48}$").match(streamName).hasMatch())
        return QStringLiteral("直播名称须为 1–48 位英文字母、数字、下划线或短横线。");
    if (!isValidStreamKey(streamKey))
        return QStringLiteral("推流码须为 6–64 位英文字母、数字、下划线或短横线。");
    if (fontSize < 12 || fontSize > 96 || !QColor(fontColor).isValid())
        return QStringLiteral("字幕字号或颜色无效。");
    if (subtitleText.size() > 4096)
        return QStringLiteral("字幕文字不能超过 4096 个字符。");
    if (videoBitrate < 500 || videoBitrate > 50000 ||
        !QStringList{"ultrafast", "veryfast", "fast", "medium"}.contains(encoderPreset))
        return QStringLiteral("编码参数无效。");
    return {};
}

void Config::load() {
    QSettings s;
    rtmpPort = s.value("ports/rtmp", rtmpPort).toInt();
    hlsPort = s.value("ports/hls", hlsPort).toInt();
    apiPort = s.value("ports/api", apiPort).toInt();
    webRtcPort = s.value("ports/webrtc", webRtcPort).toInt();
    icePort = s.value("ports/ice", icePort).toInt();
    rtmpEnabled = s.value("protocols/rtmp", true).toBool();
    hlsEnabled = s.value("protocols/hls", true).toBool();
    webRtcEnabled = s.value("protocols/webrtc", true).toBool();
    apiEnabled = s.value("protocols/api", true).toBool();
    streamName = s.value("stream/name", streamName).toString();
    streamKey = s.value("stream/key").toString();
    if (!isValidStreamKey(streamKey))
        streamKey = QUuid::createUuid().toString(QUuid::Id128);
    subtitleText = s.value("subtitle/text", subtitleText).toString();
    fontPath = s.value("subtitle/font", AppPaths::asset("fonts/SourceHanSansCN-Bold.otf")).toString();
    if (!QFileInfo::exists(fontPath))
        fontPath = AppPaths::asset("fonts/SourceHanSansCN-Bold.otf");
    fontSize = qBound(12, s.value("subtitle/size", fontSize).toInt(), 96);
    fontColor = s.value("subtitle/color", fontColor).toString();
    shadowEnabled = s.value("subtitle/shadow", true).toBool();
    videoBitrate = s.value("encoding/bitrate", videoBitrate).toInt();
    encoderPreset = s.value("encoding/preset", encoderPreset).toString();
    darkTheme = s.value("appearance/dark", false).toBool();
    animations = s.value("appearance/animations", true).toBool();
    frpConfigPath = s.value("frp/config").toString();
}
void Config::save() const {
    QSettings s;
    s.setValue("ports/rtmp", rtmpPort); s.setValue("ports/hls", hlsPort);
    s.setValue("ports/api", apiPort); s.setValue("ports/webrtc", webRtcPort);
    s.setValue("ports/ice", icePort); s.setValue("stream/name", streamName);
    s.setValue("stream/key", streamKey); s.setValue("subtitle/text", subtitleText);
    s.setValue("subtitle/font", fontPath); s.setValue("subtitle/size", fontSize);
    s.setValue("subtitle/color", fontColor); s.setValue("subtitle/shadow", shadowEnabled);
    s.setValue("encoding/bitrate", videoBitrate); s.setValue("encoding/preset", encoderPreset);
    s.setValue("appearance/dark", darkTheme); s.setValue("appearance/animations", animations);
    s.setValue("protocols/rtmp", rtmpEnabled); s.setValue("protocols/hls", hlsEnabled);
    s.setValue("protocols/webrtc", webRtcEnabled); s.setValue("protocols/api", apiEnabled);
    s.setValue("frp/config", frpConfigPath);
}
QString AppPaths::data() {
    auto path = qApp->property("yliveDataDirectory").toString();
    if (path.isEmpty()) path = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    QDir().mkpath(path);
    return path;
}
QString AppPaths::asset(const QString &relative) {
    const QDir app(QCoreApplication::applicationDirPath());
    const QStringList roots{app.absolutePath(), app.filePath(".."), app.filePath("../Resources"),
                            app.filePath("../share/ylive")};
    for (const auto &root : roots) {
        const auto path = QDir(root).absoluteFilePath(relative);
        if (QFileInfo::exists(path)) return path;
    }
    return app.filePath(relative);
}
QString AppPaths::executable(const QString &name, const QString &bundleDirectory) {
#ifdef Q_OS_WIN
    const auto filename = name + ".exe";
#else
    const auto filename = name;
#endif
    const auto bundled = asset(bundleDirectory + '/' + filename);
    if (QFileInfo(bundled).isExecutable()) return QFileInfo(bundled).absoluteFilePath();
    const QString configured = QStandardPaths::findExecutable(filename);
    if (!configured.isEmpty()) return configured;
#ifdef Q_OS_MACOS
    // Finder launches .apps with a smaller PATH than an interactive shell.
    return QStandardPaths::findExecutable(filename, {"/opt/homebrew/bin", "/usr/local/bin"});
#else
    return {};
#endif
}
QByteArray mediaServerConfig(const Config &c, const QString &webRoot, const QString &apiSecret) {
    return QString(
        "[ylive]\napp=%1\nkey=%2\napiPort=%3\nwebRtcPort=%4\n"
        "[api]\nsecret=%5\napiDebug=0\n"
        "[general]\nlisten_ip=::\nenableVhost=0\n"
        "[rtmp]\nport=%6\nsslport=0\n"
        "[http]\nport=%7\nsslport=0\nrootPath=%8\ndirMenu=0\nallow_ip_range=\n"
        "[rtc]\nport=%9\ntcpPort=0\nsignalingPort=0\nsignalingSslPort=0\nicePort=0\niceTcpPort=0\nenableTurn=0\n"
        "[rtsp]\nport=0\nsslport=0\n[srt]\nport=0\n[shell]\nport=0\n[rtp_proxy]\nport=0\n"
        "[protocol]\nenable_hls=%10\nhls_save_path=%8\nenable_hls_fmp4=0\nhls_demand=0\n"
        "enable_rtsp=%11\nenable_rtmp=1\nenable_ts=0\nenable_fmp4=0\nenable_mp4=0\n")
        .arg(c.streamName, c.streamKey).arg(c.apiEnabled ? c.apiPort : 0)
        .arg(c.webRtcEnabled ? c.webRtcPort : 0).arg(apiSecret)
        .arg(c.rtmpEnabled ? c.rtmpPort : 0).arg(c.hlsEnabled ? c.hlsPort : 0).arg(webRoot)
        .arg(c.webRtcEnabled ? c.icePort : 0).arg(int(c.hlsEnabled)).arg(int(c.webRtcEnabled)).toUtf8();
}
