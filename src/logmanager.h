#pragma once
#include <QObject>
#include <QFile>
#include <QTextStream>
#include <QDateTime>

class LogManager : public QObject {
    Q_OBJECT
public:
    explicit LogManager(const QString &logDir = "./logs", QObject *parent = nullptr);
    ~LogManager();
    void log(const QString &msg);

signals:
    void logEmitted(const QString &timestamp, const QString &msg);

private:
    QFile logFile;
    QTextStream logStream;
};
