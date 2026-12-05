#include "processmanager.h"
#include <QTimer>
ProcessManager::ProcessManager(QObject *parent) : QObject(parent) {
    for (int i = 0; i < Count; ++i) {
        const auto kind = static_cast<Kind>(i);
        auto *p = new QProcess(this);
        slots_[i].process = p;
        p->setProcessChannelMode(QProcess::MergedChannels);
        connect(p, &QProcess::started, this, [this, kind] { emit started(kind); });
        connect(p, &QProcess::readyReadStandardOutput, this, [this, kind] { drain(kind); });
        connect(p, &QProcess::errorOccurred, this, [this, kind, p](QProcess::ProcessError e) {
            if (!slots_[kind].stopping) emit error(kind, p->errorString());
            if (e == QProcess::FailedToStart) emit stopped(kind, -1);
        });
        connect(p, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
                [this, kind](int code, QProcess::ExitStatus status) {
            drain(kind, true);
            const bool stopping = slots_[kind].stopping;
            slots_[kind].stopping = false;
            emit stopped(kind, code);
            if (!stopping && status == QProcess::NormalExit && code != 0)
                emit error(kind, QStringLiteral("进程退出，状态码 %1").arg(code));
        });
    }
}
ProcessManager::~ProcessManager() {
    for (auto &slot : slots_) {
        slot.process->disconnect(this);
        if (slot.process->state() == QProcess::NotRunning) continue;
        slot.process->kill(); slot.process->waitForFinished(2000);
    }
}
bool ProcessManager::start(Kind kind, const QString &exe, const QStringList &args, const QString &dir,
                           const QProcessEnvironment &environment) {
    if (active(kind)) return false;
    if (exe.isEmpty()) { emit error(kind, QStringLiteral("未找到可执行文件，请安装引擎或将其加入 PATH。")); return false; }
    auto &s = slots_[kind]; s.pending.clear(); s.stopping = false;
    s.process->setWorkingDirectory(dir);
    s.process->setProcessEnvironment(environment);
    s.process->start(exe, args);
    return true;
}
void ProcessManager::stop(Kind kind) {
    auto &s = slots_[kind];
    if (!active(kind) || s.stopping) return;
    s.stopping = true;
    auto *p = s.process;
    p->terminate();
    // Cancel the timer on exit so it cannot kill a later restart.
    auto *timer = new QTimer(p); timer->setSingleShot(true);
    connect(p, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), timer, &QObject::deleteLater);
    connect(timer, &QTimer::timeout, p, [p, timer] {
        if (p->state() != QProcess::NotRunning) p->kill();
        timer->deleteLater();
    });
    timer->start(1800);
}
bool ProcessManager::active(Kind kind) const { return slots_[kind].process->state() != QProcess::NotRunning; }
void ProcessManager::drain(Kind kind, bool final) {
    auto &s = slots_[kind]; s.pending += s.process->readAllStandardOutput(); s.pending.replace('\r', '\n');
    qsizetype pos;
    while ((pos = s.pending.indexOf('\n')) >= 0) {
        const auto line = QString::fromUtf8(s.pending.left(pos)).trimmed(); s.pending.remove(0, pos + 1);
        if (!line.isEmpty()) emit output(kind, line);
    }
    if (final || s.pending.size() > 65536) {
        if (!s.pending.isEmpty()) emit output(kind, QString::fromUtf8(s.pending));
        s.pending.clear();
    }
}
