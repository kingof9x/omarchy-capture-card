// hdmi shows what a USB HDMI capture card receives, in a window or full screen.

#include <QGuiApplication>
#include <cstdio>
#include <QIcon>
#include <QKeySequence>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <QUrl>

#include "backend.h"
#include "icon.h"
#include "theme.h"
#include "translator.h"

int main(int argc, char *argv[]) {
    // `hdmi icon` recolors the installed icon for the current theme, with no
    // window: Omarchy's theme-set hook runs it on every theme switch, so the
    // launcher, dock and bar follow the theme even when the app is closed.
    if (argc > 1 && qstrcmp(argv[1], "icon") == 0) {
        QCoreApplication app(argc, argv);
        if (!Icon::install(Icon::currentColors())) {
            fprintf(stderr, "hdmi: could not write %s\n", qPrintable(Icon::installPath()));
            return 1;
        }
        printf("%s\n", qPrintable(Icon::installPath()));
        return 0;
    }

    QGuiApplication app(argc, argv);
    app.setApplicationName("hdmi");
    app.setApplicationVersion("0.1.0");

    // Matches the window to hdmi.desktop, so the compositor (Wayland app_id)
    // and the launcher pick up the installed icon. The compiled-in copy covers
    // a run from build/, and needs qt6-svg's icon engine.
    app.setDesktopFileName("hdmi");
    app.setWindowIcon(QIcon::fromTheme("hdmi", QIcon(":/hdmi.svg")));

    QQuickStyle::setStyle("Material");

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator;
    app.installTranslator(&translator);

    Theme theme;
    Backend backend;

    // The window and the installed icon follow the theme while the app runs.
    // Not when `omarchy agent look` draws it in another theme, which would
    // leave the user's icon in that theme.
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
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    // `omarchy agent look app` runs the app offscreen with these set, to see
    // the window without a display: size it to OMARCHY_LOOK_SIZE when given,
    // press the keys in OMARCHY_LOOK_KEYS through the window's Shortcuts,
    // save it once it has settled, and quit.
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
