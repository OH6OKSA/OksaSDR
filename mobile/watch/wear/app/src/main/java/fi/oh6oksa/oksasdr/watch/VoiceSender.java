package fi.oh6oksa.oksasdr.watch;

import android.annotation.SuppressLint;
import android.media.AudioFormat;
import android.media.AudioRecord;
import android.media.MediaRecorder;
import android.os.SystemClock;
import android.util.Log;

import java.util.function.Consumer;

/** The watch's microphone while PTT is held, a block of 40 ms at a time. */
final class VoiceSender {
    private volatile boolean on;
    private Thread thread;

    /** TONE: a trial's made-up voice in place of the microphone (the test watch has none). */
    void start(boolean tone, Consumer<byte[]> out) {
        stop();
        on = true;
        thread = new Thread(() -> {
            if (tone) {
                tone(out);
            } else {
                record(out);
            }
        }, "voice");
        thread.setPriority(Thread.MAX_PRIORITY);
        thread.start();
    }

    /** Returns once the last block is on its way, so that "let go" comes after it. */
    void stop() {
        on = false;
        final Thread t = thread;
        thread = null;
        if (t != null) {
            try {
                t.join(120);
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
            }
        }
    }

    @SuppressLint("MissingPermission")   // WatchActivity has asked
    private void record(Consumer<byte[]> out) {
        final int room = Math.max(4 * Voice.BLOCK * 2, AudioRecord.getMinBufferSize(Voice.RATE, AudioFormat.CHANNEL_IN_MONO, AudioFormat.ENCODING_PCM_16BIT));
        final AudioRecord mic = new AudioRecord(MediaRecorder.AudioSource.VOICE_RECOGNITION, Voice.RATE, AudioFormat.CHANNEL_IN_MONO,
                AudioFormat.ENCODING_PCM_16BIT, room);
        try {
            mic.startRecording();
            final Voice voice = new Voice();
            final short[] in = new short[Voice.BLOCK];
            while (on) {
                final int got = mic.read(in, 0, in.length);
                if (got <= 0) {
                    Log.w("OksaWatch", "microphone: " + got);
                    return;
                }
                out.accept(voice.block(in, got));
            }
        } catch (IllegalStateException e) {
            Log.w("OksaWatch", "microphone: " + e.getMessage());
        } finally {
            mic.release();
        }
    }

    private void tone(Consumer<byte[]> out) {
        final Voice voice = new Voice();
        final short[] in = new short[Voice.BLOCK];
        long next = SystemClock.elapsedRealtime(), n = 0;
        while (on) {
            for (int i = 0; i < in.length; ++i, ++n) {
                final double t = n / (double) Voice.RATE;
                in[i] = (short) (9000 * Math.sin(2 * Math.PI * 700 * t) + 9000 * Math.sin(2 * Math.PI * 1900 * t));
            }
            out.accept(voice.block(in, in.length));
            next += 40;
            SystemClock.sleep(Math.max(1, next - SystemClock.elapsedRealtime()));
        }
    }
}
