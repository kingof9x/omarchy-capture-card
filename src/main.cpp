// HDMI Capture shows the picture from a USB HDMI capture card.
//
// Run it with no arguments to open the window.
// Run `hdmi-capture icon` to recolor the installed icon for the current theme.
// That command opens no window.

#include <QGuiApplication>
#include <QIcon>
#include <QKeySequence>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSettings>
#include <QTimer>
#include <QUrl>
#include <cstdio>

#include "backend.h"
#include "icon.h"
#include "portalfilepicker.h"
#include "recording.h"
#include "theme.h"
#include "translator.h"

int main(int argc, char *argv[]) {
    // The icon command. The Omarchy theme-set hook runs it on each theme change.
    // Thus the launcher, dock and bar show the theme colors, also when the app is closed.
    // It uses QCoreApplication because it must work without a display.
    if (argc > 1 && qstrcmp(argv[1], "icon") == 0) {
        QCoreApplication app(argc, argv);
        if (!Icon::install(Icon::currentColors())) {
            fprintf(stderr, "hdmi-capture: cannot write %s\n", qPrintable(Icon::installPath()));
            return 1;
        }
        printf("%s\n", qPrintable(Icon::installPath()));
        return 0;
    }

    // Record with software encoders (for example libx264) by default.
    // With hardware encoding, Qt tries VAAPI first. On some computers VAAPI cannot take the
    // decoded MJPEG frames, and then Qt writes an empty file and does not try software.
    // To use hardware encoding, set QT_FFMPEG_ENCODING_HW_DEVICE_TYPES, for example to "vaapi".
    if (!qEnvironmentVariableIsSet("QT_FFMPEG_ENCODING_HW_DEVICE_TYPES"))
        qputenv("QT_FFMPEG_ENCODING_HW_DEVICE_TYPES", ",");

    QGuiApplication app(argc, argv);
    app.setApplicationName("hdmi-capture");
    app.setApplicationVersion("0.1.0");

    // This name is the Wayland app id. It must be the same as the .desktop file name.
    // The compositor and the launcher use it to find the icon.
    // The icon in the binary is for a run from build/. It needs the qt6-svg icon engine.
    app.setDesktopFileName("hdmi-capture");
    app.setWindowIcon(QIcon::fromTheme("hdmi-capture", QIcon(":/hdmi-capture.svg")));

    QQuickStyle::setStyle("Material");

    // Install the translator before the window loads.
    // When the Omarchy language changes, all qsTr() text updates.
    Translator translator;
    app.installTranslator(&translator);

    Theme theme;
    Backend backend;
    // The recording settings are kept in ~/.config/hdmi-capture/hdmi-capture.conf.
    QSettings settings("hdmi-capture", "hdmi-capture");
    PortalFilePicker picker;
    Recording recording(&settings, &picker);

    // While the app runs, the window icon and the installed icon follow the theme.
    // Do not do this for `omarchy agent look`. It can draw the app in a different theme,
    // and the user's icon must not change to that theme.
    auto recolorIcon = [&app] {
        if (!qEnvironmentVariableIsSet("OMARCHY_LOOK_SCREENSHOT") && Icon::install(Icon::currentColors()))
            app.setWindowIcon(QIcon(Icon::installPath()));
    };
    recolorIcon();
    QObject::connect(&theme, &Theme::changed, &app, recolorIcon);

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.rootContext()->setContextProperty("recording", &recording);
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    // `omarchy agent look app` runs the app offscreen with these variables set.
    // The app sets the window size from OMARCHY_LOOK_SIZE.
    // It sends the keys in OMARCHY_LOOK_KEYS to the window shortcuts.
    // Then it saves a screenshot and quits.
    if (const QString shot = qEnvironmentVariable("OMARCHY_LOOK_SCREENSHOT"); !shot.isEmpty()) {
        const QStringList size = qEnvironmentVariable("OMARCHY_LOOK_SIZE").split('x');
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()); window && size.size() == 2)
            window->resize(size[0].toInt(), size[1].toInt());
        const QStringList keys = qEnvironmentVariable("OMARCHY_LOOK_KEYS").split(' ', Qt::SkipEmptyParts);
        for (int i = 0; i < keys.size(); ++i) {
            QTimer::singleShot(800 + i * 300, &app, [&engine, key = QKeySequence(keys[i])] {
                for (QObject *shortcut : engine.rootObjects().constFirst()->findChildren<QObject *>()) {
                    if (qstrcmp(shortcut->metaObject()->className(), "QQuickShortcut") == 0
                        && shortcut->property("enabled").toBool()
                        && QKeySequence(shortcut->property("sequence").toString()) == key) {
                        QMetaObject::invokeMethod(shortcut, "activated");
                        break;
                    }
                }
            });
        }
        const int delay = qEnvironmentVariableIsSet("OMARCHY_LOOK_DELAY_MS") ? qEnvironmentVariableIntValue("OMARCHY_LOOK_DELAY_MS") : 1500;
        QTimer::singleShot(800 + keys.size() * 300 + delay, &app, [&engine, shot] {
            if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()))
                window->grabWindow().save(shot);
            QCoreApplication::quit();
        });
    }

    return app.exec();
}
