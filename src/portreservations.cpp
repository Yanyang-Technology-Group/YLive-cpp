#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <iphlpapi.h>
#include <tlhelp32.h>
#else
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include "portreservations.h"
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QSet>
#include <QStandardPaths>
#include <QTimer>
#include <QVarLengthArray>

namespace {
#ifdef Q_OS_WIN
using Handle = SOCKET;
constexpr Handle invalidHandle = INVALID_SOCKET;
constexpr int addressInUse = WSAEADDRINUSE;
constexpr int accessDenied = WSAEACCES;
int lastSocketError() { return WSAGetLastError(); }
void closeSocket(Handle socket) { closesocket(socket); }
Handle openSocket(int family, int type) {
    return WSASocketW(family, type, 0, nullptr, 0, WSA_FLAG_NO_HANDLE_INHERIT);
}
bool networkReady() {
    struct WinSock {
        WSADATA data{};
        const int status = WSAStartup(MAKEWORD(2, 2), &data);
        ~WinSock() { if (status == 0) WSACleanup(); }
    };
    static const WinSock winsock;
    return winsock.status == 0;
}
#else
using Handle = int;
constexpr Handle invalidHandle = -1;
constexpr int addressInUse = EADDRINUSE;
constexpr int accessDenied = EACCES;
int lastSocketError() { return errno; }
void closeSocket(Handle socket) { close(socket); }
Handle openSocket(int family, int type) {
    const Handle socket = ::socket(family, type, 0);
    if (socket != invalidHandle && fcntl(socket, F_SETFD, FD_CLOEXEC) == -1) {
        closeSocket(socket);
        return invalidHandle;
    }
    return socket;
}
#endif
}

struct PortReservations::Socket {
    Handle handle = invalidHandle;
    ~Socket() { if (handle != invalidHandle) closeSocket(handle); }
};

PortReservations::PortReservations() = default;
PortReservations::~PortReservations() = default;

PortReservation PortReservations::reserve(PortEndpoint endpoint) {
    if (sockets.count(endpoint)) return {PortState::Reserved, {}};
#ifdef Q_OS_WIN
    if (!networkReady()) return {PortState::Unavailable, QStringLiteral("Windows 网络服务未能初始化")};
#endif
    const auto [transport, port] = endpoint;
    const int type = transport == PortTransport::Udp ? SOCK_DGRAM : SOCK_STREAM;
    auto reservation = std::make_unique<Socket>();
    int family = AF_INET6;
    reservation->handle = openSocket(family, type);
    if (reservation->handle != invalidHandle) {
        const int dualStack = 0;
        if (setsockopt(reservation->handle, IPPROTO_IPV6, IPV6_V6ONLY,
                       reinterpret_cast<const char *>(&dualStack), sizeof(dualStack)) != 0) {
            closeSocket(reservation->handle);
            reservation->handle = invalidHandle;
        }
    }
    if (reservation->handle == invalidHandle) {
        family = AF_INET;
        reservation->handle = openSocket(family, type);
    }
    if (reservation->handle == invalidHandle)
        return {PortState::Unavailable, QStringLiteral("无法创建端口预留套接字")};
#ifdef Q_OS_WIN
    const int exclusive = 1;
    if (setsockopt(reservation->handle, SOL_SOCKET, SO_EXCLUSIVEADDRUSE,
                   reinterpret_cast<const char *>(&exclusive), sizeof(exclusive)) != 0)
        return {PortState::Unavailable, QStringLiteral("系统无法独占绑定端口")};
#endif
    int result;
    if (family == AF_INET6) {
        sockaddr_in6 address{};
        address.sin6_family = AF_INET6;
        address.sin6_port = htons(port);
        result = bind(reservation->handle, reinterpret_cast<const sockaddr *>(&address), sizeof(address));
    } else {
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(port);
        result = bind(reservation->handle, reinterpret_cast<const sockaddr *>(&address), sizeof(address));
    }
    if (result == 0) {
        sockets.emplace(endpoint, std::move(reservation));
        return {PortState::Reserved, {}};
    }
    const int error = lastSocketError();
    if (error == addressInUse) return {PortState::InUse, QStringLiteral("端口已被占用")};
    if (error == accessDenied)
        return {PortState::Unavailable, QStringLiteral("系统拒绝绑定端口，可能已被占用或由系统保留")};
#ifdef Q_OS_WIN
    return {PortState::Unavailable, QStringLiteral("无法绑定端口（Windows 错误 %1）").arg(error)};
#else
    return {PortState::Unavailable, QStringLiteral("无法绑定端口（%1）").arg(QString::fromLocal8Bit(strerror(error)))};
#endif
}

void PortReservations::retain(const std::set<PortEndpoint> &endpoints) {
    for (auto it = sockets.begin(); it != sockets.end();) {
        if (endpoints.count(it->first)) ++it;
        else it = sockets.erase(it);
    }
}

#ifdef Q_OS_WIN
namespace {
template<class Table, class Fetch>
void collectPortOwners(quint16 port, Fetch fetch, QSet<DWORD> &owners) {
    DWORD size = 0;
    if (fetch(nullptr, &size) != ERROR_INSUFFICIENT_BUFFER) return;
    for (int attempt = 0; attempt < 2; ++attempt) {
        QVarLengthArray<DWORD> buffer((size + sizeof(DWORD) - 1) / sizeof(DWORD));
        const auto result = fetch(buffer.data(), &size);
        if (result == ERROR_INSUFFICIENT_BUFFER) continue;
        if (result != NO_ERROR) return;
        const auto *table = reinterpret_cast<const Table *>(buffer.constData());
        for (DWORD i = 0; i < table->dwNumEntries; ++i) {
            const auto &entry = table->table[i];
            if (ntohs(static_cast<quint16>(entry.dwLocalPort)) == port && entry.dwOwningPid)
                owners.insert(entry.dwOwningPid);
        }
        return;
    }
}
}
#endif

void findPortOwner(PortEndpoint endpoint, QObject *context, std::function<void(const QString &)> report) {
    const auto [transport, port] = endpoint;
#ifdef Q_OS_WIN
    Q_UNUSED(context);
    QSet<DWORD> owners;
    if (transport == PortTransport::Tcp) {
        collectPortOwners<MIB_TCPTABLE_OWNER_PID>(port, [](void *data, DWORD *size) {
            return GetExtendedTcpTable(data, size, FALSE, AF_INET, TCP_TABLE_OWNER_PID_LISTENER, 0);
        }, owners);
        collectPortOwners<MIB_TCP6TABLE_OWNER_PID>(port, [](void *data, DWORD *size) {
            return GetExtendedTcpTable(data, size, FALSE, AF_INET6, TCP_TABLE_OWNER_PID_LISTENER, 0);
        }, owners);
    } else {
        collectPortOwners<MIB_UDPTABLE_OWNER_PID>(port, [](void *data, DWORD *size) {
            return GetExtendedUdpTable(data, size, FALSE, AF_INET, UDP_TABLE_OWNER_PID, 0);
        }, owners);
        collectPortOwners<MIB_UDP6TABLE_OWNER_PID>(port, [](void *data, DWORD *size) {
            return GetExtendedUdpTable(data, size, FALSE, AF_INET6, UDP_TABLE_OWNER_PID, 0);
        }, owners);
    }
    QStringList names;
    const HANDLE snapshot = owners.isEmpty() ? INVALID_HANDLE_VALUE : CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32W entry{};
        entry.dwSize = sizeof(entry);
        for (BOOL valid = Process32FirstW(snapshot, &entry); valid; valid = Process32NextW(snapshot, &entry)) {
            if (owners.remove(entry.th32ProcessID)) names.append(QString::fromWCharArray(entry.szExeFile));
        }
        CloseHandle(snapshot);
    }
    for (DWORD pid : owners) names.append(QStringLiteral("PID %1").arg(pid));
    names.removeDuplicates();
    names.sort();
    report(names.join(QStringLiteral("、")));
#else
    const auto packaged = QDir(QCoreApplication::applicationDirPath()).absoluteFilePath("../libs/diagnostics/lsof");
    QString lsof = QFileInfo(packaged).isExecutable() ? packaged : QStandardPaths::findExecutable("lsof");
    if (lsof.isEmpty()) lsof = QStandardPaths::findExecutable("lsof", {"/usr/sbin", "/usr/bin"});
    if (lsof.isEmpty()) return;
    auto *process = new QProcess(context);
    const QString suffix = ':' + QString::number(port);
    QObject::connect(process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), context,
        [process, suffix, report = std::move(report)] {
            QStringList names;
            QString current;
            for (const auto &field : QString::fromLocal8Bit(process->readAllStandardOutput()).split('\n')) {
                if (field.startsWith('p')) current.clear();
                if (field.startsWith('c')) current = field.mid(1);
                if (field.startsWith('n') && field.section("->", 0, 0).endsWith(suffix) && !current.isEmpty())
                    names.append(current);
            }
            process->deleteLater();
            names.removeDuplicates();
            names.sort();
            report(names.join(QStringLiteral("、")));
        });
    QObject::connect(process, &QProcess::errorOccurred, process, [process](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) process->deleteLater();
    });
    QTimer::singleShot(1500, process, [process] { process->kill(); });
    process->start(lsof, {"-nP", "-Fpcn", "-i" + QString(transport == PortTransport::Udp ? "UDP" : "TCP") + suffix});
#endif
}
