// Spot alerts and the spotter's place (roadmap 132; the user, 2026-11-22:
// "metsästää tiettyä asemaa spottina ... kun vk9xy on äänessä tulisi siitä
// spotti häly tai jos metsästän puuttuvaa dxcc", and spots "OH:sta annettu,
// koska silloin se on mahdollista kuulla").
//
// Every spot is the radio's (spotSources, 131). Spotted from (the View tab)
// keeps the display to spots whose spotter is anywhere, on this station's
// continent or in its country, by the cty lookup of the spotter's call (a
// skimmer's -# and an SSID dropped); a spotter the lookup does not know
// passes. Alerts go by OksaSDR Alert's rules (SpotRules, roadmap 563; Setup ›
// Alert), each with its own bands, modes and Heard in: a spot that fits one
// pops up in the middle of the screen (Tune goes there), with a sound and,
// while the app is away from the front, a notification. A call alerts once
// per band in 30 minutes. Until build 274 there was one watch list, one
// choice of needed DXCC and New park, all through the display's Spotted from:
// they become rules the first time.

#include "MobileEngine.h"

#include "AlertPush.h"
#include "PushNotes.h"
#include "QsoLog.h"
#include "WatchedSpot.h"

#include "core/AppSettings.h"
#include "core/CtyDatParser.h"
#include "core/SpotModeResolver.h"
#include "models/RadioModel.h"
#include "models/SpotModel.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLoggingCategory>
#include <QPointer>
#include <QRegularExpression>
#include <QSoundEffect>
#include <QTimer>
#include <QUrlQuery>
#include <QUuid>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
const QString kFromKey = QStringLiteral("MobileSpotFrom");
const QString kWatchKey = QStringLiteral("MobileSpotWatch");
const QString kDxccKey = QStringLiteral("MobileSpotAlertDxcc");
const QString kNewParkKey = QStringLiteral("MobileSpotAlertNewPark");
const QString kSoundKey = QStringLiteral("MobileSpotAlertSound");
const QString kNotifyKey = QStringLiteral("MobileSpotAlertNotify");
const QString kRulesKey = QStringLiteral("MobileAlertRules");
const QString kReachKey = QStringLiteral("MobileAlertReach");      // "4m,2m"
const QString kDeviceKey = QStringLiteral("MobileAlertDevice");
const QString kOwnCallKey = QStringLiteral("MobileAlertOwnCall");
const QString kQuietKey = QStringLiteral("MobileAlertQuiet");        // "True"
const QString kQuietFromKey = QStringLiteral("MobileAlertQuietFrom");  // minutes
const QString kQuietToKey = QStringLiteral("MobileAlertQuietTo");
const QString kMutedKey = QStringLiteral("MobileAlertMutedUntil");   // ms since 1970
constexpr int kMuteMaxMin = 24 * 60;
constexpr int kWatchStartMs = 15 * 1000;
constexpr int kReachMs = 4 * 1000;   // the radio tells its transverters after it has connected
constexpr qint64 kAlertAgainMs = 30LL * 60 * 1000;
constexpr int kQueueMax = 20;

// A callsign as the cty lookup takes it: a skimmer's "-#" and an SSID's
// "-2" dropped, upper case.
QString baseCall(QString call)
{
    call = call.trimmed().toUpper();
    const int dash = call.indexOf(QLatin1Char('-'));
    return dash > 0 ? call.left(dash) : call;
}

bool on(const QString& key, bool fallback)
{
    const QVariant v = AppSettings::instance().value(key);
    if (!v.isValid() || v.isNull()) {
        return fallback;
    }
    return v.toString() == QLatin1String("True");
}

struct WhatKey { SpotRule::What what; const char* key; };
constexpr WhatKey kWhats[] = {{SpotRule::What::Calls, "calls"},
                              {SpotRule::What::Needed, "needed"},
                              {SpotRule::What::Countries, "countries"},
                              {SpotRule::What::NewPark, "newPark"},
                              {SpotRule::What::Places, "places"}};

QString newRuleId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
}

// Something to hunt: a rule without it waits for its calls.
// A letter and a digit in it: the demo radio's DEMO is nobody's callsign.
bool isCallsign(const QString& call)
{
    return std::any_of(call.begin(), call.end(), [](QChar c) { return c.isDigit(); })
        && std::any_of(call.begin(), call.end(), [](QChar c) { return c.isLetter(); });
}

QString clock(int minute)
{
    return QStringLiteral("%1:%2").arg(minute / 60).arg(minute % 60, 2, 10, QLatin1Char('0'));
}
} // namespace

void MobileEngine::setupSpotAlerts()
{
    loadAlertRules();
    SpotModel& spots = m_session.radioModel().spotModel();
    connect(&spots, &SpotModel::spotAdded, this, [this](const SpotData& s) { checkSpotAlert(s); });
    // The own country and continent on the buttons come with the callsign.
    connect(this, &MobileEngine::callsignChanged, this, &MobileEngine::spotAlertSettingsChanged);
    connect(this, &MobileEngine::callsignChanged, this, &MobileEngine::alertRulesChanged);
    connect(this, &MobileEngine::connectionStateChanged, this, &MobileEngine::alertStatusChanged);
    connect(this, &MobileEngine::callsignChanged, this, [this] {
        const QString call = dxCallsign();
        AppSettings& settings = AppSettings::instance();
        if (isCallsign(call) && call != settings.value(kOwnCallKey).toString()) {
            settings.setValue(kOwnCallKey, call);
            settings.save();
        }
    });
    // Roadmap 555: the needed DXCC on the tags follow the log, New DXCC and
    // a logbook set up, read or forgotten.
    connect(this, &MobileEngine::qsoLogChanged, this, [this] {
        m_wkDirty = true;  // setupDigi's own connection comes after this one
        spotDxccLogMoved();
    });
    connect(this, &MobileEngine::onlineLogChanged, this, &MobileEngine::spotDxccLogMoved);
    connect(this, &MobileEngine::qrzLogChanged, this, &MobileEngine::spotDxccLogMoved);
    connect(this, &MobileEngine::sharedAdifChanged, this, &MobileEngine::spotDxccLogMoved);
    connect(this, &MobileEngine::lotwChanged, this, &MobileEngine::spotDxccLogMoved);
    setupAlertPush();
    // The watch follows the rules, the front and the connection, a while
    // later: a start or a change of radio does not log in to the cluster and
    // straight out again.
    m_alertWatchTimer.setSingleShot(true);
    connect(&m_alertWatchTimer, &QTimer::timeout, this, &MobileEngine::updateAlertWatch);
    const auto later = [this] { m_alertWatchTimer.start(m_alertWatch && m_alertWatch->running() ? 2000 : kWatchStartMs); };
    for (const auto change : {&MobileEngine::alertRulesChanged, &MobileEngine::connectionStateChanged, &MobileEngine::callsignChanged,
                              &MobileEngine::dxClusterChanged}) {
        connect(this, change, this, later);
    }
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, later);
    later();
}

// What the watch reads: the cluster chosen in Setup › Spots and the park
// programs.
SpotWatch::Feeds MobileEngine::alertFeeds() const
{
    SpotWatch::Feeds feeds;
    const QVariantMap cluster = dxCluster();
    // An SSID of its own: a cluster lets a call on once, and the app's own
    // login, another device of the operator or a logger may be there.
    QString call = baseCall(ownCall());
    const QStringList parts = call.split(QLatin1Char('/'));
    call = *std::max_element(parts.begin(), parts.end(), [](const QString& a, const QString& b) { return a.size() < b.size(); });
    if (!call.isEmpty()) {
        int n = 0;
        for (const QChar c : alertDeviceId()) {
            n = (n * 31 + c.unicode()) % 1009;
        }
        static constexpr int kSsids[] = {2, 3, 4, 5, 6, 7, 8, 10, 11, 12, 13, 14, 15};
        feeds.login = QStringLiteral("%1-%2").arg(call).arg(kSsids[n % int(std::size(kSsids))]);
        feeds.host = cluster.value(QStringLiteral("host")).toString().trimmed();
        feeds.port = quint16(cluster.value(QStringLiteral("port")).toInt());
        feeds.afterLogin = {QStringLiteral("set/skimmer"), QStringLiteral("set/ft8"), QStringLiteral("set/ft4")};
    }
    feeds.pota = true;
    feeds.wwff = true;
    return feeds;
}

// The public sources (the cluster chosen in Setup › Spots with its skimmers,
// the park programs) read by the app itself while an alert is on, whether a
// radio is connected or not and whatever goes onto the radio: an alert must
// not depend on the display's own choices. On a phone or a tablet only while
// the app runs: in front, or in the background with the radio.
void MobileEngine::updateAlertWatch()
{
    SpotWatch::Feeds feeds;
    const bool hunting = std::any_of(m_alertRules.begin(), m_alertRules.end(), [](const SpotRule& r) { return r.on && spotRuleComplete(r); });
#if defined(Q_OS_IOS) || defined(Q_OS_ANDROID)
    const bool runs = m_connected || QGuiApplication::applicationState() == Qt::ApplicationActive;
#else
    const bool runs = true;
#endif
    if (hunting && runs) {
        feeds = alertFeeds();
    }
    if (!m_alertWatch) {
        if (!feeds.any()) {
            return;
        }
        m_alertWatch = new SpotWatch(this);
        m_alertWatch->setAgent("OksaSDR/" + QCoreApplication::applicationVersion().toLatin1());
        connect(m_alertWatch, &SpotWatch::spot, this, [this](const WatchedSpot& s) {
            // The list as it was when the watch began is no news.
            if (!s.old) {
                considerAlert(s, -1);
            }
        });
        connect(m_alertWatch, &SpotWatch::stateChanged, this, &MobileEngine::alertStatusChanged);
    }
    m_alertWatch->setFeeds(feeds);
}

QString MobileEngine::spotFrom() const
{
    const QString v = AppSettings::instance().value(kFromKey, QStringLiteral("anywhere")).toString();
    return v == QLatin1String("continent") || v == QLatin1String("country") ? v : QStringLiteral("anywhere");
}

void MobileEngine::setSpotFrom(const QString& from)
{
    const QString v = from == QLatin1String("continent") || from == QLatin1String("country") ? from : QStringLiteral("anywhere");
    if (v == spotFrom()) {
        return;
    }
    AppSettings::instance().setValue(kFromKey, v);
    AppSettings::instance().save();
    qCInfo(lcMobile).noquote() << "spots: spotted from" << v;
    m_dxSpotsFarAway = 0;
    applyRbnToCluster();   // the cluster's skimmer filter follows (136)
    emit spotsChanged();
    emit spotAlertSettingsChanged();
}

// A random name of this device, for its own SSID at a cluster.
QString MobileEngine::alertDeviceId()
{
    AppSettings& settings = AppSettings::instance();
    QString id = settings.value(kDeviceKey).toString();
    if (QUuid::fromString(id).isNull()) {
        id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        settings.setValue(kDeviceKey, id);
        settings.save();
    }
    return id;
}

// The station's callsign, also before a radio is connected: the last one's.
QString MobileEngine::ownCall() const
{
    const QString call = dxCallsign();
    return isCallsign(call) ? call : AppSettings::instance().value(kOwnCallKey).toString();
}

// This station's own place: the radio's callsign (or the cluster login).
QVariantMap MobileEngine::ownPlace() const
{
    const DxccEntity* e = m_cty ? m_cty->entityForCallsign(baseCall(ownCall())) : nullptr;
    if (!e) {
        return {};
    }
    return {{QStringLiteral("prefix"), e->primaryPrefix}, {QStringLiteral("country"), e->name},
            {QStringLiteral("continent"), e->continent}};
}

bool MobileEngine::spotFromOk(const QString& spotter) const
{
    const QString from = spotFrom();
    if (from == QLatin1String("anywhere") || !m_cty) {
        return true;
    }
    const DxccEntity* mine = m_cty->entityForCallsign(baseCall(dxCallsign()));
    const DxccEntity* theirs = m_cty->entityForCallsign(baseCall(spotter));
    if (!mine || !theirs) {
        return true;  // a place not known: not kept out
    }
    return from == QLatin1String("country") ? theirs->primaryPrefix == mine->primaryPrefix
                                             : theirs->continent == mine->continent;
}

// How an alert shows while the app is in front (roadmap 563, four wishes of
// Ian Gilchrist VK1HF in one setting): on the display, as the system's
// notification, or as a notification only during a QSO.
static QString alertFront()
{
    const QString how = AppSettings::instance().value(QStringLiteral("MobileSpotAlertFront"), QStringLiteral("display")).toString();
    return how == QLatin1String("notification") || how == QLatin1String("qso") ? how : QStringLiteral("display");
}
// "17:40", with the day when it is not today.
static QString mutedUntilText(qint64 ms)
{
    const QDateTime end = QDateTime::fromMSecsSinceEpoch(ms);
    return end.date() == QDate::currentDate() ? end.toString(QStringLiteral("HH:mm"))
                                              : QLocale(QLocale::English).toString(end, QStringLiteral("ddd HH:mm"));
}
// A QSO goes on for this long after the last transmission.
static constexpr qint64 kQsoMs = 5 * 60 * 1000;

QVariantMap MobileEngine::spotAlertSettings() const
{
    const QVariantMap own = ownPlace();
    return {{QStringLiteral("sound"), on(kSoundKey, true)},
            {QStringLiteral("notify"), !on(kNotifyKey, false) ? QStringLiteral("off")
                                           : alertClosed()    ? QStringLiteral("closed")
                                                              : QStringLiteral("background")},
            {QStringLiteral("front"), alertFront()},
            {QStringLiteral("mutedUntil"), alertsMuted() ? mutedUntilText(m_alertMutedUntilMs) : QString()},
            {QStringLiteral("quiet"), m_alertQuiet.on},
            {QStringLiteral("quietFrom"), clock(m_alertQuiet.fromMinute)},
            {QStringLiteral("quietTo"), clock(m_alertQuiet.toMinute)},
            {QStringLiteral("from"), spotFrom()},
            {QStringLiteral("ownPrefix"), own.value(QStringLiteral("prefix"))},
            {QStringLiteral("ownContinent"), own.value(QStringLiteral("continent"))},
            {QStringLiteral("ownCountry"), own.value(QStringLiteral("country"))},
            {QStringLiteral("active"), spotAlertsActive()},
            {QStringLiteral("radio"), linkAsksRadio() ? QStringLiteral("list") : QStringLiteral("last")}};
}

// Roadmap 583 (Manoj Ramawarrier VU2CPL): *All* took every band, and an HF
// station got the 2 m and 70 cm alerts it could not tune to.
void MobileEngine::readAlertReach()
{
    if (!m_connected) {
        return;
    }
    static constexpr struct { const char* band; double mhz; } kAbove[] = {
        {"4m", 70.2}, {"2m", 144.3}, {"1.25m", 222.1}, {"70cm", 432.2}, {"33cm", 902.1}, {"23cm", 1296.2}, {"13cm", 2320.2}, {"3cm", 10368.2}};
    QStringList reach;
    for (const auto& b : kAbove) {
        if (radioReaches(b.mhz)) {
            reach << QString::fromLatin1(b.band);
        }
    }
    if (reach == m_alertReach) {
        return;
    }
    m_alertReach = reach;
    AppSettings::instance().setValue(kReachKey, reach.join(QLatin1Char(',')));
    AppSettings::instance().save();
    qCInfo(lcMobile).noquote() << "alerts: above 6 m the radio reaches" << (reach.isEmpty() ? QStringLiteral("nothing") : reach.join(QLatin1Char(' ')));
    // The watch of a closed app is told what All is now.
    emit alertRulesChanged();
}

void MobileEngine::loadAlertRules()
{
    AppSettings& settings = AppSettings::instance();
    m_alertReach = settings.value(kReachKey).toString().split(QLatin1Char(','), Qt::SkipEmptyParts);
    m_alertReachTimer.setSingleShot(true);
    m_alertReachTimer.setInterval(kReachMs);
    connect(&m_alertReachTimer, &QTimer::timeout, this, &MobileEngine::readAlertReach);
    const auto readSoon = [this] {
        if (!m_alertReachTimer.isActive()) {
            m_alertReachTimer.start();
        }
    };
    connect(&m_session.radioModel(), &RadioModel::infoChanged, this, readSoon);
    connect(this, &MobileEngine::connectionStateChanged, this, readSoon);
    m_alertMutedUntilMs = settings.value(kMutedKey).toString().toLongLong();
    // Muted from a notification while the app was closed (Android).
    if (const qint64 kept = keptAlertsMuted(); kept >= 0) {
        m_alertMutedUntilMs = kept;
    }
    m_alertMuteTimer.setSingleShot(true);
    connect(&m_alertMuteTimer, &QTimer::timeout, this, &MobileEngine::showMuteEnd);
    showMuteEnd();
    m_alertQuiet.on = on(kQuietKey, false);
    m_alertQuiet.fromMinute = std::clamp(settings.value(kQuietFromKey, 22 * 60).toInt(), 0, 1439);
    m_alertQuiet.toMinute = std::clamp(settings.value(kQuietToKey, 7 * 60).toInt(), 0, 1439);
    const QString kept = settings.value(kRulesKey).toString();
    if (!kept.isEmpty()) {
        m_alertRules = spotRulesFromJson(QJsonDocument::fromJson(kept.toUtf8()).array());
        qCInfo(lcMobile) << "alerts:" << m_alertRules.size() << "rules";
        return;
    }
    // The settings up to build 274, each its own rule, heard from where the
    // display's Spotted from allowed.
    const QString from = spotFrom() == QLatin1String("anywhere") ? QString() : spotFrom();
    SpotRule r;
    r.from = from;
    r.calls = spotRuleCalls(settings.value(kWatchKey).toString());
    if (!r.calls.isEmpty()) {
        r.id = newRuleId();
        m_alertRules << r;
    }
    const QString dxcc = settings.value(kDxccKey, QStringLiteral("off")).toString();
    if (dxcc == QLatin1String("band") || dxcc == QLatin1String("any")) {
        SpotRule n;
        n.id = newRuleId();
        n.from = from;
        n.what = SpotRule::What::Needed;
        n.neededOnBand = dxcc == QLatin1String("band");
        m_alertRules << n;
    }
    if (on(kNewParkKey, false)) {
        SpotRule n;
        n.id = newRuleId();
        n.from = from;
        n.what = SpotRule::What::NewPark;
        m_alertRules << n;
    }
    if (!m_alertRules.isEmpty()) {
        qCInfo(lcMobile) << "alerts: the old settings are now" << m_alertRules.size() << "rules";
        saveAlertRules();
    }
}

void MobileEngine::saveAlertRules()
{
    AppSettings::instance().setValue(
        kRulesKey, QString::fromUtf8(QJsonDocument(spotRulesToJson(m_alertRules)).toJson(QJsonDocument::Compact)));
    AppSettings::instance().save();
    emit alertRulesChanged();
    emit alertStatusChanged();
    emit spotAlertSettingsChanged();
}

QVariantList MobileEngine::alertRules() const
{
    const QVariantMap own = ownPlace();
    const auto upper = [](const QStringList& l) { return l.join(QStringLiteral(", ")); };
    QVariantList list;
    for (const SpotRule& r : m_alertRules) {
        QVariantMap m{{QStringLiteral("id"), r.id}, {QStringLiteral("on"), r.on},
                      {QStringLiteral("neededOnBand"), r.neededOnBand}, {QStringLiteral("bands"), r.bands},
                      {QStringLiteral("modes"), r.modes}, {QStringLiteral("from"), r.from}, {QStringLiteral("complete"), spotRuleComplete(r)}};
        QString name;
        QString text;
        QString hint;
        switch (r.what) {
        case SpotRule::What::Calls:
            text = upper(r.calls);
            name = text.isEmpty() ? tr("No calls yet") : text;
            break;
        case SpotRule::What::Needed:
            name = r.neededOnBand ? tr("Needed DXCC, on the band") : tr("Needed DXCC, new");
            break;
        case SpotRule::What::Countries: {
            text = upper(r.countries);
            name = text.isEmpty() ? tr("No countries yet") : text;
            QStringList names;
            for (const QString& c : r.countries) {
                const DxccEntity* e = m_cty ? m_cty->entityByPrefix(c) : nullptr;
                names << (e ? e->name : tr("%1 is not known").arg(c));
            }
            hint = names.join(QStringLiteral(", "));
            break;
        }
        case SpotRule::What::NewPark:
            name = tr("New park");
            break;
        case SpotRule::What::Places:
            text = upper(r.places);
            name = text.isEmpty() ? tr("No parks or summits yet") : text;
            break;
        }
        for (const WhatKey& w : kWhats) {
            if (w.what == r.what) {
                m.insert(QStringLiteral("what"), QString::fromLatin1(w.key));
            }
        }
        // "40m 20m · CW, Digital · heard in EU"
        QStringList modes;
        for (const QString& mode : r.modes) {
            modes << (mode == QLatin1String("PHONE") ? tr("Phone") : mode == QLatin1String("DIGITAL") ? tr("Digital") : mode);
        }
        QStringList sub;
        if (r.bands.isEmpty() && r.modes.isEmpty()) {
            sub << tr("All bands and modes");
        } else {
            sub << (r.bands.isEmpty() ? tr("All bands") : r.bands.join(QLatin1Char(' ')))
                << (r.modes.isEmpty() ? tr("All modes") : modes.join(QStringLiteral(", ")));
        }
        if (!r.from.isEmpty()) {
            const QString place = r.from == QLatin1String("country") ? own.value(QStringLiteral("prefix")).toString()
                                                                     : own.value(QStringLiteral("continent")).toString();
            sub << (!place.isEmpty() ? tr("heard in %1").arg(place)
                    : r.from == QLatin1String("country") ? tr("heard in your country") : tr("heard on your continent"));
        }
        m.insert(QStringLiteral("text"), text);
        m.insert(QStringLiteral("name"), name);
        m.insert(QStringLiteral("hint"), hint);
        m.insert(QStringLiteral("sub"), sub.join(QStringLiteral(" · ")));
        list << m;
    }
    return list;
}

QString MobileEngine::addAlertRule()
{
    SpotRule r;
    r.id = newRuleId();
    m_alertRules << r;
    qCInfo(lcMobile) << "alerts: a new rule, now" << m_alertRules.size();
    saveAlertRules();
    return r.id;
}

void MobileEngine::removeAlertRule(const QString& id)
{
    if (m_alertRules.removeIf([&id](const SpotRule& r) { return r.id == id; }) > 0) {
        qCInfo(lcMobile) << "alerts: a rule removed, now" << m_alertRules.size();
        saveAlertRules();
    }
}

void MobileEngine::setAlertRule(const QString& id, const QString& key, const QVariant& value)
{
    const auto it = std::find_if(m_alertRules.begin(), m_alertRules.end(), [&id](const SpotRule& r) { return r.id == id; });
    if (it == m_alertRules.end()) {
        return;
    }
    const SpotRule before = *it;
    const QString v = value.toString();
    // One of a list on or off; "" clears it: all of them.
    const auto toggle = [&v](QStringList& list) {
        if (v.isEmpty()) {
            list.clear();
        } else if (!list.removeAll(v)) {
            list << v;
        }
    };
    if (key == QLatin1String("on")) {
        it->on = value.toBool();
    } else if (key == QLatin1String("what")) {
        for (const WhatKey& w : kWhats) {
            if (v == QLatin1String(w.key)) {
                it->what = w.what;
            }
        }
    } else if (key == QLatin1String("text")) {
        if (it->what == SpotRule::What::Calls) {
            it->calls = spotRuleCalls(v);
        } else if (it->what == SpotRule::What::Places) {
            it->places = spotRulePlaces(v);
        } else if (it->what == SpotRule::What::Countries) {
            // Any prefix or call of the country: VK9X, ZL1, JA1ABC.
            it->countries.clear();
            for (const QString& c : spotRuleCalls(v)) {
                const DxccEntity* e = m_cty ? m_cty->entityByPrefix(c) : nullptr;
                if (!e && m_cty) {
                    e = m_cty->entityForCallsign(c);
                }
                const QString prefix = e ? e->primaryPrefix : c;
                if (!it->countries.contains(prefix)) {
                    it->countries << prefix;
                }
            }
        }
    } else if (key == QLatin1String("neededOnBand")) {
        it->neededOnBand = value.toBool();
    } else if (key == QLatin1String("band")) {
        toggle(it->bands);
        // In the order of the bands, not of the taps.
        const auto metres = [](const QString& b) {
            return b.endsWith(QLatin1String("cm")) ? b.chopped(2).toDouble() / 100.0 : b.chopped(1).toDouble();
        };
        std::sort(it->bands.begin(), it->bands.end(),
                  [&metres](const QString& a, const QString& b) { return metres(a) > metres(b); });
    } else if (key == QLatin1String("mode")) {
        toggle(it->modes);
    } else if (key == QLatin1String("from")) {
        it->from = v == QLatin1String("continent") || v == QLatin1String("country") ? v : QString();
    }
    if (*it == before) {
        return;
    }
    qCInfo(lcMobile).noquote() << "alerts: rule" << id << key << "changed";
    saveAlertRules();
}

QString MobileEngine::alertStatus() const
{
    QStringList line;
    int active = 0;
    for (const SpotRule& r : m_alertRules) {
        active += r.on && spotRuleComplete(r) ? 1 : 0;
    }
    if (alertsMuted()) {
        line << tr("All alerts are muted until %1.").arg(mutedUntilText(m_alertMutedUntilMs));
    }
    if (active == 0) {
        line << tr("No alert is on.");
    } else {
        QStringList hearing = m_alertWatch ? m_alertWatch->hearing() : QStringList();
        // "No radio needed" only while a source of the app's own is heard
        // (575: it stood after "the radio's spots" alone).
        const bool own = !hearing.isEmpty();
        if (m_connected) {
            hearing << tr("the radio's spots");
        }
        const QString heard = hearing.join(QStringLiteral(", "));
        line << (hearing.isEmpty() ? tr("The watch is starting…")
                 : own             ? tr("Watching: %1. No radio needed.").arg(heard)
                                   : tr("Watching: %1.").arg(heard));
    }
    if (const QString closed = alertPushStatus(); active > 0 && !closed.isEmpty()) {
        line << closed;
    }
    if (!m_lastAlert.isEmpty()) {
        line << tr("Last alert: %1, %2, %3 UTC.")
                    .arg(m_lastAlert.value(QStringLiteral("call")).toString(),
                         (m_lastAlert.value(QStringLiteral("band")).toString() + QLatin1Char(' ')
                          + m_lastAlert.value(QStringLiteral("mode")).toString()).trimmed(),
                         m_lastAlert.value(QStringLiteral("time")).toString());
    }
    return line.join(QLatin1Char(' '));
}

bool MobileEngine::spotAlertsActive() const
{
    return std::any_of(m_alertRules.begin(), m_alertRules.end(), [](const SpotRule& r) { return r.on; });
}

void MobileEngine::setSpotAlertSetting(const QString& key, const QVariant& value)
{
    AppSettings& settings = AppSettings::instance();
    const auto keepOn = [&settings](const QString& k, bool v) {
        settings.setValue(k, v ? QStringLiteral("True") : QStringLiteral("False"));
    };
    if (key == QLatin1String("sound")) {
        keepOn(kSoundKey, value.toBool());
    } else if (key == QLatin1String("notify")) {
        const QString how = value.toString();
        const bool any = how == QLatin1String("background") || how == QLatin1String("closed");
        keepOn(kNotifyKey, any);
        setAlertClosed(how == QLatin1String("closed"));
        if (any) {
            requestNotifications();
        }
    } else if (key == QLatin1String("front")) {
        settings.setValue(QStringLiteral("MobileSpotAlertFront"), value.toString());
        if (value.toString() != QLatin1String("display")) {
            requestNotifications();
        }
    } else if (key == QLatin1String("radio")) {
        setLinkAsksRadio(value.toString() == QLatin1String("list"));
    } else if (key == QLatin1String("quiet")) {
        m_alertQuiet.on = value.toBool();
        keepOn(kQuietKey, m_alertQuiet.on);
    } else if (key == QLatin1String("quietFrom") || key == QLatin1String("quietTo")) {
        // "22", "22:30" or "2230".
        static const QRegularExpression re(QStringLiteral("^\\s*(\\d{1,2})(?:[:.\\s]?(\\d{2}))?\\s*$"));
        const QRegularExpressionMatch m = re.match(value.toString());
        const int hour = m.captured(1).toInt();
        const int minute = m.captured(2).toInt();
        if (m.hasMatch() && hour < 24 && minute < 60) {
            const bool from = key == QLatin1String("quietFrom");
            (from ? m_alertQuiet.fromMinute : m_alertQuiet.toMinute) = hour * 60 + minute;
            settings.setValue(from ? kQuietFromKey : kQuietToKey, hour * 60 + minute);
        }
    } else {
        return;
    }
    settings.save();
    emit spotAlertSettingsChanged();
}

// Why a spot would alert (the first rule that fits), empty if none does;
// also asked before a busy feed's spot is dropped (roadmap 136).
QString MobileEngine::spotAlertReason(const WatchedSpot& spot)
{
    if (!spotAlertsActive() || spot.call.isEmpty() || spot.mhz <= 0.0) {
        return {};
    }
    const QString call = spot.call.trimmed().toUpper();
    const QString own = baseCall(ownCall());
    if (call == own) {
        return {};
    }
    SpotFacts f;
    f.call = call;
    f.band = QsoLog::bandOf(spot.mhz);
    f.reached = spot.mhz <= 54.0 || m_alertReach.contains(f.band) || (m_connected && radioReaches(spot.mhz));
    // A bare spot's mode, as the alert sender tells it (SpotWatch): an FT8 /
    // FT4 frequency, else the band's part.
    f.mode = spot.mode.trimmed().toUpper();
    if (f.mode.isEmpty()) {
        f.mode = modeByDigitalFrequency(spot.mhz);
    }
    if (f.mode.isEmpty()) {
        f.mode = SpotModeResolver::inferSpotModeFromBand(spot.mhz).toUpper();
    }
    const DxccEntity* dx = m_cty ? m_cty->entityForCallsign(call) : nullptr;
    const DxccEntity* mine = m_cty ? m_cty->entityForCallsign(own) : nullptr;
    const DxccEntity* theirs = m_cty ? m_cty->entityForCallsign(baseCall(spot.spotter)) : nullptr;
    f.country = dx ? dx->primaryPrefix : QString();
    f.ownCountry = mine ? mine->primaryPrefix : QString();
    f.ownContinent = mine ? mine->continent : QString();
    f.spotterCountry = theirs ? theirs->primaryPrefix : QString();
    f.spotterContinent = theirs ? theirs->continent : QString();
    // As the tags of By my log (roadmap 555): not while the log is still being
    // read, nor for a call whose country is not certain.
    f.needed = logReading() ? 0 : std::max(0, spotDxccNeed(call, f.band));
    // Roadmap 274: an activator (POTA / WWFF lists) in a park not hunted.
    const QString park = spot.park.isEmpty() ? activatorPark(call) : spot.park;
    f.newPark = !park.isEmpty() && !parkHunted(park);
    for (const QString& place : {park, spot.summit}) {
        if (!place.isEmpty()) {
            f.places << place;
        }
    }
    const int hit = firstSpotRule(m_alertRules, f);
    if (hit < 0) {
        return {};
    }
    switch (m_alertRules.at(hit).what) {
    case SpotRule::What::Calls:
        return tr("a call you hunt");
    case SpotRule::What::Needed:
        return f.needed == 2 ? tr("a new DXCC") : tr("a new DXCC on %1").arg(f.band);
    case SpotRule::What::Countries:
        return tr("a country you hunt");
    case SpotRule::What::NewPark:
        return tr("a new park");
    case SpotRule::What::Places:
        return park.isEmpty() ? tr("a summit you hunt") : tr("a park you hunt");
    }
    return {};
}

void MobileEngine::checkSpotAlert(const SpotData& s)
{
    if (m_connected) {
        QString mode = s.mode;
        if (mode.trimmed().isEmpty()) {
            mode = SpotModeResolver::extractSpotModeFromComment(s.comment);
        }
        considerAlert({.call = s.callsign, .mhz = s.rxFreqMhz, .mode = mode, .spotter = s.spotterCallsign,
                       .park = parkInComment(s.comment), .summit = summitInComment(s.comment)}, s.index);
    }
}

bool MobileEngine::alertsMuted() const
{
    return QDateTime::currentMSecsSinceEpoch() < m_alertMutedUntilMs;
}

// Setup and the start page say when it ends; a timer late by the device's
// sleep only leaves the words standing, alertsMuted() goes by the clock.
void MobileEngine::showMuteEnd()
{
    if (alertsMuted()) {
        m_alertMuteTimer.start(static_cast<int>(m_alertMutedUntilMs - QDateTime::currentMSecsSinceEpoch()) + 50);
    }
    emit spotAlertSettingsChanged();
    emit alertStatusChanged();
}

void MobileEngine::muteAlerts(int minutes)
{
    minutes = std::clamp(minutes, 0, kMuteMaxMin);
    muteAlertsUntil(minutes > 0 ? QDateTime::currentMSecsSinceEpoch() + minutes * 60000LL : 0);
}

void MobileEngine::muteAlertsUntil(qint64 untilMs)
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    m_alertMutedUntilMs = untilMs > now ? std::min(untilMs, now + kMuteMaxMin * 60000LL) : 0;
    m_alertMuteTimer.stop();
    keepAlertsMuted(m_alertMutedUntilMs);
    AppSettings& settings = AppSettings::instance();
    settings.setValue(kMutedKey, QString::number(m_alertMutedUntilMs));
    settings.save();
    qCInfo(lcMobile) << "alerts: muted for" << (m_alertMutedUntilMs > 0 ? qRound((m_alertMutedUntilMs - now) / 60000.0) : 0) << "min";
    if (m_alertMutedUntilMs > 0) {
        dismissAllSpotAlerts();
        if (m_connected) {
            setLastError(tr("Alerts muted until %1. Setup › Alert ends it sooner.").arg(mutedUntilText(m_alertMutedUntilMs)));
        }
    }
    showMuteEnd();
}

void MobileEngine::considerAlert(const WatchedSpot& spot, int index)
{
    // Not marked as seen: a station still there alerts when the mute ends.
    if (alertsMuted()) {
        return;
    }
    const QString why = spotAlertReason(spot);
    if (why.isEmpty()) {
        return;
    }
    if (spotAlertNews(spot.call, spot.mhz)) {
        raiseAlert(spot, why, index);
    }
}

// Each call once per band in half an hour, whichever source had it first.
bool MobileEngine::spotAlertNews(const QString& call, double mhz)
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QString key = call.trimmed().toUpper() + QLatin1Char('|') + QsoLog::bandOf(mhz);
    const auto seen = m_spotAlertSeen.constFind(key);
    if (seen != m_spotAlertSeen.constEnd() && now - *seen < kAlertAgainMs) {
        return false;
    }
    m_spotAlertSeen.insert(key, now);
    return true;
}

// Transmitting, or just now: a QSO is going on.
bool MobileEngine::inQso() const
{
    return transmitting() || (m_lastTxEndMs > 0 && QDateTime::currentMSecsSinceEpoch() - m_lastTxEndMs < kQsoMs);
}

// Over the display; the one shown before goes to the list under it.
void MobileEngine::showSpotAlert(const QVariantMap& alert)
{
    if (!m_spotAlert.isEmpty()) {
        m_spotAlertQueue.prepend(m_spotAlert);
        while (m_spotAlertQueue.size() > kQueueMax) {
            m_spotAlertQueue.removeLast();
        }
    }
    m_spotAlert = alert;
    emit spotAlertChanged();
}

void MobileEngine::raiseAlert(const WatchedSpot& spot, const QString& why, int index)
{
    const QString call = spot.call.trimmed().toUpper();
    const double mhz = spot.mhz;
    const QString mode = spot.mode.trimmed().toUpper();
    const QString spotter = spot.spotter;
    const QString band = QsoLog::bandOf(mhz);
    const DxccEntity* e = m_cty ? m_cty->entityForCallsign(call) : nullptr;
    // "WWFF VKFF-1945", whatever rule found it (Ian Gilchrist VK1HF, 563).
    const QString place = placeName(spot.park.isEmpty() ? activatorPark(call) : spot.park, spot.summit);
    const QVariantMap alert{{QStringLiteral("call"), call},
                            {QStringLiteral("mhz"), mhz},
                            {QStringLiteral("mode"), mode},
                            {QStringLiteral("band"), band},
                            {QStringLiteral("country"), e ? e->name : QString()},
                            {QStringLiteral("why"), why},
                            {QStringLiteral("place"), place},
                            {QStringLiteral("spotter"), spotter},
                            {QStringLiteral("index"), index},
                            {QStringLiteral("time"), QDateTime::currentDateTimeUtc().toString(QStringLiteral("HH:mm"))}};
    const bool quiet = m_alertQuiet.covers(QTime::currentTime());
    // In front, as a notification by choice or during a QSO (roadmap 563):
    // nothing comes over the display then. In the quiet hours there are no
    // notifications, so the display has them.
    const bool front = QGuiApplication::applicationState() == Qt::ApplicationActive;
    const QString how = alertFront();
    const bool asNote = front && !quiet
        && (how == QLatin1String("notification") || (how == QLatin1String("qso") && (inQso() || (m_peer && m_peer->inQso()))));
    if (!asNote) {
        showSpotAlert(alert);
    }
    m_lastAlert = alert;
    const QString line = QStringLiteral("%1 %2 MHz %3%4: %5").arg(call, QString::number(mhz, 'f', 3), mode,
                                                                 e ? QStringLiteral(" (%1)").arg(e->name) : QString(), why);
    qCInfo(lcMobile).noquote() << "spot alert:" << line << "spotted by" << spotter << (quiet ? "(quiet hours)" : "");
    emit alertStatusChanged();
    if (quiet) {
        return;
    }
    // The notification over the app itself is silent, so the sound is always
    // the app's; none during a QSO.
    if (on(kSoundKey, true) && !(asNote && how == QLatin1String("qso"))) {
        playSpotAlertSound();
    }
    if (asNote || (on(kNotifyKey, false) && !front)) {
        QUrlQuery q;
        q.addQueryItem(QStringLiteral("freq"), QString::number(mhz, 'f', 6));
        q.addQueryItem(QStringLiteral("mode"), mode);
        q.addQueryItem(QStringLiteral("call"), call);
        QUrl link(QStringLiteral("oksasdr://tune"));
        link.setQuery(q);
        // As the sender writes it (AlertDesk.cpp).
        const QString title = QStringLiteral("%1 %2 %3").arg(call, QString::number(mhz, 'f', 3), mode).trimmed();
        QStringList what{e && !why.contains(e->name) ? e->name : QString(), why};
        what.removeAll(QString());
        const QString first = place.isEmpty() ? band : place;
        const QString text = first + (first.isEmpty() || what.isEmpty() ? QString() : QStringLiteral(". ")) + what.join(QStringLiteral(", "));
        // In front it is the app's own always: the sender's push shows
        // nothing over the app, only comes here (pushArrived).
        if (asNote) {
            notificationsAllowed([self = QPointer<MobileEngine>(this), alert, title, text, link](bool allowed) {
                if (allowed) {
                    postNotification(title, text, link, true);
                } else if (self) {
                    qCInfo(lcMobile) << "spot alert: this device shows no notification of ours: on the display";
                    self->showSpotAlert(alert);
                }
            });
        } else {
            notifyAlert(title, text, link);
        }
    }
}

void MobileEngine::testAlertOn(const QString& call, double mhz, const QString& mode, const QString& why)
{
    // "WWFF VKFF-1945. a country you hunt": with its park.
    const bool wwff = why.startsWith(QLatin1String("WWFF "));
    const QString park = wwff ? why.section(QStringLiteral(". "), 0, 0).mid(5) : QString();
    raiseAlert({.call = call, .mhz = mhz, .mode = mode, .spotter = QStringLiteral("JA1XYZ"), .park = park},
               wwff ? why.section(QStringLiteral(". "), 1) : why, -1);
}

// Setup › Alert › Send a test alert: the pop-up, the sound and, away from the
// front, the notification, also in the quiet hours.
void MobileEngine::testAlert()
{
    const bool quiet = m_alertQuiet.on;
    m_alertQuiet.on = false;
    raiseAlert({.call = QStringLiteral("OH6OKSA"), .mhz = 14.195, .mode = QStringLiteral("USB"), .spotter = QStringLiteral("OksaSDR")},
               tr("a test alert"), -1);
    m_alertQuiet.on = quiet;
    // The whole way through the sender and Apple's or Google's push service:
    // comes as a notification.
    if (m_alertPush && m_alertPush->wanted()) {
        m_alertPush->test([](bool) {});
    }
}

// The spot alert's sound (roadmap 237). Qt's sound player follows the
// default output for as long as it exists: when the route changed (a
// Bluetooth headset's media audio going off) it opened a new audio stream
// at once, even long after its sound, and on Android that start waited
// 12.5 s in AudioTrack::start on the GUI thread while the headset went: the
// app stood still (the user's phone, beta 123, 3 s after an alert's sound).
// The player was kept for good. Now each alert's sound has a player of its
// own, let go once it has played, so between alerts nothing follows the
// route. (A player on a thread of its own crashed in Qt 6.12's sound engine
// on the desktop, at the second alert: not used.)
void MobileEngine::playSpotAlertSound()
{
    // One sound at a time: alerts close together give one sound.
    if (m_alertSound) {
        return;
    }
    auto* sound = new QSoundEffect(this);
    m_alertSound = sound;
    QElapsedTimer started;
    started.start();
    // Let go: played, failed, or 10 s gone by (a sound that never started).
    const auto release = [this, sound, started](const char* why) {
        if (m_alertSound != sound) {
            return;
        }
        m_alertSound = nullptr;
        qCInfo(lcMobile).noquote() << "spot alert sound:" << why << "after" << started.elapsed() << "ms, player let go";
        sound->deleteLater();
    };
    connect(sound, &QSoundEffect::playingChanged, sound, [sound, release] {
        if (!sound->isPlaying()) {
            release("played");
        }
    });
    connect(sound, &QSoundEffect::statusChanged, sound, [sound, release] {
        if (sound->status() == QSoundEffect::Error) {
            release("failed");
        }
    });
    QTimer::singleShot(10000, sound, [release] { release("not played in 10 s"); });
    sound->setSource(QUrl(QStringLiteral("qrc:/sounds/spot-alert.wav")));
    sound->setVolume(0.8f);
    sound->play();
}

QVariantMap MobileEngine::spotAlert() const
{
    if (m_spotAlert.isEmpty()) {
        return {};
    }
    QVariantMap a = m_spotAlert;
    a.insert(QStringLiteral("more"), int(m_spotAlertQueue.size()));
    return a;
}

QVariantList MobileEngine::spotAlertQueue() const
{
    QVariantList list;
    for (const QVariantMap& a : m_spotAlertQueue) {
        list << a;
    }
    return list;
}

// The alert itself, not its row: others come while a finger is on its way to
// the list, and push the oldest out of the queue.
void MobileEngine::tuneQueuedSpotAlert(const QVariantMap& alert)
{
    const QString call = alert.value(QStringLiteral("call")).toString();
    const double mhz = alert.value(QStringLiteral("mhz")).toDouble();
    qsizetype i = 0;
    while (i < m_spotAlertQueue.size()
           && (m_spotAlertQueue.at(i).value(QStringLiteral("call")).toString() != call
               || !qFuzzyCompare(m_spotAlertQueue.at(i).value(QStringLiteral("mhz")).toDouble(), mhz))) {
        ++i;
    }
    if (call.isEmpty() || mhz <= 0.0) {
        return;
    }
    const QVariantMap picked = i < m_spotAlertQueue.size() ? m_spotAlertQueue.takeAt(i) : alert;
    if (!m_spotAlert.isEmpty()) {
        m_spotAlertQueue.prepend(m_spotAlert);
    }
    m_spotAlert = picked;
    qCInfo(lcMobile).noquote() << "spot alert: picked from the list:" << picked.value(QStringLiteral("call")).toString();
    emit spotAlertChanged();
    tuneSpotAlert();
}

void MobileEngine::dismissSpotAlert()
{
    m_spotAlert = m_spotAlertQueue.isEmpty() ? QVariantMap() : m_spotAlertQueue.takeFirst();
    emit spotAlertChanged();
}

void MobileEngine::dismissAllSpotAlerts()
{
    m_spotAlert.clear();
    m_spotAlertQueue.clear();
    emit spotAlertChanged();
}

void MobileEngine::tuneSpotAlert()
{
    if (m_spotAlert.isEmpty()) {
        return;
    }
    if (m_peer) {
        showRadio();   // it tunes the first of two radios (413 a)
    }
    const int index = m_spotAlert.value(QStringLiteral("index")).toInt();
    const double mhz = m_spotAlert.value(QStringLiteral("mhz")).toDouble();
    // The spot may have run out meanwhile: then its frequency.
    if (m_session.radioModel().spotModel().spots().contains(index)) {
        // The alert's Tune opens the mode's Controls tab too (roadmap 137).
        m_spotTuneOpensTab = true;
        tuneToSpot(index);
    } else if (mhz > 0.0 && m_connected) {
        SpotData spot;
        spot.callsign = m_spotAlert.value(QStringLiteral("call")).toString();
        spot.rxFreqMhz = mhz;
        spot.mode = m_spotAlert.value(QStringLiteral("mode")).toString();
        m_spotTuneOpensTab = true;
        tuneToSpotData(spot);
    } else if (mhz > 0.0) {
        // No radio yet: as a link that tunes (roadmap 559), it waits for one
        // to be chosen.
        QUrlQuery q;
        q.addQueryItem(QStringLiteral("freq"), QString::number(mhz, 'f', 6));
        q.addQueryItem(QStringLiteral("mode"), m_spotAlert.value(QStringLiteral("mode")).toString());
        q.addQueryItem(QStringLiteral("call"), m_spotAlert.value(QStringLiteral("call")).toString());
        QUrl link(QStringLiteral("oksasdr://tune"));
        link.setQuery(q);
        openLink(link);
    }
    qCInfo(lcMobile).noquote() << "spot alert: tuned to" << m_spotAlert.value(QStringLiteral("call")).toString();
    dismissSpotAlert();
}

} // namespace AetherSDR::mobile
