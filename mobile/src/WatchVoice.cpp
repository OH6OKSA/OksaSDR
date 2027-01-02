#include "WatchVoice.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>

namespace AetherSDR::mobile {

namespace {
constexpr int kSteps[89] = {7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107,
                            118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963,
                            1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894,
                            6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
constexpr int kMoves[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

struct Step {
    int value = 0, index = 0;
    void take(int code)
    {
        const int step = kSteps[index];
        int d = step >> 3;
        if (code & 4) { d += step; }
        if (code & 2) { d += step >> 1; }
        if (code & 1) { d += step >> 2; }
        value = std::clamp(code & 8 ? value - d : value + d, -32768, 32767);
        index = std::clamp(index + kMoves[code & 7], 0, 88);
    }
};
} // namespace

QByteArray watchVoiceEncode(const std::int16_t* samples, int count, int& value, int& index)
{
    Step s{value, index};
    QByteArray out;
    out.reserve(4 + count / 2);
    out.append(char(value & 255)).append(char(value >> 8 & 255)).append(char(index)).append('\0');
    int low = 0;
    for (int i = 0; i < count; ++i) {
        int step = kSteps[s.index], d = samples[i] - s.value, code = d < 0 ? 8 : 0;
        d = std::abs(d);
        for (int bit = 4; bit > 0; bit >>= 1, step >>= 1) {
            if (d >= step) {
                code |= bit;
                d -= step;
            }
        }
        s.take(code);
        if (i % 2 == 0) {
            low = code;
        } else {
            out.append(char(low | code << 4));
        }
    }
    value = s.value;
    index = s.index;
    return out;
}

QByteArray watchVoiceDecode(const QByteArray& block)
{
    if (block.size() < 5 || block.size() > 4096 || quint8(block.at(2)) > 88 || block.at(3) != 0) {
        return {};
    }
    Step s;
    s.value = std::int16_t(quint8(block.at(0)) | quint8(block.at(1)) << 8);
    s.index = quint8(block.at(2));
    QByteArray out((block.size() - 4) * 2 * qsizetype(sizeof(std::int16_t)), Qt::Uninitialized);
    auto* to = reinterpret_cast<std::int16_t*>(out.data());
    for (qsizetype i = 4; i < block.size(); ++i) {
        s.take(quint8(block.at(i)) & 15);
        *to++ = std::int16_t(s.value);
        s.take(quint8(block.at(i)) >> 4);
        *to++ = std::int16_t(s.value);
    }
    return out;
}

} // namespace AetherSDR::mobile
