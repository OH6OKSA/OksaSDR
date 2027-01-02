package fi.oh6oksa.oksasdr.watch;

import android.content.res.ColorStateList;
import android.graphics.drawable.Drawable;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.RippleDrawable;

/** The app's button: a rounded box that answers to a press. */
final class Shapes {
    private Shapes() {}

    static Drawable button(int color, float radius) {
        GradientDrawable box = new GradientDrawable();
        box.setColor(color);
        box.setCornerRadius(radius);
        return new RippleDrawable(ColorStateList.valueOf(0x40ffffff), box, null);
    }
}
