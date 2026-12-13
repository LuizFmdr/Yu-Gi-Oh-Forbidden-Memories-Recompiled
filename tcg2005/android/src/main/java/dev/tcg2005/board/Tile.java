package dev.tcg2005.board;

import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.Shader;
import android.graphics.Typeface;
import android.text.TextPaint;
import android.text.TextUtils;
import android.view.View;

import static dev.tcg2005.board.Board.*;
import static dev.tcg2005.board.TableStyle.*;

/** The field, hand and inspector use the same original abstract emblems. */
final class Tile extends View {
    private final TableStyle ui;
    private final Zone zone;
    private final Card card;
    private final boolean offered;
    private final TextPaint ink = new TextPaint(Paint.ANTI_ALIAS_FLAG);
    private final Path path = new Path();
    private final int tint;
    private LinearGradient wash;

    Tile(TableStyle ui, Zone zone, Card card, boolean offered) {
        super(ui.context);
        this.ui = ui;
        this.zone = zone;
        this.card = card;
        this.offered = offered;
        setTag(zone);
        String label = zone.label();
        if (card != null) label += ", " + card.name() + " " + card.type() + " "
                + card.stats() + " " + card.position();
        setContentDescription(label.trim() + (offered ? ", action available" : ""));
        tint = card == null ? (zone.side() == Side.YOU ? MINT : AMBER)
                : card.faceDown() ? 0xffb9a9ee : switch (card.mark()) {
                    case WING -> 0xff71ebcd;
                    case WAVE -> 0xffc39eff;
                    case SUN -> 0xff7ec9ff;
                    case FLAME -> 0xffff987d;
                    case PEAK -> 0xffaab8f8;
                    case BOLT -> 0xffffd47b;
                    default -> 0xff97e4ed;
                };
        ink.setTypeface(Typeface.create("sans-serif-medium", Typeface.NORMAL));
        ink.setTextAlign(Paint.Align.CENTER);
        ink.setStrokeJoin(Paint.Join.ROUND);
    }

    @Override protected void onSizeChanged(int w, int h, int oldW, int oldH) {
        wash = new LinearGradient(0, 0, w * .4f, h,
                new int[]{(tint & 0xffffff) | 0x65000000, 0xff122337, 0xff0c1d2e},
                null, Shader.TileMode.CLAMP);
    }

    @Override protected void onDraw(Canvas c) {
        float w = getWidth(), h = getHeight(), d = ui.density;
        float x = w / 2, y = h / 2, r = 8 * d;
        float gap = Math.min(w, h) * .05f;
        int rim = isSelected() || isFocused() ? PAPER : offered ? MINT
                : card != null ? (tint & 0xffffff) | 0x99000000
                : zone.side() == Side.YOU ? 0xff2a4a52 : 0xff484149;
        ink.setStyle(Paint.Style.FILL);
        ink.setColor(card != null ? PAPER : offered ? 0xff16443f
                : zone.side() == Side.YOU ? 0xa0112935 : 0xab222431);
        if (card != null) ink.setShader(wash);
        c.drawRoundRect(gap, gap, w - gap, h - gap, r, r, ink);
        ink.setShader(null);
        ink.setStyle(Paint.Style.STROKE);
        ink.setStrokeWidth(isSelected() || isFocused() ? d * 2.5f : offered ? d * 1.6f : d);
        ink.setColor(rim);
        c.drawRoundRect(gap, gap, w - gap, h - gap, r, r, ink);
        ink.setStyle(Paint.Style.FILL);
        if (isPressed() || isSelected()) {
            ink.setColor(0x30ffffff);
            c.drawRoundRect(gap, gap, w - gap, h - gap, r, r, ink);
        }
        if (card == null) {
            String key = zone.row() == Row.MONSTER ? "M" : "S/T";
            ink.setColor(offered ? MINT : zone.side() == Side.YOU ? 0xff789da4 : 0xffa1989a);
            ink.setTextSize(Math.min((offered ? 15 : 12) * d, w * .24f));
            c.drawText(key + " " + (zone.index() + 1), x, y + ink.getTextSize() * .35f, ink);
            return;
        }

        float font = Math.min(d * 13, h * .22f);
        float stats = card.stats().isEmpty() || h < 48 * d ? 0 : font * .84f;
        float scale = Math.min(w * .69f, (h - font - stats - gap * 2) * .86f) / 100;
        c.save();
        c.translate(x, y - (font + stats) * .55f);
        c.scale(scale, scale);
        emblem(c, card.faceDown() ? Mark.STAR : card.mark());
        c.restore();

        ink.setColor(PAPER);
        ink.setTextSize(font);
        float space = w - gap * 2 - 7 * d;
        if (ink.measureText(card.name()) > space) ink.setTextSize(font * .86f);
        String title = shortTitle(card.name(), space);
        c.drawText(title, x, h - gap - font * .48f - stats, ink);
        if (stats > 0) {
            ink.setColor(tint);
            ink.setTextSize(stats);
            if (ink.measureText(card.stats()) > space) {
                ink.setTextSize(stats * space / ink.measureText(card.stats()));
            }
            c.drawText(card.stats(), x, h - gap - stats * .28f, ink);
        }
        if (offered) {
            ink.setColor(MINT);
            c.drawCircle(w - gap - 8 * d, gap + 8 * d, 3 * d, ink);
        }
        if (!card.position().isEmpty() && !card.faceDown()) {
            ink.setColor(tint);
            ink.setTextSize(d * 10);
            c.drawText(card.position().substring(0, 1), gap + d * 9, gap + 13 * d, ink);
        }
    }

    // Preserve whole trailing words so cards with a shared prefix remain distinct.
    private String shortTitle(String name, float width) {
        if (ink.measureText(name) <= width) return name;
        for (int i = name.indexOf(' '); i >= 0; i = name.indexOf(' ', i + 1)) {
            String tail = "…" + name.substring(i + 1);
            if (ink.measureText(tail) <= width) return tail;
        }
        return TextUtils.ellipsize(name, ink, width, TextUtils.TruncateAt.MIDDLE).toString();
    }

    private void shape(Canvas c, int color, float... points) {
        path.rewind();
        path.moveTo(points[0], points[1]);
        for (int i = 2; i < points.length; i += 2) path.lineTo(points[i], points[i + 1]);
        path.close();
        ink.setColor(color);
        c.drawPath(path, ink);
    }

    private void emblem(Canvas c, Mark mark) {
        ink.setColor((tint & 0xffffff) | 0x55000000);
        ink.setStrokeWidth(2);
        ink.setStyle(Paint.Style.STROKE);
        c.drawCircle(0, 0, 37, ink);
        ink.setStyle(Paint.Style.FILL);
        c.drawCircle(-37, 0, 4, ink);
        c.drawCircle(37, 0, 4, ink);
        switch (mark) {
            case WING -> {
                shape(c, tint, -47,-22, -8,-9, 3,0, -8,23, -16,3, -32,-4);
                shape(c, PAPER, 46,-32, 11,-10, -4,20, 17,7);
                shape(c, tint, -6,19, 6,14, 18,31);
            }
            case WAVE -> {
                shape(c, tint, -43,19, -19,-18, 5,-30, 31,-23, 42,-4, 18,-12, 2,0, 16,22);
                shape(c, PAPER, -40,27, -11,12, 15,24, 43,8, 23,32, -6,22);
            }
            case SUN -> {
                ink.setColor(PAPER);
                c.drawCircle(0,-5,19,ink);
                shape(c, tint, -47,17, -23,-4, 9,20, 26,-2, 47,13, 9,34);
                shape(c, INK, -42,21, -22,7, 2,23, -22,16);
            }
            case FLAME -> {
                shape(c, tint, -6,-43, 24,-7, 33,-16, 28,21, 3,40, -24,22, -30,-19, -12,-3);
                shape(c, PAPER, 2,-9, 16,20, 3,34, -11,22);
            }
            case PEAK -> {
                shape(c, tint, -44,25, -13,-33, 22,25);
                shape(c, PAPER, -8,25, 16,-17, 45,25);
                shape(c, INK, -15,25, 16,-17, -3,25);
            }
            case BOLT -> shape(c, tint, 24,-43, -30,6, -5,6, -20,44, 31,-10, 6,-10);
            default -> {
                shape(c, tint, 0,-43, 10,-10, 37,0, 10,10, 0,43, -10,10, -37,0, -10,-10);
                shape(c, INK, 0,-12, 12,0, 0,12, -12,0);
            }
        }
    }
}
