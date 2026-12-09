// The recording settings: file format, video encoding, audio and folder.
// The window (Main.qml) reads them as "recording" and gives them to its MediaRecorder.
// The settings are kept in ~/.config/hdmi-capture/hdmi-capture.conf.

#pragma once

#include <QMediaFormat>
#include <QObject>
#include <QPointer>
#include <QUrl>
#include <QVariantList>

class FilePicker;
class QSettings;

class Recording : public QObject {
    Q_OBJECT
    // Each item is { value: QMediaFormat::FileFormat, name: "Matroska", extension: "mkv" }.
    Q_PROPERTY(QVariantList fileFormats READ fileFormats CONSTANT)
    Q_PROPERTY(int fileFormat READ fileFormat WRITE setFileFormat NOTIFY changed)
    // The video codecs that the selected file format can hold.
    // Each item is { value: QMediaFormat::VideoCodec, name: "H.264" }.
    Q_PROPERTY(QVariantList videoCodecs READ videoCodecs NOTIFY changed)
    Q_PROPERTY(int videoCodec READ videoCodec WRITE setVideoCodec NOTIFY changed)
    // The audio codec is selected automatically for the file format.
    Q_PROPERTY(int audioCodec READ audioCodec NOTIFY changed)
    Q_PROPERTY(QString audioCodecName READ audioCodecName NOTIFY changed)
    Q_PROPERTY(bool recordAudio READ recordAudio WRITE setRecordAudio NOTIFY changed)
    Q_PROPERTY(QString folder READ folder NOTIFY changed)
    // The folder for display: the home folder is shown as "~".
    Q_PROPERTY(QString folderDisplay READ folderDisplay NOTIFY changed)
    // The last error of the folder chooser. It is empty when there is no error.
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

public:
    // The Recording does not take ownership of settings or picker.
    Recording(QSettings *settings, FilePicker *picker, QObject *parent = nullptr);

    QVariantList fileFormats() const { return m_fileFormats; }
    int fileFormat() const { return m_fileFormat; }
    void setFileFormat(int format);
    QVariantList videoCodecs() const { return m_videoCodecs; }
    int videoCodec() const { return m_videoCodec; }
    void setVideoCodec(int codec);
    int audioCodec() const { return m_audioCodec; }
    QString audioCodecName() const;
    bool recordAudio() const { return m_recordAudio; }
    void setRecordAudio(bool on);
    QString folder() const { return m_folder; }
    QString folderDisplay() const;
    QString error() const { return m_error; }

    // Returns a new file in the folder, for example "HDMI Capture 2026-12-09 14.05.33.mkv".
    // It makes the folder if it does not exist. It never returns a file that exists.
    // Returns an empty URL if the folder cannot be made.
    Q_INVOKABLE QUrl nextFile() const;
    // Deletes a recording that failed before it had content (smaller than 16 KB).
    // A larger file stays, because the start of a failed recording can still be useful.
    Q_INVOKABLE void discardEmpty(const QUrl &file) const;
    // Opens the folder chooser. A selected folder becomes the new folder.
    Q_INVOKABLE void chooseFolder();

    // The video file formats that this Qt can write, with at least one video codec.
    static QList<QMediaFormat::FileFormat> videoFileFormats();
    // The video codecs that Qt can write in this file format, in order of preference.
    static QList<QMediaFormat::VideoCodec> videoCodecsFor(QMediaFormat::FileFormat format);
    // The best audio codec for this file format, or Unspecified if there is none.
    static QMediaFormat::AudioCodec audioCodecFor(QMediaFormat::FileFormat format);

signals:
    void changed();
    void errorChanged();

private:
    // Updates the codec lists for the file format, and keeps the codecs if they are still possible.
    void update();
    void save();

    QSettings *m_settings;
    QPointer<FilePicker> m_picker;
    QVariantList m_fileFormats;
    QVariantList m_videoCodecs;
    int m_fileFormat = QMediaFormat::UnspecifiedFormat;
    int m_videoCodec = int(QMediaFormat::VideoCodec::Unspecified);
    int m_audioCodec = int(QMediaFormat::AudioCodec::Unspecified);
    bool m_recordAudio = true;
    QString m_folder;
    QString m_error;
};
