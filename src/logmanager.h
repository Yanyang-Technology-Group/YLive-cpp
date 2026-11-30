#pragma once
#include <QFile>
#include <QObject>
#include <QTextStream>
class LogManager final : public QObject {
    Q_OBJECT
public:
    explicit LogManager(const QString &logDir, QObject *parent = nullptr);
    ~LogManager() override;
    QString logDirectory() const { return directory_; }
    QString currentLogFile() const { return file_.fileName(); }
    void log(const QString &message);
    void flush();
signals:
    void logEmitted(const QString &timestamp, const QString &message);
private:
    QString directory_; QFile file_; QTextStream stream_;
};
