package fi.oh6oksa.oksasdr.watch;

/**
 * The watch's microphone for the way to the phone: IMA ADPCM, 4 bits a sample
 * (16 kHz: 64 kbit/s). Each block stands alone: its first sample (int16, little
 * end first), the step's index, 0, then two samples a byte, the low half first.
 * The phone's side is WatchVoice.cpp.
 */
final class Voice {
    static final int RATE = 16000, BLOCK = 640;     // 40 ms
    private static final int[] STEPS = {7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107,
            118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963,
            1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894,
            6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
    private static final int[] MOVES = {-1, -1, -1, -1, 2, 4, 6, 8};
    private int value, index;

    byte[] block(short[] in, int count) {
        final byte[] out = new byte[4 + count / 2];
        out[0] = (byte) value;
        out[1] = (byte) (value >> 8);
        out[2] = (byte) index;
        for (int i = 0; i + 1 < count; i += 2) {
            final int low = code(in[i]);
            out[4 + i / 2] = (byte) (low | code(in[i + 1]) << 4);
        }
        return out;
    }

    private int code(int sample) {
        final int step = STEPS[index];
        int d = sample - value, c = d < 0 ? 8 : 0, delta = step >> 3;
        d = Math.abs(d);
        if (d >= step) {
            c |= 4;
            d -= step;
            delta += step;
        }
        if (d >= step >> 1) {
            c |= 2;
            d -= step >> 1;
            delta += step >> 1;
        }
        if (d >= step >> 2) {
            c |= 1;
            delta += step >> 2;
        }
        value = Math.max(-32768, Math.min(32767, (c & 8) != 0 ? value - delta : value + delta));
        index = Math.max(0, Math.min(88, index + MOVES[c & 7]));
        return c;
    }

    /** The other way round: a piece of the phone's sound. Nothing when it is not one. */
    static short[] samples(byte[] piece) {
        if (piece.length < 5 || piece[2] < 0 || piece[2] > 88) {
            return new short[0];
        }
        int value = (short) (piece[0] & 255 | piece[1] << 8), index = piece[2];
        final short[] out = new short[(piece.length - 4) * 2];
        for (int i = 0; i < out.length; ++i) {
            final int c = (i % 2 == 0 ? piece[4 + i / 2] : piece[4 + i / 2] >> 4) & 15, step = STEPS[index];
            final int delta = (step >> 3) + ((c & 4) != 0 ? step : 0) + ((c & 2) != 0 ? step >> 1 : 0) + ((c & 1) != 0 ? step >> 2 : 0);
            value = Math.max(-32768, Math.min(32767, (c & 8) != 0 ? value - delta : value + delta));
            index = Math.max(0, Math.min(88, index + MOVES[c & 7]));
            out[i] = (short) value;
        }
        return out;
    }
}
