#include "mainwindow.h"

#include <QCheckBox>
#include <QHash>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStyle>
#include <QTimer>

namespace {
void setPortStatus(QLabel *label, const QString &text, const char *tone) {
    label->setText(QStringLiteral("●  %1").arg(text));
    label->setProperty("tone", tone);
    label->style()->unpolish(label);
    label->style()->polish(label);
}
}

QString MainWindow::reserveConfiguredPorts() {
    for (const auto &field : portFields) {
        if (!(cfg.*field.enabled)) continue;
        const int port = cfg.*field.setting;
        const auto result = portReservations.reserve({field.transport, quint16(port)});
        if (result.state != PortState::Reserved)
            return QStringLiteral("%1（%2）：%3").arg(field.input->accessibleName()).arg(port).arg(result.description);
    }
    return {};
}

bool MainWindow::refreshPortReservations() {
    portCheckTimer->stop();
    const auto revision = ++portCheckRevision;
    if (closing) return false;
    const bool active = procMgr->active(ProcessManager::Engine);
    streamNameEdit->setEnabled(!active);
    std::set<PortEndpoint> requested;
    QHash<int, int> draftCounts;
    for (const auto &field : portFields) {
        if (!(cfg.*field.enabled)) continue;
        const int saved = cfg.*field.setting;
        if (!active && saved >= 1024 && saved <= 65535)
            requested.insert({field.transport, quint16(saved)});
        ++draftCounts[field.input->text().toInt()];
    }
    if (!active) {
        for (const auto &field : portFields) {
            if (!(cfg.*field.enabled)) continue;
            const int port = field.input->text().toInt();
            if (port >= 1024 && port <= 65535 && draftCounts.value(port) == 1)
                requested.insert({field.transport, quint16(port)});
        }
    }
    portReservations.retain(requested);
    std::map<PortEndpoint, PortReservation> results;
    for (const auto &endpoint : requested) results.emplace(endpoint, portReservations.reserve(endpoint));
    bool usable = !active;
    for (const auto &field : portFields) {
        const bool enabled = cfg.*field.enabled;
        if (field.toggle) field.toggle->setEnabled(!active);
        field.input->setEnabled(enabled && !active);
        if (!enabled) {
            setPortStatus(field.status, QStringLiteral("已关闭，端口已释放"), "");
            continue;
        }
        const int port = field.input->text().toInt();
        if (active) {
            setPortStatus(field.status, port == cfg.*field.setting ? QStringLiteral("已交给 ZLMediaKit") :
                          QStringLiteral("停止直播服务后检测"), "pending");
        } else if (port < 1024 || port > 65535) {
            setPortStatus(field.status, QStringLiteral("请输入 1024–65535 之间的端口"), "bad");
            usable = false;
        } else if (draftCounts.value(port) > 1) {
            setPortStatus(field.status, QStringLiteral("端口与其他服务设置重复"), "bad");
            usable = false;
        } else {
            const PortEndpoint endpoint{field.transport, quint16(port)};
            const auto &result = results.at(endpoint);
            if (result.state == PortState::Reserved) {
                setPortStatus(field.status, QStringLiteral("端口可用，已预留"), "ok");
            } else {
                usable = false;
                const QString message = result.state == PortState::InUse ?
                    QStringLiteral("端口已被占用，暂无法识别应用") : result.description;
                setPortStatus(field.status, message, "bad");
                findPortOwner(endpoint, this, [this, status = field.status, revision](const QString &owner) {
                    if (revision == portCheckRevision && !owner.isEmpty())
                        setPortStatus(status, QStringLiteral("端口已被 %1 占用").arg(owner), "bad");
                });
            }
        }
    }
    applyPorts->setEnabled(usable);
    return usable;
}
