package fi.oh6oksa.oksasdr.watch;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.RectF;
import android.view.View;

/** The S meter round the watch's edge, down to the PTT area: S1 to S9 blue, over S9 red; on the air the whole of it red. */
final class MeterRing extends View {
    private static final float S9 = -73f, LOW = -127f, HIGH = -13f;
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final RectF box = new RectF();
    private float dbm = Float.NaN;
    private boolean tx;
    private float start = 162f, sweep = 216f;   // from the left over the top to the right

    MeterRing(Context c) {
        super(c);
        paint.setStyle(Paint.Style.STROKE);
        setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);   // the S value is a text of its own
    }

    /** LOWEST: how far down it comes, as a part of the height (the PTT area's upper edge, or lower without one). */
    void reach(float lowest) {
        final float below = (float) Math.toDegrees(Math.asin(Math.min(1, (lowest - 0.5f) / 0.472f)));
        start = 180f - below;
        sweep = 180f + 2 * below;
        invalidate();
    }

    void show(float value, boolean transmitting) {
        if (Float.compare(value, dbm) == 0 && transmitting == tx) {
            return;
        }
        dbm = value;
        tx = transmitting;
        invalidate();
    }

    /** S1..S9 take 60 % of the arc, as on a radio's meter. */
    private static float place(float v) {
        final float c = Math.max(LOW, Math.min(HIGH, v));
        return c <= S9 ? 0.6f * (c - LOW) / (S9 - LOW) : 0.6f + 0.4f * (c - S9) / (HIGH - S9);
    }

    @Override
    protected void onDraw(Canvas canvas) {
        final float w = Math.min(getWidth(), getHeight()), stroke = w * 0.028f;
        final float inset = stroke;
        box.set((getWidth() - w) / 2 + inset, (getHeight() - w) / 2 + inset, (getWidth() + w) / 2 - inset, (getHeight() + w) / 2 - inset);
        paint.setStrokeWidth(stroke);
        paint.setColor(tx ? WatchActivity.RED : Color.rgb(35, 45, 57));
        canvas.drawArc(box, start, sweep, false, paint);
        if (Float.isNaN(dbm) || tx) {
            return;
        }
        final float at = place(dbm);
        paint.setColor(Color.rgb(63, 182, 255));
        canvas.drawArc(box, start, sweep * Math.min(at, 0.6f), false, paint);
        if (at > 0.6f) {
            paint.setColor(Color.rgb(224, 72, 72));
            canvas.drawArc(box, start + sweep * 0.6f, sweep * (at - 0.6f), false, paint);
        }
        // S9
        paint.setColor(Color.WHITE);
        canvas.drawArc(box, start + sweep * 0.6f - 0.6f, 1.2f, false, paint);
    }
}
