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
#include <QLinearGradient>
#include <QGridLayout>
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
#include <QRegularExpressionValidator>
#include <QScrollArea>
#include <QSequentialAnimationGroup>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStyle>
#include <QListWidget>
#include <QTcpServer>
#include <QTemporaryDir>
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

class ArrivalEffect final : public QGraphicsEffect {
public:
    ArrivalEffect(QWidget *parent, bool vertical, int direction)
        : QGraphicsEffect(parent), vertical(vertical), direction(direction) {}
    void setProgress(qreal progress) { value = progress; update(); }
protected:
    QRectF boundingRectFor(const QRectF &rect) const override {
        return rect.adjusted(-24, -34, 24, 10);
    }
    void draw(QPainter *painter) override {
        const qreal fade = QEasingCurve(QEasingCurve::OutCubic).valueForProgress(qMin(1., double(value) * 2.7));
        const qreal spring = QEasingCurve(QEasingCurve::OutBack).valueForProgress(value);
        painter->save();
        painter->translate(vertical ? 0. : 16 * direction * (1 - fade), (vertical ? -26 : -13) * (1 - spring));
        painter->setOpacity(painter->opacity() * fade);
        drawSource(painter);
        painter->restore();
    }
private:
    bool vertical;
    int direction;
    qreal value = 0;
};

class BroadcastArt final : public QWidget {
public:
    BroadcastArt() { setFixedSize(218, 112); }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QPointF center(width() - 85, height() / 2.0);
        for (int radius : {19, 30, 41, 52}) {
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(QColor(83, 163, 250, 136 - radius), 1.3));
            painter.drawEllipse(center, radius, radius);
        }
        QLinearGradient signal(center.x() - 73, center.y(), center.x() + 47, center.y());
        signal.setColorAt(0, QColor(81, 165, 255, 0));
        signal.setColorAt(0.45, QColor(81, 165, 255));
        signal.setColorAt(1, QColor(54, 204, 238));
        QPainterPath pulse;
        const auto point = [center](qreal x, qreal y) { return center + QPointF(x, y); };
        pulse.moveTo(point(-83, 0));
        pulse.lineTo(point(-30, 0));
        pulse.lineTo(point(-18, -12));
        pulse.lineTo(point(-7, 16));
        pulse.lineTo(point(4, -9));
        pulse.lineTo(point(14, 0));
        pulse.lineTo(point(49, 0));
        painter.setPen(QPen(QBrush(signal), 2.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.drawPath(pulse);
    }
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

QWidget *MainWindow::heading(const QString &title, const QString &subtitle) {
    auto *widget = new QWidget;
    auto *layout = new QVBoxLayout(widget);
    layout->setContentsMargins(0, 0, 0, 2);
    layout->setSpacing(4);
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
    titleBar->setFixedHeight(62);
    auto *title = new QHBoxLayout(titleBar);
    title->setContentsMargins(24, 0, 12, 0);
    title->setSpacing(7);
    auto *mark = label({});
    mark->setPixmap(Ui::logo().pixmap(QSize(34, 34), devicePixelRatioF()));
    mark->setAttribute(Qt::WA_TransparentForMouseEvents);
    title->addWidget(mark);
    auto *brand = label(QStringLiteral("YLive"), "brand");
    brand->setAttribute(Qt::WA_TransparentForMouseEvents);
    title->addWidget(brand);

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
    nav->setContentsMargins(24, 0, 8, 0);
    nav->setSpacing(5);
    auto *navGroup = new QButtonGroup(this);
    const QString names[]{QStringLiteral("直播"), QStringLiteral("字幕"), QStringLiteral("播放"),
                          QStringLiteral("日志"), QStringLiteral("设置")};
    for (int i = 0; i < PageCount; ++i) {
        auto *control = button(names[i]);
        control->setObjectName("navButton");
        control->setCheckable(true);
        control->setMinimumSize(84, 39);
        control->setIconSize(QSize(19, 19));
        navGroup->addButton(control, i);
        nav->addWidget(control);
        navigation.insert(i, control);
    }
    nav->addStretch();
    connect(navGroup, &QButtonGroup::idClicked, this, [this](int page) { navigate(Page(page)); });
    title->insertWidget(2, navBar, 1);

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
    footer->setFixedHeight(72);
    auto *bottom = new QHBoxLayout(footer);
    bottom->setContentsMargins(27, 0, 26, 0);
    bottom->setSpacing(11);
    footerStatus = label({}, "footerText");
    footerNotice = label({}, "micro");
    footerNotice->setWordWrap(false);
    auto *footerDetails = new QWidget;
    auto *footerInfo = new QVBoxLayout(footerDetails);
    footerInfo->setContentsMargins(0, 0, 0, 0);
    footerInfo->setSpacing(3);
    footerInfo->addWidget(footerStatus);
    auto *version = label(QStringLiteral("YLive %1").arg(QCoreApplication::applicationVersion()), "versionText");
    version->setWordWrap(false);
    footerInfo->addWidget(version);
    bottom->addWidget(footerDetails, 0, Qt::AlignVCenter);
    bottom->addStretch();
    bottom->addWidget(footerNotice);
    bottom->addWidget(startButton);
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
    page->setContentsMargins(28, 22, 28, 20);
    page->setSpacing(16);

    auto *hero = new QFrame;
    hero->setObjectName("broadcastHeader");
    auto *heroLayout = new QHBoxLayout(hero);
    heroLayout->setContentsMargins(24, 12, 16, 12);
    auto *heroCopy = new QVBoxLayout;
    heroCopy->setSpacing(5);
    heroCopy->addStretch();
    heroCopy->addWidget(label(QStringLiteral("直播控制台"), "broadcastTitle"));
    heroCopy->addWidget(label(QStringLiteral("启动服务后，在 OBS 填写服务器地址和推流码。"), "muted"));
    auto *status = new QHBoxLayout;
    status->setSpacing(7);
    serverStatus = label({}, "pill");
    obsStatus = label({}, "pill");
    status->addWidget(serverStatus);
    status->addWidget(obsStatus);
    status->addStretch();
    heroCopy->addSpacing(4);
    heroCopy->addLayout(status);
    heroCopy->addStretch();
    heroLayout->addLayout(heroCopy, 1);
    heroLayout->addWidget(new BroadcastArt, 0, Qt::AlignVCenter);
    page->addWidget(hero);

    auto *middle = new QHBoxLayout;
    middle->setSpacing(16);
    QVBoxLayout *live;
    auto *liveCard = card(QStringLiteral("OBS 推流"), {}, live);
    live->addWidget(label(QStringLiteral("服务器地址"), "fieldTitle"));

    startButton = button(QStringLiteral("启动直播服务"), "primary");
    startButton->setObjectName("launchButton");
    startButton->setMinimumSize(215, 47);
    transcodeButton = button(QStringLiteral("启动字幕转码"));
    connect(startButton, &QPushButton::clicked, this, [this] {
        if (engineRunning || engineStarting) stopRtmp();
        else startRtmp();
    });
    connect(transcodeButton, &QPushButton::clicked, this, [this] { if (transcoding) stopTranscode(); else startTranscode(); });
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
    auto *copyKey = button(QStringLiteral("复制推流码"));
    auto *play = button(QStringLiteral("查看播放地址"), "quiet");
    connect(copyKey, &QPushButton::clicked, this, [this] { copyToClipboard(cfg.streamKey, QStringLiteral("推流码")); });
    connect(play, &QPushButton::clicked, this, [this] { navigate(Player); });
    liveLinks->addWidget(copyKey);
    liveLinks->addWidget(play);
    liveLinks->addWidget(transcodeButton);
    liveLinks->addStretch();
    live->addLayout(liveLinks);
    live->addStretch();
    middle->addWidget(liveCard, 5);

    QVBoxLayout *health;
    auto *healthCard = card(QStringLiteral("组件状态"), {}, health);
    const auto healthRow = [this, health](const QString &name) {
        auto *row = new QHBoxLayout;
        auto *value = label(QStringLiteral("检查中"), "pill");
        row->addWidget(label(name, "fieldTitle"), 1);
        row->addWidget(value);
        health->addLayout(row);
        return value;
    };
    engineHealth = healthRow(QStringLiteral("ZLMediaKit"));
    encoderHealth = healthRow(QStringLiteral("GStreamer"));
    tunnelHealth = healthRow(QStringLiteral("FRP"));
    health->addStretch();
    auto *recheck = button(QStringLiteral("重新检测"), "quiet");
    connect(recheck, &QPushButton::clicked, this, &MainWindow::checkDependencies);
    health->addWidget(recheck, 0, Qt::AlignLeft);
    middle->addWidget(healthCard, 3);
    page->addLayout(middle);
    page->addStretch();
    return scroll;
}

QWidget *MainWindow::makeCaptions() {
    QVBoxLayout *page;
    auto *scroll = scrollPage(page);
    page->addWidget(heading(QStringLiteral("直播字幕"),
                            QStringLiteral("预览字幕样式。更改会在下次启动字幕转码时应用。")));
    auto *columns = new QHBoxLayout;
    columns->setSpacing(14);
    QVBoxLayout *preview;
    auto *previewCard = card(QStringLiteral("画面预览"), {}, preview);
    auto *scene = new QFrame;
    scene->setObjectName("subtitleScene");
    scene->setMinimumHeight(178);
    auto *sceneLayout = new QVBoxLayout(scene);
    sceneLayout->setContentsMargins(16, 14, 16, 13);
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
    page->addWidget(heading(QStringLiteral("连接与播放"),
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
    auto *keyActions = new QHBoxLayout;
    keyActions->setSpacing(8);
    auto *custom = button(QStringLiteral("自定义推流码"));
    auto *regen = button(QStringLiteral("生成新推流码"), "quiet");
    connect(custom, &QPushButton::clicked, this, [this] { changeStreamKey(false); });
    connect(regen, &QPushButton::clicked, this, [this] { changeStreamKey(true); });
    keyActions->addWidget(custom);
    keyActions->addWidget(regen);
    keyActions->addStretch();
    ingress->addLayout(keyActions);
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
    layout->addWidget(heading(QStringLiteral("运行日志"),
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
    auto *layout = new QHBoxLayout(body);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    auto *sidebar = new QWidget;
    sidebar->setObjectName("settingsSidebar");
    sidebar->setFixedWidth(164);
    auto *sidebarLayout = new QVBoxLayout(sidebar);
    sidebarLayout->setContentsMargins(14, 18, 14, 12);
    sidebarLayout->setSpacing(12);
    sidebarLayout->addWidget(label(QStringLiteral("设置"), "cardTitle"));
    settingsNavigation = new QListWidget;
    settingsNavigation->setObjectName("settingsNavigation");
    settingsNavigation->setAccessibleName(QStringLiteral("设置分类"));
    settingsNavigation->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    settingsNavigation->addItems({QStringLiteral("外观"), QStringLiteral("服务与编码"),
                                  QStringLiteral("FRP"), QStringLiteral("配置文件")});
    sidebarLayout->addWidget(settingsNavigation, 1);
    settingsPages = new QStackedWidget;
    settingsPages->addWidget(makeAppearance());
    settingsPages->addWidget(makeStreamingSettings());
    settingsPages->addWidget(makeConnectionSettings());
    settingsPages->addWidget(makeFileSettings());
    connect(settingsNavigation, &QListWidget::currentRowChanged, this, [this](int index) {
        if (index < 0) return;
        const int previous = settingsPages->currentIndex();
        settingsPages->setCurrentIndex(index);
        if (index != previous && pages->currentIndex() == Preferences) animateArrival(false, index > previous ? 1 : -1);
    });
    settingsNavigation->setCurrentRow(Appearance);
    layout->addWidget(sidebar);
    layout->addWidget(settingsPages, 1);
    return body;
}

QWidget *MainWindow::makeAppearance() {
    QVBoxLayout *page;
    auto *scroll = scrollPage(page);
    QVBoxLayout *themeLayout;
    auto *choices = card(QStringLiteral("颜色主题"), QStringLiteral("随时切换，选择会在下次启动时保留。"), themeLayout);
    auto *options = new QHBoxLayout;
    options->setSpacing(10);
    lightTheme = button(QStringLiteral("浅色"));
    darkTheme = button(QStringLiteral("深色"));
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
    auto *animation = card(QStringLiteral("动态效果"), QStringLiteral("开屏标志动画、页面滑入以及主题切换时的回弹效果。"), motion);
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
    auto *portCard = card(QStringLiteral("直播服务"), QStringLiteral("绿色端口已预留。停止直播服务后可修改协议开关和端口。"), ports);
    streamNameEdit = line(cfg.streamName, QStringLiteral("英文字母、数字、下划线或短横线"));
    streamNameEdit->setMaxLength(48);
    streamNameEdit->setMinimumWidth(232);
    ports->addWidget(detailsLine(QStringLiteral("流名称"), {}, streamNameEdit));
    portCheckTimer = new QTimer(this);
    portCheckTimer->setSingleShot(true);
    portCheckTimer->setInterval(300);
    connect(portCheckTimer, &QTimer::timeout, this, [this] { refreshPortReservations(); });
    const QString names[]{QStringLiteral("RTMP · TCP"), QStringLiteral("HLS · TCP"),
        QStringLiteral("本机管理 API · TCP"), QStringLiteral("WebRTC · TCP"), QStringLiteral("ICE · UDP")};
    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(20);
    grid->setVerticalSpacing(8);
    for (std::size_t i = 0; i < portFields.size(); ++i) {
        auto &field = portFields[i];
        auto *group = new QWidget;
        auto *layout = new QVBoxLayout(group);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(4);
        field.input = line(QString::number(cfg.*field.setting), QStringLiteral("1024–65535"));
        field.input->setAccessibleName(names[i]);
        field.input->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]{0,5}"), field.input));
        field.input->setMaximumWidth(145);
        field.status = label({}, "portStatus");
        field.status->setMinimumHeight(25);
        auto *name = label(names[i], "fieldTitle");
        name->setBuddy(field.input);
        layout->addWidget(name);
        if (field.transport == PortTransport::Tcp) {
            field.toggle = new QCheckBox(QStringLiteral("启用"));
            layout->addWidget(field.toggle);
            connect(field.toggle, &QCheckBox::toggled, this, [this, &field](bool checked) {
                cfg.*field.enabled = checked;
                if (checked && !cfg.validate().isEmpty()) {
                    const QString error = cfg.validate();
                    cfg.*field.enabled = false;
                    const QSignalBlocker blocker(field.toggle);
                    field.toggle->setChecked(false);
                    showNotice(error);
                    return;
                }
                cfg.save();
                refreshPortReservations();
                updateUrls();
                updateStatus();
            });
        } else {
            layout->addWidget(label(QStringLiteral("跟随 WebRTC")));
        }
        layout->addWidget(field.input);
        layout->addWidget(field.status);
        layout->addStretch();
        grid->addWidget(group, int(i / 3), int(i % 3));
        connect(field.input, &QLineEdit::textChanged, this, [this, status = field.status] {
            ++portCheckRevision;
            status->setText(QStringLiteral("正在检测端口…"));
            status->setProperty("tone", "pending");
            refreshStyle(status);
            applyPorts->setEnabled(false);
            portCheckTimer->start();
        });
    }
    for (int col = 0; col < 3; ++col) grid->setColumnStretch(col, 1);
    ports->addLayout(grid);
    applyPorts = button(QStringLiteral("应用服务设置"), "primary");
    connect(applyPorts, &QPushButton::clicked, this, [this] {
        if (procMgr->active(ProcessManager::Engine) || !refreshPortReservations()) return;
        Config draft = cfg;
        draft.streamName = streamNameEdit->text().trimmed();
        for (const auto &field : portFields) {
            if (draft.*field.enabled) draft.*field.setting = field.input->text().toInt();
        }
        const QString error = draft.validate();
        if (!error.isEmpty()) { QMessageBox::warning(this, QStringLiteral("服务设置有误"), error); return; }
        cfg = draft;
        cfg.save();
        refreshPortReservations();
        updateUrls();
        showNotice(QStringLiteral("服务设置已保存"));
    });
    auto *portActions = new QHBoxLayout;
    auto *retry = button(QStringLiteral("重新检测"));
    connect(retry, &QPushButton::clicked, this, [this] { refreshPortReservations(); });
    portActions->addWidget(applyPorts);
    portActions->addWidget(retry);
    portActions->addStretch();
    ports->addLayout(portActions);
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
    auto *box = card(QStringLiteral("FRP 内网穿透"), QStringLiteral("使用内置 FRP 客户端，选择与你的 FRP 服务匹配的 frpc.toml。"), connection);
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
    auto *files = card(QStringLiteral("导入与导出"), QStringLiteral("备份包含推流码及所选 FRP 配置的内容，请妥善保存。"), backup);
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
        QString error;
        if (exportConfig(path, &error)) showNotice(QStringLiteral("配置已导出"));
        else QMessageBox::warning(this, QStringLiteral("导出失败"), error);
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
    const int previous = pages->currentIndex();
    const bool changed = previous != int(page);
    if (changed) stopArrival();
    pages->setCurrentIndex(int(page));
    startButton->setVisible(page == Home);
    navigation.value(int(page))->setChecked(true);
    updateNavigationIcons();
    if (changed && motion) animateArrival(false, int(page) > previous ? 1 : -1);
}

void MainWindow::updateNavigationIcons() {
    for (int index = 0; index < PageCount; ++index) {
        auto *control = navigation.value(index);
        const qreal scale = devicePixelRatioF();
        QPixmap image(QSize(20, 20) * scale);
        image.setDevicePixelRatio(scale);
        image.fill(Qt::transparent);
        QPainter paint(&image);
        paint.setRenderHint(QPainter::Antialiasing);
        paint.setPen(QPen(QColor(control->isChecked() ? "#16447b" : "#e5f2ff"), 1.55,
                          Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        switch (Page(index)) {
        case Home:
            paint.drawRoundedRect(QRectF(2.3, 3.7, 15.4, 12.6), 3, 3);
            paint.drawPolyline(QPolygonF{{4.9, 10.5}, {7.5, 10.5}, {9.1, 7.7},
                                         {11.2, 13.2}, {13.1, 10.5}, {15.1, 10.5}});
            break;
        case Captions:
            paint.drawRoundedRect(QRectF(2.4, 4.4, 15.2, 11.2), 2.8, 2.8);
            paint.drawLine(QPointF(5.6, 9.1), QPointF(14.4, 9.1));
            paint.drawLine(QPointF(5.6, 12), QPointF(11, 12));
            break;
        case Player:
            paint.drawRoundedRect(QRectF(2.4, 4.3, 15.2, 11.4), 3, 3);
            paint.drawPolygon(QPolygonF{{8.3, 7.5}, {12.9, 10}, {8.3, 12.5}});
            break;
        case Diagnostics:
            paint.drawRoundedRect(QRectF(4.5, 2.6, 11, 14.8), 2.4, 2.4);
            for (int y : {6, 10, 14}) paint.drawLine(QPointF(7.3, y), QPointF(12.7, y));
            break;
        case Preferences:
            for (int x : {5, 10, 15}) {
                const int y = x == 10 ? 12 : 8;
                paint.drawLine(QPointF(x, 3), QPointF(x, y - 2));
                paint.drawLine(QPointF(x, y + 2), QPointF(x, 17));
                paint.drawEllipse(QPointF(x, y), 1.7, 1.7);
            }
            break;
        case PageCount:
            break;
        }
        paint.end();
        control->setIcon(QIcon(image));
    }
}

void MainWindow::showWorkspace() {
    show();
    setFocus(Qt::OtherFocusReason);
    animateArrival(true);
    if (previousCrash) QTimer::singleShot(720, this, [this] {
        QMessageBox notice(QMessageBox::Warning, QStringLiteral("发现上次运行异常"),
            QStringLiteral("YLive 上次没有正常退出。请尝试将日志文件发送给技术人员查看。"), QMessageBox::NoButton, this);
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

void MainWindow::animateArrival(bool wholeWindow, int direction) {
    stopArrival();
    if (!cfg.animations || !isVisible()) return;
    auto *group = new QParallelAnimationGroup(this);
    arrival = group;
    QList<QWidget *> sections;
    if (wholeWindow) sections << titleBar;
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
        auto *effect = new ArrivalEffect(section, wholeWindow, direction);
        section->setGraphicsEffect(effect);
        animatedWidgets.append(section);
        auto *sequence = new QSequentialAnimationGroup(group);
        sequence->addPause(qMin(i * 25, 135));
        auto *animation = new QVariantAnimation(sequence);
        animation->setDuration(wholeWindow ? 475 : 340);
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
    updateNavigationIcons();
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
    titleBar->setProperty("maximized", large);
    refreshStyle(titleBar);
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
            url.setQuery(url.query().replace(cfg.streamKey, "preview"));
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
            if (page == Preferences) settingsNavigation->setCurrentRow(Appearance);
            QApplication::processEvents();
            auto image = grab();
            if (image.isNull() || image.width() < 100 || image.height() < 100) return false;
            if (!screenshots.isEmpty() && !image.save(QDir(screenshots).filePath(names[page] + (dark ? "-dark.png" : "-light.png"))))
                return false;
        }
        for (int index = Streaming; index <= Files; ++index) {
            settingsNavigation->setCurrentRow(index);
            QApplication::processEvents();
            const auto image = settingsPages->currentWidget()->grab();
            if (image.isNull()) return false;
            if (index == Streaming && !screenshots.isEmpty() &&
                !grab().save(QDir(screenshots).filePath(dark ? "ports-dark.png" : "ports-light.png"))) return false;
        }
    }
    QTcpServer occupied;
    if (!occupied.listen(QHostAddress::AnyIPv4)) return false;
    auto &rtmp = portFields.front();
    rtmp.input->setText(QString::number(occupied.serverPort()));
    if (refreshPortReservations() || applyPorts->isEnabled() ||
        rtmp.status->property("tone").toString() != "bad") return false;
    occupied.close();
    refreshPortReservations();
    if (rtmp.status->property("tone").toString() != "ok") return false;
    const auto stagedPort = rtmp.input->text().toUShort();
    if (occupied.listen(QHostAddress::AnyIPv4, stagedPort)) return false;
    rtmp.toggle->setChecked(false);
    if (!occupied.listen(QHostAddress::AnyIPv4, stagedPort) || !pushUrl().isEmpty()) return false;
    occupied.close();
    rtmp.toggle->setChecked(true);

    QTemporaryDir backup;
    if (!backup.isValid()) return false;
    const auto original = backup.filePath("original-frpc.toml");
    const QByteArray contents = "serverAddr = \"example.invalid\"\r\nserverPort = 7000\r\n";
    QFile file(original);
    if (!file.open(QIODevice::WriteOnly) || file.write(contents) != contents.size()) return false;
    file.close();
    cfg.frpConfigPath = original;
    const auto exported = backup.filePath("ylive.json");
    QString error;
    if (!exportConfig(exported, &error) || !file.remove() || !importConfig(exported)) return false;
    QFile restored(cfg.frpConfigPath);
    return cfg.frpConfigPath != original && restored.open(QIODevice::ReadOnly) && restored.readAll() == contents;
}
