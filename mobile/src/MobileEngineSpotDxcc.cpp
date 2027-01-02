// The needed DXCC on the spots' tags (roadmap 555, GitHub issue 33): with
// Spot colours in Setup › Spots on By my log, a spot of a DXCC not in the log
// gets its tag filled in one colour, one not on the spot's band in another,
// one not there in the spot's mode (CW, phone or digital, issue 43) in a third,
// and a cluster, RBN or PSK Reporter spot not needed a neutral colour in place
// of its source's. By source, the default, is the spots as before. (The two
// in one choice, not a switch on top of the source colours: OH6OKSA,
// 2026-12-27, who also wants every such colour to be the user's own choice.)
// Needed follows New DXCC in Setup › Logging (not worked, or not confirmed), as the FTx
// tab's New DXCC does.
//
// Unlike there, "not known" is kept apart from "needed" here: a wrong new
// DXCC on the display is worse than a missing one. While a log is still being
// read, before a logbook that is set up has been read at all, with nothing in
// the log to compare with, and for a call whose country is not certain, the
// spot looks as it does by source.

#include "MobileEngine.h"

#include "AdifDxcc.h"
#include "QsoLog.h"

#include "core/AppSettings.h"
#include "core/CtyDatParser.h"
#include "core/MaidenheadLocator.h"
#include "models/RadioModel.h"

#include <QColor>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QRegularExpression>
#include <QSet>
#include <QTimer>

#include <algorithm>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
// One key, an object in it: {on (By my log), dxcc, dxccBand, dxccMode, other,
// worked, lotw, pota, wwff}, a colour only when chosen; and the LoTW mark
// (issue 50): lotwMark (on), lotwDays.
const QString kSpotDxccKey = QStringLiteral("MobileSpotDxcc");

// Dark blue and bright blue (OH6OKSA, 2026-12-26: good defaults).
const QString kNewColour = QStringLiteral("#030f6d");
const QString kBandColour = QStringLiteral("#0000fe");
// Issue 43: a lighter one for new on the band in this mode.
const QString kModeColour = QStringLiteral("#4d9fff");
// Light grey for a spot not needed.
const QString kOtherColour = QStringLiteral("#c0c4ca");
// Issue 39: the ring and the dot of a station worked or confirmed on the band.
const QString kWorkedColour = QStringLiteral("#3ddc84");
// Issue 50: the corner of a station with no recent upload to LoTW.
const QString kLotwColour = QStringLiteral("#ff6666");
// The park programs', as the spots are sent (MobileEnginePota.cpp).
const QString kPotaColour = QStringLiteral("#ffff00");
const QString kWwffColour = QStringLiteral("#66ff66");

QJsonObject saved()
{
    return QJsonDocument::fromJson(AppSettings::instance().value(kSpotDxccKey).toString().toUtf8()).object();
}

void save(const QJsonObject& o)
{
    AppSettings::instance().setValue(kSpotDxccKey, QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact)));
    AppSettings::instance().save();
}

// A callsign without a skimmer's "-#" and an SSID's "-2", upper case.
QString plainCall(const QString& call)
{
    return call.section(QLatin1Char('-'), 0, 0).trimmed().toUpper();
}

// The country a call is in, null when it is not certain. The lookup alone
// does not do: it finds a country by the first letters of any word (NET is
// the United States) and reads many endings as one (/LH is Norway). Here:
//   LA/SM6ABC, LA/SM6ABC/P    the prefix before the call: Norway
//   SM6ABC/LA, SM6ABC/OH0/P   a country behind the call: that one
//   SM6ABC/P, /M, /QRP, /B    an ending that is no country: the call's own
//   SM6ABC/7                  a call area: the call's own, when the area
//                             changes no country (not EA1ABC/8 or KH6ABC/4)
//   SM6ABC/MM, /AM            at sea, in the air: no DXCC
//   LU2IKP/I, LU1AAS/XP       a province: Argentina
//   W1AW/1NH, W1AW/4VA        a call area and state: the United States
// A call the country file lists itself (SV2RSG/A, 3Y/LB5SH) is where it says.
// Anything else is not certain.
const DxccEntity* certainCountry(const CtyDatParser& cty, const QString& call)
{
    static const QString prefix = QStringLiteral("(?:[A-Z]{1,2}|[A-Z][0-9]|[0-9][A-Z]{1,2})");
    static const QRegularExpression isCall(QStringLiteral("^%1[0-9][A-Z0-9]*[A-Z]$").arg(prefix));
    static const QRegularExpression isPrefix(QStringLiteral("^%1(?:[0-9]{1,2}[A-Z]?)?$").arg(prefix));
    static const QSet<QString> noCountry{
        QStringLiteral("P"), QStringLiteral("M"), QStringLiteral("QRP"), QStringLiteral("A"), QStringLiteral("B"),
        QStringLiteral("D"), QStringLiteral("J"), QStringLiteral("L"),   QStringLiteral("R"), QStringLiteral("T"),
        QStringLiteral("X"), QStringLiteral("LH"), QStringLiteral("LGT"), QStringLiteral("SK")};
    // Behind a call these mean something else as often as a country (/YL is
    // an operator, /EU a continent, /PM on foot, /AE and /AG a new licence
    // class in the United States, /HQ a headquarters), and of the single letters
    // only some are countries.
    static const QSet<QString> doubtful{
        QStringLiteral("YL"), QStringLiteral("EU"), QStringLiteral("AF"), QStringLiteral("AS"), QStringLiteral("SA"),
        QStringLiteral("OC"), QStringLiteral("FF"), QStringLiteral("LS"), QStringLiteral("LV"), QStringLiteral("PM"),
        QStringLiteral("BP"), QStringLiteral("FD"), QStringLiteral("AE"), QStringLiteral("AG"), QStringLiteral("KT"),
        QStringLiteral("HQ"), QStringLiteral("CW"), QStringLiteral("HF"), QStringLiteral("RM"), QStringLiteral("IC")};
    // Prefixes several DXCCs share, of which the lookup picks one: VK9 is
    // Norfolk, Christmas, Cocos ..., TX any French island in the Pacific.
    // With their letter (VK9X, PY0F) they are certain.
    // KG4/ is Guantanamo Bay or the United States' fourth area.
    static const QRegularExpression shared(QStringLiteral(
        "^(?:(?:VK|AX|VI)[09]|(?:P[P-Y]|Z[V-Z])0|(?:C[A-E]|X[QR]|3G)[09]|(?:H[JK]|5[JK])0|3D2[CR]?|3Y[0-9]?"
        "|VP8[SO]?|VP6D|KH8S|KG4|JD1|FO[0-9]?|E5[0-9]?|9M)$"));
    static const QSet<QString> letterCountry{QStringLiteral("F"), QStringLiteral("G"), QStringLiteral("I"),
                                             QStringLiteral("K"), QStringLiteral("N"), QStringLiteral("W")};
    // The call's own country.
    const auto home = [&cty](const QString& c) -> const DxccEntity* {
        if (cty.hasExactCall(c)) {
            return cty.entityForCallsign(c);
        }
        // KG4 and two letters is Guantanamo Bay, any other KG4 a call of the
        // United States; the lookup knows only the prefix.
        static const QRegularExpression guantanamo(QStringLiteral("^KG4[A-Z]{2}$"));
        if (c.startsWith(QLatin1String("KG4")) && !guantanamo.match(c).hasMatch()) {
            return cty.entityForCallsign(QStringLiteral("K"));
        }
        // Rotuma and Conway Reef, which the lookup takes for Fiji.
        if (c.startsWith(QLatin1String("3D2R")) || c.startsWith(QLatin1String("3D2C"))) {
            return nullptr;
        }
        // Antarctica or Bouvet (3Y), the Falklands or the islands south of
        // them (VP8SGI, VP8ORK), a United States base in Antarctica (KC4USV).
        static const QRegularExpression south(QStringLiteral("^(?:3Y|VP8[SO]|KC4(?:AA|US)[A-Z]$)"));
        if (south.match(c).hasMatch()) {
            return nullptr;
        }
        const DxccEntity* e = cty.entityForCallsign(c);
        // PY0 is one of Brazil's islands, never the mainland.
        static const QRegularExpression brazilIsland(QStringLiteral("^(?:P[P-Y]|Z[V-Z])0"));
        if (e && e->primaryPrefix == QLatin1String("PY") && brazilIsland.match(c).hasMatch()) {
            return nullptr;
        }
        // The overseas TX, TO and FT are never France itself.
        static const QRegularExpression overseas(QStringLiteral("^(?:TX|TO|FT)"));
        return e && e->primaryPrefix == QLatin1String("F") && overseas.match(c).hasMatch() ? nullptr : e;
    };
    // The country of a prefix on its own.
    const auto prefixCountry = [&home](const QString& p) -> const DxccEntity* {
        return shared.match(p).hasMatch() ? nullptr : home(p);
    };

    QStringList parts = call.split(QLatin1Char('/'));
    if (parts.contains(QStringLiteral("AM")) || parts.mid(1).contains(QStringLiteral("MM"))
        || (call.startsWith(QLatin1String("3D2")) && call.endsWith(QLatin1String("/R")))) {
        return nullptr;
    }
    if (cty.hasExactCall(call)) {
        return cty.entityForCallsign(call);
    }
    // /A in Greece is Mount Athos as well as an ending.
    if (parts.mid(1).contains(QStringLiteral("A"))) {
        for (const QString& p : parts) {
            const DxccEntity* e = cty.entityForCallsign(p);
            if (e && e->primaryPrefix == QLatin1String("SV")) {
                return nullptr;
            }
        }
    }
    while (parts.size() > 1 && noCountry.contains(parts.constLast())) {
        parts.removeLast();
    }
    const QString first = parts.constFirst();
    if (parts.size() == 1) {
        return isCall.match(first).hasMatch() ? home(first) : nullptr;
    }
    if (parts.size() != 2) {
        return nullptr;
    }
    const QString second = parts.at(1);
    if (isCall.match(second).hasMatch() && isPrefix.match(first).hasMatch()) {
        // K5D/VP2V: each can be the call and each the prefix.
        if (isCall.match(first).hasMatch() && isPrefix.match(second).hasMatch()) {
            return nullptr;
        }
        return prefixCountry(first);
    }
    if (!isCall.match(first).hasMatch()) {
        return nullptr;
    }
    const DxccEntity* own = home(first);
    if (own && own->primaryPrefix == QLatin1String("LU")) {
        // Argentina's provinces, one letter or X and one; /Z is Antarctica
        // and the islands.
        static const QRegularExpression province(QStringLiteral("^(?:[A-Y]|X[A-Z])$"));
        if (province.match(second).hasMatch()) {
            return own;
        }
    }
    // A United States call with its area and state, which the lookup takes for
    // another country (4VA for Haiti, 7OR for Yemen). Another digit and two
    // letters behind one (7AK) is not certain.
    static const QRegularExpression american(QStringLiteral("^(?:[KNW]|A[A-L])"));
    static const QRegularExpression state(QStringLiteral(
        "^(?:1(?:CT|MA|ME|NH|RI|VT)|2(?:NJ|NY)|3(?:DC|DE|MD|PA)|4(?:AL|FL|GA|KY|NC|SC|TN|VA)|5(?:AR|LA|MS|NM|OK|TX)|6CA"
        "|7(?:AZ|ID|MT|NV|OR|UT|WA|WY)|8(?:MI|OH|WV)|9(?:IL|IN|WI)|0(?:CO|IA|KS|MN|MO|ND|NE|SD))$"));
    static const QRegularExpression areaAndTwo(QStringLiteral("^[0-9][A-Z]{2}$"));
    if (american.match(first).hasMatch() && areaAndTwo.match(second).hasMatch()) {
        return state.match(second).hasMatch() ? cty.entityForCallsign(QStringLiteral("K")) : nullptr;
    }
    // The state alone is as well a country (PA, OH, LA, CO).
    static const QRegularExpression stateAlone(QStringLiteral(
        "^(?:A[KLRZ]|C[AOT]|D[CE]|FL|GA|HI|I[ADLN]|K[SY]|LA|M[ADEINOST]|N[CDEHJMVY]|O[HKR]|PA|RI|S[CD]|T[NX]|UT|V[AT]|W[AIVY])$"));
    if (american.match(first).hasMatch() && stateAlone.match(second).hasMatch()) {
        return nullptr;
    }
    if (second.size() == 1 && second.at(0).isDigit()) {
        // SM6ABC/7 as SM7ABC, A45XR/0 as A40XR.
        static const QRegularExpression area(QStringLiteral("^([0-9]?[A-Z]+[0-9]*)[0-9](.*)$"));
        const QRegularExpressionMatch m = area.match(first);
        const DxccEntity* there = m.hasMatch() ? cty.entityForCallsign(m.captured(1) + second + m.captured(2)) : nullptr;
        if (!own || !there || own->primaryPrefix != there->primaryPrefix) {
            return nullptr;
        }
        // As PY0ABC above.
        if (second == QLatin1String("0") && own->primaryPrefix == QLatin1String("PY")) {
            return nullptr;
        }
        // KP4ABC/4 is as well in Florida as on Puerto Rico.
        return american.match(first).hasMatch() && own->primaryPrefix != QLatin1String("K") ? nullptr : own;
    }
    if (!isPrefix.match(second).hasMatch() || doubtful.contains(second)
        || (second.size() == 1 && !letterCountry.contains(second))) {
        return nullptr;
    }
    return prefixCountry(second);
}
} // namespace

QVariantMap MobileEngine::spotDxcc() const
{
    const QJsonObject o = saved();
    const auto colour = [&o](const QString& key, const QString& fallback) {
        const QString own = o.value(key).toString();
        return own.isEmpty() ? fallback : own;
    };
    const bool on = o.value(QStringLiteral("on")).toBool();
    return {{QStringLiteral("on"), on},
            {QStringLiteral("dxcc"), colour(QStringLiteral("dxcc"), kNewColour)},
            {QStringLiteral("dxccBand"), colour(QStringLiteral("dxccBand"), kBandColour)},
            {QStringLiteral("dxccMode"), colour(QStringLiteral("dxccMode"), kModeColour)},
            {QStringLiteral("other"), colour(QStringLiteral("other"), kOtherColour)},
            {QStringLiteral("worked"), colour(QStringLiteral("worked"), kWorkedColour)},
            {QStringLiteral("lotw"), colour(QStringLiteral("lotw"), kLotwColour)},
            {QStringLiteral("pota"), colour(QStringLiteral("pota"), kPotaColour)},
            {QStringLiteral("wwff"), colour(QStringLiteral("wwff"), kWwffColour)},
            // Chosen by the user: only then a park spot leaves the colour it
            // came with.
            {QStringLiteral("potaOwn"), !o.value(QStringLiteral("pota")).toString().isEmpty()},
            {QStringLiteral("wwffOwn"), !o.value(QStringLiteral("wwff")).toString().isEmpty()},
            {QStringLiteral("wait"), on ? spotDxccWait() : QString()}};
}

void MobileEngine::setSpotDxccOn(bool on)
{
    QJsonObject o = saved();
    if (on == o.value(QStringLiteral("on")).toBool()) {
        return;
    }
    o.insert(QStringLiteral("on"), on);
    save(o);
    qCInfo(lcMobile) << "spots: coloured by" << (on ? "my log" : "source");
    emit spotDxccChanged();
    emit spotsChanged();
    emit spotLotwChanged();
    updateLotwUsers(on);
}

// The LoTW mark (issue 50): only with By my log, which tells what is needed.
bool MobileEngine::spotLotwOn() const
{
    const QJsonObject o = saved();
    return o.value(QStringLiteral("on")).toBool() && o.value(QStringLiteral("lotwMark")).toBool();
}

void MobileEngine::setSpotLotwOn(bool on)
{
    QJsonObject o = saved();
    if (on == o.value(QStringLiteral("lotwMark")).toBool()) {
        return;
    }
    o.insert(QStringLiteral("lotwMark"), on);
    save(o);
    qCInfo(lcMobile) << "spots: LoTW mark" << (on ? "on" : "off");
    emit spotLotwChanged();
    emit spotsChanged();
    updateLotwUsers(on);
}

namespace {
const QList<int> kLotwDays{90, 180, 365, 730};
constexpr int kLotwDaysDefault = 365;
} // namespace

int MobileEngine::spotLotwDays() const
{
    const int days = saved().value(QStringLiteral("lotwDays")).toInt();
    return kLotwDays.contains(days) ? days : kLotwDaysDefault;
}

void MobileEngine::setSpotLotwDays(int days)
{
    if (!kLotwDays.contains(days) || days == spotLotwDays()) {
        return;
    }
    QJsonObject o = saved();
    o.insert(QStringLiteral("lotwDays"), days);
    save(o);
    qCInfo(lcMobile) << "spots: LoTW mark after" << days << "days without an upload";
    emit spotLotwChanged();
    emit spotsChanged();
}

void MobileEngine::setSpotDxccColour(const QString& key, const QString& colour)
{
    static const QStringList kKeys = {QStringLiteral("dxcc"), QStringLiteral("dxccBand"), QStringLiteral("dxccMode"),
                                      QStringLiteral("other"), QStringLiteral("worked"), QStringLiteral("lotw"),
                                      QStringLiteral("pota"), QStringLiteral("wwff")};
    if (!kKeys.contains(key)
        || (!colour.isEmpty() && !QColor(colour).isValid())) {
        return;
    }
    QJsonObject o = saved();
    if (colour.isEmpty()) {
        o.remove(key);
    } else {
        o.insert(key, colour);
    }
    save(o);
    qCInfo(lcMobile).noquote() << "spots: By my log colour" << key << "->" << (colour.isEmpty() ? QStringLiteral("default") : colour);
    emit spotDxccChanged();
    emit spotsChanged();
}

// The log or a logbook's copy is still being read from this device's files
// (the alerts ask this too, roadmap 563).
bool MobileEngine::logReading() const
{
    return !m_qsoLog || !m_cty || !m_qsoLog->isLoaded() || !m_logReads.isEmpty();
}

// Why the app cannot tell a needed DXCC now, in words for Setup › Spots;
// empty when it can. A logbook set up here but never read holds contacts the
// app knows nothing of.
QString MobileEngine::spotDxccWait() const
{
    if (logReading()) {
        return tr("Reading the log…");
    }
    const AppSettings& settings = AppSettings::instance();
    const QString notRead = tr("The spots are still coloured by source: %1 has not been read (Setup › Logging).");
    if (onlineLogReadOn() && !onlineLogBase().isEmpty()
        && (!m_knownHeld || settings.value(QStringLiteral("MobileOnlineLogReadFrom")).toString() != onlineLogBase())) {
        return notRead.arg(tr("the online logbook"));
    }
    // Also when it was read before and its key cannot be had now.
    if (qrzLogReadOn() && !m_qrzHeld
        && (!m_qrzLogKey.isEmpty() || !settings.value(QStringLiteral("MobileQrzLogReadId")).toString().isEmpty())) {
        return notRead.arg(tr("the QRZ.com logbook"));
    }
    if (!m_sharedAdifUrl.isEmpty() && m_fileKnown.isEmpty() && m_sharedStatusKind != QLatin1String("ok")) {
        return notRead.arg(tr("the shared ADIF file"));
    }
    if (!settings.value(QStringLiteral("MobileLotwUser")).toString().isEmpty()
        && (settings.value(QStringLiteral("MobileLotwRead")).toString().isEmpty()
            || (m_lotwKnown.isEmpty() && !QFile::exists(KnownLog::lotwPath())))) {
        return notRead.arg(tr("LoTW"));
    }
    if (m_wkDirty) {
        const_cast<MobileEngine*>(this)->rebuildWorked();
    }
    if (newDxccConfirmed()) {
        return m_cfmDxcc.isEmpty() ? tr("The spots are still coloured by source: the log has no confirmed contacts.") : QString();
    }
    return m_wkDxcc.isEmpty() ? tr("The spots are still coloured by source: the log is empty.") : QString();
}

// Whether a spot has the colour its source gives it: this app's own, the one
// set for it, or the desktop's default. Another one is a program's own (a
// logging program's, the desktop's DXCC colours) and stays. The literals are
// those the spots are sent with (MobileEngine.cpp, MobileEnginePota.cpp,
// MobileEngineSpotFeeds.cpp).
bool MobileEngine::spotColourIsSources(const QString& kind, const QString& colour)
{
    QStringList own;
    const auto set = [&own](const char* key, const char* fallback) {
        own << AppSettings::instance().value(QLatin1String(key), QLatin1String(fallback)).toString() << QLatin1String(fallback);
    };
    if (kind == QLatin1String("cluster")) {
        set("DxClusterSpotColor", "#D2B48C");
    } else if (kind == QLatin1String("rbn")) {
        own << QStringLiteral("#8FBCDB");
        set("RbnSpotColor", "#4488FF");
    } else if (kind == QLatin1String("psk")) {
        own << QStringLiteral("#66CDAA");
    } else if (kind == QLatin1String("pota")) {
        set("PotaSpotColor", "#FFFF00");
    } else if (kind == QLatin1String("wwff")) {
        set("WwffSpotColor", "#66FF66");
    } else {
        return false;
    }
    const QColor c(colour);
    // None, or a fully transparent one: the display shows the cluster's tan.
    if (!c.isValid() || c.alpha() == 0) {
        return kind != QLatin1String("pota") && kind != QLatin1String("wwff");
    }
    return std::any_of(own.cbegin(), own.cend(), [&c](const QString& o) { return QColor(o).rgb() == c.rgb(); });
}

// This station's own call, also as OH0/CALL or CALL/P.
bool MobileEngine::spotIsOwnCall(const QString& rawCall) const
{
    const QString call = plainCall(rawCall);
    const QStringList parts = call.split(QLatin1Char('/'));
    for (const QString& mine : {plainCall(dxCallsign()), plainCall(m_session.radioModel().callsign())}) {
        if (!mine.isEmpty() && (call == mine || parts.contains(mine))) {
            return true;
        }
    }
    return false;
}

// Issue 39: 2 this very call confirmed on the band, 1 worked on it, 0 neither
// (as far as the logs read tell; any mode), -1 for the own call and outside
// the bands. SM6ABC/P is not SM6ABC. Only while spotDxccWait() is empty.
int MobileEngine::spotWorked(const QString& rawCall, const QString& band) const
{
    if (band.isEmpty() || spotIsOwnCall(rawCall)) {
        return -1;
    }
    if (m_wkDirty) {
        const_cast<MobileEngine*>(this)->rebuildWorked();
    }
    const QString key = plainCall(rawCall) + QLatin1Char('|') + band.toLower();
    return m_cfmCall.contains(key) ? 2 : m_wkCallBand.contains(key) ? 1 : 0;
}

int MobileEngine::bearingToCall(const QString& rawCall) const
{
    double myLat = 0.0;
    double myLon = 0.0;
    if (!m_cty || !MaidenheadLocator::toLatLon(myGrid(), myLat, myLon)) {
        return -1;
    }
    const DxccEntity* there = certainCountry(*m_cty, plainCall(rawCall));
    if (!there || !there->hasLatLon || there == m_cty->entityForCallsign(plainCall(dxCallsign()))) {
        return -1;
    }
    return qRound(MaidenheadLocator::bearingDeg(myLat, myLon, there->latitude, there->longitude)) % 360;
}

// 2 a DXCC not in the log, 1 not on this band, 0 not needed, -1 not known
// or this station's own call. With a modeGroup (knownModeGroup()) also 3: on
// this band, but not in that group. The alerts ask without one.
// Only while logReading() is false.
int MobileEngine::spotDxccNeed(const QString& rawCall, const QString& band, const QString& modeGroup) const
{
    const QString call = plainCall(rawCall);
    if (spotIsOwnCall(rawCall)) {
        return -1;
    }
    const QString dxcc = dxccKey(certainCountry(*m_cty, call));
    if (dxcc.isEmpty()) {
        return -1;
    }
    // The lookup gives its prefixes in upper case (3Y/B), the code table has
    // some in lower (3Y/b): dxccKey then has no code for Bouvet and 28 more,
    // while a contact that came with its own DXCC code is kept under that.
    QString code;
    if (dxcc.startsWith(QLatin1String("p:"))) {
        for (const AdifDxcc& a : kAdifDxcc) {
            if (dxcc.mid(2).compare(QLatin1String(a.prefix), Qt::CaseInsensitive) == 0) {
                code = QString::number(a.code);
                break;
            }
        }
        if (code.isEmpty()) {
            return -1;
        }
    }
    const auto in = [&dxcc, &code](const QSet<QString>& log, const QString& rest) {
        return log.contains(dxcc + rest) || (!code.isEmpty() && log.contains(code + rest));
    };
    if (m_wkDirty) {
        const_cast<MobileEngine*>(this)->rebuildWorked();
    }
    const bool cfm = newDxccConfirmed();
    // The very call worked, or confirmed, before (on the band): its country in
    // the log can be another than the lookup's guess, and a worked one is not
    // needed.
    const bool dxccIn = in(cfm ? m_cfmDxcc : m_wkDxcc, QString());
    const QString onBand = QLatin1Char('|') + band.toLower();
    const bool callIn = (cfm ? m_cfmCall : m_wkCall).contains(call)
        && (!dxccIn || (cfm ? m_cfmCall : m_wkCallBand).contains(call + onBand));
    if (!dxccIn) {
        return callIn ? 0 : 2;
    }
    // Outside the amateur bands there is no "new on this band".
    if (band.isEmpty()) {
        return 0;
    }
    if (!in(cfm ? m_cfmDxccBand : m_wkDxccBand, onBand)) {
        return callIn ? 0 : 1;
    }
    if (modeGroup.isEmpty()) {
        return 0;
    }
    // As above, the very call in this mode group is not needed.
    const QString inMode = onBand + QLatin1Char('|') + modeGroup;
    return in(cfm ? m_cfmDxccGroup : m_wkDxccGroup, inMode) || (cfm ? m_cfmCallGroup : m_wkCallGroup).contains(call + inMode) ? 0 : 3;
}

void MobileEngine::logReadDone(const QString& log)
{
    if (m_logReads.remove(log)) {
        spotDxccLogMoved();
    }
}

// The log, New DXCC or what is known of a logbook changed: the spots follow
// (at most two updates a second, as when spots come).
void MobileEngine::spotDxccLogMoved()
{
    if (!saved().value(QStringLiteral("on")).toBool()) {
        return;
    }
    emit spotDxccChanged();
    if (!m_spotsNotifyTimer.isActive()) {
        m_spotsNotifyTimer.start();
    }
}

} // namespace AetherSDR::mobile
