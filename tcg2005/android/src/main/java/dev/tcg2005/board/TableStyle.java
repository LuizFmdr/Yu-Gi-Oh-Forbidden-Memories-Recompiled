package dev.tcg2005.board;

import android.content.Context;
import android.content.res.ColorStateList;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.RippleDrawable;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.TextView;

import static android.view.ViewGroup.LayoutParams.*;

final class TableStyle {
    static final int PAPER = 0xfff4f8ff, MUTED = 0xffafc4d7, INK = 0xff081923;
    static final int MINT = 0xff79f1d0, AMBER = 0xffffbd80, LINE = 0xff344459;
    final Context context;
    final float density;

    TableStyle(Context context) {
        this.context = context;
        density = context.getResources().getDisplayMetrics().density;
    }

    int dp(float n) { return Math.round(n * density); }

    static LinearLayout.LayoutParams fill() {
        return new LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT);
    }

    static LinearLayout.LayoutParams share() {
        return new LinearLayout.LayoutParams(MATCH_PARENT, 0, 1);
    }

    LinearLayout column() {
        LinearLayout col = new LinearLayout(context);
        col.setOrientation(LinearLayout.VERTICAL);
        return col;
    }

    GradientDrawable box(int color, int border, int radius) {
        GradientDrawable shape = new GradientDrawable();
        shape.setColor(color);
        shape.setCornerRadius(dp(radius));
        if (border != 0) shape.setStroke(dp(1), border);
        return shape;
    }

    TextView text(String label, int sp, int color, boolean strong) {
        TextView v = new TextView(context);
        v.setText(label);
        v.setTextSize(sp);
        v.setTextColor(color);
        v.setIncludeFontPadding(false);
        v.setGravity(Gravity.CENTER_VERTICAL);
        if (strong) v.setTypeface(Typeface.create("sans-serif-medium", Typeface.NORMAL));
        return v;
    }

    TextView button(String label, boolean primary, Runnable action) {
        Button button = new Button(context);
        button.setAllCaps(false);
        button.setText(label);
        button.setTextSize(15);
        button.setTextColor(primary ? INK : PAPER);
        button.setLetterSpacing(0);
        button.setGravity(Gravity.CENTER);
        button.setPadding(dp(6), dp(7), dp(6), dp(7));
        button.setMinHeight(dp(48));
        button.setBackground(new RippleDrawable(ColorStateList.valueOf(0x5576ffdb),
                box(primary ? MINT : 0xff203447, primary ? 0 : 0xff3a5369, 11), null));
        button.setFocusable(true);
        button.setOnClickListener(v -> action.run());
        return button;
    }

    void add(LinearLayout col, View child, int gap) {
        LinearLayout.LayoutParams params = fill();
        params.topMargin = dp(gap);
        col.addView(child, params);
    }

    static void pad(ViewGroup group, int inset) {
        group.setPadding(inset, inset, inset, inset);
    }
}
