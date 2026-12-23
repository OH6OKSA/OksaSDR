// Roadmap 480: see SerialLink.h.
#include "SerialLink.h"

#include <QDir>
#include <QTimer>

#if defined(Q_OS_WIN)
#include <windows.h>
#elif !defined(Q_OS_IOS) && !defined(Q_OS_ANDROID)
#include <QSocketNotifier>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace AetherSDR::mobile {

SerialLink::SerialLink(QObject* parent)
    : QObject(parent)
{
}

SerialLink::~SerialLink()
{
    close();
}

bool SerialLink::supported()
{
#if defined(Q_OS_IOS) || defined(Q_OS_ANDROID)
    return false;
#else
    return true;
#endif
}

QStringList SerialLink::ports()
{
    QStringList out;
#if defined(Q_OS_WIN)
    wchar_t target[512];
    for (int i = 1; i <= 64; ++i) {
        const QString name = QStringLiteral("COM%1").arg(i);
        if (QueryDosDeviceW(reinterpret_cast<const wchar_t*>(name.utf16()), target, 512) != 0) {
            out << name;
        }
    }
#elif !defined(Q_OS_IOS) && !defined(Q_OS_ANDROID)
    const QDir dev(QStringLiteral("/dev"));
    for (const QString& n : dev.entryList({QStringLiteral("ttyUSB*"), QStringLiteral("ttyACM*"), QStringLiteral("cu.usb*"),
                                           QStringLiteral("cu.SLAB*"), QStringLiteral("cu.wchusb*")},
                                          QDir::System, QDir::Name)) {
        out << QStringLiteral("/dev/") + n;
    }
#endif
    return out;
}

bool SerialLink::isOpen() const
{
#if defined(Q_OS_WIN)
    return m_handle != nullptr;
#else
    return m_fd >= 0;
#endif
}

bool SerialLink::open(const QString& port, int baud)
{
    close();
    m_port = port;
    m_error.clear();
#if defined(Q_OS_IOS) || defined(Q_OS_ANDROID)
    Q_UNUSED(baud);
    m_error = tr("Serial ports are not available on this device.");
    return false;
#elif defined(Q_OS_WIN)
    const QString path = port.startsWith(QLatin1String("\\\\.\\")) ? port : QStringLiteral("\\\\.\\") + port;
    HANDLE h = CreateFileW(reinterpret_cast<const wchar_t*>(path.utf16()), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                           OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        m_error = tr("%1 could not be opened (error %2).").arg(port).arg(GetLastError());
        return false;
    }
    DCB dcb{};
    dcb.DCBlength = sizeof(dcb);
    GetCommState(h, &dcb);
    dcb.BaudRate = DWORD(baud);
    dcb.ByteSize = 8;
    dcb.Parity = NOPARITY;
    dcb.StopBits = ONESTOPBIT;
    dcb.fBinary = TRUE;
    dcb.fParity = FALSE;
    dcb.fOutxCtsFlow = FALSE;
    dcb.fOutxDsrFlow = FALSE;
    dcb.fDtrControl = DTR_CONTROL_ENABLE;
    dcb.fRtsControl = RTS_CONTROL_ENABLE;
    dcb.fOutX = FALSE;
    dcb.fInX = FALSE;
    if (!SetCommState(h, &dcb)) {
        m_error = tr("%1: the port settings were refused (error %2).").arg(port).arg(GetLastError());
        CloseHandle(h);
        return false;
    }
    COMMTIMEOUTS t{};
    t.ReadIntervalTimeout = MAXDWORD;  // ReadFile returns at once
    t.WriteTotalTimeoutConstant = 500;
    SetCommTimeouts(h, &t);
    m_handle = h;
    m_poll = new QTimer(this);
    m_poll->setInterval(40);
    connect(m_poll, &QTimer::timeout, this, &SerialLink::readAvailable);
    m_poll->start();
    return true;
#else
    const QByteArray path = port.toLocal8Bit();
    const int fd = ::open(path.constData(), O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (fd < 0) {
        m_error = tr("%1 could not be opened: %2").arg(port, QString::fromLocal8Bit(std::strerror(errno)));
        return false;
    }
    termios tio{};
    if (tcgetattr(fd, &tio) != 0) {
        m_error = tr("%1 is not a serial port.").arg(port);
        ::close(fd);
        return false;
    }
    cfmakeraw(&tio);
    speed_t speed = B115200;
    switch (baud) {
    case 9600: speed = B9600; break;
    case 19200: speed = B19200; break;
    case 38400: speed = B38400; break;
    case 57600: speed = B57600; break;
    default: speed = B115200; break;
    }
    cfsetispeed(&tio, speed);
    cfsetospeed(&tio, speed);
    tio.c_cflag |= CLOCAL | CREAD;
    tio.c_cflag &= ~(PARENB | CSTOPB | CSIZE);
    tio.c_cflag |= CS8;
#ifdef CRTSCTS
    tio.c_cflag &= ~CRTSCTS;
#endif
    tio.c_cc[VMIN] = 0;
    tio.c_cc[VTIME] = 0;
    if (tcsetattr(fd, TCSANOW, &tio) != 0) {
        m_error = tr("%1: the port settings were refused.").arg(port);
        ::close(fd);
        return false;
    }
    tcflush(fd, TCIOFLUSH);
    m_fd = fd;
    m_notifier = new QSocketNotifier(fd, QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, &SerialLink::readAvailable);
    return true;
#endif
}

void SerialLink::close()
{
#if defined(Q_OS_WIN)
    if (m_poll) {
        m_poll->stop();
        m_poll->deleteLater();
        m_poll = nullptr;
    }
    if (m_handle) {
        CloseHandle(static_cast<HANDLE>(m_handle));
        m_handle = nullptr;
    }
#elif !defined(Q_OS_IOS) && !defined(Q_OS_ANDROID)
    if (m_notifier) {
        m_notifier->setEnabled(false);
        m_notifier->deleteLater();
        m_notifier = nullptr;
    }
    if (m_fd >= 0) {
        ::close(m_fd);
        m_fd = -1;
    }
#endif
}

bool SerialLink::write(const QByteArray& data)
{
#if defined(Q_OS_WIN)
    if (!m_handle) return false;
    DWORD n = 0;
    return WriteFile(static_cast<HANDLE>(m_handle), data.constData(), DWORD(data.size()), &n, nullptr) && n == DWORD(data.size());
#elif !defined(Q_OS_IOS) && !defined(Q_OS_ANDROID)
    if (m_fd < 0) return false;
    return ::write(m_fd, data.constData(), size_t(data.size())) == data.size();
#else
    Q_UNUSED(data);
    return false;
#endif
}

void SerialLink::readAvailable()
{
#if defined(Q_OS_WIN)
    char buf[1024];
    if (!m_handle) return;
    DWORD n = 0;
    if (!ReadFile(static_cast<HANDLE>(m_handle), buf, sizeof(buf), &n, nullptr)) {
        const QString why = tr("%1 lost (error %2).").arg(m_port).arg(GetLastError());
        close();
        emit lost(why);
        return;
    }
    if (n > 0) {
        emit received(QByteArray(buf, int(n)));
    }
#elif !defined(Q_OS_IOS) && !defined(Q_OS_ANDROID)
    char buf[1024];
    if (m_fd < 0) return;
    const ssize_t n = ::read(m_fd, buf, sizeof(buf));
    if (n > 0) {
        emit received(QByteArray(buf, int(n)));
    } else if (n == 0 || (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK)) {
        const QString why = tr("%1 lost (unplugged?).").arg(m_port);
        close();
        emit lost(why);
    }
#endif
}

} // namespace AetherSDR::mobile
