// See icon.h for what each part does.

#include "icon.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>

#include "theme.h"

namespace Icon {

QString themed(const QHash<QString, QColor> &colors) {
    QFile file(":/hdmi-capture.svg");
    if (!file.open(QIODevice::ReadOnly))
        return QString();
    QString svg = QString::fromUtf8(file.readAll());

    // Each role: the drawn color, then the theme colors that can replace it.
    // The first theme color that exists is used.
    static const QList<std::pair<QString, QStringList>> roles{
        {"#c0caf5", {"foreground"}},                                    // the top of the metal shell
        {"#7aa2f7", {"accent"}},                                        // the bottom of the metal shell
        {"#1a1b26", {"background"}},                                    // the opening of the port
        {"#3b4261", {"selection", "lighter_background"}},               // the plastic part that holds the pins
        {"#ffd27a", {"bright_yellow", "yellow"}},                       // the top of the pins
        {"#e0af68", {"yellow"}},                                        // the bottom of the pins
        {"#0e0f17", {"darker_background", "dark_background"}},          // the shadow
    };
    // Replace in two steps: first each drawn color with a placeholder, then each placeholder with the theme color.
    // If a theme color is the same as a different drawn color, one step would replace it two times.
    for (int i = 0; i < roles.size(); ++i)
        svg.replace(roles[i].first, QString("@%1@").arg(i), Qt::CaseInsensitive);
    for (int i = 0; i < roles.size(); ++i) {
        QString color = roles[i].first;
        for (const QString &name : roles[i].second)
            if (colors.contains(name)) {
                color = colors.value(name).name();
                break;
            }
        svg.replace(QString("@%1@").arg(i), color);
    }
    return svg;
}

QString installPath() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
           + "/icons/hicolor/scalable/apps/hdmi-capture.svg";
}

bool install(const QHash<QString, QColor> &colors, const QString &path) {
    const QByteArray svg = themed(colors).toUtf8();
    if (svg.isEmpty())
        return false;
    QFile current(path);
    if (current.open(QIODevice::ReadOnly) && current.readAll() == svg)
        return true;
    current.close();
    if (!QDir().mkpath(QFileInfo(path).absolutePath()))
        return false;
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    return file.open(QIODevice::WriteOnly) && file.write(svg) == svg.size() && file.commit();
}

QHash<QString, QColor> currentColors() {
    // This is the same file that the Theme class of the window reads.
    return Theme::readThemeColors(QDir::homePath() + "/.local/state/omarchy/current/theme/colors.toml").colors;
}

} // namespace Icon
