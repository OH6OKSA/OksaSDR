#pragma once

#include "LiveTranslation.h"

#include <QHash>
#include <QObject>
#include <QStringList>
#include <QVariantList>

class QNetworkAccessManager;
class QNetworkReply;

namespace AetherSDR::mobile {

// The languages of the live translation (roadmap 585): what each needs, its
// download with the size said before and a checksum after, and its removal.
// Nothing is downloaded unasked, and no file is taken into use before its
// checksum is right: a half or damaged one is removed and told. A recogniser may serve several languages
// (Spanish, Portuguese and Italian share one): it comes with the first and
// goes with the last of them.
class SpeechPacks : public QObject {
    Q_OBJECT

public:
    // dir: where the files are kept (made when needed).
    explicit SpeechPacks(const QString& dir, QObject* parent = nullptr);
    ~SpeechPacks() override;

    // Every language, by name: code, name, bytes (its whole download),
    // missing (what a download would fetch now), used (on the disk), have,
    // busy, progress (0 ... 1), error, shares (a language on the device that
    // has a part of it already).
    QVariantList languages() const;
    QVariantMap info(const QString& code) const;
    bool has(const QString& code) const;
    // Bytes all the kept files take.
    qint64 used() const;

    void download(const QString& code);
    void cancel(const QString& code);
    void remove(const QString& code);

    // The files of a downloaded language for LiveTranslation::start().
    LiveTranslation::Setup setup(const QString& code) const;

#ifdef OKSASDR_TRIAL
    // A trial's own server at home, "http://192.168.1.2:9007"; "" is none.
    static void setAddress(const QString& url);
#endif

    // The sources and licences, for the app's own licence page.
    static QStringList credits();

signals:
    void changed();
    void done(const QString& code);
    void failed(const QString& code, const QString& reason);

private:
    struct Job {
        QStringList files;   // still to fetch, the present one first
        qint64 total = 0;
        qint64 before = 0;   // bytes of the files already fetched
        qint64 now = 0;
        QNetworkReply* reply = nullptr;
        int serial = 0;
    };

    void next(const QString& code);
    void unpack(const QString& code, const QString& file, int serial);
    void fail(const QString& code, const QString& reason);
    void mark(const QString& code, bool loading);
    void sweep();
    QString path(const QString& file) const;
    bool whole(const QString& file) const;

    QString m_dir;
    QNetworkAccessManager* m_net = nullptr;
    QHash<QString, Job> m_jobs;
    QHash<QString, QString> m_errors;
    int m_serial = 0;
};

} // namespace AetherSDR::mobile
