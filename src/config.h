#pragma once
#include <QString>

struct Config {
    int rtmpPort = 1935;
    int hlsPort = 7002;
    int flvPort = 7001;
    int apiPort = 8090;
    int httpPort = 8080;
    QString streamName = "live";
    QString subtitleText = "玩家ID";
    QString fontPath;
    int fontSize = 24;
    QString fontColor = "#FFFFFF";
    bool shadowEnabled = true;
    bool useBuiltInPlayer = true;
    QString frpConfigPath;
    QString hlsDir = "./hls";
    QString livegoDir = "./libs/livego";
};
