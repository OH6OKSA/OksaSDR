#include "ShotPlan.h"
#include "PencilMenus.h"

#include "MobileEngine.h"
#include "MobileWorkspace.h"
#include "SideKeys.h"

#include <QAccessible>
#include <QCoreApplication>
#include <QClipboard>
#include <QGuiApplication>
#include <QInputMethodEvent>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>
#include <QFont>
#include <QHash>
#include <QPair>
#include <QPointer>
#include <QRegularExpression>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickItemGrabResult>
#include <QQuickWindow>
#include <QPointingDevice>
#include <QScreen>
#include <QSet>
#include <QThreadPool>
#include <QStringList>
#include <QStyleHints>
#include <QThread>
#include <QTimer>
#include <qpa/qwindowsysteminterface.h>
#include <qpa/qwindowsysteminterface_p.h>

#include <algorithm>
#include <functional>
#include <memory>

namespace AetherSDR::mobile {

namespace {

// The accessibility events, announcements logged for a plan (a11y on).
QAccessible::UpdateHandler s_previousA11yHandler = nullptr;
void logA11yUpdate(QAccessibleEvent* event)
{
    if (event->type() == QAccessible::Announcement) {
        qInfo().noquote() << "shot-plan: a11y said" << static_cast<QAccessibleAnnouncementEvent*>(event)->message();
    }
    if (s_previousA11yHandler) {
        s_previousA11yHandler(event);
        return;
    }
    // With no handler before this one Qt gives each event to the platform's
    // screen reader bridge (VoiceOver, TalkBack), and an installed handler
    // takes that place: hand it on the same way, or on a device (a plan over
    // the developer link) the screen reader would hear nothing more.
    QAccessible::installUpdateHandler(nullptr);
    QAccessible::updateAccessibility(event);
    QAccessible::installUpdateHandler(logA11yUpdate);
}

// Every object under the window: the QObject children and the visual items
// with their QObject children (a popup's content is not a QObject child of its
// page, and a Repeater's delegates, such as the phone header's info panel
// pieces with their popups, are no QObject children of anything).
QList<QObject*> allObjects(QObject* root)
{
    QList<QObject*> found = root->findChildren<QObject*>();
    QSet<QObject*> seen(found.cbegin(), found.cend());
    auto add = [&](QObject* o) {
        if (!seen.contains(o)) {
            seen.insert(o);
            found << o;
        }
    };
    std::function<void(QQuickItem*)> walk = [&](QQuickItem* item) {
        add(item);
        for (QObject* child : item->children()) {
            add(child);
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

// A mouse event at a position in the window's own pixels. The window system
// takes native ones, which differ under QT_SCALE_FACTOR (a video's sharper
// frames): unscaled, every tap landed short of its control.
void nativeMouse(QWindow* w, const QPointF& p, const QPointF& g, Qt::MouseButtons state, Qt::MouseButton button,
                 QEvent::Type type)
{
    const qreal dpr = w->devicePixelRatio();
    QWindowSystemInterface::handleMouseEvent(w, p * dpr, g * dpr, state, button, type);
}

// A finger on a touch screen, as a phone's: Qt Quick delivers it as touch
// (a Slider's own touch handling, a Flickable's filter), not as the mouse.
const QPointingDevice* touchScreen()
{
    static const QPointingDevice* device = [] {
        auto* d = new QPointingDevice(QStringLiteral("shot-plan finger"), 4242, QInputDevice::DeviceType::TouchScreen,
                                      QPointingDevice::PointerType::Finger,
                                      QInputDevice::Capability::Position | QInputDevice::Capability::Area, 1, 0);
        QWindowSystemInterface::registerInputDevice(d);
        return d;
    }();
    return device;
}

void nativeTouch(QWindow* w, const QPointF& p, QEventPoint::State state)
{
    const qreal dpr = w->devicePixelRatio();
    QWindowSystemInterface::TouchPoint point;
    point.id = 1;
    point.state = state;
    point.pressure = state == QEventPoint::State::Released ? 0.0 : 1.0;
    const QPointF g = w->mapToGlobal(p) * dpr;
    point.area = QRectF(g - QPointF(2, 2), QSizeF(4, 4));
    if (const QScreen* screen = w->screen()) {
        const QRectF s = QRectF(screen->geometry().topLeft() * dpr, screen->geometry().size() * dpr);
        point.normalPosition = QPointF((g.x() - s.x()) / s.width(), (g.y() - s.y()) / s.height());
    }
    QWindowSystemInterface::handleTouchEvent(w, touchScreen(), {point});
    QWindowSystemInterface::flushWindowSystemEvents();
}

// On screen: visible, not under an item at opacity 0 (the tablet page's
// probes are shown so, to be measured, never seen), and its middle inside
// every clipping item above it (a list row scrolled out of a panel is not
// seen: tapping where it maps hit the spectrum and tuned the radio).
bool seen(const QQuickItem* item)
{
    if (!item->isVisible()) {
        return false;
    }
    const QPointF middle = item->mapToScene(QPointF(item->width() / 2.0, item->height() / 2.0));
    for (const QQuickItem* i = item; i; i = i->parentItem()) {
        if (i->opacity() <= 0) {
            return false;
        }
        if (i != item && i->clip() && !i->mapRectToScene(QRectF(0, 0, i->width(), i->height())).contains(middle)) {
            return false;
        }
    }
    return true;
}

// Objects named so anywhere under the window.
QList<QObject*> findNamed(QObject* root, const QString& name)
{
    QList<QObject*> found;
    for (QObject* o : allObjects(root)) {
        if (o->objectName() == name) {
            found << o;
        }
    }
    return found;
}

// The tablet panel's sections, by the drawer's tab order.
const QStringList kSections{QStringLiteral("DSP"),      QStringLiteral("Audio"),  QStringLiteral("TX"),
                            QStringLiteral("ESSB"),     QStringLiteral("CW"),     QStringLiteral("View"),
                            QStringLiteral("Spots"),    QStringLiteral("Profiles"), QStringLiteral("Memory"),
                            QStringLiteral("Log"),      QStringLiteral("Digi"),   QStringLiteral("FreeDV"),
                            QStringLiteral("RTTY"),     QStringLiteral("Amp")};

// A section by its number in the drawer's order or by its name (drawer Spots,
// pin View,Spots), so plans keep working when a tab is added (roadmap 134).
int sectionIndex(const QString& arg)
{
    bool ok = false;
    const int n = arg.toInt(&ok);
    if (ok) {
        return n;
    }
    return static_cast<int>(kSections.indexOf(arg));
}

} // namespace

ShotPlan::ShotPlan(QQmlApplicationEngine& qml, MobileEngine& engine, const QString& planFile, const QString& outDir,
                   QObject* parent)
    : QObject(parent)
    , m_qml(qml)
    , m_engine(engine)
    , m_outDir(outDir)
{
    QFile file(planFile);
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        for (const QString& raw : QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'))) {
            const QString line = raw.trimmed();
            if (!line.isEmpty() && !line.startsWith(QLatin1Char('#'))) {
                m_lines << line;
            }
        }
    } else {
        qWarning() << "shot-plan: cannot read" << planFile;
        m_failed = true;
    }
    QDir().mkpath(m_outDir);
}

ShotPlan::ShotPlan(QQmlApplicationEngine& qml, MobileEngine& engine, const QStringList& lines,
                   const QStringList& allowed, QObject* parent)
    : QObject(parent)
    , m_qml(qml)
    , m_engine(engine)
    , m_quitAtEnd(false)
    , m_allowed(allowed)
{
    for (const QString& raw : lines) {
        const QString line = raw.trimmed();
        if (!line.isEmpty() && !line.startsWith(QLatin1Char('#'))) {
            m_lines << line;
        }
    }
}

void ShotPlan::start()
{
    QTimer::singleShot(0, this, &ShotPlan::step);
}

void ShotPlan::step()
{
    if (m_next >= m_lines.size()) {
        if (m_pinned) {
            m_engine.setPinnedSections(m_savedPinned);
        }
        qInfo() << "shot-plan: done" << (m_failed ? "(with failures)" : "");
        QThreadPool::globalInstance()->waitForDone(); // record's last frames
        if (m_quitAtEnd) {
            QCoreApplication::exit(m_failed ? 2 : 0);
        } else {
            emit finished(m_failed);
        }
        return;
    }
    const QString line = m_lines.at(m_next++);
    QStringList words = line.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    QString command = words.takeFirst();
    if ((command == QLatin1String("?") || command == QLatin1String("!")) && !words.isEmpty()) {
        if ((command == QLatin1String("?")) != m_condition) {
            qInfo().noquote() << "shot-plan: skipped" << line;
            QTimer::singleShot(0, this, &ShotPlan::step);
            return;
        }
        command = words.takeFirst();
    }
    if (m_recordClock.isValid()) {
        qInfo().noquote() << QStringLiteral("shot-plan: at %1 %2").arg(m_recordClock.elapsed()).arg(line);
    }
    int delayMs = m_settleMs;
    if (!m_allowed.isEmpty() && !m_allowed.contains(command)) {
        qWarning().noquote() << "shot-plan: not allowed here:" << line;
        m_failed = true;
    } else {
        run(command, words, &delayMs);
    }
    QTimer::singleShot(delayMs, this, &ShotPlan::step);
}

void ShotPlan::writeAudio(const QByteArray& pcm, int rate)
{
    if (!m_audioFile || !m_audioFile->isOpen() || !m_recordClock.isValid() || (rate != 24000 && rate != 48000)) {
        return;
    }
    // Stereo float32 at 24 or 48 kHz, written at 24 kHz. Where it belongs:
    // it ends now. A gap longer than 0.2 s (no stream, a reconnect) is
    // filled with silence; shorter jitter is not.
    const auto* in = reinterpret_cast<const float*>(pcm.constData());
    const qsizetype count = pcm.size() / qsizetype(2 * sizeof(float));
    if (count <= 0) {
        return;
    }
    const qint64 at = m_recordClock.elapsed() * 24 - count * 24000 / rate;
    if (at - m_audioFrames > 4800) {
        const QByteArray silence((at - m_audioFrames) * 2 * qsizetype(sizeof(float)), '\0');
        m_audioFile->write(silence);
        m_audioFrames = at;
    }
    const int step = rate / 24000;
    QVector<float> out;
    out.reserve(count / step * 2 + 2);
    for (qsizetype i = 0; i < count; i += step) {
        out << in[i * 2] << in[i * 2 + 1];
    }
    m_audioFile->write(reinterpret_cast<const char*>(out.constData()), out.size() * qsizetype(sizeof(float)));
    m_audioFrames += out.size() / 2;
}

void ShotPlan::writeSpeech(const QByteArray& pcm)
{
    if (!m_speechFile || !m_speechFile->isOpen() || !m_recordClock.isValid() || pcm.isEmpty()) {
        return;
    }
    // 24 kHz stereo float32, placed as writeAudio places the RX audio.
    const qint64 count = pcm.size() / qint64(2 * sizeof(float));
    const qint64 at = m_recordClock.elapsed() * 24 - count;
    if (at - m_speechFrames > 4800) {
        m_speechFile->write(QByteArray((at - m_speechFrames) * 2 * qsizetype(sizeof(float)), '\0'));
        m_speechFrames = at;
    }
    m_speechFile->write(pcm.left(count * 2 * qsizetype(sizeof(float))));
    m_speechFrames += count;
}

void ShotPlan::closePopups()
{
    for (QObject* root : roots()) {
        // Guarded: a close can destroy others in the list (the TNF popup's
        // sample notch takes its spectrum handle with it).
        QList<QPointer<QObject>> objects;
        for (QObject* o : allObjects(root)) {
            objects << o;
        }
        for (const QPointer<QObject>& o : std::as_const(objects)) {
            if (!o) {
                continue;
            }
            const QMetaObject* mo = o->metaObject();
            if (mo->indexOfProperty("opened") >= 0 && mo->indexOfMethod("close()") >= 0 && o->property("opened").toBool()) {
                QMetaObject::invokeMethod(o.data(), "close");
            }
        }
        for (QObject* notice : findNamed(root, QStringLiteral("noSliceNotice"))) {
            notice->setProperty("preview", false);
        }
    }
}

// One line of the page's layout decisions and the info panels' geometry, to
// compare a run with an earlier one (mobile/tools/layout-diff.py). A changed
// decision shows there even where a picture looks fine at a glance: the
// iPhone Duo's inner screen dropped the info panel under the frequency in
// build 137's first audit (a black hole beside the frequency) and the
// pictures were passed.
void ShotPlan::logLayout()
{
    QStringList parts;
    for (QObject* root : roots()) {
        if (auto* window = qobject_cast<QQuickWindow*>(root)) {
            parts << QStringLiteral("window=%1x%2").arg(window->width()).arg(window->height());
        }
        for (QObject* o : allObjects(root)) {
            const auto* item = qobject_cast<QQuickItem*>(o);
            if (!item) {
                continue;
            }
            const QString type = QString::fromLatin1(o->metaObject()->className()).section(QLatin1Char('_'), 0, 0);
            // The tablet page's probes (shown at opacity 0, never seen): the
            // width each measures at its type size; the page fits the panel
            // from them.
            if (type == QLatin1String("InfoPanel") && o->objectName().startsWith(QLatin1String("infoProbe"))) {
                parts << QStringLiteral("Probe(%1 scale=%2 needs=%3)")
                             .arg(o->objectName())
                             .arg(QString::number(o->property("fontScale").toDouble(), 'f', 2))
                             .arg(qRound(item->implicitWidth()));
                continue;
            }
            if (!seen(item)) {
                continue;
            }
            if (type == QLatin1String("OperatePage") || type == QLatin1String("PhoneOperatePage")) {
                QStringList props;
                for (const char* name : {"landscape", "infoBeside", "infoUnder", "infoScale", "controlsFull"}) {
                    const QVariant v = o->property(name);
                    if (v.isValid()) {
                        props << QStringLiteral("%1=%2").arg(QLatin1String(name),
                            v.typeId() == QMetaType::Double ? QString::number(v.toDouble(), 'f', 2) : v.toString());
                    }
                }
                parts << type + QLatin1Char('(') + props.join(QLatin1Char(' ')) + QLatin1Char(')');
            } else if (type == QLatin1String("InfoPanel")) {
                const QRectF r = item->mapRectToScene(QRectF(0, 0, item->width(), item->height()));
                parts << QStringLiteral("InfoPanel(x=%1 y=%2 w=%3 h=%4 needs=%5)")
                             .arg(qRound(r.x())).arg(qRound(r.y())).arg(qRound(r.width())).arg(qRound(r.height()))
                             .arg(qRound(item->implicitWidth()));
            }
        }
    }
    qInfo().noquote() << "shot-plan: layout" << parts.join(QStringLiteral("; "));
    // The display's own room, on a line of its own (layout-diff.py reads only
    // the line above): the spectrum and the waterfall in window pixels and
    // their share of the window, to review "waterfall first" by numbers at
    // every size (roadmap 160).
    for (QObject* root : roots()) {
        const auto* window = qobject_cast<QQuickWindow*>(root);
        if (!window || window->width() <= 0 || window->height() <= 0) {
            continue;
        }
        for (QObject* o : allObjects(root)) {
            const auto* item = qobject_cast<QQuickItem*>(o);
            if (!item || !seen(item)
                || !QString::fromLatin1(o->metaObject()->className()).startsWith(QLatin1String("AetherSDR::mobile::SpectrumItem"))) {
                continue;
            }
            const QRectF r = item->mapRectToScene(QRectF(0, 0, item->width(), item->height()));
            const double spectrum = r.height() * o->property("spectrumFraction").toDouble();
            qInfo().noquote() << QStringLiteral("shot-plan: display window=%1x%2 x=%3 y=%4 w=%5 h=%6 spectrum=%7 waterfall=%8 share=%9")
                                     .arg(window->width()).arg(window->height())
                                     .arg(qRound(r.x())).arg(qRound(r.y())).arg(qRound(r.width())).arg(qRound(r.height()))
                                     .arg(qRound(spectrum)).arg(qRound(r.height() - spectrum))
                                     .arg(QString::number(100.0 * r.width() * r.height() / (double(window->width()) * window->height()), 'f', 1));
        }
    }
}

QObjectList ShotPlan::roots() const
{
    if (!m_onWindow.isEmpty()) {
        for (QWindow* w : QGuiApplication::topLevelWindows()) {
            if (w->objectName() == m_onWindow && w->isVisible()) {
                return {w};
            }
        }
    }
    return m_qml.rootObjects();
}

void ShotPlan::run(const QString& command, const QStringList& args, int* delayMs)
{
    const QString arg = args.value(0);
    auto* window = roots().isEmpty() ? nullptr : qobject_cast<QQuickWindow*>(roots().constFirst());
    bool handled = true;
    if (command == QLatin1String("wait")) {
        *delayMs = std::max(0, arg.toInt());
    } else if (command == QLatin1String("closewindow")) {
        // The window's own close button (onwindow's, else the main one): the
        // app must end with its main window.
        const auto rootsNow = roots();
        auto* w = rootsNow.isEmpty() ? nullptr : qobject_cast<QWindow*>(rootsNow.constFirst());
        qInfo().noquote() << "shot-plan: closewindow" << (w ? w->objectName() : QStringLiteral("none"))
                          << (w && w->close() ? "closed" : "REFUSED");
        *delayMs = 800;
    } else if (command == QLatin1String("onwindow")) {
        // onwindow NAME | main: what follows acts on that window (the
        // Controls window of their own, roadmap 557); not there: a failure.
        m_onWindow = arg == QLatin1String("main") ? QString() : arg;
        const auto* w = roots().isEmpty() ? nullptr : qobject_cast<QWindow*>(roots().constFirst());
        const bool there = w && (m_onWindow.isEmpty() || w->objectName() == m_onWindow);
        qInfo().noquote() << "shot-plan: window" << arg << (there ? "shown" : "NOT shown")
                          << (w ? QStringLiteral("%1x%2").arg(w->width()).arg(w->height()) : QString());
    } else if (command == QLatin1String("until")) {
        // until MS: on until MS after the recording started, so a take
        // keeps time with its voice-over however long each command took
        // (the demo video, 2026-12-06: the picture fell behind the voice).
        *delayMs = m_recordClock.isValid() ? int(std::max<qint64>(0, arg.toLongLong() - m_recordClock.elapsed())) : 0;
    } else if (command == QLatin1String("settle")) {
        // settle MS: the pause after every following command (900 ms by
        // default), shorter for typing on on-screen keys at a speaking pace.
        m_settleMs = std::max(0, arg.toInt());
        *delayMs = 0;
    } else if (command == QLatin1String("shot") && !m_quitAtEnd) {
        // Over the developer link: grabbed asynchronously, sent, not saved.
        QSharedPointer<QQuickItemGrabResult> grab;
        if (window && window->contentItem()) {
            grab = window->contentItem()->grabToImage();
        }
        if (!grab) {
            qWarning() << "shot-plan: shot" << arg << "FAILED (window not exposed?)";
            m_failed = true;
        } else {
            connect(grab.data(), &QQuickItemGrabResult::ready, this, [this, grab, arg] {
                qInfo() << "shot-plan: shot" << arg << "taken";
                emit shotTaken(arg, grab->image());
            });
        }
        *delayMs = 400;
    } else if (command == QLatin1String("shot")) {
        const QString path = QDir(m_outDir).filePath(arg + QStringLiteral(".png"));
        const bool saved = window && window->grabWindow().save(path);
        qInfo() << "shot-plan: shot" << arg << (saved ? "saved" : "FAILED");
        m_failed = m_failed || !saved;
        *delayMs = 200;
    } else if (command == QLatin1String("popup")) {
        const QStringList parts = arg.split(QLatin1Char(':'));
        // NAME#N: only the Nth visible match (1 = the first), as one meter's
        // chooser of the several on a page.
        const QStringList nameIndex = parts.value(0).split(QLatin1Char('#'));
        const QString name = nameIndex.value(0);
        const int only = nameIndex.size() > 1 ? nameIndex.value(1).toInt() : 0;
        const int section = parts.value(1, QStringLiteral("-1")).toInt();
        bool opened = false;
        int visibleIndex = 0;
        for (QObject* root : roots()) {
            // Every visible match: a page can hold a hidden twin.
            for (QObject* chooser : findNamed(root, name)) {
                const auto* host = qvariant_cast<QQuickItem*>(chooser->property("parent"));
                if (host && !seen(host)) {
                    continue;
                }
                // Two radios (413 a) share the overlay: only the page in view.
                if ((qmlEngine(chooser) == qmlEngine(roots().constFirst())) != (m_engine.radioInView() == &m_engine)) {
                    continue;
                }
                if (only > 0 && ++visibleIndex != only) {
                    continue;
                }
                const bool hasPreview = chooser->metaObject()->indexOfMethod("preview()") >= 0;
                QMetaObject::invokeMethod(chooser, hasPreview ? "preview" : "open");
                if (section >= 0) {
                    chooser->setProperty("section", section);
                }
                opened = true;
            }
        }
        if (!opened) {
            qWarning() << "shot-plan: no visible" << name;
        }
    } else if (command == QLatin1String("close")) {
        closePopups();
        *delayMs = 600;
    } else if (command == QLatin1String("drawer")) {
        for (QObject* root : roots()) {
            if (QObject* drawer = root->findChild<QObject*>(QStringLiteral("controlsDrawer"))) {
                QMetaObject::invokeMethod(drawer, "open");
            }
            if (sectionIndex(arg) < 0) {
                qWarning().noquote() << "shot-plan: no tab" << arg;
                m_failed = true;
            }
            for (QObject* tabs : root->findChildren<QObject*>(QStringLiteral("controlsTabs"))) {
                tabs->setProperty("currentIndex", sectionIndex(arg));
            }
        }
        *delayMs = 1200;
    } else if (command == QLatin1String("scroll")) {
        const qreal px = arg.toDouble();
        for (QObject* root : roots()) {
            for (QObject* scroll : findNamed(root, QStringLiteral("controlsTabScroll"))
                                       + findNamed(root, QStringLiteral("pinnedScroll"))
                                       + findNamed(root, QStringLiteral("setupScroll"))) {
                auto* item = qobject_cast<QQuickItem*>(scroll);
                auto* flick = qvariant_cast<QObject*>(scroll->property("contentItem"));
                if (item && item->isVisible() && flick) {
                    const qreal room = flick->property("contentHeight").toReal() - item->height();
                    // A negative value counts up from the end: "scroll -12"
                    // is 12 px above the bottom.
                    const qreal y = px < 0 ? room + px : px;
                    flick->setProperty("contentY", std::clamp(y, 0.0, std::max(0.0, room)));
                    qInfo().noquote() << "shot-plan: scroll" << scroll->objectName() << "to"
                                      << flick->property("contentY").toReal() << "of content"
                                      << flick->property("contentHeight").toReal() << "in" << item->height();
                }
            }
        }
    } else if (command == QLatin1String("pin")) {
        QStringList pinned;
        for (const QString& index : arg.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            if (const QString name = kSections.value(sectionIndex(index)); !name.isEmpty()) {
                pinned << name;
            }
        }
        if (!m_pinned) {
            m_savedPinned = m_engine.pinnedSections();
            m_pinned = true;
        }
        m_engine.setPinnedSections(pinned);
        *delayMs = 1200;
    } else if (command == QLatin1String("controls")) {
        m_engine.setControlsVisible(arg == QLatin1String("visible"));
        *delayMs = 1200;
    } else if (command == QLatin1String("connectioncheck")) {
        // The connection doctor for an address, a host name or
        // smartlink:<serial>, its dialog opened, as the Connect page's button.
        m_engine.checkConnection(arg);
        for (QObject* root : roots()) {
            if (QObject* dialog = root->findChild<QObject*>(QStringLiteral("connectionCheck"))) {
                QMetaObject::invokeMethod(dialog, "open");
            }
        }
        *delayMs = 1000;
    } else if (command == QLatin1String("frequency-dialog")) {
        for (QObject* root : roots()) {
            if (QObject* dialog = root->findChild<QObject*>(QStringLiteral("frequencyDialog"))) {
                QMetaObject::invokeMethod(dialog, "open");
            }
        }
    } else if (command == QLatin1String("no-slice")) {
        for (QObject* root : roots()) {
            for (QObject* notice : findNamed(root, QStringLiteral("noSliceNotice"))) {
                notice->setProperty("preview", arg == QLatin1String("on"));
            }
        }
    } else if (command == QLatin1String("preview-tx")) {
        m_engine.setProperty("previewTx", arg == QLatin1String("on"));
        *delayMs = 1200;
    } else if (command == QLatin1String("theme")) {
        // Dark or light (roadmap 118), as Controls › View › Theme sets it;
        // remembered, so a plan that sets light puts dark back at its end.
        m_engine.setTheme(arg);
        *delayMs = 600;
    } else if (command == QLatin1String("look")) {
        // Simple or Real (roadmap 566, 574), as Setup › App › Look sets it;
        // remembered, so a plan puts simple back at its end.
        m_engine.setRealLook(arg == QLatin1String("real"));
        *delayMs = 900;
    } else if (command == QLatin1String("meter-style")) {
        const QStringList styles = arg.split(QLatin1Char(','));
        if (styles.size() == 2) {
            m_engine.setMeterStyle(QStringLiteral("left"), styles.at(0));
            m_engine.setMeterStyle(QStringLiteral("right"), styles.at(1));
        }
    } else if (command == QLatin1String("tap")) {
        // Through the window system, as a real press: an event sent straight
        // to the window keeps a press position of (0,0), so the panadapter's
        // DragHandler saw a drag and took the RF gain label's tap.
        // tap X,Y,finger: a finger's touch, as a phone's or a tablet's.
        const QStringList xy = arg.split(QLatin1Char(','));
        if (window && xy.size() == 3) {
            const QPointF p(xy.at(0).toDouble() * window->width(), xy.at(1).toDouble() * window->height());
            nativeTouch(window, p, QEventPoint::State::Pressed);
            QPointer<QWindow> w(window);
            QTimer::singleShot(60, this, [w, p] {
                if (w) {
                    nativeTouch(w, p, QEventPoint::State::Released);
                }
            });
            *delayMs = 200;
        } else if (window && xy.size() == 2) {
            const QPointF p(xy.at(0).toDouble() * window->width(), xy.at(1).toDouble() * window->height());
            const QPointF g = window->mapToGlobal(p);
            nativeMouse(window, p, g, Qt::LeftButton, Qt::LeftButton, QEvent::MouseButtonPress);
            nativeMouse(window, p, g, Qt::NoButton, Qt::LeftButton, QEvent::MouseButtonRelease);
            QWindowSystemInterface::flushWindowSystemEvents();
        }
    } else if (command == QLatin1String("wheel")) {
        // wheel X,Y,DY[,ctrl][,pad]: a mouse wheel turned at X,Y (fractions of
        // the window), DY in eighths of a degree as Qt counts them (120 = one
        // notch away from the user), through the window system as a real wheel.
        // ctrl: with Ctrl held down; pad: as Qt gives a mouse's wheel on some
        // Linux desktops, from a touchpad (pull request 53).
        const QStringList parts = arg.split(QLatin1Char(','));
        if (window && parts.size() >= 3) {
            const QPointF p(parts.at(0).toDouble() * window->width(), parts.at(1).toDouble() * window->height());
            const qreal dpr = window->devicePixelRatio();
            static QPointingDevice* pad = nullptr;
            if (parts.contains(QLatin1String("pad")) && !pad) {
                pad = new QPointingDevice(QStringLiteral("test touchpad"), 53, QInputDevice::DeviceType::TouchPad,
                                          QPointingDevice::PointerType::Finger,
                                          QInputDevice::Capability::Position | QInputDevice::Capability::Scroll, 1, 0);
                QWindowSystemInterface::registerInputDevice(pad);
            }
            QWindowSystemInterface::handleWheelEvent(
                window, ulong(QDateTime::currentMSecsSinceEpoch() & 0x7fffffff),
                parts.contains(QLatin1String("pad")) ? pad : QPointingDevice::primaryPointingDevice(), p * dpr,
                window->mapToGlobal(p) * dpr, QPoint(), QPoint(0, parts.at(2).toInt()),
                parts.contains(QLatin1String("ctrl")) ? Qt::ControlModifier : Qt::NoModifier);
            QWindowSystemInterface::flushWindowSystemEvents();
        }
    } else if (command == QLatin1String("hintsseen")) {
        // hintsseen: not a new user: the hints after the first connect do not
        // open in the middle of the plan.
        m_engine.setHintsShown(true);
    } else if (command == QLatin1String("popupsopen")) {
        // popupsopen [TAG]: the popups that a press outside closes and that
        // are open now, by name, and the active slice's frequency
        // (tools/menu-check.py: a tap beside a menu closes it and tunes
        // nothing).
        QStringList open;
        if (auto* quick = qobject_cast<QQuickWindow*>(window)) {
            for (const QObject* popup : PencilMenus::closablePopups(quick)) {
                open << (popup->objectName().isEmpty() ? QString::fromLatin1(popup->metaObject()->className()).section(QLatin1Char('_'), 0, 0)
                                                       : popup->objectName());
                if (!popup->property("modal").toBool()) {
                    open.last() += QLatin1Char('~');   // the page under it stays in use
                }
            }
        }
        qInfo().noquote() << "shot-plan: popups open" << arg << "|" << open.join(QLatin1Char(',')) << "|"
                          << QString::number(m_engine.frequencyMhz(), 'f', 6);
    } else if (command == QLatin1String("whatall")) {
        // whatall [NAME]: every control shown now and its explanation (roadmap
        // 593); one line each, "NONE" for one that has none. NAME marks the
        // lines.
        QObject* layer = nullptr;
        for (QObject* root : roots()) {
            for (QObject* o : allObjects(root)) {
                if (o->objectName() == QLatin1String("whatLayer")) {
                    layer = o;
                }
            }
        }
        QSet<QObject*> told;
        int none = 0;
        for (QObject* root : roots()) {
            for (QObject* o : allObjects(root)) {
                auto* item = qobject_cast<QQuickItem*>(o);
                if (!layer || !item || told.contains(o) || !item->isVisible() || item->width() <= 0
                    || o->metaObject()->indexOfSignal("clicked()") < 0) {
                    continue;
                }
                told.insert(o);
                QVariant words;
                QMetaObject::invokeMethod(layer, "explained", Q_RETURN_ARG(QVariant, words), Q_ARG(QVariant, QVariant::fromValue(item)));
                none += words.toString().isEmpty();
                if (words.toString().isEmpty()) {
                    // Where it is: the files and names round it.
                    QStringList round;
                    for (QQuickItem* i = item; i && round.size() < 6; i = i->parentItem()) {
                        const QVariantMap says = m_engine.itemSays(i);
                        round << says.value(QStringLiteral("file")).toString() + QLatin1Char('#') + i->objectName() + QLatin1Char('=')
                                + i->property("label").toString().simplified() + i->property("title").toString().simplified();
                    }
                    words = QStringLiteral("NONE ") + round.join(QStringLiteral(" < "));
                }
                qInfo().noquote() << QStringLiteral("shot-plan: what %1 | %2 | %3 | %4").arg(arg, o->objectName(),
                                         o->property("text").toString().simplified(), words.toString());
            }
        }
        qInfo().noquote() << QStringLiteral("shot-plan: whatall %1: %2 controls, %3 without").arg(arg).arg(told.size()).arg(none);
    } else if (command == QLatin1String("hover")) {
        // hover NAME: the mouse rests over the control of that objectName, or
        // hover X,Y (fractions of the window).
        const QStringList parts = arg.split(QLatin1Char(','));
        QPointF p(-1, -1);
        if (window && parts.size() == 2) {
            p = QPointF(parts.at(0).toDouble() * window->width(), parts.at(1).toDouble() * window->height());
        } else if (window) {
            for (QObject* root : roots()) {
                for (QObject* o : allObjects(root)) {
                    auto* item = qobject_cast<QQuickItem*>(o);
                    if (item && o->objectName() == arg && seen(item)) {
                        p = item->mapToScene(QPointF(item->width() / 2, item->height() / 2));
                    }
                }
            }
        }
        if (window && p.x() >= 0) {
            const qreal dpr = window->devicePixelRatio();
            for (const QPointF& at : {p - QPointF(3, 0), p}) {
                QWindowSystemInterface::handleMouseEvent(window, at * dpr, window->mapToGlobal(at) * dpr, Qt::NoButton,
                                                         Qt::NoButton, QEvent::MouseMove);
                QWindowSystemInterface::flushWindowSystemEvents();
            }
        } else {
            qWarning() << "shot-plan: hover: nothing named" << arg;
        }
    } else if (command == QLatin1String("tapmhz") || command == QLatin1String("holdmhz")) {
        // On the spectrum at that frequency, a quarter down its height: a tap
        // at a known distance from a signal (CW autotune), wherever the view
        // is; holdmhz MHZ,MS keeps it pressed MS (a new notch).
        const QStringList parts = arg.split(QLatin1Char(','));
        const double mhz = parts.at(0).toDouble();
        const int holdMs = command == QLatin1String("holdmhz") && parts.size() == 2 ? parts.at(1).toInt() : 0;
        const double low = m_engine.panCenterMhz() - m_engine.panBandwidthMhz() / 2.0;
        QQuickItem* spectrum = nullptr;
        for (QObject* root : roots()) {
            for (QObject* o : allObjects(root)) {
                auto* item = qobject_cast<QQuickItem*>(o);
                if (item && seen(item) && QString::fromLatin1(o->metaObject()->className()).startsWith(QLatin1String("AetherSDR::mobile::SpectrumItem"))) {
                    spectrum = item;
                }
            }
        }
        if (window && spectrum && m_engine.panBandwidthMhz() > 0.0) {
            const QPointF local((mhz - low) / m_engine.panBandwidthMhz() * spectrum->width(), spectrum->height() * 0.12);
            const QPointF p = spectrum->mapToScene(local);
            const QPointF g = window->mapToGlobal(p);
            qInfo().noquote() << QStringLiteral("shot-plan: %1 at %2 MHz (x %3, y %4)").arg(holdMs > 0 ? QStringLiteral("hold") : QStringLiteral("tap"))
                                     .arg(mhz, 0, 'f', 6).arg(qRound(p.x())).arg(qRound(p.y()));
            nativeMouse(window, p, g, Qt::LeftButton, Qt::LeftButton, QEvent::MouseButtonPress);
            QWindowSystemInterface::flushWindowSystemEvents();
            if (holdMs > 0) {
                QPointer<QQuickWindow> w(window);
                QTimer::singleShot(holdMs, this, [w, p, g] {
                    if (w) {
                        nativeMouse(w, p, g, Qt::NoButton, Qt::LeftButton, QEvent::MouseButtonRelease);
                        QWindowSystemInterface::flushWindowSystemEvents();
                    }
                });
                *delayMs = holdMs + 1500;
            } else {
                nativeMouse(window, p, g, Qt::NoButton, Qt::LeftButton, QEvent::MouseButtonRelease);
                QWindowSystemInterface::flushWindowSystemEvents();
            }
        } else {
            qWarning() << "shot-plan: no spectrum to tap";
            m_failed = true;
        }
    } else if (command == QLatin1String("rttypairs") || command == QLatin1String("tappair") || command == QLatin1String("spotpair")) {
        // RTTY signals in view: SpectrumItem::rttyMarkNear every 20 px across
        // the spectrum, marks within 30 Hz as one. tappair N then taps the
        // N-th (from 1) between its two traces, as a user would; spotpair N
        // puts an RTTY test spot there (a spot giving the signal's centre).
        QQuickItem* spectrum = nullptr;
        for (QObject* root : roots()) {
            for (QObject* o : allObjects(root)) {
                auto* item = qobject_cast<QQuickItem*>(o);
                if (item && seen(item) && QString::fromLatin1(o->metaObject()->className()).startsWith(QLatin1String("AetherSDR::mobile::SpectrumItem"))) {
                    spectrum = item;
                }
            }
        }
        if (!spectrum || m_engine.panBandwidthMhz() <= 0.0) {
            qWarning() << "shot-plan: no spectrum for rttypairs";
            m_failed = true;
            return;
        }
        const double low = m_engine.panCenterMhz() - m_engine.panBandwidthMhz() / 2.0;
        const double shift = m_engine.rtty().value(QStringLiteral("shiftHz")).toDouble();
        QList<double> marks;
        for (double x = 10.0; x < spectrum->width() - 10.0; x += 20.0) {
            double mark = -1.0;
            QMetaObject::invokeMethod(spectrum, "rttyMarkNear", Q_RETURN_ARG(double, mark),
                                      Q_ARG(double, low + x / spectrum->width() * m_engine.panBandwidthMhz()),
                                      Q_ARG(double, 0.0), Q_ARG(double, shift));
            if (mark > 0.0 && std::none_of(marks.cbegin(), marks.cend(), [mark](double m) { return std::abs(m - mark) < 30e-6; })) {
                marks << mark;
            }
        }
        QStringList list;
        for (double m : marks) {
            list << QString::number(m, 'f', 5);
        }
        qInfo().noquote() << "shot-plan: rtty pairs (marks)" << list.join(QLatin1Char(' '));
        if (command != QLatin1String("rttypairs")) {
            const int n = arg.toInt();
            if (n < 1 || n > marks.size()) {
                qWarning() << "shot-plan: no rtty pair" << n;
                m_failed = true;
                return;
            }
            const QString centre = QString::number(marks.at(n - 1) - shift / 2e6, 'f', 6);
            if (command == QLatin1String("tappair")) {
                run(QStringLiteral("tapmhz"), {centre}, delayMs);
            } else {
                run(QStringLiteral("spottest"), {QStringLiteral("rtty=") + centre}, delayMs);
            }
        }
    } else if (command == QLatin1String("hold")) {
        // Press, keep it down MS, release: a held button's auto-repeat. The
        // frequency is logged before, at the release and when settled.
        const QStringList xym = arg.split(QLatin1Char(','));
        if (window && xym.size() == 3) {
            const QPointF p(xym.at(0).toDouble() * window->width(), xym.at(1).toDouble() * window->height());
            const QPointF g = window->mapToGlobal(p);
            const int ms = xym.at(2).toInt();
            qInfo() << "shot-plan: hold" << ms << "ms, frequency" << QString::number(m_engine.frequencyMhz(), 'f', 6);
            nativeMouse(window, p, g, Qt::LeftButton, Qt::LeftButton, QEvent::MouseButtonPress);
            QWindowSystemInterface::flushWindowSystemEvents();
            QPointer<QQuickWindow> w(window);
            QTimer::singleShot(ms, this, [this, w, p, g] {
                if (!w) {
                    return;
                }
                nativeMouse(w, p, g, Qt::NoButton, Qt::LeftButton, QEvent::MouseButtonRelease);
                QWindowSystemInterface::flushWindowSystemEvents();
                qInfo() << "shot-plan: released, frequency" << QString::number(m_engine.frequencyMhz(), 'f', 6);
                QTimer::singleShot(1500, this, [this] {
                    qInfo() << "shot-plan: settled, frequency" << QString::number(m_engine.frequencyMhz(), 'f', 6);
                });
            });
            *delayMs = ms + 2000;
        }
    } else if (command == QLatin1String("kiwi")) {
        // kiwi HOST:PORT | off: roadmap 50's trial, upstream's KiwiSDR
        // client on the active slice (MobileEngine::kiwiTrial).
        m_engine.kiwiTrial(arg);
        *delayMs = 500;
    } else if (command == QLatin1String("radio1") || command == QLatin1String("radio2")) {
        // Two radios (roadmap 413 a), the first's or the second's engine:
        // freq MHZ, mode NAME, page (into view), tx (its slice the TX slice),
        // ptt on|off, state, disconnect; "radio1 open NAME ADDRESS" and
        // "radio1 close" for the second one.
        MobileEngine* const e = command == QLatin1String("radio1") ? &m_engine : qobject_cast<MobileEngine*>(m_engine.other());
        const QString what = arg;
        const QString value = args.mid(1).join(QLatin1Char(' '));
        *delayMs = 1500;
        const auto say = [this](const char* which, MobileEngine* r) {
            QStringList slices;
            for (const QVariant& v : r->slices()) {
                const QVariantMap m = v.toMap();
                slices << QStringLiteral("%1 %2 %3%4").arg(m.value(QStringLiteral("letter")).toString())
                              .arg(m.value(QStringLiteral("frequency")).toDouble(), 0, 'f', 3)
                              .arg(m.value(QStringLiteral("mode")).toString(), m.value(QStringLiteral("tx")).toBool() ? QStringLiteral(" TX") : QString());
            }
            qInfo().noquote() << "shot-plan:" << which << r->radioLabel() << r->connectionState() << "slices" << slices.join(QStringLiteral(", "))
                              << "tx here" << r->txHere() << "transmitting" << r->transmitting()
                              << "notice" << r->lastError();
        };
        if (!e) {
            qWarning().noquote() << "shot-plan: no second radio";
        } else if (what == QLatin1String("freq")) {
            e->tuneToCentred(value.toDouble());
        } else if (what == QLatin1String("mode")) {
            e->setMode(value);
        } else if (what == QLatin1String("page")) {
            e->showRadio();
        } else if (what == QLatin1String("tx")) {
            for (const QVariant& v : e->slices()) {
                if (v.toMap().value(QStringLiteral("active")).toBool()) {
                    e->makeTxSlice(v.toMap().value(QStringLiteral("id")).toInt());
                }
            }
        } else if (what == QLatin1String("ptt")) {
            e->setPtt(value == QLatin1String("on"), QStringLiteral("shot plan"));
        } else if (what == QLatin1String("open")) {
            e->openSecondRadio(value.section(QLatin1Char(' '), 0, 0), value.section(QLatin1Char(' '), 1));
            *delayMs = 9000;
        } else if (what == QLatin1String("close")) {
            e->closeSecondRadio();
        } else if (what == QLatin1String("disconnect")) {
            e->disconnectRadio();
        }
        if (what == QLatin1String("state")) {
            say("radio 1", &m_engine);
            if (auto* two = qobject_cast<MobileEngine*>(m_engine.other())) {
                say("radio 2", two);
            }
            *delayMs = 100;
        }
    } else if (command == QLatin1String("freq")) {
        // As the frequency entry: the slice centred in the view (tuneTo is
        // the drag's follow, which left a far jump at the display's edge).
        m_engine.tuneToCentred(arg.toDouble());
        *delayMs = 1500;
    } else if (command == QLatin1String("mode")) {
        m_engine.setMode(arg);
        *delayMs = 1500;
    } else if (command == QLatin1String("slice")) {
        // That slice (by letter) active only; TX stays where it is (txslice
        // makes it both: a restore after it went to that slice, not to the
        // one tested).
        for (const QVariant& v : m_engine.slices()) {
            const QVariantMap m = v.toMap();
            if (m.value(QStringLiteral("letter")).toString() == arg) {
                m_engine.selectSlice(m.value(QStringLiteral("id")).toInt());
                qInfo().noquote() << "shot-plan: slice" << arg << "active";
            }
        }
        *delayMs = 1500;
    } else if (command == QLatin1String("addslice")) {
        // A slice of this app's own (+ Slice), to see two slices' chips;
        // closeslice LETTER closes it again.
        m_engine.addSlice();
        qInfo().noquote() << "shot-plan: addslice";
        *delayMs = 2500;
    } else if (command == QLatin1String("closeslice")) {
        for (const QVariant& v : m_engine.slices()) {
            const QVariantMap m = v.toMap();
            if (m.value(QStringLiteral("letter")).toString() == arg) {
                m_engine.removeSlice(m.value(QStringLiteral("id")).toInt());
                qInfo().noquote() << "shot-plan: closeslice" << arg;
            }
        }
        *delayMs = 2000;
    } else if (command == QLatin1String("txfilter")) {
        // txfilter [LOW HIGH]: the TX tab's two sliders set (Hz), then what
        // the radio says it has (roadmap 560).
        if (args.size() > 1) {
            m_engine.setProperty("txFilterLow", args.value(0).toInt());
            m_engine.setProperty("txFilterHigh", args.value(1).toInt());
            m_engine.setProperty("txFilterLow", args.value(0).toInt());
        }
        QTimer::singleShot(1200, this, [this] {
            qInfo().noquote() << "shot-plan: TX filter" << m_engine.property("txFilterLow").toInt()
                              << m_engine.property("txFilterHigh").toInt();
        });
        *delayMs = 1500;
    } else if (command == QLatin1String("txslice")) {
        // That slice (by letter) active and the TX slice, as the operator
        // had it before a test moved TX.
        for (const QVariant& v : m_engine.slices()) {
            const QVariantMap m = v.toMap();
            if (m.value(QStringLiteral("letter")).toString() == arg) {
                const int id = m.value(QStringLiteral("id")).toInt();
                m_engine.selectSlice(id);
                m_engine.makeTxSlice(id);
                qInfo().noquote() << "shot-plan: slice" << arg << "active and TX";
            }
        }
        *delayMs = 1500;
    } else if (command == QLatin1String("rfpower")) {
        // The TX power (W), to put it back after a run cut short.
        m_engine.setRfPower(arg.toInt());
        qInfo() << "shot-plan: RF power" << arg.toInt() << "W";
        *delayMs = 1500;
    } else if (command == QLatin1String("phone")) {
        // phone: the radio's phone settings (voxOn, voxLevel, voxDelay,
        // dexpOn ...) and whether VOX holds this device's microphone;
        // phone KEY VALUE sets one, as the TX tab does.
        if (args.size() >= 2) {
            m_engine.setPhone(args.at(0), args.at(1).toInt());
            *delayMs = 1500;
        }
        const QVariantMap phone = m_engine.phone();
        QStringList parts;
        for (auto it = phone.cbegin(); it != phone.cend(); ++it) {
            parts << QStringLiteral("%1=%2").arg(it.key(), it.value().toString());
        }
        qInfo().noquote() << "shot-plan: phone" << parts.join(QLatin1Char(' ')) << "| VOX holds the microphone:"
                          << (m_engine.voxHoldsMicrophone() ? "yes" : "no") << "| transmitting:"
                          << (m_engine.transmitting() ? "yes" : "no");
    } else if (command == QLatin1String("status")) {
        // OBJECT | K=V K=V: as the radio's status, so a page can be tried
        // with hardware this radio does not have; commands it sends still
        // go to the radio.
        const QString line = args.join(QLatin1Char(' '));
        const qsizetype bar = line.indexOf(QLatin1String(" | "));
        const QString object = (bar >= 0 ? line.left(bar) : line).trimmed();
        QMap<QString, QString> kvs;
        for (const QString& kv : (bar >= 0 ? line.mid(bar + 3) : QString()).split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
            const qsizetype eq = kv.indexOf(QLatin1Char('='));
            if (eq > 0) {
                kvs.insert(kv.left(eq), kv.mid(eq + 1));
            }
        }
        m_engine.injectStatusForTest(object, kvs);
        qInfo().noquote() << "shot-plan: status" << object << kvs.keys().join(QLatin1Char(','));
        *delayMs = 300;
    } else if (command == QLatin1String("rade")) {
        // rade on|off: RADE digital voice, as the FreeDV tab's RADE button.
        m_engine.setRadeActive(arg == QLatin1String("on"));
        qInfo().noquote() << "shot-plan: RADE" << arg << m_engine.radeVersion();
        *delayMs = 2500;
    } else if (command == QLatin1String("atutune")) {
        // atutune: the ATU's tune cycle, as the ATU button (transmits).
        m_engine.atuTune();
        *delayMs = 6000;
    } else if (command == QLatin1String("js8demo")) {
        // js8demo: a few made-up JS8 frames on the Digi tab (pictures).
        m_engine.js8Demo();
        *delayMs = 300;
    } else if (command == QLatin1String("tunerswr")) {
        // tunerswr X: roadmap 496's last tuner SWR, read 12 min ago (0 clears).
        m_engine.setTestTunerSwr(arg.toDouble());
        *delayMs = 300;
    } else if (command == QLatin1String("flexcontrol")) {
        // flexcontrol BYTES: the FlexControl's serial bytes as if they came
        // (roadmap 519's tests without the knob); a plan line cannot hold
        // ';', so "U02,X1S,S" stands for "U02;X1S;S;".
        QByteArray bytes = arg.toLatin1();
        bytes.replace(',', ';');
        if (!bytes.endsWith(';')) {
            bytes.append(';');
        }
        m_engine.flexControlRead(bytes);
        *delayMs = 300;
    } else if (command == QLatin1String("swtest")) {
        // swtest KNOW,KPREV,KP[,MIN]: roadmap 485's line with these values;
        // MIN the minutes of data in the current block (517's first hour).
        const QStringList v = arg.split(QLatin1Char(','));
        m_engine.setTestSpaceWeather(v.value(0).toInt(), v.value(1).toInt(), v.value(2).toDouble(),
                                     v.size() > 3 ? v.value(3).toInt() : -1);
        *delayMs = 300;
    } else if (command == QLatin1String("mygrid")) {
        // mygrid LOCATOR: the station's locator, as Radio Setup › Logging.
        m_engine.setMyGrid(arg);
        *delayMs = 300;
    } else if (command == QLatin1String("spaceweather")) {
        // spaceweather on|off: roadmap 485's line, as FTx › More.
        m_engine.setSpaceWeatherOn(arg == QLatin1String("on"));
        *delayMs = 500;
    } else if (command == QLatin1String("radever")) {
        // radever V1|V2: RADE's version (roadmap 251).
        m_engine.setRadeVersion(arg);
        qInfo().noquote() << "shot-plan: RADE version" << m_engine.radeVersion();
        *delayMs = 800;
    } else if (command == QLatin1String("ptt")) {
        // The radio keyed as PTT held, for what must not happen while it
        // transmits (the amplifier's commands); a DIGU TX slice with no
        // audio sends no carrier.
        m_engine.setPtt(arg == QLatin1String("on"), QStringLiteral("shot plan"));
        qInfo().noquote() << "shot-plan: PTT" << arg;
        *delayMs = 1500;
    } else if (command == QLatin1String("amp")) {
        // The amplifier's address (Radio Setup › Amp); "off" forgets it,
        // "pause" / "resume" are its Read the amplifier switch.
        if (arg == QLatin1String("pause") || arg == QLatin1String("resume")) {
            m_engine.setAmpOn(arg == QLatin1String("resume"));
        } else {
            m_engine.setAmpAddress(arg == QLatin1String("off") ? QString() : arg);
        }
        qInfo().noquote() << "shot-plan: amp" << arg;
        *delayMs = 500;
    } else if (command == QLatin1String("kpa500") || command == QLatin1String("kat500")) {
        // An Elecraft KPA500 / KAT500 (Radio Setup › Amp): its bridge's
        // HOST:PORT, "off" forgets it, "control on|off" its Control switch,
        // and "state" logs what the app has of it.
        const bool kpa = command == QLatin1String("kpa500");
        if (arg == QLatin1String("control")) {
            const bool on = args.value(1) == QLatin1String("on");
            kpa ? m_engine.setKpa500Control(on) : m_engine.setKat500Control(on);
        } else if (arg == QLatin1String("state")) {
            const QVariantMap m = kpa ? m_engine.kpa500() : m_engine.kat500();
            QStringList parts;
            for (auto it = m.cbegin(); it != m.cend(); ++it) {
                if (it.key() != QLatin1String("address") && it.key() != QLatin1String("target")) {
                    parts << it.key() + QLatin1Char('=') + it.value().toString();
                }
            }
            qInfo().noquote() << "shot-plan:" << command << parts.join(QLatin1Char(' '));
        } else if (kpa) {
            m_engine.setKpa500Address(arg == QLatin1String("off") ? QString() : arg);
        } else {
            m_engine.setKat500Address(arg == QLatin1String("off") ? QString() : arg);
        }
        if (arg != QLatin1String("state")) {
            qInfo().noquote() << "shot-plan:" << command << args.join(QLatin1Char(' '));
        }
        *delayMs = 500;
    } else if (command == QLatin1String("voicetext")) {
        // What a speech recogniser heard, as the voice button hands it on
        // (roadmap 79): this build has no recogniser.
        m_engine.voiceInputText({args.join(QLatin1Char(' '))});
        qInfo().noquote() << "shot-plan: voicetext" << args.join(QLatin1Char(' ')) << "->" << m_engine.voiceInputStatus();
        *delayMs = 500;
    } else if (command == QLatin1String("voicewav")) {
        // A recording (16-bit PCM WAV, any rate, mono or stereo) to the
        // recogniser as the voice button's own (roadmap 81: Vosk with
        // OKSASDR_VOSK_LIB / _MODEL); what it heard goes to the log.
        QFile wav(arg);
        QByteArray floatMono;
        int rate = 0;
        if (wav.open(QIODevice::ReadOnly)) {
            const QByteArray d = wav.readAll();
            int channels = 0;
            int bits = 0;
            auto u16 = [&d](qsizetype at) { return int(quint8(d[at])) | int(quint8(d[at + 1])) << 8; };
            auto u32 = [&d, &u16](qsizetype at) { return quint32(u16(at)) | quint32(u16(at + 2)) << 16; };
            for (qsizetype at = 12; at + 8 <= d.size();) {
                const QByteArray id = d.mid(at, 4);
                const qsizetype size = u32(at + 4);
                if (id == "fmt " && at + 24 <= d.size()) {
                    channels = u16(at + 10);
                    rate = int(u32(at + 12));
                    bits = u16(at + 22);
                } else if (id == "data" && channels > 0 && bits == 16) {
                    const qsizetype frames = std::min(size, d.size() - at - 8) / (2 * channels);
                    floatMono.resize(frames * qsizetype(sizeof(float)));
                    auto* out = reinterpret_cast<float*>(floatMono.data());
                    for (qsizetype f = 0; f < frames; ++f) {
                        float sum = 0.0f;
                        for (int c = 0; c < channels; ++c) {
                            sum += float(qint16(u16(at + 8 + (f * channels + c) * 2))) / 32768.0f;
                        }
                        out[f] = sum / float(channels);
                    }
                }
                at += 8 + size + (size & 1);
            }
        }
        if (floatMono.isEmpty() || rate <= 0) {
            qWarning().noquote() << "shot-plan: voicewav: not a 16-bit PCM WAV:" << arg;
        } else {
            m_engine.voiceInputClip(floatMono, rate);
            qInfo().noquote() << "shot-plan: voicewav" << arg;
        }
        *delayMs = 3000;
    } else if (command == QLatin1String("rxwav")) {
        // Speech in the place of the received sound, for the live translation
        // (roadmap 585; a build with it).
        bool ok = false;
#ifdef OKSASDR_LIVE_TRANSLATION
        ok = m_engine.translationTest(arg);
#endif
        qInfo().noquote() << "shot-plan: rxwav" << arg << (ok ? "" : "not used");
        *delayMs = 0;
    } else if (command == QLatin1String("ulanzi")) {
        // A Ulanzi Dial key as the platforms hand it on (roadmap 83): a
        // Linux key code and 0 / 1 / 2 (release, press, repeat), "-1" the
        // dial gone; "on" / "off" its switch.
        if (arg == QLatin1String("on") || arg == QLatin1String("off")) {
            m_engine.setUlanziOn(arg == QLatin1String("on"));
        } else {
            m_engine.ulanziKey(arg.toInt(), args.value(1, QStringLiteral("0")).toInt());
        }
        qInfo().noquote() << "shot-plan: ulanzi" << args.join(QLatin1Char(' ')) << "->" << m_engine.midiActivity();
        *delayMs = 150;
    } else if (command == QLatin1String("kpa")) {
        // The KPA1500's address (Radio Setup › Amp › Elecraft); "off"
        // forgets it, "pause" / "resume" are its Read the amplifier switch.
        if (arg == QLatin1String("pause") || arg == QLatin1String("resume")) {
            m_engine.setKpaOn(arg == QLatin1String("resume"));
        } else {
            m_engine.setKpaAddress(arg == QLatin1String("off") ? QString() : arg);
        }
        qInfo().noquote() << "shot-plan: kpa" << arg;
        *delayMs = 500;
    } else if (command == QLatin1String("appstate")) {
        // The application state as the system reports it (background and
        // back): active, inactive, hidden or suspended.
        const Qt::ApplicationState state = arg == QLatin1String("suspended") ? Qt::ApplicationSuspended
            : arg == QLatin1String("hidden")   ? Qt::ApplicationHidden
            : arg == QLatin1String("inactive") ? Qt::ApplicationInactive
                                               : Qt::ApplicationActive;
        QWindowSystemInterface::handleApplicationStateChanged<QWindowSystemInterface::SynchronousDelivery>(state, true);
        qInfo().noquote() << "shot-plan: app state" << arg << QGuiApplication::applicationState();
        *delayMs = 500;
    } else if (command == QLatin1String("smartlinkgone")) {
        // SmartLink's server ending the connection: whether the sign-in is
        // tried again by the clock or waits for the app (roadmap 590).
        qInfo().noquote() << "shot-plan: SmartLink gone:" << m_engine.testSmartLinkGone(arg == QLatin1String("now"));
        *delayMs = 100;
    } else if (command == QLatin1String("batterylost")) {
        // The radio lost now, as Android's linkLost says it: with the app in
        // the background, BatteryNotice opens when it is in front again.
        m_engine.batteryLinkLost();
        *delayMs = 100;
    } else if (command == QLatin1String("ampstate")) {
        // What the Amp tab shows: the link and every reading.
        const QVariantMap a = m_engine.amp();
        QStringList parts;
        for (auto it = a.cbegin(); it != a.cend(); ++it) {
            parts << it.key() + QLatin1Char('=') + it.value().toString();
        }
        qInfo().noquote() << "shot-plan: amp" << parts.join(QLatin1Char(' '));
        // And the KPA1500's, when one is set up.
        const QVariantMap k = m_engine.kpa();
        if (k.value(QStringLiteral("set")).toBool()) {
            QStringList kparts;
            for (auto it = k.cbegin(); it != k.cend(); ++it) {
                kparts << it.key() + QLatin1Char('=') + it.value().toString();
            }
            qInfo().noquote() << "shot-plan: kpa" << kparts.join(QLatin1Char(' '));
        }
    } else if (command == QLatin1String("amptune")) {
        // start: the Amp tab's Tune as confirmed (the tune carrier for the
        // amplifier's tuner); stop: its Stop.
        if (arg == QLatin1String("stop")) {
            m_engine.ampTuneStop();
        } else {
            m_engine.ampTune();
        }
        qInfo().noquote() << "shot-plan: amptune" << arg << "->" << m_engine.amp().value(QStringLiteral("tune")).toString()
                          << m_engine.amp().value(QStringLiteral("result")).toString();
    } else if (command == QLatin1String("tunepower")) {
        // The TX tab's Tune power (put it back after a test).
        m_engine.setTunePower(arg.toInt());
        *delayMs = 800;
    } else if (command == QLatin1String("freedvqsy")) {
        // Another station's request, as FreeDV Reporter passes it on:
        // `freedvqsy CALL MHZ USB|LSB [message]`. Nothing is sent.
        m_engine.freedvQsyReceived(arg, args.value(1).toDouble(), args.value(2), args.mid(3).join(QLatin1Char(' ')));
        *delayMs = 800;
    } else if (command == QLatin1String("freedvheard")) {
        // `freedvheard CALL SNR [minutes ago]`: a report of this station, as
        // another station's rx_report gives it. Nothing is sent.
        m_engine.freedvHeard(arg, args.value(1).toInt(), QDateTime::currentDateTimeUtc().addSecs(-60 * args.value(2).toInt()));
        *delayMs = 300;
    } else if (command == QLatin1String("freedvask")) {
        // `freedvask CALL MHZ`: ask that station to this frequency, as the
        // card's Request QSY (for a second copy of this app, never a
        // stranger). The blocked reason is logged too.
        for (const QVariant& v : m_engine.freedvStations()) {
            const QVariantMap s = v.toMap();
            if (s.value(QStringLiteral("callsign")).toString() == arg
                && std::abs(s.value(QStringLiteral("mhz")).toDouble() - args.value(1).toDouble()) < 0.0005) {
                const QString sid = s.value(QStringLiteral("sid")).toString();
                qInfo().noquote() << "shot-plan: freedvask" << arg << "blocked:" << m_engine.freedvAskBlocked(sid);
                m_engine.freedvAsk(sid);
            }
        }
        *delayMs = 500;
    } else if (command == QLatin1String("freedvtest")) {
        // `freedvtest CALL,MHZ,tx|hears|idle|MINUTES[,MODE] ...` or `clear`:
        // made-up stations on the FreeDV list instead of the real ones (589).
        m_engine.freedvTestStation(QString(), 0.0, QString(), QString());
        for (const QString& one : std::as_const(args)) {
            const QStringList f = one.split(QLatin1Char(','));
            if (f.size() >= 3) {
                m_engine.freedvTestStation(f.at(0), f.at(1).toDouble(), f.at(2), f.value(3, QStringLiteral("RADEV2")));
            }
        }
        *delayMs = 600;
    } else if (command == QLatin1String("freedvlist")) {
        // FreeDV Reporter's stations on all bands, one line each, for a plan
        // that goes where someone is on the air (the list is public).
        m_engine.setFreedvShow(QStringLiteral("all"));
        for (const QVariant& v : m_engine.freedvStations()) {
            const QVariantMap s = v.toMap();
            qInfo().noquote() << "shot-plan: freedv" << s.value(QStringLiteral("callsign")).toString()
                              << QString::number(s.value(QStringLiteral("mhz")).toDouble(), 'f', 4)
                              << s.value(QStringLiteral("mode")).toString()
                              << (s.value(QStringLiteral("tx")).toBool() ? QStringLiteral("tx=now")
                                  : s.contains(QStringLiteral("txAgoMin"))
                                      ? QStringLiteral("tx=%1").arg(s.value(QStringLiteral("txAgoMin")).toInt())
                                      : QStringLiteral("tx=-"))
                              << QStringLiteral("km=%1").arg(s.value(QStringLiteral("km"), -1).toInt());
        }
    } else if (command == QLatin1String("radiostate")) {
        // What the KX3's and the Maestro's keys and knobs act on, in one line,
        // so that a press's effect can be read: "radiostate TAG".
        QVariantMap all = m_engine.maestroState();
        all.remove(QStringLiteral("keys"));
        all.insert(QStringLiteral("kx3"), m_engine.kx3State());
        const QMetaObject* meta = m_engine.metaObject();
        for (const char* name : {"pttLatched", "tuning", "rfPower", "micGainDb", "cwSpeed", "atuStatusText", "locked",
                                 "ritOn", "xitOn", "tuneStep", "frequency", "mode", "lastError"}) {
            if (meta->indexOfProperty(name) >= 0) {
                all.insert(QLatin1String(name), m_engine.property(name));
            }
        }
        qInfo().noquote() << "shot-plan: radiostate" << arg
                          << QJsonDocument(QJsonObject::fromVariantMap(all)).toJson(QJsonDocument::Compact);
        *delayMs = 50;
    } else if (command == QLatin1String("slices")) {
        // Every slice on the radio, the TX slice and the power: what a test
        // left behind.
        for (const QVariant& v : m_engine.slices()) {
            const QVariantMap m = v.toMap();
            qInfo().noquote() << "shot-plan: slice" << m.value(QStringLiteral("letter")).toString()
                              << QString::number(m.value(QStringLiteral("frequency")).toDouble(), 'f', 6)
                              << m.value(QStringLiteral("mode")).toString()
                              << (m.value(QStringLiteral("tx")).toBool() ? "TX" : "")
                              << (m.value(QStringLiteral("active")).toBool() ? "active" : "")
                              << QStringLiteral("pan=%1").arg(m.value(QStringLiteral("panId")).toString())
                              // The radio's own number (for radiostatus slice N ...) and the
                              // filter, which a memory recall changes too (roadmap 153's test).
                              << QStringLiteral("id=%1").arg(m.value(QStringLiteral("id")).toInt())
                              << QStringLiteral("filter=%1..%2").arg(m.value(QStringLiteral("filterLow")).toInt())
                                     .arg(m.value(QStringLiteral("filterHigh")).toInt());
        }
        // This station's panadapters (roadmap 127: an emptied one closes).
        qInfo().noquote() << "shot-plan: panadapters" << m_engine.panCount();
        qInfo() << "shot-plan: RF power" << m_engine.rfPower() << "W, tune power" << m_engine.tunePower()
                << "W, tuning" << m_engine.tuning() << ", transmitting" << m_engine.radioTransmitting();
    } else if (command == QLatin1String("agcstate")) {
        // Auto AGC-T as the AGC panel shows it, the AGC, AGC-T and RX antenna.
        const QVariantMap a = m_engine.agcAuto();
        QStringList parts;
        for (auto it = a.cbegin(); it != a.cend(); ++it) {
            parts << it.key() + QLatin1Char('=') + it.value().toString();
        }
        qInfo().noquote() << "shot-plan: agc" << m_engine.agcMode() << "AGC-T" << m_engine.agcThreshold()
                          << "rx" << m_engine.rxAntenna() << "of" << m_engine.rxAntennas().join(QLatin1Char(','))
                          << "|" << parts.join(QLatin1String(" | "));
    } else if (command == QLatin1String("agct")) {
        // AGC-T as by the slider (by hand: Auto's values for the band and
        // mode let go), to put a test's value back.
        m_engine.setAgcThreshold(arg.toInt());
        qInfo() << "shot-plan: AGC-T" << arg;
    } else if (command == QLatin1String("agcfollow")) {
        m_engine.setAgcFollow(arg == QLatin1String("on"));
        qInfo() << "shot-plan: follow the noise" << arg;
    } else if (command == QLatin1String("sstvfeed")) {
        // sstvfeed MODE: a test card in that SSTV mode into the decoder.
        m_engine.testSstvFeed(arg);
        *delayMs = 500;
    } else if (command == QLatin1String("sstvsend")) {
        // sstvsend FILE MODE [TEXT...]: a picture sent as the Send slots do.
        m_engine.sstvSend(arg, args.value(1), args.mid(2).join(QLatin1Char(' ')));
        *delayMs = 500;
    } else if (command == QLatin1String("sstvslot")) {
        // sstvslot N FILE [NAME]: a Send slot's picture (N from 1) and name.
        const int slot = arg.toInt() - 1;
        m_engine.setSstvSlotPicture(slot, QUrl::fromLocalFile(args.value(1)));
        if (args.size() > 2) {
            m_engine.setSstvSlotName(slot, args.mid(2).join(QLatin1Char(' ')));
        }
        *delayMs = 500;
    } else if (command == QLatin1String("sstvtxmode")) {
        m_engine.setSstvTxMode(arg);
        *delayMs = 300;
    } else if (command == QLatin1String("sstvstop")) {
        m_engine.sstvTxStop();
        *delayMs = 500;
    } else if (command == QLatin1String("sstvlock")) {
        // sstvlock MODE | auto: the Digi tab's SSTV mode choice.
        m_engine.setSstvLock(arg == QLatin1String("auto") ? QString() : arg);
        *delayMs = 300;
    } else if (command == QLatin1String("sstv")) {
        const QVariantMap s = m_engine.sstv();
        qInfo().noquote() << "shot-plan: sstv active" << s.value(QStringLiteral("active")).toBool()
                          << "running" << s.value(QStringLiteral("running")).toBool()
                          << "receiving" << s.value(QStringLiteral("receiving")).toBool()
                          << "mode" << s.value(QStringLiteral("modeId")).toString()
                          << "line" << s.value(QStringLiteral("line")).toInt() << "/" << s.value(QStringLiteral("lines")).toInt()
                          << "offset" << s.value(QStringLiteral("offsetHz")).toInt()
                          << "pictures" << m_engine.sstvGallery().size();
    } else if (command == QLatin1String("kiwiadd") || command == QLatin1String("kiwiremove")) {
        // kiwiadd NAME ADDRESS / kiwiremove NAME: a saved KiwiSDR receiver
        // for a picture (roadmap 50), taken out again by the same plan.
        if (command == QLatin1String("kiwiadd")) {
            m_engine.addKiwiReceiver(arg, args.value(1));
        } else {
            const QVariantList list = m_engine.kiwiReceivers();
            for (int i = list.size() - 1; i >= 0; --i) {
                if (list.at(i).toMap().value(QStringLiteral("name")).toString() == arg) {
                    m_engine.removeKiwiReceiver(i);
                }
            }
        }
        *delayMs = 500;
    } else if (command == QLatin1String("sleeptimer")) {
        // sleeptimer MS: roadmap 341's timer, in ms for a test (0 off).
        m_engine.setSleepTimerMs(arg.toLongLong());
        *delayMs = 300;
    } else if (command == QLatin1String("rxant")) {
        m_engine.setRxAntenna(arg);
        qInfo() << "shot-plan: RX antenna" << arg;
        *delayMs = 800;
    } else if (command == QLatin1String("waittx") || command == QLatin1String("waitcall")
               || command == QLatin1String("waitover")) {
        // At most MS: waittx until this app's text has gone out; waitcall
        // until the received text holds a call (after DE, or twice) and has
        // stopped coming, the call becoming the one worked; waitover until the other station's
        // over ends (K, KN, SK or BK after our last [TX] line, then 1.5 s
        // with nothing new). Sets the condition "?" and "!" lines read.
        if (!m_waiting) {
            m_waiting = true;
            m_waitClock.start();
            m_growthClock.start();
            m_lastTextLen = m_engine.rttyDecodedText().size();
        }
        const QString text = m_engine.rttyDecodedText();
        if (text.size() != m_lastTextLen) {
            m_lastTextLen = text.size();
            m_growthClock.restart();
        }
        bool done = false;
        QString what;
        if (command == QLatin1String("waittx")) {
            done = !m_engine.textTransmitting();
        } else if (command == QLatin1String("waitcall")) {
            // Once the caller's over has ended (1.5 s with nothing new): a
            // call read half way ("OH2XY" of OH2XYZ) is not taken.
            // "waitcall MS cq": only a station calling CQ (its over holds
            // CQ), not one already in a QSO.
            const qsizetype tx = text.lastIndexOf(QLatin1String("[TX]"));
            const QString since = tx < 0 ? text : text.mid(tx);
            const bool cqOk = args.value(1) != QLatin1String("cq")
                || since.contains(QRegularExpression(QStringLiteral("\\bCQ\\b"), QRegularExpression::CaseInsensitiveOption));
            const QStringList calls = m_engine.textCalls();
            if (!calls.isEmpty() && cqOk && m_growthClock.elapsed() >= 1500) {
                done = true;
                what = calls.first();
                m_engine.setWorkedCall(what);
            }
        } else {
            const qsizetype tx = text.lastIndexOf(QLatin1String("[TX]"));
            const qsizetype lineEnd = tx < 0 ? 0 : text.indexOf(QLatin1Char('\n'), tx);
            const QString heard = lineEnd < 0 ? QString() : text.mid(lineEnd + 1).trimmed();
            // PSK operators type in lower case ("pse k").
            static const QRegularExpression over(QStringLiteral("(^|\\s)(K|KN|SK|BK|PSE K)$"), QRegularExpression::CaseInsensitiveOption);
            done = heard.size() >= 6 && over.match(heard).hasMatch() && m_growthClock.elapsed() >= 1500;
            what = heard.right(80);
        }
        if (done) {
            m_waiting = false;
            // waittx leaves the condition as the last call / over wait set it.
            if (command != QLatin1String("waittx")) {
                m_condition = true;
            }
            qInfo().noquote() << QStringLiteral("shot-plan: %1 done after %2 s %3").arg(command).arg(m_waitClock.elapsed() / 1000.0, 0, 'f', 1).arg(what);
            *delayMs = 300;
            return;
        }
        if (m_waitClock.elapsed() >= arg.toInt()) {
            m_waiting = false;
            if (command != QLatin1String("waittx")) {
                m_condition = false;
            }
            qInfo().noquote() << QStringLiteral("shot-plan: %1 timed out after %2 s").arg(command).arg(m_waitClock.elapsed() / 1000.0, 0, 'f', 1);
            *delayMs = 100;
            return;
        }
        --m_next;  // this line again
        *delayMs = 250;
    } else if (command == QLatin1String("ready")) {
        // Until connected with a slice (at most 30 s): a slow connect left a
        // fixed wait short and the plan's first commands went to no slice.
        if (m_engine.connectionState() != QLatin1String("connected") || m_engine.activeSliceId() < 0
            || m_engine.frequencyMhz() <= 0.0) {
            if (++m_readyTries <= 60) {
                --m_next;  // this line again
                *delayMs = 500;
                return;
            }
            qWarning() << "shot-plan: not ready after 30 s";
            m_failed = true;
        }
        m_readyTries = 0;
        *delayMs = 4000;  // the display fills
    } else if (command == QLatin1String("setup")) {
        const int eq = arg.indexOf(QLatin1Char('='));
        if (eq > 0) {
            m_engine.setRadioSetup(arg.left(eq), arg.mid(eq + 1));
        }
        *delayMs = 1000;
    } else if (command == QLatin1String("cwtune")) {
        // cwtune on|off|read [SECONDS]: the CW tuning indicator (238); read
        // logs its reading four times a second.
        const QString what = args.value(0);
        if (what == QLatin1String("read")) {
            const int ticks = std::max(1, args.value(1, QStringLiteral("4")).toInt()) * 4;
            for (int i = 0; i < ticks; ++i) {
                QTimer::singleShot(i * 250, this, [this] {
                    const QVariantMap now = m_engine.cwTuneNow();
                    qInfo().noquote() << "shot-plan: cwtune" << QString::number(m_engine.frequencyMhz(), 'f', 6)
                                      << (now.value(QStringLiteral("signal")).toBool()
                                              ? now.value(QStringLiteral("hz")).toString() + QStringLiteral(" Hz")
                                              : QStringLiteral("no signal"));
                });
            }
            *delayMs = ticks * 250 + 100;
        } else {
            m_engine.setCwTune(what != QLatin1String("off"));
            *delayMs = 300;
        }
    } else if (command == QLatin1String("freedvhears")) {
        // freedvhears SECONDS: how many stations transmit and hear someone,
        // once a second, and the call and frequency of those that hear (570).
        const int ticks = std::max(1, arg.toInt());
        for (int i = 0; i < ticks; ++i) {
            QTimer::singleShot(i * 1000, this, [this] {
                int tx = 0;
                QStringList hears;
                const QVariantList rows = m_engine.freedvStations();
                for (const QVariant& r : rows) {
                    const QVariantMap m = r.toMap();
                    tx += m.value(QStringLiteral("tx")).toBool() ? 1 : 0;
                    if (m.value(QStringLiteral("hears")).toBool()) {
                        hears << m.value(QStringLiteral("callsign")).toString() + QLatin1Char('@') + QString::number(m.value(QStringLiteral("mhz")).toDouble(), 'f', 4);
                    }
                }
                qInfo().noquote() << "shot-plan: freedvhears" << rows.size() << "stations," << tx << "transmit, hear:" << hears.join(QLatin1Char(' '));
            });
        }
        *delayMs = ticks * 1000 + 100;
    } else if (command == QLatin1String("radevoice")) {
        // radevoice LOWCUT BASS TREBLE: RADE's microphone shaping (571);
        // miclevel after it reads the level that reaches the encoder.
        m_engine.setRadeVoice(QStringLiteral("lowCut"), args.value(0).toInt());
        m_engine.setRadeVoice(QStringLiteral("bass"), args.value(1).toInt());
        m_engine.setRadeVoice(QStringLiteral("treble"), args.value(2).toInt());
        *delayMs = 1500;
    } else if (command == QLatin1String("miclevel")) {
        qInfo().noquote() << "shot-plan: miclevel" << QString::number(m_engine.micLevelDbfs(), 'f', 1) << "dBFS, peak"
                          << QString::number(m_engine.micPeakDbfs(), 'f', 1) << "dBFS";
    } else if (command == QLatin1String("callspad")) {
        // callspad on|off [JSON]: the calls pad and what it holds.
        m_engine.setCallsPad(args.value(0) != QLatin1String("off"));
        if (args.size() > 1) {
            m_engine.setScratchCalls(args.mid(1).join(QLatin1Char(' ')));
        }
        *delayMs = 300;
    } else if (command == QLatin1String("clipboard")) {
        // clipboard TEXT: the clipboard's text, as if copied in another app
        // (roadmap 266's Paste in the logbook fields).
        QGuiApplication::clipboard()->setText(args.join(QLatin1Char(' ')));
        qInfo().noquote() << "shot-plan: clipboard set," << args.join(QLatin1Char(' ')).size() << "characters";
        *delayMs = 100;
    } else if (command == QLatin1String("clipboardfile")) {
        // clipboardfile PATH: a file's text on the clipboard, tabs and line
        // breaks kept (a table copied from a web page: roadmap 274's
        // pota.app Hunter Log).
        QFile file(arg);
        if (file.open(QIODevice::ReadOnly)) {
            const QString text = QString::fromUtf8(file.readAll());
            QGuiApplication::clipboard()->setText(text);
            qInfo().noquote() << "shot-plan: clipboard set from" << arg << "," << text.size() << "characters";
        } else {
            qInfo().noquote() << "shot-plan: clipboardfile: cannot read" << arg;
        }
        *delayMs = 100;
    } else if (command == QLatin1String("huntedcsv")) {
        // huntedcsv PATH: Import Hunted Parks with this file, as if picked
        // (roadmap 305; the system's file picker cannot be driven here).
        qInfo().noquote() << "shot-plan: huntedcsv:" << m_engine.importHuntedParks(QUrl::fromLocalFile(arg));
        *delayMs = 500;
    } else if (command == QLatin1String("radiomsg")) {
        // radiomsg SEVERITY TEXT: a radio M message (0 info, 1 warning, 2 error).
        m_engine.injectRadioMessage(arg.toInt(), args.mid(1).join(QLatin1Char(' ')));
        *delayMs = 300;
    } else if (command == QLatin1String("radiostatus")) {
        // A radio status line for a device the test radio lacks (a PGXL).
        m_engine.injectRadioStatus(args.join(QLatin1Char(' ')));
        *delayMs = 300;
    } else if (command == QLatin1String("disconnect")) {
        // As the top row's Disconnect: back to the Connect page.
        m_engine.disconnectRadio(QStringLiteral("a shot plan's disconnect"));
        *delayMs = 2000;
    } else if (command == QLatin1String("connect")) {
        // connect ADDRESS: as a tap on a saved radio's card, after a disconnect.
        m_engine.connectToAddress(arg);
        *delayMs = 1000;
    } else if (command == QLatin1String("smartlink")) {
        // As a tap on the Connect page's SmartLink radio I.
        m_engine.connectSmartLinkRadio(arg.toInt());
        *delayMs = 500;
    } else if (command == QLatin1String("smartlinktest")) {
        // own | new | away | clear: a made-up SmartLink radio on the page.
        m_engine.testSmartLink(arg);
        *delayMs = 800;
    } else if (command == QLatin1String("smartlinkstar")) {
        // As a tap on the first SmartLink radio's ☆.
        m_engine.toggleSmartLinkFavourite(0);
        *delayMs = 600;
    } else if (command == QLatin1String("netchange")) {
        m_engine.testNetworkChange();
        *delayMs = 500;
    } else if (command == QLatin1String("rxfail")) {
        // N: receive opened again with its next N opens failing (357).
        m_engine.testReceiveFailures(arg.toInt());
        *delayMs = 500;
    } else if (command == QLatin1String("dsp")) {
        // dsp KEY on|off: a DSP kind on the active slice, as the chooser
        // sets it (NRL, ANFL ...: the flags row at its fullest).
        m_engine.setDsp(arg.toUpper(), args.value(1) != QLatin1String("off"));
        qInfo().noquote() << "shot-plan: dsp" << arg.toUpper() << args.value(1);
        *delayMs = 400;
    } else if (command == QLatin1String("clientnr")) {
        // KEY: NR2 / NR4 / RN2 / NNR on (the others off), off: none (381).
        m_engine.testClientNr(arg.toUpper());
        qInfo().noquote() << "shot-plan: clientnr" << arg;
        *delayMs = 500;
    } else if (command == QLatin1String("txeq")) {
        // The transmit EQ as the app holds it (356: does a Mic profile load
        // reach the app's EQ?).
        QStringList bands;
        for (const QVariant& v : m_engine.eqTxBands()) {
            bands << v.toString();
        }
        qInfo().noquote() << "shot-plan: txeq" << (m_engine.eqTxEnabled() ? "on" : "off") << bands.join(QLatin1Char(' '));
        // and the receive EQ beside it (471: Flat on either side)
        QStringList rxBands;
        for (const QVariant& v : m_engine.eqRxBands()) {
            rxBands << v.toString();
        }
        qInfo().noquote() << "shot-plan: rxeq" << (m_engine.eqRxEnabled() ? "on" : "off") << rxBands.join(QLatin1Char(' '));
    } else if (command == QLatin1String("prop")) {
        // prop NAME PROPERTY: the property of every visible control so named
        // (471: does a slider's value follow its model after a drag?).
        const QString name = args.value(0);
        const QByteArray property = args.value(1).toUtf8();
        for (QObject* root : roots()) {
            for (QObject* o : findNamed(root, name)) {
                auto* item = qobject_cast<QQuickItem*>(o);
                if (item && seen(item)) {
                    qInfo().noquote() << "shot-plan: prop" << name << args.value(1) << "=" << item->property(property.constData()).toString();
                }
            }
        }
        *delayMs = 100;
    } else if (command == QLatin1String("layoutimport")) {
        // PATH: a layout file in, as Import… does with a picked file (344).
        auto* ws = qobject_cast<MobileWorkspace*>(m_engine.workspace());
        const QVariantMap r = ws ? ws->importLayout(QUrl::fromLocalFile(arg)) : QVariantMap{};
        qInfo().noquote() << "shot-plan: layoutimport" << arg << "-> ok" << r.value(QStringLiteral("ok")).toBool()
                          << r.value(QStringLiteral("name")).toString() << r.value(QStringLiteral("id")).toString()
                          << r.value(QStringLiteral("error")).toString();
        *delayMs = 800;
    } else if (command == QLatin1String("midiaction")) {
        // ID [VALUE]: a MIDI control's action as the controller fires it
        // (358), then the slice's DSP kinds on / off.
        m_engine.testMidiAction(arg, args.value(1, QStringLiteral("1")).toFloat());
        *delayMs = 800;
        QTimer::singleShot(700, this, [this, arg] {
            QStringList on;
            for (const QString& k : m_engine.dspKeys()) {
                on << k + (m_engine.dspOn(k) ? QStringLiteral("=on") : QStringLiteral("=off"));
            }
            qInfo().noquote() << "shot-plan: midiaction" << arg << "->" << on.join(QLatin1Char(' '));
        });
    } else if (command == QLatin1String("midisweep")) {
        // ID FROM TO STEPMS: a fader moved, the action fired at every value
        // from FROM to TO, one each STEPMS (roadmap 458's crossfader sweep).
        const QString id = args.value(0);
        const int from = args.value(1).toInt(), to = args.value(2).toInt();
        const int step = std::max(1, args.value(3, QStringLiteral("18")).toInt());
        const int dir = to >= from ? 1 : -1;
        const int n = std::abs(to - from) + 1;
        for (int i = 0; i < n; ++i) {
            const int v = from + dir * i;
            QTimer::singleShot(i * step, this, [this, id, v] { m_engine.testMidiAction(id, float(v)); });
        }
        qInfo().noquote() << "shot-plan: midisweep" << id << from << "->" << to << "in" << n * step << "ms";
        *delayMs = n * step + 500;
    } else if (command == QLatin1String("netdrop")) {
        m_engine.testNetworkDrop();
        *delayMs = 500;
    } else if (command == QLatin1String("slicerecovery")) {
        m_engine.testSliceRecovery();
        *delayMs = 4000;
    } else {
        handled = false;
    }
    // MSVC takes 128 nested blocks and each else-if is one (C1061): the
    // commands go on in a second chain (the Windows build, roadmap 401).
    if (handled) {
        return;
    }
    if (command == QLatin1String("alert")) {
        // alert CALL MHZ MODE WHY...: an alert on that station comes up.
        m_engine.testAlertOn(arg, args.value(1).toDouble(), args.value(2), args.mid(3).join(QLatin1Char(' ')));
        *delayMs = 800;
    } else if (command == QLatin1String("pencil")) {
        // pencil X,Y[,DX]: an Apple Pencil's tap at X,Y (fractions of the
        // window), or its drag from there by DX, as iOS gives them: the
        // stylus's own events, no mouse's beside them (roadmap 587).
        static QPointingDevice* const pen = [] {
            auto* d = new QPointingDevice(QStringLiteral("test pencil"), 587, QInputDevice::DeviceType::Stylus,
                                          QPointingDevice::PointerType::Pen,
                                          QInputDevice::Capability::Position | QInputDevice::Capability::Pressure, 1, 0,
                                          QString(), QPointingDeviceUniqueId(), qApp);
            QWindowSystemInterface::registerInputDevice(d);
            return d;
        }();
        QWindowSystemInterfacePrivate::TabletEvent::setPlatformSynthesizesMouse(false);
        const QStringList parts = arg.split(QLatin1Char(','));
        if (window && parts.size() >= 2) {
            const QPointF from(parts.at(0).toDouble() * window->width(), parts.at(1).toDouble() * window->height());
            const double dx = parts.value(2).toDouble() * window->width();
            const int steps = dx == 0.0 ? 0 : 12;
            const auto send = [window](QPointF p, bool down) {
                const qreal dpr = window->devicePixelRatio();
                QWindowSystemInterface::handleTabletEvent(window, pen, p * dpr, QPointF(window->mapToGlobal(p)) * dpr,
                                                          down ? Qt::LeftButton : Qt::NoButton, down ? 0.5 : 0.0, 0, 0, 0, 0, 0);
                QWindowSystemInterface::flushWindowSystemEvents();
            };
            send(from, true);
            for (int i = 1; i <= steps; ++i) {
                QTimer::singleShot(i * 40, this, [send, from, dx, i] { send(from + QPointF(dx * i / 12.0, 0), true); });
            }
            QTimer::singleShot(steps * 40 + 60, this, [send, from, dx] { send(from + QPointF(dx, 0), false); });
            qInfo().noquote() << "shot-plan: pencil" << arg << "view" << m_engine.panCenterMhz() << "dial" << m_engine.frequencyMhz();
            *delayMs = steps * 40 + 1200;
        }
    } else if (command == QLatin1String("losttest")) {
        // losttest MHZ MODE: the slice the session has when it is lost next
        // (roadmap 235: a loss after which the radio's memory gives another).
        m_engine.testLostSlice(arg.toDouble(), args.value(1));
        *delayMs = 100;
    } else if (command == QLatin1String("reconnect")) {
        // reconnect ADDRESS: a connect by hand, as the Connect page's card.
        m_engine.connectToAddress(arg);
        *delayMs = 1000;
    } else if (command == QLatin1String("dxconnect")) {
        m_engine.testDxConnect(arg.section(QLatin1Char(':'), 0, 0), quint16(arg.section(QLatin1Char(':'), 1).toUInt()));
        *delayMs = 500;
    } else if (command == QLatin1String("dxoff")) {
        m_engine.disconnectDxCluster();
        *delayMs = 500;
    } else if (command == QLatin1String("dxstate")) {
        const QVariantMap dx = m_engine.dxCluster();
        qInfo().noquote() << "shot-plan: dx" << dx.value(QStringLiteral("state")).toString() << "|"
                          << dx.value(QStringLiteral("error")).toString();
        *delayMs = 100;
    } else if (command == QLatin1String("setupget")) {
        // KEY,...: what Radio Setup shows for those keys now (radioSetup()).
        const QVariantMap d = m_engine.radioSetup();
        QStringList shown;
        for (const QString& key : arg.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            shown << key + QLatin1Char('=') + d.value(key).toString();
        }
        qInfo().noquote() << "shot-plan: setupget" << shown.join(QLatin1Char(' '));
        *delayMs = 100;
    } else if (command == QLatin1String("tapname") || command == QLatin1String("showname")
               || command == QLatin1String("holdname") || command == QLatin1String("taptext")
               || command == QLatin1String("rightname")
               || command == QLatin1String("dragname")) {
        // A finger on the named control's middle, through the window system
        // (click only emits its clicked): whatever covers it, a popup's
        // press-outside close included, acts as for a user. showname only
        // scrolls it into view; holdname keeps the finger down 1.2 s (a
        // press and hold), or MS given last (holdname bigExit 300: shorter
        // than Exit's hold); rightname is a click of the mouse's right
        // button. NAME@TEXT: of the controls so named, the one
        // showing TEXT (the step buttons share a name); taptext TEXT: the
        // control showing TEXT, for one with no name (− written as -).
        auto shows = [](const QQuickItem* item, const QString& text) {
            return item->property("text").toString().replace(QChar(0x2212), QLatin1Char('-')) == text;
        };
        // dragname NAME FX,FY DX,DY MS [mouse]: a finger (or the mouse) put
        // down at FX,FY of the named control (0.5,0.5 its middle), moved
        // DX,DY window pixels in MS ms and lifted; 0,0 is a tap at that
        // point (a slider's track, roadmap 101). showname also prints the
        // control's value when it has one.
        const bool byText = command == QLatin1String("taptext");
        const bool drag = command == QLatin1String("dragname");
        const QString name = byText ? QString() : arg.section(QLatin1Char('@'), 0, 0);
        QStringList words = drag ? QStringList{arg} : args;
        const QStringList dragAt = args.value(1).split(QLatin1Char(','));
        const QStringList dragBy = args.value(2).split(QLatin1Char(','));
        const int dragMs = std::max(0, args.value(3).toInt());
        const bool dragMouse = args.value(4) == QLatin1String("mouse");
        // TEXT or NAME, then >X: only right of X (the TX tab, not the TX
        // tag); ~X,Y: of the matches, the one nearest to X,Y (window pixels;
        // a slice's chip among the chips).
        qreal minX = -1;
        QPointF near(-1, -1);
        int holdMs = 1200;
        // holdname NAME MS go: the plan goes on while the finger is down.
        const bool holdGo = command == QLatin1String("holdname") && words.size() > 1 && words.constLast() == QLatin1String("go");
        if (holdGo) {
            words.removeLast();
        }
        if (command == QLatin1String("holdname") && words.size() > 1) {
            bool ok = false;
            const int ms = words.constLast().toInt(&ok);
            if (ok && ms > 0) {
                holdMs = ms;
                words.removeLast();
            }
        }
        while (words.size() > 1
               && (words.constLast().startsWith(QLatin1Char('>')) || words.constLast().startsWith(QLatin1Char('~')))) {
            const QString w = words.takeLast();
            if (w.startsWith(QLatin1Char('>'))) {
                minX = w.mid(1).toDouble();
            } else {
                const QStringList xy = w.mid(1).split(QLatin1Char(','));
                near = QPointF(xy.value(0).toDouble(), xy.value(1).toDouble());
            }
        }
        // NAME@A_B: the text "A B" (the words end at a space).
        const QString text = byText ? words.join(QLatin1Char(' '))
                                    : arg.section(QLatin1Char('@'), 1).replace(QLatin1Char('_'), QLatin1Char(' '));
        auto rightOf = [minX](const QQuickItem* item) {
            return minX < 0 || item->mapToScene(QPointF(item->width() / 2.0, 0)).x() >= minX;
        };
        QQuickItem* target = nullptr;
        for (QObject* root : roots()) {
            QList<QObject*> candidates = byText ? allObjects(root) : findNamed(root, name);
            if (!byText && !text.isEmpty()) {
                // Inside the named one too: controlsTabs@TX is the TX tab.
                for (QObject* named : findNamed(root, name)) {
                    if (auto* item = qobject_cast<QQuickItem*>(named)) {
                        std::function<void(QQuickItem*)> walk = [&](QQuickItem* i) {
                            for (QQuickItem* child : i->childItems()) {
                                candidates << child;
                                walk(child);
                            }
                        };
                        walk(item);
                    }
                }
            }
            for (QObject* o : candidates) {
                auto* item = qobject_cast<QQuickItem*>(o);
                if (item && (byText || !text.isEmpty() ? seen(item) : item->isVisible()) && (text.isEmpty() || shows(item, text))
                    && rightOf(item)) {
                    if (near.x() >= 0 && target) {
                        const QPointF a = item->mapToScene(QPointF(item->width() / 2.0, item->height() / 2.0)) - near;
                        const QPointF b = target->mapToScene(QPointF(target->width() / 2.0, target->height() / 2.0)) - near;
                        if (QPointF::dotProduct(a, a) >= QPointF::dotProduct(b, b)) {
                            continue;
                        }
                    }
                    target = item;
                }
            }
        }
        // The window itself (dragname window FX,FY DX,DY MS): a gesture on
        // whatever lies there, the panadapter's drags in the demo video.
        if (!target && !byText && name == QLatin1String("window") && window) {
            target = window->contentItem();
        }
        // Below or above its scrolling panel's view (or the window), as a
        // user would: scrolled into view first. A point still off the window
        // is not tapped (it would land on whatever is there).
        for (QQuickItem* up = target ? target->parentItem() : nullptr; up; up = up->parentItem()) {
            if (up->inherits("QQuickFlickable")) {
                auto* content = qvariant_cast<QQuickItem*>(up->property("contentItem"));
                if (content) {
                    const qreal y = target->mapToItem(content, QPointF(0, 0)).y();
                    const qreal view = up->height();
                    const qreal top = up->property("contentY").toReal();
                    if (y < top || y + target->height() > top + view) {
                        const qreal maxY = std::max<qreal>(0, up->property("contentHeight").toReal() - view);
                        up->setProperty("contentY", std::clamp<qreal>(y - (view - target->height()) / 2.0, 0, maxY));
                        QCoreApplication::processEvents();
                    }
                }
                break;
            }
        }
        if (window && target && command == QLatin1String("showname")) {
            const QPointF p = target->mapToScene(QPointF(0, 0));
            const QVariant value = target->property("value");
            qInfo().noquote() << QStringLiteral("shot-plan: show %1 at %2,%3%4").arg(arg).arg(qRound(p.x())).arg(qRound(p.y()))
                                     .arg(value.isValid() ? QStringLiteral(" value %1").arg(value.toString()) : QString());
            return;
        }
        if (window && target && drag) {
            const QPointF p = target->mapToScene(QPointF(target->width() * dragAt.value(0, QStringLiteral("0.5")).toDouble(),
                                                         target->height() * dragAt.value(1, QStringLiteral("0.5")).toDouble()));
            const QPointF by(dragBy.value(0).toDouble(), dragBy.value(1).toDouble());
            if (p.x() < 0 || p.y() < 0 || p.x() >= window->width() || p.y() >= window->height()) {
                qWarning().noquote() << QStringLiteral("shot-plan: %1 is off the window: not dragged").arg(arg);
                m_failed = true;
                return;
            }
            qInfo().noquote() << QStringLiteral("shot-plan: drag %1 from %2,%3 by %4,%5 in %6 ms (%7), value %8")
                                     .arg(arg).arg(qRound(p.x())).arg(qRound(p.y())).arg(by.x()).arg(by.y()).arg(dragMs)
                                     .arg(dragMouse ? QStringLiteral("mouse") : QStringLiteral("finger"))
                                     .arg(target->property("value").toString());
            // Steps 16 ms apart, as a display's frames: the page's flick and
            // the slider's drag see a finger's pace, not one jump.
            const int steps = std::max(1, dragMs / 16);
            QPointer<QQuickWindow> w(window);
            auto at = [w, dragMouse](const QPointF& q, int phase) {
                if (!w) {
                    return;
                }
                if (dragMouse) {
                    const QPointF g = w->mapToGlobal(q);
                    nativeMouse(w, q, g, phase == 2 ? Qt::NoButton : Qt::LeftButton, phase == 1 ? Qt::NoButton : Qt::LeftButton,
                                phase == 0 ? QEvent::MouseButtonPress : phase == 1 ? QEvent::MouseMove : QEvent::MouseButtonRelease);
                    QWindowSystemInterface::flushWindowSystemEvents();
                } else {
                    nativeTouch(w, q, phase == 0 ? QEventPoint::State::Pressed
                                      : phase == 1 ? QEventPoint::State::Updated : QEventPoint::State::Released);
                }
            };
            at(p, 0);
            for (int i = 1; i <= steps; ++i) {
                const QPointF q = p + by * (qreal(i) / steps);
                QTimer::singleShot(16 * i, [at, q, i, steps] { at(q, 1); });
            }
            QPointer<QQuickItem> t(target);
            const QString what = arg;
            QTimer::singleShot(16 * steps + 16, [at, p, by, t, what] {
                at(p + by, 2);
                QTimer::singleShot(200, [t, what] {
                    if (t) {
                        // Where it is now: moved when the page scrolled.
                        const QPointF at = t->mapToScene(QPointF(0, 0));
                        qInfo().noquote() << QStringLiteral("shot-plan: dragged %1, value %2, now at %3,%4")
                                                 .arg(what, t->property("value").toString())
                                                 .arg(qRound(at.x())).arg(qRound(at.y()));
                    }
                });
            });
            *delayMs = std::max(*delayMs, 16 * steps + 600);
            return;
        }
        if (window && target) {
            const QPointF p = target->mapToScene(QPointF(target->width() / 2.0, target->height() / 2.0));
            if (p.x() < 0 || p.y() < 0 || p.x() >= window->width() || p.y() >= window->height()) {
                qWarning().noquote() << QStringLiteral("shot-plan: %1 is off the window at %2,%3: not tapped")
                                            .arg(arg).arg(qRound(p.x())).arg(qRound(p.y()));
                m_failed = true;
                return;
            }
            const QPointF g = window->mapToGlobal(p);
            qInfo().noquote() << QStringLiteral("shot-plan: %1 %2 at %3,%4").arg(command == QLatin1String("holdname") ? QStringLiteral("hold") : command == QLatin1String("rightname") ? QStringLiteral("right click") : QStringLiteral("tap"), arg).arg(qRound(p.x())).arg(qRound(p.y()));
            if (command == QLatin1String("rightname")) {
                nativeMouse(window, p, g, Qt::RightButton, Qt::RightButton, QEvent::MouseButtonPress);
                nativeMouse(window, p, g, Qt::NoButton, Qt::RightButton, QEvent::MouseButtonRelease);
                QWindowSystemInterface::flushWindowSystemEvents();
                return;
            }
            nativeMouse(window, p, g, Qt::LeftButton, Qt::LeftButton, QEvent::MouseButtonPress);
            QWindowSystemInterface::flushWindowSystemEvents();
            if (command == QLatin1String("holdname")) {
                QPointer<QQuickWindow> w(window);
                QTimer::singleShot(holdMs, [w, p, g] {
                    if (w) {
                        nativeMouse(w, p, g, Qt::NoButton, Qt::LeftButton, QEvent::MouseButtonRelease);
                        QWindowSystemInterface::flushWindowSystemEvents();
                    }
                });
                *delayMs = holdGo ? 300 : std::max(*delayMs, holdMs + 400);
                return;
            }
            nativeMouse(window, p, g, Qt::NoButton, Qt::LeftButton, QEvent::MouseButtonRelease);
            QWindowSystemInterface::flushWindowSystemEvents();
        } else {
            qWarning() << "shot-plan: no visible" << arg;
            m_failed = true;
        }
    } else if (command == QLatin1String("click")) {
        bool clicked = false;
        for (QObject* root : roots()) {
            for (QObject* button : findNamed(root, arg)) {
                const auto* item = qobject_cast<QQuickItem*>(button);
                if (item && item->isVisible()) {
                    QMetaObject::invokeMethod(button, "clicked");
                    clicked = true;
                }
            }
        }
        if (!clicked) {
            qWarning() << "shot-plan: no visible" << arg;
        }
    } else if (command == QLatin1String("span")) {
        // The pan this many kHz wide, centred on the slice: a plan's
        // frequencies then land where it expects (the radio keeps each
        // client's last zoom, 3 kHz one run, 200 the next).
        if (m_engine.panBandwidthMhz() > 0.0) {
            m_engine.zoom(arg.toDouble() / 1000.0 / m_engine.panBandwidthMhz());
        }
        *delayMs = 2000;
    } else if (command == QLatin1String("a11y") || command == QLatin1String("a11ypress")
               || command == QLatin1String("a11yinc") || command == QLatin1String("a11ydec")) {
        // What a screen reader is given: a11y on turns accessibility on (the
        // controls name themselves only then); a11y logs every element in
        // view with its role and name, and the buttons without a name;
        // a11ypress NAME does the named element's press action, as a
        // VoiceOver or TalkBack double tap.
        // A name can have spaces: the rest of the line.
        const QString name = args.join(QLatin1Char(' '));
        if (name == QLatin1String("on")) {
            QAccessible::setActive(true);
            // What a screen reader would say on its own (an announcement:
            // the layout editor's steps), in the log for the plan to read.
            static bool installed = false;
            if (!installed) {
                installed = true;
                s_previousA11yHandler = QAccessible::installUpdateHandler(logA11yUpdate);
            }
            *delayMs = 1000;
            return;
        }
        QList<QAccessibleInterface*> found;
        int named = 0;
        int unnamed = 0;
        const std::function<void(QAccessibleInterface*, int)> walk = [&](QAccessibleInterface* a, int depth) {
            if (!a || !a->isValid() || depth > 60 || a->state().invisible) {
                return;
            }
            // A password field gives no name (Qt's choice); its description
            // (the placeholder) says what it is.
            const QString text = a->state().passwordEdit && a->text(QAccessible::Name).isEmpty()
                ? a->text(QAccessible::Description) : a->text(QAccessible::Name);
            const QAccessible::Role role = a->role();
            const bool actionable = role == QAccessible::Button || role == QAccessible::CheckBox
                || role == QAccessible::RadioButton || role == QAccessible::Slider || role == QAccessible::ComboBox
                || role == QAccessible::EditableText || role == QAccessible::MenuItem || role == QAccessible::PageTab;
            if (command != QLatin1String("a11y")) {
                if (a->text(QAccessible::Name) == name) {
                    found << a;
                }
            } else if (actionable || !text.isEmpty()) {
                const QRect r = a->rect();
                if (actionable && text.trimmed().isEmpty()) {
                    ++unnamed;
                } else if (actionable) {
                    ++named;
                }
                const QString description = a->text(QAccessible::Description);
                const QString value = a->valueInterface() ? a->valueInterface()->currentValue().toString() : QString();
                qInfo().noquote() << QStringLiteral("shot-plan: a11y %1 %2 \"%3\" at %4,%5 %6x%7%8%9")
                                         .arg(actionable && text.trimmed().isEmpty() ? QStringLiteral("UNNAMED") : QStringLiteral("-"))
                                         .arg(int(role), 0, 16).arg(text).arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height())
                                         .arg(value.isEmpty() ? QString() : QStringLiteral(" value %1").arg(value))
                                         .arg(description.isEmpty() ? QString() : QStringLiteral(" description \"%1\"").arg(description));
            }
            for (int i = 0; i < a->childCount(); ++i) {
                walk(a->child(i), depth + 1);
            }
        };
        if (window) {
            walk(QAccessible::queryAccessibleInterface(window), 0);
        }
        if (command != QLatin1String("a11y")) {
            QAccessibleActionInterface* action = found.isEmpty() ? nullptr : found.first()->actionInterface();
            if (action) {
                qInfo().noquote() << "shot-plan:" << command << name << "of" << found.size();
                action->doAction(command == QLatin1String("a11yinc")   ? QAccessibleActionInterface::increaseAction()
                                 : command == QLatin1String("a11ydec") ? QAccessibleActionInterface::decreaseAction()
                                                                       : QAccessibleActionInterface::pressAction());
            } else {
                qWarning().noquote() << "shot-plan:" << command << "no element" << name << "with that action";
                m_failed = true;
            }
        } else {
            qInfo().noquote() << QStringLiteral("shot-plan: a11y %1 controls named, %2 without a name").arg(named).arg(unnamed);
        }
    } else if (command == QLatin1String("focussweep")) {
        // Every control in view that takes the keyboard on a press (a
        // slider, a switch, a ComboBox: Qt's ClickFocus), text entry left
        // out: given the focus as a tap would give it, then looked at 0.8 s
        // later, the page should have the keyboard back (Space PTT
        // and the arrows on an iPad). No press, so nothing changes. One line
        // per control that kept it, then the count.
        QList<QPointer<QQuickItem>> controls;
        for (QObject* root : roots()) {
            for (QObject* o : allObjects(root)) {
                auto* item = qobject_cast<QQuickItem*>(o);
                if (!item || !o->inherits("QQuickControl") || o->inherits("QQuickTextField")
                    || o->inherits("QQuickTextArea") || !item->isVisible() || !seen(item)) {
                    continue;
                }
                if (o->property("focusPolicy").toInt() & Qt::ClickFocus) {
                    controls << item;
                }
            }
        }
        QPointer<QQuickWindow> w(window);
        auto kept = std::make_shared<int>(0);
        // One at a time, each looked at 0.8 s after it got the focus (the
        // page's own check runs every 0.3 s): a schedule laid out up front
        // looked before the hand-back while a frame of the pinned panel's
        // 5000 px held the event loop for a second.
        auto step = std::make_shared<std::function<void(int)>>();
        *step = [this, w, controls, kept, step](int i) {
            if (i >= controls.size()) {
                qInfo().noquote() << "shot-plan: focussweep" << controls.size() << "controls," << *kept << "kept the keyboard";
                return;
            }
            const QPointer<QQuickItem> control = controls.at(i);
            if (!w || !control) {
                (*step)(i + 1);
                return;
            }
            control->forceActiveFocus(Qt::MouseFocusReason);
            QTimer::singleShot(800, this, [w, control, kept, step, i] {
                if (w && control) {
                    QQuickItem* now = w->activeFocusItem();
                    if (now == control || (now && control->isAncestorOf(now))) {
                        ++*kept;
                        // Where it is: the nearest named ancestors, and on screen.
                        QStringList path;
                        for (QQuickItem* p = control->parentItem(); p && path.size() < 3; p = p->parentItem()) {
                            if (!p->objectName().isEmpty()) {
                                path << p->objectName();
                            }
                        }
                        const QPointF at = control->mapToScene(QPointF(0, 0));
                        QAccessibleInterface* a11y = QAccessible::queryAccessibleInterface(control);
                        qInfo().noquote() << "shot-plan: focussweep kept:" << control->metaObject()->className()
                                          << control->objectName() << control->property("text").toString()
                                          << (a11y ? a11y->text(QAccessible::Name) : QString())
                                          << "in" << path.join(QLatin1Char('/')) << "at" << int(at.x()) << int(at.y());
                    }
                }
                (*step)(i + 1);
            });
        };
        (*step)(0);
        // The plan waits for the sweep (a control in 0.8 s and a busy
        // frame or so).
        *delayMs = int(controls.size()) * 1300 + 1500;
    } else if (command == QLatin1String("focusaudit")) {
        // Every text field in view, as a finger would: scrolled into view,
        // tapped (it should take the keyboard), then a tap at FX,FY outside
        // it (it should let go, the page keeping the keyboard: Space PTT on
        // an iPad). One line per field.
        const QStringList xy = arg.split(QLatin1Char(','));
        if (!window || xy.size() != 2) {
            m_failed = true;
            return;
        }
        const QPointF neutral(xy.at(0).toDouble() * window->width(), xy.at(1).toDouble() * window->height());
        QList<QPointer<QQuickItem>> fields;
        for (QObject* root : roots()) {
            for (QObject* o : allObjects(root)) {
                auto* item = qobject_cast<QQuickItem*>(o);
                if (item && (o->inherits("QQuickTextInput") || o->inherits("QQuickTextEdit")) && seen(item)
                    && !o->property("readOnly").toBool() && item->width() > 4 && item->height() > 4) {
                    fields << item;
                }
            }
        }
        const auto press = [](QQuickWindow* w, const QPointF& p) {
            const QPointF g = w->mapToGlobal(p);
            nativeMouse(w, p, g, Qt::LeftButton, Qt::LeftButton, QEvent::MouseButtonPress);
            nativeMouse(w, p, g, Qt::NoButton, Qt::LeftButton, QEvent::MouseButtonRelease);
            QWindowSystemInterface::flushWindowSystemEvents();
        };
        QPointer<QQuickWindow> w(window);
        int at = 0;
        for (const QPointer<QQuickItem>& field : fields) {
            // Into view: the nearest scrolling ancestor brought to it.
            QTimer::singleShot(at, this, [field] {
                if (!field) {
                    return;
                }
                for (QQuickItem* p = field->parentItem(); p; p = p->parentItem()) {
                    if (p->inherits("QQuickFlickable")) {
                        auto* content = p->property("contentItem").value<QQuickItem*>();
                        if (content) {
                            const QPointF c = field->mapToItem(content, QPointF(0, field->height() / 2));
                            const qreal maxY = std::max(0.0, p->property("contentHeight").toReal() - p->height());
                            p->setProperty("contentY", std::clamp(c.y() - p->height() / 2, 0.0, maxY));
                        }
                        break;
                    }
                }
            });
            QTimer::singleShot(at + 300, this, [this, w, field, press] {
                if (!w || !field) {
                    return;
                }
                const QPointF c = field->mapToScene(QPointF(field->width() / 2, field->height() / 2));
                if (c.x() < 0 || c.y() < 0 || c.x() > w->width() || c.y() > w->height()) {
                    qInfo().noquote() << "shot-plan: focusaudit" << field->property("placeholderText").toString() << "out of view";
                    return;
                }
                press(w, c);
            });
            QTimer::singleShot(at + 650, this, [this, w, field, neutral, press] {
                if (!w || !field) {
                    return;
                }
                const bool took = QGuiApplication::focusObject() == field;
                field->setProperty("auditTook", took);
                press(w, neutral);
            });
            QTimer::singleShot(at + 1000, this, [this, field] {
                if (!field) {
                    return;
                }
                QObject* now = QGuiApplication::focusObject();
                const bool released = !(now && (now->inherits("QQuickTextInput") || now->inherits("QQuickTextEdit")));
                QString name = field->property("placeholderText").toString();
                if (name.isEmpty()) {
                    name = field->objectName().isEmpty() ? QString::fromLatin1(field->metaObject()->className()) : field->objectName();
                }
                const bool took = field->property("auditTook").toBool();
                qInfo().noquote() << QStringLiteral("shot-plan: focusaudit %1 \"%2\" took %3 released %4 page %5")
                                         .arg(took && released && m_engine.keyboardOnPage() ? QStringLiteral("ok  ") : QStringLiteral("FAIL"))
                                         .arg(name).arg(took ? "yes" : "no").arg(released ? "yes" : "no")
                                         .arg(m_engine.keyboardOnPage() ? "yes" : "no");
            });
            at += 1200;
        }
        qInfo().noquote() << "shot-plan: focusaudit" << fields.size() << "text fields";
        *delayMs = at + 500;
    } else if (command == QLatin1String("focus")) {
        // Where the keyboard is: Space PTT on an iPad needs the page to have
        // it (Engine.keyboardOnPage); and the overlay's visible children,
        // which keep it from the page (OperateKeys.popupOpen).
        QStringList overlay;
        QString active = QStringLiteral("none");
        if (window) {
            if (QQuickItem* item = window->activeFocusItem()) {
                active = QString::fromLatin1(item->metaObject()->className()) + QLatin1Char(' ') + item->objectName();
            }
            for (QQuickItem* child : window->contentItem()->childItems()) {
                if (QString::fromLatin1(child->metaObject()->className()).contains(QLatin1String("Overlay"))) {
                    for (QQuickItem* c : child->childItems()) {
                        if (c->isVisible()) {
                            // The popup's own objectName too (its item's
                            // QObject parent), to tell plain Popups apart.
                            const QString name = c->parent() ? c->parent()->objectName() : QString();
                            overlay << QString::fromLatin1(c->metaObject()->className()) + QLatin1Char(' ') + c->objectName()
                                           + (name.isEmpty() ? QString() : QStringLiteral(" (%1)").arg(name));
                        }
                    }
                }
            }
        }
        qInfo().noquote() << "shot-plan: focus keyboardOnPage" << m_engine.keyboardOnPage() << "active" << active
                          << "overlay visible:" << overlay.join(QStringLiteral(", "));
    } else if (command == QLatin1String("worked")) {
        // CALL[,BAND,MODE]: the worked-before view (MobileEngine::workedAudit).
        const QStringList parts = arg.split(QLatin1Char(','));
        qInfo().noquote() << "shot-plan: worked"
                          << m_engine.workedAudit(parts.value(0), parts.value(1, QStringLiteral("20m")),
                                                  parts.value(2, QStringLiteral("FT8")));
        *delayMs = 100;
    } else if (command == QLatin1String("qso")) {
        // What a QSO logged now gets: the Log tab's frequency, mode and band.
        const QVariantMap d = m_engine.qsoDefaults();
        qInfo().noquote() << "shot-plan: qso" << QString::number(d.value(QStringLiteral("freq")).toDouble(), 'f', 6)
                          << d.value(QStringLiteral("mode")).toString() << d.value(QStringLiteral("band")).toString()
                          << "rst" << d.value(QStringLiteral("rst")).toString()
                          << "sent" << d.value(QStringLiteral("rstSent")).toString() << "rcvd" << d.value(QStringLiteral("rstRcvd")).toString()
                          << "power" << d.value(QStringLiteral("power")).toInt() << "| slice"
                          << QString::number(m_engine.frequencyMhz(), 'f', 6) << m_engine.mode();
        *delayMs = 100;
    } else if (command == QLatin1String("workedcall")) {
        // workedcall [CALL]: the call in the Log tab, as typed there.
        m_engine.setWorkedCall(arg);
        *delayMs = 900;
    } else if (command == QLatin1String("logqso")) {
        // KEY=VALUE | KEY=VALUE ...: MobileEngine::logQso with those fields
        // (call, rstSent, rstRcvd, timeOn HHMM, comment...), as the Log tab
        // sends them: a QSO a run worked but could not log itself.
        QVariantMap fields;
        for (const QString& part : args.join(QLatin1Char(' ')).split(QLatin1Char('|'))) {
            const QString key = part.section(QLatin1Char('='), 0, 0).trimmed();
            if (!key.isEmpty()) {
                fields.insert(key, part.section(QLatin1Char('='), 1).trimmed());
            }
        }
        qInfo().noquote() << "shot-plan: logqso" << fields.value(QStringLiteral("call")).toString() << "->" << m_engine.logQso(fields);
        *delayMs = 3000;
    } else if (command == QLatin1String("preview")) {
        // TEXT as a Digi macro would send it now (MobileEngine::previewText).
        qInfo().noquote() << "shot-plan: preview" << m_engine.workedCall() << "->" << m_engine.previewText(args.join(QLatin1Char(' ')));
        *delayMs = 100;
    } else if (command == QLatin1String("logread")) {
        // "on" / "off" sets Worked before from the logbook, "now" reads what
        // is new, nothing logs its state.
        if (arg == QLatin1String("on") || arg == QLatin1String("off")) {
            m_engine.setOnlineLogRead(arg == QLatin1String("on"));
        } else if (arg == QLatin1String("now")) {
            m_engine.onlineLogRead();
        }
        const QVariantMap log = m_engine.onlineLog();
        qInfo().noquote() << "shot-plan: logread" << arg << "read" << log.value(QStringLiteral("read")).toBool()
                          << "reading" << log.value(QStringLiteral("reading")).toBool() << "known"
                          << log.value(QStringLiteral("known")).toInt() << "status"
                          << log.value(QStringLiteral("readStatusKind")).toString()
                          << log.value(QStringLiteral("readStatus")).toString();
        *delayMs = 100;
    } else if (command == QLatin1String("qrzlog")) {
        // QRZ.com Logbook: "key=K" saves a key, "on" / "off" sets Worked
        // before from the logbook, "now" reads what is new, "insert=CALL"
        // queues a test record, "remove" clears it all; then its state.
        if (arg.startsWith(QLatin1String("key="))) {
            m_engine.setQrzLogKey(arg.mid(4));
        } else if (arg == QLatin1String("on") || arg == QLatin1String("off")) {
            m_engine.setQrzLogRead(arg == QLatin1String("on"));
        } else if (arg == QLatin1String("now")) {
            m_engine.qrzLogRead();
        } else if (arg.startsWith(QLatin1String("insert="))) {
            m_engine.devQrzInsert(arg.mid(7));
        } else if (arg == QLatin1String("remove")) {
            m_engine.clearQrzLog();
        }
        const QVariantMap q = m_engine.qrzLog();
        qInfo().noquote() << "shot-plan: qrzlog" << arg.section(QLatin1Char('='), 0, 0) << "| key" << q.value(QStringLiteral("hasKey")).toBool()
                          << "pending" << q.value(QStringLiteral("pending")).toInt() << "status"
                          << q.value(QStringLiteral("statusKind")).toString() << q.value(QStringLiteral("status")).toString()
                          << "| read" << q.value(QStringLiteral("read")).toBool() << "reading" << q.value(QStringLiteral("reading")).toBool()
                          << "known" << q.value(QStringLiteral("known")).toInt() << q.value(QStringLiteral("readStatusKind")).toString()
                          << q.value(QStringLiteral("readStatus")).toString();
        *delayMs = 100;
    } else if (command == QLatin1String("qsoedit") || command == QLatin1String("qsodelete")) {
        // The newest logged contact with CALL edited (fields as the Log
        // tab's edit dialog sends them: comment=, rstRcvd=, name=, time=...)
        // or deleted, through the dialog's own calls (roadmap 123: the
        // shared ADIF file follows).
        const QString line = args.join(QLatin1Char(' '));
        const QString call = line.section(QLatin1Char('|'), 0, 0).trimmed().toUpper();
        QVariantMap original;
        for (const QVariant& v : m_engine.recentQsos()) {
            const QVariantMap r = v.toMap();
            if (r.value(QStringLiteral("CALL")).toString().compare(call, Qt::CaseInsensitive) == 0) {
                original = r;
                break;
            }
        }
        bool ok = false;
        if (original.isEmpty()) {
            qWarning().noquote() << "shot-plan:" << command << call << "- no such contact in the log";
        } else if (command == QLatin1String("qsodelete")) {
            ok = m_engine.deleteQso(original);
        } else {
            const QString date = original.value(QStringLiteral("QSO_DATE")).toString();
            const QString time = original.value(QStringLiteral("TIME_ON")).toString();
            QVariantMap changes{{QStringLiteral("call"), call},
                                {QStringLiteral("date"), date.left(4) + QLatin1Char('-') + date.mid(4, 2) + QLatin1Char('-') + date.mid(6, 2)},
                                {QStringLiteral("time"), time.left(2) + QLatin1Char(':') + time.mid(2, 2)},
                                {QStringLiteral("freq"), original.value(QStringLiteral("FREQ")).toString()},
                                {QStringLiteral("rstSent"), original.value(QStringLiteral("RST_SENT")).toString()},
                                {QStringLiteral("rstRcvd"), original.value(QStringLiteral("RST_RCVD")).toString()},
                                {QStringLiteral("name"), original.value(QStringLiteral("NAME")).toString()},
                                {QStringLiteral("comment"), original.value(QStringLiteral("COMMENT")).toString()}};
            const QStringList pairs = line.section(QLatin1Char('|'), 1).split(QLatin1Char(' '), Qt::SkipEmptyParts);
            for (const QString& kv : pairs) {
                changes.insert(kv.section(QLatin1Char('='), 0, 0), kv.section(QLatin1Char('='), 1).replace(QLatin1Char('_'), QLatin1Char(' ')));
            }
            ok = m_engine.editQso(original, changes);
        }
        qInfo().noquote() << "shot-plan:" << command << call << (ok ? "done" : "refused") << m_engine.property("lastError").toString();
        if (!ok) {
            m_failed = true;
        }
        *delayMs = 1500;
    } else if (command == QLatin1String("shared")) {
        // The shared ADIF file: "file=PATH" chooses it, "now" reads it,
        // "insert=CALL" adds a test record, "remove" forgets it; then its state.
        if (arg.startsWith(QLatin1String("file="))) {
            m_engine.setSharedAdif(QUrl::fromLocalFile(arg.mid(5)));
        } else if (arg == QLatin1String("now")) {
            m_engine.sharedAdifRead();
        } else if (arg.startsWith(QLatin1String("insert="))) {
            m_engine.devSharedInsert(arg.mid(7));
        } else if (arg == QLatin1String("remove")) {
            m_engine.clearSharedAdif();
        }
        const QVariantMap f = m_engine.sharedAdif();
        qInfo().noquote() << "shot-plan: shared" << arg.section(QLatin1Char('='), 0, 0) << "| set" << f.value(QStringLiteral("set")).toBool()
                          << f.value(QStringLiteral("name")).toString() << "known" << f.value(QStringLiteral("known")).toInt()
                          << "pending" << f.value(QStringLiteral("pending")).toInt() << "reading" << f.value(QStringLiteral("reading")).toBool()
                          << f.value(QStringLiteral("statusKind")).toString() << f.value(QStringLiteral("status")).toString();
        *delayMs = 100;
    } else if (command == QLatin1String("scheme")) {
        // The device's appearance switching (Theme Auto, roadmap 125), as the
        // system would report it (a desktop without a platform theme reports
        // none; on a device Qt's colorSchemeChanged does it).
        m_engine.setTestSystemScheme(arg == QLatin1String("light") ? 1 : arg == QLatin1String("dark") ? 2 : 0);
        qInfo().noquote() << "shot-plan: scheme" << arg << "-> light page" << m_engine.lightTheme();
        *delayMs = 600;
    } else if (command == QLatin1String("voiceclip")) {
        // voiceclip ID SECONDS: a test tone as voice slot ID's clip (143).
        m_engine.setTestVoiceClip(args.value(0).toInt(), args.value(1).toDouble());
        *delayMs = 300;
    } else if (command == QLatin1String("memrecall")) {
        // memrecall N: the radio's memory N recalled as its row in the
        // Memories list is (roadmap 194's test: the FM keys only for an FM
        // memory). It moves the slice: put it back after.
        m_engine.recallMemory(arg.toInt());
        *delayMs = 2500;
    } else if (command == QLatin1String("micdefault")) {
        // micdefault on|off: the connect's mic input to PC, which a plan
        // otherwise leaves alone (roadmap 253's tests: what Disconnect and
        // the app's closing put back). Before the connect, as a first line.
        m_engine.setMicDefaultEnabled(arg == QLatin1String("on"));
        *delayMs = 0;
    } else if (command == QLatin1String("bandmuf")) {
        // bandmuf MHZ|0: roadmap 463's MUF as if just measured (pictures).
        m_engine.setTestBandMuf(arg.toDouble());
        *delayMs = 400;
    } else if (command == QLatin1String("bandstations")) {
        // bandstations 20m=12,15m=0,r=8|off: roadmap 463's counts and
        // receivers as if the feed had run (pictures).
        m_engine.setTestBandStations(arg);
        *delayMs = 400;
    } else if (command == QLatin1String("micinput")) {
        // micinput MIC|BAL|LINE|ACC|PC: the radio's mic input (143's tests).
        m_engine.setTestMicInput(arg);
        *delayMs = 1200;
    } else if (command == QLatin1String("dvklisten")) {
        // dvklisten ID: the macro's Listen (roadmap 612); nothing is sent.
        m_engine.dvkPreview(arg.toInt());
        *delayMs = 300;
    } else if (command == QLatin1String("dvkplay")) {
        // dvkplay ID: a voice macro as F1-F12 / the Macros panel start it.
        m_engine.dvkPlay(arg.toInt());
        *delayMs = 300;
    } else if (command == QLatin1String("keyboard")) {
        // keyboard on [HEIGHT]|off: as if the on-screen keyboard were up
        // (roadmap 142's Done key), HEIGHT px of the window's bottom covered
        // (a gray block in the pictures), for the pictures.
        m_engine.setTestKeyboard(arg == QLatin1String("on"), args.value(1).toInt());
        *delayMs = 400;
    } else if (command == QLatin1String("safearea")) {
        // safearea TOP BOTTOM [LEFT RIGHT]: as if the window had a phone's status bar and
        // navigation bar (the OnePlus Open's outer screen: 41 44, an iPhone
        // with an island: 59 34, an iPad: 24 20; 0 0 takes them away). Qt
        // lays the page inside them and pads a drawer's content by them, so
        // a sum that takes the window's height for the page's is wrong by
        // the bars, which a desktop window never showed (roadmap 169). LEFT and
        // RIGHT: the side insets of a phone on its side (the OnePlus Open's
        // outer screen in landscape: 39 0 39 44, the page 681x304 of 764x343).
        // Drawn as dim strips in the pictures.
        m_engine.setTestSafeArea(arg.toInt(), args.value(1).toInt(), args.value(2).toInt(), args.value(3).toInt());
        *delayMs = 600;
    } else if (command == QLatin1String("decodes")) {
        // decodes N: N sample decodes in the FTx list, for layout pictures
        // with the demo radio, which decodes nothing (WSJT-X's example
        // calls; the next real slot's decodes take their place).
        m_engine.setTestDecodes(arg.toInt());
        *delayMs = 500;
    } else if (command == QLatin1String("digiheard")) {
        // digiheard HZ SNR AGO TEXT...: one FT8 / FT4 decode as if heard on
        // the FTx slice, AGO whole periods back (0: the period just ended):
        // a spotted station's transmission, for the call a spot's tap asks
        // for (roadmap 224).
        m_engine.testDigiHeard(args.mid(3).join(QLatin1Char(' ')), arg.toInt(), args.value(1).toInt(), args.value(2).toInt());
        *delayMs = 500;
    } else if (command == QLatin1String("digistate")) {
        // The FTx state into the log: state, the station, the one waited
        // for, the status line, the next message, the period.
        const QVariantMap q = m_engine.digi();
        qInfo().noquote() << QStringLiteral("shot-plan: digi state=%1 dx=%2 waitFor=%3 status=\"%4\" txMsg=\"%5\" parity=%6 transmitting=%7 decodes=%8")
                                 .arg(q.value(QStringLiteral("state")).toString(), q.value(QStringLiteral("dx")).toString(),
                                      q.value(QStringLiteral("waitFor")).toString(), q.value(QStringLiteral("status")).toString(),
                                      q.value(QStringLiteral("txMsg")).toString(), q.value(QStringLiteral("parity")).toString())
                                 .arg(q.value(QStringLiteral("transmitting")).toBool() ? 1 : 0)
                                 .arg(m_engine.digiDecodes().size());
        *delayMs = 100;
    } else if (command == QLatin1String("addbuttons")) {
        // addbuttons on|off: the waterfall's + Slice / + Pan shown whatever
        // the radio has room for (the demo radio never shows them).
        m_engine.setTestAddButtons(arg == QLatin1String("on"));
        *delayMs = 300;
    } else if (command == QLatin1String("txblock")) {
        // Every transmission refused, as during a developer-link plan: keys
        // and macros can be tested on the radio with nothing on air.
        m_engine.setTransmitBlocked(arg == QLatin1String("on"));
        *delayMs = 200;
    } else if (command == QLatin1String("stall")) {
        // stall MS: the GUI thread held for MS ms (20 s at most), to see what
        // the stall watch says of it: its "GUI thread stalled" lines, and
        // where the threads were (the stacks: at once on Linux, from 16 s on
        // Android, where no stall could be located before; roadmap 203). A
        // device takes this line too: "stall 17000" over the developer link
        // shows that the stacks come on that device (Android may offer to
        // close the app meanwhile: wait).
        const int ms = qBound(0, arg.toInt(), 20000);
        qInfo().noquote() << "shot-plan: stall" << ms << "ms";
        QThread::msleep(ms);
        *delayMs = 1500;
    } else if (command == QLatin1String("pressmarks")) {
        // pressmarks on|off: each press is logged with what is under it and
        // marked on the screen with a ring for two seconds; stays on after
        // the plan (a device takes this line too).
        m_engine.setPressMarks(arg == QLatin1String("on"));
        *delayMs = 200;
    } else if (command == QLatin1String("txready")) {
        // txready on|off: PTT takes presses on a radio that cannot transmit
        // (the demo radio) while "txblock on" refuses them all (the button
        // then says SB, as under a developer-link plan): where a press on
        // PTT lands shows as "PTT pressed ..." in the log with nothing asked
        // of any radio. Give "txblock on" first; without it this does
        // nothing. Not among the plan lines a device takes.
        m_engine.setTestTransmitAvailable(arg == QLatin1String("on"));
        *delayMs = 300;
    } else if (command == QLatin1String("keyhold")) {
        // <F1>..<F12> held MS ms as a hardware keyboard sends it: the press,
        // its auto-repeat every 50 ms, the release (roadmap 120's repeat and
        // 121's learned PTT key).
        // <Space> too, alone or with the keys held with it as Qt names them
        // here: <Ctrl-Alt-Space>, <Meta-Space>, <Shift-Space> (roadmap 209).
        static const QRegularExpression fk(QStringLiteral("^<((?:(?:Ctrl|Alt|Meta|Shift)-)*)(?:F([1-9]|1[0-2])|(Space))>$"));
        const QRegularExpressionMatch m = fk.match(args.value(0));
        const int ms = std::max(60, args.value(1, QStringLiteral("500")).toInt());
        if (window && m.hasMatch()) {
            const int key = m.captured(3).isEmpty() ? Qt::Key_F1 + m.captured(2).toInt() - 1 : int(Qt::Key_Space);
            Qt::KeyboardModifiers mods = Qt::NoModifier;
            if (m.captured(1).contains(QLatin1String("Ctrl-"))) mods |= Qt::ControlModifier;
            if (m.captured(1).contains(QLatin1String("Alt-"))) mods |= Qt::AltModifier;
            if (m.captured(1).contains(QLatin1String("Meta-"))) mods |= Qt::MetaModifier;
            if (m.captured(1).contains(QLatin1String("Shift-"))) mods |= Qt::ShiftModifier;
            QPointer<QQuickWindow> w = window;
            QWindowSystemInterface::handleKeyEvent(w, QEvent::KeyPress, key, mods);
            QWindowSystemInterface::flushWindowSystemEvents();
            for (int t = 50; t < ms; t += 50) {
                QTimer::singleShot(t, this, [w, key, mods] {
                    if (w) {
                        QWindowSystemInterface::handleKeyEvent(w, QEvent::KeyPress, key, mods, QString(), true);
                        QWindowSystemInterface::flushWindowSystemEvents();
                    }
                });
            }
            QTimer::singleShot(ms, this, [w, key, mods] {
                if (w) {
                    QWindowSystemInterface::handleKeyEvent(w, QEvent::KeyRelease, key, mods);
                    QWindowSystemInterface::flushWindowSystemEvents();
                }
            });
            // "go": the plan goes on while the key is held (an app state
            // change in the middle of a hold).
            const bool go = args.value(2) == QLatin1String("go");
            qInfo().noquote() << "shot-plan: keyhold" << args.value(0) << ms << "ms" << (go ? "(going on)" : "");
            *delayMs = go ? 100 : ms + 400;
        } else {
            qWarning().noquote() << "shot-plan: keyhold: give <F1>..<F12> or <Space> and MS -" << args.join(QLatin1Char(' '));
            m_failed = true;
            *delayMs = 100;
        }
    } else if (command == QLatin1String("sidekey")) {
        // sidekey space|spaceheld down|up: a Space as GameController reports
        // it on an iPad (spaceheld: pressed with Control-Option or Command),
        // straight to the engine's handler; the page has to hold the keyboard
        // as on the device (roadmap 209).
        const bool held = args.value(0) == QLatin1String("spaceheld");
        const bool down = args.value(1) == QLatin1String("down");
        if ((held || args.value(0) == QLatin1String("space")) && (down || args.value(1) == QLatin1String("up"))) {
            qInfo().noquote() << "shot-plan: sidekey" << args.value(0) << args.value(1) << "- keyboardOnPage" << m_engine.keyboardOnPage();
            m_engine.testSideKey(int(held && down ? SideKey::SpaceHeldBack : SideKey::Space), down);
        } else {
            qWarning().noquote() << "shot-plan: sidekey: give space|spaceheld and down|up -" << args.join(QLatin1Char(' '));
            m_failed = true;
        }
        *delayMs = 300;
    } else if (command == QLatin1String("spacemods")) {
        // spacemods: which keys held with Space keep it from PTT, for both
        // ways Qt hands the keys on (Apple's systems swap Control and Meta).
        const struct { const char* name; Qt::KeyboardModifiers mods; } rows[] = {
            {"none", Qt::NoModifier}, {"Shift", Qt::ShiftModifier}, {"Control", Qt::ControlModifier},
            {"Alt", Qt::AltModifier}, {"Meta", Qt::MetaModifier},
            {"Control+Alt", Qt::ControlModifier | Qt::AltModifier}, {"Meta+Alt", Qt::MetaModifier | Qt::AltModifier},
            {"Control+Meta", Qt::ControlModifier | Qt::MetaModifier},
            {"Control+Alt+Meta", Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier}};
        for (const auto& row : rows) {
            qInfo().noquote() << QStringLiteral("shot-plan: spacemods %1: here %2, Apple %3, others %4")
                                     .arg(QLatin1String(row.name), -17)
                                     .arg(m_engine.spaceHeldBack(int(row.mods)) ? QStringLiteral("held back") : QStringLiteral("PTT"))
                                     .arg(MobileEngine::spaceHeldBackWith(int(row.mods), true) ? QStringLiteral("held back") : QStringLiteral("PTT"))
                                     .arg(MobileEngine::spaceHeldBackWith(int(row.mods), false) ? QStringLiteral("held back") : QStringLiteral("PTT"));
        }
        *delayMs = 100;
    } else if (command == QLatin1String("keyev")) {
        // One press or release as a hardware keyboard sends it, with the
        // modifiers held: the learned PTT key's combinations. A modifier
        // named alone is that modifier key (Alt: Key_Alt).
        const bool press = args.value(0) == QLatin1String("press");
        const QStringList parts = args.value(1).split(QLatin1Char('+'), Qt::SkipEmptyParts);
        static const QHash<QString, QPair<int, Qt::KeyboardModifier>> mods{
            {QStringLiteral("Alt"), {Qt::Key_Alt, Qt::AltModifier}},
            {QStringLiteral("Ctrl"), {Qt::Key_Control, Qt::ControlModifier}},
            {QStringLiteral("Shift"), {Qt::Key_Shift, Qt::ShiftModifier}},
            {QStringLiteral("Meta"), {Qt::Key_Meta, Qt::MetaModifier}}};
        static const QRegularExpression fk(QStringLiteral("^F([1-9]|1[0-2])$"));
        Qt::KeyboardModifiers held;
        int key = 0;
        for (const QString& part : parts) {
            if (mods.contains(part)) {
                held |= mods.value(part).second;
                key = mods.value(part).first;
            } else if (part == QLatin1String("Space")) {
                key = Qt::Key_Space;
            } else if (part == QLatin1String("Esc")) {
                key = Qt::Key_Escape;
            } else if (part == QLatin1String("Home") || part == QLatin1String("End") || part == QLatin1String("Left")
                       || part == QLatin1String("Right")) {
                // The cursor keys in a text field (roadmap 448: back to the
                // start of a CW text longer than its field).
                key = part == QLatin1String("Home") ? Qt::Key_Home
                    : part == QLatin1String("End")  ? Qt::Key_End
                    : part == QLatin1String("Left") ? Qt::Key_Left : Qt::Key_Right;
            } else if (const QRegularExpressionMatch m = fk.match(part); m.hasMatch()) {
                key = Qt::Key_F1 + m.captured(1).toInt() - 1;
            } else if (part.size() == 1 && part.at(0).isLetter()) {
                key = part.at(0).toUpper().unicode();
            } else if (part.size() == 1 && part.at(0).isDigit()) {
                // A digit (roadmap 210's own keys: Ctrl+1).
                key = Qt::Key_0 + part.at(0).digitValue();
            } else {
                key = 0;
                break;
            }
        }
        if (window && key != 0 && (press || args.value(0) == QLatin1String("release"))) {
            // The last part is the key itself: a modifier key counts in its
            // press and not in its release, as Qt reports it on a Mac.
            if (mods.contains(parts.last()) && !press) {
                held &= ~Qt::KeyboardModifiers(mods.value(parts.last()).second);
            }
            QWindowSystemInterface::handleKeyEvent(window, press ? QEvent::KeyPress : QEvent::KeyRelease, key, held);
            QWindowSystemInterface::flushWindowSystemEvents();
            qInfo().noquote() << "shot-plan: keyev" << args.join(QLatin1Char(' '));
        } else {
            qWarning().noquote() << "shot-plan: keyev: give press|release and a key -" << args.join(QLatin1Char(' '));
            m_failed = true;
        }
        *delayMs = 200;
    } else if (command == QLatin1String("pttkey")) {
        if (arg == QLatin1String("learn")) {
            m_engine.learnPttKey();
        } else if (arg == QLatin1String("clear")) {
            m_engine.clearPttKey();
        }
        qInfo().noquote() << "shot-plan: pttkey" << arg << "->" << m_engine.pttKeyName();
        *delayMs = 200;
    } else if (command == QLatin1String("preedit")) {
        // Roadmap 448: an input method's word being composed at the cursor
        // (an Android keyboard edits the word it is in this way): shown in
        // the field, not yet in its text. "preedit" alone ends it unsaid.
        QQuickItem* item = window ? window->activeFocusItem() : nullptr;
        const QString word = args.join(QLatin1Char(' '));
        if (item) {
            QInputMethodEvent ev(word, {});
            QCoreApplication::sendEvent(item, &ev);
        }
        qInfo().noquote() << "shot-plan: preedit" << word << "->"
                          << (item ? QString::fromLatin1(item->metaObject()->className()) : QStringLiteral("none"))
                          << "text" << (item ? item->property("text").toString() : QString())
                          << "displayText" << (item ? item->property("displayText").toString() : QString());
        *delayMs = 500;
    } else if (command == QLatin1String("keys")) {
        // Keys through the window as a hardware keyboard sends them; "\\b"
        // is Backspace as an iPad app on a Mac gets it from UIKit (key 8,
        // text "\\b"). Then the focused field's text.
        if (window) {
            QString keys = args.join(QLatin1Char(' '));  // words with spaces between
            // <F1> ... <F12>, <Esc>, <Enter>: that key alone, no text. <Cmd-1> ...
            // <Cmd-0>: the digit with Control, as Qt hands an iPad's ⌘ on
            // (Ctrl on Android and a PC).
            // <Shift-T>: the letter with Shift.
            // <Mac-F1> ... <Mac-F12>: the F-key as an iPad app on a Mac gets
            // it, an unknown key with AppKit's character (0xF704...).
            static const QRegularExpression macF(QStringLiteral("^<Mac-F([1-9]|1[0-2])>$"));
            if (const QRegularExpressionMatch m = macF.match(keys); m.hasMatch()) {
                const QString text(QChar(char16_t(0xF704 + m.captured(1).toInt() - 1)));
                QWindowSystemInterface::handleKeyEvent(window, QEvent::KeyPress, Qt::Key_unknown, Qt::NoModifier, text);
                QWindowSystemInterface::handleKeyEvent(window, QEvent::KeyRelease, Qt::Key_unknown, Qt::NoModifier, text);
                QWindowSystemInterface::flushWindowSystemEvents();
                QQuickItem* item = window->activeFocusItem();
                qInfo().noquote() << "shot-plan: key" << keys << "->" << (item ? QString::fromLatin1(item->metaObject()->className()) : QStringLiteral("none"))
                                  << (item ? item->property("text").toString() : QString());
                *delayMs = 500;
                return;
            }
            // <Left> <Right> <Up> <Down>: the arrows (the page tunes by them).
            static const QRegularExpression named(QStringLiteral("^<(F([1-9]|1[0-2])|Esc|Enter|Left|Right|Up|Down|Cmd-([0-9])|Shift-([A-Z]))>$"));
            if (const QRegularExpressionMatch m = named.match(keys); m.hasMatch()) {
                const bool cmd = !m.captured(3).isEmpty();
                const bool shift = !m.captured(4).isEmpty();
                const int key = cmd ? Qt::Key_0 + m.captured(3).toInt()
                                : shift ? int(m.captured(4).at(0).unicode())
                                : m.captured(1) == QLatin1String("Esc") ? Qt::Key_Escape
                                : m.captured(1) == QLatin1String("Enter") ? Qt::Key_Return
                                : m.captured(1) == QLatin1String("Left") ? Qt::Key_Left
                                : m.captured(1) == QLatin1String("Right") ? Qt::Key_Right
                                : m.captured(1) == QLatin1String("Up") ? Qt::Key_Up
                                : m.captured(1) == QLatin1String("Down") ? Qt::Key_Down
                                : Qt::Key_F1 + m.captured(2).toInt() - 1;
                const Qt::KeyboardModifiers mods = cmd ? Qt::ControlModifier : shift ? Qt::ShiftModifier : Qt::NoModifier;
                QWindowSystemInterface::handleKeyEvent(window, QEvent::KeyPress, key, mods);
                QWindowSystemInterface::handleKeyEvent(window, QEvent::KeyRelease, key, mods);
                QWindowSystemInterface::flushWindowSystemEvents();
                QQuickItem* item = window->activeFocusItem();
                qInfo().noquote() << "shot-plan: key" << keys << "->" << (item ? QString::fromLatin1(item->metaObject()->className()) : QStringLiteral("none"));
                *delayMs = 500;
                return;
            }
            // Text only into a text field. A <name> this verb does not know,
            // or text with the page holding the keyboard, would reach the
            // page's letter keys: T keys TUNE, A the ATU (2026-11-20 an
            // unknown "<Right>" typed its t and keyed a tune carrier).
            if (keys.startsWith(QLatin1Char('<')) && keys.endsWith(QLatin1Char('>'))) {
                qWarning().noquote() << "shot-plan: keys: unknown key" << keys << "- nothing sent";
                m_failed = true;
                *delayMs = 100;
                return;
            }
            if (QQuickItem* focus = window->activeFocusItem();
                !focus || !(focus->inherits("QQuickTextInput") || focus->inherits("QQuickTextEdit"))) {
                qWarning().noquote() << "shot-plan: keys: no text field has the keyboard ("
                                     << (focus ? QString::fromLatin1(focus->metaObject()->className()) : QStringLiteral("none"))
                                     << ") - nothing typed (the page's letter keys would act: T tune, A ATU)";
                m_failed = true;
                *delayMs = 100;
                return;
            }
            keys.replace(QLatin1String("\\b"), QString(QChar(0x08)));
            for (const QChar ch : std::as_const(keys)) {
                const int key = ch.unicode() == 0x08 ? 0x08 : ch.toUpper().unicode();
                QWindowSystemInterface::handleKeyEvent(window, QEvent::KeyPress, key, Qt::NoModifier, QString(ch));
                QWindowSystemInterface::handleKeyEvent(window, QEvent::KeyRelease, key, Qt::NoModifier, QString(ch));
            }
            QWindowSystemInterface::flushWindowSystemEvents();
            QQuickItem* item = window->activeFocusItem();
            qInfo().noquote() << "shot-plan: keys" << arg << "->"
                              << (item ? QString::fromLatin1(item->metaObject()->className()) : QStringLiteral("none"))
                              << (item ? item->property("text").toString() : QString());
        }
        *delayMs = 500;
    } else if (command == QLatin1String("spottest")) {
        // Test spots on the radio (MobileEngine::spotTest): add, clear, psk=MHZ,
        // rtty=MHZ.
        m_engine.spotTest(arg);
        *delayMs = 1500;
    } else if (command == QLatin1String("spottune")) {
        // spottune CALL: as a tap on that station's spot on the display
        // (MobileEngine::tuneToSpot, the radio's spot trigger with it).
        bool found = false;
        for (const QVariant& v : m_engine.spots()) {
            const QVariantMap sp = v.toMap();
            if (!found && sp.value(QStringLiteral("call")).toString().compare(arg, Qt::CaseInsensitive) == 0) {
                found = true;
                qInfo().noquote() << "shot-plan: spottune" << arg << "index" << sp.value(QStringLiteral("index")).toInt();
                m_engine.tuneToSpot(sp.value(QStringLiteral("index")).toInt());
            }
        }
        if (!found) {
            qInfo().noquote() << "shot-plan: spottune" << arg << "no such spot";
        }
        *delayMs = 1500;
    } else if (command == QLatin1String("digitune")) {
        // digitune MHZ: a band button on the FTx tab (the active slice to
        // that dial in DIGU, then its pan zoomed onto the audio band).
        m_engine.digiTune(arg.toDouble());
        qInfo().noquote() << "shot-plan: digitune" << arg;
        *delayMs = 300;
    } else if (command == QLatin1String("digirun")) {
        // digirun on|off: the FTx tab's decode button.
        m_engine.setDigiRunning(arg != QLatin1String("off"));
        *delayMs = 1500;
    } else if (command == QLatin1String("addpan")) {
        // + Pan: a panadapter with a slice of its own; closepans closes
        // all but the first.
        m_engine.addPanadapter();
        qInfo().noquote() << "shot-plan: addpan";
        *delayMs = 2500;
    } else if (command == QLatin1String("rfgain")) {
        // rfgain DB: the RF gain (preamp) of the active slice's pan, as the
        // RF GAIN chooser sets it (a restore after pans on another band
        // moved the antenna's shared preamp).
        m_engine.setRfGain(arg.toInt());
        qInfo().noquote() << "shot-plan: rfgain" << arg;
        *delayMs = 1000;
    } else if (command == QLatin1String("panviews")) {
        // Roadmap 269: the pans' views as numbers (* = in focus).
        qInfo().noquote() << "shot-plan: panviews" << m_engine.panViewsReport();
        *delayMs = 100;
    } else if (command == QLatin1String("closepans")) {
        m_engine.closeOtherPanadapters();
        qInfo().noquote() << "shot-plan: closepans";
        *delayMs = 2500;
    } else if (command == QLatin1String("digicq")) {
        // The FTx tab's CQ.
        m_engine.digiCallCq();
        qInfo().noquote() << "shot-plan: digicq";
        *delayMs = 500;
    } else if (command == QLatin1String("txmeters")) {
        // The transmit meters as the app has them now (474: the ALC reading
        // at each FTx TX level).
        qInfo().noquote() << QStringLiteral("shot-plan: txmeters power %1 W swr %2 alc %3 dB rfpower %4 txlevel %5 dB transmitting %6")
                                 .arg(m_engine.forwardPowerW(), 0, 'f', 1).arg(m_engine.swr(), 0, 'f', 2)
                                 .arg(m_engine.alcDbfs(), 0, 'f', 1).arg(m_engine.rfPower())
                                 .arg(m_engine.digiTxLevelDb()).arg(m_engine.transmitting() ? 1 : 0);
        *delayMs = 50;
    } else if (command == QLatin1String("digitxlevel")) {
        // digitxlevel DB: the FTx tab's TX level (0 to -20 dB).
        m_engine.setDigiTxLevelDb(arg.toInt());
        qInfo().noquote() << "shot-plan: digitxlevel" << m_engine.digiTxLevelDb();
        *delayMs = 300;
    } else if (command == QLatin1String("digihalt")) {
        // The FTx tab's Halt.
        m_engine.digiHalt();
        qInfo().noquote() << "shot-plan: digihalt";
        *delayMs = 500;
    } else if (command == QLatin1String("rttyset")) {
        // KEY=VALUE straight to MobileEngine::setRtty (a shift the tab does
        // not offer, e.g. a weather station's 450 Hz).
        const QString key = arg.section(QLatin1Char('='), 0, 0);
        const QString value = arg.section(QLatin1Char('='), 1);
        m_engine.setRtty(key, key == QLatin1String("reverse") || key == QLatin1String("squelch")
                                  ? QVariant(value == QLatin1String("true")) : QVariant(value.toDouble()));
        *delayMs = 300;
    } else if (command == QLatin1String("rttyfeed")) {
        m_engine.testRttyFeed(args.join(QLatin1Char(' ')));
        *delayMs = 1000;
    } else if (command == QLatin1String("loggerudp")) {
        // The Log tab's logging program address (WSJT-X UDP), as its Save;
        // off clears it.
        m_engine.setLoggerUdp(arg == QLatin1String("off") ? QString() : arg);
        qInfo().noquote() << "shot-plan: loggerudp" << m_engine.loggerUdp().value(QStringLiteral("status")).toString();
        *delayMs = 200;
    } else if (command == QLatin1String("loggerudpstate")) {
        qInfo().noquote() << "shot-plan: loggerudp state" << m_engine.loggerUdp().value(QStringLiteral("statusKind")).toString()
                          << m_engine.loggerUdp().value(QStringLiteral("status")).toString();
        *delayMs = 100;
    } else if (command == QLatin1String("slotwait")) {
        // slotwait MS: the plan goes on MS ms into the next 15 s period (an
        // FT8 slot), so FTx steps fall where they should in the slots.
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        *delayMs = int(15000 - now % 15000 + arg.toInt());
    } else if (command == QLatin1String("digidry")) {
        // digidry on|off: FT8 / FT4 "transmits" into the log only (nothing
        // keys, no audio goes out), for a QSO's steps without RF.
        m_engine.setDigiDryRun(arg != QLatin1String("off"));
        qInfo().noquote() << "shot-plan: FT8 / FT4 dry transmit" << (arg != QLatin1String("off") ? "on" : "off");
        *delayMs = 100;
    } else if (command == QLatin1String("textsend")) {
        // textsend TEXT: the Digi tab's text field sent (RTTY, PSK, Olivia).
        qInfo().noquote() << "shot-plan: textsend" << (m_engine.sendText(args.join(QLatin1Char(' '))) ? "queued" : "refused");
        *delayMs = 500;
    } else if (command == QLatin1String("js8")) {
        // js8 on|off: roadmap 468's JS8 receive on the active slice (its
        // frames go to the log) until JS8 has a tab of its own.
        m_engine.setJs8Running(arg != QLatin1String("off"));
        qInfo().noquote() << "shot-plan: js8" << arg;
        *delayMs = 500;
    } else if (command == QLatin1String("rsidtest")) {
        // rsidtest HZ MODE...: fldigi's RSID burst for MODE ("Olivia 16/500",
        // "PSK63", "RTTY 45") at HZ fed to the detector as if heard (467).
        m_engine.testRsid(args.mid(1).join(QLatin1Char(' ')), arg.toDouble());
        *delayMs = 800;
    } else if (command == QLatin1String("digiskip")) {
        // digiskip on|off: the FTx tab's Skip Tx1 (a CQ answered with the
        // report at once), for 488's test of a repeated R-report.
        m_engine.setDigiSkipTx1(arg == QLatin1String("on"));
        *delayMs = 100;
    } else if (command == QLatin1String("digianswer")) {
        // digianswer CALL: as a tap on that station's newest row in the FTx list.
        const QVariantList rows = m_engine.digiDecodes();
        int at = -1;
        for (int i = 0; i < rows.size() && at < 0; ++i) {
            const QString text = rows.at(i).toMap().value(QStringLiteral("text")).toString();
            if (text.split(QLatin1Char(' ')).contains(arg) && rows.at(i).toMap().value(QStringLiteral("hl")).toString() != QLatin1String("tx")) {
                at = i;
            }
        }
        qInfo().noquote() << "shot-plan: digianswer" << arg << "row" << at;
        if (at >= 0) {
            m_engine.digiAnswer(at);
        }
        *delayMs = 300;
    } else if (command == QLatin1String("qsodry")) {
        // QSOs printed to the log, not written to the logbook or sent (a test).
        m_engine.setQsoLogDryRun(arg != QLatin1String("off"));
        *delayMs = 100;
    } else if (command == QLatin1String("textclear")) {
        // The Digi tab's text (RTTY's and PSK's alike), as its Clear.
        m_engine.clearRttyText();
        *delayMs = 300;
    } else if (command == QLatin1String("textmode")) {
        // RTTY, PSK31 or PSK63, as the Digi tab's mode row.
        m_engine.setTextMode(arg);
        *delayMs = 1500;
    } else if (command == QLatin1String("pskfeed")) {
        // [+-HZ] TEXT: a PSK signal at the decoder's carrier (plus HZ off it).
        double offset = 0.0;
        QStringList words = args;
        if (!words.isEmpty() && (words.first().startsWith(QLatin1Char('+')) || words.first().startsWith(QLatin1Char('-')))) {
            offset = words.takeFirst().toDouble();
        }
        m_engine.testPskFeed(words.join(QLatin1Char(' ')), offset);
        *delayMs = 1000;
    } else if (command == QLatin1String("psk")) {
        // KEY=VALUE to MobileEngine::setPsk (carrier=1500, afc=false), or
        // bare: log the state and the text so far.
        if (arg.contains(QLatin1Char('='))) {
            const QString key = arg.section(QLatin1Char('='), 0, 0);
            const QString value = arg.section(QLatin1Char('='), 1);
            m_engine.setPsk(key, key == QLatin1String("afc")      ? QVariant(value == QLatin1String("true"))
                                 : key == QLatin1String("olivia") ? QVariant(value)  // "8/250"
                                                                  : QVariant(value.toDouble()));
            *delayMs = 300;
        } else {
            const QVariantMap k = m_engine.psk();
            QString text = m_engine.rttyDecodedText().right(160);
            text.replace(QLatin1Char('\n'), QStringLiteral(" | ")).replace(QLatin1Char('\r'), QString());
            qInfo().noquote() << "shot-plan: psk active" << m_engine.pskActive() << "mode" << k.value(QStringLiteral("mode")).toString()
                              << "via" << k.value(QStringLiteral("via")).toString() << "carrier" << k.value(QStringLiteral("carrierHz")).toDouble()
                              << "tracked" << k.value(QStringLiteral("trackedHz")).toDouble()
                              << "at" << QString::number(k.value(QStringLiteral("carrierMhz")).toDouble(), 'f', 6)
                              << "quality" << k.value(QStringLiteral("quality")).toInt() << "locked" << k.value(QStringLiteral("locked")).toBool()
                              << "text:" << text;
        }
    } else if (command == QLatin1String("rtty")) {
        const QVariantMap r = m_engine.rtty();
        QString text = m_engine.rttyDecodedText().right(160);
        text.replace(QLatin1Char('\n'), QStringLiteral(" | ")).replace(QLatin1Char('\r'), QString());
        qInfo().noquote() << "shot-plan: rtty at" << QString::number(m_engine.frequencyMhz(), 'f', 5) << "mode" << m_engine.mode()
                          << "via" << r.value(QStringLiteral("via")).toString() << r.value(QStringLiteral("sideband")).toString()
                          << "decoding" << m_engine.rttyDecoderEnabled()
                          << "mark" << r.value(QStringLiteral("markHz")).toInt()
                          << "shift" << r.value(QStringLiteral("shiftHz")).toInt() << "snr" << r.value(QStringLiteral("snr")).toInt()
                          << "locked" << r.value(QStringLiteral("locked")).toBool() << "squelch" << r.value(QStringLiteral("squelch")).toBool()
                          << "text" << m_engine.rttyDecodedText().size()
                          << QStringLiteral("\"%1\"").arg(text);
        if (arg == QLatin1String("all")) {
            QString all = m_engine.rttyDecodedText();
            all.replace(QLatin1Char('\r'), QString());
            for (const QString& l : all.split(QLatin1Char('\n'))) {
                qInfo().noquote() << "shot-plan: rtty text |" << l;
            }
        }
        if (arg == QLatin1String("spots")) {
            // RTTY stations the spots know of, to tune onto one.
            for (const QVariant& v : m_engine.spots()) {
                const QVariantMap sp = v.toMap();
                const QString what = sp.value(QStringLiteral("mode")).toString() + QLatin1Char(' ') + sp.value(QStringLiteral("comment")).toString();
                if (what.contains(QLatin1String("RTTY"), Qt::CaseInsensitive)) {
                    qInfo().noquote() << "shot-plan: rtty spot" << sp.value(QStringLiteral("call")).toString()
                                      << QString::number(sp.value(QStringLiteral("freq")).toDouble(), 'f', 4) << what.left(60);
                }
            }
        }
    } else if (command == QLatin1String("maestroknob")) {
        // maestroknob LETTER WHAT STEPS (roadmap 455's knobs, tested).
        m_engine.maestroKnob(args.value(0), args.value(1), args.value(2).toInt());
        *delayMs = 500;
    } else if (command == QLatin1String("maestropress")) {
        // maestropress LETTER WHAT [hold]
        m_engine.maestroPress(args.value(0), args.value(1), args.value(2) == QLatin1String("hold"));
        *delayMs = 500;
    } else if (command == QLatin1String("maestrokey")) {
        // maestrokey KEY LETTER [hold] [INDEX]
        m_engine.maestroKey(args.value(0), args.value(1), args.value(2) == QLatin1String("hold"), args.value(3).toInt());
        *delayMs = 800;
    } else if (command == QLatin1String("lock")) {
        // lock on|off: the slice's lock, as the info panel's padlock.
        m_engine.setLocked(arg == QLatin1String("on"));
        *delayMs = 600;
    } else if (command == QLatin1String("link")) {
        // link URL: as another program's tune link (roadmap 559).
        m_engine.openLink(QUrl(arg));
        *delayMs = 300;
    } else if (command == QLatin1String("displaypicture")) {
        // displaypicture PATH | off [DIM] (roadmap 163)
        if (args.value(0) == QLatin1String("off")) {
            m_engine.removeDisplayPicture();
        } else {
            qInfo().noquote() << "shot-plan: display picture" << m_engine.setDisplayPicture(QUrl::fromLocalFile(args.value(0)));
        }
        if (args.size() > 1) {
            m_engine.setDisplayPictureDim(args.value(1).toInt());
        }
        *delayMs = 600;
    } else if (command == QLatin1String("kx3key")) {
        // kx3key KEY [hold] (roadmap 558); prints what is on after it.
        m_engine.kx3Key(args.value(0), args.value(1) == QLatin1String("hold"));
        *delayMs = 900;
    } else if (command == QLatin1String("kx3state")) {
        const QVariantMap st = m_engine.kx3State();
        QStringList kv;
        for (auto it = st.cbegin(); it != st.cend(); ++it) {
            kv << it.key() + QLatin1Char('=') + it.value().toString();
        }
        qInfo().noquote() << "shot-plan: kx3" << kv.join(QLatin1Char(' ')) << "error" << m_engine.lastError();
        *delayMs = 200;
    } else if (command == QLatin1String("maestrofn")) {
        // maestrofn KEY ID: an F key's function (0-5).
        m_engine.setMaestroFunction(args.value(0).toInt(), args.value(1));
    } else if (command == QLatin1String("maestrostate")) {
        const QVariantMap st = m_engine.maestroState();
        for (const QString& l : {QStringLiteral("A"), QStringLiteral("B")}) {
            const QVariantMap m = st.value(l).toMap();
            QStringList kv;
            for (auto it = m.cbegin(); it != m.cend(); ++it) {
                kv << it.key() + QLatin1Char('=') + it.value().toString();
            }
            qInfo().noquote() << "shot-plan: maestro" << l << kv.join(QLatin1Char(' '));
        }
        qInfo().noquote() << "shot-plan: maestro bank" << st.value(QStringLiteral("bank")).toInt() << "keys"
                          << st.value(QStringLiteral("keys")).toStringList().join(QLatin1Char('|')) << "follow"
                          << st.value(QStringLiteral("follow")).toBool();
    } else if (command == QLatin1String("txchainset")) {
        // txchainset KEY VALUE: one eSSB chain setting (roadmap 450's test:
        // the chain changed between a recording and its replay).
        if (args.size() >= 2) {
            const QString value = args.at(1);
            // A list with commas (order gate,eq,...), as the chain view's
            // drag sets it (479's test restores it so).
            const QVariant v = value.contains(QLatin1Char(','))      ? QVariant(value.split(QLatin1Char(',')))
                               : value == QLatin1String("true")    ? QVariant(true)
                               : value == QLatin1String("false") ? QVariant(false)
                                                                 : QVariant(value.toDouble());
            m_engine.setTxChain(args.at(0), v);
            qInfo().noquote() << "shot-plan: txchainset" << args.at(0) << value;
        }
    } else if (command == QLatin1String("txchain")) {
        QStringList kv;
        const QVariantMap chain = m_engine.txChain();
        for (auto it = chain.cbegin(); it != chain.cend(); ++it) {
            kv << it.key() + QLatin1Char('=') + it.value().toString();
        }
        qInfo().noquote() << "shot-plan: txchain" << kv.join(QLatin1Char(' '));
    } else if (command == QLatin1String("tnfs")) {
        QStringList list;
        for (const QVariant& v : m_engine.tnfs()) {
            const QVariantMap t = v.toMap();
            list << QStringLiteral("%1@%2/%3Hz/d%4%5").arg(t.value(QStringLiteral("id")).toInt())
                        .arg(t.value(QStringLiteral("freq")).toDouble(), 0, 'f', 6).arg(t.value(QStringLiteral("width")).toInt())
                        .arg(t.value(QStringLiteral("depth")).toInt()).arg(t.value(QStringLiteral("permanent")).toBool() ? QStringLiteral("/p") : QString());
        }
        qInfo().noquote() << "shot-plan: tnfs" << list.size() << list.join(QLatin1Char(' ')) << "frequency"
                          << QString::number(m_engine.frequencyMhz(), 'f', 6) << "pan"
                          << QString::number(m_engine.panCenterMhz() - m_engine.panBandwidthMhz() / 2.0, 'f', 5)
                          << QString::number(m_engine.panCenterMhz() + m_engine.panBandwidthMhz() / 2.0, 'f', 5);
    } else if (command == QLatin1String("layout")) {
        logLayout();
    } else if (command == QLatin1String("size")) {
        const QStringList wh = arg.split(QLatin1Char('x'));
        if (window && wh.size() == 2) {
            window->resize(wh.at(0).toInt(), wh.at(1).toInt());
        }
    } else if (command == QLatin1String("record")) {
        if (arg == QLatin1String("off")) {
            if (m_recordTimer) {
                m_recordTimer->stop();
            }
            if (m_audioFile) {
                m_engine.setRxAudioTestSink({});
                m_audioFile->flush();
            }
            if (m_speechFile) {
                m_engine.setRxSpeechTestSink({});
                m_speechFile->flush();
            }
            qInfo() << "shot-plan: record off at" << m_recordClock.elapsed() << "audio frames" << m_audioFrames;
        } else if (window) {
            const QString dir = QDir(m_outDir).filePath(QStringLiteral("frames"));
            QDir().mkpath(dir);
            if (!m_recordTimer) {
                m_recordTimer = new QTimer(this);
                connect(m_recordTimer, &QTimer::timeout, this, [this, dir] {
                    auto* w = roots().isEmpty() ? nullptr
                                                            : qobject_cast<QQuickWindow*>(roots().constFirst());
                    if (w) {
                        // Grabbed here, written on a pool thread: the window's own
                        // thread is kept to rendering.
                        const QImage frame = w->grabWindow();
                        const QString path = QDir(dir).filePath(QStringLiteral("%1.jpg").arg(m_recordClock.elapsed(), 9, 10, QLatin1Char('0')));
                        QThreadPool::globalInstance()->start([frame, path] { frame.save(path, "JPG", 88); });
                    }
                });
            }
            if (!m_recordClock.isValid()) {
                m_recordClock.start();
            }
            // The RX audio beside the frames, as the speaker gets it: 24 kHz
            // stereo float32 from the record's start, silence where none came.
            if (!m_audioFile) {
                m_audioFile = new QFile(QDir(m_outDir).filePath(QStringLiteral("audio.f32")), this);
                if (m_audioFile->open(QIODevice::WriteOnly)) {
                    m_engine.setRxAudioTestSink([this](const QByteArray& pcm, int rate) { writeAudio(pcm, rate); });
                    qInfo() << "shot-plan: record audio into" << m_audioFile->fileName();
                }
                // RADE's decoded speech beside it (speech.f32, the same timing).
                m_speechFile = new QFile(QDir(m_outDir).filePath(QStringLiteral("speech.f32")), this);
                if (m_speechFile->open(QIODevice::WriteOnly)) {
                    m_engine.setRxSpeechTestSink([this](const QByteArray& pcm) { writeSpeech(pcm); });
                }
            }
            m_recordTimer->start(1000 / std::clamp(arg.toInt(), 1, 60));
            qInfo() << "shot-plan: record" << arg << "fps into" << dir;
        }
    } else if (command == QLatin1String("volume")) {
        m_engine.setAfGain(arg.toDouble());
        *delayMs = 800;
    } else if (command == QLatin1String("mute")) {
        // mute on|off: this app's slice audio. A plan run mutes it at the
        // connect ("change nothing on the radio"); an audio test unmutes it
        // to hear the receive audio (the sink's monitor), then mutes again.
        m_engine.setMuted(arg != QLatin1String("off"));
        qInfo().noquote() << "shot-plan: mute" << (m_engine.muted() ? "on" : "off");
        *delayMs = 800;
    } else if (command == QLatin1String("blockrect")) {
        // blockrect BLOCK X Y W H [land|port]: an own layout's block shown at
        // that place (fractions of the canvas), for a picture of a proposal.
        if (auto* ws = qobject_cast<MobileWorkspace*>(m_engine.workspace())) {
            const QString orientation = args.value(5, QStringLiteral("land"));
            ws->setRect(orientation, arg, QVariantMap{{QStringLiteral("x"), args.value(1).toDouble()},
                                                      {QStringLiteral("y"), args.value(2).toDouble()},
                                                      {QStringLiteral("w"), args.value(3).toDouble()},
                                                      {QStringLiteral("h"), args.value(4).toDouble()}});
            ws->setClosed(orientation, arg, false);
            ws->flush();
            qInfo().noquote() << "shot-plan: block" << arg << "placed" << args.mid(1).join(QLatin1Char(' '));
        }
        *delayMs = 600;
    } else if (command == QLatin1String("layoutitems")) {
        // layoutitems [land|port]: the own layout's blocks in canvas pixels
        // (roadmap 113), to check a gesture's result by numbers.
        const QString orientation = arg.isEmpty() ? QStringLiteral("land") : arg;
        QSizeF canvas;
        for (QObject* root : roots()) {
            for (QObject* o : findNamed(root, QStringLiteral("layoutCanvas"))) {
                if (auto* item = qobject_cast<QQuickItem*>(o)) {
                    canvas = item->size();
                }
            }
        }
        auto* ws = qobject_cast<MobileWorkspace*>(m_engine.workspace());
        if (ws) {
            qInfo().noquote() << "shot-plan: layout" << ws->activeLabel() << orientation << "canvas"
                              << canvas.width() << "x" << canvas.height();
            for (const QVariant& v : ws->items(orientation)) {
                const QVariantMap m = v.toMap();
                const auto px = [&](const char* k, double size) {
                    return QString::number(std::lround(m.value(QLatin1String(k)).toDouble() * size));
                };
                qInfo().noquote() << "shot-plan: block" << m.value(QStringLiteral("block")).toString()
                                  << "x" << px("x", canvas.width()) << "y" << px("y", canvas.height())
                                  << "w" << px("w", canvas.width()) << "h" << px("h", canvas.height())
                                  << (m.value(QStringLiteral("closed")).toBool() ? "closed" : "")
                                  << "z" << m.value(QStringLiteral("z")).toInt();
            }
        }
        *delayMs = 100;
    } else if (command == QLatin1String("where")) {
        // Where things are, for a plan's coordinates: every visible control
        // showing TEXT (or named NAME with @NAME), | between them.
        for (const QString& want : args.join(QLatin1Char(' ')).split(QLatin1Char('|'), Qt::SkipEmptyParts)) {
            const bool byName = want.startsWith(QLatin1Char('@'));
            for (QObject* root : roots()) {
                for (QObject* o : byName ? findNamed(root, want.mid(1)) : allObjects(root)) {
                    auto* item = qobject_cast<QQuickItem*>(o);
                    if (!item || !seen(item)) {
                        continue;
                    }
                    if (!byName && item->property("text").toString().replace(QChar(0x2212), QLatin1Char('-')) != want) {
                        continue;
                    }
                    const QRectF r = item->mapRectToScene(QRectF(0, 0, item->width(), item->height()));
                    qInfo().noquote() << QStringLiteral("shot-plan: where %1 at %2,%3 %4x%5").arg(want)
                                             .arg(qRound(r.x())).arg(qRound(r.y())).arg(qRound(r.width())).arg(qRound(r.height()));
                }
            }
        }
        *delayMs = 100;
    } else if (command == QLatin1String("radiocmd")) {
        // radiocmd TEXT: a command to the radio as this app's own client
        // sends them, for a protocol question a plan answers on the radio
        // (roadmap 162: does "profile transmit create" write over a profile
        // of that name). The answer is logged as radio-commands: "..." ->
        // 0xCODE. Not among the plan lines a device takes (DevLink.cpp).
        // {slice} stands for this client's active slice's id, so a plan never
        // names a slice number that may be another client's.
        m_engine.devCommand(args.join(QLatin1Char(' '))
                                .replace(QStringLiteral("{slice}"), QString::number(m_engine.activeSliceId())));
        *delayMs = 1500;
    } else if (command == QLatin1String("cuttext")) {
        // cuttext [TAG]: every text on screen that does not show whole, by
        // numbers (roadmap 164: a radio's name cut to "★ OT…" at a large
        // text size on a narrow phone, passed in pictures before). cut: the
        // text is elided or lost lines; wide: it paints past its own box
        // (over its neighbour or under a clip); clip: its box ends past the
        // side of the frame that holds it; out: its box ends outside
        // the window at a side; off: above or below it. TAG names the view
        // in the log.
        int texts = 0;
        int found = 0;
        for (QObject* root : roots()) {
            const auto* rootWindow = qobject_cast<QQuickWindow*>(root);
            const qreal windowWidth = rootWindow ? rootWindow->width() : 0;
            const qreal windowHeight = rootWindow ? rootWindow->height() : 0;
            for (QObject* o : allObjects(root)) {
                auto* item = qobject_cast<QQuickItem*>(o);
                if (!item || !item->inherits("QQuickText") || !seen(item)) {
                    continue;
                }
                const QString text = item->property("text").toString();
                if (text.trimmed().isEmpty() || item->width() <= 0) {
                    continue;
                }
                ++texts;
                const QRectF r = item->mapRectToScene(QRectF(0, 0, item->width(), item->height()));
                const qreal natural = item->implicitWidth();
                const qreal painted = item->property("contentWidth").toReal();
                const bool wraps = item->property("wrapMode").toInt() != 0;
                // Shrunk to fit its box (fontSizeMode): drawn smaller, not cut.
                const bool fitted = item->property("fontSizeMode").toInt() != 0;
                QString kind;
                if (item->property("truncated").toBool()) {
                    kind = QStringLiteral("cut");
                } else if (!wraps && !fitted && painted > item->width() + 1.0) {
                    kind = QStringLiteral("wide");
                } else if (windowWidth > 0 && (r.left() < -1.0 || r.right() > windowWidth + 1.0)) {
                    kind = QStringLiteral("out");
                } else if (windowHeight > 0 && (r.top() < -1.0 || r.bottom() > windowHeight + 1.0)) {
                    // Above or below the window with nothing clipping it: a
                    // dialog taller than the screen (its last rows and
                    // buttons out of reach).
                    kind = QStringLiteral("off");
                }
                // Cut at a side by a frame that does not scroll sideways (a
                // tab whose row is wider than the pinned column: roadmap 544).
                for (const QQuickItem* p = item->parentItem(); p && kind.isEmpty(); p = p->parentItem()) {
                    if (!p->clip() || p->width() <= 0 || p->property("contentWidth").toReal() > p->width() + 1.0) {
                        continue;
                    }
                    const QRectF in = item->mapRectToItem(p, QRectF(0, 0, item->width(), item->height()));
                    if ((in.left() < -1.0 || in.right() > p->width() + 1.0) && in.bottom() > 0 && in.top() < p->height()) {
                        kind = QStringLiteral("clip");
                    }
                }
                if (kind.isEmpty()) {
                    continue;
                }
                ++found;
                // The nearest named item above it says where it is.
                QString place;
                for (const QQuickItem* i = item; i && place.isEmpty(); i = i->parentItem()) {
                    place = i->objectName();
                }
                QString shown = text;
                shown.replace(QLatin1Char('\n'), QLatin1Char(' '));
                qInfo().noquote() << QStringLiteral("shot-plan: cuttext %1 %2 \"%3\" has %4 needs %5 px %6 at %7,%8 in %9")
                                         .arg(arg.isEmpty() ? QStringLiteral("-") : arg, kind, shown.left(48))
                                         .arg(qRound(item->width())).arg(qRound(wraps ? painted : natural))
                                         .arg(item->property("font").value<QFont>().pixelSize())
                                         .arg(qRound(r.x())).arg(qRound(r.y()))
                                         .arg(place.isEmpty() ? QStringLiteral("?") : place);
            }
        }
        qInfo().noquote() << QStringLiteral("shot-plan: cuttext %1 total %2 of %3 texts on screen")
                                 .arg(arg.isEmpty() ? QStringLiteral("-") : arg).arg(found).arg(texts);
        *delayMs = 100;
    } else if (command == QLatin1String("caption")) {
        // Timed by the line log above while recording.
    } else {
        qWarning() << "shot-plan: unknown command" << command;
        m_failed = true;
    }
}

} // namespace AetherSDR::mobile
