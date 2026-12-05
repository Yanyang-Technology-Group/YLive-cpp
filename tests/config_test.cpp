#include "config.h"
#include <QCoreApplication>
#include <QDebug>

int main(int argc,char**argv) {
    QCoreApplication app(argc,argv);
    Config config;
    config.streamKey="0123456789abcdef0123456789abcdef";
    if(!config.validate().isEmpty())qFatal("A valid default config was rejected.");
    const auto ini = mediaServerConfig(config, "/tmp/ylive", "test-secret");
    if (!ini.contains("apiPort=9997") || !ini.contains("app=live\nkey=0123456789abcdef0123456789abcdef"))
        qFatal("The listener configuration lost the API port or stream key.");
    config.rtmpPort=config.hlsPort;
    if(config.validate().isEmpty())qFatal("Duplicate ports must be rejected.");
    config.hlsEnabled = false;
    config.webRtcEnabled = false;
    if (!config.validate().isEmpty() || !mediaServerConfig(config, "/tmp/ylive", "test-secret").contains("[http]\nport=0\n"))
        qFatal("A disabled protocol retained a port or caused a conflict.");
    config.rtmpPort=1935;
    config.streamKey="OBS_Custom-2026";
    if(!config.validate().isEmpty() || !mediaServerConfig(config, "/tmp/ylive", "test-secret").contains("app=live\nkey=OBS_Custom-2026"))
        qFatal("A valid custom publishing key was rejected or changed.");
    for (const QString &key : {QString("abcde"), QString("unsafe/path"), QString("newline\n"), QString(65, QChar('x'))}) {
        config.streamKey=key;
        if(config.validate().isEmpty())qFatal("Malformed publishing keys must be rejected.");
    }
    config.streamKey="0123456789abcdef0123456789abcdef";config.streamName="../escape";
    if(config.validate().isEmpty())qFatal("Path traversal must be rejected.");
    config.streamName="live";config.videoBitrate=499;
    if(config.validate().isEmpty())qFatal("Unsupported encoding parameters must be rejected.");
    qInfo("Config validation and secure server configuration checks passed.");
    return 0;
}
