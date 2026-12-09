#pragma once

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

// What the app needs to know about one of a device's formats, so choosing one
// can be tested without a device.
struct FormatInfo {
    QVideoFrameFormat::PixelFormat pixelFormat = QVideoFrameFormat::Format_Invalid;
    QSize resolution;
    float maxFps = 0;
};

// Frame arrival times over the last second: the measured frame rate, the
// average gap between frames, and how much the gaps vary.
class FrameClock {
public:
    void add(qint64 ms);
    void reset();
    double fps() const;
    double intervalMs() const;
    double jitterMs() const;

private:
    QList<qint64> m_times;
};

class Backend : public QObject {
    Q_OBJECT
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
    // Tests pass watchDevices = false, so they never see the machine's own
    // cameras and capture cards.
    explicit Backend(QObject *parent = nullptr, bool watchDevices = true);

    bool deviceAvailable() const { return !m_device.isNull(); }
    QCameraDevice cameraDevice() const { return m_device; }
    QCameraFormat cameraFormat() const { return m_format; }
    QString deviceName() const { return m_device.description(); }
    QString devicePath() const { return QString::fromUtf8(m_device.id()); }
    QString captureFormat() const;
    QSize captureSize() const { return m_format.resolution(); }
    double captureFps() const { return m_format.maxFrameRate(); }
    QString usbId() const { return m_usb.value("id").toString(); }
    int usbSpeed() const { return m_usb.value("speed").toInt(); }
    QString audioDevice() const { return m_audioDevice; }

    bool receiving() const { return m_receiving; }
    QSize frameSize() const { return m_frameSize; }
    double fps() const { return m_clock.fps(); }
    double intervalMs() const { return m_clock.intervalMs(); }
    double jitterMs() const { return m_clock.jitterMs(); }
    qint64 framesReceived() const { return m_frames; }
    QString decodedFormat() const { return m_decodedFormat; }
    QString colorSpace() const { return m_colorSpace; }
    bool fullRange() const { return m_fullRange; }

    // The sink the window's VideoOutput draws from; every frame it shows is
    // counted here.
    Q_INVOKABLE void watch(QVideoSink *sink);

    // Which of these camera names is an HDMI capture card, or -1.
    static int pickDevice(const QStringList &descriptions);
    // The format to capture in: the most pixels, then MJPEG, then the most
    // frames. Cheap cards list raw formats they can't actually deliver at
    // full size (they arrive as garbage), while MJPEG always works.
    static int pickFormat(const QList<FormatInfo> &formats);
    // The USB vendor:product and link speed in Mbit/s of a /dev/videoN,
    // read from sysfs.
    static QVariantMap usbInfo(const QString &devicePath, const QString &sysfs = "/sys/class/video4linux");

    // Called with each frame's arrival time; public so tests can feed it.
    void frameArrived(const QVideoFrame &frame, qint64 ms);

signals:
    void deviceChanged();
    void statsChanged();

private:
    void refresh();
    void signalLost();

    QMediaDevices *m_devices = nullptr;
    QCameraDevice m_device;
    QCameraFormat m_format;
    QVariantMap m_usb;
    QString m_audioDevice;

    QPointer<QVideoSink> m_sink;
    FrameClock m_clock;
    bool m_receiving = false;
    QSize m_frameSize;
    qint64 m_frames = 0;
    qint64 m_lastPublished = -1;
    QString m_decodedFormat;
    QString m_colorSpace;
    bool m_fullRange = false;
    // Fires when frames stop arriving: the source went away or was unplugged.
    QTimer m_silence;
};
