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

QString Config::validate() const {
    QSet<int> ports;
    for (int port : {rtmpPort, hlsPort, apiPort, webRtcPort, icePort}) {
        if (port < 1024 || port > 65535) return QStringLiteral("端口须为 1024–65535。");
        if (ports.contains(port)) return QStringLiteral("各项服务请使用不同的端口。");
        ports.insert(port);
    }
    if (!QRegularExpression("^[A-Za-z0-9_-]{1,48}$").match(streamName).hasMatch())
        return QStringLiteral("直播名称须为 1–48 位英文字母、数字、下划线或短横线。");
    if (!QRegularExpression("^[a-f0-9]{32}$").match(streamKey).hasMatch())
        return QStringLiteral("推流码无效，请重新生成。");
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
    streamName = s.value("stream/name", streamName).toString();
    streamKey = s.value("stream/key").toString();
    if (!QRegularExpression("^[a-f0-9]{32}$").match(streamKey).hasMatch())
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
    s.setValue("frp/config", frpConfigPath);
}
QString AppPaths::data() {
    const auto path = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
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
QByteArray mediaMtxConfig(const Config &c) {
    return QString(
        "logLevel: info\nlogDestinations: [stdout]\n"
        "api: true\napiAddress: 127.0.0.1:%1\n"
        "rtsp: false\nrtmp: true\nrtmpAddress: :%2\n"
        "hls: true\nhlsAddress: :%3\nhlsVariant: mpegts\nhlsAlwaysRemux: true\n"
        "webrtc: true\nwebrtcAddress: :%4\nwebrtcLocalUDPAddress: :%5\n"
        "srt: false\n"
        "authInternalUsers:\n"
        "  - user: any\n    permissions:\n      - action: publish\n        path: '%6'\n"
        "      - action: read\n        path: '%6'\n      - action: read\n        path: '%7'\n"
        "  - user: any\n    ips: ['127.0.0.1', '::1']\n    permissions:\n"
        "      - action: api\n      - action: publish\n        path: '%7'\n"
        "paths:\n  '%6':\n    source: publisher\n    overridePublisher: false\n"
        "  '%7':\n    source: publisher\n    overridePublisher: false\n")
        .arg(c.apiPort).arg(c.rtmpPort).arg(c.hlsPort).arg(c.webRtcPort).arg(c.icePort)
        .arg(c.sourcePath(), c.outputPath()).toUtf8();
}
