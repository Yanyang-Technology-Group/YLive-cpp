#include "logmanager.h"
#include <QDateTime>
#include <QDir>
#include <QFileInfoList>
#include <QTextStream>
LogManager::LogManager(const QString &directory, QObject *parent)
    : QObject(parent), directory_(directory) {
    QDir dir(directory_); dir.mkpath(".");
    QFileInfoList old = dir.entryInfoList({"ylive-*.log"}, QDir::Files, QDir::Time);
    for (int i = 13; i < old.size(); ++i) QFile::remove(old[i].absoluteFilePath());
    file_.setFileName(dir.filePath("ylive-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss-zzz") + ".log"));
    if (file_.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        stream_.setDevice(&file_);
        log(QStringLiteral("──────────────── Y Live 启动 ────────────────"));
    }
}
LogManager::~LogManager() { flush(); file_.close(); }
void LogManager::log(const QString &message) {
    const auto time = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss.zzz");
    if (stream_.device()) { stream_ << '[' << time << "] " << message << '\n'; flush(); }
    emit logEmitted(time, message);
}
void LogManager::flush() { if (stream_.device()) { stream_.flush(); file_.flush(); } }
