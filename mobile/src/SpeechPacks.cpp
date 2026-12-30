#include "SpeechPacks.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QSet>
#include <QStorageInfo>
#include <QThreadPool>

#include <algorithm>
#include <memory>

#include <zlib.h>

namespace AetherSDR::mobile {

namespace {

struct PackFile {
    const char* name;      // as kept, unpacked
    qint64 packed;         // the size of its .gz
    const char* packedSha;
    qint64 size;           // unpacked
    const char* sha;
};

struct Language {
    const char* code;
    const char* name;
    const char* files[4];   // recogniser, translation model, vocabulary, the English vocabulary (or null)
};

constexpr const char* kVoice = "vad.onnx";

// The one address all the files come from, each as NAME.gz. It points nowhere:
// where the files are kept is not decided (roadmap 585), and until it is, a
// download says so. A trial build gets its own from CMake.
#ifndef OKSASDR_SPEECH_ADDRESS
#define OKSASDR_SPEECH_ADDRESS ""
#endif
constexpr const char* kAddress = OKSASDR_SPEECH_ADDRESS;

const QString kCut = QStringLiteral("The download was cut off. Try again.");
const QString kNoAnswer = QStringLiteral("No answer from the server. Check this device's network.");
const QString kDamaged = QStringLiteral("The downloaded file is damaged. Download it again.");
const QString kNoRoom = QStringLiteral("There is not enough free space on this device.");
const QString kNotSaved = QStringLiteral("The language could not be saved on this device.");

#ifdef OKSASDR_TRIAL
QString s_trial;
#endif

// OKSASDR_SPEECH_URL in the environment, for trials: a folder of this
// computer or a server on it, nothing else. Else the address above.
QUrl address(const QString& name)
{
#ifdef OKSASDR_TRIAL
    if (!s_trial.isEmpty()) {
        return QUrl(s_trial + QLatin1Char('/') + name + QStringLiteral(".gz"));
    }
#endif
    const QString own = qEnvironmentVariable("OKSASDR_SPEECH_URL");
    if (own.startsWith(QLatin1Char('/'))) {
        return QUrl::fromLocalFile(own + QLatin1Char('/') + name + QStringLiteral(".gz"));
    }
    const QUrl url(own);
    const bool here = url.scheme() == QLatin1String("http") && url.host() == QLatin1String("127.0.0.1");
    const QString from = here ? own : QString::fromLatin1(kAddress);
    return from.isEmpty() ? QUrl() : QUrl(from + QLatin1Char('/') + name + QStringLiteral(".gz"));
}

#include "SpeechPackList.inc"

const PackFile* file(const QString& name)
{
    for (const PackFile& f : kFiles) {
        if (name == QLatin1String(f.name)) {
            return &f;
        }
    }
    return nullptr;
}

const Language* language(const QString& code)
{
    for (const Language& l : kLanguages) {
        if (code == QLatin1String(l.code)) {
            return &l;
        }
    }
    return nullptr;
}

QStringList filesOf(const Language& l)
{
    QStringList out{QLatin1String(kVoice)};
    for (const char* f : l.files) {
        if (f) {
            out << QLatin1String(f);
        }
    }
    return out;
}

// The .gz unpacked beside its place, its contents checked, then moved there.
QString unpackFile(const QString& from, const QString& to, const PackFile& f)
{
    QFile in(from);
    const QString part = from + QStringLiteral(".new");   // from has the download's number
    QFile out(part);
    if (!in.open(QIODevice::ReadOnly) || !out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return kNotSaved;
    }
    z_stream z{};
    if (inflateInit2(&z, 15 + 16) != Z_OK) {
        return QStringLiteral("The language could not be unpacked.");
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    QByteArray buf(256 * 1024, Qt::Uninitialized);
    QByteArray data;
    QString why;
    int state = Z_OK;
    qint64 size = 0;
    while (state != Z_STREAM_END && why.isEmpty()) {
        if (z.avail_in == 0) {
            data = in.read(256 * 1024);
            if (data.isEmpty()) {
                why = kDamaged;
                break;
            }
            z.next_in = reinterpret_cast<Bytef*>(data.data());
            z.avail_in = uInt(data.size());
        }
        z.next_out = reinterpret_cast<Bytef*>(buf.data());
        z.avail_out = uInt(buf.size());
        state = inflate(&z, Z_NO_FLUSH);
        if (state != Z_OK && state != Z_STREAM_END) {
            why = kDamaged;
            break;
        }
        const qsizetype n = buf.size() - qsizetype(z.avail_out);
        size += n;
        hash.addData(QByteArrayView(buf.constData(), n));
        if (size > f.size) {
            why = kDamaged;
        } else if (out.write(buf.constData(), n) != n) {
            why = kNoRoom;
        }
    }
    inflateEnd(&z);
    if (why.isEmpty() && (size != f.size || hash.result().toHex() != f.sha)) {
        why = kDamaged;
    }
    if (why.isEmpty() && !out.flush()) {
        why = kNoRoom;
    }
    out.close();
    if (why.isEmpty()) {
        QFile::remove(to);
        if (!QFile::rename(part, to)) {
            why = kNotSaved;
        }
    }
    if (!why.isEmpty()) {
        QFile::remove(part);
    }
    return why;
}

} // namespace

SpeechPacks::SpeechPacks(const QString& dir, QObject* parent)
    : QObject(parent)
    , m_dir(dir)
{
    const QDir d(m_dir);
    if (!d.exists()) {
        return;
    }
    // What a download left that was going on when the app ended (a phone ends
    // an app it no longer shows): away, and told where the language is.
    const QStringList left = d.entryList({QStringLiteral("*.gz"), QStringLiteral("*.new")}, QDir::Files);
    for (const QString& f : left) {
        QFile::remove(path(f));
    }
    const QStringList cut = d.entryList({QStringLiteral("*.loading")}, QDir::Files);
    for (const QString& f : cut) {
        QFile::remove(path(f));
        const QString code = f.section(QLatin1Char('.'), 0, 0);
        if (language(code) && !has(code)) {
            m_errors.insert(code, kCut);
        }
    }
    sweep();
}

#ifdef OKSASDR_TRIAL
void SpeechPacks::setAddress(const QString& url)
{
    s_trial = url;
}
#endif

SpeechPacks::~SpeechPacks()
{
    for (Job& j : m_jobs) {
        if (j.reply) {
            j.reply->disconnect(this);
            j.reply->abort();
        }
    }
}

QString SpeechPacks::path(const QString& f) const
{
    return m_dir + QLatin1Char('/') + f;
}

bool SpeechPacks::whole(const QString& name) const
{
    const PackFile* f = file(name);
    const QFileInfo i(path(name));
    return f && i.isFile() && i.size() == f->size;
}

bool SpeechPacks::has(const QString& code) const
{
    const Language* l = language(code);
    if (!l) {
        return false;
    }
    const QStringList files = filesOf(*l);
    return std::all_of(files.cbegin(), files.cend(), [this](const QString& f) { return whole(f); });
}

QVariantList SpeechPacks::languages() const
{
    QVariantList out;
    for (const Language& l : kLanguages) {
        out.append(info(QLatin1String(l.code)));
    }
    return out;
}

QVariantMap SpeechPacks::info(const QString& code) const
{
    const Language* l = language(code);
    if (!l) {
        return {};
    }
    qint64 bytes = 0;
    qint64 missing = 0;
    qint64 used = 0;
    const QStringList files = filesOf(*l);
    for (const QString& name : files) {
        const PackFile* f = file(name);
        bytes += f->packed;
        if (whole(name)) {
            used += f->size;
        } else {
            missing += f->packed;
        }
    }
    QString shares;
    if (missing > 0 && whole(QLatin1String(l->files[0]))) {
        for (const Language& other : kLanguages) {
            if (shares.isEmpty() && qstrcmp(other.files[0], l->files[0]) == 0 && has(QLatin1String(other.code))) {
                shares = QString::fromUtf8(other.name);
            }
        }
    }
    const auto job = m_jobs.constFind(code);
    const bool busy = job != m_jobs.constEnd();
    return {{QStringLiteral("code"), code},
            {QStringLiteral("name"), QString::fromUtf8(l->name)},
            {QStringLiteral("bytes"), bytes},
            {QStringLiteral("missing"), missing},
            {QStringLiteral("used"), used},
            {QStringLiteral("have"), missing == 0},
            {QStringLiteral("busy"), busy},
            {QStringLiteral("total"), busy ? job->total : missing},
            {QStringLiteral("progress"), busy && job->total > 0 ? double(job->before + job->now) / double(job->total) : 0.0},
            {QStringLiteral("shares"), shares},
            {QStringLiteral("error"), m_errors.value(code)}};
}

qint64 SpeechPacks::used() const
{
    qint64 n = 0;
    const QFileInfoList files = QDir(m_dir).entryInfoList(QDir::Files);
    for (const QFileInfo& f : files) {
        n += f.size();
    }
    return n;
}

void SpeechPacks::download(const QString& code)
{
    const Language* l = language(code);
    if (!l || m_jobs.contains(code)) {
        return;
    }
    m_errors.remove(code);
    Job job;
    qint64 room = 0;
    const QStringList files = filesOf(*l);
    for (const QString& name : files) {
        if (!whole(name)) {
            job.files << name;
            job.total += file(name)->packed;
            room += file(name)->packed + file(name)->size;
        }
    }
    if (job.files.isEmpty()) {
        emit changed();
        emit done(code);
        return;
    }
    if (address(QString()).isEmpty()) {
        fail(code, QStringLiteral("There is no place to download it from yet."));
        return;
    }
    QDir().mkpath(m_dir);
    const QStorageInfo disk(m_dir);
    if (disk.isValid() && disk.bytesAvailable() < room + 50'000'000) {
        fail(code, kNoRoom);
        return;
    }
    job.serial = ++m_serial;
    m_jobs.insert(code, job);
    mark(code, true);
    next(code);
    emit changed();
}

void SpeechPacks::next(const QString& code)
{
    Job& job = m_jobs[code];
    // Another language's download may have brought a shared file meanwhile.
    while (!job.files.isEmpty() && whole(job.files.first())) {
        job.before += file(job.files.takeFirst())->packed;
    }
    if (job.files.isEmpty()) {
        m_jobs.remove(code);
        mark(code, false);
        emit changed();
        emit done(code);
        return;
    }
    const QString name = job.files.first();
    const PackFile* f = file(name);
    if (!m_net) {
        m_net = new QNetworkAccessManager(this);
    }
    const QUrl url = address(name);
    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setTransferTimeout(30000);
    // The bytes as they are, for the checksum.
    request.setRawHeader("Accept-Encoding", "identity");
    const int serial = job.serial;
    const QString part = path(name + QStringLiteral(".%1.gz").arg(serial));
    auto out = std::make_shared<QFile>(part);
    if (!out->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        fail(code, kNotSaved);
        return;
    }
    auto hash = std::make_shared<QCryptographicHash>(QCryptographicHash::Sha256);
    QNetworkReply* reply = m_net->get(request);
    job.reply = reply;
    job.now = 0;
    const bool folder = url.isLocalFile();   // a trial's: no server's answer to look at
    connect(reply, &QNetworkReply::readyRead, this, [this, code, reply, out, hash, f, folder] {
        if (!folder && reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 200) {
            return;
        }
        const QByteArray d = reply->readAll();
        hash->addData(d);
        Job& j = m_jobs[code];
        const int was = int(100 * (j.before + j.now) / std::max<qint64>(1, j.total));
        j.now += d.size();
        if (j.now > f->packed || out->write(d) != d.size()) {
            reply->abort();
            return;
        }
        if (int(100 * (j.before + j.now) / std::max<qint64>(1, j.total)) != was) {
            emit changed();
        }
    });
    connect(reply, &QNetworkReply::finished, this, [this, code, reply, out, hash, f, name, part, serial, folder] {
        reply->deleteLater();
        const bool wrote = out->error() == QFileDevice::NoError && out->flush();
        out->close();
        Job& j = m_jobs[code];
        j.reply = nullptr;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        QString why;
        if (!wrote) {
            why = kNoRoom;
        } else if (j.now > f->packed) {
            why = kDamaged;
        } else if (reply->error() != QNetworkReply::NoError || (!folder && status != 200)) {
            why = status >= 400 ? QStringLiteral("The server does not have the file (error %1).").arg(status)
                : status == 0 && !folder ? kNoAnswer   // it never began
                                         : kCut;
        } else if (j.now != f->packed || hash->result().toHex() != f->packedSha) {
            why = kDamaged;
        }
        if (!why.isEmpty()) {
            QFile::remove(part);
            fail(code, why);
            return;
        }
        unpack(code, name, serial);
    });
}

void SpeechPacks::unpack(const QString& code, const QString& name, int serial)
{
    const QString from = path(name + QStringLiteral(".%1.gz").arg(serial));
    const QString to = path(name);
    const PackFile* f = file(name);
    const QPointer<SpeechPacks> self(this);
    QThreadPool::globalInstance()->start([self, code, name, serial, from, to, f] {
        const QString why = unpackFile(from, to, *f);
        QFile::remove(from);
        QMetaObject::invokeMethod(qApp, [self, code, name, serial, why] {
            if (!self) {
                return;
            }
            const auto j = self->m_jobs.find(code);
            if (j == self->m_jobs.end() || j->serial != serial) {
                self->sweep();   // cancelled meanwhile
                return;
            }
            if (!why.isEmpty()) {
                self->fail(code, why);
                return;
            }
            j->before += file(name)->packed;
            j->now = 0;
            j->files.removeFirst();
            self->next(code);
            emit self->changed();
        }, Qt::QueuedConnection);
    });
}

void SpeechPacks::fail(const QString& code, const QString& reason)
{
    m_jobs.remove(code);
    mark(code, false);
    m_errors.insert(code, reason);
    // The files that came whole stay: a new try fetches only the rest.
    emit changed();
    emit failed(code, reason);
}

void SpeechPacks::cancel(const QString& code)
{
    const auto j = m_jobs.find(code);
    if (j == m_jobs.end()) {
        return;
    }
    if (QNetworkReply* reply = j->reply) {
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
        QFile::remove(path(j->files.first() + QStringLiteral(".%1.gz").arg(j->serial)));
    }
    m_jobs.erase(j);
    mark(code, false);
    sweep();
    emit changed();
}

void SpeechPacks::remove(const QString& code)
{
    cancel(code);
    m_errors.remove(code);
    const Language* l = language(code);
    if (l) {
        // Its own files, then what no other language uses.
        QFile::remove(path(QLatin1String(l->files[1])));
        sweep();
    }
    emit changed();
}

// A download going on is marked in the folder: the app may end before it does.
void SpeechPacks::mark(const QString& code, bool loading)
{
    QFile f(path(code + QStringLiteral(".loading")));
    if (!loading) {
        f.remove();
    } else if (f.open(QIODevice::WriteOnly)) {
        f.close();
    }
}

// Files of no downloaded language, and of none being downloaded, away.
void SpeechPacks::sweep()
{
    QSet<QString> keep;
    for (const Language& l : kLanguages) {
        const QString code = QLatin1String(l.code);
        if (has(code) || m_jobs.contains(code)) {
            for (const QString& f : filesOf(l)) {
                keep.insert(f);
            }
        }
    }
    for (const PackFile& f : kFiles) {
        if (!keep.contains(QLatin1String(f.name))) {
            QFile::remove(path(QLatin1String(f.name)));
        }
    }
}

LiveTranslation::Setup SpeechPacks::setup(const QString& code) const
{
    LiveTranslation::Setup s;
    const Language* l = language(code);
    if (l && has(code)) {
        s.language = QLatin1String(l->code);
        s.voice = path(QLatin1String(kVoice));
        s.recogniser = path(QLatin1String(l->files[0]));
        s.model = path(QLatin1String(l->files[1]));
        s.vocabulary = path(QLatin1String(l->files[2]));
        if (l->files[3]) {
            s.englishVocabulary = path(QLatin1String(l->files[3]));
        }
    }
    return s;
}

QStringList SpeechPacks::credits()
{
    return {QStringLiteral("Speech recognition: TinyASR by Telegram, Apache License 2.0"),
            QStringLiteral("Voice detection: Silero VAD, MIT License"),
            QStringLiteral("Translation: the Firefox translation models by Mozilla, Mozilla Public License 2.0"),
            QStringLiteral("Translation engine: fxtranslate by Greg Tatum, Mozilla Public License 2.0")};
}

} // namespace AetherSDR::mobile
