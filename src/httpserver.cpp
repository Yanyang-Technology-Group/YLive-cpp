#include "httpserver.h"
#include <httplib.h>
#include <QDir>
#include <QFileInfo>

HttpServerWorker::HttpServerWorker(const QString &docRoot, int port, QObject *parent)
    : QObject(parent), m_docRoot(docRoot), m_port(port) {}

HttpServerWorker::~HttpServerWorker() {
    stop();
}

void HttpServerWorker::start() {
    if (m_running) return;

    auto *svr = new httplib::Server();
    svr->set_file_extension_and_mimetype_mapping("m3u8", "application/vnd.apple.mpegurl");
    svr->set_file_extension_and_mimetype_mapping("ts", "video/mp2t");

    svr->Get("/player", [](const httplib::Request &req, httplib::Response &res) {
        const std::string source = req.has_param("src") ? req.get_param_value("src") : "";
        if (source.empty() || source.front() != '/') {
            res.status = 400;
            res.set_content("Missing or invalid HLS source.", "text/plain; charset=utf-8");
            return;
        }

        res.set_content(R"HTML(<!doctype html>
<html lang="zh-CN">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>Y Live 播放器</title>
  <style>
    * { box-sizing: border-box; }
    body { margin: 0; min-height: 100vh; display: grid; place-items: center; background: #101522; color: #e5e7eb; font-family: system-ui, sans-serif; }
    main { width: min(100%, 1280px); padding: 24px; }
    video { width: 100%; max-height: calc(100vh - 90px); background: #000; border-radius: 10px; }
    #status { margin: 12px 0 0; color: #a5b4fc; }
  </style>
</head>
<body>
  <main>
    <video id="video" controls autoplay muted playsinline></video>
    <p id="status">正在连接直播流…</p>
  </main>
  <script>
    const video = document.getElementById('video');
    const status = document.getElementById('status');
    const source = new URLSearchParams(location.search).get('src');
    if (!source || !source.startsWith('/')) {
      status.textContent = '无效的 HLS 播放地址。';
    } else if (video.canPlayType('application/vnd.apple.mpegurl')) {
      video.src = source;
      status.textContent = '正在使用浏览器原生 HLS 播放。';
    } else {
      const script = document.createElement('script');
      script.src = 'https://cdn.jsdelivr.net/npm/hls.js@1.5.20/dist/hls.min.js';
      script.onload = () => {
        if (!window.Hls || !Hls.isSupported()) {
          status.textContent = '此浏览器不支持 HLS 播放。';
          return;
        }
        const hls = new Hls({ lowLatencyMode: true });
        hls.loadSource(source);
        hls.attachMedia(video);
        hls.on(Hls.Events.MANIFEST_PARSED, () => {
          status.textContent = '直播已连接。';
          video.play().catch(() => { status.textContent = '直播已连接，请点击播放按钮。'; });
        });
        hls.on(Hls.Events.ERROR, (_, data) => {
          if (data.fatal) status.textContent = '播放失败：' + data.type;
        });
      };
      script.onerror = () => { status.textContent = '无法加载 HLS 播放组件，请检查网络连接。'; };
      document.head.appendChild(script);
    }
  </script>
</body>
</html>)HTML", "text/html; charset=utf-8");
    });

    if (!svr->set_mount_point("/", m_docRoot.toStdString())) {
        QString absPath = QDir(m_docRoot).absolutePath();
        QDir().mkpath(absPath);
        if (!svr->set_mount_point("/", absPath.toStdString())) {
            emit error("无法挂载目录: " + m_docRoot);
            delete svr;
            return;
        }
    }

    svr->set_logger([](const auto &req, const auto &res) {
        Q_UNUSED(req)
        Q_UNUSED(res)
    });

    m_server = svr;
    m_running = true;
    emit started();

    svr->listen("0.0.0.0", m_port);

    m_running = false;
    delete svr;
    m_server = nullptr;
    emit stopped();
}

void HttpServerWorker::stop() {
    if (m_server) {
        auto *svr = static_cast<httplib::Server *>(m_server);
        svr->stop();
    }
}

HttpServer::HttpServer(const QString &docRoot, int port, QObject *parent)
    : QObject(parent)
{
    m_thread = new QThread(this);
    m_worker = new HttpServerWorker(docRoot, port);
    m_worker->moveToThread(m_thread);

    connect(m_thread, &QThread::started, m_worker, &HttpServerWorker::start);
    connect(m_worker, &HttpServerWorker::started, this, &HttpServer::started);
    connect(m_worker, &HttpServerWorker::stopped, this, &HttpServer::stopped);
    connect(m_worker, &HttpServerWorker::error, this, &HttpServer::error);
    connect(m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
}

HttpServer::~HttpServer() {
    stop();
}

void HttpServer::start() {
    m_thread->start();
}

void HttpServer::stop() {
    m_worker->stop();
    m_thread->quit();
    m_thread->wait(3000);
}

bool HttpServer::isRunning() const {
    return m_thread->isRunning();
}
