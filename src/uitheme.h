#pragma once

#include <QColor>
#include <QIcon>
#include <QString>

namespace Ui {
struct Theme {
    QColor window, surface, raised, border, text, muted, blue, tint, hover, primary, primaryHover;
    QColor heroStart, heroEnd, success, successTint, warning, warningTint;
};
Theme theme(bool dark);
QString stylesheet(bool dark);
QIcon logo();
}
