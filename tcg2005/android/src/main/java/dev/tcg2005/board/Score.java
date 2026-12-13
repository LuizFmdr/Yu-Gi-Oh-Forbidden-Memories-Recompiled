package dev.tcg2005.board;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.view.View;

import static dev.tcg2005.board.Board.*;
import static dev.tcg2005.board.TableStyle.*;

final class Score extends View {
    private final Paint pen = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final String name;
    private final Player player;
    private final int accent;
    private final boolean active;
    private final float density;

    Score(TableStyle ui, Board board, Side side) {
        super(ui.context);
        boolean local = side == Side.YOU;
        player = local ? board.you() : board.rival();
        name = local ? "YOU" : "RIVAL";
        accent = local ? MINT : AMBER;
        active = board.active() == side;
        density = ui.density;
        setContentDescription(name + ", " + player.lp() + " LP, deck " + player.deck()
                + ", hand " + player.hand() + ", graveyard " + player.grave()
                + ", banished " + player.banished() + ", fusion " + player.fusion());
        pen.setTypeface(Typeface.create("sans-serif-medium", Typeface.NORMAL));
    }

    @Override protected void onDraw(Canvas c) {
        float w = getWidth(), h = getHeight();
        float d = Math.min(density * 1.24f, Math.min(w / 88, h / 98));
        pen.setColor(active ? 0xff153040 : 0xff162432);
        c.drawRoundRect(0, 2*d, w, h - 2*d, 10*d, 10*d, pen);
        pen.setColor(accent);
        pen.setTextSize(10*d);
        pen.setLetterSpacing(.11f);
        c.drawText(name, 9*d, h*.17f, pen);
        pen.setLetterSpacing(0);
        if (active) c.drawCircle(w - 12*d, h*.135f, 3*d, pen);
        if (isPressed() || isFocused()) {
            pen.setStyle(Paint.Style.STROKE);
            pen.setStrokeWidth(2*d);
            c.drawRoundRect(d, 2*d, w - d, h - 2*d, 10*d, 10*d, pen);
            pen.setStyle(Paint.Style.FILL);
        }
        String lp = Integer.toString(player.lp());
        pen.setTextSize(Math.min(21*d, (w - 33*d) / (.56f * lp.length())));
        c.drawText(lp, 8*d, h*.405f, pen);
        float lpWidth = pen.measureText(lp);
        pen.setTextSize(10*d);
        if (lpWidth + 25*d < w) c.drawText("LP", 12*d + lpWidth, h*.40f, pen);
        pen.setColor(LINE);
        c.drawRect(9*d, h*.47f, w - 9*d, h*.47f + density, pen);
        pen.setTextSize(11*d);
        count(c, "Deck", player.deck(), h*.61f, d);
        count(c, "Hand", player.hand(), h*.76f, d);
        count(c, "Grave", player.grave(), h*.91f, d);
    }

    private void count(Canvas c, String title, int value, float baseline, float d) {
        pen.setColor(MUTED);
        c.drawText(title, 9*d, baseline, pen);
        pen.setColor(PAPER);
        String n = Integer.toString(value);
        c.drawText(n, getWidth() - 9*d - pen.measureText(n), baseline, pen);
    }
}
