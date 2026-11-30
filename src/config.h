#pragma once
#include <QString>

struct Config {
    int rtmpPort = 1935, hlsPort = 8888, apiPort = 9997, webRtcPort = 8889, icePort = 8189;
    QString streamName = "live", streamKey;
    QString subtitleText = QStringLiteral("每一刻，都值得被看见");
    QString fontPath, fontColor = "#ffffff", frpConfigPath;
    int fontSize = 32, videoBitrate = 4500;
    QString encoderPreset = "veryfast";
    bool shadowEnabled = true, darkTheme = false, animations = true;
    bool useBuiltInPlayer = true, advanced = false;
    QString sourcePath() const { return streamName + '/' + streamKey; }
    QString outputPath() const { return sourcePath() + "-sub"; }
    QString validate() const;
    void load();
    void save() const;
};
namespace AppPaths {
QString data();
QString asset(const QString &relative);
QString executable(const QString &name, const QString &bundleDirectory);
}
QByteArray mediaMtxConfig(const Config &config);
