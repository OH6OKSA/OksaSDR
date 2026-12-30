package fi.oh6oksa.oksasdr;

import android.annotation.SuppressLint;
import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothManager;
import android.bluetooth.BluetoothServerSocket;
import android.bluetooth.BluetoothSocket;
import android.content.Context;
import android.content.pm.PackageManager;
import android.os.Build;
import android.util.Log;

import java.io.BufferedReader;
import java.io.IOException;
import java.io.InputStreamReader;
import java.nio.charset.StandardCharsets;
import java.util.UUID;
import java.util.concurrent.ConcurrentLinkedQueue;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.atomic.AtomicInteger;

/**
 * The phone's side of the Wear OS watch's link (roadmap 531): waits on the
 * phone's Bluetooth for OksaSDR on the paired watch, one JSON message on a
 * line (the messages: keep/watch/wear PhoneLink.java). Runs only while Setup's
 * Watch is on. Only a paired device can open the connection.
 */
final class WatchLink {
    private static final String TAG = "OksaSDR";
    private static final UUID SERVICE = UUID.fromString("7d1c5a52-5b0e-4b51-9a5f-6f6b73617364");
    private static final int MAX_LINE = 1024;

    private static volatile int round;
    private static volatile BluetoothServerSocket server;
    private static volatile BluetoothSocket watch;
    private static final ExecutorService WRITER = Executors.newSingleThreadExecutor();
    private static final AtomicInteger WAITING = new AtomicInteger();
    private static final ConcurrentLinkedQueue<byte[]> FIRST = new ConcurrentLinkedQueue<>(), SOUND = new ConcurrentLinkedQueue<>();

    private WatchLink() {}

    private static native void watchSaid(String line);   // MobileEngineWatch.cpp
    private static native void watchThere(boolean there);

    /** 0 = listening, 1 = Bluetooth is off or missing, 2 = the permission is missing. */
    static int start(Context c) {
        stop();
        if (Build.VERSION.SDK_INT >= 31
                && c.checkSelfPermission(android.Manifest.permission.BLUETOOTH_CONNECT) != PackageManager.PERMISSION_GRANTED) {
            return 2;
        }
        final BluetoothManager m = c.getSystemService(BluetoothManager.class);
        final BluetoothAdapter a = m != null ? m.getAdapter() : null;
        if (a == null || !a.isEnabled()) {
            return 1;
        }
        final int mine = ++round;
        new Thread(() -> listen(a, mine), "watch link").start();
        return 0;
    }

    static void stop() {
        ++round;
        close(server);
        close(watch);
        server = null;
        watch = null;
    }

    // A state is worth sending only fresh: while the link stands still, those
    // after the second one waiting are dropped, and the next one tells all.
    // (The watch echoes the number of the newest state it has seen, WatchPtt.h:
    // a queue of old ones would end a transmission that is being heard.) The
    // lists go only now and then, so they always wait their turn.
    static void send(String line) {
        final BluetoothSocket s = watch;
        final boolean sound = line.startsWith("{\"k\":");      // the receive sound: after everything else
        if (s == null || (sound ? SOUND.size() > 3 : WAITING.get() > 2 && !line.contains("\"bands\""))) {
            return;
        }
        (sound ? SOUND : FIRST).add((line + "\n").getBytes(StandardCharsets.UTF_8));
        if (!sound) {
            WAITING.incrementAndGet();
        }
        WRITER.execute(() -> {
            try {
                byte[] b = FIRST.poll();
                b = b != null ? b : SOUND.poll();
                final BluetoothSocket to = watch;
                if (b != null && to != null) {
                    to.getOutputStream().write(b);
                }
            } catch (IOException e) {
                close(s);
            } finally {
                if (!sound) {
                    WAITING.decrementAndGet();
                }
            }
        });
    }

    private static void close(java.io.Closeable c) {
        if (c != null) {
            try {
                c.close();
            } catch (IOException e) {
                Log.i(TAG, "watch link closing: " + e.getMessage());
            }
        }
    }

    @SuppressLint("MissingPermission")   // start() asked
    private static void listen(BluetoothAdapter a, int mine) {
        while (mine == round) {
            try (BluetoothServerSocket s = a.listenUsingRfcommWithServiceRecord("OksaSDR watch", SERVICE)) {
                server = s;
                final BluetoothSocket w = s.accept();
                FIRST.clear();          // meant for the connection before this
                SOUND.clear();
                watch = w;
                watchThere(true);
                read(w, mine);
            } catch (IOException e) {
                Log.i(TAG, "watch link: " + e.getMessage());
            }
            if (watch != null) {
                close(watch);
                watch = null;
                watchThere(false);
            }
            if (mine != round) {
                return;
            }
            try {
                Thread.sleep(1000);
            } catch (InterruptedException e) {
                return;
            }
            if (!a.isEnabled()) {
                return;   // Setup's row says so; turned on again there or at the next start
            }
        }
    }

    private static void read(BluetoothSocket w, int mine) throws IOException {
        final BufferedReader in = new BufferedReader(new InputStreamReader(w.getInputStream(), StandardCharsets.UTF_8));
        final StringBuilder line = new StringBuilder();
        for (int c = in.read(); c >= 0 && mine == round; c = in.read()) {
            if (c == '\n') {
                watchSaid(line.toString());
                line.setLength(0);
            } else if (line.length() < MAX_LINE) {
                line.append((char) c);
            } else {
                throw new IOException("a line too long");
            }
        }
    }
}
