/**
 * @file JSC.cpp
 * @brief Implementation of JSC class for compression and decompression
 *
 * This file is part of JS8Call.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 * (C) 2018 Jordan Sherer <kn4crd@gmail.com> - All Rights Reserved
 */

#include "JSC.h"
#include "Varicode.h"

#include <QCache>
#include <QDebug>

#include <cmath>

QMap<QString, quint32> LOOKUP_CACHE;

/**
 * @brief Generates a codeword for the given index and parameters.
 *
 * @param index
 * @param separate
 * @param bytesize
 * @param s
 * @param c
 * @return Codeword
 */
Codeword JSC::codeword(quint32 index, bool separate, quint32 bytesize,
                       quint32 s, quint32 c) {
    QList<Codeword> out;

    quint32 v = ((index % s) << 1) + (quint32)separate;
    out.prepend(Varicode::intToBits(v, bytesize + 1));

    quint32 x = index / s;
    while (x > 0) {
        x -= 1;
        out.prepend(Varicode::intToBits((x % c) + s, bytesize));
        x /= c;
    }

    Codeword word;
    foreach (auto w, out) {
        word.append(w);
    }

    return word;
}

/**
 * @brief Compresses the given text into a list of codeword pairs.
 *
 * @param text
 * @return QList<CodewordPair>
 */
QList<CodewordPair> JSC::compress(QString text) {
    QList<CodewordPair> out;

    const quint32 b = 4;
    const quint32 s = 7;
    const quint32 c = pow(2, 4) - s;

    QString space(" ");

    QStringList words = text.split(" ", Qt::KeepEmptyParts);

    for (int i = 0, len = words.length(); i < len; i++) {
        QString w = words[i];

        bool isLastWord = (i == len - 1);
        bool ok = false;
        bool isSpaceCharacter = false;

        // if this is an empty part, it should be a space, unless its the last
        // word.
        if (w.isEmpty() && !isLastWord) {
            w = space;
            isSpaceCharacter = true;
        }

        while (!w.isEmpty()) {
            // this does both prefix and full match lookup
            auto index = lookup(w, &ok);
            if (!ok) {
                break;
            }

            auto t = JSC::mapTable()[index];

            w = QString(w).mid(t.size);

            bool isLast = w.isEmpty();
            bool shouldAppendSpace = isLast && !isSpaceCharacter && !isLastWord;

            out.append(
                {codeword(index, shouldAppendSpace, b, s, c),
                 (quint32)t.size + (shouldAppendSpace
                                        ? 1
                                        : 0) /* for the space that follows */});
        }
    }

    return out;
}

/**
 * @brief Decompresses the given bit vector into a string.
 *
 * @param bitvec
 * @return QString
 */
QString JSC::decompress(Codeword const &bitvec) {
    const quint32 b = 4;
    const quint32 s = 7;
    const quint32 c = pow(2, b) - s;

    QStringList out;

    quint32 base[8];
    base[0] = 0;
    base[1] = s;
    base[2] = base[1] + s * c;
    base[3] = base[2] + s * c * c;
    base[4] = base[3] + s * c * c * c;
    base[5] = base[4] + s * c * c * c * c;
    base[6] = base[5] + s * c * c * c * c * c;
    base[7] = base[6] + s * c * c * c * c * c * c;

    QList<quint64> bytes;
    QList<quint32> separators;

    int i = 0;
    int count = bitvec.count();
    while (i < count) {
        auto b = bitvec.mid(i, 4);
        if (b.length() != 4) {
            break;
        }
        quint64 byte = Varicode::bitsToInt(b);
        bytes.append(byte);
        i += 4;

        if (byte < s) {
            if (count - i > 0 && bitvec.at(i)) {
                separators.append(bytes.length() - 1);
            }
            i += 1;
        }
    }

    quint32 start = 0;
    while (start < (quint32)bytes.length()) {
        quint32 k = 0;
        quint32 j = 0;

        while (start + k < (quint32)bytes.length() && bytes[start + k] >= s) {
            j = j * c + (bytes[start + k] - s);
            k++;
        }
        if (j >= JSC::size) {
            break;
        }

        if (start + k >= (quint32)bytes.length()) {
            break;
        }
        j = j * s + bytes[start + k] + base[k];

        if (j >= JSC::size) {
            break;
        }

        // map is in latin1 format, not utf-8; size is what the compressor consumed
        auto word = QLatin1String(JSC::mapTable()[j].str, JSC::mapTable()[j].size);

        out.append(word);
        if (!separators.isEmpty() && separators.first() == start + k) {
            out.append(" ");
            separators.removeFirst();
        }

        start = start + (k + 1);
    }

    return out.join("");
}

/**
 * @brief Checks if the given word exists in the compression map.
 *
 * @param w
 * @param pIndex
 * @return true
 * @return false
 */
bool JSC::exists(QString w, quint32 *pIndex) {
    bool found = false;
    quint32 index = lookup(w, &found);
    if (pIndex)
        *pIndex = index;
    return found && JSC::mapTable()[index].size == w.length();
}

/**
 * @brief Looks up the index of the given word in the compression map.
 *
 * @param w
 * @param ok
 * @return quint32
 */
quint32 JSC::lookup(QString w, bool *ok) {
    if (LOOKUP_CACHE.contains(w)) {
        if (ok)
            *ok = true;
        return LOOKUP_CACHE[w];
    }

    bool found = false;
    quint32 result = lookup(w.toLatin1().data(), &found);
    if (found) {
        LOOKUP_CACHE[w] = result;
    }

    if (ok)
        *ok = found;
    return result;
}

/**
 * @brief Looks up the index of the given C-style string in the compression map.
 *
 * @param b
 * @param ok
 * @return quint32
 */
quint32 JSC::lookup(char const *b, bool *ok) {
    quint32 index = 0;
    quint32 count = 0;
    bool found = false;

    // first find prefix match to jump into the list faster
    for (quint32 i = 0; i < JSC::prefixSize; i++) {
        // skip obvious non-prefixes...
        if (b[0] != JSC::prefixTable()[i].str[0]) {
            continue;
        }

        // ok, we found one... let's end early for single char strings.
        if (JSC::prefixTable()[i].size == 1) {
            if (ok)
                *ok = true;
            return JSC::listTable()[JSC::prefixTable()[i].index].index;
        }

        // otherwise, keep track of the first index in the list and the number
        // of elements
        index = JSC::prefixTable()[i].index;
        count = JSC::prefixTable()[i].size;
        found = true;
        break;
    }

    // no prefix found... no lookup
    if (!found) {
        if (ok)
            *ok = false;
        return 0;
    }

    // now that we have the first index in the list, let's just iterate through
    // the list, comparing words along the way
    for (quint32 i = index; i < index + count; i++) {
        quint32 len = JSC::listTable()[i].size;
        if (strncmp(b, JSC::listTable()[i].str, len) == 0) {
            if (ok)
                *ok = true;
            return JSC::listTable()[i].index;
        }
    }

    if (ok)
        *ok = false;
    return 0;
}

// ---- OksaSDR: the JSC tables from the compressed resource ----
#include <QFile>
#include <vector>
namespace {
struct JscTables {
    QByteArray blob;
    std::vector<Tuple> map, list, prefix;
    bool ok{false};
};
quint32 rd32(const QByteArray &b, qsizetype &p) {
    if (p + 4 > b.size()) { p = b.size() + 1; return 0; }
    auto const *u = reinterpret_cast<const unsigned char *>(b.constData() + p);
    p += 4;
    return quint32(u[0]) | (quint32(u[1]) << 8) | (quint32(u[2]) << 16) | (quint32(u[3]) << 24);
}
JscTables load() {
    JscTables t;
    QString path = qEnvironmentVariable("OKSASDR_JSC_PATH");
    if (path.isEmpty()) path = QStringLiteral(":/js8/jsc.qz");
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return t;
    t.blob = qUncompress(f.readAll());
    const QByteArray &b = t.blob;
    qsizetype p = 0;
    if (b.size() < 8 || !b.startsWith("JSC4")) return t;
    p = 4;
    quint32 const n = rd32(b, p);
    if (n != JSC::size) return t;
    t.map.resize(n);
    for (quint32 i = 0; i < n && p < b.size(); ++i) {
        int const sz = static_cast<unsigned char>(b.at(p++));
        const char *w = b.constData() + p;
        qsizetype const len = qstrnlen(w, b.size() - p);
        t.map[i] = Tuple{w, sz, int(i)};
        p += len + 1;
    }
    t.list.resize(n);
    for (quint32 i = 0; i < n; ++i) {
        if (p + 3 > b.size()) return t;
        auto const *u = reinterpret_cast<const unsigned char *>(b.constData() + p);
        quint32 const idx = quint32(u[0]) | (quint32(u[1]) << 8) | (quint32(u[2]) << 16);
        p += 3;
        if (idx >= n) return t;
        t.list[i] = Tuple{t.map[idx].str, t.map[idx].size, int(idx)};
    }
    quint32 const ex = rd32(b, p);
    for (quint32 k = 0; k < ex; ++k) {
        quint32 const i = rd32(b, p);
        if (i >= n || p >= b.size()) return t;
        t.list[i].size = static_cast<unsigned char>(b.at(p++));
    }
    quint32 const np = rd32(b, p);
    if (np != JSC::prefixSize) return t;
    t.prefix.resize(np);
    for (quint32 i = 0; i < np; ++i) {
        int const sz = int(rd32(b, p));
        int const idx = int(rd32(b, p));
        if (p >= b.size()) return t;
        const char *w = b.constData() + p;
        qsizetype const len = qstrnlen(w, b.size() - p);
        t.prefix[i] = Tuple{w, sz, idx};
        p += len + 1;
    }
    t.ok = p <= b.size();
    return t;
}
const JscTables &tables() {
    static const JscTables t = load();
    return t;
}
const Tuple kEmpty{"", 0, 0};
} // namespace

const Tuple *JSC::mapTable() { return tables().ok ? tables().map.data() : nullptr; }
const Tuple *JSC::listTable() { return tables().ok ? tables().list.data() : nullptr; }
const Tuple *JSC::prefixTable() { return tables().ok ? tables().prefix.data() : nullptr; }
bool JSC::tablesLoaded() { return tables().ok; }
