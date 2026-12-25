package fi.oh6oksa.oksasdr;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.net.wifi.WifiManager;
import android.os.Build;
import android.os.IBinder;
import android.os.PowerManager;

// Keeps OksaSDR running while it is connected to a radio, also when it is
// not in front: Android otherwise freezes the app and the radio drops the
// connection after ~15 s. A foreground service with a notification, plus a
// partial wake lock and a low-latency Wi-Fi lock for steady receive audio.
public class RadioService extends Service {
    private static final String CHANNEL = "oksasdr_connection";
    private static final int NOTIFICATION_ID = 1;
    // The service while it runs in front, else null: a reconnect keeps it
    // (roadmap 537), as Android 12+ refuses startForegroundService() from the
    // background, where the link is usually lost.
    private static volatile RadioService running;
    private PowerManager.WakeLock wakeLock;
    private WifiManager.WifiLock wifiLock;

    // Returns "started" or why not, for the app's log.
    public static String start(Context context) {
        RadioService service = running;
        if (service != null) {
            service.show("Connected to the radio");
            return "kept through the reconnect";
        }
        try {
            context.startForegroundService(new Intent(context, RadioService.class));
            return "started";
        } catch (Exception e) {
            return "not started: " + e;
        }
    }

    // The link was lost and the app tries again: true when the service runs on.
    public static boolean retrying() {
        RadioService service = running;
        if (service == null) {
            return false;
        }
        service.show("Reconnecting to the radio…");
        return true;
    }

    public static void stop(Context context) {
        running = null;  // a start right after this one asks for a new service
        context.stopService(new Intent(context, RadioService.class));
    }

    private void show(String text) {
        try {
            ((NotificationManager) getSystemService(NOTIFICATION_SERVICE)).notify(NOTIFICATION_ID, notification(text));
        } catch (Exception e) {
            // Only the text: the service runs on.
        }
    }

    private Notification notification(String text) {
        Intent open = getPackageManager().getLaunchIntentForPackage(getPackageName());
        PendingIntent tap = PendingIntent.getActivity(this, 0, open,
                PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);
        return new Notification.Builder(this, CHANNEL)
                .setContentTitle("OksaSDR")
                .setContentText(text)
                .setSmallIcon(android.R.drawable.stat_sys_headset)
                .setContentIntent(tap)
                .setOngoing(true)
                .build();
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        NotificationManager nm = (NotificationManager) getSystemService(NOTIFICATION_SERVICE);
        nm.createNotificationChannel(new NotificationChannel(
                CHANNEL, "Radio connection", NotificationManager.IMPORTANCE_LOW));
        Notification notification = notification("Connected to the radio");
        if (Build.VERSION.SDK_INT >= 29) {
            startForeground(NOTIFICATION_ID, notification,
                    ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PLAYBACK);
        } else {
            startForeground(NOTIFICATION_ID, notification);
        }
        if (wakeLock == null) {
            PowerManager pm = (PowerManager) getSystemService(POWER_SERVICE);
            wakeLock = pm.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "OksaSDR:radio");
            wakeLock.acquire();
        }
        if (wifiLock == null) {
            WifiManager wm = (WifiManager) getApplicationContext().getSystemService(WIFI_SERVICE);
            wifiLock = wm.createWifiLock(WifiManager.WIFI_MODE_FULL_LOW_LATENCY, "OksaSDR:radio");
            wifiLock.acquire();
        }
        running = this;
        return START_NOT_STICKY;
    }

    @Override
    public void onDestroy() {
        if (running == this) {
            running = null;
        }
        if (wakeLock != null && wakeLock.isHeld()) {
            wakeLock.release();
        }
        if (wifiLock != null && wifiLock.isHeld()) {
            wifiLock.release();
        }
        wakeLock = null;
        wifiLock = null;
        super.onDestroy();
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }
}
