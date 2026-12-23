#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QStringList>

class QSocketNotifier;
class QTimer;

namespace AetherSDR::mobile {

// Roadmap 480: a plain serial port (115200 8N1 and the like) for a device on
// the desktop's USB, without Qt SerialPort (the mobile build leaves it out):
// termios on Linux and macOS, the Win32 COM API on Windows. Nothing on iOS
// and Android (no serial ports there): open() says so.
class SerialLink : public QObject {
    Q_OBJECT
public:
    explicit SerialLink(QObject* parent = nullptr);
    ~SerialLink() override;

    static bool supported();
    // The serial ports this computer has now (/dev/ttyUSB0, COM11 ...).
    static QStringList ports();

    bool open(const QString& port, int baud);
    void close();
    bool isOpen() const;
    QString error() const { return m_error; }
    QString portName() const { return m_port; }
    bool write(const QByteArray& data);

signals:
    void received(const QByteArray& data);
    void lost(const QString& why);

private:
    void readAvailable();
    QString m_port;
    QString m_error;
#if defined(Q_OS_WIN)
    void* m_handle{nullptr};
    QTimer* m_poll{nullptr};
#else
    int m_fd{-1};
    QSocketNotifier* m_notifier{nullptr};
#endif
};

} // namespace AetherSDR::mobile
