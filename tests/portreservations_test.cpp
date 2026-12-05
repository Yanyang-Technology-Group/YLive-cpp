#include "portreservations.h"

#include <QCoreApplication>
#include <QDebug>
#include <QTcpServer>
#include <QUdpSocket>

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    PortReservations reservations;
    QTcpServer tcp;
    QUdpSocket udp;
    if (!tcp.listen(QHostAddress::AnyIPv4) || !udp.bind(QHostAddress::AnyIPv4, 0, QUdpSocket::DontShareAddress))
        qFatal("Could not open local ports for the test.");
    const PortEndpoint tcpEndpoint{PortTransport::Tcp, tcp.serverPort()};
    const PortEndpoint udpEndpoint{PortTransport::Udp, udp.localPort()};
    if (reservations.reserve(tcpEndpoint).state == PortState::Reserved ||
        reservations.reserve(udpEndpoint).state == PortState::Reserved)
        qFatal("An occupied TCP or UDP port was reported as reserved.");
#ifdef Q_OS_WIN
    QString owner;
    findPortOwner(tcpEndpoint, &app, [&owner](const QString &name) { owner = name; });
    if (!owner.contains("ylive-port-tests", Qt::CaseInsensitive))
        qFatal("The Windows listening port was not attributed to its owning executable.");
#endif
    tcp.close();
    udp.close();
    if (reservations.reserve(tcpEndpoint).state != PortState::Reserved ||
        reservations.reserve(udpEndpoint).state != PortState::Reserved)
        qFatal("Could not reserve local TCP and UDP ports after release.");
    if (tcp.listen(QHostAddress::AnyIPv4, tcpEndpoint.second) ||
        udp.bind(QHostAddress::AnyIPv4, udpEndpoint.second, QUdpSocket::DontShareAddress))
        qFatal("Another socket could bind to a reserved port.");
    reservations.retain({});
    if (!tcp.listen(QHostAddress::AnyIPv4, tcpEndpoint.second) ||
        !udp.bind(QHostAddress::AnyIPv4, udpEndpoint.second, QUdpSocket::DontShareAddress))
        qFatal("TCP and UDP reservations were not released for the media engine.");
    qInfo("TCP and UDP reservation, conflict detection, and release passed.");
}
