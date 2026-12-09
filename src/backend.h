// The backend finds the capture card, selects its format and measures the signal.
// The window (Main.qml) reads its properties as "backend".

#pragma once

#include <QAudioDevice>
#include <QCameraDevice>
#include <QCameraFormat>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QSize>
#include <QTimer>
#include <QVariantMap>
#include <QVideoFrameFormat>
#include <QVideoSink>

class QMediaDevices;

// One video format of a device.
// This copy of the data lets the tests check the format selection without a device.
struct FormatInfo {
    QVideoFrameFormat::PixelFormat pixelFormat = QVideoFrameFormat::Format_Invalid;
    QSize resolution;
    float maxFps = 0;
};

// Keeps the arrival times of the frames from the last second.
// From these times it calculates the frame rate, the mean interval and the jitter.
class FrameClock {
public:
    void add(qint64 ms);
    void reset();
    double fps() const;
    double intervalMs() const;
    // The standard deviation of the intervals, in milliseconds.
    double jitterMs() const;

private:
    QList<qint64> m_times;
};

class Backend : public QObject {
    Q_OBJECT
    // These properties change when a card is connected or disconnected.
    Q_PROPERTY(bool deviceAvailable READ deviceAvailable NOTIFY deviceChanged)
    Q_PROPERTY(QCameraDevice cameraDevice READ cameraDevice NOTIFY deviceChanged)
    Q_PROPERTY(QCameraFormat cameraFormat READ cameraFormat NOTIFY deviceChanged)
    Q_PROPERTY(QString deviceName READ deviceName NOTIFY deviceChanged)
    Q_PROPERTY(QString devicePath READ devicePath NOTIFY deviceChanged)
    Q_PROPERTY(QString captureFormat READ captureFormat NOTIFY deviceChanged)
    Q_PROPERTY(QSize captureSize READ captureSize NOTIFY deviceChanged)
    Q_PROPERTY(double captureFps READ captureFps NOTIFY deviceChanged)
    Q_PROPERTY(QString usbId READ usbId NOTIFY deviceChanged)
    Q_PROPERTY(int usbSpeed READ usbSpeed NOTIFY deviceChanged)
    Q_PROPERTY(QString audioDevice READ audioDevice NOTIFY deviceChanged)
    // The audio input of the card, for the recorder. It is null if there is no audio input.
    Q_PROPERTY(QAudioDevice audioInput READ audioInput NOTIFY deviceChanged)

    // These properties are the live signal statistics. They update two times each second.
    Q_PROPERTY(bool receiving READ receiving NOTIFY statsChanged)
    Q_PROPERTY(QSize frameSize READ frameSize NOTIFY statsChanged)
    Q_PROPERTY(double fps READ fps NOTIFY statsChanged)
    Q_PROPERTY(double intervalMs READ intervalMs NOTIFY statsChanged)
    Q_PROPERTY(double jitterMs READ jitterMs NOTIFY statsChanged)
    Q_PROPERTY(qint64 framesReceived READ framesReceived NOTIFY statsChanged)
    Q_PROPERTY(QString decodedFormat READ decodedFormat NOTIFY statsChanged)
    Q_PROPERTY(QString colorSpace READ colorSpace NOTIFY statsChanged)
    Q_PROPERTY(bool fullRange READ fullRange NOTIFY statsChanged)

public:
    // If watchDevices is false, the backend does not look for devices.
    // The tests use this, so that the cameras of the computer do not change the results.
    explicit Backend(QObject *parent = nullptr, bool watchDevices = true);

    bool deviceAvailable() const { return !m_device.isNull(); }
    QCameraDevice cameraDevice() const { return m_device; }
    QCameraFormat cameraFormat() const { return m_format; }
    QString deviceName() const { return m_device.description(); }
    // The V4L2 device node, for example /dev/video2.
    QString devicePath() const { return QString::fromUtf8(m_device.id()); }
    QString captureFormat() const;
    QSize captureSize() const { return m_format.resolution(); }
    double captureFps() const { return m_format.maxFrameRate(); }
    // The USB vendor and product id, for example 3188:1000.
    QString usbId() const { return m_usb.value("id").toString(); }
    // The USB link speed in Mbit/s, for example 480 or 5000.
    int usbSpeed() const { return m_usb.value("speed").toInt(); }
    // The name of the audio input of the card. It is empty if there is no audio input.
    QString audioDevice() const { return m_audioInput.description(); }
    QAudioDevice audioInput() const { return m_audioInput; }

    bool receiving() const { return m_receiving; }
    QSize frameSize() const { return m_frameSize; }
    double fps() const { return m_clock.fps(); }
    double intervalMs() const { return m_clock.intervalMs(); }
    double jitterMs() const { return m_clock.jitterMs(); }
    qint64 framesReceived() const { return m_frames; }
    QString decodedFormat() const { return m_decodedFormat; }
    QString colorSpace() const { return m_colorSpace; }
    bool fullRange() const { return m_fullRange; }

    // The window calls this with the sink of its VideoOutput.
    // The backend counts each frame that goes to the sink.
    Q_INVOKABLE void watch(QVideoSink *sink);

    // Returns the index of the first name that is a capture card, or -1.
    static int pickDevice(const QStringList &descriptions);
    // Returns the index of the best format, or -1. The order of preference is:
    // 1. The largest resolution.
    // 2. MJPEG. Some cards list raw formats at full size, but send corrupted frames in them.
    // 3. The highest frame rate.
    static int pickFormat(const QList<FormatInfo> &formats);
    // Reads the USB id and link speed of a V4L2 device node from sysfs.
    // Returns an empty map if the device is not a USB device.
    static QVariantMap usbInfo(const QString &devicePath, const QString &sysfs = "/sys/class/video4linux");

    // Records one frame and its arrival time in milliseconds.
    // It is public so that the tests can send frames.
    void frameArrived(const QVideoFrame &frame, qint64 ms);

signals:
    void deviceChanged();
    void statsChanged();

private:
    // Finds the capture card again. Qt calls it when a device is connected or disconnected.
    void refresh();
    // Clears the live statistics when no frame arrives for one second.
    void signalLost();

    QMediaDevices *m_devices = nullptr;
    QCameraDevice m_device;
    QCameraFormat m_format;
    QVariantMap m_usb;
    QAudioDevice m_audioInput;

    QPointer<QVideoSink> m_sink;
    FrameClock m_clock;
    bool m_receiving = false;
    QSize m_frameSize;
    qint64 m_frames = 0;
    qint64 m_lastPublished = -1;
    QString m_decodedFormat;
    QString m_colorSpace;
    bool m_fullRange = false;
    // Each frame starts this timer again. If it expires, the frames stopped.
    QTimer m_silence;
};
