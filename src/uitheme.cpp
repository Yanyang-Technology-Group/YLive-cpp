#include "uitheme.h"

#include <QList>
#include <QPair>

Ui::Theme Ui::theme(bool dark) {
    if (dark) return {QColor("#111d30"), QColor("#18273d"), QColor("#132137"), QColor("#2c405b"),
        QColor("#eaf3ff"), QColor("#a3b7d0"), QColor("#9acbff"), QColor("#223e5e"), QColor("#2c425e"),
        QColor("#2466be"), QColor("#3075cf"), QColor("#203f62"), QColor("#15273f"),
        QColor("#91d8bb"), QColor("#1c403c"), QColor("#f2cb8b"), QColor("#473b32")};
    return {QColor("#f2f7fd"), QColor("#ffffff"), QColor("#f7faff"), QColor("#dbe7f4"),
        QColor("#172e49"), QColor("#506784"), QColor("#1d60af"), QColor("#e5f1ff"), QColor("#eaf3fd"),
        QColor("#245eb7"), QColor("#1a50a6"), QColor("#e1efff"), QColor("#f3f9ff"),
        QColor("#17664d"), QColor("#def2e9"), QColor("#80521a"), QColor("#f8eddb")};
}

QIcon Ui::logo() { return QIcon(QStringLiteral(":/brand/app-icon.png")); }

QString Ui::stylesheet(bool dark) {
    const auto c = theme(dark);
    QString css = QStringLiteral(R"CSS(
QWidget { color:@text; font-size:14px; }
QWidget#base, QWidget#titleBar, QWidget#navBar, QWidget#footer, QWidget#pageBody,
QStackedWidget#pages, QScrollArea#pageScroll, QTabWidget#settingsTabs::pane { background:transparent; border:0; }
QWidget#footer { border-top:1px solid @border; }
QFrame#shell { background:@window; border:1px solid @border; border-radius:22px; }
QFrame#shell[maximized="true"] { border:0; border-radius:0; }
QFrame#card { background:@surface; border:1px solid @border; border-radius:19px; }
QFrame#hero { background:qlineargradient(x1:0,y1:0,x2:1,y2:1,stop:0 @heroStart,stop:1 @heroEnd); border:1px solid @border; border-radius:22px; }
QFrame#divider { background:@border; border:0; }
QLabel { background:transparent; }
QLabel#brand { font-size:19px; font-weight:700; }
QLabel#muted, QLabel#footerText { color:@muted; }
QLabel#footerText, QLabel#micro { font-size:12px; }
QLabel#micro { color:@blue; font-weight:700; }
QLabel#pageTitle { font-size:28px; font-weight:700; }
QLabel#heroTitle { font-size:36px; font-weight:700; }
QLabel#cardTitle { font-size:17px; font-weight:700; }
QLabel#fieldTitle { font-size:14px; font-weight:600; }
QLabel#pill { background:@tint; color:@blue; border-radius:10px; padding:5px 9px; font-size:12px; font-weight:600; }
QLabel#pill[tone="ok"] { color:@success; background:@successTint; }
QLabel#pill[tone="warn"] { color:@warning; background:@warningTint; }
QWidget#subtitleScene { border-radius:17px; background:qlineargradient(x1:0,y1:0,x2:1,y2:1,stop:0 #253d60,stop:.55 #172843,stop:1 #101c30); }
QLabel#sceneTag { color:#b5d2f9; font-size:12px; font-weight:600; }
QPushButton { background:@surface; border:1px solid @border; border-radius:10px; padding:6px 13px; font-weight:600; }
QPushButton:hover { background:@hover; }
QPushButton:pressed { background:@tint; }
QPushButton:focus { border-color:@blue; }
QPushButton:disabled { color:@muted; background:@raised; border-color:@border; }
QPushButton[role="primary"] { background:@primary; border-color:@primary; color:white; }
QPushButton[role="primary"]:hover { background:@primaryHover; }
QPushButton[role="primary"]:focus { border-color:#82baff; }
QPushButton#navButton, QPushButton[role="quiet"] { background:transparent; border:1px solid transparent; color:@muted; }
QPushButton#navButton:hover, QPushButton[role="quiet"]:hover { background:@hover; color:@text; }
QPushButton#navButton:checked, QPushButton#themeChoice:checked { background:@tint; color:@blue; border:1px solid @border; }
QPushButton#navButton:focus, QPushButton[role="quiet"]:focus, QPushButton#themeChoice:focus { border-color:@blue; }
QPushButton#themeChoice { text-align:left; padding:10px 16px; }
QPushButton#windowButton, QPushButton#closeButton { background:transparent; color:@muted; border:1px solid transparent; padding:0; font-size:17px; }
QPushButton#windowButton:hover, QPushButton#windowButton:focus { background:@hover; color:@text; }
QPushButton#closeButton:hover, QPushButton#closeButton:focus { background:#ab3e56; color:white; }
QLineEdit, QSpinBox, QComboBox, QPlainTextEdit { background:@raised; border:1px solid @border; border-radius:10px; padding:6px 10px; selection-background-color:@primary; selection-color:white; }
QLineEdit:focus, QSpinBox:focus, QComboBox:focus, QPlainTextEdit:focus { border-color:@blue; }
QComboBox QAbstractItemView { background:@surface; color:@text; selection-background-color:@primary; selection-color:white; }
QPlainTextEdit#logArea { font-family:monospace; padding:10px; }
QCheckBox { spacing:8px; }
QTabWidget#settingsTabs::pane { border-top:1px solid @border; }
QTabBar::tab { padding:10px 16px; color:@muted; border:0; border-bottom:2px solid transparent; }
QTabBar::tab:selected { color:@blue; border-bottom:2px solid @blue; font-weight:700; }
QTabBar::tab:hover { color:@text; }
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
    return css;
}
