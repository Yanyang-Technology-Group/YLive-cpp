#include "gstreamer.h"
#include "config.h"

#include <QDir>
#include <QFileInfo>
#include <QFontDatabase>
#include <QImage>
#include <QPainter>
#include <QSaveFile>
#include <QSet>

namespace GStreamer {
QString executable(const QString &name) {
    return AppPaths::executable(name, "libs/gstreamer/bin");
}

QProcessEnvironment environment() {
    auto result = QProcessEnvironment::systemEnvironment();
    const QDir root(AppPaths::asset("libs/gstreamer"));
    const auto plugins = root.filePath("lib/gstreamer-1.0");
    if (!QFileInfo(plugins).isDir()) return result;
    result.remove("GST_PLUGIN_PATH");
    result.remove("GST_PLUGIN_PATH_1_0");
    result.remove("GST_PLUGIN_SYSTEM_PATH");
    result.insert("GST_PLUGIN_SYSTEM_PATH_1_0", QDir::toNativeSeparators(plugins));
    result.insert("GST_REGISTRY", AppPaths::data() + "/gstreamer-registry.bin");
#ifdef Q_OS_WIN
    // Keep the initial registry scan in the child we manage so stopping it cannot orphan a scanner.
    result.insert("GST_REGISTRY_FORK", "no");
    result.insert("PATH", QDir::toNativeSeparators(root.filePath("bin")) + ';' + result.value("PATH"));
#elif defined(Q_OS_MACOS)
    const auto scanner = root.filePath("libexec/gstreamer-1.0/gst-plugin-scanner");
    result.insert("DYLD_LIBRARY_PATH", root.filePath("lib"));
#else
    const auto scanner = root.filePath("libexec/gstreamer-1.0/gst-plugin-scanner");
    const auto shared = AppPaths::asset("lib");
    result.insert("LD_LIBRARY_PATH", root.filePath("lib") + ':' + shared);
#endif
#ifndef Q_OS_WIN
    if (QFileInfo(scanner).isFile()) result.insert("GST_PLUGIN_SCANNER", QDir::toNativeSeparators(scanner));
#endif
    return result;
}

bool renderSubtitle(const Config &config, const QString &output) {
    const int id = QFontDatabase::addApplicationFont(config.fontPath);
    const auto families = QFontDatabase::applicationFontFamilies(id);
    if (families.isEmpty()) return false;
    bool saved = false;
    {
        QFont font(families.front());
        font.setPixelSize(config.fontSize);
        const QFontMetrics metrics(font);
        constexpr int flags = Qt::AlignLeft | Qt::AlignTop | Qt::TextWrapAnywhere;
        const auto extent = metrics.boundingRect(QRect(0, 0, 720, 360), flags, config.subtitleText);
        const QSize size(qBound(1, extent.width() + 10, 730), qBound(1, extent.height() + 10, 370));
        QImage image(size, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        painter.setFont(font);
        painter.setRenderHint(QPainter::TextAntialiasing);
        const auto textArea = image.rect().adjusted(3, 3, -3, -3);
        if (config.shadowEnabled) {
            painter.setPen(QColor(0, 0, 0, 192));
            painter.drawText(textArea.translated(2, 2), flags, config.subtitleText);
        }
        painter.setPen(QColor(config.fontColor));
        painter.drawText(textArea, flags, config.subtitleText);
        painter.end();
        QSaveFile file(output);
        saved = file.open(QIODevice::WriteOnly) && image.save(&file, "PNG") && file.commit();
    }
    QFontDatabase::removeApplicationFont(id);
    return saved;
}

QStringList subtitlePipeline(const Config &config) {
    const auto rtmp = QString("location=rtmp://127.0.0.1:%1/").arg(config.rtmpPort);
    return {"-q", "rtmp2src", rtmp + config.sourcePath(), "!", "flvdemux", "name=demux",
        "flvmux", "name=mux", "streamable=true", "!", "rtmp2sink", rtmp + config.outputPath(),
        "demux.video", "!", "queue", "!", "h264parse", "!", "openh264dec", "!", "videoconvert", "!",
        "gdkpixbufoverlay", "location=subtitle.png", "offset-x=20", "offset-y=-36", "!", "videoconvert", "!",
        "x264enc", "tune=zerolatency", "speed-preset=" + config.encoderPreset,
        "bitrate=" + QString::number(config.videoBitrate), "key-int-max=60", "!", "video/x-h264,profile=constrained-baseline",
        "!", "h264parse", "!", "queue", "!", "mux.video",
        "demux.audio", "!", "queue", "!", "aacparse", "!", "mux.audio"};
}
QStringList rtcPipeline(const Config &config, quint16 port, bool captions) {
    const auto path = captions ? config.outputPath() : config.sourcePath();
    const auto input = QString("location=rtmp://127.0.0.1:%1/%2").arg(config.rtmpPort).arg(path);
    const auto output = QString("location=rtsp://127.0.0.1:%1/%2-rtc").arg(port).arg(path);
    return {"-q", "rtmp2src", input, "!", "flvdemux", "name=demux",
        "rtspclientsink", "name=relay", output, "protocols=tcp", "latency=100",
        "demux.video", "!", "queue", "!", "h264parse", "!", "relay.sink_0",
        "demux.audio", "!", "queue", "!", "aacparse", "!", "decodebin", "!",
        "audioconvert", "!", "audioresample", "!", "opusenc", "!", "relay.sink_1"};
}

}
