#include "SignedEntitlements.h"

#include <QCoreApplication>
#include <QFile>

#include <cstdint>

// Reads the entitlements blob from a Mach-O code signature, so the log can
// say whether the build was signed with Multicast Networking (roadmap 165):
// without it iOS drops a radio's discovery broadcasts and "On this network"
// stays empty, which a tester's log could not tell from a network problem.
//
// Layout (Apple's cs_blobs.h and loader.h): the LC_CODE_SIGNATURE load
// command points to a SuperBlob (big-endian, magic 0xfade0cc0) whose index
// lists blobs by slot; slot 5 is the entitlements blob (magic 0xfade7171),
// an XML plist after its 8-byte header.

namespace AetherSDR::mobile {

namespace {

constexpr quint32 kMhMagic64 = 0xfeedfacf;      // little-endian on disk
constexpr quint32 kFatMagic = 0xcafebabe;       // big-endian on disk
constexpr quint32 kFatMagic64 = 0xcafebabf;
constexpr quint32 kCpuTypeArm64 = 0x0100000c;
constexpr quint32 kLcCodeSignature = 0x1d;
constexpr quint32 kSuperBlobMagic = 0xfade0cc0;
constexpr quint32 kEntitlementsMagic = 0xfade7171;
constexpr quint32 kEntitlementsSlot = 5;

quint32 le32(const QByteArray& d, qint64 at)
{
    if (at < 0 || at + 4 > d.size()) return 0;
    const auto* p = reinterpret_cast<const uchar*>(d.constData()) + at;
    return quint32(p[0]) | quint32(p[1]) << 8 | quint32(p[2]) << 16 | quint32(p[3]) << 24;
}

quint32 be32(const QByteArray& d, qint64 at)
{
    if (at < 0 || at + 4 > d.size()) return 0;
    const auto* p = reinterpret_cast<const uchar*>(d.constData()) + at;
    return quint32(p[0]) << 24 | quint32(p[1]) << 16 | quint32(p[2]) << 8 | quint32(p[3]);
}

quint64 be64(const QByteArray& d, qint64 at)
{
    return quint64(be32(d, at)) << 32 | be32(d, at + 4);
}

// The entitlements of the thin 64-bit Mach-O at `base`.
QByteArray fromThin(const QByteArray& d, qint64 base)
{
    if (le32(d, base) != kMhMagic64) return {};
    const quint32 ncmds = le32(d, base + 16);
    qint64 at = base + 32; // sizeof(mach_header_64)
    for (quint32 i = 0; i < ncmds && at + 8 <= d.size(); ++i) {
        const quint32 cmd = le32(d, at);
        const quint32 size = le32(d, at + 4);
        if (size < 8) return {};
        if (cmd == kLcCodeSignature) {
            const qint64 sig = base + le32(d, at + 8);
            if (be32(d, sig) != kSuperBlobMagic) return {};
            const quint32 count = be32(d, sig + 8);
            for (quint32 j = 0; j < count && j < 64; ++j) {
                const qint64 entry = sig + 12 + qint64(j) * 8;
                if (be32(d, entry) != kEntitlementsSlot) continue;
                const qint64 blob = sig + be32(d, entry + 4);
                if (be32(d, blob) != kEntitlementsMagic) return {};
                const qint64 length = be32(d, blob + 4);
                if (length < 8 || blob + length > d.size()) return {};
                return d.mid(blob + 8, length - 8);
            }
            return {};
        }
        at += size;
    }
    return {};
}

} // namespace

QByteArray signedEntitlements(const QByteArray& d)
{
    const quint32 fat = be32(d, 0);
    if (fat != kFatMagic && fat != kFatMagic64) return fromThin(d, 0);
    // Universal: the arm64 slice, else the first that has entitlements.
    const quint32 n = be32(d, 4);
    const qint64 entrySize = fat == kFatMagic64 ? 32 : 20;
    QByteArray first;
    for (quint32 i = 0; i < n && i < 16; ++i) {
        const qint64 e = 8 + qint64(i) * entrySize;
        const qint64 offset = fat == kFatMagic64 ? qint64(be64(d, e + 8)) : qint64(be32(d, e + 8));
        const QByteArray ent = fromThin(d, offset);
        if (be32(d, e) == kCpuTypeArm64 && !ent.isEmpty()) return ent;
        if (first.isEmpty()) first = ent;
    }
    return first;
}

QByteArray ownSignedEntitlements()
{
    QFile exe(QCoreApplication::applicationFilePath());
    if (!exe.open(QIODevice::ReadOnly)) return {};
    // Mapped, not read: the executable is large and only its signature counts.
    uchar* mapped = exe.map(0, exe.size());
    if (!mapped) return {};
    const QByteArray view = QByteArray::fromRawData(reinterpret_cast<const char*>(mapped), exe.size());
    QByteArray ent = signedEntitlements(view);
    ent.detach(); // a copy that outlives the mapping
    exe.unmap(mapped);
    return ent;
}

bool entitlementOn(const QByteArray& plist, const QByteArray& key)
{
    const QByteArray tag = "<key>" + key + "</key>";
    const qsizetype at = plist.indexOf(tag);
    if (at < 0) return false;
    return plist.mid(at + tag.size()).trimmed().startsWith("<true/>");
}

} // namespace AetherSDR::mobile
