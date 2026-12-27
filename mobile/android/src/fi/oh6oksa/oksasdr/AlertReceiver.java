package fi.oh6oksa.oksasdr;

import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.util.Log;

/**
 * Roadmap 563, OksaSDR Alert: the spots its sender (mobile/alertd) pushes
 * through Google's push service while the app is closed. Google Play services
 * are asked and answer with plain Android broadcasts, as the Mastodon app and
 * UnifiedPush do it, so none of Google's own libraries is in the app. A phone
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

    // The app's own code is loaded and the two below are registered
    // (src/PushNotes.cpp).
    private static volatile boolean appUp = false;

    private static native void address(String token, String why);
    private static native void arrived(String title, String body, String link);

    public static void setAppUp(boolean up) {
        appUp = up;
    }

    /** The answer comes as a broadcast, or not at all without a network. */
    public static void askAddress(Context context) {
        try {
            context.getPackageManager().getPackageInfo(GOOGLE, 0);
        } catch (PackageManager.NameNotFoundException e) {
            tell("", "no Google Play services");
            return;
        }
        try {
            Intent ask = new Intent("com.google.iid.TOKEN_REQUEST");
            ask.setPackage(GOOGLE);
            // Tells Google Play services which app asks.
            ask.putExtra("app", PendingIntent.getBroadcast(context, 0,
                new Intent().setPackage(context.getPackageName()), PendingIntent.FLAG_IMMUTABLE));
            ask.putExtra("sender", PROJECT);
            ask.putExtra("subtype", PROJECT);
            ask.putExtra("scope", "*");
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
        // "|ID|1|:TOKEN": the question's number before the address.
        if (token.startsWith("|")) {
            token = token.substring(token.lastIndexOf('|') + 1);
            if (token.startsWith(":")) {
                token = token.substring(1);
            }
        }
        tell(token, "");
    }

    private static void pushed(Context context, Intent intent) {
        String title = intent.getStringExtra("title");
        String body = intent.getStringExtra("body");
        if (title == null || body == null) {
            return;   // not the sender's own form
        }
        String link = link(intent);
        if (appUp && OksaActivity.inFront() && !link.isEmpty()) {
            arrived(title, body, link);
        } else {
            Platform.postNotification(context, title, body, link);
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
