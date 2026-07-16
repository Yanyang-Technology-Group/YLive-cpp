#include "logmanager.h"
#include <QDir>
#include <QDateTime>

LogManager::LogManager(const QString &logDir, QObject *parent)
    : QObject(parent)
{
    QDir().mkpath(logDir);
    QString ts = QDateTime::currentDateTime().toString("yyyy-MM-dd_HH-mm-ss");
    QString path = logDir + "/ylive_" + ts + ".log";
    logFile.setFileName(path);
    if (logFile.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        logStream.setDevice(&logFile);
    }
}

LogManager::~LogManager() {
    if (logFile.isOpen()) logFile.close();
}

void LogManager::log(const QString &msg) {
    QString ts = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
    if (logStream.device()) {
        logStream << "[" << ts << "] " << msg << "\n";
        logStream.flush();
    }
    emit logEmitted(ts, msg);
}
