#pragma once

#include <QHash>
#include <QObject>
#include <QString>
#include <QUrl>

#include <functional>

namespace AetherSDR::mobile {

// A notification of the desktop itself on Windows and Linux (roadmap 563):
// Windows through the program's icon beside the clock, Linux through the
// desktop's notification service (org.freedesktop.Notifications). Nothing on
// the other platforms: theirs are in PushNotes.
//
// The app and the alert watch without a window (DeskWatch) both use it, so it
// needs no window and no QGuiApplication.
class DeskNotes : public QObject {
    Q_OBJECT

public:
    static DeskNotes* instance();
    ~DeskNotes() override;

    // A click on it brings `link` to tapped(), when there is one.
    // Whether the desktop has something that shows notifications.
    void canShow(std::function<void(bool)> then);
    // silent: the app plays the alert's sound, or none is wanted.
    void show(const QString& title, const QString& body, const QUrl& link, bool silent = false);
    // Windows: the icon stays, with a menu to open OksaSDR and to stop the
    // watch. Linux desktops have no such place in common.
    void keepIcon();

signals:
    void tapped(const QUrl& link);
    void openAsked();
    void stopAsked();
    // Windows is ending the session or an installer asks for the files.
    void endAsked();

private slots:
    void onAction(uint id, const QString& key);
    void onClosed(uint id, uint reason);

private:
    explicit DeskNotes(QObject* parent = nullptr);

    QHash<uint, QUrl> m_links;   // Linux: the notifications still up
#ifdef Q_OS_WIN
public:
    // From the hidden window's procedure.
    bool message(void* window, unsigned int msg, quintptr w, qintptr l);

private:
    bool ready();
    void icon(bool on);
    void* m_window{nullptr};
    unsigned int m_taskbarMsg{0};
    bool m_iconOn{false};
    bool m_keep{false};
    QUrl m_link;
#endif
};

} // namespace AetherSDR::mobile
