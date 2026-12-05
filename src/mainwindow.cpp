#include "mainwindow.h"
#include "uitheme.h"

#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QColorDialog>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QEasingCurve>
#include <QLayout>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGraphicsEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMouseEvent>
#include <QNetworkAccessManager>
#include <QPainter>
#include <QPainterPath>
#include <QParallelAnimationGroup>
#include <QPauseAnimation>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSequentialAnimationGroup>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStyle>
#include <QTabWidget>
#include <QTimer>
#include <QVariantAnimation>
#include <QVBoxLayout>
#include <QWindow>

namespace {
void refreshStyle(QWidget *widget) {
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
    widget->update();
}

QFrame *divider() {
    auto *rule = new QFrame;
    rule->setObjectName("divider");
    rule->setFixedHeight(1);
    return rule;
}

class WaveMark final : public QWidget {
public:
    explicit WaveMark(QWidget *parent = nullptr) : QWidget(parent) {
        setFixedSize(218, 136);
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QPointF center(121, 66);
        const QColor blue = Ui::theme(property("dark").toBool()).blue;
        p.setBrush(Qt::NoBrush);
        for (int i = 0; i < 4; ++i) {
            QColor stroke = blue;
            stroke.setAlpha(51 - i * 10);
            p.setPen(QPen(stroke, 1.1));
            p.drawEllipse(center, 37. + i * 18., 29. + i * 12.);
        }
        QColor soft = blue; soft.setAlpha(115);
        p.setPen(QPen(soft, 2.1, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        QPainterPath wave;
        wave.moveTo(43, 69);
        wave.lineTo(77, 69); wave.lineTo(92, 52); wave.lineTo(106, 88);
        wave.lineTo(123, 43); wave.lineTo(139, 73); wave.lineTo(152, 61); wave.lineTo(190, 61);
        p.drawPath(wave);
        p.setPen(Qt::NoPen); p.setBrush(blue);
        p.drawEllipse(QPointF(190, 61), 3, 3);
        p.drawEllipse(QPointF(43, 69), 2.5, 2.5);
    }
};

class ArrivalEffect final : public QGraphicsEffect {
public:
    explicit ArrivalEffect(QWidget *parent) : QGraphicsEffect(parent) {}
    void setProgress(qreal progress) { value = progress; update(); }
protected:
    QRectF boundingRectFor(const QRectF &rect) const override {
        return rect.adjusted(0, -37, 0, 12);
    }
    void draw(QPainter *painter) override {
        // A falling section accelerates, overshoots the resting line and rebounds twice.
        const auto between = [](qreal x, qreal a, qreal b) { return (x - a) / (b - a); };
        qreal y;
        if (value < .48) y = -34 + 42 * QEasingCurve(QEasingCurve::InQuad).valueForProgress(value / .48);
        else if (value < .72) y = 8 - 13 * QEasingCurve(QEasingCurve::OutCubic).valueForProgress(between(value, .48, .72));
        else if (value < .87) y = -5 + 7 * QEasingCurve(QEasingCurve::InOutSine).valueForProgress(between(value, .72, .87));
        else y = 2 - 2 * QEasingCurve(QEasingCurve::OutCubic).valueForProgress(between(value, .87, 1));
        painter->save();
        painter->translate(0, y);
        painter->setOpacity(painter->opacity() * qBound<qreal>(0, value * 5., 1));
        drawSource(painter);
        painter->restore();
    }
private:
    qreal value = 0;
};
}

QLabel *MainWindow::label(const QString &text, const QString &name) {
    auto *widget = new QLabel(text);
    widget->setObjectName(name);
    widget->setTextFormat(Qt::PlainText);
    widget->setWordWrap(true);
    return widget;
}

QPushButton *MainWindow::button(const QString &text, const QString &kind) {
    auto *widget = new QPushButton(text);
    widget->setMinimumHeight(36);
    widget->setCursor(Qt::PointingHandCursor);
    widget->setProperty("role", kind);
    return widget;
}

QLineEdit *MainWindow::line(const QString &value, const QString &placeholder) {
    auto *widget = new QLineEdit(value);
    widget->setPlaceholderText(placeholder);
    widget->setMinimumHeight(38);
    return widget;
}

QSpinBox *MainWindow::spin(int value, int minimum, int maximum, const QString &suffix) {
    auto *widget = new QSpinBox;
    widget->setRange(minimum, maximum);
    widget->setSuffix(suffix);
    widget->setValue(value);
    widget->setMinimumHeight(38);
    widget->setMinimumWidth(125);
    widget->setKeyboardTracking(false);
    return widget;
}

QScrollArea *MainWindow::scrollPage(QVBoxLayout *&layout) {
    auto *scroll = new QScrollArea;
    scroll->setObjectName("pageScroll");
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->viewport()->setAutoFillBackground(false);
    auto *body = new QWidget;
    body->setObjectName("pageBody");
    layout = new QVBoxLayout(body);
    layout->setContentsMargins(28, 13, 28, 22);
    layout->setSpacing(14);
    scroll->setWidget(body);
    return scroll;
}

QFrame *MainWindow::card(const QString &title, const QString &subtitle, QVBoxLayout *&layout) {
    auto *box = new QFrame;
    box->setObjectName("card");
    layout = new QVBoxLayout(box);
    layout->setContentsMargins(18, 15, 18, 16);
    layout->setSpacing(9);
    layout->addWidget(label(title, "cardTitle"));
    if (!subtitle.isEmpty()) layout->addWidget(label(subtitle, "muted"));
    return box;
}

QWidget *MainWindow::heading(const QString &section, const QString &title, const QString &subtitle) {
    auto *widget = new QWidget;
    auto *layout = new QVBoxLayout(widget);
    layout->setContentsMargins(0, 0, 0, 2);
    layout->setSpacing(4);
    layout->addWidget(label(section, "micro"));
    layout->addWidget(label(title, "pageTitle"));
    layout->addWidget(label(subtitle, "muted"));
    return widget;
}

QWidget *MainWindow::detailsLine(const QString &title, const QString &description, QWidget *control) {
    auto *widget = new QWidget;
    auto *row = new QHBoxLayout(widget);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(12);
    auto *details = new QVBoxLayout;
    details->setSpacing(2);
    auto *name = label(title, "fieldTitle");
    name->setBuddy(control);
    control->setAccessibleName(title);
    details->addWidget(name);
    if (!description.isEmpty()) details->addWidget(label(description, "muted"));
    row->addLayout(details, 1);
    row->addWidget(control);
    return widget;
}

void MainWindow::setupUI() {
    auto *base = new QWidget;
    base->setObjectName("base");
    base->setMouseTracking(true);
    base->installEventFilter(this);
    auto *outer = new QVBoxLayout(base);
    outer->setContentsMargins(7, 7, 7, 7);
    shell = new QFrame;
    shell->setObjectName("shell");
    outer->addWidget(shell);
    auto *root = new QVBoxLayout(shell);
    root->setContentsMargins(1, 1, 1, 1);
    root->setSpacing(0);

    titleBar = new QWidget;
    titleBar->setObjectName("titleBar");
    titleBar->installEventFilter(this);
    titleBar->setFixedHeight(57);
    auto *title = new QHBoxLayout(titleBar);
    title->setContentsMargins(25, 0, 14, 0);
    title->setSpacing(9);
    auto *mark = label({});
    mark->setPixmap(Ui::logo().pixmap(QSize(34, 34), devicePixelRatioF()));
    mark->setAttribute(Qt::WA_TransparentForMouseEvents);
    title->addWidget(mark);
    auto *brand = label(QStringLiteral("Y Live"), "brand");
    brand->setAttribute(Qt::WA_TransparentForMouseEvents);
    title->addWidget(brand);
    auto *descriptor = label(QStringLiteral("直播工作台"), "footerText");
    descriptor->setAttribute(Qt::WA_TransparentForMouseEvents);
    title->addWidget(descriptor);
    title->addStretch();
    const auto windowButton = [this, title](const QString &symbol, const QString &name, bool close = false) {
        auto *control = button(symbol);
        control->setObjectName(close ? "closeButton" : "windowButton");
        control->setAccessibleName(name);
        control->setToolTip(name);
        control->setFixedSize(35, 36);
        title->addWidget(control);
        return control;
    };
    connect(windowButton(QStringLiteral("−"), QStringLiteral("最小化")), &QPushButton::clicked, this, &QWidget::showMinimized);
    maximizeButton = windowButton(QStringLiteral("□"), QStringLiteral("最大化"));
    connect(maximizeButton, &QPushButton::clicked, this, &MainWindow::toggleMaximized);
    connect(windowButton(QStringLiteral("×"), QStringLiteral("关闭"), true), &QPushButton::clicked, this, &QWidget::close);
    root->addWidget(titleBar);

    navBar = new QWidget;
    navBar->setObjectName("navBar");
    auto *nav = new QHBoxLayout(navBar);
    nav->setContentsMargins(27, 1, 27, 9);
    nav->setSpacing(6);
    auto *navGroup = new QButtonGroup(this);
    const QString names[]{QStringLiteral("直播概览"), QStringLiteral("字幕"), QStringLiteral("播放地址"),
                          QStringLiteral("日志"), QStringLiteral("设置")};
    for (int i = 0; i < PageCount; ++i) {
        if (i == Preferences) nav->addStretch();
        auto *control = button(names[i]);
        control->setObjectName("navButton");
        control->setCheckable(true);
        control->setMinimumWidth(i == Home || i == Player ? 100 : 72);
        navGroup->addButton(control, i);
        nav->addWidget(control);
        navigation.insert(i, control);
    }
    connect(navGroup, &QButtonGroup::idClicked, this, [this](int page) { navigate(Page(page)); });
    root->addWidget(navBar);
    root->addWidget(divider());

    pages = new QStackedWidget;
    pages->setObjectName("pages");
    pages->addWidget(makeHome());
    pages->addWidget(makeCaptions());
    pages->addWidget(makePlayer());
    pages->addWidget(makeDiagnostics());
    pages->addWidget(makePreferences());
    root->addWidget(pages, 1);

    footer = new QWidget;
    footer->setObjectName("footer");
    footer->setFixedHeight(41);
    auto *bottom = new QHBoxLayout(footer);
    bottom->setContentsMargins(27, 0, 26, 0);
    bottom->setSpacing(11);
    footerStatus = label({}, "footerText");
    footerNotice = label({}, "micro");
    footerNotice->setWordWrap(false);
    bottom->addWidget(footerStatus);
    bottom->addStretch();
    bottom->addWidget(footerNotice);
    auto *version = label(QStringLiteral("Y Live  /  %1").arg(QCoreApplication::applicationVersion()), "footerText");
    version->setWordWrap(false);
    bottom->addWidget(version);
    root->addWidget(footer);
    noticeTimer = new QTimer(this);
    noticeTimer->setSingleShot(true);
    connect(noticeTimer, &QTimer::timeout, footerNotice, &QLabel::clear);
    setCentralWidget(base);
    setFocusPolicy(Qt::StrongFocus);
    navigate(Home, false);
    updateWindowChrome();
}

QWidget *MainWindow::makeHome() {
    QVBoxLayout *page;
    auto *scroll = scrollPage(page);
    auto *hero = new QFrame;
    hero->setObjectName("hero");
    auto *heroRow = new QHBoxLayout(hero);
    heroRow->setContentsMargins(23, 12, 20, 12);
    heroRow->setSpacing(12);
    auto *intro = new QVBoxLayout;
    intro->setSpacing(5);
    intro->addWidget(label(QStringLiteral("Y LIVE  /  WORKSPACE"), "micro"));
    intro->addWidget(label(QStringLiteral("直播概览"), "heroTitle"));
    intro->addWidget(label(QStringLiteral("连接 OBS，管理直播服务与字幕。"), "muted"));
    auto *status = new QHBoxLayout;
    status->setSpacing(8);
    serverStatus = label({}, "pill");
    obsStatus = label({}, "pill");
    status->addWidget(serverStatus);
    status->addWidget(obsStatus);
    status->addStretch();
    intro->addLayout(status);
    heroRow->addLayout(intro, 1);
    auto *wave = new WaveMark;
    wave->setObjectName("waveMark");
    heroRow->addWidget(wave);
    page->addWidget(hero);

    auto *middle = new QHBoxLayout;
    middle->setSpacing(14);
    QVBoxLayout *live;
    auto *liveCard = card(QStringLiteral("直播服务"), QStringLiteral("先启动服务，再在 OBS 点击「开始直播」。"), live);
    auto *controls = new QHBoxLayout;
    startButton = button(QStringLiteral("启动直播服务"), "primary");
    transcodeButton = button(QStringLiteral("启动字幕转码"));
    controls->addWidget(startButton);
    controls->addWidget(transcodeButton);
    controls->addStretch();
    live->addLayout(controls);
    connect(startButton, &QPushButton::clicked, this, [this] { if (engineRunning) stopRtmp(); else startRtmp(); });
    connect(transcodeButton, &QPushButton::clicked, this, [this] { if (transcoding) stopTranscode(); else startTranscode(); });
    live->addWidget(divider());
    auto *addressRow = new QHBoxLayout;
    pushAddress = line();
    pushAddress->setReadOnly(true);
    pushAddress->setAccessibleName(QStringLiteral("OBS 服务器地址"));
    auto *copyAddress = button(QStringLiteral("复制地址"));
    connect(copyAddress, &QPushButton::clicked, this, [this] { copyToClipboard(pushUrl(), QStringLiteral("RTMP 地址")); });
    addressRow->addWidget(pushAddress, 1);
    addressRow->addWidget(copyAddress);
    live->addLayout(addressRow);
    auto *liveLinks = new QHBoxLayout;
    auto *copyKey = button(QStringLiteral("复制推流码"), "quiet");
    auto *play = button(QStringLiteral("查看播放地址"), "quiet");
    connect(copyKey, &QPushButton::clicked, this, [this] { copyToClipboard(cfg.streamKey, QStringLiteral("推流码")); });
    connect(play, &QPushButton::clicked, this, [this] { navigate(Player); });
    liveLinks->addWidget(copyKey);
    liveLinks->addWidget(play);
    liveLinks->addStretch();
    live->addLayout(liveLinks);
    middle->addWidget(liveCard, 3);

    QVBoxLayout *health;
    auto *healthCard = card(QStringLiteral("组件状态"), QStringLiteral("媒体引擎与可选的穿透工具。"), health);
    const auto healthRow = [this, health](const QString &name) {
        auto *row = new QHBoxLayout;
        auto *value = label(QStringLiteral("检查中"), "pill");
        row->addWidget(label(name, "fieldTitle"), 1);
        row->addWidget(value);
        health->addLayout(row);
        return value;
    };
    engineHealth = healthRow(QStringLiteral("MediaMTX"));
    encoderHealth = healthRow(QStringLiteral("FFmpeg"));
    tunnelHealth = healthRow(QStringLiteral("FRP"));
    auto *recheck = button(QStringLiteral("重新检测"), "quiet");
    connect(recheck, &QPushButton::clicked, this, &MainWindow::checkDependencies);
    health->addWidget(recheck, 0, Qt::AlignLeft);
    middle->addWidget(healthCard, 2);
    page->addLayout(middle);
    page->addStretch();
    return scroll;
}

QWidget *MainWindow::makeCaptions() {
    QVBoxLayout *page;
    auto *scroll = scrollPage(page);
    page->addWidget(heading(QStringLiteral("WORKSPACE / CAPTIONS"), QStringLiteral("直播字幕"),
                            QStringLiteral("预览字幕样式。更改会在下次启动字幕转码时应用。")));
    auto *columns = new QHBoxLayout;
    columns->setSpacing(14);
    QVBoxLayout *preview;
    auto *previewCard = card(QStringLiteral("画面预览"), {}, preview);
    auto *scene = new QFrame;
    scene->setObjectName("subtitleScene");
    scene->setMinimumHeight(197);
    auto *sceneLayout = new QVBoxLayout(scene);
    sceneLayout->setContentsMargins(16, 14, 16, 13);
    sceneLayout->addWidget(label(QStringLiteral("16 : 9  /  SUBTITLE PREVIEW"), "sceneTag"));
    sceneLayout->addStretch();
    previewText = label({});
    previewText->setMaximumHeight(117);
    sceneLayout->addWidget(previewText);
    preview->addWidget(scene, 1);
    columns->addWidget(previewCard, 3);

    QVBoxLayout *style;
    auto *options = card(QStringLiteral("字幕样式"), {}, style);
    fontSizeEdit = spin(cfg.fontSize, 12, 96, " px");
    connect(fontSizeEdit, &QSpinBox::valueChanged, this, [this](int size) { cfg.fontSize = size; cfg.save(); refreshSubtitlePreview(); });
    style->addWidget(detailsLine(QStringLiteral("字号"), {}, fontSizeEdit));
    auto *color = button(QStringLiteral("选择颜色"));
    connect(color, &QPushButton::clicked, this, [this] {
        const auto c = QColorDialog::getColor(QColor(cfg.fontColor), this, QStringLiteral("字幕颜色"));
        if (c.isValid()) { cfg.fontColor = c.name(); cfg.save(); refreshSubtitlePreview(); }
    });
    style->addWidget(detailsLine(QStringLiteral("文字颜色"), {}, color));
    shadowBox = new QCheckBox(QStringLiteral("显示文字阴影"));
    connect(shadowBox, &QCheckBox::toggled, this, [this](bool on) { cfg.shadowEnabled = on; cfg.save(); refreshSubtitlePreview(); });
    style->addWidget(shadowBox);
    style->addWidget(divider());
    fontName = label({}, "muted");
    style->addWidget(fontName);
    auto *font = button(QStringLiteral("选择字体文件"));
    connect(font, &QPushButton::clicked, this, &MainWindow::browseFont);
    style->addWidget(font, 0, Qt::AlignLeft);
    style->addStretch();
    columns->addWidget(options, 2);
    page->addLayout(columns);

    QVBoxLayout *textLayout;
    auto *text = card(QStringLiteral("字幕文字"), {}, textLayout);
    captionTextEdit = new QPlainTextEdit;
    captionTextEdit->setAccessibleName(QStringLiteral("字幕文字"));
    captionTextEdit->setPlaceholderText(QStringLiteral("输入要显示在直播画面中的文字…"));
    captionTextEdit->setFixedHeight(74);
    connect(captionTextEdit, &QPlainTextEdit::textChanged, this, [this] {
        QString value = captionTextEdit->toPlainText();
        if (value.size() > 4096) {
            const QSignalBlocker blocked(captionTextEdit);
            value.truncate(4096);
            captionTextEdit->setPlainText(value);
            captionTextEdit->moveCursor(QTextCursor::End);
        }
        cfg.subtitleText = value;
        cfg.save();
        refreshSubtitlePreview();
    });
    textLayout->addWidget(captionTextEdit);
    page->addWidget(text);
    page->addStretch();
    return scroll;
}

QWidget *MainWindow::makePlayer() {
    QVBoxLayout *page;
    auto *scroll = scrollPage(page);
    page->addWidget(heading(QStringLiteral("WORKSPACE / PLAYBACK"), QStringLiteral("连接与播放"),
                            QStringLiteral("配置 OBS 推流，然后复制 HLS 或 WebRTC 播放地址。")));
    const auto address = [this](QVBoxLayout *layout, const QString &title, const QString &description,
                                bool secret = false) {
        auto *field = line();
        field->setReadOnly(true);
        if (secret) field->setEchoMode(QLineEdit::Password);
        auto *group = new QWidget;
        auto *row = new QHBoxLayout(group);
        row->setContentsMargins(0, 0, 0, 0);
        row->addWidget(field, 1);
        auto *copy = button(QStringLiteral("复制"));
        connect(copy, &QPushButton::clicked, this, [this, field, title] { copyToClipboard(field->text(), title); });
        row->addWidget(copy);
        field->setAccessibleName(title);
        layout->addWidget(detailsLine(title, description, group));
        group->setMinimumWidth(383);
        return field;
    };
    QVBoxLayout *ingress;
    auto *source = card(QStringLiteral("OBS 推流"), QStringLiteral("在 OBS 的「设置 → 推流」中选择「自定义」。"), ingress);
    playbackPushAddress = address(ingress, QStringLiteral("RTMP 服务器"), QStringLiteral("填入 OBS 的服务器地址"));
    streamKeyField = address(ingress, QStringLiteral("推流码"), QStringLiteral("仅用于 OBS，请勿分享"), true);
    auto *regen = button(QStringLiteral("生成新推流码"), "quiet");
    connect(regen, &QPushButton::clicked, this, &MainWindow::getStreamKey);
    ingress->addWidget(regen, 0, Qt::AlignLeft);
    page->addWidget(source);

    QVBoxLayout *egress;
    auto *play = card(QStringLiteral("播放地址"), QStringLiteral("其他设备可通过局域网访问。带字幕画面需要启动字幕转码。"), egress);
    playbackSource = new QComboBox;
    playbackSource->setMinimumHeight(36);
    playbackSource->addItems({QStringLiteral("OBS 原始画面"), QStringLiteral("带字幕画面")});
    connect(playbackSource, &QComboBox::currentIndexChanged, this, &MainWindow::updateUrls);
    egress->addWidget(detailsLine(QStringLiteral("画面来源"), {}, playbackSource));
    hlsAddress = address(egress, QStringLiteral("HLS"), QStringLiteral("适用于支持 HLS 的播放器"));
    webRtcAddress = address(egress, QStringLiteral("WebRTC"), QStringLiteral("可直接在浏览器中打开"));
    page->addWidget(play);
    page->addStretch();
    return scroll;
}

QWidget *MainWindow::makeDiagnostics() {
    auto *body = new QWidget;
    auto *layout = new QVBoxLayout(body);
    layout->setContentsMargins(28, 13, 28, 22);
    layout->setSpacing(14);
    layout->addWidget(heading(QStringLiteral("WORKSPACE / DIAGNOSTICS"), QStringLiteral("运行日志"),
                              QStringLiteral("每次启动保存独立日志。遇到异常时，可以将对应日志发给技术人员。")));
    logArea = new QPlainTextEdit;
    logArea->setObjectName("logArea");
    logArea->setReadOnly(true);
    logArea->setMaximumBlockCount(1200);
    layout->addWidget(logArea, 1);
    auto *tools = new QHBoxLayout;
    auto *directory = button(QStringLiteral("打开日志目录"), "primary");
    auto *current = button(QStringLiteral("打开当前日志"));
    auto *clear = button(QStringLiteral("清空显示"), "quiet");
    connect(directory, &QPushButton::clicked, this, [this] { QDesktopServices::openUrl(QUrl::fromLocalFile(logMgr->logDirectory())); });
    connect(current, &QPushButton::clicked, this, [this] { QDesktopServices::openUrl(QUrl::fromLocalFile(logMgr->currentLogFile())); });
    connect(clear, &QPushButton::clicked, logArea, &QPlainTextEdit::clear);
    tools->addWidget(directory);
    tools->addWidget(current);
    tools->addWidget(clear);
    tools->addStretch();
    layout->addLayout(tools);
    return body;
}

QWidget *MainWindow::makePreferences() {
    auto *body = new QWidget;
    auto *layout = new QVBoxLayout(body);
    layout->setContentsMargins(28, 13, 28, 10);
    layout->setSpacing(10);
    layout->addWidget(heading(QStringLiteral("WORKSPACE / SETTINGS"), QStringLiteral("设置"),
                              QStringLiteral("管理主题、直播参数、FRP 与配置备份。")));
    settingsTabs = new QTabWidget;
    settingsTabs->setObjectName("settingsTabs");
    settingsTabs->addTab(makeAppearance(), QStringLiteral("外观"));
    settingsTabs->addTab(makeStreamingSettings(), QStringLiteral("服务与编码"));
    settingsTabs->addTab(makeConnectionSettings(), QStringLiteral("FRP"));
    settingsTabs->addTab(makeFileSettings(), QStringLiteral("配置文件"));
    for (int i = 0; i < settingsTabs->count(); ++i) {
        auto *scroller = qobject_cast<QScrollArea *>(settingsTabs->widget(i));
        scroller->widget()->layout()->setContentsMargins(0, 13, 2, 12);
    }
    layout->addWidget(settingsTabs, 1);
    return body;
}

QWidget *MainWindow::makeAppearance() {
    QVBoxLayout *page;
    auto *scroll = scrollPage(page);
    QVBoxLayout *themeLayout;
    auto *choices = card(QStringLiteral("颜色主题"), QStringLiteral("随时切换，选择会在下次启动时保留。"), themeLayout);
    auto *options = new QHBoxLayout;
    options->setSpacing(10);
    lightTheme = button(QStringLiteral("浅色\n冰蓝底色 · 明亮清爽"));
    darkTheme = button(QStringLiteral("深色\n深海蓝底色 · 柔和低光"));
    auto *themes = new QButtonGroup(this);
    for (auto *choice : {lightTheme, darkTheme}) {
        choice->setObjectName("themeChoice");
        choice->setCheckable(true);
        choice->setMinimumHeight(66);
        themes->addButton(choice);
        options->addWidget(choice, 1);
    }
    connect(lightTheme, &QPushButton::clicked, this, [this] { setTheme(false); });
    connect(darkTheme, &QPushButton::clicked, this, [this] { setTheme(true); });
    themeLayout->addLayout(options);
    page->addWidget(choices);
    QVBoxLayout *motion;
    auto *animation = card(QStringLiteral("动态效果"), QStringLiteral("开屏水滴、页面过渡以及主题切换的回弹效果。"), motion);
    motionBox = new QCheckBox(QStringLiteral("启用界面动画"));
    connect(motionBox, &QCheckBox::toggled, this, [this](bool enabled) {
        cfg.animations = enabled;
        cfg.save();
        if (!enabled) stopArrival();
    });
    motion->addWidget(motionBox);
    page->addWidget(animation);
    page->addStretch();
    return scroll;
}

QWidget *MainWindow::makeStreamingSettings() {
    QVBoxLayout *page;
    auto *scroll = scrollPage(page);
    QVBoxLayout *ports;
    auto *portCard = card(QStringLiteral("直播服务"), QStringLiteral("停止直播服务后，才可应用流名称和端口。"), ports);
    streamNameEdit = line(cfg.streamName, QStringLiteral("英文字母、数字、下划线或短横线"));
    streamNameEdit->setMaxLength(48);
    streamNameEdit->setMinimumWidth(232);
    ports->addWidget(detailsLine(QStringLiteral("流名称"), {}, streamNameEdit));
    const auto port = [this, ports](const QString &name, int value) {
        auto *control = spin(value, 1024, 65535);
        ports->addWidget(detailsLine(name, {}, control));
        return control;
    };
    rtmpPortEdit = port(QStringLiteral("RTMP"), cfg.rtmpPort);
    hlsPortEdit = port(QStringLiteral("HLS"), cfg.hlsPort);
    apiPortEdit = port(QStringLiteral("本机管理 API"), cfg.apiPort);
    webRtcPortEdit = port(QStringLiteral("WebRTC"), cfg.webRtcPort);
    icePortEdit = port(QStringLiteral("ICE UDP"), cfg.icePort);
    auto *applyPorts = button(QStringLiteral("应用服务设置"), "primary");
    connect(applyPorts, &QPushButton::clicked, this, [this] {
        if (procMgr->active(ProcessManager::Engine)) {
            QMessageBox::information(this, QStringLiteral("服务正在运行"), QStringLiteral("请先停止直播服务。"));
            return;
        }
        Config draft = cfg;
        draft.streamName = streamNameEdit->text().trimmed();
        draft.rtmpPort = rtmpPortEdit->value();
        draft.hlsPort = hlsPortEdit->value();
        draft.apiPort = apiPortEdit->value();
        draft.webRtcPort = webRtcPortEdit->value();
        draft.icePort = icePortEdit->value();
        const QString error = draft.validate();
        if (!error.isEmpty()) { QMessageBox::warning(this, QStringLiteral("服务设置有误"), error); return; }
        cfg = draft;
        cfg.save();
        updateUrls();
        showNotice(QStringLiteral("服务设置已保存"));
    });
    ports->addWidget(applyPorts, 0, Qt::AlignLeft);
    page->addWidget(portCard);

    QVBoxLayout *encoding;
    auto *encodingCard = card(QStringLiteral("字幕视频编码"), QStringLiteral("设置将在下次启动字幕转码时应用。"), encoding);
    bitrateEdit = spin(cfg.videoBitrate, 500, 50000, " kb/s");
    presetCombo = new QComboBox;
    presetCombo->setMinimumHeight(36);
    presetCombo->setMinimumWidth(125);
    presetCombo->addItems({"ultrafast", "veryfast", "fast", "medium"});
    encoding->addWidget(detailsLine(QStringLiteral("视频码率"), {}, bitrateEdit));
    encoding->addWidget(detailsLine(QStringLiteral("编码预设"), {}, presetCombo));
    auto *save = button(QStringLiteral("保存编码设置"), "primary");
    connect(save, &QPushButton::clicked, this, [this] {
        cfg.videoBitrate = bitrateEdit->value();
        cfg.encoderPreset = presetCombo->currentText();
        cfg.save();
        showNotice(QStringLiteral("编码设置已保存"));
    });
    encoding->addWidget(save, 0, Qt::AlignLeft);
    page->addWidget(encodingCard);
    page->addStretch();
    return scroll;
}

QWidget *MainWindow::makeConnectionSettings() {
    QVBoxLayout *page;
    auto *scroll = scrollPage(page);
    QVBoxLayout *connection;
    auto *box = card(QStringLiteral("FRP 内网穿透"), QStringLiteral("可选。使用你自己的 FRP 服务与 frpc.toml。"), connection);
    auto *row = new QHBoxLayout;
    frpPathEdit = line(cfg.frpConfigPath, QStringLiteral("选择 frpc.toml"));
    frpPathEdit->setReadOnly(true);
    frpPathEdit->setAccessibleName(QStringLiteral("FRP 配置路径"));
    row->addWidget(frpPathEdit, 1);
    auto *browse = button(QStringLiteral("选择文件"));
    row->addWidget(browse);
    connect(browse, &QPushButton::clicked, this, &MainWindow::browseFrpConfig);
    connection->addLayout(row);
    auto *actions = new QHBoxLayout;
    frpStartButton = button(QStringLiteral("连接 FRP"), "primary");
    frpStopButton = button(QStringLiteral("断开"));
    frpStopButton->setEnabled(false);
    actions->addWidget(frpStartButton);
    actions->addWidget(frpStopButton);
    actions->addStretch();
    connection->addLayout(actions);
    connect(frpStartButton, &QPushButton::clicked, this, &MainWindow::startFrp);
    connect(frpStopButton, &QPushButton::clicked, this, &MainWindow::stopFrp);
    page->addWidget(box);
    page->addStretch();
    return scroll;
}

QWidget *MainWindow::makeFileSettings() {
    QVBoxLayout *page;
    auto *scroll = scrollPage(page);
    QVBoxLayout *backup;
    auto *files = card(QStringLiteral("导入与导出"), QStringLiteral("配置文件包含推流码和本机文件路径，请妥善保存。"), backup);
    auto *row = new QHBoxLayout;
    auto *import = button(QStringLiteral("导入配置"), "primary");
    auto *exportButton = button(QStringLiteral("导出配置"));
    row->addWidget(import);
    row->addWidget(exportButton);
    row->addStretch();
    backup->addLayout(row);
    connect(import, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("导入配置"), QDir::homePath(), "JSON (*.json)");
        if (path.isEmpty()) return;
        const bool oldTheme = cfg.darkTheme;
        if (importConfig(path)) {
            applyConfiguration();
            updateUrls();
            if (oldTheme != cfg.darkTheme) { applyTheme(cfg.darkTheme); animateArrival(true); }
            showNotice(QStringLiteral("配置已导入"));
        }
    });
    connect(exportButton, &QPushButton::clicked, this, [this] {
        QString path = QFileDialog::getSaveFileName(this, QStringLiteral("导出配置"), QDir::home().filePath("ylive-config.json"), "JSON (*.json)");
        if (path.isEmpty()) return;
        if (QFileInfo(path).suffix().isEmpty()) path += ".json";
        if (exportConfig(path)) showNotice(QStringLiteral("配置已导出"));
        else QMessageBox::warning(this, QStringLiteral("导出失败"), QStringLiteral("无法写入所选文件。"));
    });
    page->addWidget(files);
    QVBoxLayout *storage;
    auto *data = card(QStringLiteral("本机数据"), AppPaths::data(), storage);
    auto *browse = button(QStringLiteral("打开数据目录"));
    connect(browse, &QPushButton::clicked, this, [] { QDesktopServices::openUrl(QUrl::fromLocalFile(AppPaths::data())); });
    storage->addWidget(browse, 0, Qt::AlignLeft);
    page->addWidget(data);
    page->addStretch();
    return scroll;
}

void MainWindow::navigate(Page page, bool motion) {
    const bool changed = pages->currentIndex() != int(page);
    if (changed) stopArrival();
    pages->setCurrentIndex(int(page));
    navigation.value(int(page))->setChecked(true);
    if (changed && motion) animateArrival(false);
}

void MainWindow::showWorkspace() {
    show();
    setFocus(Qt::OtherFocusReason);
    animateArrival(true);
    if (previousCrash) QTimer::singleShot(720, this, [this] {
        QMessageBox notice(QMessageBox::Warning, QStringLiteral("发现上次运行异常"),
            QStringLiteral("Y Live 上次没有正常退出。请尝试将日志文件发送给技术人员查看。"), QMessageBox::NoButton, this);
        auto *open = notice.addButton(QStringLiteral("打开日志目录"), QMessageBox::ActionRole);
        notice.addButton(QStringLiteral("忽略"), QMessageBox::RejectRole);
        notice.exec();
        if (notice.clickedButton() == open) QDesktopServices::openUrl(QUrl::fromLocalFile(logMgr->logDirectory()));
    });
}

void MainWindow::stopArrival() {
    if (arrival) { arrival->stop(); arrival->deleteLater(); arrival = nullptr; }
    for (const auto &widget : animatedWidgets) if (widget) widget->setGraphicsEffect(nullptr);
    animatedWidgets.clear();
}

void MainWindow::animateArrival(bool wholeWindow) {
    stopArrival();
    if (!cfg.animations || !isVisible()) return;
    auto *group = new QParallelAnimationGroup(this);
    arrival = group;
    QList<QWidget *> sections;
    if (wholeWindow) sections << titleBar << navBar;
    auto *current = pages->currentWidget();
    if (auto *pageScroll = qobject_cast<QScrollArea *>(current)) {
        auto *body = pageScroll->widget();
        for (auto *widget : body->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
            if (widget->isVisible()) sections << widget;
    } else {
        sections << current;
    }
    if (wholeWindow) sections << footer;
    for (int i = 0; i < sections.size(); ++i) {
        auto *section = sections[i];
        auto *effect = new ArrivalEffect(section);
        section->setGraphicsEffect(effect);
        animatedWidgets.append(section);
        auto *sequence = new QSequentialAnimationGroup(group);
        sequence->addPause(qMin(i * 28, 200));
        auto *animation = new QVariantAnimation(sequence);
        animation->setDuration(475);
        animation->setStartValue(0.0);
        animation->setEndValue(1.0);
        connect(animation, &QVariantAnimation::valueChanged, effect, [effect](const QVariant &v) { effect->setProgress(v.toReal()); });
        sequence->addAnimation(animation);
        group->addAnimation(sequence);
    }
    connect(group, &QAbstractAnimation::finished, this, &MainWindow::stopArrival);
    group->start();
}

void MainWindow::applyTheme(bool dark) {
    const auto colors = Ui::theme(dark);
    QPalette palette = QApplication::style()->standardPalette();
    palette.setColor(QPalette::Window, colors.window);
    palette.setColor(QPalette::Base, colors.raised);
    palette.setColor(QPalette::AlternateBase, colors.surface);
    palette.setColor(QPalette::WindowText, colors.text);
    palette.setColor(QPalette::Text, colors.text);
    palette.setColor(QPalette::Button, colors.surface);
    palette.setColor(QPalette::ButtonText, colors.text);
    palette.setColor(QPalette::PlaceholderText, colors.muted);
    palette.setColor(QPalette::Highlight, colors.primary);
    palette.setColor(QPalette::HighlightedText, Qt::white);
    palette.setColor(QPalette::Disabled, QPalette::Text, colors.muted);
    QApplication::setPalette(palette);
    qApp->setStyleSheet(Ui::stylesheet(dark));
    auto *wave = findChild<QWidget *>("waveMark");
    wave->setProperty("dark", dark);
    wave->update();
    updateThemeSelection();
    refreshSubtitlePreview();
}

void MainWindow::setTheme(bool dark) {
    if (cfg.darkTheme == dark) return;
    stopArrival();
    cfg.darkTheme = dark;
    cfg.save();
    applyTheme(dark);
    animateArrival(true);
}

void MainWindow::updateThemeSelection() {
    (cfg.darkTheme ? darkTheme : lightTheme)->setChecked(true);
}

void MainWindow::showNotice(const QString &message) {
    footerNotice->setText(message);
    noticeTimer->start(2400);
}

void MainWindow::updateWindowChrome() {
    if (!shell || !centralWidget()) return;
    const bool large = isMaximized() || isFullScreen();
    const int padding = large ? 0 : 7;
    centralWidget()->layout()->setContentsMargins(padding, padding, padding, padding);
    shell->setProperty("maximized", large);
    refreshStyle(shell);
    const QString name = large ? QStringLiteral("还原窗口") : QStringLiteral("最大化");
    maximizeButton->setText(large ? QStringLiteral("❐") : QStringLiteral("□"));
    maximizeButton->setAccessibleName(name);
    maximizeButton->setToolTip(name);
}

void MainWindow::toggleMaximized() { if (isMaximized()) showNormal(); else showMaximized(); }

void MainWindow::changeEvent(QEvent *event) {
    QMainWindow::changeEvent(event);
    if (event->type() == QEvent::WindowStateChange) { stopArrival(); updateWindowChrome(); }
}

bool MainWindow::eventFilter(QObject *object, QEvent *event) {
    if (object == titleBar && (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonDblClick)) {
        auto *mouse = static_cast<QMouseEvent *>(event);
        if (mouse->button() == Qt::LeftButton) {
            if (event->type() == QEvent::MouseButtonDblClick) { toggleMaximized(); return true; }
            if (windowHandle() && windowHandle()->startSystemMove()) return true;
        }
    }
    if (object == centralWidget() && !isMaximized() && !isFullScreen() &&
        (event->type() == QEvent::MouseMove || event->type() == QEvent::MouseButtonPress)) {
        auto *mouse = static_cast<QMouseEvent *>(event);
        const QPoint point = mouse->position().toPoint();
        Qt::Edges edges;
        if (point.x() < 7) edges |= Qt::LeftEdge;
        else if (point.x() >= width() - 7) edges |= Qt::RightEdge;
        if (point.y() < 7) edges |= Qt::TopEdge;
        else if (point.y() >= height() - 7) edges |= Qt::BottomEdge;
        if (event->type() == QEvent::MouseButtonPress && mouse->button() == Qt::LeftButton && edges && windowHandle())
            return windowHandle()->startSystemResize(edges);
        if (event->type() == QEvent::MouseMove) {
            const bool horizontal = edges.testFlag(Qt::LeftEdge) || edges.testFlag(Qt::RightEdge);
            const bool vertical = edges.testFlag(Qt::TopEdge) || edges.testFlag(Qt::BottomEdge);
            if (horizontal && vertical) centralWidget()->setCursor(edges == (Qt::TopEdge | Qt::LeftEdge) || edges == (Qt::BottomEdge | Qt::RightEdge) ? Qt::SizeFDiagCursor : Qt::SizeBDiagCursor);
            else if (horizontal || vertical) centralWidget()->setCursor(horizontal ? Qt::SizeHorCursor : Qt::SizeVerCursor);
            else centralWidget()->unsetCursor();
        }
    }
    return QMainWindow::eventFilter(object, event);
}


bool MainWindow::smokeTest(const QString &screenshots) {
    const QString names[]{"overview", "captions", "playback", "logs", "settings"};
    if (!screenshots.isEmpty() && !QDir().mkpath(screenshots)) return false;
    if (!screenshots.isEmpty()) {
        const QString address = "192.0.2.10";
        for (QLineEdit *field : {pushAddress, playbackPushAddress, hlsAddress, webRtcAddress}) {
            auto url = QUrl(field->text());
            url.setHost(address);
            url.setPath(url.path().replace(cfg.streamKey, "preview"));
            field->setText(url.toString());
            field->setCursorPosition(0);
        }
        streamKeyField->setText("0123456789abcdef0123456789abcdef");
    }
    for (bool dark : {false, true}) {
        cfg.darkTheme = dark;
        applyTheme(dark);
        for (int page = 0; page < PageCount; ++page) {
            navigate(Page(page), false);
            if (page == Preferences) settingsTabs->setCurrentIndex(Appearance);
            QApplication::processEvents();
            auto image = grab();
            if (image.isNull() || image.width() < 100 || image.height() < 100) return false;
            if (!screenshots.isEmpty() && !image.save(QDir(screenshots).filePath(names[page] + (dark ? "-dark.png" : "-light.png"))))
                return false;
        }
        for (int index = Streaming; index <= Files; ++index) {
            settingsTabs->setCurrentIndex(index);
            QApplication::processEvents();
            if (settingsTabs->currentWidget()->grab().isNull()) return false;
        }
    }
    return true;
}
