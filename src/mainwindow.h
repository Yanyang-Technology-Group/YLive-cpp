#pragma once
#include <QMainWindow>
#include <QNetworkAccessManager>
#include <QTimer>
#include <QColor>

#include <QStackedWidget>
#include <QListWidget>
#include <QTextEdit>
#include <QGroupBox>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QCheckBox>
#include <QSlider>
#include <QGraphicsDropShadowEffect>

#include "config.h"
#include "logmanager.h"
#include "processmanager.h"
#include "httpserver.h"

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    // ── public getters ──
    Config &config()           { return cfg; }
    LogManager *logger() const { return logMgr; }
    QString pushUrl() const    { return _pushUrl; }
    QString streamKey() const  { return currentStreamKey; }
    bool isRtmpRunning() const { return rtmpRunning; }
    bool isFrpRunning() const  { return frpRunning; }
    bool isTranscoding() const { return transcoding; }

public slots:
    void startRtmp();
    void stopRtmp();
    void getStreamKey();
    void startTranscode();
    void stopTranscode();
    void startFrp();
    void stopFrp();
    void browseFrpConfig();
    void browseFont();
    void previewSubtitle();
    void copyToClipboard(const QString &text, const QString &label);
    void updateUrls();

signals:
    void logMessage(const QString &ts, const QString &msg);
    void rtmpStatusChanged(bool running, const QString &status, const QString &connStatus);
    void frpStatusChanged(const QString &status);
    void transcodeStatusChanged(bool running);
    void streamKeyReady(const QString &key);
    void urlsUpdated(const QString &pushUrl, const QString &hlsUrl, const QString &flvUrl);

private:
    void loadFont();
    void checkLivego();
    void checkSystemFonts();
    QString createLivegoConfigFile();
    QString createSubtitleTextFile();
    QStringList buildFFmpegCommand();
    void refreshSubtitlePreview();
    bool checkPortAvailable(int port);
    QString localIP();
    static QString projectRoot();
    static QString appPath(const QString &rel);

    Config cfg;
    LogManager *logMgr;
    ProcessManager *procMgr;
    HttpServer *httpServer;
    QNetworkAccessManager *netMgr;

    QColor fontColor{Qt::white};
    bool rtmpRunning   = false;
    bool transcoding   = false;
    bool frpRunning    = false;
    bool obsConnected  = false;
    QString currentStreamKey;
    QString _pushUrl;
    QTimer *obsMonitorTimer = nullptr;

    QString _hlsUrl, _flvUrl;

    void setupUI();
    QWidget *createRtmpPage();
    QWidget *createSubtitlePage();
    QWidget *createPushInfoPage();
    QWidget *createFrpPage();
    QWidget *createTranscodePage();
    QWidget *createSettingsPage();

    static QString lblStyle(const QString &color = "#D1D5DB");
    static QString inputStyle();
    static QString greenGradient();
    static QString redGradient();
    static QString blueGradient();
    static QString indigoGradient();

    QListWidget *navList;
    QStackedWidget *pages;
    QTextEdit *logArea;

    QLineEdit *rtmpPortEdit;
    QLineEdit *streamNameEdit;
    QLineEdit *hlsPortEdit;
    QLineEdit *flvPortEdit;
    QLineEdit *apiPortEdit;
    QLabel *rtmpStatusValue;
    QLabel *obsStatusValue;
    QLabel *streamKeyValue;
    QPushButton *startRtmpBtn;
    QPushButton *stopRtmpBtn;
    QPushButton *getKeyBtn;
    QPushButton *copyKeyBtn;

    QLineEdit *subtitleTextEdit;
    QLineEdit *fontPathEdit;
    QSlider *fontSizeSlider;
    QLabel *fontSizeValue;
    QPushButton *colorBtn;
    QCheckBox *shadowCheck;
    QPushButton *previewBtn;
    QWidget *subtitlePreviewCanvas;
    QLabel *subtitlePreviewText;
    QGraphicsDropShadowEffect *subtitleShadowEffect;

    QLabel *pushUrlValue;
    QLabel *hlsUrlValue;
    QLabel *flvUrlValue;
    QLabel *serverInfoValue;
    QPushButton *copyPushBtn;
    QPushButton *copyHlsBtn;
    QPushButton *copyFlvBtn;

    QLabel *frpStatusValue;
    QLineEdit *frpConfigPathEdit;
    QPushButton *startFrpBtn;
    QPushButton *stopFrpBtn;

    QPushButton *startTransBtn;
    QPushButton *stopTransBtn;
};
