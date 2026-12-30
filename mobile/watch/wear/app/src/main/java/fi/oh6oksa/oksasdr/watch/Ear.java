package fi.oh6oksa.oksasdr.watch;

import android.content.Context;
import android.media.AudioAttributes;
import android.media.AudioFocusRequest;
import android.media.AudioFormat;
import android.media.AudioManager;
import android.media.AudioTrack;
import android.util.Log;

import java.util.concurrent.ArrayBlockingQueue;
import java.util.concurrent.TimeUnit;

/**
 * The radio's sound from the watch's own speaker, when the phone's Setup says
 * Listen on: Watch. The phone keeps its own speaker silent as long as this
 * says that it plays (playing(), every 300 ms), so it says so only while the
 * system lets it: with the audio focus and a running track.
 */
final class Ear {
    private static final int RATE = 8000, PIECE = RATE / 10;

    private final AudioManager manager;
    private final ArrayBlockingQueue<byte[]> pieces = new ArrayBlockingQueue<>(4);     // more would only be late
    private final AudioFocusRequest focus;
    private volatile Thread thread;
    private volatile boolean mayPlay, silent;
    private volatile AudioTrack playing;
    private volatile long came = 1;

    Ear(Context c) {
        manager = c.getSystemService(AudioManager.class);
        focus = new AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN)
                .setAudioAttributes(attributes())
                .setOnAudioFocusChangeListener(how -> {
                    // A call or another app's sound: the phone speaks up meanwhile.
                    mayPlay = how == AudioManager.AUDIOFOCUS_GAIN || how == AudioManager.AUDIOFOCUS_LOSS_TRANSIENT_CAN_DUCK;
                    Log.i("OksaWatch", "the speaker: focus " + how);
                }).build();
    }

    private static AudioAttributes attributes() {
        return new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_MEDIA).setContentType(AudioAttributes.CONTENT_TYPE_SPEECH).build();
    }

    boolean on() {
        return thread != null;
    }

    /** The newest piece that came (1 = none yet), or 0 when nothing can be played now. */
    long playing() {
        return thread != null && mayPlay ? came : 0;
    }

    void start() {
        if (thread != null) {
            return;
        }
        mayPlay = manager.requestAudioFocus(focus) == AudioManager.AUDIOFOCUS_REQUEST_GRANTED;
        came = 1;
        pieces.clear();
        final Thread t = new Thread(this::play, "speaker");
        thread = t;
        t.setPriority(Thread.MAX_PRIORITY);
        t.start();
    }

    void stop() {
        final Thread t = thread;
        thread = null;
        if (t != null) {
            t.interrupt();
            manager.abandonAudioFocusRequest(focus);
        }
    }

    /** While transmitting: what is on its way is thrown away. */
    void silent(boolean now) {
        final boolean begins = now && !silent;
        silent = now;
        if (begins) {
            pieces.clear();
            final AudioTrack t = playing;
            if (t != null) {
                try {
                    t.pause();          // at once: the microphone would hear the last fifth of a second
                } catch (IllegalStateException e) {
                    Log.i("OksaWatch", "speaker: " + e.getMessage());
                }
            }
        }
    }

    /** From the link's own thread. */
    void take(long k, byte[] piece) {
        came = k;
        if (thread != null && mayPlay && !silent && !pieces.offer(piece)) {
            pieces.poll();
            pieces.offer(piece);
        }
    }

    private void play() {
        final int room = Math.max(4 * PIECE, AudioTrack.getMinBufferSize(RATE, AudioFormat.CHANNEL_OUT_MONO, AudioFormat.ENCODING_PCM_16BIT));
        AudioTrack track = null;
        try {
            track = new AudioTrack.Builder().setAudioAttributes(attributes())
                    .setAudioFormat(new AudioFormat.Builder().setSampleRate(RATE).setChannelMask(AudioFormat.CHANNEL_OUT_MONO)
                            .setEncoding(AudioFormat.ENCODING_PCM_16BIT).build())
                    .setBufferSizeInBytes(room).setTransferMode(AudioTrack.MODE_STREAM).build();
            playing = track;
            final short[] lead = new short[3 * PIECE / 2];      // this much late may a piece come
            boolean dry = true;
            while (thread == Thread.currentThread()) {
                final byte[] piece = pieces.poll(250, TimeUnit.MILLISECONDS);
                if (piece == null || silent) {      // nothing for so long: all that was there has been played
                    if (!dry && silent) {
                        track.pause();
                        track.flush();
                    }
                    dry = true;
                    continue;
                }
                if (dry) {
                    track.play();
                    track.write(lead, 0, lead.length);
                    dry = false;
                }
                final short[] sound = Voice.samples(piece);
                if (track.write(sound, 0, sound.length) < 0) {
                    break;
                }
            }
        } catch (InterruptedException e) {
            // stop()
        } catch (IllegalStateException | IllegalArgumentException | UnsupportedOperationException e) {
            Log.w("OksaWatch", "speaker: " + e.getMessage());
        } finally {
            playing = null;
            if (track != null) {
                track.release();
            }
            if (thread == Thread.currentThread()) {
                mayPlay = false;        // the phone takes the sound back
            }
        }
    }
}
