#pragma once

#include <QString>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <utility>

class QObject;

enum class PortTransport { Tcp, Udp };
using PortEndpoint = std::pair<PortTransport, quint16>;

enum class PortState { Reserved, InUse, Unavailable };
struct PortReservation {
    PortState state;
    QString description;
};

class PortReservations {
public:
    PortReservations();
    ~PortReservations();
    PortReservation reserve(PortEndpoint endpoint);
    void retain(const std::set<PortEndpoint> &endpoints);

private:
    struct Socket;
    std::map<PortEndpoint, std::unique_ptr<Socket>> sockets;
};

void findPortOwner(PortEndpoint endpoint, QObject *context,
                   std::function<void(const QString &)> report);
