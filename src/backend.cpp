// See backend.h for what each part does.

#include "backend.h"

#include <QAudioDevice>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMediaDevices>
#include <QVideoFrame>
#include <cmath>

namespace {

// Returns the first line of a file, or an empty string.
QString readLine(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readLine()).trimmed() : QString();
}

// Returns the short name of a color space, or an empty string.
QString colorSpaceName(QVideoFrameFormat::ColorSpace space) {
    switch (space) {
    case QVideoFrameFormat::ColorSpace_BT601: return "BT.601";
    case QVideoFrameFormat::ColorSpace_BT709: return "BT.709";
    case QVideoFrameFormat::ColorSpace_AdobeRgb: return "Adobe RGB";
    case QVideoFrameFormat::ColorSpace_BT2020: return "BT.2020";
    default: return QString();
    }
}

} // namespace

void FrameClock::add(qint64 ms) {
    // Keep at least two times, so that a slow source still has an interval.
    m_times << ms;
    while (m_times.size() > 2 && m_times.constLast() - m_times.constFirst() > 1000)
        m_times.removeFirst();
}

void FrameClock::reset() { m_times.clear(); }

double FrameClock::intervalMs() const {
    if (m_times.size() < 2)
        return 0;
    return double(m_times.constLast() - m_times.constFirst()) / (m_times.size() - 1);
}

double FrameClock::fps() const {
    const double interval = intervalMs();
    return interval > 0 ? 1000.0 / interval : 0;
}

double FrameClock::jitterMs() const {
    if (m_times.size() < 3)
        return 0;
    const double mean = intervalMs();
    double sum = 0;
    for (qsizetype i = 1; i < m_times.size(); ++i) {
        const double d = double(m_times[i] - m_times[i - 1]) - mean;
        sum += d * d;
    }
    return std::sqrt(sum / (m_times.size() - 1));
}

Backend::Backend(QObject *parent, bool watchDevices) : QObject(parent) {
    m_silence.setSingleShot(true);
    m_silence.setInterval(1000);
    connect(&m_silence, &QTimer::timeout, this, &Backend::signalLost);

    if (watchDevices) {
        // Qt sends a signal when a device is connected or disconnected.
        // Thus the backend does not need to poll.
        m_devices = new QMediaDevices(this);
        connect(m_devices, &QMediaDevices::videoInputsChanged, this, &Backend::refresh);
        connect(m_devices, &QMediaDevices::audioInputsChanged, this, &Backend::refresh);
        refresh();
    }
}

int Backend::pickDevice(const QStringList &descriptions) {
    // Capture cards have no standard name. These words are in the names of most cards.
    // To support a new card, add a word from its name here.
    static const QStringList hints{"hdmi", "capture", "cam link", "elgato", "uvc grabber"};
    for (int i = 0; i < descriptions.size(); ++i)
        for (const QString &hint : hints)
            if (descriptions[i].contains(hint, Qt::CaseInsensitive))
                return i;
    return -1;
}

int Backend::pickFormat(const QList<FormatInfo> &formats) {
    int best = -1;
    auto key = [&](int i) {
        const FormatInfo &f = formats[i];
        return std::make_tuple(qint64(f.resolution.width()) * f.resolution.height(),
                               f.pixelFormat == QVideoFrameFormat::Format_Jpeg, int(std::lround(f.maxFps)));
    };
    for (int i = 0; i < formats.size(); ++i)
        if (best < 0 || key(i) > key(best))
            best = i;
    return best;
}

QVariantMap Backend::usbInfo(const QString &devicePath, const QString &sysfs) {
    // /sys/class/video4linux/videoN/device links to the USB interface.
    // The parent folder of the interface is the USB device. It has the ids and the speed.
    const QString node = QFileInfo(devicePath).fileName();
    const QString interface = QFileInfo(sysfs + "/" + node + "/device").canonicalFilePath();
    if (interface.isEmpty())
        return {};
    const QString usb = QFileInfo(interface).absolutePath();
    const QString vendor = readLine(usb + "/idVendor");
    const QString product = readLine(usb + "/idProduct");
    if (vendor.isEmpty() || product.isEmpty())
        return {};
    return {{"id", vendor + ":" + product}, {"speed", readLine(usb + "/speed").toInt()}};
}

void Backend::refresh() {
    const QList<QCameraDevice> inputs = QMediaDevices::videoInputs();
    QStringList names;
    for (const QCameraDevice &input : inputs)
        names << input.description();
    const int index = pickDevice(names);
    const QCameraDevice device = index >= 0 ? inputs[index] : QCameraDevice();

    // Most cards also have an audio input with the same name as the video input.
    // Find it. Ignore PulseAudio "monitor" sources, because they are outputs.
    QString audio;
    if (!device.isNull()) {
        for (const QAudioDevice &input : QMediaDevices::audioInputs())
            if (input.description().contains(device.description(), Qt::CaseInsensitive)
                || (pickDevice({input.description()}) >= 0 && !input.description().contains("monitor", Qt::CaseInsensitive)))
                audio = input.description();
    }

    if (device == m_device && audio == m_audioDevice)
        return;

    m_device = device;
    m_audioDevice = audio;
    m_format = QCameraFormat();
    m_usb.clear();
    if (!device.isNull()) {
        const QList<QCameraFormat> formats = device.videoFormats();
        QList<FormatInfo> infos;
        for (const QCameraFormat &format : formats)
            infos << FormatInfo{format.pixelFormat(), format.resolution(), format.maxFrameRate()};
        const int best = pickFormat(infos);
        if (best >= 0)
            m_format = formats[best];
        m_usb = usbInfo(devicePath());
    }
    emit deviceChanged();
}

QString Backend::captureFormat() const {
    if (m_format.isNull())
        return QString();
    const auto pixel = m_format.pixelFormat();
    if (pixel == QVideoFrameFormat::Format_Jpeg)
        return "MJPEG";
    if (pixel == QVideoFrameFormat::Format_YUYV)
        return "YUYV 4:2:2";
    return QVideoFrameFormat::pixelFormatToString(pixel);
}

void Backend::watch(QVideoSink *sink) {
    if (m_sink)
        disconnect(m_sink, nullptr, this, nullptr);
    m_sink = sink;
    if (sink)
        connect(sink, &QVideoSink::videoFrameChanged, this, [this](const QVideoFrame &frame) {
            frameArrived(frame, QDateTime::currentMSecsSinceEpoch());
        });
}

void Backend::frameArrived(const QVideoFrame &frame, qint64 ms) {
    if (!frame.isValid())
        return;
    ++m_frames;
    m_clock.add(ms);
    m_silence.start();

    // Frames arrive 30 or 60 times each second.
    // Update the window only two times each second. A person cannot read numbers faster.
    const bool first = !m_receiving;
    if (!first && m_lastPublished >= 0 && ms - m_lastPublished < 500)
        return;
    m_lastPublished = ms;
    m_receiving = true;
    m_frameSize = frame.size();
    m_decodedFormat = QVideoFrameFormat::pixelFormatToString(frame.pixelFormat());
    m_colorSpace = colorSpaceName(frame.surfaceFormat().colorSpace());
    m_fullRange = frame.surfaceFormat().colorRange() == QVideoFrameFormat::ColorRange_Full;
    emit statsChanged();
}

void Backend::signalLost() {
    m_receiving = false;
    m_clock.reset();
    m_lastPublished = -1;
    emit statsChanged();
}
