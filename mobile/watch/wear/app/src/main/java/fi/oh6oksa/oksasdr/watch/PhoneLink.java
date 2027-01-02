package fi.oh6oksa.oksasdr.watch;

import android.Manifest;
import android.annotation.SuppressLint;
import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothManager;
import android.bluetooth.BluetoothSocket;
import android.content.Context;
import android.content.pm.PackageManager;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.util.Base64;
import android.util.Log;

import org.json.JSONException;
import org.json.JSONObject;

import java.io.BufferedReader;
import java.io.IOException;
import java.io.InputStreamReader;
import java.nio.charset.StandardCharsets;
import java.util.UUID;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.ConcurrentLinkedQueue;

/**
 * The watch's side of the link to OksaSDR on the phone: a Bluetooth serial
 * connection (RFCOMM) to the phone it is paired with, one JSON message on a
 * line. Not Google's Data Layer: that needs Google's own closed library in
 * the phone's app, which is GPL.
 *
 * The messages are listed in WatchTalk.h of the phone's app. The phone stops
 * sending when it has heard nothing for 5 s; "here" every 2 s is the least.
 */
final class PhoneLink {
    interface Listener {
        void onState(JSONObject state);
        void onLink(boolean there);     // the connection itself
        void onSound(long k, byte[] piece);     // on the link's own thread
        void onQuiet(boolean quiet);    // it is there, but nothing has come for a second and a half
    }

    private static final String TAG = "OksaWatch";
    /** The phone's app listens under this name; the same in WatchLink.java there. */
    private static final UUID SERVICE = UUID.fromString("7d1c5a52-5b0e-4b51-9a5f-6f6b73617364");
    private static final int HERE_MS = 2000, QUIET_MS = 1500, SILENT_MS = 6000, AGAIN_MS = 4000, MAX_LINE = 8192;
    // A stalled connection takes no more than this many messages in line: old
    // ones are of no use when it goes on.
    private static final int MOST_WAITING = 4, MOST_VOICE = 12;

    private final Context context;
    private final Listener listener;
    private final Handler handler = new Handler(Looper.getMainLooper());
    private final ExecutorService writer = Executors.newSingleThreadExecutor();
    /** An open connection, whatever carries it. */
    private record Line(java.io.Closeable end, java.io.InputStream in, java.io.OutputStream out) {}
    private volatile Line socket;
    private int testPort;               // trials: the test computer's port instead of Bluetooth
    private volatile boolean running;
    private volatile int round;          // a new start makes the older thread leave
    // Two lines to one writer: PTT and the knobs go ahead of the voice.
    private final ConcurrentLinkedQueue<byte[]> first = new ConcurrentLinkedQueue<>(), sound = new ConcurrentLinkedQueue<>();
    private volatile long heldOver = -1, heldSeen;      // the last "held", for the voice to take along
    private long heardAt;
    private boolean quiet;
    private Demo demo;

    PhoneLink(Context c, Listener l) {
        context = c.getApplicationContext();
        listener = l;
    }

    boolean phoneThere() {
        return demo != null && !demo.gone() || socket != null;
    }

    boolean allowed() {
        return demo != null || testPort > 0 || Build.VERSION.SDK_INT < 31
                || context.checkSelfPermission(Manifest.permission.BLUETOOTH_CONNECT) == PackageManager.PERMISSION_GRANTED;
    }

    void start() {
        if (running || !allowed()) {
            return;
        }
        running = true;
        heardAt = 0;
        quiet = false;
        if (demo == null) {
            final int mine = ++round;
            new Thread(() -> talk(mine), "phone link").start();
        }
        handler.post(here);
        handler.post(listen);
    }

    void stop() {
        running = false;
        ++round;
        handler.removeCallbacks(here);
        handler.removeCallbacks(listen);
        close();
    }

    private void close() {
        final Line s = socket;
        socket = null;
        if (s != null) {
            try {
                s.end().close();
            } catch (IOException e) {
                Log.i(TAG, "closing: " + e.getMessage());
            }
        }
    }

    void send(String key, Object value) {
        try {
            say(new JSONObject().put(key, value), Integer.MAX_VALUE);
        } catch (JSONException e) {
            Log.w(TAG, "not sent: " + e.getMessage());
        }
    }

    /** The watch's speaker can play; the newest piece that came. */
    void ear(long came) {
        try {
            say(new JSONObject().put("here", true).put("ear", came), MOST_WAITING);
        } catch (JSONException e) {
            Log.w(TAG, "not sent: " + e.getMessage());
        }
    }

    void ptt(boolean held, long over, long seen, long tap) {
        try {
            final JSONObject o = new JSONObject().put("ptt", held).put("over", over);
            if (held) {
                o.put("seen", seen);
            }
            if (tap > 0) {
                o.put("tap", tap);
            }
            heldSeen = seen;
            heldOver = held ? over : -1;
            // "Held" may be dropped, "let go" may not.
            say(o, held ? MOST_WAITING : Integer.MAX_VALUE);
        } catch (JSONException e) {
            Log.w(TAG, "not sent: " + e.getMessage());
        }
    }

    /** From the voice's own thread. */
    void voice(byte[] block, long over) {
        try {
            // The state answered last comes from the page's own thread: if that
            // stands still, the voice alone holds nothing for long.
            final JSONObject o = new JSONObject().put("voice", Base64.encodeToString(block, Base64.NO_WRAP)).put("over", over);
            final long seen = heldSeen;
            if (heldOver == over && seen > 0) {
                o.put("seen", seen);
            }
            say(o, MOST_VOICE, sound);
        } catch (JSONException e) {
            Log.w(TAG, "not sent: " + e.getMessage());
        }
    }

    private void say(JSONObject message, int mostWaiting) {
        say(message, mostWaiting, first);
    }

    private void say(JSONObject message, int mostWaiting, ConcurrentLinkedQueue<byte[]> queue) {
        final Demo d = demo;
        if (d != null) {
            d.takes(message);
            return;
        }
        final Line s = socket;
        if (s == null || queue.size() >= mostWaiting) {
            return;
        }
        queue.add((message + "\n").getBytes(StandardCharsets.UTF_8));
        writer.execute(() -> {          // one run for each line there is
            try {
                final byte[] ahead = first.poll(), line = ahead != null ? ahead : sound.poll();
                final Line to = socket;
                if (to != null && line != null) {
                    to.out().write(line);
                }
            } catch (IOException e) {
                close();
            }
        });
    }

    /** Each paired device in turn until one answers under our name; then reads it to the end. */
    @SuppressLint("MissingPermission")   // allowed() asked in start()
    private void talk(int mine) {
        final BluetoothManager manager = context.getSystemService(BluetoothManager.class);
        final BluetoothAdapter adapter = manager != null ? manager.getAdapter() : null;
        while (mine == round) {
            if (testPort > 0) {
                try (java.net.Socket t = new java.net.Socket("10.0.2.2", testPort)) {   // the emulator's own computer
                    carry(new Line(t, t.getInputStream(), t.getOutputStream()), mine);
                } catch (IOException e) {
                    Log.i(TAG, "test link: " + e.getMessage());
                }
            } else if (adapter != null && adapter.isEnabled()) {
                for (BluetoothDevice device : adapter.getBondedDevices()) {
                    if (mine != round) {
                        return;
                    }
                    try (BluetoothSocket b = device.createRfcommSocketToServiceRecord(SERVICE)) {
                        b.connect();
                        carry(new Line(b, b.getInputStream(), b.getOutputStream()), mine);
                    } catch (IOException e) {
                        Log.i(TAG, "no OksaSDR there: " + e.getMessage());
                    }
                }
            }
            try {
                Thread.sleep(AGAIN_MS);
            } catch (InterruptedException e) {
                return;
            }
        }
    }

    /** The connection is open: tells the page, reads to its end, tells again. */
    private void carry(Line s, int mine) throws IOException {
        first.clear();                  // meant for the connection before this
        sound.clear();
        socket = s;
        handler.post(() -> listener.onLink(true));
        try {
            read(s, mine);
        } finally {
            if (socket == s) {
                socket = null;
                handler.post(() -> listener.onLink(false));
            }
        }
    }

    /** Trials with the test watch: OksaSDR on the computer that runs it (OKSASDR_WATCH_TEST). */
    void test(int port) {
        testPort = port;
    }

    private void read(Line s, int mine) throws IOException {
        final BufferedReader in = new BufferedReader(new InputStreamReader(s.in(), StandardCharsets.UTF_8));
        final StringBuilder line = new StringBuilder();
        for (int c = in.read(); c >= 0 && mine == round; c = in.read()) {
            if (c != '\n') {
                if (line.length() >= MAX_LINE) {
                    throw new IOException("a line too long");
                }
                line.append((char) c);
                continue;
            }
            try {
                final JSONObject state = new JSONObject(line.toString());
                if (state.has("sound")) {       // straight to the speaker
                    listener.onSound(state.optLong("k"), Base64.decode(state.optString("sound"), Base64.NO_WRAP));
                    line.setLength(0);
                    continue;
                }
                handler.post(() -> {
                    if (mine != round) {
                        return;
                    }
                    heardAt = SystemClock.elapsedRealtime();
                    if (quiet) {
                        quiet = false;
                        listener.onQuiet(false);
                    }
                    listener.onState(state);
                });
            } catch (JSONException | IllegalArgumentException e) {
                Log.w(TAG, "not understood: " + e.getMessage());
            }
            line.setLength(0);
        }
    }

    private final Runnable here = new Runnable() {
        @Override
        public void run() {
            if (running) {
                send("here", true);
                handler.postDelayed(this, HERE_MS);
            }
        }
    };

    /** Whether the phone still talks. */
    private final Runnable listen = new Runnable() {
        @Override
        public void run() {
            if (!running) {
                return;
            }
            if (demo != null) {
                final JSONObject state = demo.state();
                if (state != null) {
                    heardAt = SystemClock.elapsedRealtime();
                    listener.onState(state);
                }
            }
            final long silent = heardAt > 0 ? SystemClock.elapsedRealtime() - heardAt : 0;
            if (silent > SILENT_MS) {
                heardAt = 0;
                quiet = false;
                close();        // a connection that says nothing: the next one is made anew
                listener.onLink(false);
            } else if (silent > QUIET_MS && !quiet) {
                quiet = true;
                listener.onQuiet(true);
            }
            handler.postDelayed(this, 250);
        }
    };

    /** A made-up radio, for pictures and trials without a phone. */
    void demo(String show) {
        demo = new Demo(show);
    }
}
