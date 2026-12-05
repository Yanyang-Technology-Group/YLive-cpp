#include "mainwindow.h"
#include "gstreamer.h"

#include <QElapsedTimer>
#include <QEventLoop>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPlainTextEdit>
#include <QSettings>
#include <QTcpServer>
#include <QUdpSocket>
#include <QTimer>
#include <functional>
#include <cstdio>

namespace {
bool waitFor(const std::function<bool()> &ready, int timeout) {
    QElapsedTimer elapsed;
    elapsed.start();
    while (!ready() && elapsed.elapsed() < timeout) {
        QEventLoop delay;
        QTimer::singleShot(80, &delay, &QEventLoop::quit);
        delay.exec();
    }
    return ready();
}

QByteArray request(QNetworkAccessManager &network, const QUrl &url, int expectedStatus = 200) {
    QNetworkRequest query(url);
    query.setTransferTimeout(1500);
    auto *reply = network.get(query);
    QEventLoop loop;
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    if (!reply->isFinished()) loop.exec();
    const auto response = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == expectedStatus
        ? reply->readAll() : QByteArray();
    reply->deleteLater();
    return response;
}
}

bool MainWindow::mediaSmokeTest() {
    std::array<QTcpServer, 4> tcp;
    for (auto &socket : tcp) {
        if (!socket.listen(QHostAddress::LocalHost, 0)) return false;
    }
    QUdpSocket udp;
    if (!udp.bind(QHostAddress::LocalHost, quint16(0))) return false;
    cfg.rtmpPort = tcp[0].serverPort();
    cfg.hlsPort = tcp[1].serverPort();
    cfg.webRtcPort = tcp[2].serverPort();
    cfg.apiPort = tcp[3].serverPort();
    cfg.icePort = udp.localPort();
    while (cfg.icePort == cfg.rtmpPort || cfg.icePort == cfg.hlsPort || cfg.icePort == cfg.webRtcPort || cfg.icePort == cfg.apiPort) {
        udp.close();
        if (!udp.bind(QHostAddress::LocalHost, quint16(0))) return false;
        cfg.icePort = udp.localPort();
    }
    cfg.streamKey = "smoke-test-key";
    for (auto &socket : tcp) socket.close();
    udp.close();
    applyConfiguration();
    if (!refreshPortReservations()) return false;

    const auto exe = GStreamer::executable();
    if (exe.isEmpty()) { qCritical("Media smoke test: GStreamer launcher is missing"); return false; }
    const auto fail = [this](const char *message) {
        std::fprintf(stderr, "%s\n%s\n", message, qPrintable(logArea->toPlainText().right(6500)));
        std::fflush(stderr);
        stopRtmp();
        return false;
    };
    startRtmp();
    if (!waitFor([this] { return engineRunning || !procMgr->active(ProcessManager::Engine); }, 6000) || !engineRunning)
        return fail("Media smoke test: ZLMediaKit did not listen");
    QNetworkAccessManager network;
    network.setProxy(QNetworkProxy::NoProxy);
    const auto local = [](int port, const QString &path) { return QUrl(QString("http://127.0.0.1:%1/").arg(port) + path); };
    const auto api = QStringLiteral("index/api/getMediaList");
    const QSettings settings(AppPaths::data() + "/runtime/zlmediakit.ini", QSettings::IniFormat);
    const auto secret = settings.value("api/secret").toString();
    const auto verifyOpus = [&](const QString &stream) {
        const auto data = request(network, local(cfg.apiPort, api + "?secret=" + secret + "&schema=rtsp&app=live&stream=" + stream));
        for (const auto &entry : QJsonDocument::fromJson(data).object().value("data").toArray()) {
            for (const auto &track : entry.toObject().value("tracks").toArray()) {
                if (track.toObject().value("codec_id_name").toString().compare("opus", Qt::CaseInsensitive) == 0) return true;
            }
        }
        return false;
    };
    const auto apiResponse = request(network, local(cfg.apiPort, api + "?secret=" + secret));
    if (QJsonDocument::fromJson(apiResponse).object().value("code").toInt(-1) != 0)
        return fail("Media smoke test: API unreachable");
    if (!request(network, local(cfg.webRtcPort, "player.html")).contains("RTCPeerConnection"))
        return fail("Media smoke test: WebRTC player unreachable");
    if (request(network, local(cfg.webRtcPort, api)).contains("\"code\"") ||
        request(network, local(cfg.hlsPort, api)).contains("\"code\""))
        return fail("Media smoke test: management API exposed on a player port");

    const auto location = QString("location=rtmp://127.0.0.1:%1/%2").arg(cfg.rtmpPort).arg(cfg.sourcePath());
    QProcess publisher;
    publisher.setProcessEnvironment(GStreamer::environment());
    publisher.setProcessChannelMode(QProcess::MergedChannels);
    publisher.start(exe, {"-q", "flvmux", "name=mux", "streamable=true", "!", "rtmp2sink", location,
        "videotestsrc", "is-live=true", "!", "video/x-raw,format=I420,width=480,height=270,framerate=30/1", "!",
        "x264enc", "tune=zerolatency", "key-int-max=30", "!", "h264parse", "!", "queue", "!", "mux.video",
        "audiotestsrc", "is-live=true", "wave=silence", "!", "audioconvert", "!", "voaacenc", "!", "aacparse", "!", "queue", "!", "mux.audio"});
    const auto stopPublisher = [&] {
        if (publisher.state() != QProcess::NotRunning) {
            publisher.kill();
            publisher.waitForFinished(2500);
        }
    };
    // The first publisher run also scans the bundled plugins and creates the registry.
    if (!waitFor([&] { return obsConnected || publisher.state() == QProcess::NotRunning; }, 20000) || !obsConnected) {
        qCritical().noquote() << publisher.errorString() << publisher.readAll();
        stopPublisher();
        return fail("Media smoke test: RTMP input did not register");
    }
    startTranscode();
    const auto verifyHls = [&](const QString &path) {
        const auto playlist = local(cfg.hlsPort, path + "/hls.m3u8");
        const auto data = request(network, playlist);
        for (const auto &line : data.split('\n')) {
            if (line.isEmpty() || line.startsWith('#')) continue;
            const auto segment = request(network, playlist.resolved(QUrl(QString::fromUtf8(line.trimmed()))));
            if (segment.size() > 188 && segment[0] == '\x47') return true;
        }
        return false;
    };
    const bool reached = waitFor([&] { return verifyHls(cfg.sourcePath()) && verifyHls(cfg.outputPath()); }, 22000);
    const bool opus = reached && waitFor([&] {
        return verifyOpus(cfg.streamKey + "-rtc") && verifyOpus(cfg.streamKey + "-sub-rtc");
    }, 10000);
    stopPublisher();
    if (reached && !opus) return fail("Media smoke test: missing WebRTC Opus relays");
    if (!reached) return fail("Media smoke test: missing original or subtitled HLS segments");
    stopRtmp();
    if (!waitFor([&] { return !procMgr->active(ProcessManager::Engine) && !procMgr->active(ProcessManager::Transcoder); }, 4500))
        return fail("Media smoke test: child processes did not stop");

    cfg.rtmpEnabled = cfg.hlsEnabled = cfg.webRtcEnabled = false;
    applyConfiguration();
    startRtmp();
    if (!waitFor([this] { return engineRunning || !procMgr->active(ProcessManager::Engine); }, 6000) || !engineRunning)
        return fail("Media smoke test: API-only service did not listen");
    const int disabledPorts[]{cfg.rtmpPort, cfg.hlsPort, cfg.webRtcPort};
    for (int index = 0; index < 3; ++index) {
        if (!tcp[index].listen(QHostAddress::AnyIPv4, quint16(disabledPorts[index])))
            return fail("Media smoke test: a disabled TCP listener kept its port");
    }
    if (!udp.bind(QHostAddress::AnyIPv4, quint16(cfg.icePort), QUdpSocket::DontShareAddress))
        return fail("Media smoke test: disabled ICE UDP listener kept its port");
    stopRtmp();
    return waitFor([&] { return !procMgr->active(ProcessManager::Engine); }, 4500);
}
