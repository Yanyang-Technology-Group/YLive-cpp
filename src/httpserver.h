#pragma once
#include <QThread>
#include <QString>

class HttpServerWorker : public QObject {
    Q_OBJECT
public:
    explicit HttpServerWorker(const QString &docRoot, int port, QObject *parent = nullptr);
    ~HttpServerWorker() override;

public slots:
    void start();
    void stop();

signals:
    void started();
    void stopped();
    void error(const QString &msg);

private:
    QString m_docRoot;
    int m_port;
    void *m_server = nullptr;
    bool m_running = false;
};

class HttpServer : public QObject {
    Q_OBJECT
public:
    explicit HttpServer(const QString &docRoot, int port, QObject *parent = nullptr);
    ~HttpServer() override;

    void start();
    void stop();
    bool isRunning() const;

signals:
    void started();
    void stopped();
    void error(const QString &msg);

private:
    QThread *m_thread;
    HttpServerWorker *m_worker;
};
