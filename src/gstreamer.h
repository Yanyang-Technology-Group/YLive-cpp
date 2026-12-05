#pragma once

#include <QProcessEnvironment>
#include <QStringList>

struct Config;

namespace GStreamer {
QString executable(const QString &name = QStringLiteral("gst-launch-1.0"));
QProcessEnvironment environment();
bool renderSubtitle(const Config &config, const QString &output);
QStringList subtitlePipeline(const Config &config);
QStringList rtcPipeline(const Config &config, quint16 port, bool captions);
}
