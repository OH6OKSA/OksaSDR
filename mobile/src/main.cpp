#include "core/KiwiSdrClient.h"
#include "AudioSession.h"
#include "DevLink.h"
#include "DeskNotes.h"
#include "DeskWatch.h"
#include "LinkOpener.h"
#include "ShotPlan.h"
#include "PencilMenus.h"
#include "StallWatch.h"
#include "EchoAudit.h"
#include "LogBuffer.h"
#include "MobileEngine.h"
#include "TwoRadios.h"
#include "Ft8Engine.h"
#include "core/AudioEngine.h"
#include "models/BandSettings.h"
#include "DeviceId.h"
#if defined(Q_OS_IOS)
#include "SignedEntitlements.h"
#endif
// The app's own channel: the log buffer (the Log page, a log sent to the
// developer, the developer link) keeps aether.mobile lines, not qInfo()'s.
Q_DECLARE_LOGGING_CATEGORY(lcMobile)
#include "TextScale.h"
#include "CallsignSpeech.h"
#include "TrackpadScrollPhases.h"

extern "C" {
#include <ft8/message.h>
}
#ifdef Q_OS_ANDROID
#include "../android/AndroidJni.h"
#endif

#include "core/AppSettings.h"
#include "core/QtAudioBackendGuard.h"
#include "models/Nr2SettingsModel.h"

#include <QCommandLineParser>
#include <QDir>
#include <QFont>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QLoggingCategory>
#include <QThread>
#include <qpa/qwindowsysteminterface.h>
#include <QDateTime>
#include <QGuiApplication>
#include <QSurfaceFormat>
#include <QSysInfo>
#include <QQmlApplicationEngine>
#include <QQuickImageProvider>
#include <QQuickStyle>
#include <QMetaEnum>
#include <QKeyEvent>
#include <QQuickWindow>
#include <QSocketNotifier>
#include <QIcon>
#include <QScreen>
#include <QQuickItem>
#include <QTimer>
#include <QRawFont>
#include <QGlyphRun>
#include <QTextLayout>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QUrl>
#include <QEventLoop>
#include <QWheelEvent>

#include <algorithm>
#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
#include <csignal>
#include <unistd.h>
#endif
#include <cmath>
#include <cstring>
#include <functional>
#include <memory>

// Objects named `name` under `root`, including inside Loader-made items
// (those have no QObject parent, so findChildren() alone misses them):
// the visual tree is walked too.
// Development (--wheel-test): which objects a wheel event visits.
class WheelTrace : public QObject {
public:
    bool on = false;
    bool eventFilter(QObject* receiver, QEvent* event) override
    {
        if (on && event->type() == QEvent::Wheel) {
            qInfo().noquote() << "wheel-test: trace" << receiver->metaObject()->className() << receiver->objectName()
                              << "accepted" << event->isAccepted();
        }
        return false;
    }
};

// --screenshot's picture could not be saved: the run's exit status is 2
// even when a test ends the run.
static bool g_screenshotFailed = false;

static QList<QObject*> findNamedObjects(QObject* root, const QString& name)
{
    QList<QObject*> found = root->findChildren<QObject*>(name);
    std::function<void(QQuickItem*)> walk = [&](QQuickItem* item) {
        if (item->objectName() == name && !found.contains(item)) {
            found << item;
        }
        for (QObject* child : item->children()) {
            if (child->objectName() == name && !found.contains(child)) {
                found << child;
            }
        }
        for (QQuickItem* child : item->childItems()) {
            walk(child);
        }
    };
    if (auto* window = qobject_cast<QQuickWindow*>(root)) {
        walk(window->contentItem());
    }
    return found;
}

#if !defined(Q_OS_IOS) && !defined(Q_OS_MACOS)
Q_LOGGING_CATEGORY(lcFonts, "aether.mobile.android")
// Qt falls back from Roboto only to a few Android fonts, so symbols the UI
// uses drew as boxes (☰ ▾ ⌫ before, then ✎ on the saved radios: Android's
// own Noto Sans Symbols is a subset). The app's own symbol fonts (subsets
// of Noto Sans Symbols 2 and Noto Sans Math, mobile/fonts) and the
// system's Noto symbol fonts are registered as fallbacks for common-script
// text. The desktop build does it with AETHER_SYMBOL_FONTS=1, for testing.
static void addAndroidSymbolFallbacks()
{
    // Every symbol the UI draws as text.
    const QString symbols = QStringLiteral("\u2630\u22EF\u25BE\u232B\u25CF\u2713\u2715\u270E\u2325\u21C4"
                                           "\u2192\u25B2\u25A0\u2022\u2605\u2606");
    QStringList families;
    auto add = [&families](const QString& path) {
        const int id = QFontDatabase::addApplicationFont(path);
        for (const QString& family : QFontDatabase::applicationFontFamilies(id)) {
            if (!families.contains(family)) {
                families << family;
                QFontDatabase::addApplicationFallbackFontFamily(QChar::Script_Common, family);
            }
        }
    };
    add(QStringLiteral(":/fonts/NotoSansSymbols2-Subset.ttf"));
    add(QStringLiteral(":/fonts/NotoSansMath-Subset.ttf"));
    const QDir dir(QStringLiteral("/system/fonts"));
    for (const QString& file : dir.entryList({QStringLiteral("*Symbols*.ttf"), QStringLiteral("*Symbols*.otf")})) {
        add(dir.filePath(file));
    }
    // Checked as the text is laid out, with every fallback the system
    // gives: a symbol is missing only when no font draws it (the registered
    // fonts alone named ☰ ▾ ⌫ missing on phones that drew them).
    QString missing;
    QStringList drawnBy;
    for (const QChar c : symbols) {
        QTextLayout layout(QString(c), QGuiApplication::font());
        layout.beginLayout();
        layout.createLine();
        layout.endLayout();
        bool drawn = false;
        for (const QGlyphRun& run : layout.glyphRuns()) {
            const QList<quint32> glyphs = run.glyphIndexes();
            if (!glyphs.isEmpty() && !glyphs.contains(0u)) {
                drawn = true;
                const QString family = run.rawFont().familyName();
                if (!drawnBy.contains(family)) {
                    drawnBy << family;
                }
            }
        }
        if (!drawn) {
            missing += c;
        }
    }
    qCInfo(lcFonts).noquote() << "symbol fonts:" << families.join(QStringLiteral(", "))
                      << "drawn by:" << drawnBy.join(QStringLiteral(", "))
                      << "missing:" << (missing.isEmpty() ? QStringLiteral("none") : missing);
}
#endif

#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
// Ctrl+C in a terminal, or SIGTERM when the session ends: the app quits as
// from its window, so what it keeps on quitting (the window's size and
// place, a clean goodbye to the radio) is kept (roadmap 91).
static int g_quitPipe[2] = {-1, -1};

static void quitOnSignal(int)
{
    const char c = 1;
    (void)!::write(g_quitPipe[1], &c, 1);
}

static void installQuitSignals(QCoreApplication* app)
{
    if (::pipe(g_quitPipe) != 0) {
        return;
    }
    auto* notifier = new QSocketNotifier(g_quitPipe[0], QSocketNotifier::Read, app);
    QObject::connect(notifier, &QSocketNotifier::activated, app, [] {
        char c = 0;
        (void)!::read(g_quitPipe[0], &c, 1);
        qInfo() << "quit signal: quitting";
        QCoreApplication::quit();
    });
    struct sigaction action{};
    action.sa_handler = quitOnSignal;
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_RESTART;
    sigaction(SIGTERM, &action, nullptr);
    sigaction(SIGINT, &action, nullptr);
}
#endif

#if !defined(Q_OS_IOS) && !defined(Q_OS_ANDROID)
// The desktop window (roadmap 91): its size and place as the operator left
// them, else a first size that fits the screen; the layouts follow the
// window's size as on a tablet in Split View. The place is the window
// system's on Wayland.
static void keepDesktopGeometry(QQuickWindow* window)
{
    const QString key = QStringLiteral("DesktopWindowGeometry");
    const QStringList saved = AetherSDR::AppSettings::instance().value(key).toString().split(QLatin1Char(','));
    QRect r;
    if (saved.size() >= 4) {
        r = QRect(saved.at(0).toInt(), saved.at(1).toInt(), saved.at(2).toInt(), saved.at(3).toInt());
    }
    if (QScreen* screen = window->screen()) {
        const QRect area = screen->availableGeometry();
        if (!r.isValid()) {
            r = QRect(QPoint(), QSize(1366, 1024).boundedTo(area.size() * 0.9));
            r.moveCenter(area.center());
        }
        r.setSize(r.size().boundedTo(screen->availableVirtualSize()));
        if (!screen->availableVirtualGeometry().intersects(r)) {
            r.moveCenter(area.center());
        }
    }
    if (r.isValid()) {
        window->resize(r.size());
        window->setPosition(r.topLeft());
    }
    const bool maximize = saved.size() >= 5 && saved.at(4) == QLatin1String("max");
    if (maximize) {
        window->setVisibility(QWindow::Maximized);
    }
    qInfo().noquote() << QStringLiteral("desktop window: %1x%2 at %3,%4%5 (%6)")
                             .arg(r.width()).arg(r.height()).arg(r.x()).arg(r.y())
                             .arg(maximize ? QStringLiteral(", maximised") : QString(),
                                  saved.size() >= 4 ? QStringLiteral("as left") : QStringLiteral("first start"));
    // The size and place while not maximised, kept when the app quits.
    auto normal = std::make_shared<QRect>(r);
    const auto track = [window, normal] {
        if (window->visibility() == QWindow::Windowed) {
            *normal = QRect(window->position(), window->size());
        }
    };
    QObject::connect(window, &QWindow::xChanged, window, track);
    QObject::connect(window, &QWindow::yChanged, window, track);
    QObject::connect(window, &QWindow::widthChanged, window, track);
    QObject::connect(window, &QWindow::heightChanged, window, track);
    QObject::connect(qApp, &QCoreApplication::aboutToQuit, window, [window, normal, key] {
        if (!normal->isValid()) {
            return;
        }
        const bool maximized = window->visibility() == QWindow::Maximized
                               || window->visibility() == QWindow::FullScreen;
        AetherSDR::AppSettings::instance().setValue(key,
            QStringLiteral("%1,%2,%3,%4%5").arg(normal->x()).arg(normal->y()).arg(normal->width())
                .arg(normal->height()).arg(maximized ? QStringLiteral(",max") : QString()));
        AetherSDR::AppSettings::instance().save();
        qInfo().noquote() << QStringLiteral("desktop window kept: %1x%2 at %3,%4%5")
                                 .arg(normal->width()).arg(normal->height()).arg(normal->x()).arg(normal->y())
                                 .arg(maximized ? QStringLiteral(", maximised") : QString());
    });
}
#endif

// Roadmap 327: the SSTV picture being received, for the Digi tab.
class SstvImageProvider : public QQuickImageProvider {
public:
    explicit SstvImageProvider(AetherSDR::mobile::MobileEngine* engine)
        : QQuickImageProvider(QQuickImageProvider::Image)
        , m_engine(engine)
    {}
    QImage requestImage(const QString&, QSize* size, const QSize&) override
    {
        QImage img = m_engine->sstvLiveImage();
        if (img.isNull()) {
            img = QImage(320, 256, QImage::Format_RGB32);
            img.fill(Qt::black);
        }
        if (size) {
            *size = img.size();
        }
        return img;
    }

private:
    AetherSDR::mobile::MobileEngine* m_engine;
};

int main(int argc, char* argv[])
{
#if !defined(Q_OS_IOS) && !defined(Q_OS_ANDROID) && !defined(Q_OS_MACOS)
    // Linux and Windows: the core keeps its settings database, MIDI, spot
    // and log files under one config directory, ~/.config/AetherSDR or
    // %LOCALAPPDATA%\AetherSDR by default, which upstream AetherSDR uses
    // too. On one computer the two would share a settings database and a
    // GUI client ID, each taking the other's session on the radio, so
    // OksaSDR keeps its own: ~/.config/OksaSDR (roadmap 91),
    // %LOCALAPPDATA%\OksaSDR (roadmap 401).
    if (qEnvironmentVariableIsEmpty("AETHER_SETTINGS_DIR")) {
        const QString base = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
        if (!base.isEmpty()) {
            qputenv("AETHER_SETTINGS_DIR", QFile::encodeName(base + QStringLiteral("/OksaSDR")));
        }
    }
#endif
    // Roadmap 563: the alerts of a closed app, without a window.
    if (AetherSDR::mobile::deskWatchAsked(argc, argv)) {
        return AetherSDR::mobile::runDeskWatch(argc, argv);
    }
    AetherSDR::QtAudioBackendGuard::applyAtStartup();

#if !defined(Q_OS_IOS) && !defined(Q_OS_ANDROID) && !defined(Q_OS_MACOS)
    // The desktop development build on OpenGL: a core profile context, so
    // the scene graph takes the GLSL 150 shaders. A compatibility context
    // gets GLSL 120 only, which the 3D view's shaders do not carry: on
    // Mesa (llvmpipe in a VM) the 3D view stayed empty.
    {
        QSurfaceFormat format = QSurfaceFormat::defaultFormat();
        // Ask for desktop OpenGL explicitly: with the default renderable type
        // Qt picks OpenGL ES on NVIDIA's EGL (Wayland), and ES 3.3 does not
        // exist, so context creation fails with EGL_BAD_MATCH (0x3009).
        format.setRenderableType(QSurfaceFormat::OpenGL);
        format.setVersion(3, 3);
        format.setProfile(QSurfaceFormat::CoreProfile);
        QSurfaceFormat::setDefaultFormat(format);
    }
#endif
    // A screen narrower than the phone layout (iOS Display Zoom): laid out at
    // 375 points and drawn scaled to the screen, popups and Radio Setup too.
    const double narrowScale = AetherSDR::mobile::narrowScreenScale();
    if (narrowScale < 1.0 && qEnvironmentVariableIsEmpty("QT_SCALE_FACTOR")) {
        qputenv("QT_SCALE_FACTOR", QByteArray::number(narrowScale, 'f', 4));
    }
    // Roadmap 559: started by a link (Windows, Linux): every other argument
    // is dropped before Qt or this program reads one.
    const QString startLink = AetherSDR::mobile::LinkOpener::takeArgument(argc, argv);
    QGuiApplication app(argc, argv);
    // Before the first event: a phone's own link comes with it.
    AetherSDR::mobile::LinkOpener links;
    if (!startLink.isEmpty()) {
        if (links.handOver(startLink)) {
            return 0;
        }
        links.open(QUrl(startLink));
    }
#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
    installQuitSignals(&app);
#endif
    // Before the GUI client ID is first read: settings restored from another
    // device's backup then get an ID of their own (two devices of one owner
    // took each other's session on the radio).
    AetherSDR::AppSettings::setDeviceBinding(AetherSDR::mobile::deviceId());
    AetherSDR::mobile::LogBuffer::install();
    if (narrowScale < 1.0) {
        qInfo() << "narrow screen: drawn at scale" << narrowScale;
    }
#ifdef Q_OS_ANDROID
    addAndroidSymbolFallbacks();
    AetherSDR::mobile::androidStartup();
    // The keyboard never full screen (roadmap 142, the OnePlus Open's outer
    // screen in landscape, beta 117: Android's landscape "extract" keyboard
    // covered the whole app and told it nothing, "vaakassa ei näy mitään
    // muuta kuin näppiä"). Qt 6.12 reads this when a field takes the
    // keyboard and sets IME_FLAG_NO_FULLSCREEN (QtEditText.java); Android's
    // System.getenv reads the process environment live.
    qputenv("QT_ANDROID_NO_FULLSCREEN_KEYBOARD", "1");
#elif !defined(Q_OS_IOS) && !defined(Q_OS_MACOS)
    if (qEnvironmentVariableIsSet("AETHER_SYMBOL_FONTS")) {
        addAndroidSymbolFallbacks();
    }
#endif
    // Before any audio device opens: play-and-record session (iOS).
    AetherSDR::mobile::configureAudioSession();
    // Settings and config paths derive from these names; the mobile client
    // keeps its own settings, apart from a desktop install on the same host.
    // They stay as they are after the rename to OksaSDR, so settings and
    // voice macros carry over.
    // iPadOS reports every cancelled pointer hover (trackpad, Pencil) as an
    // "Unknown hover state" line: noise in the operator's log.
    // Android: Qt's window surface created and destroyed, for the log (the
    // GUI thread stood still in the background, beta 41).
    // The KPA500's and KAT500's own debug lines (every poll, several a
    // second) stay out: MobileEngineElecraft.cpp logs what happens.
#ifdef Q_OS_ANDROID
    QLoggingCategory::setFilterRules(QStringLiteral("qt.qpa.input.mouse=false\nqt.qpa.window.debug=true"
                                                    "\naethersdr.kpa500.debug=false\naether.kat500.debug=false"));
#else
    QLoggingCategory::setFilterRules(QStringLiteral("qt.qpa.input.mouse=false"
                                                    "\naethersdr.kpa500.debug=false\naether.kat500.debug=false"));
#endif
    QGuiApplication::setApplicationName(QStringLiteral("AetherSDR-Mobile"));
    // Roadmap 50: the app names itself to KiwiSDR servers as what it is.
    AetherSDR::KiwiSdrClient::setClientName(QStringLiteral("OksaSDR"));
    QGuiApplication::setOrganizationName(QStringLiteral("AetherSDR"));
    QGuiApplication::setApplicationVersion(QStringLiteral(OKSASDR_VERSION));
#if !defined(Q_OS_IOS) && !defined(Q_OS_ANDROID) && !defined(Q_OS_MACOS)
    // The Linux desktop (roadmap 91): the window's icon, and the entry
    // oksasdr.desktop as the Wayland app ID, so the dock shows OksaSDR's.
    QGuiApplication::setDesktopFileName(QStringLiteral("oksasdr"));
    QGuiApplication::setWindowIcon(QIcon(QStringLiteral(":/oksasdr.png")));
#endif
    qInfo().noquote() << QStringLiteral("OksaSDR %1 (build %2), AetherSDR engine %3")
                             .arg(QStringLiteral(OKSASDR_VERSION), QStringLiteral(AETHER_MOBILE_BUILD_NUMBER),
                                  QStringLiteral(AETHERSDR_VERSION));
#if defined(Q_OS_IOS)
    // Whether the build was signed with Multicast Networking (roadmap 165):
    // without it iOS drops the radio's discovery broadcasts, and a log of an
    // empty "On this network" could not tell that from the network's fault.
    {
        const QByteArray entitlements = AetherSDR::mobile::ownSignedEntitlements();
        qCInfo(lcMobile).noquote() << (entitlements.isEmpty()
            ? QStringLiteral("signing: no entitlements read from the app's signature")
            : AetherSDR::mobile::entitlementOn(entitlements, "com.apple.developer.networking.multicast")
                ? QStringLiteral("signing: Multicast Networking on (a radio on this network can be found)")
                : QStringLiteral("signing: Multicast Networking off (a radio on this network cannot be found)"));
    }
#endif

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption demoOption(QStringLiteral("demo"),
        QStringLiteral("Connect to the built-in demo radio as soon as it is listed."));
    parser.addOption(demoOption);
    const QCommandLineOption connectOption(QStringLiteral("connect"),
        QStringLiteral("Connect to the FlexRadio at <address> on start (\"smartlink\": the first SmartLink radio, signed in from the kept token)."),
        QStringLiteral("address"));
    parser.addOption(connectOption);
    const QCommandLineOption modeOption(QStringLiteral("mode"),
        QStringLiteral("With --demo: set the demo slice to <mode> after connecting (screenshots)."),
        QStringLiteral("mode"));
    parser.addOption(modeOption);
    const QCommandLineOption controlsOption(QStringLiteral("controls"),
        QStringLiteral("Control panel: visible or hidden (remembered), or drawer to also open the drawer (screenshots)."),
        QStringLiteral("state"));
    parser.addOption(controlsOption);
    const QCommandLineOption controlsTabOption(QStringLiteral("controls-tab"),
        QStringLiteral("Controls tab to show (0 DSP, 1 Audio, 2 TX, 3 ESSB, 4 CW, 5 View, 6 Profiles, 7 Memory, "
                       "8 Log, 9 FTx, 10 FreeDV); on a tablet, the sections pinned for this run (e.g. 0,2,3)."),
        QStringLiteral("index"));
    parser.addOption(controlsTabOption);
    const QCommandLineOption controlsScrollOption(QStringLiteral("controls-scroll"),
        QStringLiteral("With --controls drawer: scroll the shown tab down by <px> (screenshots), "
                       "<ms> after start (default 7000)."), QStringLiteral("px[,ms]"));
    parser.addOption(controlsScrollOption);
    const QCommandLineOption wheelTestOption(QStringLiteral("wheel-test"),
        QStringLiteral("Development: send trackpad scrolls across the shown controls and log where they do not "
                       "scroll the panel, and which item took them."));
    parser.addOption(wheelTestOption);
    const QCommandLineOption zoomTestOption(QStringLiteral("zoom-test"),
        QStringLiteral("Development: zoom the pan in <n> times by half, then out <n> times by two, 9 s after "
                       "start, logging the span after each (a real radio; the span ends where it began)."),
        QStringLiteral("n"));
    parser.addOption(zoomTestOption);
    const QCommandLineOption ft8TestOption(QStringLiteral("ft8-test"),
        QStringLiteral("Development: 8 s after start tune to 20 m FT8 (or FT4 with ft4; 40 for 40 m, mhz=N for any), "
                       "decode for <s> seconds and log the decodes; with cq also call CQ twice at 10 W; with "
                       "hound,live,fox=CALL work that Fox as a Hound at 10 W; with answer=CALL,w=N answer that station's CQ "
                       "in the normal mode at N W; answer,tap=N answers the strongest CQ N s after its decode (a late start). Frequency, mode, power and the TX "
                       "slice are restored, then the app quits. E.g. 120 or 120,cq or 60,ft4."),
        QStringLiteral("spec"));
    parser.addOption(ft8TestOption);
    const QCommandLineOption ft8WavOption(QStringLiteral("ft8-wav"),
        QStringLiteral("Development: decode one 15 s (FT8) or 7.5 s (FT4, ft4: before the path) recording, 12 kHz "
                       "16-bit mono as WSJT-X saves them, log the decodes and quit. No radio."),
        QStringLiteral("file"));
    parser.addOption(ft8WavOption);
    const QCommandLineOption tuneToOption(QStringLiteral("tune-to"),
        QStringLiteral("Development: 7 s after start tune the slice to <mhz,mode> (the pan follows), e.g. 1.9,USB."),
        QStringLiteral("mhz,mode"));
    parser.addOption(tuneToOption);
    const QCommandLineOption digiFilterOption(QStringLiteral("digi-filter"),
        QStringLiteral("Development: the FT8 / FT4 decode list filter for this run (all, cq, new, dxcc; it is saved)."),
        QStringLiteral("filter"));
    parser.addOption(digiFilterOption);
    const QCommandLineOption onlineLogTestOption(QStringLiteral("online-log-test"),
        QStringLiteral("Development: set the Wavelog / Cloudlog logbook to <url,key,station>, log a test QSO "
                       "(call TEST1) 4 s later and log the logbook's state; an empty url at the end clears it."),
        QStringLiteral("url,key,station"));
    parser.addOption(onlineLogTestOption);
    const QCommandLineOption logger32TestOption(QStringLiteral("logger32-test"),
        QStringLiteral("Development: set Logger32 to <host:port>, log a test QSO (call TEST1) 4 s later, log the "
                       "sender's state and put the earlier Logger32 setting back. Run it with its own HOME: the QSO "
                       "log and the secure store (the Wavelog key) follow HOME, the settings do not."),
        QStringLiteral("host:port"));
    parser.addOption(logger32TestOption);
    const QCommandLineOption pskReporterOption(QStringLiteral("psk-reporter"),
        QStringLiteral("Development: turn PSK Reporter on with <grid> as My grid (both saved; AETHER_PSKREPORTER_TEST=1 "
                       "sends to the checking port, every minute)."), QStringLiteral("grid"));
    parser.addOption(pskReporterOption);
    const QCommandLineOption previewTxOption(QStringLiteral("preview-tx"),
        QStringLiteral("Development: show the meters as while transmitting, nothing keyed (screenshots)."));
    parser.addOption(previewTxOption);
    const QCommandLineOption digiTxLevelOption(QStringLiteral("digi-tx-level"),
        QStringLiteral("Development: the FT8 / FT4 TX level in dB (-20 to 0; it is saved)."), QStringLiteral("db"));
    parser.addOption(digiTxLevelOption);
    const QCommandLineOption tapAtOption(QStringLiteral("tap-at"),
        QStringLiteral("Development: a mouse click at <x,y,ms>: window fractions 0-1, ms after start (e.g. 0.6,0.5,20000)."),
        QStringLiteral("x,y,ms"));
    parser.addOption(tapAtOption);
    const QCommandLineOption dragAtOption(QStringLiteral("drag-at"),
        QStringLiteral("Development: a mouse drag <x1,y,x2,ms>: window fractions, ms after start."),
        QStringLiteral("x1,y,x2,ms"));
    parser.addOption(dragAtOption);
    const QCommandLineOption adifImportOption(QStringLiteral("adif-import"),
        QStringLiteral("Development: import the ADIF <file> into the log at start, log the result and quit."),
        QStringLiteral("file"));
    parser.addOption(adifImportOption);
    const QCommandLineOption radeTestOption(QStringLiteral("rade-test"),
        QStringLiteral("Development: 8 s after start tune to <mhz> (default 14.236), turn RADE on for <s> seconds "
                       "and log its sync, SNR and callsigns; then RADE off, the slice and the TX slice restored. E.g. 180,14.236."),
        QStringLiteral("s,mhz"));
    parser.addOption(radeTestOption);
    const QCommandLineOption wheelIosTestOption(QStringLiteral("wheel-test-ios"),
        QStringLiteral("Development: scroll the shown controls from the top as iOS's trackpad does (wheel events "
                       "with pixel and angle deltas, no scroll phase) and log how far they get."));
    parser.addOption(wheelIosTestOption);
    const QCommandLineOption trackpadPhasesOption(QStringLiteral("trackpad-phases"),
        QStringLiteral("Development: give phase-less pixel wheel events trackpad phases, as on iOS (always on there)."));
    parser.addOption(trackpadPhasesOption);
    const QCommandLineOption reconnectTestOption(QStringLiteral("reconnect-test"),
        QStringLiteral("With --connect: disconnect after 8 s and reconnect at 11 s."));
    parser.addOption(reconnectTestOption);
    const QCommandLineOption frequencyDialogOption(QStringLiteral("frequency-dialog"),
        QStringLiteral("Open the frequency entry dialog (screenshots)."));
    parser.addOption(frequencyDialogOption);
    const QCommandLineOption meterChooserOption(QStringLiteral("popup"),
        QStringLiteral("Open a chooser popup by object name, e.g. meterChooser or modeChooser (screenshots); "
                       "name:N also sets its section, e.g. radioSetup:5."),
        QStringLiteral("name"));
    parser.addOption(meterChooserOption);
    const QCommandLineOption previewNoSliceOption(QStringLiteral("preview-no-slice"),
        QStringLiteral("Show the no-slice notice over the display (screenshots)."));
    parser.addOption(previewNoSliceOption);
    const QCommandLineOption dvkTestOption(QStringLiteral("dvk-record-test"),
        QStringLiteral("Development: record 3 s into this empty voice keyer slot, listen to it, then clear it "
                       "(no transmission)."), QStringLiteral("slot"));
    parser.addOption(dvkTestOption);
    const QCommandLineOption tuneTestOption(QStringLiteral("tune-test"),
        QStringLiteral("Development: key TUNE (the radio's tune power) 10 s after start for <ms>, then unkey. "
                       "Transmits: only with the operator's consent."), QStringLiteral("ms"));
    parser.addOption(tuneTestOption);
    const QCommandLineOption tuneInhibitTestOption(QStringLiteral("tune-inhibit-test"),
        QStringLiteral("Development: with every Inhibit during TUNE output on, key TUNE at 5 W on 14.250 MHz for "
                       "<ms> and log the 20 m band's outputs before, during and after (they must come back as "
                       "they were); frequency, tune power and the inhibit settings restored. Transmits: only "
                       "with the operator's consent."), QStringLiteral("ms"));
    parser.addOption(tuneInhibitTestOption);
    const QCommandLineOption audioRouteTestOption(QStringLiteral("audio-route-test"),
        QStringLiteral("Development, receive only: Sound from The radio 10 s after start, back to This device "
                       "8 s later, logging the remote audio stream and the mic input at each step."));
    parser.addOption(audioRouteTestOption);
    const QCommandLineOption centreTestOption(QStringLiteral("centre-test"),
        QStringLiteral("Development, receive only: a typed frequency, a step, another band and back, and a memory "
                       "(the first SSB / CW / digital one), each logging whether the view is centred on the "
                       "passband; frequency, mode, filter and the view restored after."));
    parser.addOption(centreTestOption);
    const QCommandLineOption txChainOption(QStringLiteral("tx-chain"),
        QStringLiteral("Development: set this device's TX processing, e.g. compOn=1,compThreshold=-30 "
                       "(remembered)."), QStringLiteral("settings"));
    parser.addOption(txChainOption);
    const QCommandLineOption cwxTestOption(QStringLiteral("cwx-test"),
        QStringLiteral("Development: send <text> as CWX at 10 W on 14.045 MHz CW (only if this app's slice "
                       "transmits), logging the local sidetone; power, mode and frequency restored after."),
        QStringLiteral("text"));
    parser.addOption(cwxTestOption);
    const QCommandLineOption repeatTestOption(QStringLiteral("repeat-test"),
        QStringLiteral("Development: Macros › Repeat with CW memory M12 (\"VVV DE <the radio's callsign>\") at "
                       "10 W on 14.045 MHz CW every 3 s (only if this app's slice transmits): two sends, a key "
                       "ends it during the gap, then a send stopped by Stop; memory, gap, power, mode and "
                       "frequency restored after."));
    parser.addOption(repeatTestOption);
    const QCommandLineOption setupTestOption(QStringLiteral("setup-test"),
        QStringLiteral("Development, no radio needed: saves the app's settings as a test setup, changes some, "
                       "applies the setup and checks they came back, exports and imports it, then deletes "
                       "the test setups (the settings end as they began)."));
    parser.addOption(setupTestOption);
    const QCommandLineOption agcAutoTestOption(QStringLiteral("agc-auto-test"),
        QStringLiteral("Development, receive only: the app's Auto AGC-T on <mhz> USB (default 14.150): the "
                       "measurement, then AGC-T moved away and the band left and come back to, which must set "
                       "the measured value again; frequency, mode, AGC and AGC-T put back and the remembered "
                       "value removed."), QStringLiteral("mhz"));
    parser.addOption(agcAutoTestOption);
    const QCommandLineOption buttonStyleOption(QStringLiteral("button-style"),
        QStringLiteral("Button colours: classic, light or lit (remembered)."), QStringLiteral("style"));
    parser.addOption(buttonStyleOption);
    const QCommandLineOption filterEdgesOption(QStringLiteral("filter-edges-test"),
        QStringLiteral("Development, receive only: set the filter to <low>,<high> Hz, log the radio's edges, then "
                       "put the old ones back."), QStringLiteral("low,high"));
    parser.addOption(filterEdgesOption);
    const QCommandLineOption spotFilterOption(QStringLiteral("spot-filter"),
        QStringLiteral("Spot filter <modes>,<max age min>, e.g. cw,0 (remembered)."), QStringLiteral("filter"));
    parser.addOption(spotFilterOption);
    const QCommandLineOption radioCommandsOption(QStringLiteral("radio-commands"),
        QStringLiteral("Development: send these radio commands (separated by ';') 7 s after start and log the "
                       "replies."), QStringLiteral("commands"));
    parser.addOption(radioCommandsOption);
    const QCommandLineOption smartLinkSignOutTestOption(QStringLiteral("smartlink-signout-test"),
        QStringLiteral("Development: sign out of SmartLink at once, while the kept sign-in is being refreshed, and log "
                       "10 s later whether it stayed signed out (roadmap 52). Removes the kept sign-in."));
    parser.addOption(smartLinkSignOutTestOption);
    const QCommandLineOption midiImportOption(QStringLiteral("midi-import"),
        QStringLiteral("Development: import this MIDI map (a SmartSDR .map or AetherSDR .xml) 8 s after start, as "
                       "Radio Setup › MIDI › Import a map does, and log the result."), QStringLiteral("path"));
    parser.addOption(midiImportOption);
    const QCommandLineOption setStepOption(QStringLiteral("set-step"),
        QStringLiteral("Development: set the tuning step to <hz> 8 s after start, as the STEP chooser does."),
        QStringLiteral("hz"));
    parser.addOption(setStepOption);
    const QCommandLineOption selectBandOption(QStringLiteral("select-band"),
        QStringLiteral("Development: press this band button 9 s after start (a real radio), e.g. 20m or a "
                       "transverter's name; the band list goes to the log."), QStringLiteral("band"));
    parser.addOption(selectBandOption);
    const QCommandLineOption setModeOption(QStringLiteral("set-mode"),
        QStringLiteral("Development: set this app's slice to <mode> on a real radio once connected "
                       "(--mode touches only the demo)."), QStringLiteral("mode"));
    parser.addOption(setModeOption);
    const QCommandLineOption cwPaddlesOption(QStringLiteral("cw-paddles"),
        QStringLiteral("CW keying on the screen: on (paddles) or off (straight key) (remembered)."), QStringLiteral("state"));
    parser.addOption(cwPaddlesOption);
    const QCommandLineOption micGainOption(QStringLiteral("mic-gain-db"),
        QStringLiteral("This device's microphone gain in dB, -20 .. +30 (remembered)."), QStringLiteral("dB"));
    parser.addOption(micGainOption);
    const QCommandLineOption micLevelTestOption(QStringLiteral("mic-level-test"),
        QStringLiteral("Development: a 2 s PTT burst at 10 W on 14.250 MHz with this device's microphone and "
                       "the radio's mic level at <level>, logging forward power; restored after."),
        QStringLiteral("level"));
    parser.addOption(micLevelTestOption);
    const QCommandLineOption repeaterTestOption(QStringLiteral("repeater-test"),
        QStringLiteral("Development: FM on <MHz>, repeater <down|up> <offset MHz> from the TX tab's setters, "
                       "then TUNE for <ms> (0: no TUNE) so the transmitted carrier shows where TX went, e.g. "
                       "29.650:down:0.05:1500. Transmits: only with the operator's consent."),
        QStringLiteral("spec"));
    parser.addOption(repeaterTestOption);
    const QCommandLineOption pttToggleTestOption(QStringLiteral("ptt-toggle-test"),
        QStringLiteral("Development: PTT in tap on/off mode at 10 W on 14.250 MHz: tap, 2 s, tap; logs the "
                       "latch, power and mode restored after."));
    parser.addOption(pttToggleTestOption);
    const QCommandLineOption cwDecodeTestOption(QStringLiteral("cw-decode-test"),
        QStringLiteral("Development, receive only: CW on <MHz> (e.g. the 14.100 beacons) with the decoder on for "
                       "60 s, logging what it decodes; mode, frequency and decoder restored after."),
        QStringLiteral("MHz"));
    parser.addOption(cwDecodeTestOption);
    const QCommandLineOption cwTextOption(QStringLiteral("cw-text"),
        QStringLiteral("Development: text shown as if the CW decoder had received it (with the decoder on, "
                       "remembered), for the Log tab's heard-in-CW calls."),
        QStringLiteral("text"));
    parser.addOption(cwTextOption);
    const QCommandLineOption paddleTestOption(QStringLiteral("paddle-test"),
        QStringLiteral("Development: paddles on 14.045 MHz CW at 10 W (only if this app's slice transmits): dit "
                       "0.6 s, dah 0.6 s, both 0.8 s; logs the elements; power, mode, frequency restored after."));
    parser.addOption(paddleTestOption);
    const QCommandLineOption cqTestOption(QStringLiteral("cq-test"),
        QStringLiteral("Development, with the operator's permission: CQ with <call> on the quietest of five 20 m "
                       "CW frequencies at 25 W and 22 WPM after QRL?, then the decoder listens 60 s; stops on high "
                       "SWR; power, speed, mode, frequency and decoder restored after."), QStringLiteral("call"));
    parser.addOption(cqTestOption);
    const QCommandLineOption paddleTestModeOption(QStringLiteral("paddle-test-mode"),
        QStringLiteral("With --paddle-test: the radio's iambic mode A or B for the test (restored after)."),
        QStringLiteral("mode"));
    parser.addOption(paddleTestModeOption);
    const QCommandLineOption keyTestOption(QStringLiteral("key-test"),
        QStringLiteral("Development: the straight key held 1 s on 14.045 MHz CW at 10 W (only if this app's slice "
                       "transmits); power, mode, frequency restored after."));
    parser.addOption(keyTestOption);
    const QCommandLineOption pttTestOption(QStringLiteral("ptt-test"),
        QStringLiteral("Development: transmit for <ms> with this device's microphone at 10 W on 14.250 MHz "
                       "(only if this app's slice transmits), logging the Mic meter; power restored after."),
        QStringLiteral("ms"));
    parser.addOption(pttTestOption);
    const QCommandLineOption panDisplayOption(QStringLiteral("pan-display"),
        QStringLiteral("Development: 12 s after start set this app's pan display setting <key>=<value> "
                       "(average, fps, wfRate)."), QStringLiteral("setting"));
    parser.addOption(panDisplayOption);
    const QCommandLineOption echoAuditOption(QStringLiteral("echo-audit"),
        QStringLiteral("Development: change each radio setting a little, check the radio's status brings it "
                       "back, restore it, then quit (no keying; VOX, antennas, MTU, callsign left out)."));
    parser.addOption(echoAuditOption);
    const QCommandLineOption engineSetOption(QStringLiteral("engine-set"),
        QStringLiteral("Development: 12 s after start set engine properties <name>=<value>[,...] "
                       "(e.g. to put back what a test left), log them, then quit 3 s later."),
        QStringLiteral("assignments"));
    parser.addOption(engineSetOption);
    const QCommandLineOption modePlanTestOption(QStringLiteral("mode-plan-test"),
        QStringLiteral("Development: turn the band plan lock on, tune between phone, CW and data "
                       "parts and choose modes, log the mode at each, then restore the frequency, mode, "
                       "plan and setting."));
    parser.addOption(modePlanTestOption);
    const QCommandLineOption echoAuditOnlyOption(QStringLiteral("echo-audit-only"),
        QStringLiteral("Development: with --echo-audit, only the settings whose name contains <text>."),
        QStringLiteral("text"));
    parser.addOption(echoAuditOnlyOption);
    const QCommandLineOption memoryEditTestOption(QStringLiteral("memory-edit-test"),
        QStringLiteral("Development: save a memory \"OksaSDR test\", edit it into an FM repeater memory "
                       "(29.620, -0.1 MHz, CTCSS 88.5), recall it and log the slice's TX offset, put the slice "
                       "back, remove the memory, then quit (other memories untouched; nothing transmits)."));
    parser.addOption(memoryEditTestOption);
    const QCommandLineOption spotTestOption(QStringLiteral("spot-test"),
        QStringLiteral("Development: add (three test spots near the slice on the radio, 5 min) or clear them."),
        QStringLiteral("action"));
    parser.addOption(spotTestOption);
    const QCommandLineOption dxClusterOption(QStringLiteral("dx-cluster"),
        QStringLiteral("Development: set the DX cluster to <host>:<port>,<callsign> (remembered) and "
                       "connect 5 s after start; with no callsign only set it (the radio's is then used)."),
        QStringLiteral("server"));
    parser.addOption(dxClusterOption);
    const QCommandLineOption tnfTestOption(QStringLiteral("tnf-test"),
        QStringLiteral("Development: add (a notch at the passband centre, 200 Hz, deep) or clear "
                       "(remove every notch on the radio)."), QStringLiteral("action"));
    parser.addOption(tnfTestOption);
    const QCommandLineOption spectrum3dOption(QStringLiteral("spectrum3d"),
        QStringLiteral("2D waterfall or 3D stacked trace: on or off (remembered)."), QStringLiteral("state"));
    parser.addOption(spectrum3dOption);
    const QCommandLineOption analogMetersOption(QStringLiteral("analog-meters"),
        QStringLiteral("Meter faces: on (analog) or off (bars) (remembered)."), QStringLiteral("state"));
    parser.addOption(analogMetersOption);
    const QCommandLineOption meterStyleOption(QStringLiteral("meter-style"),
        QStringLiteral("Meter styles <left>,<right>: analog, bar, two (two bars), analog2 (two analog faces), analog3, analog4, bars3, bars4 or all (every scale in one face), e.g. two,analog (remembered)."),
        QStringLiteral("styles"));
    parser.addOption(meterStyleOption);
    const QCommandLineOption keysOption(QStringLiteral("keys"),
        QStringLiteral("Development: 8 s after start press these keys on the window, 0.4 s apart, e.g. Right,Right,Up "
                       "(names as in Qt::Key without Key_; Space+ only presses, Space- only releases; Unfocus takes "
                       "the keyboard focus off the page; Away / Back as the app leaving / coming back to the "
                       "front, for the CW decoder's marks; Text=CQ_DE_K4ABC as decoded CW; Stall=MS blocks the GUI thread; Worked=CALL, Memory=N:TEXT, SendMemory=N for the CW memories; LogDry=CALL[:GRID] an FT8 QSO printed, not logged); logs the frequency and transmit after each."),
        QStringLiteral("keys"));
    parser.addOption(keysOption);
    const QCommandLineOption shotPlanOption(QStringLiteral("shot-plan"),
        QStringLiteral("Development: run this screenshot plan (ShotPlan.h: wait, shot, popup, close, drawer, scroll, pin, "
                       "controls, frequency-dialog, no-slice, preview-tx, meter-style, tap, size), saving into --shot-dir, then quit."),
        QStringLiteral("file"));
    parser.addOption(shotPlanOption);
    const QCommandLineOption shotDirOption(QStringLiteral("shot-dir"),
        QStringLiteral("Development: where --shot-plan saves its shots."), QStringLiteral("dir"));
    parser.addOption(shotDirOption);
    const QCommandLineOption metersOption(QStringLiteral("meters"),
        QStringLiteral("Receive meter choices <left>,<right>, e.g. S,Volts (remembered)."), QStringLiteral("kinds"));
    parser.addOption(metersOption);
    const QCommandLineOption txMetersOption(QStringLiteral("tx-meters"),
        QStringLiteral("Transmit meter choices <left>,<right>, e.g. SWR,Power (remembered)."), QStringLiteral("kinds"));
    parser.addOption(txMetersOption);
    const QCommandLineOption devLinkOption(QStringLiteral("devlink"),
        QStringLiteral("Developer link to <host>, or off (remembered)."), QStringLiteral("host"));
    parser.addOption(devLinkOption);
    const QCommandLineOption screenshotOption(QStringLiteral("screenshot"),
        QStringLiteral("Save the window to <file> after <ms> (default 8000), muted, then quit."),
        QStringLiteral("file"));
    const QCommandLineOption screenshotDelayOption(QStringLiteral("screenshot-delay"),
        QStringLiteral("Delay before --screenshot, in milliseconds."), QStringLiteral("ms"),
        QStringLiteral("8000"));
    parser.addOption(screenshotOption);
    parser.addOption(screenshotDelayOption);
    const QCommandLineOption sizeOption(QStringLiteral("size"),
        QStringLiteral("Window size in points, e.g. 1024x768, to check other iPad layouts."),
        QStringLiteral("WxH"));
    parser.addOption(sizeOption);
    const QCommandLineOption fontPxOption(QStringLiteral("font-px"),
        QStringLiteral("Default font size in pixels, as a device's (Android about 16, iOS 17): text without a set "
                       "size is smaller here than on the devices, so test shots fit where the devices did not."),
        QStringLiteral("px"));
    parser.addOption(fontPxOption);
    const QCommandLineOption voiceSelftestOption(QStringLiteral("voice-selftest"),
        QStringLiteral("Development: read the logging-by-voice cases as calls (roadmap 79) and print each; "
                       "exits with the number that failed."));
    parser.addOption(voiceSelftestOption);
    parser.process(startLink.isEmpty() ? QCoreApplication::arguments() : QStringList{QCoreApplication::applicationFilePath()});
    if (parser.isSet(voiceSelftestOption)) {
        struct Case {
            const char* heard;
            const char* call;
            const char* report;
        };
        const Case cases[] = {
            {"Victor Alpha Three Mike Whiskey", "VA3MW", ""},
            {"victor alpha 3 mike whisky", "VA3MW", ""},
            {"V A 3 M W", "VA3MW", ""},
            {"VA3MW", "VA3MW", ""},
            {"va 3 mw", "VA3MW", ""},
            {"log VA3MW five nine", "VA3MW", "59"},
            {"Log a contact, Victor Alpha Three Mike Whiskey, five nine", "VA3MW", "59"},
            {"Oscar Hotel Six Oscar Kilo Sierra Alpha", "OH6OKSA", ""},
            {"OH6OKSA stroke portable", "OH6OKSA/P", ""},
            {"oscar hotel six oscar kilo sierra alpha portable", "OH6OKSA/P", ""},
            {"Kilo One Alpha Bravo Charlie five nine nine", "K1ABC", "599"},
            {"Whiskey One Alpha Whiskey", "W1AW", ""},
            {"Xray Delta One Zulu", "XD1Z", ""},
            {"x ray delta one zulu zulu", "XD1ZZ", ""},
            {"delta lima niner alpha bravo charlie", "DL9ABC", ""},
            {"Delta Mike Fife Hotel Foxtrot", "DM5HF", ""},
            {"hello there", "", ""},
            {"victor alpha three mike whiskey at five nine", "VA3MW", ""},
            {"Echo Alpha Eight slash Delta Lima One Alpha Bravo Charlie", "EA8/DL1ABC", ""},
            {"two", "", ""},
            // The older and DX words, the forms recognisers write (Michael
            // Walker's "Victor Alpha three sugar Kilo", build 172).
            {"Victor Alpha three sugar Kilo", "VA3SK", ""},
            {"Sugar Mike Five King Love Mike", "SM5KLM", ""},
            {"Able Baker One Charlie Dog", "AB1CD", ""},
            {"Kilowatt One Japan Texas", "K1JT", ""},
            {"Japan Alpha One Nan Oboe", "JA1NO", ""},
            {"Germany Mexico Zero Roger Peter", "GM0RP", ""},
            {"William Two Uncle Easy Item", "W2UEI", ""},
            {"Oskar Hotel Two Baltimore Havana", "OH2BH", ""},
            {"Victor Alpha three, uh, Mike Whiskey", "VA3MW", ""},
            {"Kilo to Alpha Bravo Charlie", "K2ABC", ""},
            {"Kilo for Alpha Bravo Charlie", "K4ABC", ""},
            {"log for Victor Alpha Three Mike Whiskey", "VA3MW", ""},
            {"Fox trot Five Golf November Mike", "F5GNM", ""},
            {"Ex-ray Delta One Zulu", "XD1Z", ""},
            {"double you one alpha double you", "W1AW", ""},
            {"Echo Alpha Eight forward slash Delta Lima One Alpha Bravo Charlie", "EA8/DL1ABC", ""},
            {"Victor Alpha Three Mike Whiskey maritime mobile", "VA3MW/MM", ""},
            {"Victor Alpha Three Mike Whiskey fifty nine", "VA3MW", "59"},
            {"Victor Alpha Three Mike Whiskey ok", "VA3MW", ""},
            {"Victor Alpha Three Mike Whiskey, five nine, thanks", "VA3MW", "59"},
            {"Zed Lima One Alpha Bravo", "ZL1AB", ""},
            // A word not understood inside the call (build 174's iPhone gave
            // OH6OK): no call rather than a cut one; after it a report, a
            // suffix or nothing leave the call as it is.
            {"Oscar Hotel 6 Oscar Kilo Siera Alpha", "", ""},
            {"Oscar Hotel 6 Oscar Kilos Sierra Alpha", "", ""},
            {"oscar hotel six oscar kilo see your alpha", "", ""},
            {"Victor Alpha Three Mike Whiskey thanks", "VA3MW", ""},
            {"Victor Alpha Three Mike Whiskey you are five nine", "VA3MW", ""},
            {"Oscar Hotel Six Oscar Kilo Sierra Alpha, uh, portable", "OH6OKSA/P", ""},
        };
        int failed = 0;
        for (const Case& c : cases) {
            const auto r = AetherSDR::mobile::CallsignSpeech::parse(QString::fromUtf8(c.heard));
            const bool ok = r.call == QLatin1String(c.call) && r.report == QLatin1String(c.report);
            failed += ok ? 0 : 1;
            qInfo().noquote() << (ok ? "voice-selftest ok  " : "voice-selftest FAIL") << c.heard << "->" << r.call << r.report;
        }
        qInfo() << "voice-selftest:" << int(std::size(cases)) - failed << "of" << int(std::size(cases)) << "ok";
        return failed;
    }
#ifdef Q_OS_WIN
    // The pages ask for "monospace", which Windows does not have: it gave a
    // font whose letters differ in width, and the columns of the FT8 list
    // did not line up (roadmap 599). Consolas is on every Windows.
    QFont::insertSubstitution(QStringLiteral("monospace"), QStringLiteral("Consolas"));
#endif
    if (parser.isSet(fontPxOption)) {
        QFont font = QGuiApplication::font();
        font.setPixelSize(parser.value(fontPxOption).toInt());
        QGuiApplication::setFont(font);
    }

    // Settings load before any model or the AudioEngine is constructed.
    AetherSDR::AppSettings::instance().load();
    static_cast<void>(AetherSDR::Nr2SettingsModel::instance());
    // The radio shows a station name in every client's station list. iOS
    // gives apps no device name (the host name reads "localhost"), so name
    // the station after the app unless the user set one (the app's former
    // default counts as unset).
    {
        const QString station =
            AetherSDR::AppSettings::instance().value(QStringLiteral("StationName")).toString();
        if ((station.isEmpty() || station == QLatin1String("AetherSDR-Mobile"))
            && QSysInfo::machineHostName() == QLatin1String("localhost")) {
            AetherSDR::AppSettings::instance().setValue(QStringLiteral("StationName"), QStringLiteral("OksaSDR"));
        }
    }
    AetherSDR::AppSettings::instance().initializeGuiClientIdentity();

    QQuickStyle::setStyle(QStringLiteral("Basic"));

    AetherSDR::mobile::MobileEngine engine;

    if (parser.isSet(controlsOption)) {
        engine.setControlsVisible(parser.value(controlsOption) == QLatin1String("visible"));
    }

    QQmlApplicationEngine qml;
    // Roadmap 327: the SSTV picture being received, as image://sstv/live/N.
    qml.addImageProvider(QStringLiteral("sstv"), new SstvImageProvider(&engine));
    QObject::connect(&qml, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    qml.loadFromModule("AetherMobile", "Main");
    // Roadmap 413 (a): a second radio, when the operator opens one.
    AetherSDR::mobile::TwoRadios twoRadios(&engine, &qml, [](QQmlEngine* page, AetherSDR::mobile::MobileEngine* radio) {
        page->addImageProvider(QStringLiteral("sstv"), new SstvImageProvider(radio));
        page->setProperty("oksaEngine", QVariant::fromValue<QObject*>(radio));
    });
    // iOS trackpad scrolling (Magic Keyboard, an iPad app on a Mac) gets the
    // phases Flickable needs to follow the fingers (TrackpadScrollPhases.h).
#ifdef Q_OS_IOS
    const bool trackpadPhases = true;
#else
    const bool trackpadPhases = parser.isSet(trackpadPhasesOption);
#endif
    if (trackpadPhases && !qml.rootObjects().isEmpty()) {
        if (auto* window = qobject_cast<QQuickWindow*>(qml.rootObjects().constFirst())) {
            new AetherSDR::mobile::TrackpadScrollPhases(window);
        }
    }
    // A stylus's tap beside an open menu closes it, as a finger's (587).
    if (!qml.rootObjects().isEmpty()) {
        if (auto* window = qobject_cast<QQuickWindow*>(qml.rootObjects().constFirst())) {
            new AetherSDR::mobile::PencilMenus(window);
        }
    }
    if (parser.isSet(devLinkOption)) {
        const QString host = parser.value(devLinkOption);
        if (host == QLatin1String("off")) {
            AetherSDR::mobile::DevLink::instance()->setEnabled(false);
        } else {
            AetherSDR::mobile::DevLink::instance()->setHost(host);
            AetherSDR::mobile::DevLink::instance()->setEnabled(true);
        }
    }
    AetherSDR::mobile::DevLink::instance()->attach(&engine, &qml);
    QObject::connect(&links, &AetherSDR::mobile::LinkOpener::linkOpened, &engine, &AetherSDR::mobile::MobileEngine::openLink);
    links.listen();
    links.registerScheme();
    QObject::connect(AetherSDR::mobile::DeskNotes::instance(), &AetherSDR::mobile::DeskNotes::openAsked, &links,
                     [] { AetherSDR::mobile::LinkOpener::toFront(); });
    // The app alerts by itself from here on.
    AetherSDR::mobile::deskWatchEnd();
    links.start();

    // Frames drawn, for the performance read-out.
    if (!qml.rootObjects().isEmpty()) {
        if (auto* window = qobject_cast<QQuickWindow*>(qml.rootObjects().constFirst())) {
            QObject::connect(window, &QQuickWindow::frameSwapped, &engine,
                             [&engine] { engine.countFrame(); }, Qt::DirectConnection);
#ifdef Q_OS_ANDROID
            QObject::connect(window, &QQuickWindow::frameSwapped, &engine,
                             [] { AetherSDR::mobile::androidFrameDrawn(); }, Qt::DirectConnection);
#endif
            AetherSDR::mobile::StallWatch::watch(window);
        }
    }
    // Stalls: frames are expected while connected with the app in front.
    AetherSDR::mobile::StallWatch::start();
    // Its thread is stopped on every way out of main (roadmap 200). The quit
    // stops it (aboutToQuit), but the test modes return straight after
    // their test without one, and a watcher thread still running when the
    // statics are destroyed aborted the exit: the test had passed and the
    // process still ended with a failure. Stopping twice is harmless.
    struct StallWatchStop {
        ~StallWatchStop() { AetherSDR::mobile::StallWatch::stop(); }
    } stallWatchStop;
    auto* stallContext = new QTimer(&app);
    stallContext->setInterval(500);
    QObject::connect(stallContext, &QTimer::timeout, &engine, [&engine] {
        AetherSDR::mobile::StallWatch::setExpectFrames(engine.connectionState() == QLatin1String("connected")
                                                       && qApp->applicationState() == Qt::ApplicationActive);
    });
    stallContext->start();
    QObject::connect(&engine, &AetherSDR::mobile::MobileEngine::transmittingChanged, &engine,
                     [&engine] { AetherSDR::mobile::StallWatch::setTransmitting(engine.transmitting()); });
    if (parser.isSet(sizeOption) && !qml.rootObjects().isEmpty()) {
        const QStringList wh = parser.value(sizeOption).split(QLatin1Char('x'));
        if (auto* window = qobject_cast<QQuickWindow*>(qml.rootObjects().constFirst()); window && wh.size() == 2) {
            window->resize(wh.at(0).toInt(), wh.at(1).toInt());
        }
    }
#if !defined(Q_OS_IOS) && !defined(Q_OS_ANDROID)
    else if (!parser.isSet(shotPlanOption) && !qml.rootObjects().isEmpty()) {
        if (auto* window = qobject_cast<QQuickWindow*>(qml.rootObjects().constFirst())) {
            keepDesktopGeometry(window);
        }
    }
#endif

    if (parser.isSet(demoOption)) {
        engine.connectToDemoWhenListed();
        if (parser.isSet(modeOption)) {
            const QString mode = parser.value(modeOption);
            QObject::connect(&engine, &AetherSDR::mobile::MobileEngine::modesChanged, &engine,
                             [&engine, mode] { engine.setMode(mode); });
        }
    } else if (parser.isSet(connectOption)) {
        const QString address = parser.value(connectOption);
        if (address == QLatin1String("smartlink")) {
            auto done = std::make_shared<bool>(false);
            const auto tryConnect = [&engine, done] {
                if (!*done && !engine.smartLinkRadios().isEmpty()) {
                    *done = true;
                    qInfo() << "connect: SmartLink radio" << engine.smartLinkRadios().constFirst().toMap().value(QStringLiteral("name")).toString();
                    engine.connectSmartLinkRadio(0);
                }
            };
            QObject::connect(&engine, &AetherSDR::mobile::MobileEngine::smartLinkRadiosChanged, &engine, tryConnect);
            QTimer::singleShot(0, &engine, tryConnect);
        } else {
            engine.connectToAddress(address);
        }
        if (parser.isSet(reconnectTestOption)) {
            // Disconnect at 8 s and connect again at 11 s (screenshot later).
            QTimer::singleShot(8000, &engine, [&engine] { engine.disconnectRadio(QStringLiteral("the reconnect test")); });
            QTimer::singleShot(11000, &engine, [&engine, address] { engine.connectToAddress(address); });
        }
    }

    if (parser.isSet(metersOption)) {
        const QStringList kinds = parser.value(metersOption).split(QLatin1Char(','));
        if (kinds.size() == 2) {
            engine.setMeterLeft(kinds.at(0));
            engine.setMeterRight(kinds.at(1));
        }
    }
    if (parser.isSet(txMetersOption)) {
        const QStringList kinds = parser.value(txMetersOption).split(QLatin1Char(','));
        if (kinds.size() == 2) {
            engine.setMeter(QStringLiteral("left"), true, kinds.at(0));
            engine.setMeter(QStringLiteral("right"), true, kinds.at(1));
        }
    }
    if (parser.isSet(analogMetersOption)) {
        engine.setAnalogMeters(parser.value(analogMetersOption) == QLatin1String("on"));
    }
    if (parser.isSet(keysOption)) {
        const QStringList names = parser.value(keysOption).split(QLatin1Char(','), Qt::SkipEmptyParts);
        for (int i = 0; i < names.size(); ++i) {
            QTimer::singleShot(8000 + i * 400, &app, [&qml, &engine, token = names.at(i).trimmed()] {
                // The page keyboard's Space PTT, as it believes it held.
                const auto spacePtt = [&qml] {
                    QVariantList held;
                    for (QObject* root : qml.rootObjects()) {
                        for (QObject* child : root->findChildren<QObject*>()) {
                            if (const QVariant v = child->property("spacePtt"); v.isValid()) {
                                held << v;
                            }
                        }
                    }
                    return held;
                };
                if (token.startsWith(QLatin1String("LogDry="))) {
                    // An FT8 QSO with CALL[:GRID], printed instead of logged.
                    const QStringList parts = token.mid(7).split(QLatin1Char(':'));
                    engine.setQsoLogDryRun(true);
                    QVariantMap fields{{QStringLiteral("call"), parts.value(0)}, {QStringLiteral("rstSent"), QStringLiteral("-05")},
                                       {QStringLiteral("rstRcvd"), QStringLiteral("-10")}, {QStringLiteral("adifMode"), QStringLiteral("FT8")}};
                    if (!parts.value(1).isEmpty()) {
                        fields.insert(QStringLiteral("grid"), parts.value(1));
                    }
                    engine.logQso(fields);
                    return;
                }
                if (token.startsWith(QLatin1String("Worked="))) {
                    engine.setWorkedCall(token.mid(7));
                    qInfo() << "keys: worked call" << engine.workedCall();
                    return;
                }
                if (token.startsWith(QLatin1String("Memory="))) {
                    // Memory=N:TEXT (N from 0, _ for spaces); logs what it held.
                    const int colon = token.indexOf(QLatin1Char(':'));
                    const int index = token.mid(7, colon - 7).toInt();
                    qInfo() << "keys: memory" << index << "was" << engine.cwMemories().value(index);
                    engine.setCwMemory(index, token.mid(colon + 1).replace(QLatin1Char('_'), QLatin1Char(' ')));
                    return;
                }
                if (token.startsWith(QLatin1String("SendMemory="))) {
                    engine.sendCwMemory(token.mid(11).toInt());
                    qInfo() << "keys: sent memory" << token.mid(11).toInt() << "error" << engine.lastError();
                    return;
                }
                if (token.startsWith(QLatin1String("Stall="))) {
                    // Blocks the GUI thread, for the stall watcher.
                    QThread::msleep(token.mid(6).toULong());
                    return;
                }
                if (token.startsWith(QLatin1String("Text="))) {
                    engine.addCwDecodedForTest(token.mid(5).replace(QLatin1Char('_'), QLatin1Char(' ')));
                    return;
                }
                if (token == QLatin1String("Away") || token == QLatin1String("Back")) {
                    engine.markCwDecodedAway(token == QLatin1String("Away"));
                    qInfo().noquote() << "keys:" << token << "CW text:"
                                      << engine.cwDecodedText().right(80).replace(QLatin1Char('\n'), QLatin1String(" / "));
                    return;
                }
                if (token == QLatin1String("Unfocus")) {
                    for (QObject* root : qml.rootObjects()) {
                        auto* window = qobject_cast<QQuickWindow*>(root);
                        if (QQuickItem* item = window ? window->activeFocusItem() : nullptr) {
                            item->setFocus(false);
                        }
                    }
                    qInfo() << "keys: Unfocus transmitting" << engine.transmitting() << "space PTT" << spacePtt();
                    return;
                }
                const bool pressOnly = token.endsWith(QLatin1Char('+'));
                const bool releaseOnly = token.endsWith(QLatin1Char('-'));
                const QString name = pressOnly || releaseOnly ? token.chopped(1) : token;
                const QMetaEnum keyEnum = QMetaEnum::fromType<Qt::Key>();
                bool ok = false;
                const int key = keyEnum.keyToValue(("Key_" + name).toLatin1().constData(), &ok);
                for (QObject* root : qml.rootObjects()) {
                    auto* window = qobject_cast<QQuickWindow*>(root);
                    if (!window || !ok) {
                        continue;
                    }
                    QKeyEvent press(QEvent::KeyPress, key, Qt::NoModifier);
                    QKeyEvent release(QEvent::KeyRelease, key, Qt::NoModifier);
                    if (!releaseOnly) {
                        QCoreApplication::sendEvent(window, &press);
                    }
                    if (!pressOnly) {
                        QCoreApplication::sendEvent(window, &release);
                    }
                }
                qInfo() << "keys:" << token << (ok ? "" : "(unknown)") << "frequency" << engine.frequencyMhz()
                        << "transmitting" << engine.transmitting() << "space PTT" << spacePtt();
            });
        }
    }
    if (parser.isSet(meterStyleOption)) {
        const QStringList styles = parser.value(meterStyleOption).split(QLatin1Char(','));
        if (styles.size() == 2) {
            engine.setMeterStyle(QStringLiteral("left"), styles.at(0));
            engine.setMeterStyle(QStringLiteral("right"), styles.at(1));
        }
    }
    if (parser.isSet(spectrum3dOption)) {
        engine.setSpectrum3D(parser.value(spectrum3dOption) == QLatin1String("on"));
    }
    if (parser.isSet(frequencyDialogOption)) {
        QTimer::singleShot(6000, &app, [&qml] {
            for (QObject* root : qml.rootObjects()) {
                if (QObject* dialog = root->findChild<QObject*>(QStringLiteral("frequencyDialog"))) {
                    QMetaObject::invokeMethod(dialog, "open");
                }
            }
        });
    }
    if (parser.isSet(dvkTestOption)) {
        const int slot = parser.value(dvkTestOption).toInt();
        QTimer::singleShot(10000, &app, [&engine, slot] {
            const QVariantList dvkList = engine.dvkSlots();
            if (slot < 1 || slot > dvkList.size() || dvkList.at(slot - 1).toMap().value(QStringLiteral("seconds")).toDouble() > 0) {
                qWarning() << "dvk-record-test: slot" << slot << "is not empty; not touching it";
                return;
            }
            engine.dvkRecord(slot);
            QTimer::singleShot(3000, &engine, [&engine, slot] { engine.dvkRecord(slot); });
            QTimer::singleShot(5000, &engine, [&engine, slot] {
                qInfo() << "dvk-record-test: slot after recording" << engine.dvkSlots().at(slot - 1);
                engine.dvkPreview(slot);
            });
            QTimer::singleShot(9000, &engine, [&engine, slot] {
                engine.dvkStop();
                engine.dvkClear(slot);
            });
            QTimer::singleShot(11000, &engine, [&engine, slot] {
                qInfo() << "dvk-record-test: slot after clear" << engine.dvkSlots().at(slot - 1);
            });
        });
    }
    if (parser.isSet(engineSetOption)) {
        const QStringList pairs = parser.value(engineSetOption).split(QLatin1Char(','), Qt::SkipEmptyParts);
        QTimer::singleShot(12000, &app, [&engine, pairs] {
            for (const QString& kv : pairs) {
                const QString name = kv.section(QLatin1Char('='), 0, 0).trimmed();
                const QString value = kv.section(QLatin1Char('='), 1).trimmed();
                const QVariant before = engine.property(name.toLatin1().constData());
                engine.setProperty(name.toLatin1().constData(), value);
                qInfo() << "engine-set:" << name << before << "->" << value;
            }
        });
        QTimer::singleShot(15000, &app, [&engine, pairs] {
            for (const QString& kv : pairs) {
                const QString name = kv.section(QLatin1Char('='), 0, 0).trimmed();
                qInfo() << "engine-set:" << name << "reads" << engine.property(name.toLatin1().constData());
            }
            QCoreApplication::quit();
        });
    }
    if (parser.isSet(modePlanTestOption)) {
        struct Saved { double mhz{0}; QString mode; bool follows{false}; QString plan; };
        auto saved = std::make_shared<Saved>();
        // Each step 3 s apart: past the 1.5 s in which a mode just set wins.
        struct Step { QString plan; double mhz; QString setMode; int follows; QString expect; };
        const QString us = QStringLiteral("ARRL (US)");
        const QString r1 = QStringLiteral("IARU Region 1");
        const QList<Step> steps{
            {us, 14.020, QStringLiteral("CW"), 1, QStringLiteral("CW")},
            {{}, 14.250, {}, -1, QStringLiteral("USB")},   // Tyler's example
            {{}, 7.210, {}, -1, QStringLiteral("LSB")},
            {{}, 7.030, {}, -1, QStringLiteral("CW")},
            {{}, 7.074, {}, -1, QStringLiteral("CW")},     // data: any mode, left alone
            {{}, 7.074, QStringLiteral("DIGU"), -1, QStringLiteral("DIGU")},
            {{}, 7.150, {}, -1, QStringLiteral("LSB")},    // DIGU into a phone part: the part's mode
            {{}, 7.150, QStringLiteral("!CW"), -1, QStringLiteral("LSB")},   // the chooser: refused
            {{}, 7.150, QStringLiteral("!AM"), -1, QStringLiteral("AM")},    // phone: AM allowed
            {{}, 7.160, {}, -1, QStringLiteral("AM")},     // same part: kept
            {{}, 7.030, {}, -1, QStringLiteral("CW")},
            {{}, 7.030, QStringLiteral("!USB"), -1, QStringLiteral("CW")},   // CW part: refused
            {{}, 14.250, QStringLiteral("CW"), -1, QStringLiteral("USB")},   // a spot's CW in the phone part: corrected
            {{}, 14.030, QStringLiteral("CW"), -1, QStringLiteral("CW")},    // a CW spot from the phone part
            {{}, 14.300, {}, -1, QStringLiteral("USB")},
            {{}, 14.150, {}, -1, QStringLiteral("USB")},   // the next phone segment, same part
            {r1, 14.200, {}, -1, QStringLiteral("USB")},
            {{}, 14.200, QStringLiteral("!RTTY"), -1, QStringLiteral("RTTY")}, // all modes: allowed
            {{}, 14.020, {}, -1, QStringLiteral("CW")},
            {{}, 3.700, {}, -1, QStringLiteral("LSB")},
            {{}, 5.360, {}, -1, QStringLiteral("USB")},    // 60 m: USB
            {{}, 7.074, QStringLiteral("DIGU"), -1, QStringLiteral("DIGU")},  // FTx's band: all-mode part, kept
            {{}, 14.074, QStringLiteral("DIGU"), -1, QStringLiteral("DIGU")}, // data part
            {{}, 14.074, {}, 0, QStringLiteral("DIGU")},   // off
            {{}, 14.020, {}, -1, QStringLiteral("DIGU")},  // off: left alone
            {{}, 14.020, QStringLiteral("!USB"), -1, QStringLiteral("USB")},  // off: any mode
        };
        QTimer::singleShot(9000, &app, [&engine, saved] {
            saved->mhz = engine.frequencyMhz();
            saved->mode = engine.mode();
            saved->follows = engine.bandPlanLock();
            saved->plan = engine.bandPlan();
            qInfo() << "mode-plan-test: start" << saved->mhz << saved->mode << "follows" << saved->follows;
        });
        for (int i = 0; i < steps.size(); ++i) {
            const Step st = steps.at(i);
            QTimer::singleShot(10000 + i * 3000, &app, [&engine, st] {
                if (!st.plan.isEmpty()) {
                    engine.setBandPlan(st.plan);
                }
                if (st.follows >= 0) {
                    engine.setBandPlanLock(st.follows == 1);
                }
                // "!" is the mode chooser (refused where the lock does not
                // allow it), else a spot's or memory's own mode.
                if (st.setMode.startsWith(QLatin1Char('!'))) {
                    engine.chooseMode(st.setMode.mid(1));
                } else if (!st.setMode.isEmpty()) {
                    engine.setMode(st.setMode);
                }
                engine.setFrequencyMhz(st.mhz);
            });
            QTimer::singleShot(10000 + i * 3000 + 2500, &app, [&engine, st] {
                const QString got = engine.mode();
                qInfo().noquote() << QStringLiteral("mode-plan-test: %1 MHz plan %2 mode %3 expect %4 %5")
                                         .arg(st.mhz, 0, 'f', 3).arg(engine.bandPlanMode(st.mhz), got, st.expect,
                                              got == st.expect ? QStringLiteral("OK") : QStringLiteral("FAIL"));
            });
        }
        const int end = 10000 + int(steps.size()) * 3000;
        QTimer::singleShot(end, &app, [&engine, saved] {
            engine.setBandPlanLock(saved->follows);
            engine.setBandPlan(saved->plan);
            engine.setMode(saved->mode);
            engine.setFrequencyMhz(saved->mhz);
        });
        QTimer::singleShot(end + 3000, &app, [&engine, saved] {
            qInfo() << "mode-plan-test: restored" << engine.frequencyMhz() << engine.mode() << "follows"
                    << engine.bandPlanLock() << "plan" << engine.bandPlan();
            QCoreApplication::quit();
        });
    }
    if (parser.isSet(echoAuditOption)) {
        auto* audit = new AetherSDR::mobile::EchoAudit(engine, &app);
        audit->setOnly(parser.value(echoAuditOnlyOption));
        QObject::connect(audit, &AetherSDR::mobile::EchoAudit::finished, &app, &QCoreApplication::quit);
        QTimer::singleShot(14000, audit, &AetherSDR::mobile::EchoAudit::start);
    }
    if (parser.isSet(panDisplayOption)) {
        const QStringList kv = parser.value(panDisplayOption).split(QLatin1Char('='));
        if (kv.size() == 2) {
            QTimer::singleShot(12000, &app, [&engine, kv] {
                qInfo() << "pan-display test: before" << engine.panDisplay();
                engine.setPanDisplay(kv.at(0), kv.at(1).toInt());
                QTimer::singleShot(3000, &engine, [&engine] {
                    qInfo() << "pan-display test: after" << engine.panDisplay();
                });
            });
        }
    }
    if (parser.isSet(memoryEditTestOption)) {
        auto findTest = [&engine](const QString& name) {
            for (const QVariant& v : engine.memories()) {
                const QVariantMap m = v.toMap();
                if (m.value(QStringLiteral("name")).toString() == name) {
                    return m;
                }
            }
            return QVariantMap();
        };
        // The slice as it was, put back before the memory is removed.
        auto* before = new QVariantMap;
        QTimer::singleShot(7500, &app, [&engine, before] {
            *before = {{QStringLiteral("mode"), engine.mode()}, {QStringLiteral("mhz"), engine.frequencyMhz()}};
        });
        QTimer::singleShot(8000, &app, [&engine] { engine.saveMemory(QStringLiteral("OksaSDR test")); });
        // An FM repeater memory: 29.620 MHz, shift down 0.1 MHz, CTCSS 88.5 Hz.
        QTimer::singleShot(11000, &app, [&engine, findTest] {
            const QVariantMap m = findTest(QStringLiteral("OksaSDR test"));
            qInfo() << "memory-edit-test: saved" << m;
            if (!m.isEmpty()) {
                engine.editMemory(m.value(QStringLiteral("index")).toInt(), QStringLiteral("OksaSDR edited"), 29.62,
                                  QStringLiteral("FM"), QStringLiteral("down"), 0.1, 1, QStringLiteral("88.5"));
            }
        });
        QTimer::singleShot(14000, &app, [&engine, findTest] {
            const QVariantMap m = findTest(QStringLiteral("OksaSDR edited"));
            qInfo() << "memory-edit-test: edited" << m;
            if (!m.isEmpty()) {
                engine.recallMemory(m.value(QStringLiteral("index")).toInt());
            }
        });
        QTimer::singleShot(17000, &app, [&engine] {
            qInfo() << "memory-edit-test: recalled: RX" << engine.frequencyMhz() << engine.mode() << "dir"
                    << engine.repeaterDir() << "offset" << engine.repeaterOffsetMhz() << "TX offset"
                    << engine.txOffsetMhz() << "CTCSS" << engine.ctcssOn() << engine.ctcssTone();
            // Straight to the radio: the slice model may not have the recalled
            // offset yet, and a setter that sees no change sends nothing.
            engine.devCommand(QStringLiteral("slice set %1 repeater_offset_dir=simplex fm_repeater_offset_freq=0 "
                                             "tx_offset_freq=0 fm_tone_mode=off").arg(engine.activeSliceId()));
        });
        QTimer::singleShot(18500, &app, [&engine, findTest, before] {
            engine.setMode(before->value(QStringLiteral("mode")).toString());
            engine.setFrequencyMhz(before->value(QStringLiteral("mhz")).toDouble());
            QVariantMap m = findTest(QStringLiteral("OksaSDR edited"));
            if (m.isEmpty()) {
                m = findTest(QStringLiteral("OksaSDR test"));
            }
            if (!m.isEmpty()) {
                engine.removeMemory(m.value(QStringLiteral("index")).toInt());
            }
            qInfo() << "memory-edit-test: restored" << *before << "TX offset" << engine.txOffsetMhz();
            delete before;
        });
        QTimer::singleShot(21000, &app, [&engine] {
            qInfo() << "memory-edit-test: left" << engine.memories().size() << "memories";
            QCoreApplication::quit();
        });
    }
    if (parser.isSet(tuneTestOption)) {
        const int ms = std::clamp(parser.value(tuneTestOption).toInt(), 500, 5000);
        // A clear frequency first (never the 14.100 beacon), and only when
        // this app's own slice is the one that transmits.
        QTimer::singleShot(8000, &app, [&engine] { engine.setFrequencyMhz(14.250); });
        QTimer::singleShot(10000, &app, [&engine, ms] {
            bool ownTx = false;
            for (const QVariant& v : engine.slices()) {
                const QVariantMap m = v.toMap();
                if (m.value(QStringLiteral("id")).toInt() == engine.activeSliceId()) {
                    ownTx = m.value(QStringLiteral("tx")).toBool();
                }
            }
            if (!ownTx || std::abs(engine.frequencyMhz() - 14.250) > 0.0005) {
                qWarning() << "tune-test: not keying (own slice transmits:" << ownTx
                           << "frequency:" << engine.frequencyMhz() << ")";
                return;
            }
            if (!engine.tuning()) {
                qInfo() << "tune-test: TUNE on for" << ms << "ms";
                engine.toggleTune();
            }
            QTimer::singleShot(ms, &engine, [&engine] {
                if (engine.tuning()) {
                    engine.toggleTune();
                }
                qInfo() << "tune-test: TUNE off";
            });
        });
    }
    if (parser.isSet(centreTestOption)) {
        struct Saved {
            double freq{0.0};
            QString mode;
            int low{0};
            int high{0};
            double panCentre{0.0};
            double panWidth{0.0};
            double stepView{0.0};
            bool squelch{false};
            int squelchLevel{0};
            int step{0};
            int txSlice{-1};
            int failed{0};
        };
        auto saved = std::make_shared<Saved>();
        // Off the passband's middle, as a share of the span (the radio's
        // pan centre lands on its own grid).
        const auto offCentre = [&engine]() {
            const double middle = engine.frequencyMhz() + (engine.filterLow() + engine.filterHigh()) / 2.0e6;
            const double width = engine.panBandwidthMhz();
            return width > 0.0 ? (engine.panCenterMhz() - middle) / width : 1.0;
        };
        const auto report = [&engine, saved, offCentre](const QString& step, bool wantCentred) {
            const double off = offCentre();
            const bool centred = std::abs(off) < 0.02;
            const bool ok = centred == wantCentred;
            if (!ok) {
                ++saved->failed;
            }
            qInfo().noquote() << QStringLiteral("centre-test: %1 %2 | slice %3 MHz %4 %5..%6 Hz | view %7 MHz, %8 kHz wide | "
                                                "off the passband's middle %9 % of the span")
                                     .arg(ok ? QStringLiteral("[ OK ]") : QStringLiteral("[FAIL]"), step)
                                     .arg(engine.frequencyMhz(), 0, 'f', 6)
                                     .arg(engine.mode())
                                     .arg(engine.filterLow())
                                     .arg(engine.filterHigh())
                                     .arg(engine.panCenterMhz(), 0, 'f', 6)
                                     .arg(engine.panBandwidthMhz() * 1000.0, 0, 'f', 1)
                                     .arg(off * 100.0, 0, 'f', 2);
        };
        QTimer::singleShot(10000, &app, [&engine, saved] {
            saved->freq = engine.frequencyMhz();
            saved->mode = engine.mode();
            saved->low = engine.filterLow();
            saved->high = engine.filterHigh();
            saved->panCentre = engine.panCenterMhz();
            saved->panWidth = engine.panBandwidthMhz();
            saved->squelch = engine.squelchOn();
            saved->squelchLevel = engine.squelchLevel();
            saved->step = engine.stepHz();
            // A memory apply makes its slice the TX slice: put it back after.
            for (const QVariant& v : engine.slices()) {
                if (v.toMap().value(QStringLiteral("tx")).toBool()) {
                    saved->txSlice = v.toMap().value(QStringLiteral("id")).toInt();
                }
            }
            qInfo().noquote() << "centre-test: before" << saved->freq << saved->mode << saved->low << saved->high
                              << "view" << saved->panCentre << saved->panWidth << "squelch" << saved->squelch
                              << saved->squelchLevel << "step" << saved->step << "TX slice" << saved->txSlice;
            // A typed frequency 20 kHz up (down at a band's top).
            const double target = saved->freq + (AetherSDR::BandSettings::bandForFrequency(saved->freq + 0.02)
                                                         == AetherSDR::BandSettings::bandForFrequency(saved->freq) ? 0.02 : -0.02);
            engine.tuneToCentred(target);
        });
        QTimer::singleShot(13000, &app, [report] { report(QStringLiteral("typed frequency"), true); });
        // A step moves the slice, not the view.
        QTimer::singleShot(13500, &app, [&engine, saved] {
            saved->stepView = engine.panCenterMhz();
            engine.tuneBySteps(3);
        });
        QTimer::singleShot(15500, &app, [&engine, saved] {
            const bool still = std::abs(engine.panCenterMhz() - saved->stepView) < 1e-6;
            if (!still) {
                ++saved->failed;
            }
            qInfo().noquote() << "centre-test:" << (still ? "[ OK ]" : "[FAIL]") << "three steps left the view where it was"
                              << engine.panCenterMhz();
        });
        // Another band and back through the band stack.
        const auto homeBand = std::make_shared<QString>();
        QTimer::singleShot(16000, &app, [&engine, homeBand] {
            *homeBand = AetherSDR::BandSettings::bandForFrequency(engine.frequencyMhz());
            const QString other = *homeBand == QLatin1String("20m") ? QStringLiteral("40m") : QStringLiteral("20m");
            qInfo().noquote() << "centre-test: band" << other << "from" << *homeBand;
            engine.selectBand(other);
        });
        QTimer::singleShot(22000, &app, [report] { report(QStringLiteral("another band"), true); });
        QTimer::singleShot(23000, &app, [&engine, homeBand] {
            qInfo().noquote() << "centre-test: back to" << *homeBand;
            engine.selectBand(*homeBand);
        });
        QTimer::singleShot(29000, &app, [report] { report(QStringLiteral("back on the band"), true); });
        // A memory: the first in SSB, CW or a digital mode.
        const auto recalled = std::make_shared<bool>(false);
        QTimer::singleShot(30000, &app, [&engine, recalled] {
            const QStringList modes{QStringLiteral("USB"), QStringLiteral("LSB"), QStringLiteral("CW"),
                                    QStringLiteral("DIGU"), QStringLiteral("DIGL")};
            for (const QVariant& v : engine.memories()) {
                const QVariantMap m = v.toMap();
                if (modes.contains(m.value(QStringLiteral("mode")).toString().toUpper())) {
                    qInfo().noquote() << "centre-test: memory" << m.value(QStringLiteral("index")).toInt()
                                      << m.value(QStringLiteral("freq")).toDouble() << m.value(QStringLiteral("mode")).toString();
                    engine.recallMemory(m.value(QStringLiteral("index")).toInt());
                    *recalled = true;
                    return;
                }
            }
            qInfo() << "centre-test: no SSB / CW / digital memory on the radio:" << engine.memories().size() << "memories";
        });
        QTimer::singleShot(36000, &app, [report, recalled] {
            if (*recalled) {
                report(QStringLiteral("memory"), true);
            }
        });
        // Put everything back.
        QTimer::singleShot(37000, &app, [&engine, saved] {
            if (engine.mode() != saved->mode) {
                engine.setMode(saved->mode);
            }
        });
        QTimer::singleShot(38500, &app, [&engine, saved] {
            engine.setFilterEdges(saved->low, saved->high);
            engine.tuneTo(saved->freq);
            engine.setStepHz(saved->step);
            engine.setSquelchLevel(saved->squelchLevel);
            engine.setSquelchOn(saved->squelch);
            if (saved->txSlice >= 0) {
                engine.makeTxSlice(saved->txSlice);
            }
        });
        QTimer::singleShot(40000, &app, [&engine, saved] {
            engine.panTo(saved->panCentre);
        });
        QTimer::singleShot(43000, &app, [&app, &engine, saved] {
            int txSlice = -1;
            for (const QVariant& v : engine.slices()) {
                if (v.toMap().value(QStringLiteral("tx")).toBool()) {
                    txSlice = v.toMap().value(QStringLiteral("id")).toInt();
                }
            }
            const bool restored = std::abs(engine.frequencyMhz() - saved->freq) < 1e-6 && engine.mode() == saved->mode
                && engine.filterLow() == saved->low && engine.filterHigh() == saved->high
                && std::abs(engine.panCenterMhz() - saved->panCentre) < 1e-6 && engine.squelchOn() == saved->squelch
                && engine.squelchLevel() == saved->squelchLevel && engine.stepHz() == saved->step && txSlice == saved->txSlice;
            qInfo().noquote() << "centre-test: after" << engine.frequencyMhz() << engine.mode() << engine.filterLow()
                              << engine.filterHigh() << "view" << engine.panCenterMhz() << engine.panBandwidthMhz()
                              << "squelch" << engine.squelchOn() << engine.squelchLevel() << "step" << engine.stepHz()
                              << "TX slice" << txSlice << (restored ? "(restored)" : "(NOT restored)");
            qInfo() << "centre-test:" << saved->failed << "failed";
            QCoreApplication::quit();
        });
    }
    if (parser.isSet(audioRouteTestOption)) {
        const auto state = [&engine](const char* step) {
            qInfo().noquote() << "audio-route-test:" << step << "| audio on radio" << engine.audioOnRadio()
                              << "| mic is this device's" << engine.transmitAvailable()
                              << "| the radio's mic choosable" << engine.canUseRadioMicrophone()
                              << "| reason" << engine.transmitUnavailableReason();
        };
        QTimer::singleShot(10000, &app, [&engine, state] {
            state("before");
            engine.setAudioOnRadio(true);
        });
        QTimer::singleShot(14000, &app, [state] { state("on the radio"); });
        QTimer::singleShot(18000, &app, [&engine] { engine.setAudioOnRadio(false); });
        QTimer::singleShot(22000, &app, [&app, state] {
            state("back");
            QCoreApplication::quit();
        });
    }
    if (parser.isSet(tuneInhibitTestOption)) {
        const int ms = std::clamp(parser.value(tuneInhibitTestOption).toInt(), 500, 3000);
        struct Saved { double mhz{0}; int tunePower{0}; QVariantMap prefs; QVariantMap before; bool keyed{false}; int txSlice{-1}; };
        auto saved = std::make_shared<Saved>();
        static const QStringList kPrefs{QStringLiteral("TuneInhibitTx1"), QStringLiteral("TuneInhibitTx2"),
                                        QStringLiteral("TuneInhibitTx3"), QStringLiteral("TuneInhibitAccTx")};
        const auto band20 = [&engine]() {
            for (const QVariant& v : engine.radioSetup().value(QStringLiteral("txBands")).toList()) {
                const QVariantMap b = v.toMap();
                if (b.value(QStringLiteral("name")).toString() == QLatin1String("20")) {
                    return b;
                }
            }
            return QVariantMap{};
        };
        const auto outputs = [](const QVariantMap& b) {
            return QStringLiteral("TX1=%1 TX2=%2 TX3=%3 ACC=%4 tune_tx_suppress=%5")
                .arg(b.value(QStringLiteral("tx1")).toBool()).arg(b.value(QStringLiteral("tx2")).toBool())
                .arg(b.value(QStringLiteral("tx3")).toBool()).arg(b.value(QStringLiteral("accTx")).toBool())
                .arg(b.value(QStringLiteral("tuneSuppressKnown")).toBool()
                         ? QString::number(b.value(QStringLiteral("tuneSuppress")).toBool()) : QStringLiteral("not reported"));
        };
        QTimer::singleShot(8000, &app, [&engine, saved, band20, outputs] {
            const QVariantMap setup = engine.radioSetup();
            saved->mhz = engine.frequencyMhz();
            saved->tunePower = engine.tunePower();
            for (const QString& k : kPrefs) {
                saved->prefs.insert(k, setup.value(k));
            }
            saved->before = band20();
            qInfo().noquote() << "tune-inhibit-test: 20 m before:" << outputs(saved->before)
                              << "| tune power" << saved->tunePower << "| frequency" << saved->mhz;
            // TX to this app's active slice only when the TX slice is one of
            // this app's own (never taken from another station); put back after.
            for (const QVariant& v : engine.slices()) {
                if (v.toMap().value(QStringLiteral("tx")).toBool()) {
                    saved->txSlice = v.toMap().value(QStringLiteral("id")).toInt();
                }
            }
            if (saved->txSlice >= 0 && saved->txSlice != engine.activeSliceId()) {
                qInfo() << "tune-inhibit-test: TX slice" << saved->txSlice << "-> active" << engine.activeSliceId();
                engine.makeTxSlice(engine.activeSliceId());
            }
        });
        // After the TX slice change has settled (its status would undo these).
        QTimer::singleShot(10000, &app, [&engine] {
            engine.setFrequencyMhz(14.250);
            engine.setTunePower(5);
            for (const QString& k : kPrefs) {
                engine.setRadioSetup(k, true);
            }
        });
        QTimer::singleShot(12500, &app, [&engine, saved, ms, band20, outputs] {
            bool ownTx = false;
            for (const QVariant& v : engine.slices()) {
                const QVariantMap m = v.toMap();
                if (m.value(QStringLiteral("id")).toInt() == engine.activeSliceId()) {
                    ownTx = m.value(QStringLiteral("tx")).toBool();
                }
            }
            if (!ownTx || std::abs(engine.frequencyMhz() - 14.250) > 0.0005 || engine.tunePower() > 5
                || saved->before.isEmpty()) {
                qWarning() << "tune-inhibit-test: not keying (own slice transmits:" << ownTx << "frequency:"
                           << engine.frequencyMhz() << "tune power:" << engine.tunePower() << ")";
                return;
            }
            saved->keyed = true;
            qInfo() << "tune-inhibit-test: TUNE on for" << ms << "ms";
            engine.toggleTune();
            QTimer::singleShot(ms / 2, &engine, [band20, outputs] {
                qInfo().noquote() << "tune-inhibit-test: 20 m during TUNE:" << outputs(band20());
            });
            QTimer::singleShot(ms, &engine, [&engine] {
                if (engine.tuning()) {
                    engine.toggleTune();
                }
                qInfo() << "tune-inhibit-test: TUNE off";
            });
        });
        QTimer::singleShot(12500 + ms + 2500, &app, [&engine, saved, band20, outputs] {
            const QVariantMap after = band20();
            if (saved->keyed) {
                const bool same = outputs(after) == outputs(saved->before);
                qInfo().noquote() << "tune-inhibit-test: 20 m after:" << outputs(after)
                                  << (same ? "| SAME as before" : "| DIFFERENT from before");
            }
            for (auto it = saved->prefs.cbegin(); it != saved->prefs.cend(); ++it) {
                engine.setRadioSetup(it.key(), it.value().toBool());
            }
            engine.setTunePower(saved->tunePower);
            engine.setFrequencyMhz(saved->mhz);
            if (saved->txSlice >= 0) {
                engine.makeTxSlice(saved->txSlice);
            }
            qInfo() << "tune-inhibit-test: restored TX slice" << saved->txSlice << "tune power" << saved->tunePower << "frequency" << saved->mhz
                    << "and the inhibit settings" << saved->prefs;
        });
    }
    if (parser.isSet(txChainOption)) {
        for (const QString& kv : parser.value(txChainOption).split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            const QStringList p = kv.split(QLatin1Char('='));
            if (p.size() == 2) {
                engine.setTxChain(p.at(0).trimmed(), p.at(1).trimmed().toDouble());
            }
        }
        qInfo() << "tx-chain:" << engine.txChain();
    }
    if (parser.isSet(dxClusterOption)) {
        const QStringList parts = parser.value(dxClusterOption).split(QLatin1Char(','));
        const QStringList hostPort = parts.value(0).split(QLatin1Char(':'));
        engine.setDxCluster(QStringLiteral("host"), hostPort.value(0));
        engine.setDxCluster(QStringLiteral("port"), hostPort.value(1, QStringLiteral("7300")).toInt());
        engine.setDxCluster(QStringLiteral("callsign"), parts.value(1));
        // Without a callsign only the settings change (e.g. back to defaults).
        if (!parts.value(1).isEmpty()) {
            QTimer::singleShot(5000, &app, [&engine] { engine.connectDxCluster(); });
        }
        QTimer::singleShot(9000, &app, [&engine] { qInfo() << "dx-cluster:" << engine.dxCluster(); });
    }
    if (parser.isSet(spotTestOption)) {
        const QString action = parser.value(spotTestOption);
        QTimer::singleShot(5000, &app, [&engine, action] { engine.spotTest(action); });
        QTimer::singleShot(7000, &app, [&engine] { qInfo() << "spot-test: spots" << engine.spots().size(); });
    }
    if (parser.value(tnfTestOption) == QLatin1String("add")) {
        QTimer::singleShot(5000, &app, [&engine] { engine.addTnf(0.0); });
        QTimer::singleShot(6000, &app, [&engine] {
            const QVariantList list = engine.tnfs();
            if (!list.isEmpty()) {
                const int id = list.last().toMap().value(QStringLiteral("id")).toInt();
                engine.setTnf(id, QStringLiteral("width"), 200);
                engine.setTnf(id, QStringLiteral("depth"), 2);
            }
            qInfo() << "tnf-test: notches" << list;
        });
    } else if (parser.value(tnfTestOption) == QLatin1String("clear")) {
        QTimer::singleShot(5000, &app, [&engine] {
            for (const QVariant& v : engine.tnfs()) {
                engine.removeTnf(v.toMap().value(QStringLiteral("id")).toInt());
            }
        });
        QTimer::singleShot(7000, &app, [&engine] { qInfo() << "tnf-test: left" << engine.tnfs(); });
    }
    if (parser.isSet(cwxTestOption)) {
        const QString text = parser.value(cwxTestOption);
        auto* saved = new QVariantMap;
        QTimer::singleShot(8000, &app, [&engine, saved] {
            (*saved)[QStringLiteral("freq")] = engine.frequencyMhz();
            (*saved)[QStringLiteral("mode")] = engine.mode();
            (*saved)[QStringLiteral("decoder")] = engine.cwDecoderEnabled();
            engine.setMode(QStringLiteral("CW"));
            engine.setFrequencyMhz(14.045);
            engine.setCwDecoderEnabled(true);
        });
        QTimer::singleShot(11000, &app, [&engine, saved, text] {
            bool ownTx = false;
            for (const QVariant& v : engine.slices()) {
                const QVariantMap m = v.toMap();
                if (m.value(QStringLiteral("id")).toInt() == engine.activeSliceId()) {
                    ownTx = m.value(QStringLiteral("tx")).toBool();
                }
            }
            if (!ownTx || engine.mode() != QLatin1String("CW") || std::abs(engine.frequencyMhz() - 14.045) > 0.0005) {
                qWarning() << "cwx-test: not sending (own TX:" << ownTx << engine.mode() << engine.frequencyMhz() << ")";
                return;
            }
            (*saved)[QStringLiteral("power")] = engine.rfPower();
            engine.setRfPower(10);
            QTimer::singleShot(700, &engine, [&engine, text] {
                qInfo() << "cwx-test: sending" << text << "at" << engine.cwSpeed() << "WPM";
                engine.sendCwx(text);
            });
            auto* sampler = new QTimer(&engine);
            QObject::connect(sampler, &QTimer::timeout, &engine, [&engine] {
                qInfo().noquote() << QStringLiteral("cwx-test: tx=%1 power=%2 W sidetone %3")
                                         .arg(engine.radioTransmitting()).arg(engine.forwardPowerW(), 0, 'f', 1)
                                         .arg(engine.cwxSidetoneStats());
            });
            sampler->start(500);
            QTimer::singleShot(14000, &engine, [&engine, saved, sampler] {
                sampler->stop();
                engine.stopCwx();
                qInfo().noquote() << "cwx-test: decoder" << engine.cwDecoderCounts() << "|"
                                  << engine.cwDecodedText().right(200).simplified();
                engine.setRfPower(saved->value(QStringLiteral("power")).toInt());
                engine.setCwDecoderEnabled(saved->value(QStringLiteral("decoder")).toBool());
                engine.setMode(saved->value(QStringLiteral("mode")).toString());
                engine.setFrequencyMhz(saved->value(QStringLiteral("freq")).toDouble());
                qInfo() << "cwx-test: restored" << *saved << "sidetone" << engine.cwxSidetoneStats();
            });
        });
    }
    if (parser.isSet(repeatTestOption)) {
        auto* saved = new QVariantMap;
        QTimer::singleShot(8000, &app, [&engine, saved] {
            (*saved)[QStringLiteral("freq")] = engine.frequencyMhz();
            (*saved)[QStringLiteral("mode")] = engine.mode();
            (*saved)[QStringLiteral("memory")] = engine.cwMemories().value(11);
            (*saved)[QStringLiteral("gap")] = engine.macroRepeatGap();
            engine.setMode(QStringLiteral("CW"));
            engine.setFrequencyMhz(14.045);
        });
        QTimer::singleShot(11000, &app, [&engine, saved] {
            bool ownTx = false;
            for (const QVariant& v : engine.slices()) {
                const QVariantMap m = v.toMap();
                if (m.value(QStringLiteral("id")).toInt() == engine.activeSliceId()) {
                    ownTx = m.value(QStringLiteral("tx")).toBool();
                }
            }
            const QString call = engine.callsign();
            if (!ownTx || engine.mode() != QLatin1String("CW") || std::abs(engine.frequencyMhz() - 14.045) > 0.0005
                || call.isEmpty()) {
                qWarning() << "repeat-test: not sending (own TX:" << ownTx << engine.mode() << engine.frequencyMhz()
                           << "callsign" << call << ")";
                engine.setMode(saved->value(QStringLiteral("mode")).toString());
                engine.setFrequencyMhz(saved->value(QStringLiteral("freq")).toDouble());
                return;
            }
            (*saved)[QStringLiteral("power")] = engine.rfPower();
            engine.setRfPower(10);
            engine.setCwMemory(11, QStringLiteral("VVV DE {CALL}"));
            engine.setMacroRepeatGap(3);
            engine.setMacroRepeat(true);
            // Each change of the repeat's state, with the time and the radio.
            auto* t0 = new QElapsedTimer;
            t0->start();
            auto* sends = new int(0);
            QObject::connect(&engine, &AetherSDR::mobile::MobileEngine::macroRepeatChanged, &engine, [&engine, t0, sends] {
                const bool counting = engine.macroRepeatDueAt() > 0;
                if (!counting && !engine.macroRepeatSlot().isEmpty()) {
                    ++*sends;
                }
                qInfo().noquote() << QStringLiteral("repeat-test: %1 s slot=%2 %3 tx=%4")
                                         .arg(t0->elapsed() / 1000.0, 0, 'f', 1)
                                         .arg(engine.macroRepeatSlot().isEmpty() ? QStringLiteral("-") : engine.macroRepeatSlot())
                                         .arg(counting ? QStringLiteral("gap") : QStringLiteral("sending/none"))
                                         .arg(engine.radioTransmitting());
            });
            QTimer::singleShot(700, &engine, [&engine] {
                qInfo() << "repeat-test: M12 with Repeat on, every" << engine.macroRepeatGap() << "s";
                engine.sendCwMemory(11);
            });
            // Watch for the second gap, end it there as a key would.
            auto* watch = new QTimer(&engine);
            QObject::connect(watch, &QTimer::timeout, &engine, [&engine, watch, sends, t0, saved] {
                if (*sends >= 2 && engine.macroRepeatDueAt() > 0) {
                    watch->stop();
                    qInfo() << "repeat-test:" << (*sends >= 2 ? "[ OK ]" : "[FAIL]") << *sends << "sends before the key";
                    engine.cancelMacroRepeat(QStringLiteral("repeat-test key"));
                    qInfo() << "repeat-test:" << (engine.macroRepeatSlot().isEmpty() ? "[ OK ]" : "[FAIL]")
                            << "a key ended the repeat; Repeat still" << engine.macroRepeat();
                    // Again, and Stop while it sends.
                    QTimer::singleShot(4000, &engine, [&engine, saved, t0] {
                        engine.sendCwMemory(11);
                        QTimer::singleShot(1500, &engine, [&engine, saved] {
                            engine.stopCwx();
                            qInfo() << "repeat-test:" << (engine.macroRepeatSlot().isEmpty() ? "[ OK ]" : "[FAIL]")
                                    << "Stop during the send ended the repeat";
                            QTimer::singleShot(5000, &engine, [&engine, saved] {
                                qInfo() << "repeat-test:" << (engine.macroRepeatSlot().isEmpty() && !engine.radioTransmitting() ? "[ OK ]" : "[FAIL]")
                                        << "nothing sent again after Stop";
                                engine.setMacroRepeat(false);
                                engine.setMacroRepeatGap(saved->value(QStringLiteral("gap")).toInt());
                                engine.setCwMemory(11, saved->value(QStringLiteral("memory")).toString());
                                engine.setRfPower(saved->value(QStringLiteral("power")).toInt());
                                engine.setMode(saved->value(QStringLiteral("mode")).toString());
                                engine.setFrequencyMhz(saved->value(QStringLiteral("freq")).toDouble());
                                qInfo() << "repeat-test: restored" << *saved;
                            });
                        });
                    });
                } else if (t0->elapsed() > 60000) {
                    watch->stop();
                    qWarning() << "repeat-test: [FAIL] no second gap within 60 s," << *sends << "sends";
                    engine.stopCwx();
                    engine.setMacroRepeat(false);
                    engine.setMacroRepeatGap(saved->value(QStringLiteral("gap")).toInt());
                    engine.setCwMemory(11, saved->value(QStringLiteral("memory")).toString());
                    engine.setRfPower(saved->value(QStringLiteral("power")).toInt());
                    engine.setMode(saved->value(QStringLiteral("mode")).toString());
                    engine.setFrequencyMhz(saved->value(QStringLiteral("freq")).toDouble());
                    qInfo() << "repeat-test: restored" << *saved;
                }
            });
            watch->start(200);
        });
    }
    if (parser.isSet(setupTestOption)) {
        QTimer::singleShot(4000, &app, [&engine] {
            const auto ok = [](bool pass, const QString& what) {
                qInfo().noquote() << "setup-test:" << (pass ? "[ OK ]" : "[FAIL]") << what;
            };
            const QString name = QStringLiteral("zz setup-test");
            const QStringList props{QStringLiteral("wfBlackLevel"), QStringLiteral("buttonStyle"),
                                    QStringLiteral("pttToggle"), QStringLiteral("digiFilter"),
                                    QStringLiteral("spotModes"), QStringLiteral("macroRepeatGap"),
                                    QStringLiteral("pinnedSections"), QStringLiteral("cwMemories")};
            QVariantMap before;
            for (const QString& p : props) {
                before[p] = engine.property(p.toUtf8().constData());
            }
            const QString activeBefore = engine.activeAppSetup();
            QVariantMap r = engine.saveAppSetup(name);
            ok(r.value(QStringLiteral("ok")).toBool() && engine.appSetups().contains(name)
                   && engine.activeAppSetup() == name, QStringLiteral("saved, listed and in use"));
            // Changes as a user makes them.
            engine.setWfBlackLevel(before.value(QStringLiteral("wfBlackLevel")).toInt() == 77 ? 33 : 77);
            engine.setButtonStyle(before.value(QStringLiteral("buttonStyle")).toString() == QLatin1String("classic")
                                      ? QStringLiteral("light") : QStringLiteral("classic"));
            engine.setPttToggle(!before.value(QStringLiteral("pttToggle")).toBool());
            engine.setDigiFilter(before.value(QStringLiteral("digiFilter")).toString() == QLatin1String("cq")
                                     ? QStringLiteral("all") : QStringLiteral("cq"));
            engine.setSpotModes(before.value(QStringLiteral("spotModes")).toString() == QLatin1String("cw")
                                    ? QStringLiteral("phone") : QStringLiteral("cw"));
            engine.setMacroRepeatGap(before.value(QStringLiteral("macroRepeatGap")).toInt() == 17 ? 23 : 17);
            engine.setPinnedSections({QStringLiteral("TX")});
            const QString memory = engine.cwMemories().value(5);
            engine.setCwMemory(5, QStringLiteral("SETUP TEST"));
            int moved = 0;
            for (const QString& p : props) {
                moved += engine.property(p.toUtf8().constData()) != before.value(p) ? 1 : 0;
            }
            ok(moved == props.size(), QStringLiteral("%1 of %2 settings changed for the test").arg(moved).arg(props.size()));
            int notified = 0;
            const QMetaObject::Connection counter = QObject::connect(&engine, &AetherSDR::mobile::MobileEngine::displayLevelsChanged,
                                                                     &engine, [&notified] { ++notified; });
            r = engine.applyAppSetup(name);
            QObject::disconnect(counter);
            ok(r.value(QStringLiteral("ok")).toBool(), QStringLiteral("applied (later: \"%1\")").arg(r.value(QStringLiteral("later")).toString()));
            ok(notified > 0, QStringLiteral("the pages were told (displayLevelsChanged x%1)").arg(notified));
            for (const QString& p : props) {
                const QVariant now = engine.property(p.toUtf8().constData());
                ok(now == before.value(p), QStringLiteral("%1 back: %2").arg(p, now.toString().left(60)));
            }
            // Export (on a PC the path is copied), import as a second setup.
            // On a PC there is no share sheet (the path is copied): the file counts.
            r = engine.exportAppSetup(name);
            QString base = name;
            for (QChar& c : base) {
                if (!c.isLetterOrNumber() && c != QLatin1Char('-')) {
                    c = QLatin1Char('-');
                }
            }
            const QString exported = QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
                                         .filePath(QStringLiteral("share/OksaSDR-setup-%1.json").arg(base));
            ok(QFile::exists(exported), QStringLiteral("exported (%1)").arg(r.value(QStringLiteral("ok")).toBool()
                                                                          ? QStringLiteral("share sheet")
                                                                          : r.value(QStringLiteral("error")).toString()));
            QFile file(exported);
            bool hasSecrets = false;
            int settingsCount = 0;
            if (file.open(QIODevice::ReadOnly)) {
                const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
                hasSecrets = root.contains(QStringLiteral("secrets"));
                settingsCount = root.value(QStringLiteral("settings")).toObject().size();
                ok(!root.value(QStringLiteral("settings")).toObject().contains(QStringLiteral("GUIClientID")),
                   QStringLiteral("the file has no GUI client ID"));
            }
            ok(hasSecrets && settingsCount > 20, QStringLiteral("the file holds %1 settings and a secrets part").arg(settingsCount));
            r = engine.importAppSetup(QUrl::fromLocalFile(exported));
            const QString imported = r.value(QStringLiteral("name")).toString();
            ok(r.value(QStringLiteral("ok")).toBool() && imported == name + QStringLiteral(" (2)")
                   && engine.appSetups().contains(imported), QStringLiteral("imported as \"%1\"").arg(imported));
            QFile junk(exported + QStringLiteral(".bad"));
            if (junk.open(QIODevice::WriteOnly)) {
                junk.write("{\"format\": \"something else\"}");
                junk.close();
            }
            r = engine.importAppSetup(QUrl::fromLocalFile(junk.fileName()));
            ok(!r.value(QStringLiteral("ok")).toBool(), QStringLiteral("another file refused: %1").arg(r.value(QStringLiteral("error")).toString()));
            junk.remove();
            QFile::remove(exported);
            engine.setCwMemory(5, memory);
            ok(engine.deleteAppSetup(imported).value(QStringLiteral("ok")).toBool()
                   && engine.deleteAppSetup(name).value(QStringLiteral("ok")).toBool()
                   && !engine.appSetups().contains(name) && engine.activeAppSetup().isEmpty(),
               QStringLiteral("test setups deleted"));
            ok(engine.cwMemories() == before.value(QStringLiteral("cwMemories")).toStringList(), QStringLiteral("CW memories as they began"));
            qInfo() << "setup-test: done; in use before:" << activeBefore;
        });
    }
    if (parser.isSet(agcAutoTestOption)) {
        const double mhz = parser.value(agcAutoTestOption).toDouble() > 0 ? parser.value(agcAutoTestOption).toDouble() : 14.150;
        struct Saved { double freq{0}; QString mode; QString agc; int threshold{-1}; QString key; int measured{-1}; bool started{false}; };
        auto saved = std::make_shared<Saved>();
        auto restore = [&engine, saved] {
            if (!saved->key.isEmpty()) {
                AetherSDR::AppSettings::instance().remove(saved->key);
                AetherSDR::AppSettings::instance().save();
            }
            // The radio keeps AGC-T per band: the test band's put back first.
            engine.setAgcThreshold(saved->threshold);
            engine.setFrequencyMhz(saved->freq);
            engine.setMode(saved->mode);
            QTimer::singleShot(2500, &engine, [&engine, saved] {
                engine.setAgcMode(saved->agc);
                engine.setAgcThreshold(saved->threshold);
                QTimer::singleShot(2000, &engine, [&engine, saved] {
                    qInfo().noquote() << "agc-auto-test: restored" << engine.frequencyMhz() << engine.mode() << engine.agcMode()
                                      << "AGC-T" << engine.agcThreshold() << "(was" << saved->freq << saved->mode << saved->agc
                                      << saved->threshold << ")";
                });
            });
        };
        QTimer::singleShot(8000, &app, [&engine, saved, mhz] {
            saved->freq = engine.frequencyMhz();
            saved->mode = engine.mode();
            saved->agc = engine.agcMode();
            saved->threshold = engine.agcThreshold();
            qInfo().noquote() << "agc-auto-test: before" << saved->freq << saved->mode << saved->agc << "AGC-T" << saved->threshold
                              << "| radio's Auto available" << engine.agcAuto().value(QStringLiteral("radioAvailable")).toBool();
            engine.setMode(QStringLiteral("USB"));
            engine.tuneToCentred(mhz);
        });
        QTimer::singleShot(16000, &app, [&engine, saved, restore, mhz] {
            qInfo().noquote() << "agc-auto-test: on" << engine.frequencyMhz() << engine.mode() << engine.agcMode()
                              << "AGC-T" << engine.agcThreshold() << "S" << engine.sMeterDbm();
            QObject::connect(&engine, &AetherSDR::mobile::MobileEngine::agcAutoChanged, &engine, [&engine, saved, restore, mhz] {
                const QVariantMap a = engine.agcAuto();
                const bool measuring = a.value(QStringLiteral("measuring")).toBool();
                if (measuring) {
                    saved->started = true;
                    return;
                }
                if (!saved->started || saved->measured >= 0) {
                    return;
                }
                saved->measured = a.value(QStringLiteral("remembered")).toInt();
                saved->key = QStringLiteral("MobileAgcT_%1_voice").arg(AetherSDR::BandSettings::bandForFrequency(engine.frequencyMhz()));
                qInfo().noquote() << "agc-auto-test:" << (saved->measured >= 0 && engine.agcThreshold() == saved->measured ? "[ OK ]" : "[FAIL]")
                                  << "measured" << saved->measured << "AGC-T now" << engine.agcThreshold() << "|" << a.value(QStringLiteral("note")).toString();
                if (saved->measured < 0) {
                    restore();
                    return;
                }
                // Moved away (as the radio's band recall would; the memory put
                // back, as the slider lets it go), the band left and come back to.
                const int away = saved->measured > 50 ? saved->measured - 25 : saved->measured + 25;
                engine.setAgcThreshold(away);
                AetherSDR::AppSettings::instance().setValue(saved->key, saved->measured);
                QTimer::singleShot(2000, &engine, [&engine, saved, restore, away, mhz] {
                    const double other = mhz > 10.0 ? 7.150 : 14.150;
                    qInfo() << "agc-auto-test: AGC-T moved to" << engine.agcThreshold() << "(asked" << away << "), to" << other;
                    engine.setFrequencyMhz(other);
                    QTimer::singleShot(3500, &engine, [&engine, saved, restore, mhz] {
                        engine.setFrequencyMhz(mhz);
                        engine.setMode(QStringLiteral("USB"));
                        QTimer::singleShot(4000, &engine, [&engine, saved, restore, mhz] {
                            qInfo().noquote() << "agc-auto-test:" << (engine.agcThreshold() == saved->measured ? "[ OK ]" : "[FAIL]")
                                              << "back on" << mhz << "USB: AGC-T" << engine.agcThreshold() << "measured" << saved->measured;
                            restore();
                        });
                    });
                });
            });
            engine.agcAutoPress();
            QTimer::singleShot(400, &engine, [&engine, saved, restore] {
                if (!saved->started) {
                    qInfo().noquote() << "agc-auto-test: not measuring:" << engine.agcAuto().value(QStringLiteral("note")).toString();
                    restore();
                }
            });
        });
    }
    if (parser.isSet(buttonStyleOption)) {
        engine.setButtonStyle(parser.value(buttonStyleOption));
    }
    if (parser.isSet(filterEdgesOption)) {
        const QStringList e = parser.value(filterEdgesOption).split(QLatin1Char(','));
        auto* old = new QPair<int, int>;
        QTimer::singleShot(8000, &app, [&engine, e, old] {
            *old = {engine.filterLow(), engine.filterHigh()};
            qInfo() << "filter-edges-test: was" << old->first << old->second;
            engine.setFilterEdges(e.value(0).toInt(), e.value(1).toInt());
        });
        QTimer::singleShot(10000, &app, [&engine] {
            qInfo() << "filter-edges-test: radio now" << engine.filterLow() << engine.filterHigh();
        });
        QTimer::singleShot(11000, &app, [&engine, old] { engine.setFilterEdges(old->first, old->second); });
        QTimer::singleShot(13000, &app, [&engine] {
            qInfo() << "filter-edges-test: restored" << engine.filterLow() << engine.filterHigh();
        });
    }
    if (parser.isSet(spotFilterOption)) {
        const QStringList f = parser.value(spotFilterOption).split(QLatin1Char(','));
        engine.setSpotModes(f.value(0, QStringLiteral("all")));
        engine.setSpotMaxAgeMin(f.value(1, QStringLiteral("0")).toInt());
    }
    if (parser.isSet(midiImportOption)) {
        const QString path = parser.value(midiImportOption);
        QTimer::singleShot(8000, &app, [&engine, path] {
            engine.midiImport(QUrl::fromLocalFile(path));
            qInfo().noquote() << "midi-import:" << engine.midi().value(QStringLiteral("import")).toMap();
        });
    }
    if (parser.isSet(smartLinkSignOutTestOption)) {
        // The refresh from the kept sign-in starts with the engine; Sign out
        // lands before its answer, which must not sign in again.
        QTimer::singleShot(0, &app, [&engine] {
            qInfo().noquote() << "signout-test: state" << engine.smartLinkState() << "-> Sign out";
            engine.signOutSmartLink();
        });
        QTimer::singleShot(10000, &app, [&engine] {
            qInfo().noquote() << "signout-test: 10 s later" << engine.smartLinkState();
            QCoreApplication::quit();
        });
    }
    if (parser.isSet(radioCommandsOption)) {
        const QStringList commands = parser.value(radioCommandsOption).split(QLatin1Char(';'), Qt::SkipEmptyParts);
        QTimer::singleShot(7000, &app, [&engine, commands] {
            for (const QString& c : commands) {
                engine.devCommand(c.trimmed());
            }
        });
    }
    if (parser.isSet(setStepOption)) {
        const int hz = parser.value(setStepOption).toInt();
        QTimer::singleShot(8000, &app, [&engine, hz] { engine.setStepHz(hz); });
    }
    if (parser.isSet(selectBandOption)) {
        const QString band = parser.value(selectBandOption);
        QTimer::singleShot(9000, &app, [&engine, band] {
            qInfo().noquote() << "select-band: bands" << engine.bands().join(QLatin1Char(' ')) << "-> pressing" << band;
            engine.selectBand(band);
        });
    }
    if (parser.isSet(setModeOption)) {
        const QString mode = parser.value(setModeOption);
        QTimer::singleShot(6000, &app, [&engine, mode] { engine.setMode(mode); });
    }
    if (parser.isSet(cwPaddlesOption)) {
        engine.setCwPaddles(parser.value(cwPaddlesOption) == QLatin1String("on"));
    }
    if (parser.isSet(micGainOption)) {
        engine.setMicGainDb(parser.value(micGainOption).toDouble());
    }
    if (parser.isSet(repeaterTestOption)) {
        const QStringList spec = parser.value(repeaterTestOption).split(QLatin1Char(':'));
        const double rxMhz = spec.value(0).toDouble();
        const QString dir = spec.value(1, QStringLiteral("down"));
        const double offsetMhz = spec.value(2).toDouble();
        const int tuneMs = std::clamp(spec.value(3).toInt(), 0, 3000);
        // What the slice had, put back at the end: a TX offset left behind
        // would move the next SSB transmission too.
        auto* before = new QVariantMap;
        QTimer::singleShot(7500, &app, [&engine, before] {
            *before = {{QStringLiteral("mode"), engine.mode()}, {QStringLiteral("mhz"), engine.frequencyMhz()},
                       {QStringLiteral("dir"), engine.repeaterDir()},
                       {QStringLiteral("offset"), engine.repeaterOffsetMhz()}};
            qInfo() << "repeater-test: before" << *before;
        });
        QTimer::singleShot(12000 + tuneMs + 2000, &app, [&engine, before] {
            engine.setRepeaterOffsetMhz(before->value(QStringLiteral("offset")).toDouble());
            engine.setRepeaterDir(before->value(QStringLiteral("dir")).toString());
            engine.setMode(before->value(QStringLiteral("mode")).toString());
            engine.setFrequencyMhz(before->value(QStringLiteral("mhz")).toDouble());
            qInfo() << "repeater-test: restored" << *before << "TX offset" << engine.txOffsetMhz();
            delete before;
        });
        QTimer::singleShot(8000, &app, [&engine, rxMhz] {
            engine.setMode(QStringLiteral("FM"));
            engine.setFrequencyMhz(rxMhz);
        });
        QTimer::singleShot(10000, &app, [&engine, dir, offsetMhz] {
            engine.setRepeaterDir(dir);
            engine.setRepeaterOffsetMhz(offsetMhz);
        });
        QTimer::singleShot(12000, &app, [&engine, rxMhz, tuneMs] {
            qInfo() << "repeater-test: RX" << engine.frequencyMhz() << "mode" << engine.mode() << "dir"
                    << engine.repeaterDir() << "offset" << engine.repeaterOffsetMhz() << "TX offset"
                    << engine.txOffsetMhz() << "-> TX" << engine.frequencyMhz() + engine.txOffsetMhz();
            bool ownTx = false;
            for (const QVariant& v : engine.slices()) {
                const QVariantMap m = v.toMap();
                if (m.value(QStringLiteral("id")).toInt() == engine.activeSliceId()) {
                    ownTx = m.value(QStringLiteral("tx")).toBool();
                }
            }
            if (tuneMs <= 0 || !ownTx || std::abs(engine.frequencyMhz() - rxMhz) > 0.0005) {
                qWarning() << "repeater-test: not keying (own slice transmits:" << ownTx << ")";
                return;
            }
            qInfo() << "repeater-test: TUNE on for" << tuneMs << "ms";
            engine.toggleTune();
            QTimer::singleShot(tuneMs, &engine, [&engine] {
                if (engine.tuning()) {
                    engine.toggleTune();
                }
                qInfo() << "repeater-test: TUNE off";
            });
        });
    }
    if (parser.isSet(micLevelTestOption)) {
        const int testLevel = std::clamp(parser.value(micLevelTestOption).toInt(), 0, 100);
        QTimer::singleShot(8000, &app, [&engine] { engine.setFrequencyMhz(14.250); });
        QTimer::singleShot(10000, &app, [&engine, testLevel] {
            bool ownTx = false;
            for (const QVariant& v : engine.slices()) {
                const QVariantMap m = v.toMap();
                if (m.value(QStringLiteral("id")).toInt() == engine.activeSliceId()) {
                    ownTx = m.value(QStringLiteral("tx")).toBool();
                }
            }
            if (!ownTx || std::abs(engine.frequencyMhz() - 14.250) > 0.0005 || engine.mode() != QLatin1String("USB")) {
                qWarning() << "mic-level-test: not keying";
                return;
            }
            const int power = engine.rfPower();
            const int micLevel = engine.radioMicLevel();
            engine.setRfPower(10);
            auto* sum = new QVariantMap;
            auto* sampler = new QTimer(&engine);
            QObject::connect(sampler, &QTimer::timeout, &engine, [&engine, sum] {
                if (engine.radioTransmitting()) {
                    const QString k = QString::number(engine.radioMicLevel());
                    (*sum)[k + "n"] = sum->value(k + "n").toInt() + 1;
                    (*sum)[k + "w"] = sum->value(k + "w").toDouble() + engine.forwardPowerW();
                    (*sum)[k + "mic"] = engine.micLevelDbfs();
                }
            });
            sampler->start(100);
            auto burst = [&engine](int level, int at) {
                QTimer::singleShot(at, &engine, [&engine, level] { engine.setRadioMicLevel(level); });
                QTimer::singleShot(at + 800, &engine, [&engine] { engine.setPtt(true, QStringLiteral("mic-level-test")); });
                QTimer::singleShot(at + 2800, &engine, [&engine] { engine.setPtt(false, QStringLiteral("mic-level-test")); });
            };
            burst(testLevel, 500);
            QTimer::singleShot(4500, &engine, [&engine, sampler, sum, power, micLevel, testLevel] {
                sampler->stop();
                {
                    const QString k = QString::number(testLevel);
                    const int n = sum->value(k + "n").toInt();
                    qInfo().noquote() << QStringLiteral("mic-level-test: radio mic level %1: average %2 W over %3 samples, Mic meter %4 dB")
                                             .arg(k).arg(n ? sum->value(k + "w").toDouble() / n : 0.0, 0, 'f', 2).arg(n)
                                             .arg(sum->value(k + "mic").toDouble(), 0, 'f', 1);
                }
                engine.setRadioMicLevel(micLevel);
                engine.setRfPower(power);
                qInfo() << "mic-level-test: restored mic level" << micLevel << "power" << power;
            });
        });
    }
    if (parser.isSet(pttToggleTestOption)) {
        QTimer::singleShot(8000, &app, [&engine] { engine.setFrequencyMhz(14.250); });
        QTimer::singleShot(10000, &app, [&engine] {
            const int power = engine.rfPower();
            const bool wasToggle = engine.pttToggle();
            engine.setRfPower(10);
            engine.setPttToggle(true);
            auto log = [&engine](const char* what) {
                qInfo().noquote() << QStringLiteral("ptt-toggle-test: %1: latched=%2 tx=%3")
                                         .arg(QLatin1String(what)).arg(engine.pttLatched()).arg(engine.radioTransmitting());
            };
            QTimer::singleShot(500, &engine, [&engine, log] { engine.togglePtt(); log("tapped on"); });
            QTimer::singleShot(2000, &engine, [log] { log("1.5 s later"); });
            QTimer::singleShot(2500, &engine, [&engine, log] { engine.togglePtt(); log("tapped off"); });
            QTimer::singleShot(3500, &engine, [&engine, log, power, wasToggle] {
                log("1 s later");
                engine.setPttToggle(wasToggle);
                engine.setRfPower(power);
                qInfo() << "ptt-toggle-test: restored power" << power << "toggle" << wasToggle;
            });
        });
    }
    if (parser.isSet(cwTextOption)) {
        const QString text = parser.value(cwTextOption);
        QTimer::singleShot(6000, &app, [&engine, text] {
            engine.setCwDecoderEnabled(true);
            engine.addCwDecodedForTest(text);
            qInfo() << "cw-text: calls" << engine.cwCalls();
        });
    }
    if (parser.isSet(cwDecodeTestOption)) {
        const double mhz = parser.value(cwDecodeTestOption).toDouble();
        auto* saved = new QVariantMap;
        QTimer::singleShot(8000, &app, [&engine, saved, mhz] {
            (*saved)[QStringLiteral("freq")] = engine.frequencyMhz();
            (*saved)[QStringLiteral("mode")] = engine.mode();
            (*saved)[QStringLiteral("decoder")] = engine.cwDecoderEnabled();
            engine.setMode(QStringLiteral("CW"));
            engine.setFrequencyMhz(mhz);
            engine.setCwDecoderEnabled(true);
            qInfo() << "cw-decode-test: listening on" << mhz << "MHz CW";
        });
        for (int s = 20; s <= 70; s += 10) {
            QTimer::singleShot(8000 + s * 1000, &app, [&engine, s] {
                qInfo().noquote() << QStringLiteral("cw-decode-test %1 s: %2, sens %3, %4 | %5 | calls %6")
                                         .arg(s).arg(engine.cwDecoderStats()).arg(engine.cwDecoderSensitivity())
                                         .arg(engine.cwDecoderCounts(), engine.cwDecodedText().right(160).simplified(),
                                              engine.cwCalls().join(QLatin1Char(' ')));
            });
        }
        QTimer::singleShot(8000 + 71000, &app, [&engine, saved] {
            engine.setCwDecoderEnabled(saved->value(QStringLiteral("decoder")).toBool());
            engine.setMode(saved->value(QStringLiteral("mode")).toString());
            engine.setFrequencyMhz(saved->value(QStringLiteral("freq")).toDouble());
            qInfo() << "cw-decode-test: restored" << *saved;
        });
    }
    if (parser.isSet(paddleTestOption)) {
        auto* saved = new QVariantMap;
        (*saved)[QStringLiteral("testMode")] = parser.value(paddleTestModeOption).toUpper();
        QTimer::singleShot(8000, &app, [&engine, saved] {
            (*saved)[QStringLiteral("freq")] = engine.frequencyMhz();
            (*saved)[QStringLiteral("mode")] = engine.mode();
            engine.setMode(QStringLiteral("CW"));
            engine.setFrequencyMhz(14.045);
        });
        QTimer::singleShot(11000, &app, [&engine, saved] {
            bool ownTx = false;
            for (const QVariant& v : engine.slices()) {
                const QVariantMap m = v.toMap();
                if (m.value(QStringLiteral("id")).toInt() == engine.activeSliceId()) {
                    ownTx = m.value(QStringLiteral("tx")).toBool();
                }
            }
            if (!ownTx || engine.mode() != QLatin1String("CW") || std::abs(engine.frequencyMhz() - 14.045) > 0.0005) {
                qWarning() << "paddle-test: not keying";
                return;
            }
            (*saved)[QStringLiteral("power")] = engine.rfPower();
            (*saved)[QStringLiteral("iambicMode")] = engine.radioSetup().value(QStringLiteral("iambicMode"));
            engine.setRfPower(10);
            if (!(*saved)[QStringLiteral("testMode")].toString().isEmpty()) {
                engine.setRadioSetup(QStringLiteral("iambicMode"),
                                     (*saved)[QStringLiteral("testMode")].toString() == QLatin1String("A") ? 0 : 1);
            }
            auto step = [&engine](int at, bool dit, bool dah, const char* what) {
                QTimer::singleShot(at, &engine, [&engine, dit, dah, what] {
                    engine.setCwPaddleState(dit, dah);
                    qInfo().noquote() << QStringLiteral("paddle-test: %1 (elements so far %2, %3 WPM)")
                                             .arg(QLatin1String(what)).arg(engine.paddleElements()).arg(engine.cwSpeed());
                });
            };
            step(700, true, false, "dit down");
            step(1300, false, false, "dit up");
            step(2300, false, true, "dah down");
            step(2900, false, false, "dah up");
            step(3900, true, true, "both down");
            step(4700, false, false, "both up");
            QTimer::singleShot(7000, &engine, [&engine, saved] {
                qInfo() << "paddle-test: elements" << engine.paddleElements() << "iambic mode was"
                        << saved->value(QStringLiteral("iambicMode")) << "test" << saved->value(QStringLiteral("testMode"));
                if (!saved->value(QStringLiteral("testMode")).toString().isEmpty()) {
                    engine.setRadioSetup(QStringLiteral("iambicMode"), saved->value(QStringLiteral("iambicMode")));
                }
                engine.setRfPower(saved->value(QStringLiteral("power")).toInt());
                engine.setMode(saved->value(QStringLiteral("mode")).toString());
                engine.setFrequencyMhz(saved->value(QStringLiteral("freq")).toDouble());
                qInfo() << "paddle-test: restored" << *saved;
            });
        });
    }
    if (parser.isSet(cqTestOption)) {
        const QString call = parser.value(cqTestOption).trimmed().toUpper();
        auto* st = new QVariantMap;
        auto* timer = new QTimer(&engine);
        static const double candidates[] = {14.032, 14.037, 14.043, 14.048, 14.053};
        QTimer::singleShot(8000, &app, [&engine, st, timer, call] {
            bool ownTx = false;
            for (const QVariant& v : engine.slices()) {
                const QVariantMap m = v.toMap();
                if (m.value(QStringLiteral("id")).toInt() == engine.activeSliceId()) {
                    ownTx = m.value(QStringLiteral("tx")).toBool();
                }
            }
            if (!ownTx || call.isEmpty()) {
                qWarning() << "cq-test: not keying (own TX" << ownTx << ")";
                return;
            }
            (*st)[QStringLiteral("freq")] = engine.frequencyMhz();
            (*st)[QStringLiteral("mode")] = engine.mode();
            (*st)[QStringLiteral("power")] = engine.rfPower();
            (*st)[QStringLiteral("speed")] = engine.cwSpeed();
            (*st)[QStringLiteral("decoder")] = engine.cwDecoderEnabled();
            engine.setMode(QStringLiteral("CW"));
            engine.setCwSpeed(22);
            engine.setCwDecoderEnabled(true);
            // Scan: 2.5 s on each candidate, keep the loudest S-meter reading.
            (*st)[QStringLiteral("step")] = 0;
            (*st)[QStringLiteral("best")] = 0;
            (*st)[QStringLiteral("bestDbm")] = 0.0;
            (*st)[QStringLiteral("peak")] = -200.0;
            engine.setFrequencyMhz(candidates[0]);
            QObject::connect(timer, &QTimer::timeout, &engine, [&engine, st, timer, call] {
                const int step = (*st)[QStringLiteral("step")].toInt();
                (*st)[QStringLiteral("peak")] = std::max((*st)[QStringLiteral("peak")].toDouble(), engine.sMeterDbm());
                const int ticks = (*st)[QStringLiteral("ticks")].toInt() + 1;
                (*st)[QStringLiteral("ticks")] = ticks;
                if (step < 5 && ticks >= 10) {   // 2.5 s per candidate
                    const double peak = (*st)[QStringLiteral("peak")].toDouble();
                    qInfo().noquote() << QStringLiteral("cq-test: %1 MHz peak %2 dBm").arg(candidates[step], 0, 'f', 3).arg(peak, 0, 'f', 1);
                    if (step == 0 || peak < (*st)[QStringLiteral("bestDbm")].toDouble()) {
                        (*st)[QStringLiteral("best")] = step;
                        (*st)[QStringLiteral("bestDbm")] = peak;
                    }
                    (*st)[QStringLiteral("step")] = step + 1;
                    (*st)[QStringLiteral("ticks")] = 0;
                    (*st)[QStringLiteral("peak")] = -200.0;
                    if (step + 1 < 5) {
                        engine.setFrequencyMhz(candidates[step + 1]);
                    } else {
                        const double f = candidates[(*st)[QStringLiteral("best")].toInt()];
                        engine.setFrequencyMhz(f);
                        engine.setRfPower(25);
                        qInfo() << "cq-test: quietest" << f << "MHz; QRL?";
                        QTimer::singleShot(1500, &engine, [&engine] { engine.sendCwx(QStringLiteral("QRL?")); });
                        (*st)[QStringLiteral("phase")] = QStringLiteral("qrl");
                    }
                    return;
                }
                if (step < 5) {
                    return;
                }
                // Stop on a bad match whenever we are on the air.
                if (engine.radioTransmitting() && engine.swrValid() && engine.swr() > 2.5) {
                    qWarning() << "cq-test: SWR" << engine.swr() << "- stopping";
                    engine.stopCwx();
                }
                const QString phase = (*st)[QStringLiteral("phase")].toString();
                const int t = ticks;
                if (phase == QLatin1String("qrl") && t == 30) {   // ~4 s listening after QRL?
                    if (engine.sMeterDbm() > -95.0) {
                        qWarning() << "cq-test: frequency in use after QRL? (" << engine.sMeterDbm() << "dBm) - no CQ";
                        (*st)[QStringLiteral("phase")] = QStringLiteral("done");
                        (*st)[QStringLiteral("ticks")] = 0;
                        return;
                    }
                    const QString cq = QStringLiteral("CQ CQ CQ DE %1 %1 K").arg(call);
                    engine.sendCwx(cq + QLatin1Char(' ') + cq);
                    qInfo() << "cq-test: sending" << cq << "x2";
                    (*st)[QStringLiteral("phase")] = QStringLiteral("cq");
                    (*st)[QStringLiteral("ticks")] = 0;
                } else if (phase == QLatin1String("cq") && !engine.radioTransmitting() && t > 20) {
                    qInfo() << "cq-test: CQ done, listening 60 s";
                    (*st)[QStringLiteral("phase")] = QStringLiteral("listen");
                    (*st)[QStringLiteral("ticks")] = 0;
                } else if (phase == QLatin1String("listen") && t % 20 == 0) {
                    qInfo().noquote() << QStringLiteral("cq-test: %1 s, S %2 dBm, decoder %3 | %4")
                                             .arg(t / 4).arg(engine.sMeterDbm(), 0, 'f', 0).arg(engine.cwDecoderStats(),
                                                  engine.cwDecodedText().right(200).simplified());
                    if (t >= 240) {
                        (*st)[QStringLiteral("phase")] = QStringLiteral("done");
                        (*st)[QStringLiteral("ticks")] = 0;
                    }
                } else if (phase == QLatin1String("done") && t == 1) {
                    timer->stop();
                    engine.setRfPower((*st)[QStringLiteral("power")].toInt());
                    engine.setCwSpeed((*st)[QStringLiteral("speed")].toInt());
                    engine.setCwDecoderEnabled((*st)[QStringLiteral("decoder")].toBool());
                    engine.setMode((*st)[QStringLiteral("mode")].toString());
                    engine.setFrequencyMhz((*st)[QStringLiteral("freq")].toDouble());
                    qInfo() << "cq-test: restored power" << (*st)[QStringLiteral("power")] << "speed" << (*st)[QStringLiteral("speed")];
                    QTimer::singleShot(1500, qApp, &QCoreApplication::quit);
                }
            });
            timer->start(250);
        });
    }
    if (parser.isSet(keyTestOption)) {
        auto* saved = new QVariantMap;
        QTimer::singleShot(8000, &app, [&engine, saved] {
            (*saved)[QStringLiteral("freq")] = engine.frequencyMhz();
            (*saved)[QStringLiteral("mode")] = engine.mode();
            engine.setMode(QStringLiteral("CW"));
            engine.setFrequencyMhz(14.045);
        });
        QTimer::singleShot(11000, &app, [&engine, saved] {
            bool ownTx = false;
            for (const QVariant& v : engine.slices()) {
                const QVariantMap m = v.toMap();
                if (m.value(QStringLiteral("id")).toInt() == engine.activeSliceId()) {
                    ownTx = m.value(QStringLiteral("tx")).toBool();
                }
            }
            if (!ownTx || engine.mode() != QLatin1String("CW") || std::abs(engine.frequencyMhz() - 14.045) > 0.0005) {
                qWarning() << "key-test: not keying";
                return;
            }
            (*saved)[QStringLiteral("power")] = engine.rfPower();
            engine.setRfPower(10);
            QTimer::singleShot(700, &engine, [&engine] { engine.setCwKey(true); qInfo() << "key-test: key down" << engine.cwKeyDown(); });
            QTimer::singleShot(1200, &engine, [&engine] {
                qInfo() << "key-test: held, tx" << engine.radioTransmitting() << "power" << engine.forwardPowerW();
            });
            QTimer::singleShot(1700, &engine, [&engine] { engine.setCwKey(false, QStringLiteral("key-test")); qInfo() << "key-test: key up"; });
            QTimer::singleShot(3500, &engine, [&engine, saved] {
                engine.setRfPower(saved->value(QStringLiteral("power")).toInt());
                engine.setMode(saved->value(QStringLiteral("mode")).toString());
                engine.setFrequencyMhz(saved->value(QStringLiteral("freq")).toDouble());
                qInfo() << "key-test: restored" << *saved;
            });
        });
    }
    if (parser.isSet(pttTestOption)) {
        const int ms = std::clamp(parser.value(pttTestOption).toInt(), 500, 5000);
        QTimer::singleShot(8000, &app, [&engine] { engine.setFrequencyMhz(14.250); });
        QTimer::singleShot(10000, &app, [&engine, ms] {
            bool ownTx = false;
            for (const QVariant& v : engine.slices()) {
                const QVariantMap m = v.toMap();
                if (m.value(QStringLiteral("id")).toInt() == engine.activeSliceId()) {
                    ownTx = m.value(QStringLiteral("tx")).toBool();
                }
            }
            if (!ownTx || std::abs(engine.frequencyMhz() - 14.250) > 0.0005) {
                qWarning() << "ptt-test: not keying (own slice transmits:" << ownTx
                           << "frequency:" << engine.frequencyMhz() << ")";
                return;
            }
            const int power = engine.rfPower();
            engine.setRfPower(10);
            auto* sampler = new QTimer(&engine);
            QObject::connect(sampler, &QTimer::timeout, &engine, [&engine] {
                qInfo().noquote() << QStringLiteral("ptt-test: tx=%1 micLive=%2 mic=%3 dB peak=%4 dB power=%5 W comp=%6 dB")
                                         .arg(engine.radioTransmitting()).arg(engine.micMeterLive())
                                         .arg(engine.micLevelDbfs(), 0, 'f', 1).arg(engine.micPeakDbfs(), 0, 'f', 1)
                                         .arg(engine.forwardPowerW(), 0, 'f', 1)
                                         .arg(engine.compReductionDb(), 0, 'f', 1);
            });
            QTimer::singleShot(1000, &engine, [&engine, sampler, ms, power] {
                qInfo() << "ptt-test: PTT on for" << ms << "ms";
                sampler->start(250);
                engine.setPtt(true, QStringLiteral("ptt-test"));
                QTimer::singleShot(ms, &engine, [&engine, sampler, power] {
                    engine.setPtt(false, QStringLiteral("ptt-test"));
                    qInfo() << "ptt-test: PTT off";
                    QTimer::singleShot(1500, &engine, [&engine, sampler, power] {
                        sampler->stop();
                        engine.setRfPower(power);
                        qInfo() << "ptt-test: power back to" << power;
                    });
                });
            });
        });
    }
    if (parser.isSet(previewNoSliceOption)) {
        QTimer::singleShot(6000, &app, [&qml] {
            for (QObject* root : qml.rootObjects()) {
                for (QObject* notice : root->findChildren<QObject*>(QStringLiteral("noSliceNotice"))) {
                    notice->setProperty("preview", true);
                }
            }
        });
    }
    if (parser.isSet(meterChooserOption)) {
        const QStringList popupArgs = parser.value(meterChooserOption).split(QLatin1Char(':'));
        const QString name = popupArgs.value(0);
        const int section = popupArgs.value(1, QStringLiteral("-1")).toInt();
        // After --controls drawer (6 s) has shown its tab.
        QTimer::singleShot(7000, &app, [&qml, name, section] {
            for (QObject* root : qml.rootObjects()) {
                // Every match: a page can hold a hidden twin (e.g. the info
                // panel's one-line copy); only the visible one shows.
                for (QObject* chooser : findNamedObjects(root, name)) {
                    const auto* host = qvariant_cast<QQuickItem*>(chooser->property("parent"));
                    if (!host || host->isVisible()) {
                        // A dialog that needs content offers preview() with sample data.
                        const bool hasPreview = chooser->metaObject()->indexOfMethod("preview()") >= 0;
                        QMetaObject::invokeMethod(chooser, hasPreview ? "preview" : "open");
                        if (section >= 0) {
                            chooser->setProperty("section", section);
                        }
                    }
                }
            }
        });
    }
    if (parser.isSet(wheelIosTestOption)) {
        QTimer::singleShot(9000, &app, [&qml] {
            for (QObject* root : qml.rootObjects()) {
                auto* window = qobject_cast<QQuickWindow*>(root);
                if (!window) {
                    continue;
                }
                for (QObject* scroll : findNamedObjects(root, QStringLiteral("controlsTabScroll"))
                                           + findNamedObjects(root, QStringLiteral("pinnedScroll"))) {
                    auto* item = qobject_cast<QQuickItem*>(scroll);
                    auto* flick = qvariant_cast<QQuickItem*>(scroll->property("contentItem"));
                    if (!item || !item->isVisible() || !flick) {
                        continue;
                    }
                    flick->setProperty("contentY", 0.0);
                    const qreal room = flick->property("contentHeight").toReal() - item->height();
                    // quiview.mm handleScroll: pixelDelta = the pan's step,
                    // angleDelta = 2 x it, no phase, the cursor where the
                    // gesture began (here the panel's centre).
                    const QPointF scene = item->mapToScene(QPointF(item->width() / 2, item->height() / 2));
                    const QPointF global = window->mapToGlobal(scene);
                    ulong stamp = 5000;
                    const int kEvents = qEnvironmentVariableIntValue("WHEEL_EVENTS") > 0
                        ? qEnvironmentVariableIntValue("WHEEL_EVENTS") : 240;
                    QStringList trace;
                    for (int i = 1; i <= kEvents; ++i) {
                        QWheelEvent ev(scene, global, QPoint(0, -12), QPoint(0, -24), Qt::NoButton, Qt::NoModifier,
                                       Qt::NoScrollPhase, false);
                        ev.setTimestamp(stamp += 16);
                        QCoreApplication::sendEvent(window, &ev);
                        QEventLoop loop;
                        QTimer::singleShot(16, &loop, &QEventLoop::quit);
                        loop.exec();
                        if (i % (kEvents / 8) == 0) {
                            trace << QString::number(flick->property("contentY").toReal(), 'f', 0);
                        }
                    }
                    QEventLoop settle;
                    QTimer::singleShot(1500, &settle, &QEventLoop::quit);
                    settle.exec();
                    qInfo().noquote() << "wheel-test-ios:" << scroll->objectName() << "room" << room
                                      << "contentY every 30 events" << trace.join(QLatin1Char(' '))
                                      << "final" << flick->property("contentY").toReal()
                                      << "(" << kEvents * 12 << "px scrolled)";
                }
            }
        });
    }
    if (parser.isSet(zoomTestOption)) {
        const int n = std::clamp(parser.value(zoomTestOption).toInt(), 1, 20);
        for (int i = 0; i < 2 * n; ++i) {
            QTimer::singleShot(9000 + i * 700, &app, [&engine, i, n] {
                engine.zoom(i < n ? 0.5 : 2.0);
            });
            QTimer::singleShot(9000 + i * 700 + 600, &app, [&engine, i] {
                qInfo() << "zoom-test: step" << i << "span" << engine.panBandwidthMhz() * 1e3 << "kHz";
            });
        }
    }
    if (parser.isSet(ft8WavOption)) {
        QString path = parser.value(ft8WavOption);
        const bool ft4 = path.startsWith(QLatin1String("ft4:"));
        if (ft4) {
            path = path.mid(4);
        }
        // pass=LOW-HIGH: before the path: the receive filter the recording
        // was made through (roadmap 195).
        int passLow = 0;
        int passHigh = 0;
        if (path.startsWith(QLatin1String("pass="))) {
            const QString range = path.section(QLatin1Char(':'), 0, 0).mid(5);
            passLow = range.section(QLatin1Char('-'), 0, 0).toInt();
            passHigh = range.section(QLatin1Char('-'), 1, 1).toInt();
            path = path.section(QLatin1Char(':'), 1);
        }
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            qCritical().noquote() << "ft8-wav: cannot open" << path;
            return 1;
        }
        const QByteArray wav = file.readAll();
        // The samples after the "data" chunk's header.
        const qsizetype data = wav.indexOf("data");
        if (data < 0 || wav.size() < data + 8) {
            qCritical().noquote() << "ft8-wav: no data chunk in" << path;
            return 1;
        }
        std::vector<float> s12;
        for (qsizetype i = data + 8; i + 1 < wav.size(); i += 2) {
            s12.push_back(float(qint16(quint8(wav[i]) | (quint8(wav[i + 1]) << 8))) / 32768.0f);
        }
        Ft8Engine ft8;
        ft8.setProtocol(ft4 ? Ft8Engine::Protocol::Ft4 : Ft8Engine::Protocol::Ft8);
        ft8.setPassband(passLow, passHigh);
        const auto decodes = ft8.decodeSamples(s12, 0);
        for (const Ft8Engine::Decode& d : decodes) {
            qInfo().noquote() << QStringLiteral("ft8-wav %1 %2 %3 %4").arg(d.snr, 3).arg(d.dt, 4, 'f', 1).arg(int(d.freq), 4).arg(d.text);
        }
        qInfo().noquote() << "ft8-wav:" << decodes.size() << "decodes in" << path;
        return 0;
    }
    if (parser.isSet(ft8TestOption) && parser.value(ft8TestOption).contains(QStringLiteral("selftest"))) {
        // Our own transmit audio through our own decoder, no radio.
        for (const bool ft4 : {false, true}) {
            Ft8Engine ft8;
            ft8.setProtocol(ft4 ? Ft8Engine::Protocol::Ft4 : Ft8Engine::Protocol::Ft8);
            const QStringList messages{QStringLiteral("CQ OH6OKSA"), QStringLiteral("<K1ABC> OH6OKSA"),
                                       QStringLiteral("K1ABC <OH6OKSA> -12"), QStringLiteral("K1ABC <OH6OKSA> R-09"),
                                       QStringLiteral("<K1ABC> OH6OKSA RR73"), QStringLiteral("<K1ABC> OH6OKSA 73"),
                                       QStringLiteral("CQ OH2XO KP20"), QStringLiteral("K1ABC OH2XO KP20"),
                                       QStringLiteral("<SN9Q/QRP> OH6OKSA RR73"), QStringLiteral("<SN9Q/QRP> OH6OKSA"),
                                       QStringLiteral("CQ DX K1ABC FN42"), QStringLiteral("CQ NA OH2XO KP20"),
                                       QStringLiteral("CQ POTA K1ABC FN42"), QStringLiteral("CQ 123 OH2XO KP20")};
            for (const QString& m : messages) {
                const QByteArray audio = ft8.encode(m, 1500.0);
                const auto* f = reinterpret_cast<const float*>(audio.constData());
                const int n = int(audio.size() / sizeof(float));
                std::vector<float> s12(size_t((ft4 ? 6.5 : 14.0) * 12000), 0.0f);
                for (int i = 0; i + 1 < n && size_t(6000 + i / 2) < s12.size(); i += 2) {
                    s12[size_t(6000 + i / 2)] = f[i];
                }
                const auto decodes = ft8.decodeSamples(s12, 0);
                qInfo().noquote() << "ft8-selftest" << (ft4 ? "FT4" : "FT8") << m << "->"
                                  << (decodes.isEmpty() ? QStringLiteral("(nothing)") : decodes.first().text);
            }
        }
        {
            // The DXpedition and contest types (roadmap 51), packed here bit by
            // bit after WSJT-X's table (lib/77bit/77bit.txt) and read back by
            // the decoder: each line must show its expected text.
            const auto put = [](QByteArray& p, int start, int count, quint64 value) {
                for (int i = 0; i < count; ++i) {
                    const int bit = start + i;
                    if ((value >> (count - 1 - i)) & 1u) {
                        p[bit / 8] = char(quint8(p[bit / 8]) | quint8(0x80u >> (bit % 8)));
                    }
                }
            };
            const auto c28 = [](const char* call) {
                return quint64(2063592u + 4194304u + quint32(pack_basecall(call, int(std::strlen(call)))));
            };
            const auto hash22 = [](const QString& call) {
                static const QString chars = QStringLiteral(" 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ/");
                quint64 n58 = 0;
                for (int i = 0; i < 11; ++i) {
                    n58 = 38 * n58 + quint64(i < call.size() ? chars.indexOf(call.at(i)) : 0);
                }
                return quint32((quint64(47055833459ull) * n58) >> 42) & 0x3FFFFFu;
            };
            const auto grid6 = [](const char* g) {
                return quint64(g[0] - 'A') * 18 * 10 * 10 * 24 * 24 + quint64(g[1] - 'A') * 10 * 10 * 24 * 24
                       + quint64(g[2] - '0') * 10 * 24 * 24 + quint64(g[3] - '0') * 24 * 24 + quint64(g[4] - 'A') * 24
                       + quint64(g[5] - 'A');
            };
            // The Fox and the EU VHF calls go into the hash table as a
            // station's own messages would put them there.
            Ft8Engine ft8;
            ft8.encode(QStringLiteral("CQ KH1/KH7Z"), 1500.0);
            ft8.encode(QStringLiteral("<PA3XYZ> G4ABC/P"), 1500.0);
            struct Case {
                QString expected;
                QByteArray payload;
            };
            QVector<Case> cases;
            const auto add = [&cases](const QString& expected, const std::function<void(QByteArray&)>& fill) {
                QByteArray p(10, '\0');
                fill(p);
                cases.append({expected, p});
            };
            // 0.1 DXpedition: c28 c28 h10 r5, the report 2 * r5 - 30.
            add(QStringLiteral("K1ABC RR73; W9XYZ <KH1/KH7Z> -12"), [&](QByteArray& p) {
                put(p, 0, 28, c28("K1ABC"));
                put(p, 28, 28, c28("W9XYZ"));
                put(p, 56, 10, hash22(QStringLiteral("KH1/KH7Z")) >> 12);
                put(p, 66, 5, 9);
                put(p, 71, 3, 1);
            });
            add(QStringLiteral("OH2XO RR73; G4AAA <...> +04"), [&](QByteArray& p) {
                put(p, 0, 28, c28("OH2XO"));
                put(p, 28, 28, c28("G4AAA"));
                put(p, 56, 10, hash22(QStringLiteral("ZZ9ZZZ")) >> 12);
                put(p, 66, 5, 17);
                put(p, 71, 3, 1);
            });
            // 0.3 / 0.4 ARRL Field Day: c28 c28 R1 n4 k3 S7 (section 11 EMA).
            add(QStringLiteral("WA9XYZ KA1ABC R 16A EMA"), [&](QByteArray& p) {
                put(p, 0, 28, c28("WA9XYZ"));
                put(p, 28, 28, c28("KA1ABC"));
                put(p, 56, 1, 1);
                put(p, 57, 4, 15);
                put(p, 61, 3, 0);
                put(p, 64, 7, 11);
                put(p, 71, 3, 3);
            });
            add(QStringLiteral("WA9XYZ KA1ABC 6C NB"), [&](QByteArray& p) {
                put(p, 0, 28, c28("WA9XYZ"));
                put(p, 28, 28, c28("KA1ABC"));
                put(p, 57, 4, 5);
                put(p, 61, 3, 2);
                put(p, 64, 7, 86);
                put(p, 71, 3, 3);
            });
            add(QStringLiteral("K1ABC W9XYZ 32F DX"), [&](QByteArray& p) {
                put(p, 0, 28, c28("K1ABC"));
                put(p, 28, 28, c28("W9XYZ"));
                put(p, 57, 4, 15);
                put(p, 61, 3, 5);
                put(p, 64, 7, 84);
                put(p, 71, 3, 4);
            });
            // 3 ARRL RTTY Roundup: t1 c28 c28 R1 r3 s13, i3 = 3.
            add(QStringLiteral("TU; W9XYZ K1ABC R 579 MA"), [&](QByteArray& p) {
                put(p, 0, 1, 1);
                put(p, 1, 28, c28("W9XYZ"));
                put(p, 29, 28, c28("K1ABC"));
                put(p, 57, 1, 1);
                put(p, 58, 3, 5);
                put(p, 61, 13, 8000 + 21);
                put(p, 74, 3, 3);
            });
            add(QStringLiteral("W9XYZ OH2XO 599 0123"), [&](QByteArray& p) {
                put(p, 1, 28, c28("W9XYZ"));
                put(p, 29, 28, c28("OH2XO"));
                put(p, 58, 3, 7);
                put(p, 61, 13, 123);
                put(p, 74, 3, 3);
            });
            add(QStringLiteral("K1ABC OH2XO 559 X05"), [&](QByteArray& p) {
                put(p, 1, 28, c28("K1ABC"));
                put(p, 29, 28, c28("OH2XO"));
                put(p, 58, 3, 3);
                put(p, 61, 13, 8000 + 72 + 5);
                put(p, 74, 3, 3);
            });
            // 5 EU VHF contest: h12 h22 R1 r3 s11 g25.
            add(QStringLiteral("<PA3XYZ> <G4ABC/P> R 590003 IO91NP"), [&](QByteArray& p) {
                put(p, 0, 12, hash22(QStringLiteral("PA3XYZ")) >> 10);
                put(p, 12, 22, hash22(QStringLiteral("G4ABC/P")));
                put(p, 34, 1, 1);
                put(p, 35, 3, 7);
                put(p, 38, 11, 3);
                put(p, 49, 25, grid6("IO91NP"));
                put(p, 74, 3, 5);
            });
            // Undefined: 0.2, a Field Day section out of range, a Roundup
            // exchange of 0.
            add(QString(), [&](QByteArray& p) { put(p, 71, 3, 2); });
            add(QString(), [&](QByteArray& p) {
                put(p, 0, 28, c28("WA9XYZ"));
                put(p, 28, 28, c28("KA1ABC"));
                put(p, 64, 7, 87);
                put(p, 71, 3, 3);
            });
            add(QString(), [&](QByteArray& p) {
                put(p, 1, 28, c28("W9XYZ"));
                put(p, 29, 28, c28("OH2XO"));
                put(p, 74, 3, 3);
            });
            int failed = 0;
            for (const Case& c : std::as_const(cases)) {
                const QString got = Ft8Engine::decodePayload(c.payload);
                const bool ok = got == c.expected;
                failed += ok ? 0 : 1;
                qInfo().noquote() << "ft8-selftest type" << (ok ? "ok  " : "FAIL") << (c.expected.isEmpty() ? QStringLiteral("(none)") : c.expected)
                                  << "->" << (got.isEmpty() ? QStringLiteral("(none)") : got);
            }
            qInfo() << "ft8-selftest types:" << cases.size() - failed << "of" << cases.size() << "ok";
        }
        {
            // More hashed calls than the table holds (it once hung when full),
            // then one of the newest still resolves.
            Ft8Engine ft8;
            QElapsedTimer timer;
            timer.start();
            for (int i = 0; i < 3000; ++i) {
                const QString call = QStringLiteral("OH%1%2").arg(i % 10).arg(QString::number(10000 + i, 36).toUpper());
                ft8.encode(QStringLiteral("<%1> OH6OKSA").arg(call), 1500.0);
            }
            const QByteArray audio = ft8.encode(QStringLiteral("K1ABC <OH2%1> -05").arg(QString::number(12999, 36).toUpper()), 1500.0);
            const auto* f = reinterpret_cast<const float*>(audio.constData());
            std::vector<float> s12(size_t(14.0 * 12000), 0.0f);
            for (int i = 0; i + 1 < int(audio.size() / sizeof(float)) && size_t(6000 + i / 2) < s12.size(); i += 2) {
                s12[size_t(6000 + i / 2)] = f[i];
            }
            const auto decodes = ft8.decodeSamples(s12, 0);
            qInfo().noquote() << "ft8-selftest hash table: 3000 calls in" << timer.elapsed() << "ms, then"
                              << (decodes.isEmpty() ? QStringLiteral("(nothing)") : decodes.first().text);
        }
        return 0;
    }
    if (parser.isSet(ft8TestOption) && parser.value(ft8TestOption).contains(QStringLiteral("cqtarget"))) {
        // A directed CQ without RF: the choices FT8 takes and refuses, and
        // the CQ sent with the radio's callsign (a nonstandard one: plain).
        engine.setDigiDryRun(true);
        QTimer::singleShot(9000, &app, [&engine] {
            for (const QString& t : {QStringLiteral("dx"), QStringLiteral("POTA"), QStringLiteral("123"),
                                     QStringLiteral("ABCDE"), QStringLiteral("12"), QStringLiteral("D1"), QStringLiteral("")}) {
                qInfo().noquote() << "cqtarget-test: add" << t << "->" << engine.addDigiCqTarget(t)
                                  << "target" << engine.digiCqTarget();
            }
            engine.setDigiCqTarget(QStringLiteral("DX"));
            engine.setDigiRunning(true);
            engine.digiCallCq();
            qInfo().noquote() << "cqtarget-test: call" << engine.digi().value(QStringLiteral("myCall")).toString()
                              << "directable" << engine.digiCqDirectable() << "target" << engine.digiCqTarget()
                              << "sends" << engine.digi().value(QStringLiteral("txMsg")).toString();
            engine.digiHalt();
            engine.removeDigiCqTarget(QStringLiteral("POTA"));
            engine.removeDigiCqTarget(QStringLiteral("123"));
            engine.setDigiCqTarget(QString());
            qInfo().noquote() << "cqtarget-test: left" << engine.digiCqTargets().join(QLatin1Char(','))
                              << "target" << engine.digiCqTarget();
            QCoreApplication::quit();
        });
    } else if (parser.isSet(ft8TestOption) && parser.value(ft8TestOption).split(QLatin1Char(',')).contains(QStringLiteral("swap"))) {
        // Roadmap 146 without RF: (1) the join by numbers: two messages
        // spliced 1.4 s into the clip, the largest sample step at the join
        // against the largest inside a message; (2) dry transmissions: a CQ,
        // a reply fed in 1.4 s into our own slot swaps the message on air,
        // and the next reply fed in 12 s into it (past 75 %) waits for the
        // next slot of ours.
        {
            Ft8Engine ft8;
            QString error;
            const QByteArray a = ft8.encode(QStringLiteral("CQ OH6OKSA KP32"), 1500.0, &error);
            const QByteArray b = ft8.encode(QStringLiteral("QQ0TST OH6OKSA -10"), 1500.0, &error);
            const auto maxStep = [](const QByteArray& clip, qint64 from, qint64 to) {
                const auto* f = reinterpret_cast<const float*>(clip.constData());
                const qint64 n = clip.size() / qint64(sizeof(float));
                float worst = 0.0f;
                for (qint64 i = std::max<qint64>(1, from); i < std::min(n, to); ++i) {
                    worst = std::max(worst, std::abs(f[i] - f[i - 1]));
                }
                return worst;
            };
            // The join at 40 places across one symbol from 1.4 s on: the
            // largest step a sample makes there, with the fade and without
            // (a hard cut jumps by up to twice the amplitude where the two
            // tones' phases differ).
            const int crossfade = int(std::lround(0.16 * Ft8Engine::kTxSampleRate / 8.0));
            float worstFade = 0.0f;
            float worstHard = 0.0f;
            bool tailSame = true;
            for (int k = 0; k < 40; ++k) {
                const qint64 pos = qint64(1.4 * Ft8Engine::kTxSampleRate) + k * qint64(0.16 * Ft8Engine::kTxSampleRate) / 40;
                const QByteArray joined = AetherSDR::AudioEngine::spliceTxDigital(a, b, pos, crossfade);
                const QByteArray hard = AetherSDR::AudioEngine::spliceTxDigital(a, b, pos, 0);
                worstFade = std::max(worstFade, maxStep(joined, pos - 10, pos + crossfade + 10));
                worstHard = std::max(worstHard, maxStep(hard, pos - 10, pos + 10));
                tailSame = tailSame && joined.mid(int(pos + crossfade) * 4) == b.mid(int(pos + crossfade) * 4);
            }
            qInfo().noquote() << QStringLiteral("swap-test: join at 40 places: clips %1 / %2 frames, largest step inside a message %3, "
                                                "at the join with the fade %4, without it %5; after the fade the new clip's own %6")
                                     .arg(a.size() / 4).arg(b.size() / 4)
                                     .arg(maxStep(a, 0, a.size() / 4), 0, 'f', 4)
                                     .arg(worstFade, 0, 'f', 4)
                                     .arg(worstHard, 0, 'f', 4)
                                     .arg(tailSame ? QStringLiteral("yes") : QStringLiteral("NO"));
        }
        engine.setDigiDryRun(true);
        auto* poll = new QTimer(&app);
        auto stage = std::make_shared<int>(0);
        QTimer::singleShot(9000, &app, [&engine, poll, stage] {
            engine.setDigiProtocol(QStringLiteral("FT8"));
            engine.setDigiRunning(true);
            engine.digiCallCq();
            qInfo().noquote() << "swap-test: CQ ->" << engine.digi().value(QStringLiteral("txMsg")).toString() << engine.lastError();
            poll->start(50);
        });
        QObject::connect(poll, &QTimer::timeout, &app, [&engine, poll, stage] {
            const QVariantMap d = engine.digi();
            const qint64 slotLen = 15000;
            const qint64 into = Ft8Engine::nowMs() % slotLen;
            const bool tx = d.value(QStringLiteral("transmitting")).toBool();
            const QString my = d.value(QStringLiteral("myCall")).toString();
            const auto feed = [&engine](const QString& text) {
                engine.digiInjectDecodes({QVariantMap{{QStringLiteral("utc"), QStringLiteral("000000")},
                                                      {QStringLiteral("snr"), -12}, {QStringLiteral("dt"), QStringLiteral("0.2")},
                                                      {QStringLiteral("freq"), 1500}, {QStringLiteral("text"), text},
                                                      {QStringLiteral("hl"), QString()}}});
            };
            const auto show = [&engine](const QString& what) {
                const QVariantMap q = engine.digi();
                qInfo().noquote() << "swap-test:" << what << "->" << q.value(QStringLiteral("state")).toString() << "|"
                                  << q.value(QStringLiteral("status")).toString() << "| next" << q.value(QStringLiteral("txMsg")).toString()
                                  << "| transmitting" << q.value(QStringLiteral("transmitting")).toBool();
            };
            if (*stage == 0 && tx && into >= 1400 && into < 1800) {
                *stage = 1;
                feed(QStringLiteral("%1 QQ0TST KP20").arg(my));
                show(QStringLiteral("a reply 1.4 s into our CQ slot"));
            } else if (*stage == 1 && !tx && into > 2000 && into < 3000) {
                *stage = 2;
                show(QStringLiteral("after the slot"));
            } else if (*stage == 2 && tx && into >= 12000 && into < 12400) {
                *stage = 3;
                feed(QStringLiteral("%1 QQ0TST R-08").arg(my));
                show(QStringLiteral("an R-report 12 s into our report slot"));
            } else if (*stage == 3 && tx && into >= 1400 && into < 1800) {
                *stage = 4;
                show(QStringLiteral("the next slot of ours"));
                engine.digiHalt();
                poll->stop();
                QTimer::singleShot(3000, qApp, [] { QCoreApplication::quit(); });
            }
        });
    } else if (parser.isSet(ft8TestOption) && parser.value(ft8TestOption).contains(QStringLiteral("hound"))
               && !parser.value(ft8TestOption).contains(QStringLiteral("live"))) {
        // Hound (roadmap 10 a) without RF: dry transmissions, a Fox's CQ,
        // report and RR73 fed in by hand. hound: the Fox's DXpedition
        // messages; hound,std: its standard ones; hound,late: the report
        // after our calls have stopped (from its queue, within 3 min).
        const QString spec = parser.value(ft8TestOption);
        const bool std = spec.contains(QStringLiteral("std"));
        const bool late = spec.contains(QStringLiteral("late"));
        const QString protocolBefore = engine.digiProtocol();
        engine.setDigiDryRun(true);
        const auto feed = [&engine](const QString& text, int hz, int snr) {
            engine.digiInjectDecodes({QVariantMap{{QStringLiteral("utc"), QStringLiteral("000000")},
                                                  {QStringLiteral("snr"), snr}, {QStringLiteral("dt"), QStringLiteral("0.1")},
                                                  {QStringLiteral("freq"), hz}, {QStringLiteral("text"), text},
                                                  {QStringLiteral("hl"), QString()}}});
        };
        const auto show = [&engine](const QString& what) {
            const QVariantMap d = engine.digi();
            qInfo().noquote() << "hound-test:" << what << "->" << d.value(QStringLiteral("state")).toString() << "|"
                              << d.value(QStringLiteral("status")).toString() << "| next" << d.value(QStringLiteral("txMsg")).toString()
                              << "|" << d.value(QStringLiteral("parity")).toString() << engine.digiTxHz() << "Hz";
        };
        QTimer::singleShot(9000, &app, [&engine, feed, show] {
            engine.setDigiProtocol(QStringLiteral("FT8"));
            engine.setDigiRunning(true);
            // CQ refused while Hound is on; a Hound's row refused.
            engine.setDigiHound(true);
            show(QStringLiteral("Hound on"));
            engine.digiCallCq();
            qInfo().noquote() << "hound-test: CQ ->" << engine.lastError();
            feed(QStringLiteral("KH7Z K1ABC FN42"), 1500, -3);
            engine.digiAnswer(0);
            qInfo().noquote() << "hound-test: a Hound tapped ->" << engine.lastError();
            feed(QStringLiteral("CQ KH1/KH7Z"), 300, -7);
            engine.digiAnswer(0);
            show(QStringLiteral("Fox CQ tapped"));
        });
        const int reportAt = late ? 160000 : 45000;
        QTimer::singleShot(reportAt, &app, [feed, show, std] {
            feed(std ? QStringLiteral("OH6OKSA KH7Z -13") : QStringLiteral("K1ABC RR73; OH6OKSA <KH1/KH7Z> -13"), 360, -7);
            show(QStringLiteral("report fed"));
        });
        QTimer::singleShot(reportAt + 65000, &app, [feed, show, std] {
            feed(std ? QStringLiteral("OH6OKSA KH7Z RR73") : QStringLiteral("OH6OKSA RR73; W9XYZ <KH1/KH7Z> -11"), 360, -6);
            show(QStringLiteral("RR73 fed"));
        });
        // The Fox's RR73 again: no second QSO, nothing sent.
        QTimer::singleShot(reportAt + 80000, &app, [feed, show, std] {
            feed(std ? QStringLiteral("OH6OKSA KH7Z RR73") : QStringLiteral("OH6OKSA RR73; W9XYZ <KH1/KH7Z> -11"), 360, -6);
            show(QStringLiteral("RR73 again"));
        });
        QTimer::singleShot(reportAt + 90000, &app, [&app, &engine, show, protocolBefore] {
            show(QStringLiteral("end"));
            engine.setDigiHound(false);
            show(QStringLiteral("Hound off"));
            engine.digiHalt();
            engine.setDigiRunning(false);
            engine.setDigiProtocol(protocolBefore);
            QTimer::singleShot(500, &app, &QCoreApplication::quit);
        });
    } else if (parser.isSet(ft8TestOption) && parser.value(ft8TestOption).contains(QStringLiteral("multi"))) {
        // A DX working several at once (roadmap 59, Ben Morris KT4O's KH8A),
        // Hound off, without RF: its report and its RR73 come in its
        // messages to others. Another DX's RR73 to us must not end the QSO.
        const QString protocolBefore = engine.digiProtocol();
        engine.setDigiDryRun(true);
        const auto feed = [&engine](const QString& text, int hz, int snr) {
            engine.digiInjectDecodes({QVariantMap{{QStringLiteral("utc"), QStringLiteral("000000")},
                                                  {QStringLiteral("snr"), snr}, {QStringLiteral("dt"), QStringLiteral("0.1")},
                                                  {QStringLiteral("freq"), hz}, {QStringLiteral("text"), text},
                                                  {QStringLiteral("hl"), QString()}}});
        };
        const auto show = [&engine](const QString& what) {
            const QVariantMap d = engine.digi();
            qInfo().noquote() << "multi-test:" << what << "->" << d.value(QStringLiteral("state")).toString() << "|"
                              << d.value(QStringLiteral("status")).toString() << "| next" << d.value(QStringLiteral("txMsg")).toString();
        };
        QTimer::singleShot(9000, &app, [&engine, feed, show] {
            engine.setDigiProtocol(QStringLiteral("FT8"));
            engine.setDigiRunning(true);
            feed(QStringLiteral("CQ KH8A AH45"), 503, -8);
            engine.digiAnswer(0);
            show(QStringLiteral("CQ KH8A answered"));
        });
        QTimer::singleShot(30000, &app, [feed, show] {
            feed(QStringLiteral("RC3KK RR73; OH6OKSA <KH8A> -16"), 503, -11);
            show(QStringLiteral("report in another's RR73"));
        });
        QTimer::singleShot(45000, &app, [feed, show] {
            feed(QStringLiteral("OH6OKSA RR73; W9XYZ <KH1/KH7Z> -11"), 360, -6);
            show(QStringLiteral("another DX's RR73"));
        });
        QTimer::singleShot(60000, &app, [feed, show] {
            feed(QStringLiteral("OH6OKSA RR73; JK1TMP <KH8A> -16"), 503, -12);
            show(QStringLiteral("RR73 in its message to the next"));
        });
        QTimer::singleShot(70000, &app, [&app, &engine, show, protocolBefore] {
            show(QStringLiteral("end"));
            engine.digiHalt();
            engine.setDigiRunning(false);
            engine.setDigiProtocol(protocolBefore);
            QTimer::singleShot(500, &app, &QCoreApplication::quit);
        });
    } else if (parser.isSet(ft8TestOption) && parser.value(ft8TestOption).contains(QStringLiteral("keepcq"))) {
        // Keep CQ and the CQ slot without RF: dry transmissions, a station
        // answering our CQ fed in by hand, then CQ must start again.
        engine.setDigiDryRun(true);
        engine.setDigiAutoCq(true);
        engine.setDigiCqParity(QStringLiteral("odd"));
        QTimer::singleShot(9000, &app, [&engine] {
            engine.setDigiRunning(true);
            engine.digiCallCq();
            qInfo() << "keepcq-test: CQ called, slot" << engine.digi().value(QStringLiteral("parity")).toString();
        });
        const auto feed = [&engine](const QString& text) {
            engine.digiInjectDecodes({QVariantMap{{QStringLiteral("utc"), QStringLiteral("000000")},
                                                  {QStringLiteral("snr"), -7}, {QStringLiteral("dt"), QStringLiteral("0.1")},
                                                  {QStringLiteral("freq"), 1234}, {QStringLiteral("text"), text},
                                                  {QStringLiteral("hl"), QString()}}});
            qInfo().noquote() << "keepcq-test: fed" << text << "->" << engine.digi().value(QStringLiteral("status")).toString()
                              << "| next" << engine.digi().value(QStringLiteral("txMsg")).toString()
                              << "| rx" << engine.digi().value(QStringLiteral("rxHz")).toInt();
        };
        // nonstd: a nonstandard call answers (no reports between two of them).
        const bool nonstd = parser.value(ft8TestOption).contains(QStringLiteral("nonstd"));
        QTimer::singleShot(40000, &app, [feed, nonstd] {
            feed(nonstd ? QStringLiteral("<OH6OKSA> SN9Q/QRP") : QStringLiteral("OH6OKSA K1ABC FN42"));
        });
        if (!nonstd) {
            QTimer::singleShot(70000, &app, [feed] { feed(QStringLiteral("OH6OKSA K1ABC R-10")); });
        }
        // signoff: after the QSO, the station's 73 must not start a new one,
        // and its report again gets RR73 again without a second log entry.
        const bool signoff = parser.value(ft8TestOption).contains(QStringLiteral("signoff"));
        if (signoff) {
            QTimer::singleShot(105000, &app, [feed] { feed(QStringLiteral("OH6OKSA K1ABC 73")); });
            QTimer::singleShot(135000, &app, [feed] { feed(QStringLiteral("OH6OKSA K1ABC R-10")); });
        }
        QTimer::singleShot(signoff ? 170000 : 110000, &app, [&app, &engine] {
            const QVariantMap d = engine.digi();
            qInfo().noquote() << "keepcq-test: end state" << d.value(QStringLiteral("state")).toString() << "|"
                              << d.value(QStringLiteral("status")).toString() << "| next" << d.value(QStringLiteral("txMsg")).toString();
            engine.digiHalt();
            engine.setDigiAutoCq(false);
            engine.setDigiCqParity(QStringLiteral("auto"));
            engine.setDigiRunning(false);
            QTimer::singleShot(500, &app, &QCoreApplication::quit);
        });
    } else if (parser.isSet(ft8TestOption)) {
        const QStringList spec = parser.value(ft8TestOption).split(QLatin1Char(','));
        const int seconds = std::clamp(spec.value(0).toInt(), 20, 1800);
        const bool answer = spec.contains(QStringLiteral("answer"));
        const bool qso = spec.contains(QStringLiteral("qso"));
        const bool cq = qso || spec.contains(QStringLiteral("cq"));
        const bool ft4 = spec.contains(QStringLiteral("ft4"));
        if (spec.contains(QStringLiteral("free"))) {  // the free TX finder on real decodes
            QTimer::singleShot(52000, &app, [&engine] {
                const int before = engine.digiTxHz();
                engine.digiFindFreeTx();
                qInfo().noquote() << "free-test:" << before << "->" << engine.digiTxHz() << "|"
                                  << engine.digi().value(QStringLiteral("status")).toString();
            });
        }
        auto saved = std::make_shared<std::tuple<double, QString, int, QString>>();
        // FT8's tuning makes the active slice the TX slice: the one that was
        // TX gets it back at the end.
        auto savedTx = std::make_shared<int>(-1);
        // The radio keeps the power per band: the test band's 10 W stays
        // there unless each band's own is put back at the end.
        auto savedBandPower = std::make_shared<QHash<int, int>>();
        // Slices a cut-short run left behind: with clean, all but the first
        // go (only then: they can be another client's or the user's own).
        QTimer::singleShot(6000, &app, [&engine, spec] {
            if (!spec.contains(QStringLiteral("clean"))) {
                return;
            }
            int first = 1 << 30;
            for (const QVariant& v : engine.slices()) {
                first = std::min(first, v.toMap().value(QStringLiteral("id")).toInt());
            }
            for (const QVariant& v : engine.slices()) {
                const int id = v.toMap().value(QStringLiteral("id")).toInt();
                if (id != first) {
                    engine.removeSlice(id);
                    qInfo() << "ft8-test: removed leftover slice" << id;
                }
            }
            engine.selectSlice(first);
        });
        QTimer::singleShot(8000, &app, [&engine, saved, savedTx, savedBandPower, cq, ft4, spec] {
            *saved = {engine.frequencyMhz(), engine.mode(), engine.rfPower(), engine.digiProtocol()};
            for (const QVariant& v : engine.radioSetup().value(QStringLiteral("txBands")).toList()) {
                const QVariantMap b = v.toMap();
                savedBandPower->insert(b.value(QStringLiteral("id")).toInt(), b.value(QStringLiteral("rfPower")).toInt());
            }
            for (const QVariant& v : engine.slices()) {
                if (v.toMap().value(QStringLiteral("tx")).toBool()) {
                    *savedTx = v.toMap().value(QStringLiteral("id")).toInt();
                }
            }
            qInfo() << "ft8-test: saved" << std::get<0>(*saved) << std::get<1>(*saved) << std::get<2>(*saved) << "W";
            engine.setDigiProtocol(ft4 ? QStringLiteral("FT4") : QStringLiteral("FT8"));
            // mhz=18.100: a frequency of its own (a Fox's), else 40 or 20 m.
            double mhz = spec.contains(QStringLiteral("40")) ? (ft4 ? 7.0475 : 7.074) : (ft4 ? 14.080 : 14.074);
            for (const QString& s : spec) {
                if (s.startsWith(QLatin1String("mhz="))) {
                    mhz = s.mid(4).toDouble();
                }
            }
            engine.digiTune(mhz);
            engine.setDigiRunning(true);
            if (cq) {
                engine.setRfPower(10);
                engine.digiCallCq();
            }
            // autoanswer: Answer CQ on the air at 10 W (with dry the
            // transmissions are simulated: no PTT, no audio, nothing
            // logged); with presence, a 1-minute presence limit must switch
            // it off.
            if (spec.contains(QStringLiteral("dry"))) {
                engine.setDigiDryRun(true);
            }
            if (spec.contains(QStringLiteral("autoanswer"))) {
                if (spec.contains(QStringLiteral("presence"))) {
                    engine.setDigiPresenceMin(1);
                }
                // calls=N: Answer CQ's calls per station (roadmap 102),
                // put back at the end.
                for (const QString& s : spec) {
                    if (s.startsWith(QLatin1String("calls="))) {
                        engine.setDigiAnswerCalls(s.mid(6).toInt());
                    }
                }
                engine.setRfPower(10);
                engine.setDigiAutoAnswer(true);
                qInfo() << "autoanswer-test: on, presence limit" << engine.digiPresenceMin() << "min, calls"
                        << engine.digiAnswerCalls() << ", filter" << engine.digiFilter();
            }
        });
        // swapfeed (with cq): roadmap 146 on the air. A made-up station's
        // reply to our CQ is fed in 1.4 s into our first CQ transmission:
        // the message on the air turns into the report from there; after
        // that transmission the call is halted (one swapped transmission).
        if (spec.contains(QStringLiteral("swapfeed"))) {
            auto* poll = new QTimer(&app);
            auto stage = std::make_shared<int>(0);
            QObject::connect(poll, &QTimer::timeout, &app, [&engine, poll, stage] {
                const QVariantMap d = engine.digi();
                const qint64 into = Ft8Engine::nowMs() % 15000;
                const bool tx = d.value(QStringLiteral("transmitting")).toBool();
                if (*stage == 0 && tx && into >= 1400 && into < 1800
                    && d.value(QStringLiteral("txMsg")).toString().startsWith(QLatin1String("CQ"))) {
                    *stage = 1;
                    const QString my = d.value(QStringLiteral("myCall")).toString();
                    engine.digiInjectDecodes({QVariantMap{{QStringLiteral("utc"), QStringLiteral("000000")},
                                                          {QStringLiteral("snr"), -12}, {QStringLiteral("dt"), QStringLiteral("0.2")},
                                                          {QStringLiteral("freq"), 1500},
                                                          {QStringLiteral("text"), QStringLiteral("%1 QQ0TST KP20").arg(my)},
                                                          {QStringLiteral("hl"), QString()}}});
                    qInfo().noquote() << "swapfeed: reply fed" << into << "ms into our slot; next"
                                      << engine.digi().value(QStringLiteral("txMsg")).toString();
                } else if (*stage == 1 && !tx) {
                    *stage = 2;
                    engine.digiHalt();
                    poll->stop();
                    qInfo().noquote() << "swapfeed: the swapped transmission ended; halted";
                }
            });
            QTimer::singleShot(8500, &app, [poll] { poll->start(50); });
        }
        // hound,live,fox=D44PX: Hound on the air at 10 W. A decode from the
        // Fox below 1000 Hz (its CQ or a message it sent, not a Hound's call
        // to it) is answered as a tap on its row does, again after each four
        // calls, while the run lasts.
        QString fox;
        for (const QString& s : spec) {
            if (s.startsWith(QLatin1String("fox="))) {
                fox = s.mid(4).toUpper();
            }
        }
        if (spec.contains(QStringLiteral("hound")) && spec.contains(QStringLiteral("live")) && !fox.isEmpty()) {
            QTimer::singleShot(10000, &app, [&engine] {
                engine.setRfPower(10);
                engine.setDigiHound(true);
                qInfo().noquote() << "hound-live: Hound" << engine.digiHound() << "|" << engine.digi().value(QStringLiteral("status")).toString();
            });
            QObject::connect(&engine, &AetherSDR::mobile::MobileEngine::digiDecodesChanged, &app, [&engine, fox] {
                const QVariantMap d = engine.digi();
                if (!engine.digiHound() || d.value(QStringLiteral("state")).toString() != QLatin1String("idle")
                    || d.value(QStringLiteral("status")).toString().contains(QLatin1String("RR73"))) {
                    return;
                }
                const QVariantList rows = engine.digiDecodes();
                for (int i = 0; i < rows.size() && i < 20; ++i) {
                    const QVariantMap r = rows.at(i).toMap();
                    const QString text = r.value(QStringLiteral("text")).toString();
                    if (r.value(QStringLiteral("hl")).toString() == QLatin1String("tx") || r.value(QStringLiteral("freq")).toInt() >= 1000
                        || r.value(QStringLiteral("call")).toString() != fox) {
                        continue;
                    }
                    qInfo().noquote() << "hound-live: tapping" << text << "at" << r.value(QStringLiteral("freq")).toInt() << "Hz";
                    engine.digiAnswer(i);
                    qInfo().noquote() << "hound-live: ->" << engine.digi().value(QStringLiteral("status")).toString() << "|"
                                      << engine.lastError();
                    break;
                }
            });
        }
        if (spec.contains(QStringLiteral("hl"))) {
            // Each CQ caller once: its highlight and how the log and the
            // logbook read back stand with it (MobileEngine::workedAudit).
            auto seen = std::make_shared<QSet<QString>>();
            QObject::connect(&engine, &AetherSDR::mobile::MobileEngine::digiDecodesChanged, &app, [&engine, seen, ft4] {
                for (const QVariant& v : engine.digiDecodes()) {
                    const QVariantMap d = v.toMap();
                    const QStringList t = d.value(QStringLiteral("text")).toString().split(QLatin1Char(' '), Qt::SkipEmptyParts);
                    if (!d.value(QStringLiteral("cq")).toBool() || t.size() < 2) {
                        continue;
                    }
                    const QString call = t.size() >= 3 && t.at(1).size() <= 4 && t.size() >= 4 ? t.at(2) : t.at(1);
                    if (seen->contains(call)) {
                        continue;
                    }
                    seen->insert(call);
                    qInfo().noquote() << "hl-test:" << d.value(QStringLiteral("hl")).toString() << "|"
                                      << engine.workedAudit(call, QStringLiteral("20m"), ft4 ? QStringLiteral("FT4") : QStringLiteral("FT8"));
                }
            });
        }
        // tap=N: the answer N seconds after the decodes came, as a person
        // reading the list taps it (roadmap 145: in the slot of ours already
        // running, a late start).
        int tapDelayS = -1;
        for (const QString& s : spec) {
            if (s.startsWith(QLatin1String("tap="))) {
                tapDelayS = std::clamp(s.mid(4).toInt(), 0, 14);
            }
        }
        if (answer) {
            // Answer the strongest plain CQ, once the app is idle again.
            auto tapPending = std::make_shared<bool>(false);
            QObject::connect(&engine, &AetherSDR::mobile::MobileEngine::digiDecodesChanged, &app, [&engine, tapDelayS, tapPending] {
                if (engine.digi().value(QStringLiteral("state")).toString() != QLatin1String("idle") || *tapPending) {
                    return;
                }
                const QVariantList list = engine.digiDecodes();
                int best = -1;
                int bestSnr = -99;
                for (int i = 0; i < list.size() && i < 40; ++i) {
                    const QVariantMap d = list.at(i).toMap();
                    const QStringList t = d.value(QStringLiteral("text")).toString().split(QLatin1Char(' '));
                    if (!d.value(QStringLiteral("cq")).toBool() || t.size() != 3 || d.value(QStringLiteral("snr")).toInt() <= bestSnr
                        || d.value(QStringLiteral("utc")) != list.first().toMap().value(QStringLiteral("utc"))) {
                        continue;
                    }
                    best = i;
                    bestSnr = d.value(QStringLiteral("snr")).toInt();
                }
                if (best >= 0 && tapDelayS >= 0) {
                    const QString text = list.at(best).toMap().value(QStringLiteral("text")).toString();
                    *tapPending = true;
                    qInfo().noquote() << "ft8-test: tapping" << text << "in" << tapDelayS << "s";
                    QTimer::singleShot(tapDelayS * 1000, &engine, [&engine, text, tapPending] {
                        *tapPending = false;
                        const QVariantList now = engine.digiDecodes();
                        for (int i = 0; i < now.size(); ++i) {
                            if (now.at(i).toMap().value(QStringLiteral("text")).toString() == text) {
                                engine.setRfPower(10);
                                engine.armTransmit();  // as the operator's hold arms a transmit lock (SB)
                                engine.digiAnswer(i);
                                qInfo().noquote() << "ft8-test: tapped" << text << "row" << i << "->"
                                                  << engine.digi().value(QStringLiteral("state")).toString()
                                                  << engine.digi().value(QStringLiteral("status")).toString();
                                return;
                            }
                        }
                        qInfo().noquote() << "ft8-test: tap found no row" << text << "of" << now.size();
                    });
                } else if (best >= 0) {
                    qInfo().noquote() << "ft8-test: answering" << list.at(best).toMap().value(QStringLiteral("text")).toString();
                    engine.setRfPower(10);
                    engine.digiAnswer(best);
                }
            });
        }
        // answer=KH8A,w=50: that station's CQ answered in the normal mode as
        // a tap on its row does (a DXpedition on MSHV's multi-answer), again
        // once the app is idle, until the QSO is logged; at w watts (10 if
        // not given). Each slot logs the app's state and next message.
        QString dx;
        int watts = 10;
        for (const QString& s : spec) {
            if (s.startsWith(QLatin1String("answer="))) {
                dx = s.mid(7).toUpper();
            } else if (s.startsWith(QLatin1String("w="))) {
                watts = std::clamp(s.mid(2).toInt(), 1, 100);
            }
        }
        if (!dx.isEmpty()) {
            QObject::connect(&engine, &AetherSDR::mobile::MobileEngine::digiDecodesChanged, &app, [&engine, dx, watts] {
                const QVariantMap d = engine.digi();
                const QString status = d.value(QStringLiteral("status")).toString();
                qInfo().noquote() << "dx-test:" << d.value(QStringLiteral("state")).toString() << "|" << status << "| next"
                                  << d.value(QStringLiteral("txMsg")).toString();
                if (d.value(QStringLiteral("state")).toString() != QLatin1String("idle") || status.contains(QLatin1String("logged"))) {
                    return;
                }
                const QVariantList rows = engine.digiDecodes();
                for (int i = 0; i < rows.size() && i < 40; ++i) {
                    const QVariantMap r = rows.at(i).toMap();
                    if (r.value(QStringLiteral("cq")).toBool() && r.value(QStringLiteral("call")).toString() == dx
                        && r.value(QStringLiteral("utc")) == rows.first().toMap().value(QStringLiteral("utc"))) {
                        qInfo().noquote() << "dx-test: answering" << r.value(QStringLiteral("text")).toString() << "at" << watts << "W";
                        engine.setRfPower(watts);
                        engine.digiAnswer(i);
                        break;
                    }
                }
            });
        }
        if (spec.contains(QStringLiteral("slices"))) {
            // A second slice: FT8 must stay on its slice while the active
            // one changes, and come back intact when the slice goes.
            auto firstId = std::make_shared<int>(-1);
            auto activeId = [&engine] {
                for (const QVariant& v : engine.slices()) {
                    const QVariantMap m = v.toMap();
                    if (m.value(QStringLiteral("active")).toBool()) {
                        return m.value(QStringLiteral("id")).toInt();
                    }
                }
                return -1;
            };
            QTimer::singleShot(40000, &app, [&engine, firstId, activeId] {
                *firstId = activeId();
                qInfo() << "slices-test: digi on" << engine.digi().value(QStringLiteral("sliceLetter")) << "active" << *firstId << "adding a slice";
                engine.addSlice();
            });
            for (int i = 0; i < 6; ++i) {
                QTimer::singleShot(48000 + i * 3000, &app, [&engine, firstId, activeId, i] {
                    const QVariantList list = engine.slices();
                    int other = -1;
                    for (const QVariant& v : list) {
                        const int id = v.toMap().value(QStringLiteral("id")).toInt();
                        if (id != *firstId) {
                            other = id;
                        }
                    }
                    engine.selectSlice(i % 2 == 0 ? *firstId : other);
                    qInfo() << "slices-test: active" << activeId() << "of" << list.size() << "digi on"
                            << engine.digi().value(QStringLiteral("sliceLetter")) << engine.digi().value(QStringLiteral("sliceMhz"));
                });
            }
            QTimer::singleShot(105000, &app, [&engine, firstId] {
                for (const QVariant& v : engine.slices()) {
                    const int id = v.toMap().value(QStringLiteral("id")).toInt();
                    if (id != *firstId) {
                        engine.removeSlice(id);
                        qInfo() << "slices-test: removed slice" << id;
                    }
                }
                engine.selectSlice(*firstId);
            });
        }
        if (spec.contains(QStringLiteral("multi"))) {
            // Slice B in DIGU 1.5 kHz up: both slices decode, rows marked
            // A / B; then a CQ heard on B is answered: TX, the active slice
            // and the display move to B and one call goes out (then halt).
            auto ids = std::make_shared<std::pair<int, int>>(-1, -1);
            const auto activeId = [&engine] {
                for (const QVariant& v : engine.slices()) {
                    if (v.toMap().value(QStringLiteral("active")).toBool()) {
                        return v.toMap().value(QStringLiteral("id")).toInt();
                    }
                }
                return -1;
            };
            QTimer::singleShot(25000, &app, [&engine, ids, activeId] {
                ids->first = activeId();
                engine.addSlice();
            });
            QTimer::singleShot(30000, &app, [&engine, ids, activeId] {
                ids->second = activeId();
                engine.setMode(QStringLiteral("DIGU"));
                engine.setFrequencyMhz(engine.digi().value(QStringLiteral("sliceMhz")).toDouble() + 0.0015);
                engine.selectSlice(ids->first);
                qInfo() << "multi-test: A" << ids->first << "B" << ids->second;
            });
            QTimer::singleShot(80000, &app, [&engine, ids, activeId] {
                const QVariantList list = engine.digiDecodes();
                QMap<QString, int> perSlice;
                QMap<QString, int> perHl;
                int pick = -1;
                for (int i = 0; i < list.size(); ++i) {
                    const QVariantMap d = list.at(i).toMap();
                    perSlice[d.value(QStringLiteral("slice")).toString()]++;
                    perHl[d.value(QStringLiteral("hl")).toString()]++;
                    const QStringList t = d.value(QStringLiteral("text")).toString().split(QLatin1Char(' '));
                    if (pick < 0 && d.value(QStringLiteral("sliceId")).toInt() == ids->second && d.value(QStringLiteral("cq")).toBool()
                        && t.size() == 3) {
                        pick = i;
                    }
                }
                qInfo() << "multi-test: decodes per slice" << perSlice << "highlights" << perHl;
                if (pick >= 0) {
                    qInfo() << "multi-test: answering" << list.at(pick).toMap().value(QStringLiteral("text")).toString() << "from slice B";
                    engine.setRfPower(10);
                    engine.digiAnswer(pick);
                    QTimer::singleShot(1500, &engine, [&engine, activeId] {
                        qInfo() << "multi-test: after answer, TX slice" << engine.digi().value(QStringLiteral("sliceLetter"))
                                << "active" << activeId() << "pan centre" << engine.panCenterMhz() << engine.panBandwidthMhz();
                    });
                } else {
                    qInfo() << "multi-test: no plain CQ heard on B";
                }
            });
            QTimer::singleShot(125000, &app, [&engine, ids] {
                engine.digiHalt();
                engine.selectSlice(ids->first);
                engine.removeSlice(ids->second);
                qInfo() << "multi-test: halted, B removed";
            });
        }
        if (spec.contains(QStringLiteral("rebind"))) {
            // Slice B added and made TX; a tap in B's passband moves FT8 to
            // B; then a CQ must go out on B (the FT8 slice), not elsewhere.
            auto ids = std::make_shared<std::pair<int, int>>(-1, -1);
            const auto activeId = [&engine] {
                for (const QVariant& v : engine.slices()) {
                    if (v.toMap().value(QStringLiteral("active")).toBool()) {
                        return v.toMap().value(QStringLiteral("id")).toInt();
                    }
                }
                return -1;
            };
            QTimer::singleShot(30000, &app, [&engine, ids, activeId] {
                ids->first = activeId();
                engine.addSlice();
            });
            QTimer::singleShot(36000, &app, [&engine, ids, activeId] {
                ids->second = activeId();
                // TX to A, so the CQ later has to move it to B.
                engine.makeTxSlice(ids->first);
                qInfo() << "rebind-test: A" << ids->first << "B" << ids->second << "digi on"
                        << engine.digi().value(QStringLiteral("sliceLetter")) << "B at" << engine.frequencyMhz() << engine.mode();
            });
            QTimer::singleShot(40000, &app, [&qml, &engine] {
                for (QObject* root : qml.rootObjects()) {
                    auto* window = qobject_cast<QQuickWindow*>(root);
                    if (!window) {
                        continue;
                    }
                    // B's passband: 600 Hz above B's dial, on the display.
                    const double centre = engine.panCenterMhz();
                    const double span = engine.panBandwidthMhz();
                    const double mhz = engine.frequencyMhz() + 0.0006;
                    const double fx = 0.5 + (mhz - centre) / span;
                    const QPointF p(fx * window->width(), 0.62 * window->height());
                    QWindowSystemInterface::handleMouseEvent(window, p, window->mapToGlobal(p), Qt::LeftButton,
                                                             Qt::LeftButton, QEvent::MouseButtonPress);
                    QWindowSystemInterface::handleMouseEvent(window, p, window->mapToGlobal(p), Qt::NoButton,
                                                             Qt::LeftButton, QEvent::MouseButtonRelease);
                    QWindowSystemInterface::flushWindowSystemEvents();
                    qInfo() << "rebind-test: tapped at" << fx << "digi on" << engine.digi().value(QStringLiteral("sliceLetter"))
                            << "tx Hz" << engine.digiTxHz();
                }
            });
            QTimer::singleShot(46000, &app, [&engine] {
                engine.setRfPower(10);
                engine.digiCallCq();
            });
            QTimer::singleShot(46000 + 34000, &app, [&engine] {
                engine.digiHalt();
                qInfo() << "rebind-test: CQ done, digi on" << engine.digi().value(QStringLiteral("sliceLetter"))
                        << engine.digi().value(QStringLiteral("sliceMhz"));
            });
            QTimer::singleShot(84000, &app, [&engine, ids] {
                engine.selectSlice(ids->first);
                engine.removeSlice(ids->second);
            });
        }
        if (cq && !qso) {
            // Two CQs, then stop calling (one slot pair is 30 s in FT8, 15 s in FT4).
            QTimer::singleShot(8000 + (ft4 ? 33000 : 63000), &app, [&engine] { engine.digiHalt(); });
        }
        const int presenceWas = engine.digiPresenceMin();
        const int answerCallsWas = engine.digiAnswerCalls();
        QTimer::singleShot(8000 + seconds * 1000, &app, [&app, &engine, saved, savedTx, savedBandPower, presenceWas, answerCallsWas] {
            qInfo() << "ft8-test: Answer CQ" << engine.digiAutoAnswer() << "|" << engine.digi().value(QStringLiteral("status")).toString();
            engine.setDigiHound(false);
            engine.digiHalt();
            engine.setDigiPresenceMin(presenceWas);
            engine.setDigiAnswerCalls(answerCallsWas);
            engine.setDigiRunning(false);
            engine.setDigiProtocol(std::get<3>(*saved));
            engine.digiTune(std::get<0>(*saved));
            engine.setDigiRunning(false);
            engine.setMode(std::get<1>(*saved));
            engine.setRfPower(std::get<2>(*saved));
            if (*savedTx >= 0) {
                engine.makeTxSlice(*savedTx);
            }
            for (const QVariant& v : engine.radioSetup().value(QStringLiteral("txBands")).toList()) {
                const QVariantMap b = v.toMap();
                const int id = b.value(QStringLiteral("id")).toInt();
                if (savedBandPower->contains(id) && savedBandPower->value(id) != b.value(QStringLiteral("rfPower")).toInt()) {
                    engine.setRadioSetup(QStringLiteral("txBand"), QVariantMap{{QStringLiteral("id"), id},
                                                                               {QStringLiteral("field"), QStringLiteral("rfPower")},
                                                                               {QStringLiteral("value"), savedBandPower->value(id)}});
                    qInfo().noquote() << "ft8-test: band" << b.value(QStringLiteral("name")).toString() << "power"
                                      << b.value(QStringLiteral("rfPower")).toInt() << "->" << savedBandPower->value(id) << "W";
                }
            }
            qInfo() << "ft8-test: restored" << std::get<0>(*saved) << std::get<1>(*saved) << std::get<2>(*saved) << "W"
                    << "TX slice" << *savedTx;
            QTimer::singleShot(1500, &app, &QCoreApplication::quit);
        });
    }
    if (parser.isSet(radeTestOption)) {
        const QStringList spec = parser.value(radeTestOption).split(QLatin1Char(','));
        const int seconds = std::clamp(spec.value(0).toInt(), 10, 3600);
        const double mhz = spec.value(1, QStringLiteral("14.236")).toDouble();
        auto saved = std::make_shared<std::pair<double, QString>>();
        // RADE makes its slice the TX slice: the one that was TX gets it back.
        auto savedTx = std::make_shared<int>(-1);
        QTimer::singleShot(8000, &app, [&engine, saved, savedTx, mhz] {
            *saved = {engine.frequencyMhz(), engine.mode()};
            for (const QVariant& v : engine.slices()) {
                if (v.toMap().value(QStringLiteral("tx")).toBool()) {
                    *savedTx = v.toMap().value(QStringLiteral("id")).toInt();
                }
            }
            engine.digiTune(mhz);
            QTimer::singleShot(2000, &engine, [&engine] {
                engine.setRadeActive(true);
                qInfo() << "rade-test: on" << engine.radeStatus();
            });
        });
        QObject::connect(&engine, &AetherSDR::mobile::MobileEngine::radeChanged, &app, [&engine] {
            static QVariantMap last;
            const QVariantMap now = engine.radeStatus();
            if (now.value(QStringLiteral("synced")) != last.value(QStringLiteral("synced"))
                || now.value(QStringLiteral("callsign")) != last.value(QStringLiteral("callsign"))) {
                qInfo() << "rade-test:" << now;
            }
            last = now;
        });
        QTimer::singleShot(10000 + seconds * 1000, &app, [&app, &engine, saved, savedTx] {
            engine.setRadeActive(false);
            engine.digiTune(saved->first);
            engine.setMode(saved->second);
            if (*savedTx >= 0) {
                engine.makeTxSlice(*savedTx);
            }
            qInfo() << "rade-test: restored" << saved->first << saved->second << "TX slice" << *savedTx;
            QTimer::singleShot(3000, &app, &QCoreApplication::quit);
        });
    }
    if (parser.isSet(adifImportOption)) {
        QObject::connect(&engine, &AetherSDR::mobile::MobileEngine::adifImported, &app, [&app](const QVariantMap& r) {
            qInfo() << "adif-import:" << r;
            app.quit();
        });
        QTimer::singleShot(1000, &app, [&engine, file = parser.value(adifImportOption)] {
            engine.importAdif(QUrl::fromLocalFile(file));
        });
    }
    if (parser.isSet(previewTxOption)) {
        engine.setProperty("previewTx", true);
    }
    if (parser.isSet(pskReporterOption)) {
        if (parser.value(pskReporterOption) == QLatin1String("off")) {
            engine.setPskReporter(false);
        } else {
            engine.setMyGrid(parser.value(pskReporterOption));
            engine.setPskReporter(true);
        }
    }
    if (parser.isSet(onlineLogTestOption)) {
        const QStringList a = parser.value(onlineLogTestOption).split(QLatin1Char(','));
        QTimer::singleShot(2000, &app, [&engine, a] { engine.setOnlineLog(a.value(0), a.value(1), a.value(2)); });
        QTimer::singleShot(6000, &app, [&engine] {
            qInfo() << "online-log-test: logging TEST1 ->" << engine.logQso({{QStringLiteral("call"), QStringLiteral("TEST1")},
                                                                            {QStringLiteral("rstSent"), QStringLiteral("59")}});
        });
        QTimer::singleShot(12000, &app, [&engine] { qInfo() << "online-log-test: state" << engine.onlineLog(); });
    }
    if (parser.isSet(logger32TestOption)) {
        const QString target = parser.value(logger32TestOption);
        const QString before = engine.logger32().value(QStringLiteral("host")).toString();
        QTimer::singleShot(2000, &app, [&engine, target] { engine.setLogger32(target); });
        QTimer::singleShot(13000, &app, [&engine, before] { engine.setLogger32(before); });
        QTimer::singleShot(6000, &app, [&engine] {
            qInfo() << "logger32-test: logging TEST1 ->" << engine.logQso({{QStringLiteral("call"), QStringLiteral("TEST1")},
                                                                          {QStringLiteral("rstSent"), QStringLiteral("59")}});
        });
        QTimer::singleShot(12000, &app, [&engine] { qInfo() << "logger32-test: state" << engine.logger32(); });
    }
    if (parser.isSet(digiFilterOption)) {
        engine.setDigiFilter(parser.value(digiFilterOption));
    }
    if (parser.isSet(digiTxLevelOption)) {
        engine.setDigiTxLevelDb(parser.value(digiTxLevelOption).toInt());
    }
    for (const QString& tapSpec : parser.values(tapAtOption)) {  // each --tap-at in turn
        const QStringList t = tapSpec.split(QLatin1Char(','));
        QTimer::singleShot(t.value(2, QStringLiteral("20000")).toInt(), &app, [&qml, &engine, t] {
            for (QObject* root : qml.rootObjects()) {
                auto* window = qobject_cast<QQuickWindow*>(root);
                if (!window) {
                    continue;
                }
                const QPointF p(t.value(0).toDouble() * window->width(), t.value(1).toDouble() * window->height());
                const QPointF g = window->mapToGlobal(p);
                QMouseEvent press(QEvent::MouseButtonPress, p, g, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                QCoreApplication::sendEvent(window, &press);
                QMouseEvent release(QEvent::MouseButtonRelease, p, g, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                QCoreApplication::sendEvent(window, &release);
                qInfo() << "tap-at:" << p << "digiTxHz" << engine.digiTxHz() << "freq" << engine.frequencyMhz();
                QTimer::singleShot(500, &engine, [&engine] {
                    qInfo() << "tap-at: after, digiTxHz" << engine.digiTxHz() << "freq" << engine.frequencyMhz();
                });
            }
        });
    }
    if (parser.isSet(dragAtOption)) {
        const QStringList t = parser.value(dragAtOption).split(QLatin1Char(','));
        QTimer::singleShot(t.value(3, QStringLiteral("20000")).toInt(), &app, [&qml, &engine, t] {
            for (QObject* root : qml.rootObjects()) {
                auto* window = qobject_cast<QQuickWindow*>(root);
                if (!window) {
                    continue;
                }
                const double y = t.value(1).toDouble() * window->height();
                const double x1 = t.value(0).toDouble() * window->width();
                const double x2 = t.value(2).toDouble() * window->width();
                qInfo() << "drag-at: before, digiTxHz" << engine.digiTxHz() << "freq" << engine.frequencyMhz()
                        << "pan" << engine.panCenterMhz();
                // Through the window system queue, as a real mouse: the
                // handlers' drag tracking needs it.
                const auto send = [window](QPointF p, Qt::MouseButtons buttons, Qt::MouseButton button, QEvent::Type type) {
                    QWindowSystemInterface::handleMouseEvent(window, p, window->mapToGlobal(p), buttons, button, type);
                    QWindowSystemInterface::flushWindowSystemEvents();
                    QCoreApplication::processEvents();
                };
                send(QPointF(x1, y), Qt::LeftButton, Qt::LeftButton, QEvent::MouseButtonPress);
                for (int i = 1; i <= 30; ++i) {
                    QThread::msleep(10);
                    send(QPointF(x1 + (x2 - x1) * i / 30.0, y), Qt::LeftButton, Qt::NoButton, QEvent::MouseMove);
                }
                send(QPointF(x2, y), Qt::NoButton, Qt::LeftButton, QEvent::MouseButtonRelease);
                qInfo() << "drag-at: after, digiTxHz" << engine.digiTxHz() << "freq" << engine.frequencyMhz()
                        << "pan" << engine.panCenterMhz();
                // A pan move shows once the radio has answered.
                QTimer::singleShot(1500, &engine, [&engine] {
                    qInfo() << "drag-at: 1.5 s later, freq" << engine.frequencyMhz() << "pan" << engine.panCenterMhz();
                });
            }
        });
    }
    if (parser.isSet(tuneToOption)) {
        const QStringList spec = parser.value(tuneToOption).split(QLatin1Char(','));
        QTimer::singleShot(7000, &app, [&engine, spec] {
            engine.digiTune(spec.value(0).toDouble());
            engine.setMode(spec.value(1, QStringLiteral("USB")));
            qInfo() << "tune-to:" << spec;
        });
    }
    if (parser.isSet(wheelTestOption)) {
        QTimer::singleShot(9000, &app, [&qml] {
            const auto settle = [] {
                QEventLoop loop;
                QTimer::singleShot(60, &loop, &QEventLoop::quit);
                loop.exec();
            };
            for (QObject* root : qml.rootObjects()) {
                auto* window = qobject_cast<QQuickWindow*>(root);
                if (!window) {
                    continue;
                }
                for (QObject* scroll : findNamedObjects(root, QStringLiteral("controlsTabScroll"))
                                           + findNamedObjects(root, QStringLiteral("pinnedScroll"))) {
                    auto* item = qobject_cast<QQuickItem*>(scroll);
                    auto* flick = qvariant_cast<QQuickItem*>(scroll->property("contentItem"));
                    if (!item || !item->isVisible() || !flick) {
                        continue;
                    }
                    const qreal room = flick->property("contentHeight").toReal() - item->height();
                    int total = 0;
                    QMap<QString, int> blockers;
                    for (qreal top = 0; top < room && top < 2 * item->height(); top += item->height()) {
                        for (qreal y = 10; y < item->height() - 10; y += 30) {
                            for (qreal x = 10; x < item->width() - 10; x += 40) {
                                flick->setProperty("contentY", std::max(0.0, std::min(top, room - 50)));
                                const qreal before = flick->property("contentY").toReal();
                                const QPointF scene = item->mapToScene(QPointF(x, y));
                                const QPointF global = window->mapToGlobal(scene);
                                static WheelTrace trace;
                                if (total == 0) {
                                    qApp->installEventFilter(&trace);
                                    trace.on = true;
                                }
                                // As a trackpad sends it: begin, a few updates 16 ms apart, end.
                                static ulong stamp = 1000;
                                const QList<Qt::ScrollPhase> phases{Qt::ScrollBegin, Qt::ScrollUpdate, Qt::ScrollUpdate,
                                                                    Qt::ScrollUpdate, Qt::ScrollUpdate, Qt::ScrollEnd};
                                for (Qt::ScrollPhase phase : phases) {
                                    const QPoint pixels = phase == Qt::ScrollUpdate ? QPoint(0, -20) : QPoint();
                                    const QPoint angle = phase == Qt::ScrollUpdate ? QPoint(0, -60) : QPoint();
                                    QWheelEvent ev(scene, global, pixels, angle, Qt::NoButton, Qt::NoModifier, phase, false);
                                    ev.setTimestamp(stamp += 16);
                                    QCoreApplication::sendEvent(window, &ev);
                                    QEventLoop loop;
                                    QTimer::singleShot(16, &loop, &QEventLoop::quit);
                                    loop.exec();
                                }
                                trace.on = false;
                                settle();
                                QMetaObject::invokeMethod(flick, "cancelFlick");
                                if (total == 0) {
                                    qInfo().noquote() << "wheel-test: first point" << scene << "flick" << flick->metaObject()->className()
                                                      << "contentY" << before << "->" << flick->property("contentY").toReal()
                                                      << "interactive" << flick->property("interactive");
                                }
                                ++total;
                                if (flick->property("contentY").toReal() <= before) {
                                    QQuickItem* hit = window->contentItem();
                                    while (QQuickItem* child = hit->childAt(hit->mapFromScene(scene).x(),
                                                                            hit->mapFromScene(scene).y())) {
                                        hit = child;
                                    }
                                    QString chain;
                                    for (QQuickItem* i = hit; i && i != flick && chain.count(QLatin1Char('<')) < 4; i = i->parentItem()) {
                                        chain += QString::fromLatin1(i->metaObject()->className()).section(QLatin1Char('_'), 0, 0)
                                                 + QLatin1Char('<');
                                    }
                                    ++blockers[chain];
                                }
                            }
                        }
                    }
                    int blocked = 0;
                    for (int n : blockers) {
                        blocked += n;
                    }
                    qInfo().noquote() << "wheel-test:" << scroll->objectName() << total << "points," << blocked
                                      << "did not scroll";
                    for (auto it = blockers.cbegin(); it != blockers.cend(); ++it) {
                        qInfo().noquote() << "wheel-test:   " << it.value() << "x" << it.key();
                    }
                }
            }
        });
    }
    if (parser.isSet(controlsScrollOption)) {
        const QStringList scrollArgs = parser.value(controlsScrollOption).split(QLatin1Char(','));
        const qreal px = scrollArgs.value(0).toDouble();
        QTimer::singleShot(scrollArgs.value(1, QStringLiteral("7000")).toInt(), &app, [&qml, px] {
            for (QObject* root : qml.rootObjects()) {
                for (QObject* scroll : findNamedObjects(root, QStringLiteral("controlsTabScroll"))
                                           + findNamedObjects(root, QStringLiteral("pinnedScroll"))) {
                    auto* item = qobject_cast<QQuickItem*>(scroll);
                    auto* flick = qvariant_cast<QObject*>(scroll->property("contentItem"));
                    if (item && item->isVisible() && flick) {
                        const qreal room = flick->property("contentHeight").toReal() - item->height();
                        flick->setProperty("contentY", std::clamp(px, 0.0, std::max(0.0, room)));
                        qInfo().noquote() << "controls-scroll:" << scroll->objectName() << "height" << item->height()
                                          << "contentHeight" << flick->property("contentHeight").toReal()
                                          << "contentY" << flick->property("contentY").toReal();
                    }
                }
            }
        });
    }
    if (parser.value(controlsOption) == QLatin1String("drawer")) {
        const QString tab = parser.value(controlsTabOption);
        QTimer::singleShot(6000, &app, [&qml, tab] {
            for (QObject* root : qml.rootObjects()) {
                if (QObject* drawer = root->findChild<QObject*>(QStringLiteral("controlsDrawer"))) {
                    QMetaObject::invokeMethod(drawer, "open");
                }
                if (!tab.isEmpty()) {
                    for (QObject* tabs : root->findChildren<QObject*>(QStringLiteral("controlsTabs")))
                        tabs->setProperty("currentIndex", tab.toInt());
                }
            }
        });
    }

    // The tablet's side panel shows pinned sections, not tabs: pin only that
    // one for this run and put the user's choice back on exit.
    if (parser.value(controlsOption) != QLatin1String("drawer") && parser.isSet(controlsTabOption)) {
        static const QStringList names{QStringLiteral("DSP"), QStringLiteral("Audio"), QStringLiteral("TX"),
            QStringLiteral("ESSB"), QStringLiteral("CW"), QStringLiteral("View"), QStringLiteral("Profiles"),
            QStringLiteral("Memory"), QStringLiteral("Log"), QStringLiteral("Digi"), QStringLiteral("FreeDV")};
        QStringList pinned;
        for (const QString& index : parser.value(controlsTabOption).split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            if (const QString name = names.value(index.toInt()); !name.isEmpty()) {
                pinned << name;
            }
        }
        if (!pinned.isEmpty()) {
            const QStringList saved = engine.pinnedSections();
            engine.setPinnedSections(pinned);
            QObject::connect(&app, &QCoreApplication::aboutToQuit, &engine,
                             [&engine, saved] { engine.setPinnedSections(saved); });
        }
    }

    if (parser.isSet(shotPlanOption)) {
        // As --screenshot: against a real radio, change nothing on it.
        engine.setMicDefaultEnabled(false);
        engine.setRedactIdentity(true);
        QObject::connect(&engine, &AetherSDR::mobile::MobileEngine::connectionStateChanged, &engine,
                         [&engine] { engine.setMuted(true); });
        auto* plan = new AetherSDR::mobile::ShotPlan(qml, engine, parser.value(shotPlanOption),
                                                    parser.value(shotDirOption), &app);
        plan->start();
    }

    if (parser.isSet(screenshotOption)) {
        const QString path = parser.value(screenshotOption);
        // Screenshots run against a real radio: change nothing on it.
        engine.setMicDefaultEnabled(false);
        engine.setRedactIdentity(true);
        QObject::connect(&engine, &AetherSDR::mobile::MobileEngine::connectionStateChanged, &engine,
                         [&engine] { engine.setMuted(true); });
        // A RADE or FT8 test puts the slice (and the TX slice) back at its
        // end and then quits: the run waits for it rather than leaving the
        // radio as the test had it (RADE's slice stayed the TX slice).
        const bool testEndsRun = parser.isSet(radeTestOption) || parser.isSet(ft8TestOption);
        QTimer::singleShot(parser.value(screenshotDelayOption).toInt(), &app, [&qml, path, testEndsRun] {
            auto* window = qml.rootObjects().isEmpty()
                ? nullptr : qobject_cast<QQuickWindow*>(qml.rootObjects().constFirst());
            const bool saved = window && window->grabWindow().save(path);
            g_screenshotFailed = !saved;
            if (testEndsRun) {
                qInfo() << "screenshot:" << (saved ? "saved" : "failed") << "- the test ends the run";
                return;
            }
            QCoreApplication::exit(saved ? 0 : 2);
        });
    }

    const int rc = app.exec();
    // Else the watch would find this copy still here, and end.
    links.stop();
    AetherSDR::mobile::deskWatchBegin();
    return g_screenshotFailed ? 2 : rc;
}
