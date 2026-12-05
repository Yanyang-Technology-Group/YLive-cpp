#pragma once

#include <QHash>
#include <QList>
#include <QMainWindow>
#include <QPointer>
#include "config.h"
#include "logmanager.h"
#include "processmanager.h"

class QAbstractAnimation;
class QCheckBox;
class QCloseEvent;
class QComboBox;
class QFrame;
class QLabel;
class QLineEdit;
class QNetworkAccessManager;
class QPlainTextEdit;
class QPushButton;
class QScrollArea;
class QSpinBox;
class QStackedWidget;
class QTabWidget;
class QTimer;
class QVBoxLayout;

class MainWindow final : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(bool previousCrash = false, QWidget *parent = nullptr);
    ~MainWindow() override;
    LogManager *logger() const { return logMgr; }
    const Config &configuration() const { return cfg; }
    void showWorkspace();
    bool smokeTest(const QString &screenshots);

protected:
    bool eventFilter(QObject *object, QEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    enum Page { Home, Captions, Player, Diagnostics, Preferences, PageCount };
    enum SettingsPage { Appearance, Streaming, Connection, Files };

    void setupUI();
    QWidget *makeHome();
    QWidget *makeCaptions();
    QWidget *makePlayer();
    QWidget *makePreferences();
    QWidget *makeDiagnostics();
    QWidget *makeAppearance();
    QWidget *makeStreamingSettings();
    QWidget *makeConnectionSettings();
    QWidget *makeFileSettings();
    QScrollArea *scrollPage(QVBoxLayout *&layout);
    QFrame *card(const QString &title, const QString &subtitle, QVBoxLayout *&layout);
    QWidget *heading(const QString &section, const QString &title, const QString &subtitle);
    QLabel *label(const QString &text, const QString &name = {});
    QPushButton *button(const QString &text, const QString &kind = {});
    QLineEdit *line(const QString &value = {}, const QString &placeholder = {});
    QSpinBox *spin(int value, int minimum, int maximum, const QString &suffix = {});
    QWidget *detailsLine(const QString &title, const QString &description, QWidget *control);
    void navigate(Page page, bool motion = true);
    void applyTheme(bool dark);
    void setTheme(bool dark);
    void updateThemeSelection();
    void animateArrival(bool wholeWindow);
    void stopArrival();
    void updateWindowChrome();
    void toggleMaximized();
    void showNotice(const QString &message);
    void applyConfiguration();
    void refreshSubtitlePreview();
    void checkDependencies();
    bool writeMediaConfig();
    void pollMediaApi();
    void startRtmp();
    void stopRtmp();
    void getStreamKey();
    void startTranscode();
    void stopTranscode();
    void startFrp();
    void stopFrp();
    void browseFrpConfig();
    void browseFont();
    QString pushUrl() const;
    QString playbackUrl(bool webRtc, bool withCaptions) const;
    void copyToClipboard(const QString &text, const QString &label);
    void updateUrls();
    bool importConfig(const QString &path);
    bool exportConfig(const QString &path) const;
    QString configJson() const;
    bool readConfigJson(const QByteArray &bytes, Config *candidate, QString *error) const;
    void appendLog(const QString &timestamp, const QString &message);
    void processCrashed(ProcessManager::Kind kind, const QString &details);
    void updateStatus();

    Config cfg;
    LogManager *logMgr = nullptr;
    ProcessManager *procMgr = nullptr;
    QNetworkAccessManager *network = nullptr;
    QFrame *shell = nullptr;
    QWidget *titleBar = nullptr, *navBar = nullptr, *footer = nullptr;
    QStackedWidget *pages = nullptr;
    QTabWidget *settingsTabs = nullptr;
    QPlainTextEdit *logArea = nullptr, *captionTextEdit = nullptr;
    QLabel *serverStatus = nullptr, *obsStatus = nullptr, *footerStatus = nullptr;
    QLabel *footerNotice = nullptr, *previewText = nullptr, *fontName = nullptr;
    QLabel *engineHealth = nullptr, *encoderHealth = nullptr, *tunnelHealth = nullptr;
    QLineEdit *pushAddress = nullptr, *playbackPushAddress = nullptr, *streamKeyField = nullptr;
    QLineEdit *hlsAddress = nullptr, *webRtcAddress = nullptr;
    QLineEdit *streamNameEdit = nullptr, *frpPathEdit = nullptr;
    QSpinBox *rtmpPortEdit = nullptr, *hlsPortEdit = nullptr, *apiPortEdit = nullptr;
    QSpinBox *webRtcPortEdit = nullptr, *icePortEdit = nullptr;
    QSpinBox *fontSizeEdit = nullptr, *bitrateEdit = nullptr;
    QPushButton *startButton = nullptr, *transcodeButton = nullptr, *maximizeButton = nullptr;
    QPushButton *frpStartButton = nullptr, *frpStopButton = nullptr;
    QPushButton *lightTheme = nullptr, *darkTheme = nullptr;
    QComboBox *presetCombo = nullptr, *playbackSource = nullptr;
    QCheckBox *shadowBox = nullptr, *motionBox = nullptr;
    QHash<int, QPushButton *> navigation;
    QTimer *apiTimer = nullptr, *noticeTimer = nullptr;
    QPointer<QAbstractAnimation> arrival;
    QList<QPointer<QWidget>> animatedWidgets;
    bool engineRunning = false, obsConnected = false, transcoding = false;
    bool previousCrash = false, showingCrashNotice = false;
};
