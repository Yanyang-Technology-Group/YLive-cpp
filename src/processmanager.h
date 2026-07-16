#pragma once
#include <QObject>
#include <QProcess>
#include <QStringList>

class ProcessManager : public QObject {
    Q_OBJECT
public:
    explicit ProcessManager(QObject *parent = nullptr);
    ~ProcessManager();

    void startLivego(int rtmpPort, int hlsPort, int flvPort, int apiPort,
                     const QString &livegoDir, const QString &streamName,
                     const QString &configFile);
    void stopLivego();

    bool startFFmpeg(const QString &exe, const QStringList &args, const QString &workDir);
    void stopFFmpeg();

    void startFrpc(const QString &configPath, const QString &workDir);
    void stopFrpc();

    bool isLivegoRunning() const;
    bool isFFmpegRunning() const;
    bool isFrpcRunning() const;

    void killProcess(const QString &name);

signals:
    void livegoOutput(const QString &line);
    void ffmpegOutput(const QString &line);
    void livegoStopped();
    void ffmpegStopped();
    void frpcStopped();
    void livegoError(const QString &msg);
    void ffmpegError(const QString &msg);
    void frpcError(const QString &msg);
    void frpcOutput(const QString &line);

private slots:
    void onLivegoReadyRead();
    void onFFmpegReadyRead();
    void onFrpcReadyRead();

private:
    QProcess *livegoProcess = nullptr;
    QProcess *ffmpegProcess = nullptr;
    QProcess *frpcProcess = nullptr;
};
