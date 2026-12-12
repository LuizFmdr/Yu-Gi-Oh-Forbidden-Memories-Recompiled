package dev.tcg2005.board;

import android.graphics.Canvas;
import android.graphics.ColorFilter;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.PixelFormat;
import android.graphics.drawable.Drawable;

/** An engraved compass behind the lanes and on the result screen. */
final class Orbit extends Drawable {
    private final Paint pen = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final int accent;
    private final Path point = new Path();

    Orbit(int accent) {
        this.accent = accent;
        point.moveTo(0, -52);
        point.lineTo(10, -10);
        point.lineTo(0, 0);
        point.lineTo(-10, -10);
        point.close();
        pen.setColor(0x504e8296);
    }

    @Override public void draw(Canvas c) {
        float scale = Math.min(getBounds().width(), getBounds().height()) / 200f;
        c.save();
        c.translate(getBounds().exactCenterX(), getBounds().exactCenterY());
        c.scale(scale, scale);
        pen.setStyle(Paint.Style.STROKE);
        pen.setStrokeWidth(.75f);
        c.drawCircle(0, 0, 88, pen);
        c.drawCircle(0, 0, 82, pen);
        c.drawCircle(0, 0, 52, pen);
        for (int i = 0; i < 48; i++) {
            c.drawLine(0, 82, 0, i % 4 == 0 ? 74 : 79, pen);
            c.rotate(7.5f);
        }
        c.rotate(45);
        c.drawRect(-42, -42, 42, 42, pen);
        if (accent != 0) {
            pen.setStyle(Paint.Style.FILL);
            pen.setColor(accent);
            c.rotate(45);
            for (int i = 0; i < 4; i++) {
                c.drawPath(point, pen);
                c.rotate(90);
            }
            pen.setColor(TableStyle.INK);
            c.rotate(45);
            c.drawRect(-9, -9, 9, 9, pen);
            pen.setColor(TableStyle.PAPER);
            c.drawRect(-4, -4, 4, 4, pen);
            pen.setColor(0x504e8296);
        }
        c.restore();
    }

    @Override public int getOpacity() { return PixelFormat.TRANSLUCENT; }
    @Override public void setAlpha(int alpha) { pen.setAlpha(alpha); }
    @Override public void setColorFilter(ColorFilter filter) { pen.setColorFilter(filter); }
}
