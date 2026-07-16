#include "processmanager.h"
#include <QCoreApplication>
#include <QDir>
#include <QDebug>

ProcessManager::ProcessManager(QObject *parent)
    : QObject(parent) {}

ProcessManager::~ProcessManager() {
    stopLivego();
    stopFFmpeg();
    stopFrpc();
}

void ProcessManager::startLivego(int rtmpPort, int hlsPort, int flvPort,
                                 int apiPort, const QString &livegoDir,
                                 const QString &streamName, const QString &configFile) {
    if (livegoProcess) {
        emit livegoError("livego已在运行");
        return;
    }

    QStringList candidates;
#ifdef Q_OS_WIN
    candidates << (livegoDir + "/livego_windows_amd64.exe")
               << (livegoDir + "/livego.exe")
               << (livegoDir + "/livego");
#else
    candidates << (livegoDir + "/livego")
               << (livegoDir + "/livego_windows_amd64.exe");
#endif

    QString exe;
    for (const auto &c : candidates) {
        if (QFile::exists(c)) { exe = c; break; }
    }
    if (exe.isEmpty()) {
        emit livegoError("未找到livego: " + livegoDir);
        return;
    }

    auto *process = new QProcess(this);
    livegoProcess = process;
    process->setWorkingDirectory(livegoDir);
    process->setProcessChannelMode(QProcess::MergedChannels);

    connect(process, &QProcess::readyReadStandardOutput,
            this, &ProcessManager::onLivegoReadyRead);
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError err) {
        if (livegoProcess != process) return;
        QString errMsg;
        switch (err) {
            case QProcess::FailedToStart: errMsg = "进程无法启动（权限/路径错误）"; break;
            case QProcess::Crashed: errMsg = "进程崩溃"; break;
            case QProcess::Timedout: errMsg = "超时"; break;
            default: errMsg = "未知错误 (" + QString::number(err) + ")"; break;
        }
        emit livegoError("livego启动失败: " + errMsg);
        livegoProcess = nullptr;
        process->deleteLater();
        emit livegoStopped();
    });
    connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, process](int, QProcess::ExitStatus) {
                if (livegoProcess != process) return;
                livegoProcess = nullptr;
                process->deleteLater();
                emit livegoStopped();
            });

    QStringList args;
    args << "--rtmp_addr" << QString(":%1").arg(rtmpPort)
         << "--hls_addr" << QString(":%1").arg(hlsPort)
         << "--httpflv_addr" << QString(":%1").arg(flvPort)
         << "--api_addr" << QString(":%1").arg(apiPort)
         << "--config_file" << configFile
         << "--level" << "info";

    process->start(exe, args);
}

void ProcessManager::stopLivego() {
    auto *process = livegoProcess;
    livegoProcess = nullptr;
    if (!process) return;
    process->disconnect(this);
    process->terminate();
    if (!process->waitForFinished(1500)) {
        process->kill();
        process->waitForFinished(3000);
    }
    process->deleteLater();
}

bool ProcessManager::startFFmpeg(const QString &exe, const QStringList &args, const QString &workDir) {
    if (ffmpegProcess) return false;

    auto *process = new QProcess(this);
    ffmpegProcess = process;
    process->setWorkingDirectory(workDir);
    process->setProcessChannelMode(QProcess::MergedChannels);

    connect(process, &QProcess::readyReadStandardOutput,
            this, &ProcessManager::onFFmpegReadyRead);
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError err) {
        if (ffmpegProcess != process) return;
        emit ffmpegError("ffmpeg启动失败: " + QString::number(err));
        if (err == QProcess::FailedToStart) {
            ffmpegProcess = nullptr;
            process->deleteLater();
        }
    });
    connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, process](int, QProcess::ExitStatus) {
                if (ffmpegProcess != process) return;
                ffmpegProcess = nullptr;
                process->deleteLater();
                emit ffmpegStopped();
            });

    process->start(exe, args);
    return process->waitForStarted(5000);
}

void ProcessManager::stopFFmpeg() {
    auto *process = ffmpegProcess;
    ffmpegProcess = nullptr;
    if (!process) return;
    process->disconnect(this);
    process->terminate();
    if (!process->waitForFinished(1500)) {
        process->kill();
        process->waitForFinished(3000);
    }
    process->deleteLater();
}

void ProcessManager::startFrpc(const QString &configPath, const QString &workDir) {
    if (frpcProcess) {
        emit frpcError("frpc已在运行");
        return;
    }

    QStringList candidates;
#ifdef Q_OS_WIN
    candidates << (workDir + "/frpc.exe") << "frpc.exe" << (workDir + "/frpc");
#else
    candidates << (workDir + "/frpc") << (workDir + "/frpc.exe") << "frpc";
#endif

    QString exe;
    for (const auto &c : candidates) {
        if (QFile::exists(c)) { exe = c; break; }
    }
    if (exe.isEmpty()) {
        emit frpcError("未找到frpc，请下载FRP客户端到: " + workDir);
        return;
    }

    auto *process = new QProcess(this);
    frpcProcess = process;
    process->setProcessChannelMode(QProcess::MergedChannels);

    connect(process, &QProcess::readyReadStandardOutput,
            this, &ProcessManager::onFrpcReadyRead);
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError err) {
        if (frpcProcess != process) return;
        QString errMsg;
        switch (err) {
            case QProcess::FailedToStart: errMsg = "进程无法启动"; break;
            case QProcess::Crashed: errMsg = "进程崩溃"; break;
            default: errMsg = "错误 (" + QString::number(err) + ")"; break;
        }
        emit frpcError("frpc启动失败: " + errMsg);
        frpcProcess = nullptr;
        process->deleteLater();
        emit frpcStopped();
    });
    connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, process](int, QProcess::ExitStatus) {
                if (frpcProcess != process) return;
                frpcProcess = nullptr;
                process->deleteLater();
                emit frpcStopped();
            });

    QStringList args;
    args << "-c" << configPath;
    process->start(exe, args);
}

void ProcessManager::stopFrpc() {
    auto *process = frpcProcess;
    frpcProcess = nullptr;
    if (!process) return;
    process->disconnect(this);
    process->terminate();
    if (!process->waitForFinished(1500)) {
        process->kill();
        process->waitForFinished(3000);
    }
    process->deleteLater();
}

bool ProcessManager::isFrpcRunning() const {
    return frpcProcess && frpcProcess->state() == QProcess::Running;
}

bool ProcessManager::isLivegoRunning() const {
    return livegoProcess && livegoProcess->state() == QProcess::Running;
}

bool ProcessManager::isFFmpegRunning() const {
    return ffmpegProcess && ffmpegProcess->state() == QProcess::Running;
}

void ProcessManager::killProcess(const QString &name) {
    QProcess killer;
#ifdef Q_OS_WIN
    killer.start("taskkill", QStringList() << "/F" << "/IM" << name);
#else
    killer.start("pkill", QStringList() << "-f" << name);
#endif
    killer.waitForFinished(2000);
}

void ProcessManager::onLivegoReadyRead() {
    if (!livegoProcess) return;
    QByteArray data = livegoProcess->readAllStandardOutput();
    for (const QByteArray &raw : data.split('\n')) {
        QString line = QString::fromUtf8(raw).trimmed();
        if (!line.isEmpty()) emit livegoOutput(line);
    }
}

void ProcessManager::onFFmpegReadyRead() {
    if (!ffmpegProcess) return;
    QByteArray data = ffmpegProcess->readAllStandardOutput();
    for (const QByteArray &raw : data.split('\n')) {
        QString line = QString::fromUtf8(raw).trimmed();
        if (!line.isEmpty()) emit ffmpegOutput(line);
    }
}

void ProcessManager::onFrpcReadyRead() {
    if (!frpcProcess) return;
    QByteArray data = frpcProcess->readAllStandardOutput();
    for (const QByteArray &raw : data.split('\n')) {
        QString line = QString::fromUtf8(raw).trimmed();
        if (!line.isEmpty()) emit frpcOutput(line);
    }
}
