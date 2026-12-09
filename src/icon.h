#pragma once

#include <QHash>
#include <QColor>
#include <QString>

// The app's icon in the theme's colors. share/hdmi.svg is drawn in Tokyo
// Night; each of its colors stands for one of the theme's, and is swapped
// for it. A color the theme lacks keeps the drawn one.
namespace Icon {

QString themed(const QHash<QString, QColor> &colors);

// Where the launcher, dock and bar look for it, for this user.
QString installPath();

// Writes the themed icon to path, only when it differs from what is there.
// Returns false if it could not be written.
bool install(const QHash<QString, QColor> &colors, const QString &path = installPath());

// The current Omarchy theme's colors, or none without Omarchy.
QHash<QString, QColor> currentColors();

} // namespace Icon
