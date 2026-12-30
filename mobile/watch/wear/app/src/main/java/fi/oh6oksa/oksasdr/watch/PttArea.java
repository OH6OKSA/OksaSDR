package fi.oh6oksa.oksasdr.watch;

import android.annotation.SuppressLint;
import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Path;
import android.text.Layout;
import android.text.StaticLayout;
import android.text.TextPaint;
import android.view.MotionEvent;
import android.view.View;

/** PTT: the whole lower third of the watch, to its edge. It transmits only while a finger is on it. */
final class PttArea extends View {
    interface Hold {
        void down();
        void up();
    }

    private final TextPaint paint = new TextPaint(TextPaint.ANTI_ALIAS_FLAG);
    private final Path edge = new Path();
    private final Hold hold;
    private final boolean round;
    private String big = "", small = "";
    private int fill, ink;
    private boolean note, held;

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

    @SuppressLint("ClickableViewAccessibility")   // a hold, not a click: a screen reader's double tap and hold holds it
    @Override
    public boolean onTouchEvent(MotionEvent e) {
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
        canvas.drawPath(edge, paint);
        canvas.restore();
        paint.setColor(ink);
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
        paint.setFakeBoldText(false);
        paint.setTextSize(w * 0.058f);
        canvas.drawText(small, w / 2, h * 0.66f, paint);
        paint.setTextAlign(TextPaint.Align.LEFT);
    }
}
