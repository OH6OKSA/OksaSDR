package fi.oh6oksa.oksasdr;

import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.ServiceConnection;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Bundle;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.os.Message;
import android.os.Messenger;
import android.os.RemoteException;
import android.util.Log;

/**
 * Roadmap 563, OksaSDR Alert: the spots its sender (mobile/alertd) pushes
 * through Google's push service while the app is closed. The push address is
 * asked from Google Play services as Google's own library asks for it: a
 * message to their registration service, the answer a message back. The older
 * way, a broadcast each way, is only the second try: on real phones it got no
 * answer at all (build 276, Ian Gilchrist VK1HF and the author), though it did
 * on a test phone. None of Google's own libraries is in the app. A phone
 * without Google Play services has no such pushes: there the app watches the
 * spots itself while it runs.
 *
 * Only Google Play services may send to this receiver: the manifest asks for
 * their permission (com.google.android.c2dm.permission.SEND).
 */
public class AlertReceiver extends BroadcastReceiver {
    private static final String TAG = "OksaSDR";
    private static final String GOOGLE = "com.google.android.gms";
    // The number of the Firebase project whose sender may call this app. It
    // is no secret: a push also needs the project's private key.
    private static final String PROJECT = "53400174353";
    private static final String ANSWER = "com.google.android.c2dm.intent.REGISTRATION";
    private static final String PUSH = "com.google.android.c2dm.intent.RECEIVE";

    // The app's own code is loaded and the three below are registered
    // (src/PushNotes.cpp).
    private static volatile boolean appUp = false;

    private static native void address(String token, String why);
    private static native void arrived(String title, String body, String link);
    private static native void muted(long until);

    // An alert's Mute 2 h (MuteReceiver), to the app when it runs: it tells
    // the sender and says it in Setup. Else the app finds it at its start.
    static void tellMuted(long until) {
        if (appUp) {
            muted(until);
        }
    }

    public static void setAppUp(boolean up) {
        appUp = up;
    }

    // How long the registration service has before the broadcast is tried.
    private static final long SERVICE_MS = 12000;

    /** The answer comes to address(), or not at all without a network. */
    public static void askAddress(Context context) {
        final Context app = context.getApplicationContext();
        try {
            app.getPackageManager().getPackageInfo(GOOGLE, 0);
        } catch (PackageManager.NameNotFoundException e) {
            tell("", "no Google Play services");
            return;
        }
        new Handler(Looper.getMainLooper()).post(() -> new ServiceAsk(app).start());
    }

    // What is asked: an address for this app at the project's sender.
    private static Bundle wish() {
        Bundle b = new Bundle();
        b.putString("sender", PROJECT);
        b.putString("subtype", PROJECT);
        b.putString("scope", "*");
        return b;
    }

    /** One question to the registration service of Google Play services. */
    private static final class ServiceAsk extends Handler implements ServiceConnection {
        private static final int REGISTER = 1;
        private static int asked = 0;
        private final Context app;
        private final int number = ++asked;
        private boolean bound = false;
        private boolean over = false;

        ServiceAsk(Context context) {
            super(Looper.getMainLooper());
            app = context;
        }

        void start() {
            try {
                bound = app.bindService(new Intent("com.google.android.c2dm.intent.REGISTER").setPackage(GOOGLE), this,
                    Context.BIND_AUTO_CREATE);
            } catch (RuntimeException e) {
                Log.w(TAG, "alert push: " + e);
            }
            if (bound) {
                postDelayed(() -> end("no answer from the service"), SERVICE_MS);
            } else {
                end("no registration service");
            }
        }

        @Override
        public void onServiceConnected(ComponentName name, IBinder service) {
            if (over) {
                return;
            }
            Message m = Message.obtain(null, REGISTER, number, 0);
            m.replyTo = new Messenger(this);
            Bundle b = new Bundle();
            b.putBoolean("oneWay", false);
            b.putString("pkg", app.getPackageName());
            b.putBundle("data", wish());
            m.setData(b);
            try {
                new Messenger(service).send(m);
            } catch (RemoteException e) {
                end(e.toString());
            }
        }

        @Override
        public void onServiceDisconnected(ComponentName name) {
            end("the service went away");
        }

        @Override
        public void onNullBinding(ComponentName name) {
            end("the service is not for this app");
        }

        @Override
        public void handleMessage(Message m) {
            if (over || m.arg1 != number) {
                return;
            }
            Bundle data = m.getData().getBundle("data");
            String token = data != null ? data.getString("registration_id") : null;
            String error = data != null ? data.getString("error") : null;
            if (token != null && !token.isEmpty()) {
                close();
                tell(plain(token), "");
            } else if (error != null) {
                close();
                tell("", error);
            } else {
                end("an answer without an address");
            }
        }

        private void close() {
            over = true;
            removeCallbacksAndMessages(null);
            if (bound) {
                bound = false;
                app.unbindService(this);
            }
        }

        // No use of the service: the older way once.
        private void end(String why) {
            if (over) {
                return;
            }
            close();
            Log.i(TAG, "alert push: " + why + ", asked by a broadcast");
            tell("", why);
            broadcastAsk(app);
        }
    }

    private static void broadcastAsk(Context context) {
        try {
            Intent ask = new Intent("com.google.iid.TOKEN_REQUEST");
            ask.setPackage(GOOGLE);
            // Tells Google Play services which app asks.
            ask.putExtra("app", PendingIntent.getBroadcast(context, 0,
                new Intent().setPackage(context.getPackageName()), PendingIntent.FLAG_IMMUTABLE));
            ask.putExtras(wish());
            ask.putExtra("kid", "|ID|1|");
            context.sendBroadcast(ask);
        } catch (RuntimeException e) {
            tell("", e.toString());
        }
    }

    private static void tell(String token, String why) {
        if (appUp) {
            address(token, why);
        }
    }

    @Override
    public void onReceive(Context context, Intent intent) {
        try {
            if (ANSWER.equals(intent.getAction())) {
                answered(intent);
            } else if (PUSH.equals(intent.getAction())) {
                pushed(context, intent);
            }
        } catch (RuntimeException e) {
            Log.w(TAG, "alert push: " + e);
        }
    }

    private static void answered(Intent intent) {
        String token = intent.getStringExtra("registration_id");
        if (token == null || token.isEmpty()) {
            String error = intent.getStringExtra("error");
            tell("", error != null ? error : "no answer in it");
            return;
        }
        tell(plain(token), "");
    }

    // "|ID|1|:TOKEN": the question's number before the address.
    private static String plain(String token) {
        if (!token.startsWith("|")) {
            return token;
        }
        String t = token.substring(token.lastIndexOf('|') + 1);
        return t.startsWith(":") ? t.substring(1) : t;
    }

    private static void pushed(Context context, Intent intent) {
        String title = intent.getStringExtra("title");
        String body = intent.getStringExtra("body");
        if (title == null || body == null) {
            return;   // not the sender's own form
        }
        // Muted from a notification while the app was closed: the sender does
        // not know it yet.
        if (System.currentTimeMillis() < Platform.alertsMutedUntil(context)) {
            return;
        }
        String link = link(intent);
        if (appUp && OksaActivity.inFront() && !link.isEmpty()) {
            arrived(title, body, link);
        } else {
            Platform.postNotification(context, title, body, link, false);
        }
    }

    private static String link(Intent intent) {
        String mhz = intent.getStringExtra("mhz");
        String call = intent.getStringExtra("call");
        if (mhz == null || call == null || call.isEmpty()) {
            return "";
        }
        String mode = intent.getStringExtra("mode");
        return new Uri.Builder().scheme("oksasdr").authority("tune")
            .appendQueryParameter("freq", mhz)
            .appendQueryParameter("mode", mode != null ? mode : "")
            .appendQueryParameter("call", call)
            .build().toString();
    }
}
