#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "filepicker.h"
#include "icon.h"
#include "recording.h"
#include "theme.h"
#include "translator.h"

namespace {

// A folder chooser that answers at once, with the folder the test sets.
class FakePicker : public FilePicker {
public:
    QString answer;
    QString askedFrom;
    void chooseFolder(const QString &currentFolder) override {
        askedFrom = currentFolder;
        if (answer.isEmpty())
            emit failed("no portal");
        else
            emit folderSelected(QUrl::fromLocalFile(answer));
    }
};

bool write(const QString &path, const QByteArray &contents) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

int lines(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().count('\n') : 0;
}

// The window's item with this objectName. What a Repeater, ListView or Loader
// makes isn't a QObject child of the window, so findChild never finds it; walk
// the items instead. Popups aren't items: find those with findChild.
QQuickItem *item(QQuickItem *from, const QString &name) {
    for (auto *child : from->childItems()) {
        if (child->objectName() == name)
            return child;
        if (auto *found = item(child, name))
            return found;
    }
    return nullptr;
}

// A hyprctl that answers with response.json beside it and counts its calls.
QString fakeHyprctl(const QString &directory) {
    const QString command = directory + "/hyprctl";
    write(command, "#!/bin/bash\necho >> '" + directory.toUtf8() + "/calls'\ncat '" + directory.toUtf8()
                       + "/response.json'\n");
    QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return command;
}

QJsonObject readCatalog(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

// The placeholders in a text, sorted: %1 to %99, and the count (%n, %Ln).
QStringList placeholders(const QString &text) {
    static const QRegularExpression placeholder("%L?(?:[1-9][0-9]?|n)");
    QStringList found;
    for (auto it = placeholder.globalMatch(text); it.hasNext();)
        found << it.next().captured();
    found.sort();
    return found;
}

// Every text the sources hand to qsTr() or tr(), and whether a call passes it
// a count. It walks the code a token at a time, so a string never hides a
// comment or the other way round, C++'s adjacent literals join, and QML's
// single quotes count. A text that isn't a literal can't be in a catalog.
QMap<QString, bool> translatables(const QString &folder, QStringList *problems) {
    QMap<QString, bool> found;
    for (const QFileInfo &info : QDir(folder).entryInfoList({"*.qml", "*.js", "*.cpp", "*.h"}, QDir::Files)) {
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QString code = QString::fromUtf8(file.readAll());
        qsizetype i = 0;
        auto literal = [&](QString *text) {
            const QChar quote = code[i++];
            for (; i < code.size() && code[i] != quote; ++i) {
                if (code[i] == '\\' && i + 1 < code.size()) {
                    const QChar escaped = code[++i];
                    const int digits = escaped == 'u' ? 4 : escaped == 'x' ? 2 : 0;
                    bool hex = false;
                    const ushort unit = code.mid(i + 1, digits).toUShort(&hex, 16);
                    if (digits && hex) {
                        *text += QChar(unit);
                        i += digits;
                    } else {
                        *text += escaped == 'n' ? QChar('\n') : escaped == 't' ? QChar('\t') : escaped;
                    }
                } else {
                    *text += code[i];
                }
            }
            ++i;
        };
        auto skipSpace = [&] {
            while (i < code.size() && code[i].isSpace())
                ++i;
        };
        while (i < code.size()) {
            const QChar c = code[i];
            if (code.mid(i, 2) == "//") {
                i = code.indexOf('\n', i);
                if (i < 0)
                    break;
            } else if (code.mid(i, 2) == "/*") {
                i = code.indexOf("*/", i + 2);
                if (i < 0)
                    break;
                i += 2;
            } else if (c == '"' || c == '\'') {
                QString skipped;
                literal(&skipped);
            } else if (c.isLetter() || c == '_') {
                const qsizetype start = i;
                while (i < code.size() && (code[i].isLetterOrNumber() || code[i] == '_'))
                    ++i;
                const QString word = code.mid(start, i - start);
                skipSpace();
                if ((word != "qsTr" && word != "tr") || i >= code.size() || code[i] != '(')
                    continue;
                ++i;
                skipSpace();
                if (i >= code.size() || (code[i] != '"' && code[i] != '\'')) {
                    *problems << info.fileName() + ": not a literal: " + code.mid(start, 40);
                    continue;
                }
                QString text;
                do {
                    literal(&text);
                    skipSpace();
                } while (i < code.size() && code[i] == '"');
                // The arguments after the text, to the call's closing parenthesis.
                int depth = 0, commas = 0;
                while (i < code.size()) {
                    const QChar d = code[i];
                    if (d == '"' || d == '\'') {
                        QString skipped;
                        literal(&skipped);
                        continue;
                    }
                    if (d == '(' || d == '[' || d == '{')
                        ++depth;
                    else if ((d == ')' || d == ']' || d == '}') && depth-- == 0)
                        break;
                    else if (d == ',' && depth == 0)
                        ++commas;
                    ++i;
                }
                found[text] = found.value(text) || commas >= 2;
            } else {
                ++i;
            }
        }
    }
    return found;
}

} // namespace

class HDMICaptureTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { QQuickStyle::setStyle("Material"); }

    void iconTakesTheThemesColors() {
        const QString drawn = Icon::themed({});
        QVERIFY(drawn.contains("#7aa2f7"));
        // The accent replaces the drawn blue, and a theme color equal to
        // another drawn one isn't swapped again.
        const QString themed = Icon::themed({{"accent", QColor("#f59145")}, {"foreground", QColor("#7aa2f7")},
                                             {"background", QColor("#0c0d0b")}, {"yellow", QColor("#123456")}});
        QVERIFY(themed.contains("#f59145"));
        QVERIFY(themed.contains("#0c0d0b"));
        QVERIFY(!themed.contains("#1a1b26"));
        QVERIFY(!themed.contains("#c0caf5"));
        QCOMPARE(themed.count("#7aa2f7"), drawn.count("#c0caf5"));
        // Without bright_yellow, both pin colors take the yellow.
        QVERIFY(!themed.contains("#ffd27a"));
        QVERIFY(themed.contains("#123456"));
        QVERIFY(!themed.contains('@'));
    }

    void iconInstallsOnlyWhenItChanges() {
        QTemporaryDir dir;
        const QString path = dir.filePath("icons/hicolor/scalable/apps/hdmi.svg");
        QVERIFY(Icon::install({{"accent", QColor("#ff0000")}}, path));
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(file.readAll().contains("#ff0000"));
        file.close();
        const QDateTime written = QFileInfo(path).lastModified();
        QTest::qWait(20);
        QVERIFY(Icon::install({{"accent", QColor("#ff0000")}}, path));
        QCOMPARE(QFileInfo(path).lastModified(), written);
        QVERIFY(Icon::install({{"accent", QColor("#00ff00")}}, path));
        QVERIFY(QFileInfo(path).lastModified() != written);
    }

    void listsTheFormatsQtCanWrite() {
        const auto formats = Recording::videoFileFormats();
        QVERIFY(formats.contains(QMediaFormat::Matroska));
        QVERIFY(Recording::videoCodecsFor(QMediaFormat::Matroska).contains(QMediaFormat::VideoCodec::H264));
        QVERIFY(Recording::audioCodecFor(QMediaFormat::Matroska) != QMediaFormat::AudioCodec::Unspecified);
    }

    void recordingKeepsItsSettings() {
        QTemporaryDir dir;
        QSettings settings(dir.filePath("settings.conf"), QSettings::IniFormat);
        FakePicker picker;
        {
            Recording recording(&settings, &picker);
            // The defaults: Matroska with H.264, with audio, in the Videos folder.
            QCOMPARE(recording.fileFormat(), int(QMediaFormat::Matroska));
            QCOMPARE(recording.videoCodec(), int(QMediaFormat::VideoCodec::H264));
            QVERIFY(recording.recordAudio());
            QVERIFY(!recording.audioCodecName().isEmpty());

            recording.setFileFormat(QMediaFormat::MPEG4);
            recording.setRecordAudio(false);
            picker.answer = dir.filePath("clips");
            recording.chooseFolder();
            QCOMPARE(recording.folder(), dir.filePath("clips"));
        }
        Recording again(&settings, &picker);
        QCOMPARE(again.fileFormat(), int(QMediaFormat::MPEG4));
        QVERIFY(!again.recordAudio());
        QCOMPARE(again.folder(), dir.filePath("clips"));
    }

    void recordingChangesACodecTheFormatCannotHold() {
        QTemporaryDir dir;
        QSettings settings(dir.filePath("settings.conf"), QSettings::IniFormat);
        Recording recording(&settings, nullptr);
        if (!Recording::videoFileFormats().contains(QMediaFormat::WebM))
            QSKIP("This Qt cannot write WebM.");
        // WebM cannot hold H.264, so the codec changes to one that WebM can hold.
        recording.setFileFormat(QMediaFormat::WebM);
        QVERIFY(recording.videoCodec() != int(QMediaFormat::VideoCodec::H264));
        QVERIFY(Recording::videoCodecsFor(QMediaFormat::WebM).contains(QMediaFormat::VideoCodec(recording.videoCodec())));
        // A codec that the format cannot hold is refused.
        recording.setVideoCodec(int(QMediaFormat::VideoCodec::H264));
        QVERIFY(recording.videoCodec() != int(QMediaFormat::VideoCodec::H264));
    }

    void recordingNamesNewFiles() {
        QTemporaryDir dir;
        QSettings settings(dir.filePath("settings.conf"), QSettings::IniFormat);
        settings.setValue("recording/folder", dir.filePath("new/folder"));
        Recording recording(&settings, nullptr);
        const QUrl first = recording.nextFile();
        QVERIFY(QDir(dir.filePath("new/folder")).exists());
        QVERIFY(first.toLocalFile().endsWith(".mkv"));
        QVERIFY(QFileInfo(first.toLocalFile()).fileName().startsWith("HDMI Capture "));
        QVERIFY(write(first.toLocalFile(), "x"));
        // A file that exists is never used again.
        QVERIFY(recording.nextFile() != first);
    }

    void recordingDiscardsOnlyEmptyFiles() {
        QTemporaryDir dir;
        QSettings settings(dir.filePath("settings.conf"), QSettings::IniFormat);
        Recording recording(&settings, nullptr);
        QVERIFY(write(dir.filePath("empty.mkv"), QByteArray(700, 'x')));
        QVERIFY(write(dir.filePath("partial.mkv"), QByteArray(100 * 1024, 'x')));
        recording.discardEmpty(QUrl::fromLocalFile(dir.filePath("empty.mkv")));
        recording.discardEmpty(QUrl::fromLocalFile(dir.filePath("partial.mkv")));
        QVERIFY(!QFileInfo::exists(dir.filePath("empty.mkv")));
        QVERIFY(QFileInfo::exists(dir.filePath("partial.mkv")));
    }

    void recordingReportsAPickerError() {
        QTemporaryDir dir;
        QSettings settings(dir.filePath("settings.conf"), QSettings::IniFormat);
        FakePicker picker;
        Recording recording(&settings, &picker);
        recording.chooseFolder();
        QCOMPARE(recording.error(), QString("no portal"));
    }

    void picksTheCaptureCard() {
        QCOMPARE(Backend::pickDevice({"Integrated Camera: Integrated C", "HDMI Capture: HDMI Capture"}), 1);
        QCOMPARE(Backend::pickDevice({"Cam Link 4K"}), 0);
        QCOMPARE(Backend::pickDevice({"Integrated Camera: Integrated C"}), -1);
        QCOMPARE(Backend::pickDevice({}), -1);
    }

    void picksMjpegAtTheLargestSize() {
        using F = QVideoFrameFormat;
        const QList<FormatInfo> formats{
            {F::Format_YUYV, {1280, 720}, 60},
            {F::Format_YUYV, {1920, 1080}, 60},
            {F::Format_Jpeg, {1920, 1080}, 30},
            {F::Format_Jpeg, {1920, 1080}, 60},
            {F::Format_Jpeg, {1280, 720}, 60},
        };
        QCOMPARE(Backend::pickFormat(formats), 3);
        QCOMPARE(Backend::pickFormat({}), -1);
    }

    void readsTheUsbDeviceFromSysfs() {
        QTemporaryDir dir;
        const QString usb = dir.filePath("devices/usb4/4-1");
        QVERIFY(QDir().mkpath(usb + "/4-1:1.0"));
        QVERIFY(QDir().mkpath(dir.filePath("class/video2")));
        QVERIFY(QFile::link(usb + "/4-1:1.0", dir.filePath("class/video2/device")));
        QVERIFY(write(usb + "/idVendor", "3188\n"));
        QVERIFY(write(usb + "/idProduct", "1000\n"));
        QVERIFY(write(usb + "/speed", "5000\n"));

        const QVariantMap info = Backend::usbInfo("/dev/video2", dir.filePath("class"));
        QCOMPARE(info.value("id").toString(), QString("3188:1000"));
        QCOMPARE(info.value("speed").toInt(), 5000);
        QVERIFY(Backend::usbInfo("/dev/video9", dir.filePath("class")).isEmpty());
    }

    void measuresTheFrameRate() {
        FrameClock clock;
        QCOMPARE(clock.fps(), 0.0);
        // A steady 50 fps for two seconds; only the last second counts.
        for (qint64 t = 0; t <= 2000; t += 20)
            clock.add(t);
        QCOMPARE(clock.intervalMs(), 20.0);
        QCOMPARE(clock.fps(), 50.0);
        QCOMPARE(clock.jitterMs(), 0.0);
        clock.add(2050);
        QVERIFY(clock.jitterMs() > 0);
        clock.reset();
        QCOMPARE(clock.fps(), 0.0);
    }

    void countsFramesAndNoticesWhenTheyStop() {
        Backend backend(nullptr, false);
        QVERIFY(!backend.deviceAvailable());
        QSignalSpy stats(&backend, &Backend::statsChanged);
        const QVideoFrame frame(QVideoFrameFormat(QSize(64, 36), QVideoFrameFormat::Format_RGBA8888));
        QVERIFY(frame.isValid());

        backend.frameArrived(frame, 1000);
        QVERIFY(backend.receiving());
        QCOMPARE(backend.frameSize(), QSize(64, 36));
        // The window hears about frames twice a second, not every frame.
        for (qint64 t = 1020; t < 1400; t += 20)
            backend.frameArrived(frame, t);
        QCOMPARE(stats.count(), 1);
        backend.frameArrived(frame, 1600);
        QCOMPARE(stats.count(), 2);
        QCOMPARE(backend.framesReceived(), 21);

        QTRY_VERIFY_WITH_TIMEOUT(!backend.receiving(), 3000);
        QCOMPARE(backend.fps(), 0.0);
    }

    void themeFallsBack() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QColor("black"));
        QVERIFY(!theme.light());
        QCOMPARE(theme.radius(), 0);
    }

    void themeReadsThePalette() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.path() + "/theme/colors.toml", "mode = \"light\"\n"
                                                         "theme_type = \"dark\"\n"
                                                         "accent = \"#112233\"\n"
                                                         "bg = #fafafa # paper\n"
                                                         "foreground = '#202020'\n"
                                                         "color1 = \"#aa0000\"\n"));

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.accentForeground(), QColor("white"));
        QCOMPARE(theme.background(), QColor("#fafafa"));
        QCOMPARE(theme.foreground(), QColor("#202020"));
        QCOMPARE(theme.colors().value("red").value<QColor>(), QColor("#aa0000"));
        QVERIFY(theme.light());
    }

    void themeAsksHyprlandAgainOnlyWhenItReloads() {
        // The fake Hyprland lives outside the theme directory, whose changes
        // the Theme also follows.
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));

        // Once on start, and once more when the event socket connects.
        Theme theme(dir.path(), nullptr, command, events.fullServerName());
        QTRY_VERIFY(events.hasPendingConnections());
        QLocalSocket *hyprland = events.nextPendingConnection();
        QTRY_COMPARE(lines(hypr.filePath("calls")), 2);
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":10}"));
        QTest::qWait(300);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        // Events arrive in pieces; only a whole configreloaded line counts.
        hyprland->write("activewindow>>kitty,~\nconfigrel");
        hyprland->flush();
        QTest::qWait(100);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        hyprland->write("oaded>>\n");
        QTRY_COMPARE(theme.radius(), 10);
        QCOMPARE(lines(hypr.filePath("calls")), 3);
    }

    void themeReachesHyprlandOnceItListens() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        Theme theme(dir.path(), nullptr, command, hypr.filePath("events.sock"));
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":8}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));
        QTRY_VERIFY_WITH_TIMEOUT(events.hasPendingConnections(), 5000);
        QTRY_COMPARE(theme.radius(), 8);
    }

    void translatorFallsBackToEnglish() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "pt-BR\n"));
        QVERIFY(write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})"));
        QVERIFY(write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorSeesAFirstPick() {
        // Before the first pick there is no ~/.config/omarchy to watch.
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/da.json", R"({"Save": "Gem"})"));
        Translator translator(dir.path() + "/omarchy/language", dir.path());
        QVERIFY(QDir(dir.path()).mkpath("omarchy"));
        QVERIFY(write(dir.path() + "/omarchy/language", "da\n"));
        QTRY_COMPARE(translator.translate("Main", "Save"), QString("Gem"));
    }

    void translatorPicksPluralForms() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "ru\n"));
        QVERIFY(write(dir.path() + "/en.json", R"({"%n clips": {"one": "%n clip", "other": "%n clips"},
                                                   "%n files": {"one": "%n file", "other": "%n files"}})"));
        QVERIFY(write(dir.path() + "/ru.json", R"({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QString("%n клип"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QString("%n клипа"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QString("%n клипов"));
        // An untranslated counted string falls back to English, with English rules.
        QCOMPARE(translator.translate("Main", "%n files", nullptr, 21), QString("%n files"));
    }

    void englishCatalogListsEveryString() {
        // en.json is what translators work from: every text the sources
        // translate is in it, as itself or, when counted, as its English
        // plural forms, and nothing else is.
        const QString sources = QFileInfo(QFINDTESTDATA("../src/Main.qml")).absolutePath();
        QStringList problems;
        const QMap<QString, bool> used = translatables(sources, &problems);
        const QJsonObject english = readCatalog(sources + "/i18n/en.json");
        for (auto it = used.begin(); it != used.end(); ++it) {
            const QJsonValue value = english.value(it.key());
            if (value.isUndefined())
                problems << "missing from en.json: " + it.key();
            else if (it.value() && (value.toObject().keys() != QStringList{"one", "other"}
                                    || value.toObject().value("other").toString() != it.key()))
                problems << "counted, so needs its one and other forms: " + it.key();
            else if (!it.value() && value.toString() != it.key())
                problems << "should be itself: " + it.key();
        }
        for (const QString &key : english.keys())
            if (!used.contains(key))
                problems << "in en.json but no source translates it: " + key;
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void catalogsMatchTheEnglishOne() {
        // A catalog may lack a string (it shows in English meanwhile), but what
        // it has translates something in en.json, with the same placeholders,
        // and a counted string has every form its language uses.
        const QString folder = QFileInfo(QFINDTESTDATA("../src/i18n/en.json")).absolutePath();
        const QJsonObject english = readCatalog(folder + "/en.json");
        QStringList problems;
        for (const QFileInfo &file : QDir(folder).entryInfoList({"*.json"}, QDir::Files)) {
            const QString code = file.completeBaseName();
            const QJsonObject catalog = readCatalog(file.filePath());
            if (catalog.isEmpty())
                problems << code + ": not a JSON object, or empty";
            // Some languages reach a form only at a million ("many" in French).
            QSet<QString> categories{"other", Translator::pluralCategory(code, 1000000)};
            for (long long n = 0; n <= 1000; ++n)
                categories << Translator::pluralCategory(code, n);
            for (auto it = catalog.begin(); it != catalog.end(); ++it) {
                const QString where = code + ": " + it.key() + ": ";
                const QJsonValue source = english.value(it.key());
                if (source.isUndefined()) {
                    problems << where + "not in en.json";
                } else if (source.isString()) {
                    if (!it.value().isString() || it.value().toString().isEmpty())
                        problems << where + "needs a translation";
                    else if (placeholders(it.value().toString()) != placeholders(it.key()))
                        problems << where + "has other placeholders than the English";
                } else {
                    const QJsonObject forms = it.value().toObject();
                    const QStringList wanted = placeholders(source.toObject().value("other").toString());
                    for (const QString &category : categories)
                        if (forms.value(category).toString().isEmpty())
                            problems << where + "needs its " + category + " form";
                    // A form other than "other" may say its number in words.
                    for (auto form = forms.begin(); form != forms.end(); ++form) {
                        const QStringList has = placeholders(form.value().toString());
                        QStringList needed = wanted;
                        if (form.key() != "other")
                            needed.removeIf([&](const QString &p) { return p.endsWith('n') && !has.contains(p); });
                        if (has != needed)
                            problems << where + form.key() + " has other placeholders than the English";
                    }
                }
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void windowLoadsAndAnswersTheKeyboard() {
        // A temp language and theme, so the test never depends on the desktop's.
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        Backend backend(nullptr, false);
        QSettings settings(dir.filePath("settings.conf"), QSettings::IniFormat);
        Recording recording(&settings, nullptr);

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.rootContext()->setContextProperty("recording", &recording);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        // With no card, the window says so.
        auto *title = item(window->contentItem(), "messageTitle");
        QVERIFY(title);
        QVERIFY(title->isVisible());
        QCOMPARE(title->property("text").toString(), QString("No HDMI capture card"));

        // S opens and closes the stats for nerds.
        auto *statsTitle = item(window->contentItem(), "statsTitle");
        QVERIFY(statsTitle);
        QVERIFY(!statsTitle->isVisible());
        QTest::keyClick(window, Qt::Key_S);
        QTRY_VERIFY(statsTitle->isVisible());
        QCOMPARE(statsTitle->property("text").toString(), QString("Stats for nerds"));
        QTRY_COMPARE(item(window->contentItem(), "sidebar")->width(), 300.0);

        // The Record section shows the settings. Without a picture, nothing can be recorded.
        auto *recordButton = item(window->contentItem(), "recordButton");
        QVERIFY(recordButton);
        QVERIFY(!recordButton->isEnabled());
        QCOMPARE(recordButton->property("text").toString(), QString("Start recording"));
        QTest::keyClick(window, Qt::Key_R);
        QVERIFY(!item(window->contentItem(), "recordingMark")->isVisible());
        QCOMPARE(item(window->contentItem(), "fileFormatBox")->property("currentText").toString(), QString("Matroska"));
        QCOMPARE(item(window->contentItem(), "videoCodecBox")->property("currentText").toString(), QString("H.264"));
        recording.setFileFormat(QMediaFormat::WebM);
        QCOMPARE(item(window->contentItem(), "fileFormatBox")->property("currentText").toString(), QString("WebM"));
        QCOMPARE(item(window->contentItem(), "videoCodecBox")->property("currentText").toString(),
                 QMediaFormat::videoCodecDescription(QMediaFormat::VideoCodec(recording.videoCodec())));

        // Full screen closes them, and leaving it brings them back.
        QTest::keyClick(window, Qt::Key_F);
        QTRY_COMPARE(window->visibility(), QWindow::FullScreen);
        QTRY_VERIFY(!item(window->contentItem(), "sidebar")->isVisible());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(window->visibility() != QWindow::FullScreen);
        QTRY_VERIFY(statsTitle->isVisible());

        // The button does the same as the key.
        auto *button = item(window->contentItem(), "fullScreenButton");
        QVERIFY(button);
        QCOMPARE(button->property("text").toString(), QString("Full screen"));
        QMetaObject::invokeMethod(button, "clicked");
        QTRY_COMPARE(window->visibility(), QWindow::FullScreen);
        QCOMPARE(button->property("text").toString(), QString("Exit full screen"));
        QMetaObject::invokeMethod(button, "clicked");
        QTRY_VERIFY(window->visibility() != QWindow::FullScreen);

        auto *help = window->findChild<QObject *>("help");
        QTest::keyClick(window, '?');
        QTRY_VERIFY(help->property("opened").toBool());
        // A Material popup animates out: `opened` drops at once, `visible` after.
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!help->property("visible").toBool());

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }
};

QTEST_MAIN(HDMICaptureTests)
#include "hdmi_capture_tests.moc"
