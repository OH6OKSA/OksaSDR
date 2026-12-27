#pragma once

#include <QObject>
#include <QString>
#include <QUrl>

class QLocalServer;

namespace AetherSDR::mobile {

// How a link oksasdr://tune?... (roadmap 559) comes from another program to
// this one, on every platform; what it does is MobileEngine::openLink.
//
// iPhone, iPad, Mac (the iPad app): Info.plist's CFBundleURLTypes; Qt hands
// the link to the scheme's handler, at a cold start too.
// Android: LinkActivity (the manifest's intent filter), then Qt's handler.
// Windows, Linux: the system starts the program with the link as its
// argument. A copy that already runs gets it over a local socket, and the
// new one ends. The program registers itself for the scheme: Windows in the
// user's registry, Linux (the AppImage) with a desktop entry.
class LinkOpener : public QObject {
    Q_OBJECT
public:
    explicit LinkOpener(QObject* parent = nullptr);
    ~LinkOpener() override;

    // The link among the program's arguments, or "". With one, every other
    // argument is dropped from argc / argv: what a web page wrote into its
    // link must never become an option of this program or of Qt.
    static QString takeArgument(int& argc, char** argv);

    // The app's window in front (Windows, Linux).
    static void toFront();
    // Whether the app (a copy with a window) runs now for this user.
    static bool appRuns();
    // A path as a desktop entry's Exec wants it, quotes and all (Linux).
    static QString execQuoted(const QString& path);

    // Windows and Linux: true when a running copy took the link.
    bool handOver(const QString& link);
    void listen();
    void registerScheme();
    // No more links to this copy: it is closing.
    void stop();

    // The links from here on to `linkOpened`, the ones before it first.
    void start();

public slots:
    void open(const QUrl& url);

signals:
    void linkOpened(const QUrl& url);

private:
    static QString serverName();
    QLocalServer* m_server{nullptr};
    QList<QUrl> m_early;
    bool m_started{false};
};

} // namespace AetherSDR::mobile
