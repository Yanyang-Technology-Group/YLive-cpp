#pragma once
#include <QHash>
#include <QMainWindow>
#include <QNetworkAccessManager>
#include <QPoint>
#include <QTimer>
#include <QNetworkReply>
#include <QMap>
#include <QVariant>
#include <QTextEdit>
#include "config.h"
#include "logmanager.h"
#include "processmanager.h"

class QFrame;
class QStackedWidget;
class QMouseEvent;
class QLabel;
class QLineEdit;
class QPushButton;
class QCheckBox;
class QSlider;
class QComboBox;
class QVBoxLayout;
class QCloseEvent;

class MainWindow final : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(bool previousCrash = false, QWidget *parent = nullptr);
    ~MainWindow() override;
    Config &config() { return cfg; }
    LogManager *logger() const { return logMgr; }
    QString pushUrl() const;
    QString streamKey() const { return cfg.streamKey; }
    bool isRtmpRunning() const { return engineRunning; }
    bool isFrpRunning() const;
    bool isTranscoding() const { return transcoding; }
public slots:
    void startRtmp(); void stopRtmp(); void getStreamKey();
    void startTranscode(); void stopTranscode(); void startFrp(); void stopFrp();
    void browseFrpConfig(); void browseFont(); void previewSubtitle();
    void copyToClipboard(const QString &text, const QString &label); void updateUrls();
signals:
    void logMessage(const QString &timestamp, const QString &message);
protected:
    bool eventFilter(QObject *object, QEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
private:
    enum Page { Home, Captions, Player, Tunnels, Encoding, Preferences, Diagnostics };
    void setupUI(); QWidget *makeHome(); QWidget *makeCaptions(); QWidget *makePlayer();
    QWidget *makeTunnels(); QWidget *makeEncoding(); QWidget *makePreferences(); QWidget *makeDiagnostics();
    QWidget *card(const QString &title, const QString &subtitle, QVBoxLayout *&layout);
    QLabel *label(const QString &text, const QString &name = {});
    QPushButton *button(const QString &text, bool accent = false);
    QLineEdit *line(const QString &value = {}, const QString &placeholder = {});
    void setPage(Page page); void setAdvanced(bool enabled); void applyTheme(bool dark);
    void applyConfiguration(); void refreshSubtitlePreview(); void checkDependencies();
    void writeMediaConfig(); void pollMediaApi(); void fetchStreamKey();
    bool importConfig(const QString &path); bool exportConfig(const QString &path) const;
    QString configJson() const; bool readConfigJson(const QByteArray &bytes, Config *candidate, QString *error) const;
    void appendLog(const QString &timestamp, const QString &message);
    void processCrashed(ProcessManager::Kind kind, const QString &details);
    void navigate(Page page); void animate(QWidget *widget, bool entering = true);
    void updateStatus();

    Config cfg;
    LogManager *logMgr = nullptr; ProcessManager *procMgr = nullptr;
    QNetworkAccessManager *network = nullptr;
    QFrame *shell = nullptr; QWidget *titleBar = nullptr;
    QStackedWidget *pages = nullptr; QTextEdit *logArea = nullptr;
    QLabel *serverStatus = nullptr, *obsStatus = nullptr, *streamKeyLabel = nullptr;
    QLabel *pushUrlLabel = nullptr, *hlsUrlLabel = nullptr, *webRtcUrlLabel = nullptr;
    QLabel *previewText = nullptr, *scenePreview = nullptr, *healthStatus = nullptr;
    QLineEdit *streamNameEdit = nullptr, *subtitleEdit = nullptr;
    QLineEdit *rtmpPortEdit = nullptr, *hlsPortEdit = nullptr, *apiPortEdit = nullptr;
    QLineEdit *webRtcPortEdit = nullptr, *icePortEdit = nullptr, *frpPathEdit = nullptr;
    QLineEdit *fontSizeEdit = nullptr, *bitrateEdit = nullptr;
    QLineEdit *captionTextEdit = nullptr;
    QSlider *fontSlider = nullptr; QPushButton *startButton = nullptr, *stopButton = nullptr;
    QPushButton *frpStartButton = nullptr, *frpStopButton = nullptr;
    QPushButton *transcodeButton = nullptr;
    QComboBox *presetCombo = nullptr; QCheckBox *shadowBox = nullptr;
    QHash<int, QPushButton *> navigation;
    QTimer *healthTimer = nullptr; QTimer *apiTimer = nullptr;
    bool engineRunning = false, obsConnected = false, transcoding = false;
    bool previousCrash = false, showingCrashNotice = false, allowClose = false;
    QPoint dragOffset;
};
