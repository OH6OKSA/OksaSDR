package fi.oh6oksa.oksasdr.watch;

import android.annotation.SuppressLint;
import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Path;
import android.text.Layout;
import android.text.StaticLayout;
import android.text.TextPaint;
import android.view.MotionEvent;
import android.view.View;

/**
 * PTT: the whole lower third of the watch, to its edge. Hold to talk: it
 * transmits while a finger is on it. Tap on / off: a short tap, told when the
 * finger rises: a palm laid on the watch to darken it is not one. The tap that
 * ends an over is the page's (WatchActivity.dispatchTouchEvent).
 */
final class PttArea extends View {
    interface Hold {
        void down();
        void up();
        void tap();
    }

    private static final long TAP_MS = 1000;
    private static final int SOON = Color.rgb(255, 224, 138);

    private final TextPaint paint = new TextPaint(TextPaint.ANTI_ALIAS_FLAG);
    private final Path edge = new Path();
    private final Hold hold;
    private final boolean round;
    private String big = "", small = "";
    private int fill, ink;
    private boolean note, held, taps, dim, soon;

    PttArea(Context c, Hold h) {
        super(c);
        hold = h;
        round = getResources().getConfiguration().isScreenRound();
    }

    /** NOTE: a sentence in place of the big word. */
    void show(String bigWord, String smallWords, int color, int inkColor, boolean asNote) {
        if (bigWord.equals(big) && smallWords.equals(small) && color == fill && inkColor == ink && asNote == note) {
            return;
        }
        big = bigWord;
        small = smallWords;
        fill = color;
        ink = inkColor;
        note = asNote;
        setContentDescription(big + ". " + small);
        invalidate();
    }

    /** TAPS: Tap on / off is chosen on the phone. */
    void taps(boolean on) {
        if (on == taps) {
            return;
        }
        taps = on;
        setClickable(on);
        letGo();
    }

    /** The time limit is near: the small words say it, larger. */
    void soon(boolean on) {
        if (on != soon) {
            soon = on;
            invalidate();
        }
    }

    /** The screen is dimmed: lines in place of the colour. */
    void dim(boolean on) {
        if (on != dim) {
            dim = on;
            invalidate();
        }
    }

    // A screen reader's double tap; its double tap and hold holds PTT below.
    @Override
    public boolean performClick() {
        super.performClick();
        if (taps) {
            hold.tap();
        }
        return true;
    }

    @SuppressLint("ClickableViewAccessibility")   // held, not clicked
    @Override
    public boolean onTouchEvent(MotionEvent e) {
        if (taps) {
            if (e.getActionMasked() == MotionEvent.ACTION_DOWN) {
                getParent().requestDisallowInterceptTouchEvent(true);
            } else if (e.getActionMasked() == MotionEvent.ACTION_UP && e.getEventTime() - e.getDownTime() < TAP_MS
                    && e.getX() >= 0 && e.getX() < getWidth() && e.getY() >= 0 && e.getY() < getHeight()) {
                performClick();
            }
            return true;
        }
        switch (e.getActionMasked()) {
            case MotionEvent.ACTION_DOWN:
                // The finger may slide: that is not the watch's "back".
                getParent().requestDisallowInterceptTouchEvent(true);
                held = true;
                hold.down();
                return true;
            case MotionEvent.ACTION_UP:
            case MotionEvent.ACTION_CANCEL:
                letGo();
                return true;
            case MotionEvent.ACTION_POINTER_UP:
                if (e.getPointerId(e.getActionIndex()) == e.getPointerId(0)) {
                    letGo();
                }
                return true;
            default:
                return held;
        }
    }

    void letGo() {
        if (held) {
            held = false;
            hold.up();
        }
    }

    @Override
    protected void onDraw(Canvas canvas) {
        final float w = getWidth(), h = getHeight();
        edge.rewind();
        if (round) {
            edge.addCircle(w / 2, h - w / 2, w / 2, Path.Direction.CW);
            canvas.save();
            canvas.clipRect(0, 0, w, h);
        } else {
            edge.addRoundRect(0, 0, w, h, w * 0.08f, w * 0.08f, Path.Direction.CW);
            canvas.save();
        }
        paint.setColor(fill);
        if (dim) {
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeWidth(w * 0.012f);
        }
        canvas.drawPath(edge, paint);
        paint.setStyle(Paint.Style.FILL);
        if (dim && round) {
            canvas.drawRect(0, 0, w, w * 0.006f, paint);    // the circle's cut has no line of its own
        }
        canvas.restore();
        paint.setColor(dim ? fill : ink);
        if (note) {
            paint.setFakeBoldText(false);
            paint.setTextSize(w * 0.062f);
            final int wide = Math.round(w * 0.74f);
            final StaticLayout lines = StaticLayout.Builder.obtain(big, 0, big.length(), paint, wide)
                    .setAlignment(Layout.Alignment.ALIGN_CENTER).setMaxLines(3).build();
            canvas.save();
            canvas.translate((w - wide) / 2f, Math.max(h * 0.08f, h * 0.44f - lines.getHeight() / 2f));
            lines.draw(canvas);
            canvas.restore();
            return;
        }
        paint.setTextAlign(TextPaint.Align.CENTER);
        paint.setFakeBoldText(true);
        paint.setTextSize(w * 0.105f);
        canvas.drawText(big, w / 2, h * 0.43f, paint);
        paint.setFakeBoldText(soon);
        paint.setTextSize(w * (soon ? 0.07f : 0.058f));
        if (soon && !dim) {
            paint.setColor(SOON);
        }
        canvas.drawText(small, w / 2, h * 0.66f, paint);
        paint.setTextAlign(TextPaint.Align.LEFT);
    }
}
