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
    const char* url;       // the makers' .gz, a fixed version
    qint64 packed;         // its size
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
        return QStringLiteral("The language could not be saved on this device.");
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
                why = QStringLiteral("The downloaded file is damaged. Download it again.");
                break;
            }
            z.next_in = reinterpret_cast<Bytef*>(data.data());
            z.avail_in = uInt(data.size());
        }
        z.next_out = reinterpret_cast<Bytef*>(buf.data());
        z.avail_out = uInt(buf.size());
        state = inflate(&z, Z_NO_FLUSH);
        if (state != Z_OK && state != Z_STREAM_END) {
            why = QStringLiteral("The downloaded file is damaged. Download it again.");
            break;
        }
        const qsizetype n = buf.size() - qsizetype(z.avail_out);
        size += n;
        hash.addData(QByteArrayView(buf.constData(), n));
        if (size > f.size) {
            why = QStringLiteral("The downloaded file is damaged. Download it again.");
        } else if (out.write(buf.constData(), n) != n) {
            why = QStringLiteral("There is not enough free space on this device.");
        }
    }
    inflateEnd(&z);
    if (why.isEmpty() && (size != f.size || hash.result().toHex() != f.sha)) {
        why = QStringLiteral("The downloaded file is damaged. Download it again.");
    }
    if (why.isEmpty() && !out.flush()) {
        why = QStringLiteral("There is not enough free space on this device.");
    }
    out.close();
    if (why.isEmpty()) {
        QFile::remove(to);
        if (!QFile::rename(part, to)) {
            why = QStringLiteral("The language could not be saved on this device.");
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
    // What a stopped download left.
    const QStringList left = QDir(m_dir).entryList({QStringLiteral("*.gz"), QStringLiteral("*.new")}, QDir::Files);
    for (const QString& f : left) {
        QFile::remove(path(f));
    }
    sweep();
}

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
        const QString code = QLatin1String(l.code);
        qint64 bytes = 0;
        qint64 missing = 0;
        qint64 used = 0;
        const QStringList files = filesOf(l);
        for (const QString& name : files) {
            const PackFile* f = file(name);
            bytes += f->packed;
            if (whole(name)) {
                used += f->size;
            } else {
                missing += f->packed;
            }
        }
        const auto job = m_jobs.constFind(code);
        const bool busy = job != m_jobs.constEnd();
        out.append(QVariantMap{{QStringLiteral("code"), code},
                               {QStringLiteral("name"), QString::fromUtf8(l.name)},
                               {QStringLiteral("bytes"), bytes},
                               {QStringLiteral("missing"), missing},
                               {QStringLiteral("used"), used},
                               {QStringLiteral("have"), missing == 0},
                               {QStringLiteral("busy"), busy},
                               {QStringLiteral("progress"),
                                busy && job->total > 0 ? double(job->before + job->now) / double(job->total) : 0.0},
                               {QStringLiteral("error"), m_errors.value(code)}});
    }
    return out;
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
    QDir().mkpath(m_dir);
    const QStorageInfo disk(m_dir);
    if (disk.isValid() && disk.bytesAvailable() < room + 50'000'000) {
        fail(code, QStringLiteral("There is not enough free space on this device."));
        return;
    }
    job.serial = ++m_serial;
    m_jobs.insert(code, job);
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
        emit changed();
        emit done(code);
        return;
    }
    const QString name = job.files.first();
    const PackFile* f = file(name);
    // Our own copy of the files (or a test's), else the makers' address.
    const QString own = qEnvironmentVariable("OKSASDR_SPEECH_URL");
    const QUrl url(own.isEmpty() ? QLatin1String(f->url) : own + QLatin1Char('/') + name + QStringLiteral(".gz"));
    if (!m_net) {
        m_net = new QNetworkAccessManager(this);
    }
    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setTransferTimeout(30000);
    // The bytes as they are, for the checksum.
    request.setRawHeader("Accept-Encoding", "identity");
    const int serial = job.serial;
    const QString part = path(name + QStringLiteral(".%1.gz").arg(serial));
    auto out = std::make_shared<QFile>(part);
    if (!out->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        fail(code, QStringLiteral("The language could not be saved on this device."));
        return;
    }
    auto hash = std::make_shared<QCryptographicHash>(QCryptographicHash::Sha256);
    QNetworkReply* reply = m_net->get(request);
    job.reply = reply;
    job.now = 0;
    connect(reply, &QNetworkReply::readyRead, this, [this, code, reply, out, hash, f] {
        if (reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 200) {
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
    connect(reply, &QNetworkReply::finished, this, [this, code, reply, out, hash, f, name, part, serial] {
        reply->deleteLater();
        const bool wrote = out->error() == QFileDevice::NoError && out->flush();
        out->close();
        Job& j = m_jobs[code];
        j.reply = nullptr;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        QString why;
        if (!wrote) {
            why = QStringLiteral("There is not enough free space on this device.");
        } else if (j.now > f->packed) {
            why = QStringLiteral("The downloaded file is damaged. Download it again.");
        } else if (reply->error() != QNetworkReply::NoError || status != 200) {
            why = status >= 400 ? QStringLiteral("The server does not have the file (error %1).").arg(status)
                                : QStringLiteral("The download was cut off. Try again.");
        } else if (j.now != f->packed || hash->result().toHex() != f->packedSha) {
            why = QStringLiteral("The downloaded file is damaged. Download it again.");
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
