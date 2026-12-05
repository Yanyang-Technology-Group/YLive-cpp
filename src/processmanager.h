#pragma once
#include <QObject>
#include <QProcess>
#include <array>
class ProcessManager : public QObject {
    Q_OBJECT
public:
    enum Kind { Engine, Transcoder, RtcSource, RtcCaptions, Tunnel, Count };
    Q_ENUM(Kind)
    explicit ProcessManager(QObject *parent = nullptr);
    ~ProcessManager() override;
    bool start(Kind kind, const QString &executable, const QStringList &arguments,
               const QString &directory, const QProcessEnvironment &environment = {});
    void stop(Kind kind);
    bool active(Kind kind) const;
signals:
    void started(ProcessManager::Kind kind);
    void stopped(ProcessManager::Kind kind, int exitCode);
    void output(ProcessManager::Kind kind, const QString &line);
    void error(ProcessManager::Kind kind, const QString &message);
private:
    struct Slot { QProcess *process = nullptr; QByteArray pending; bool stopping = false; };
    std::array<Slot, Count> slots_;
    void drain(Kind kind, bool final = false);
};
