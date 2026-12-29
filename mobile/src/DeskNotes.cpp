#include "DeskNotes.h"

#include <QCoreApplication>
#include <QLoggingCategory>

#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
#define OKSASDR_DBUS_NOTES 1
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#endif
#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <shellapi.h>
#include <windowsx.h>

#include <utility>
#endif

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

DeskNotes* DeskNotes::instance()
{
    static auto* notes = new DeskNotes(QCoreApplication::instance());
    return notes;
}

DeskNotes::DeskNotes(QObject* parent)
    : QObject(parent)
{
#ifdef OKSASDR_DBUS_NOTES
    const QString service = QStringLiteral("org.freedesktop.Notifications");
    const QString path = QStringLiteral("/org/freedesktop/Notifications");
    QDBusConnection bus = QDBusConnection::sessionBus();
    bus.connect(service, path, service, QStringLiteral("ActionInvoked"), this, SLOT(onAction(uint,QString)));
    bus.connect(service, path, service, QStringLiteral("NotificationClosed"), this, SLOT(onClosed(uint,uint)));
    // The desktop session ends: a watch left behind would show nothing in the
    // next one and keep that one's own from starting.
    bus.connect(QString(), QStringLiteral("/org/freedesktop/DBus/Local"), QStringLiteral("org.freedesktop.DBus.Local"),
                QStringLiteral("Disconnected"), this, SIGNAL(endAsked()));
#endif
}

void DeskNotes::onAction(uint id, const QString& key)
{
    const auto it = m_links.constFind(id);
    if (it != m_links.constEnd() && key == QLatin1String("default")) {
        const QUrl link = *it;
        m_links.erase(it);
        emit tapped(link);
    }
}

void DeskNotes::onClosed(uint id, uint)
{
    m_links.remove(id);
}

#ifndef Q_OS_WIN

DeskNotes::~DeskNotes() = default;

void DeskNotes::keepIcon() {}

void DeskNotes::canShow(std::function<void(bool)> then)
{
#ifdef OKSASDR_DBUS_NOTES
    // Asked of the service itself: it may be one that starts when it is needed.
    const QDBusMessage call = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.Notifications"),
                                                             QStringLiteral("/org/freedesktop/Notifications"),
                                                             QStringLiteral("org.freedesktop.Notifications"), QStringLiteral("GetCapabilities"));
    auto* wait = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call, 3000), this);
    connect(wait, &QDBusPendingCallWatcher::finished, this, [then = std::move(then)](QDBusPendingCallWatcher* w) {
        w->deleteLater();
        then(!w->isError());
    });
#else
    then(false);
#endif
}

void DeskNotes::show(const QString& title, const QString& body, const QUrl& link, bool silent)
{
#ifdef OKSASDR_DBUS_NOTES
    // The service takes the picture as a file: the AppImage's own is gone
    // with it, so a copy goes to the cache once.
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/OksaSDR");
    const QString icon = folder + QStringLiteral("/oksasdr.png");
    if (!QFile::exists(icon)) {
        QDir().mkpath(folder);
        QFile::copy(QStringLiteral(":/oksasdr.png"), icon);
    }
    QDBusMessage call = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.Notifications"),
                                                       QStringLiteral("/org/freedesktop/Notifications"),
                                                       QStringLiteral("org.freedesktop.Notifications"), QStringLiteral("Notify"));
    // The body is markup to most desktops.
    call.setArguments({QStringLiteral("OksaSDR"), 0u, QUrl::fromLocalFile(icon).toString(), title, body.toHtmlEscaped(),
                       link.isEmpty() ? QStringList() : QStringList{QStringLiteral("default"), tr("Tune")},
                       QVariantMap{{QStringLiteral("desktop-entry"), QStringLiteral("oksasdr")},
                                   {QStringLiteral("suppress-sound"), silent}}, -1});
    auto* wait = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), this);
    connect(wait, &QDBusPendingCallWatcher::finished, this, [this, link](QDBusPendingCallWatcher* w) {
        const QDBusPendingReply<uint> reply = *w;
        w->deleteLater();
        if (reply.isError()) {
            qCWarning(lcMobile).noquote() << "alert: this desktop showed no notification:" << reply.error().message();
        } else if (!link.isEmpty()) {
            m_links.insert(reply.value(), link);
        }
    });
#else
    Q_UNUSED(title)
    Q_UNUSED(body)
    Q_UNUSED(link)
    Q_UNUSED(silent)
#endif
}

#else // Q_OS_WIN

namespace {
constexpr UINT kIconMsg = WM_APP + 1;
constexpr UINT kIconId = 1;
constexpr UINT kOpen = 1;
constexpr UINT kStop = 2;

LRESULT CALLBACK notesProc(HWND window, UINT msg, WPARAM w, LPARAM l)
{
    auto* notes = reinterpret_cast<DeskNotes*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (notes && notes->message(window, msg, w, l)) {
        return 0;
    }
    return DefWindowProcW(window, msg, w, l);
}

template <size_t N>
void put(wchar_t (&to)[N], const QString& from)
{
    const QString cut = from.left(qsizetype(N) - 1);
    const qsizetype n = cut.toWCharArray(to);
    to[n] = L'\0';
}
} // namespace

DeskNotes::~DeskNotes()
{
    icon(false);
    if (m_window) {
        SetWindowLongPtrW(HWND(m_window), GWLP_USERDATA, 0);
        DestroyWindow(HWND(m_window));
    }
}

// A window nobody sees: the icon's clicks come to it. A real one, not a
// message-only one, which would hear nothing of a new taskbar or of the end
// of the session.
bool DeskNotes::ready()
{
    if (m_window) {
        return true;
    }
    const HINSTANCE self = GetModuleHandleW(nullptr);
    WNDCLASSW c{};
    c.lpfnWndProc = notesProc;
    c.hInstance = self;
    c.lpszClassName = L"OksaSDRAlert";
    RegisterClassW(&c);
    const HWND window = CreateWindowExW(0, c.lpszClassName, L"OksaSDR Alert", WS_OVERLAPPED, 0, 0, 0, 0, nullptr, nullptr, self, nullptr);
    if (!window) {
        qCWarning(lcMobile) << "alert: no window for the notifications, error" << GetLastError();
        return false;
    }
    SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    m_window = window;
    m_taskbarMsg = RegisterWindowMessageW(L"TaskbarCreated");
    return true;
}

void DeskNotes::icon(bool on)
{
    if (on == m_iconOn || (on && !ready())) {
        return;
    }
    NOTIFYICONDATAW n{};
    n.cbSize = sizeof n;
    n.hWnd = HWND(m_window);
    n.uID = kIconId;
    if (!on) {
        Shell_NotifyIconW(NIM_DELETE, &n);
        m_iconOn = false;
        return;
    }
    // The program's own icon, as Explorer shows it.
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    HICON exeIcon = nullptr;
    ExtractIconExW(path, 0, nullptr, &exeIcon, 1);
    n.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP | NIF_SHOWTIP;
    n.uCallbackMessage = kIconMsg;
    n.hIcon = exeIcon ? exeIcon : LoadIconW(nullptr, IDI_APPLICATION);
    put(n.szTip, m_keep ? tr("OksaSDR Alert is watching for your DX") : QStringLiteral("OksaSDR"));
    m_iconOn = Shell_NotifyIconW(NIM_ADD, &n) != FALSE;
    if (m_iconOn) {
        n.uVersion = NOTIFYICON_VERSION_4;
        Shell_NotifyIconW(NIM_SETVERSION, &n);
    } else {
        qCWarning(lcMobile) << "alert: Windows took no icon for the notifications";
    }
    if (exeIcon) {
        DestroyIcon(exeIcon);
    }
}

void DeskNotes::canShow(std::function<void(bool)> then)
{
    then(true);
}

void DeskNotes::keepIcon()
{
    m_keep = true;
    icon(true);
}

void DeskNotes::show(const QString& title, const QString& body, const QUrl& link, bool silent)
{
    icon(true);
    if (!m_iconOn) {
        return;
    }
    m_link = link;
    NOTIFYICONDATAW n{};
    n.cbSize = sizeof n;
    n.hWnd = HWND(m_window);
    n.uID = kIconId;
    n.uFlags = NIF_INFO;
    put(n.szInfoTitle, title);
    put(n.szInfo, body);
    // The app plays its own sound; the watch without a window has none, and
    // lets Windows play the notification's.
    n.dwInfoFlags = m_keep && !silent ? NIIF_USER : (NIIF_USER | NIIF_NOSOUND);
    if (!Shell_NotifyIconW(NIM_MODIFY, &n)) {
        qCWarning(lcMobile) << "alert: Windows showed no notification";
    }
}

bool DeskNotes::message(void* window, unsigned int msg, quintptr w, qintptr l)
{
    if (msg == m_taskbarMsg && m_taskbarMsg != 0) {
        // Explorer started again: its icons are gone.
        if (std::exchange(m_iconOn, false)) {
            icon(true);
        }
        return true;
    }
    if (msg == WM_CLOSE || (msg == WM_ENDSESSION && w != 0)) {
        emit endAsked();
        return true;
    }
    if (msg != kIconMsg) {
        return false;
    }
    switch (LOWORD(l)) {
    case NIN_BALLOONUSERCLICK: {
        const QUrl link = std::exchange(m_link, {});
        if (!m_keep) {
            icon(false);
        }
        if (!link.isEmpty()) {
            emit tapped(link);
        }
        break;
    }
    case NIN_BALLOONTIMEOUT:
        // Seen or not, it is in Windows' own list no longer than its icon is.
        break;
    case NIN_SELECT:
    case NIN_KEYSELECT:
        emit openAsked();
        break;
    case WM_CONTEXTMENU: {
        const HMENU menu = CreatePopupMenu();
        const auto text = [](const QString& s) { return reinterpret_cast<const wchar_t*>(s.utf16()); };
        const QString open = tr("Open OksaSDR");
        const QString stop = tr("Stop watching until OksaSDR is opened");
        AppendMenuW(menu, MF_STRING, kOpen, text(open));
        if (m_keep) {
            AppendMenuW(menu, MF_STRING, kStop, text(stop));
        }
        // Without the front the menu would stay up when another place is
        // clicked.
        SetForegroundWindow(HWND(window));
        const UINT picked = UINT(TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, GET_X_LPARAM(LONG_PTR(w)),
                                                GET_Y_LPARAM(LONG_PTR(w)), 0, HWND(window), nullptr));
        DestroyMenu(menu);
        if (picked == kOpen) {
            emit openAsked();
        } else if (picked == kStop) {
            emit stopAsked();
        }
        break;
    }
    default:
        break;
    }
    return true;
}

#endif

} // namespace AetherSDR::mobile
