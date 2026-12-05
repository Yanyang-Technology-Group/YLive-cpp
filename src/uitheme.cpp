#include "uitheme.h"

#include <QList>
#include <QPair>

Ui::Theme Ui::theme(bool dark) {
    if (dark) return {QColor("#111d30"), QColor("#18273d"), QColor("#132137"), QColor("#2c405b"),
        QColor("#eaf3ff"), QColor("#a3b7d0"), QColor("#9acbff"), QColor("#223e5e"), QColor("#2c425e"),
        QColor("#2466be"), QColor("#3075cf"), QColor("#1b3556"), QColor("#15273f"),
        QColor("#91d8bb"), QColor("#1c403c"), QColor("#f2cb8b"), QColor("#473b32")};
    return {QColor("#eef4fa"), QColor("#ffffff"), QColor("#f7faff"), QColor("#dbe7f4"),
        QColor("#172e49"), QColor("#506784"), QColor("#1d60af"), QColor("#e5f1ff"), QColor("#eaf3fd"),
        QColor("#236fc1"), QColor("#1960ac"), QColor("#e4f2ff"), QColor("#f7fbff"),
        QColor("#17664d"), QColor("#def2e9"), QColor("#80521a"), QColor("#f8eddb")};
}

QIcon Ui::logo() { return QIcon(QStringLiteral(":/brand/app-icon.png")); }

QString Ui::stylesheet(bool dark) {
    const auto c = theme(dark);
    QString css = QStringLiteral(R"CSS(
QWidget { color:@text; font-size:14px; }
QWidget#base, QWidget#titleBar, QWidget#footer, QWidget#pageBody,
QStackedWidget#pages, QScrollArea#pageScroll { background:transparent; border:0; }
QWidget#footer { background:@surface; border-top:1px solid @border; border-bottom-left-radius:14px; border-bottom-right-radius:14px; }
QWidget#navBar { background:transparent; border:0; }
QFrame#shell { background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 @window,stop:1 @raised); border:1px solid @border; border-radius:15px; }
QWidget#titleBar { background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 @chromeTop,stop:1 @chromeEnd); border-top-left-radius:14px; border-top-right-radius:14px; }
QWidget#titleBar[maximized="true"] { border-radius:0; }
QWidget#titleBar QLabel#brand, QWidget#titleBar QLabel#footerText { color:#ffffff; }
QFrame#shell[maximized="true"] { border:0; border-radius:0; }
QFrame#card { background:@surface; border:1px solid @border; border-radius:11px; }
QFrame#broadcastHeader { background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 @heroStart,stop:1 @heroEnd); border:1px solid @border; border-radius:13px; }
QLabel#broadcastTitle { font-size:30px; font-weight:700; }
QLabel#versionText { color:@muted; font-size:11px; }
QFrame#divider { background:@border; border:0; }
QLabel { background:transparent; }
QLabel#brand { font-size:19px; font-weight:700; }
QLabel#muted, QLabel#footerText { color:@muted; }
QLabel#footerText, QLabel#micro { font-size:12px; }
QLabel#micro { color:@blue; font-weight:700; }
QLabel#portStatus { font-size:12px; color:@muted; }
QLabel#portStatus[tone="ok"] { color:@success; }
QLabel#portStatus[tone="bad"] { color:@danger; }
QLabel#pageTitle { font-size:24px; font-weight:700; }
QLabel#cardTitle { font-size:16px; font-weight:700; }
QLabel#fieldTitle { font-size:14px; font-weight:600; }
QLabel#pill { background:@tint; color:@blue; border-radius:10px; padding:5px 9px; font-size:12px; font-weight:600; }
QLabel#pill[tone="ok"] { color:@success; background:@successTint; }
QLabel#pill[tone="warn"] { color:@warning; background:@warningTint; }
QWidget#subtitleScene { border-radius:17px; background:qlineargradient(x1:0,y1:0,x2:1,y2:1,stop:0 #253d60,stop:.55 #172843,stop:1 #101c30); }
QPushButton { background:@surface; border:1px solid @border; border-radius:10px; padding:6px 13px; font-weight:600; }
QPushButton:hover { background:@hover; }
QPushButton:pressed { background:@tint; }
QPushButton:focus { border-color:@blue; }
QPushButton:disabled { color:@muted; background:@raised; border-color:@border; }
QPushButton[role="primary"] { background:@primary; border-color:@primary; color:white; }
QPushButton[role="primary"]:hover { background:@primaryHover; }
QPushButton[role="primary"]:focus { border-color:#82baff; }
QPushButton#navButton, QPushButton[role="quiet"] { background:transparent; border:1px solid transparent; color:@muted; }
QPushButton#navButton { color:#edf6ff; padding:6px 12px; border-radius:8px; font-weight:700; }
QPushButton#navButton:hover, QPushButton[role="quiet"]:hover { background:@hover; color:@text; }
QPushButton#themeChoice:checked { background:@tint; color:@blue; border:1px solid @border; }
QPushButton#navButton:hover, QPushButton#navButton:focus { background:rgba(255,255,255,32); color:white; }
QPushButton#navButton:checked { background:#e6f3ff; color:#16447b; border:1px solid #eff7ff; }
QPushButton#launchButton { border-radius:11px; font-size:17px; font-weight:700; background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 @primary,stop:1 @chromeEnd); }
QPushButton#launchButton:hover { background:@primaryHover; }
QPushButton#launchButton:disabled { background:@raised; }
QPushButton[role="quiet"]:focus, QPushButton#themeChoice:focus { border-color:@blue; }
QPushButton#themeChoice { text-align:left; padding:10px 16px; }
QPushButton#windowButton, QPushButton#closeButton { background:transparent; color:white; border:1px solid transparent; padding:0; font-size:17px; }
QPushButton#windowButton:hover, QPushButton#windowButton:focus { background:rgba(255,255,255,48); color:white; }
QPushButton#closeButton:hover, QPushButton#closeButton:focus { background:#ab3e56; color:white; }
QLineEdit, QSpinBox, QComboBox, QPlainTextEdit { background:@raised; border:1px solid @border; border-radius:10px; padding:6px 10px; selection-background-color:@primary; selection-color:white; }
QLineEdit:focus, QSpinBox:focus, QComboBox:focus, QPlainTextEdit:focus { border-color:@blue; }
QComboBox QAbstractItemView { background:@surface; color:@text; selection-background-color:@primary; selection-color:white; }
QPlainTextEdit#logArea { font-family:monospace; padding:10px; }
QCheckBox { spacing:8px; }
QWidget#settingsSidebar { background:@surface; border-right:1px solid @border; }
QListWidget#settingsNavigation { border:0; background:transparent; outline:0; }
QListWidget#settingsNavigation::item { margin-bottom:4px; padding:9px 11px; border-radius:6px; }
QListWidget#settingsNavigation::item:hover { background:@hover; }
QListWidget#settingsNavigation::item:selected { background:@tint; color:@blue; font-weight:700; }
QScrollBar:vertical { width:10px; background:transparent; margin:4px 2px; }
QScrollBar::handle:vertical { background:@border; border-radius:3px; min-height:24px; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height:0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background:transparent; }
QToolTip { color:@text; background:@surface; border:1px solid @border; padding:5px; }
QMessageBox, QColorDialog { background:@window; }
)CSS");
    for (const auto &item : QList<QPair<QString, QColor>>{
        {"@primaryHover",c.primaryHover},{"@primary",c.primary},{"@successTint",c.successTint},
        {"@success",c.success},{"@warningTint",c.warningTint},{"@warning",c.warning},
        {"@window",c.window},{"@surface",c.surface},{"@raised",c.raised},{"@border",c.border},
        {"@text",c.text},{"@muted",c.muted},{"@blue",c.blue},{"@tint",c.tint},{"@hover",c.hover},
        {"@heroStart",c.heroStart},{"@heroEnd",c.heroEnd}}) {
        css.replace(item.first, item.second.name());
    }
    css.replace("@danger", dark ? "#ff9aa8" : "#ac2c47");
    css.replace("@chromeTop", dark ? "#1a375b" : "#2168b8");
    css.replace("@chromeEnd", dark ? "#2d557e" : "#397fc9");
    return css;
}
