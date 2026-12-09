// See recording.h for what each part does.

#include "recording.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMimeType>
#include <QSettings>
#include <QStandardPaths>

#include "filepicker.h"

namespace {

// The preferred formats come first. The other formats that Qt supports follow.
// Matroska is the default because a Matroska file stays readable if the app stops during a recording.
const QList<QMediaFormat::FileFormat> preferredFormats{
    QMediaFormat::Matroska, QMediaFormat::MPEG4, QMediaFormat::QuickTime, QMediaFormat::WebM,
    QMediaFormat::AVI,      QMediaFormat::Ogg,   QMediaFormat::WMV,
};

const QList<QMediaFormat::VideoCodec> preferredVideoCodecs{
    QMediaFormat::VideoCodec::H264, QMediaFormat::VideoCodec::H265, QMediaFormat::VideoCodec::VP9,
    QMediaFormat::VideoCodec::AV1,  QMediaFormat::VideoCodec::VP8,  QMediaFormat::VideoCodec::MotionJPEG,
    QMediaFormat::VideoCodec::MPEG4, QMediaFormat::VideoCodec::MPEG2, QMediaFormat::VideoCodec::MPEG1,
    QMediaFormat::VideoCodec::Theora, QMediaFormat::VideoCodec::WMV,
};

const QList<QMediaFormat::AudioCodec> preferredAudioCodecs{
    QMediaFormat::AudioCodec::AAC,    QMediaFormat::AudioCodec::Opus, QMediaFormat::AudioCodec::MP3,
    QMediaFormat::AudioCodec::Vorbis, QMediaFormat::AudioCodec::FLAC, QMediaFormat::AudioCodec::AC3,
    QMediaFormat::AudioCodec::Wave,   QMediaFormat::AudioCodec::WMA,
};

// Returns the items of preferred that are in available, in the order of preferred.
template <typename T>
QList<T> ordered(const QList<T> &preferred, const QList<T> &available) {
    QList<T> result;
    for (const T &item : preferred)
        if (available.contains(item))
            result << item;
    return result;
}

QString defaultFolder() {
    const QString videos = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
    return videos.isEmpty() ? QDir::homePath() : videos;
}

QString extensionFor(QMediaFormat::FileFormat format) {
    const QString suffix = QMediaFormat(format).mimeType().preferredSuffix();
    return suffix.isEmpty() ? QStringLiteral("video") : suffix;
}

} // namespace

QList<QMediaFormat::FileFormat> Recording::videoFileFormats() {
    QList<QMediaFormat::FileFormat> result;
    const QList<QMediaFormat::FileFormat> available = QMediaFormat().supportedFileFormats(QMediaFormat::Encode);
    for (const QMediaFormat::FileFormat format : ordered(preferredFormats, available))
        if (!videoCodecsFor(format).isEmpty())
            result << format;
    return result;
}

QList<QMediaFormat::VideoCodec> Recording::videoCodecsFor(QMediaFormat::FileFormat format) {
    return ordered(preferredVideoCodecs, QMediaFormat(format).supportedVideoCodecs(QMediaFormat::Encode));
}

QMediaFormat::AudioCodec Recording::audioCodecFor(QMediaFormat::FileFormat format) {
    const QList<QMediaFormat::AudioCodec> codecs =
        ordered(preferredAudioCodecs, QMediaFormat(format).supportedAudioCodecs(QMediaFormat::Encode));
    return codecs.isEmpty() ? QMediaFormat::AudioCodec::Unspecified : codecs.first();
}

Recording::Recording(QSettings *settings, FilePicker *picker, QObject *parent)
    : QObject(parent), m_settings(settings), m_picker(picker) {
    for (const QMediaFormat::FileFormat format : videoFileFormats())
        m_fileFormats << QVariantMap{{"value", int(format)},
                                     {"name", QMediaFormat::fileFormatName(format)},
                                     {"extension", extensionFor(format)}};

    m_fileFormat = m_settings->value("recording/fileFormat", int(QMediaFormat::Matroska)).toInt();
    m_videoCodec = m_settings->value("recording/videoCodec", int(QMediaFormat::VideoCodec::H264)).toInt();
    m_recordAudio = m_settings->value("recording/recordAudio", true).toBool();
    m_folder = m_settings->value("recording/folder", defaultFolder()).toString();
    update();

    if (m_picker) {
        connect(m_picker, &FilePicker::folderSelected, this, [this](const QUrl &url) {
            if (!url.isLocalFile())
                return;
            m_folder = url.toLocalFile();
            save();
            emit changed();
        });
        connect(m_picker, &FilePicker::failed, this, [this](const QString &message) {
            m_error = message;
            emit errorChanged();
        });
    }
}

void Recording::update() {
    // A saved format that this Qt cannot write changes to the first format that it can write.
    QList<int> formats;
    for (const QVariant &item : std::as_const(m_fileFormats))
        formats << item.toMap().value("value").toInt();
    if (!formats.contains(m_fileFormat))
        m_fileFormat = formats.isEmpty() ? int(QMediaFormat::UnspecifiedFormat) : formats.first();

    const auto format = QMediaFormat::FileFormat(m_fileFormat);
    const QList<QMediaFormat::VideoCodec> codecs = videoCodecsFor(format);
    m_videoCodecs.clear();
    for (const QMediaFormat::VideoCodec codec : codecs)
        m_videoCodecs << QVariantMap{{"value", int(codec)}, {"name", QMediaFormat::videoCodecDescription(codec)}};
    if (!codecs.contains(QMediaFormat::VideoCodec(m_videoCodec)))
        m_videoCodec = codecs.isEmpty() ? int(QMediaFormat::VideoCodec::Unspecified) : int(codecs.first());
    m_audioCodec = int(audioCodecFor(format));
}

void Recording::setFileFormat(int format) {
    if (format == m_fileFormat)
        return;
    m_fileFormat = format;
    update();
    save();
    emit changed();
}

void Recording::setVideoCodec(int codec) {
    if (codec == m_videoCodec || !videoCodecsFor(QMediaFormat::FileFormat(m_fileFormat)).contains(QMediaFormat::VideoCodec(codec)))
        return;
    m_videoCodec = codec;
    save();
    emit changed();
}

void Recording::setRecordAudio(bool on) {
    if (on == m_recordAudio)
        return;
    m_recordAudio = on;
    save();
    emit changed();
}

QString Recording::audioCodecName() const {
    const auto codec = QMediaFormat::AudioCodec(m_audioCodec);
    return codec == QMediaFormat::AudioCodec::Unspecified ? QString() : QMediaFormat::audioCodecName(codec);
}

QString Recording::folderDisplay() const {
    const QString home = QDir::homePath();
    if (m_folder == home)
        return QStringLiteral("~");
    if (m_folder.startsWith(home + "/"))
        return "~" + m_folder.mid(home.size());
    return m_folder;
}

void Recording::save() {
    m_settings->setValue("recording/fileFormat", m_fileFormat);
    m_settings->setValue("recording/videoCodec", m_videoCodec);
    m_settings->setValue("recording/recordAudio", m_recordAudio);
    m_settings->setValue("recording/folder", m_folder);
}

QUrl Recording::nextFile() const {
    if (!QDir().mkpath(m_folder))
        return QUrl();
    const QString stem = QStringLiteral("HDMI Capture %1").arg(QDateTime::currentDateTime().toString("yyyy-MM-dd HH.mm.ss"));
    const QString extension = extensionFor(QMediaFormat::FileFormat(m_fileFormat));
    QString path = QDir(m_folder).filePath(stem + "." + extension);
    // Two recordings in the same second get a number.
    for (int i = 2; QFileInfo::exists(path); ++i)
        path = QDir(m_folder).filePath(QStringLiteral("%1 (%2).%3").arg(stem).arg(i).arg(extension));
    return QUrl::fromLocalFile(path);
}

void Recording::discardEmpty(const QUrl &file) const {
    const QFileInfo info(file.toLocalFile());
    if (file.isLocalFile() && info.isFile() && info.size() < 16 * 1024)
        QFile::remove(info.filePath());
}

void Recording::chooseFolder() {
    if (!m_error.isEmpty()) {
        m_error.clear();
        emit errorChanged();
    }
    if (m_picker)
        m_picker->chooseFolder(m_folder);
}
