#include "icon.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>

#include "theme.h"

namespace Icon {

QString themed(const QHash<QString, QColor> &colors) {
    QFile file(":/hdmi.svg");
    if (!file.open(QIODevice::ReadOnly))
        return QString();
    QString svg = QString::fromUtf8(file.readAll());

    // The drawn color, and the theme colors that stand in for it, in order
    // of preference.
    static const QList<std::pair<QString, QStringList>> roles{
        {"#c0caf5", {"foreground"}},                                    // the shell's light top
        {"#7aa2f7", {"accent"}},                                        // the shell's lower half
        {"#1a1b26", {"background"}},                                    // the opening
        {"#3b4261", {"selection", "lighter_background"}},               // the contact tongue
        {"#ffd27a", {"bright_yellow", "yellow"}},                       // the pins' highlight
        {"#e0af68", {"yellow"}},                                        // the pins
        {"#0e0f17", {"darker_background", "dark_background"}},          // the hard shadow
    };
    // Swap through placeholders, so a theme color that happens to equal
    // another drawn color isn't swapped twice.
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
           + "/icons/hicolor/scalable/apps/hdmi.svg";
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
    // The same file the window's Theme follows.
    return Theme::readThemeColors(QDir::homePath() + "/.local/state/omarchy/current/theme/colors.toml").colors;
}

} // namespace Icon
