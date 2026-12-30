// The watch's microphone for the way to the iPhone: IMA ADPCM, 4 bits a sample
// (16 kHz: 64 kbit/s). Each block stands alone: its first sample (int16, little
// end first), the step's index, 0, then two samples a byte, the low half first.
// The same as Voice.java; the iPhone's side is WatchVoice.cpp.
import Foundation

struct Voice {
    static let rate = 16_000.0
    private static let steps = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107,
                                118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963,
                                1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894,
                                6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767]
    private static let moves = [-1, -1, -1, -1, 2, 4, 6, 8]
    private var value = 0, index = 0

    mutating func block(_ samples: ArraySlice<Int16>) -> Data {
        let start = UInt16(bitPattern: Int16(value))
        var out = Data([UInt8(start & 255), UInt8(start >> 8), UInt8(index), 0])
        var i = samples.startIndex
        while i + 1 < samples.endIndex {
            let low = code(Int(samples[i]))
            out.append(UInt8(low | code(Int(samples[i + 1])) << 4))
            i += 2
        }
        return out
    }

    private mutating func code(_ sample: Int) -> Int {
        let step = Voice.steps[index]
        var d = abs(sample - value), c = sample < value ? 8 : 0, delta = step >> 3
        if d >= step { c |= 4; d -= step; delta += step }
        if d >= step >> 1 { c |= 2; d -= step >> 1; delta += step >> 1 }
        if d >= step >> 2 { c |= 1; delta += step >> 2 }
        value = max(-32768, min(32767, c & 8 != 0 ? value - delta : value + delta))
        index = max(0, min(88, index + Voice.moves[c & 7]))
        return c
    }

    /// The other way round: a piece of the iPhone's sound. Nothing when it is not one.
    static func samples(_ piece: Data) -> [Float] {
        let b = [UInt8](piece)
        guard b.count > 4, b[2] <= 88 else { return [] }
        var value = Int(Int16(bitPattern: UInt16(b[0]) | UInt16(b[1]) << 8)), index = Int(b[2])
        var out: [Float] = []
        out.reserveCapacity((b.count - 4) * 2)
        for byte in b[4...] {
            for c in [Int(byte & 15), Int(byte >> 4)] {
                let step = steps[index]
                var delta = step >> 3
                if c & 4 != 0 { delta += step }
                if c & 2 != 0 { delta += step >> 1 }
                if c & 1 != 0 { delta += step >> 2 }
                value = max(-32768, min(32767, c & 8 != 0 ? value - delta : value + delta))
                index = max(0, min(88, index + moves[c & 7]))
                out.append(Float(value) / 32768)
            }
        }
        return out
    }
}
