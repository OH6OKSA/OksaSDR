package fi.oh6oksa.oksasdr.watch;

import android.os.SystemClock;
import android.util.Log;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

/** A made-up radio for pictures and trials without a phone: it answers as the phone does, and transmits nothing. */
final class Demo {
    private final JSONObject now = new JSONObject();
    private final String show;          // "" or what a picture needs: receive, pttoff, lost, lostair, phoneair, why, still, split;
                                        // with Tap on / off tap, tapwarn, taplimit, tapstill
    private long over = 100, n = 1000, keyedAt, quietFrom;

    Demo(String what) {
        show = what == null ? "" : what;
        try {
            now.put("connected", true).put("radio", "Home").put("hz", 14250000L).put("mode", "USB").put("band", "20m")
                    .put("s", "S7").put("dbm", -85).put("mute", false).put("tx", false)
                    .put("bands", new JSONArray(new String[]{"160m", "80m", "60m", "40m", "30m", "20m", "17m", "15m", "12m", "10m", "6m"}))
                    .put("modes", new JSONArray(new String[]{"USB", "LSB", "CW", "AM", "SAM", "FM", "DIGU", "DIGL", "RTTY"}));
            if (!"pttoff".equals(show)) {
                now.put("over", over).put("mine", false).put("mic", "phone");
            }
            if ("split".equals(show)) {
                now.put("txhz", 14255000L);
            }
            if (show.startsWith("tap")) {
                now.put("tap", true);
            }
            if ("phoneair".equals(show)) {
                now.put("tx", true).put("w", 48).put("swr", 1.2);
            }
        } catch (JSONException e) {
            Log.w("OksaWatch", "demo: " + e.getMessage());
        }
    }

    synchronized void takes(JSONObject m) {
        try {
            if (m.has("ptt")) {
                if (m.getLong("over") != over || "tapstill".equals(show) && m.getBoolean("ptt")) {
                    return;         // tapstill: the tap is lost on its way
                }
                if (m.getBoolean("ptt")) {
                    if ("why".equals(show)) {
                        now.put("why", "This radio is receive-only.").put("over", ++over);
                    } else if (keyedAt == 0) {
                        keyedAt = SystemClock.elapsedRealtime();
                        now.put("mine", true);
                    }
                } else {
                    keyedAt = 0;
                    now.put("mine", false).put("tx", false).put("over", ++over);
                }
                return;
            }
            for (String key : new String[]{"hz", "band", "mode", "mute"}) {
                if (m.has(key)) {
                    now.put(key, m.get(key));
                }
            }
        } catch (JSONException e) {
            Log.w("OksaWatch", "demo: " + e.getMessage());
        }
    }

    boolean gone() {
        return show.startsWith("lost");
    }

    synchronized JSONObject state() {
        final long t = SystemClock.elapsedRealtime();
        try {
            final double dbm = -85 + 9 * Math.sin(t / 900.0);
            now.put("n", ++n).put("dbm", dbm).put("s", "S" + Math.max(0, Math.min(9, Math.round((dbm + 127) / 6))));
            if (keyedAt > 0 && "tapwarn".equals(show)) {
                now.put("left", 28 - (t - keyedAt) / 1000);
            }
            if (keyedAt > 0 && "taplimit".equals(show) && t - keyedAt > 4000) {
                keyedAt = 0;
                now.put("mine", false).put("tx", false).put("over", ++over).put("why", "The transmission ended after 3 minutes.");
            }
            if (keyedAt > 0 && t - keyedAt > (show.endsWith("still") ? 1000000 : 250)) {
                now.put("tx", true).put("w", 30 + 25 * Math.abs(Math.sin(t / 300.0))).put("swr", 1.2);
                if ("lostair".equals(show) && t - keyedAt > 2500) {
                    return null;
                }
            }
            if ("lost".equals(show)) {
                quietFrom = quietFrom == 0 ? t : quietFrom;
                if (t - quietFrom > 1000) {
                    return null;
                }
            }
            return new JSONObject(now.toString());
        } catch (JSONException e) {
            return null;
        }
    }
}
