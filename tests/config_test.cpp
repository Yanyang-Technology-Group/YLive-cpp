#include "config.h"
#include <QCoreApplication>
#include <QDebug>

int main(int argc,char**argv) {
    QCoreApplication app(argc,argv);
    Config config;
    config.streamKey="0123456789abcdef0123456789abcdef";
    if(!config.validate().isEmpty())qFatal("A valid default config was rejected.");
    const QByteArray yaml=mediaMtxConfig(config);
    if(!yaml.contains("apiAddress: 127.0.0.1:9997"))qFatal("The management API must bind only to loopback.");
    if(!yaml.contains("path: 'live/0123456789abcdef0123456789abcdef'"))qFatal("Publisher access must be limited to the configured stream key.");
    if(!yaml.contains("overridePublisher: false"))qFatal("Existing publishers must not be overridden.");
    config.rtmpPort=config.hlsPort;
    if(config.validate().isEmpty())qFatal("Duplicate ports must be rejected.");
    config.rtmpPort=1935;config.streamKey="not-a-secret";
    if(config.validate().isEmpty())qFatal("Malformed publishing keys must be rejected.");
    config.streamKey="0123456789abcdef0123456789abcdef";config.streamName="../escape";
    if(config.validate().isEmpty())qFatal("Path traversal must be rejected.");
    config.streamName="live";config.videoBitrate=499;
    if(config.validate().isEmpty())qFatal("Unsupported encoding parameters must be rejected.");
    qInfo("Config validation and secure server configuration checks passed.");
    return 0;
}
