// The app icon in the colors of the current Omarchy theme.
//
// share/hdmi-capture.svg is drawn in Tokyo Night colors.
// Each drawn color has a role, for example "the opening of the port".
// For each role, the theme color replaces the drawn color.
// If the theme does not have a color for a role, the drawn color stays.

#pragma once

#include <QColor>
#include <QHash>
#include <QString>

namespace Icon {

// Returns the SVG text of the icon in the given theme colors.
QString themed(const QHash<QString, QColor> &colors);

// The icon file that the launcher, dock and bar use for this user.
QString installPath();

// Writes the themed icon to path. It does not write if the file is already the same.
// Returns false if the write fails.
bool install(const QHash<QString, QColor> &colors, const QString &path = installPath());

// Returns the colors of the current Omarchy theme.
// Returns no colors if Omarchy is not installed.
QHash<QString, QColor> currentColors();

} // namespace Icon
