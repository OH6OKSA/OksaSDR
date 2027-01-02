#include "MobileTranslation.h"

#ifdef OKSASDR_TRIAL
#include "TranslationTrial.h"

#include <QHostAddress>
#include <QUrl>
#endif

#include <algorithm>
#include <cmath>

namespace AetherSDR::mobile {

namespace {

const QString kLanguage = QStringLiteral("MobileTranslateLanguage");
const QString kOriginals = QStringLiteral("MobileTranslateOriginals");
const QString kGrowing = QStringLiteral("MobileTranslateGrowing");
const QString kRows = QStringLiteral("MobileTranslateLines");
const QString kTrue = QStringLiteral("True");
const QString kFalse = QStringLiteral("False");

#ifdef OKSASDR_TRIAL
const QString kAddressKey = QStringLiteral("MobileTranslateAddress");

// A server at home or in the VPN as "http://192.168.1.2:9007", else "".
// Without a port it is the build's own.
QString homeAddress(const QString& typed)
{
    const QString t = typed.trimmed();
    const QUrl url(t.contains(QLatin1String("://")) ? t : QStringLiteral("http://") + t, QUrl::StrictMode);
    const QHostAddress host(url.host());
    const int port = url.port(QUrl(QStringLiteral(OKSASDR_SPEECH_ADDRESS)).port());
    if (url.scheme() != QLatin1String("http") || port <= 0
        || host.protocol() != QAbstractSocket::IPv4Protocol || !(host.isPrivateUse() || host.isLoopback())) {
        return {};
    }
    return QStringLiteral("http://%1:%2").arg(url.host()).arg(port);
}
#endif

constexpr int kKept = 8;               // finished lines kept
constexpr qint64 kOldMs = 120'000;     // and how long
constexpr double kMovedMhz = 0.0005;   // tuned this far: another station
constexpr int kAfterTxMs = 300;        // the end of an over still in the sound
constexpr int kRestMs = 2000;          // out of view this long: it stops

} // namespace

MobileTranslation::MobileTranslation(const Store& store, const QString& dir, QObject* parent)
    : QObject(parent)
    , m_store(store)
    , m_dir(dir)
{
    m_originals = m_store.read(kOriginals) == kTrue;
    m_growing = m_store.read(kGrowing) != kFalse;
    const int rows = m_store.read(kRows).toInt();
    m_rows = rows == 2 || rows == 5 ? rows : 3;
    m_language = m_store.read(kLanguage);
    // Chosen on another device (an app setup), or its files are gone.
    if (!m_language.isEmpty() && !packs()->has(m_language)) {
        m_language.clear();
        m_store.write(kLanguage, QString());
    }
#ifdef OKSASDR_TRIAL
    SpeechPacks::setAddress(m_store.read(kAddressKey));
    m_trial = new TranslationTrial([this](const QString& what) { emit log(QStringLiteral("trial: ") + what); }, this);
#endif
    init();
}

MobileTranslation::MobileTranslation(MobileTranslation* first, QObject* parent)
    : QObject(parent)
    , m_first(first)
    , m_language(first->language())
{
    first->m_second = this;
    connect(first, &MobileTranslation::changed, this, [this] {
        if (m_language != language()) {
            m_language = language();   // here only: the one last seen
            m_broken.clear();
            clearLines();
            end("another language");
            evaluate();
            emit linesChanged();
        } else if (m_running && m_with != with()) {
            end("words while spoken");
            evaluate();
            emit linesChanged();
        }
        emit changed();
    });
    connect(first, &MobileTranslation::packsChanged, this, [this] {
        ++m_revision;
        emit packsChanged();
    });
    connect(first, &MobileTranslation::mineChanged, this, &MobileTranslation::mineChanged);
    init();
}

void MobileTranslation::init()
{
    m_clock.start();
    m_rest.setSingleShot(true);
    m_rest.setInterval(kRestMs);
    connect(&m_rest, &QTimer::timeout, this, [this] { end("out of view"); });
    m_ending.setInterval(200);
    connect(&m_ending, &QTimer::timeout, this, [this] {
        if (ending()) {
            return;
        }
        m_ending.stop();
        if (!m_running) {
            m_live.reset();
        }
        for (const QString& code : std::exchange(m_removeThen, {})) {
            packs()->remove(code);
        }
    });
    m_age.setInterval(5000);
    connect(&m_age, &QTimer::timeout, this, [this] {
        const qsizetype was = m_lines.size();
        m_lines.removeIf([this](const Line& l) { return m_clock.elapsed() - l.at > kOldMs; });
        if (m_lines.isEmpty()) {
            m_age.stop();
        }
        if (m_lines.size() != was) {
            emit linesChanged();
        }
    });
    m_hintEnds.setSingleShot(true);
    connect(&m_hintEnds, &QTimer::timeout, this, [this] {
        m_hint.clear();
        emit linesChanged();
    });
}

MobileTranslation::~MobileTranslation() = default;

// A recogniser, of either radio's, still has its files open.
bool MobileTranslation::ending() const
{
    return (m_live && m_live->isEnding()) || (m_second && m_second->ending());
}

// The folder is looked into when a language is on or the languages are shown.
SpeechPacks* MobileTranslation::packs() const
{
    if (m_first) {
        return m_first->packs();
    }
    if (!m_packs) {
        auto* self = const_cast<MobileTranslation*>(this);
        m_packs = new SpeechPacks(m_dir, self);
        connect(m_packs, &SpeechPacks::changed, self, &MobileTranslation::tellPacks);
        connect(m_packs, &SpeechPacks::done, self, [self](const QString& code) { emit self->log(QStringLiteral("%1 downloaded").arg(code)); });
        connect(m_packs, &SpeechPacks::failed, self, [self](const QString& code, const QString& why) {
            emit self->log(QStringLiteral("%1 not downloaded: %2").arg(code, why));
        });
    }
    return m_packs;
}

void MobileTranslation::tellPacks()
{
    ++m_revision;
    emit packsChanged();
    // The row of languages is made anew only when it is another one: not at
    // every per cent of a download.
    QStringList now;
    const QVariantList all = mine();
    for (const QVariant& v : all) {
        const QVariantMap m = v.toMap();
        now << m.value(QStringLiteral("code")).toString() + (m.value(QStringLiteral("busy")).toBool() ? QStringLiteral("…") : QString());
    }
    if (now != m_mineWas) {
        m_mineWas = now;
        emit mineChanged();
    }
}

QString MobileTranslation::language() const
{
    return m_first ? m_first->language() : m_language;
}

QString MobileTranslation::languageName() const
{
    const QString code = language();
    return code.isEmpty() ? QString() : info(code).value(QStringLiteral("name")).toString();
}

void MobileTranslation::setLanguage(const QString& code)
{
    if (m_first) {
        m_first->setLanguage(code);
        return;
    }
    if (code == m_language || (!code.isEmpty() && !packs()->has(code))) {
        return;
    }
    end(code.isEmpty() ? "turned off" : "another language");
    clearLines();
    m_broken.clear();
    m_language = code;
    m_store.write(kLanguage, code);
    emit log(code.isEmpty() ? QStringLiteral("off") : QStringLiteral("on: %1").arg(code));
    evaluate();
    emit changed();
    emit linesChanged();
}

void MobileTranslation::setOriginals(bool on)
{
    if (m_first) {
        m_first->setOriginals(on);
    } else if (on != m_originals) {
        m_originals = on;
        m_store.write(kOriginals, on ? kTrue : kFalse);
        emit changed();
    }
}

void MobileTranslation::setGrowing(bool on)
{
    if (m_first) {
        m_first->setGrowing(on);
    } else if (on != m_growing) {
        m_growing = on;
        m_store.write(kGrowing, on ? kTrue : kFalse);
        end("words while spoken");   // the recogniser reads less without them
        evaluate();
        emit changed();
        emit linesChanged();
    }
}

void MobileTranslation::setRows(int rows)
{
    if (m_first) {
        m_first->setRows(rows);
    } else if (rows != m_rows && (rows == 2 || rows == 3 || rows == 5)) {
        m_rows = rows;
        m_store.write(kRows, QString::number(rows));
        emit changed();
    }
}

QString MobileTranslation::address() const
{
#ifdef OKSASDR_TRIAL
    if (m_first) {
        return m_first->address();
    }
    QString url = m_store.read(kAddressKey);
    if (url.isEmpty()) {
        url = QStringLiteral(OKSASDR_SPEECH_ADDRESS);
    }
    return url.remove(QStringLiteral("http://"));
#else
    return {};
#endif
}

void MobileTranslation::setAddress(const QString& typed)
{
#ifdef OKSASDR_TRIAL
    if (m_first) {
        m_first->setAddress(typed);
        return;
    }
    const QString url = homeAddress(typed);
    if ((url.isEmpty() && !typed.trimmed().isEmpty()) || typed == address()) {
        return;   // not one at home: the old one stays
    }
    m_store.write(kAddressKey, url);
    SpeechPacks::setAddress(url);
    emit log(QStringLiteral("trial: the languages come from %1").arg(address()));
    emit changed();
#else
    Q_UNUSED(typed)
#endif
}

bool MobileTranslation::shown() const
{
    return !language().isEmpty() && m_scene.connected && m_scene.voice;
}

QVariantList MobileTranslation::lines() const
{
    QVariantList out;
    for (const Line& l : m_lines) {
        out.append(QVariantMap{{QStringLiteral("original"), l.original},
                               {QStringLiteral("english"), l.english},
                               {QStringLiteral("done"), l.done}});
    }
    return out;
}

QString MobileTranslation::note() const
{
    if (!shown()) {
        return {};
    }
    if (!m_broken.isEmpty()) {
        return m_broken;
    }
    if (!m_scene.here) {
        return tr("The sound is on the radio, not on this device");
    }
    if (m_scene.transmitting) {
        return tr("Paused while transmitting");
    }
    if (!m_hint.isEmpty()) {
        return m_hint;
    }
    if (!m_lines.isEmpty()) {
        return {};
    }
    return m_ready ? tr("Listening…") : tr("Starting…");
}

QVariantList MobileTranslation::mine() const
{
    QVariantList out;
    const QVariantList all = packs()->languages();
    for (const QVariant& v : all) {
        const QVariantMap m = v.toMap();
        const bool busy = m.value(QStringLiteral("busy")).toBool();
        if (busy || m.value(QStringLiteral("have")).toBool()) {
            out.append(QVariantMap{{QStringLiteral("code"), m.value(QStringLiteral("code"))},
                                   {QStringLiteral("name"), m.value(QStringLiteral("name"))},
                                   {QStringLiteral("busy"), busy}});
        }
    }
    return out;
}

QStringList MobileTranslation::order() const
{
    QStringList here;
    QStringList rest;
    const QVariantList all = packs()->languages();
    for (const QVariant& v : all) {
        const QVariantMap m = v.toMap();
        const bool first = m.value(QStringLiteral("have")).toBool() || m.value(QStringLiteral("busy")).toBool();
        (first ? here : rest) << m.value(QStringLiteral("code")).toString();
    }
    return here + rest;
}

QVariantMap MobileTranslation::info(const QString& code) const
{
    return packs()->info(code);
}

void MobileTranslation::download(const QString& code)
{
    emit log(QStringLiteral("%1 asked for").arg(code));
    packs()->download(code);
}

void MobileTranslation::cancel(const QString& code)
{
    packs()->cancel(code);
}

void MobileTranslation::remove(const QString& code)
{
    if (m_first) {
        m_first->remove(code);
        return;
    }
    if (code == m_language) {
        setLanguage(QString());
    }
    emit log(QStringLiteral("%1 removed").arg(code));
    // Windows removes no file that is still open.
    if (ending()) {
        m_removeThen << code;
        m_ending.start();
        return;
    }
    packs()->remove(code);
}

void MobileTranslation::view(bool inSight)
{
    m_viewers = std::max(0, m_viewers + (inSight ? 1 : -1));
    evaluate();
}

void MobileTranslation::setScene(const Scene& s)
{
    const Scene was = std::exchange(m_scene, s);
#ifdef OKSASDR_TRIAL
    if (m_trial) {
        m_trial->state(s.connected, m_running);
    }
#endif
    const bool shownWas = !language().isEmpty() && was.connected && was.voice;
    if (language().isEmpty()) {
        return;
    }
    const bool otherSound = s.receiver != was.receiver;
    const bool another = otherSound || s.slice != was.slice || s.mode != was.mode || std::abs(s.mhz - was.mhz) >= kMovedMhz;
    if (another) {
        // Another station: what the one before said goes, and the sentence
        // being heard with it.
        clearLines();
        m_from = m_fed;
        if (m_running) {
            m_live->breakHere();
        }
    } else {
        m_scene.mhz = was.mhz;   // small steps of the dial add up
    }
    if (s.transmitting != was.transmitting) {
        if (s.transmitting && m_running) {
            m_live->breakHere();
        }
        m_txEnded = s.transmitting ? -1 : m_clock.elapsed();
    }
    const bool ran = m_running;
    evaluate();
    if (otherSound && ran && m_running) {
        emit wantsAudioChanged(true);   // from there now
    }
    if (shown() != shownWas) {
        emit changed();
    }
    if (another || s.transmitting != was.transmitting || s.here != was.here) {
        emit linesChanged();
    }
}

// Runs exactly while it is on and seen, and there is sound to read.
void MobileTranslation::evaluate()
{
    const bool on = shown() && m_scene.here && m_broken.isEmpty();
    if (on && m_viewers > 0 && m_scene.front) {
        m_rest.stop();
        if (!m_running) {
            begin();
        }
    } else if (m_running) {
        if (on) {
            // A page being built anew, a look at another app: not at once.
            if (!m_rest.isActive()) {
                m_rest.start();
            }
        } else {
            end("no need");
        }
    }
}

void MobileTranslation::begin()
{
    LiveTranslation::Setup setup = packs()->setup(language());
    if (setup.recogniser.isEmpty()) {
        return;
    }
    setup.growing = growing();
    m_with = with();
    if (!m_live) {
        m_live = std::make_unique<LiveTranslation>();
        connect(m_live.get(), &LiveTranslation::ready, this, [this](double s) {
            m_ready = true;
            emit log(QStringLiteral("started in %1 s, %2").arg(s, 0, 'f', 2).arg(LiveTranslation::arithmetic()));
#ifdef OKSASDR_TRIAL
            if (m_trial) {
                m_trial->started();
            }
#endif
            emit linesChanged();
        });
        connect(m_live.get(), &LiveTranslation::failed, this, [this](const QString& why) {
            emit log(QStringLiteral("not started: %1").arg(why));
            m_broken = tr("The language does not start. Remove it and download it again.");
            end("not started");
            emit linesChanged();
        });
        connect(m_live.get(), &LiveTranslation::caption, this, &MobileTranslation::caption);
#ifdef OKSASDR_TRIAL
        connect(m_live.get(), &LiveTranslation::worked, this, [this](const LiveTranslation::Work& w) {
            if (m_trial) {
                m_trial->worked(w);
            }
        });
#endif
        connect(m_live.get(), &LiveTranslation::skipped, this, [this](double s) {
            emit log(QStringLiteral("this device did not keep up: %1 s left out").arg(s, 0, 'f', 1));
            hint(tr("Device too slow: some speech left out"), 10000);
        });
    }
    m_ready = false;
    m_running = true;
    m_fed = m_from = 0.0;
#ifdef OKSASDR_TRIAL
    if (m_trial) {
        m_trial->state(m_scene.connected, true);
    }
#endif
    m_live->start(setup);
    emit wantsAudioChanged(true);
}

void MobileTranslation::end(const char* why)
{
    m_rest.stop();
    if (!m_running) {
        return;
    }
    m_running = false;
    m_ready = false;
    emit wantsAudioChanged(false);
#ifdef OKSASDR_TRIAL
    if (m_trial) {
        m_trial->state(m_scene.connected, false);
    }
#endif
    m_live->stop();
    m_ending.start();
    // The finished lines stay for their time; the next start counts anew.
    m_lines.removeIf([](const Line& l) { return !l.done; });
    for (Line& l : m_lines) {
        l.id = 0;
    }
    emit log(QStringLiteral("stopped: %1").arg(QLatin1String(why)));
}

void MobileTranslation::clearLines()
{
    m_lines.clear();
    m_age.stop();
    m_hint.clear();
    m_hintEnds.stop();
}

// The language and the way of reading the recogniser was started with.
QString MobileTranslation::with() const
{
    return language() + (growing() ? QStringLiteral("+") : QString());
}

void MobileTranslation::hint(const QString& text, int ms)
{
    m_hint = text;
    m_hintEnds.start(ms);
    emit linesChanged();
}

void MobileTranslation::caption(const LiveCaption& c)
{
    // Nor what the station before this one had said.
    if (!m_running || c.start < m_from - 0.1) {
        return;
    }
#ifdef OKSASDR_TRIAL
    if (m_trial) {
        m_trial->line(c);
    }
#endif
    const auto at = std::find_if(m_lines.begin(), m_lines.end(), [&c](const Line& l) { return l.id == c.id; });
    if (c.dropped) {
        if (at != m_lines.end()) {
            m_lines.erase(at);
        }
        hint(tr("Speech, but too unclear to write"), 8000);
        return;
    }
    m_hint.clear();
    m_hintEnds.stop();
    const Line line{c.id, c.original, c.english, c.done, m_clock.elapsed()};
    if (at != m_lines.end()) {
        *at = line;
    } else {
        m_lines.append(line);
        if (m_lines.size() > kKept) {
            m_lines.removeFirst();
        }
    }
    if (!m_age.isActive()) {
        m_age.start();
    }
    emit linesChanged();
}

void MobileTranslation::feed(const float* samples, int frames, int channels, int rate)
{
    if (!m_running || m_scene.transmitting || (m_txEnded >= 0 && m_clock.elapsed() - m_txEnded < kAfterTxMs)) {
        return;
    }
    m_fed += double(frames) / rate;
#ifdef OKSASDR_TRIAL
    if (m_trial) {
        m_trial->fed(m_fed);
    }
#endif
    m_live->feed(samples, frames, channels, rate);
}

} // namespace AetherSDR::mobile
