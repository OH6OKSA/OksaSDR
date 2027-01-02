package fi.oh6oksa.oksasdr;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.text.format.DateFormat;
import android.util.Log;
import android.widget.Toast;

import java.util.Date;

/**
 * Mute 2 h on an alert's notification (roadmap 563): every alert is silent for
 * two hours, without opening the app. Setup, Alert, End the mute ends it
 * sooner. Only the app's own notifications reach this (not exported).
 */
public class MuteReceiver extends BroadcastReceiver {
    private static final long MUTE_MS = 2 * 60 * 60 * 1000L;

    @Override
    public void onReceive(Context context, Intent intent) {
        try {
            long until = System.currentTimeMillis() + MUTE_MS;
            Platform.setAlertsMutedUntil(context, until);
            Platform.clearAlerts(context);
            AlertReceiver.tellMuted(until);
            Toast.makeText(context, "OksaSDR: alerts muted until "
                + DateFormat.getTimeFormat(context).format(new Date(until)), Toast.LENGTH_LONG).show();
        } catch (RuntimeException e) {
            Log.w("OksaSDR", "mute: " + e);
        }
    }
}
