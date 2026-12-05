#pragma once
#include <QString>

struct Config {
    int rtmpPort = 1935, hlsPort = 8888, apiPort = 9997, webRtcPort = 8889, icePort = 8189;
    QString streamName = "live", streamKey;
    QString subtitleText = QStringLiteral("每一刻，都值得被看见");
    QString fontPath, fontColor = "#ffffff", frpConfigPath;
    int fontSize = 32, videoBitrate = 4500;
    QString encoderPreset = "veryfast";
    bool rtmpEnabled = true, hlsEnabled = true, webRtcEnabled = true, apiEnabled = true;
    bool shadowEnabled = true, darkTheme = false, animations = true;
    QString sourcePath() const { return streamName + '/' + streamKey; }
    QString outputPath() const { return sourcePath() + "-sub"; }
    static bool isValidStreamKey(const QString &key);
    QString validate() const;
    void load();
    void save() const;
};
namespace AppPaths {
QString data();
QString asset(const QString &relative);
QString executable(const QString &name, const QString &bundleDirectory);
}
QByteArray mediaServerConfig(const Config &config, const QString &webRoot, const QString &apiSecret);
