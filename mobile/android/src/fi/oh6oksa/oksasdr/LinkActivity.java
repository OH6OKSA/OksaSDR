package fi.oh6oksa.oksasdr;

import android.app.Activity;
import android.content.Intent;
import android.net.Uri;
import android.os.Bundle;
import android.util.Log;

/**
 * Roadmap 559: a link oksasdr://tune?freq=14.044&mode=CW opened in another
 * app. The app has one Qt activity and must never get a second one: this
 * small one, which shows nothing, takes the link and gives it to the running
 * OksaActivity (or starts it). Qt hands it on to LinkOpener.
 *
 * Android starts an app from its recent apps with the intent it was first
 * opened with: the time added here lets MobileEngine::readLink leave an old
 * link alone.
 */
public class LinkActivity extends Activity {
    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        try {
            Intent from = getIntent();
            Uri link = from != null ? from.getData() : null;
            if (link != null && link.isHierarchical() && "oksasdr".equalsIgnoreCase(link.getScheme())) {
                Intent open = new Intent(Intent.ACTION_VIEW,
                    link.buildUpon().appendQueryParameter("at", Long.toString(System.currentTimeMillis())).build(),
                    this, OksaActivity.class);
                open.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TOP
                    | Intent.FLAG_ACTIVITY_SINGLE_TOP);
                startActivity(open);
            }
        } catch (RuntimeException e) {
            Log.w("OksaSDR", "link: " + e);
        }
        finish();
    }
}
