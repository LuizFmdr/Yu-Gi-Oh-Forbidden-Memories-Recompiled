package dev.tcg2005.board;

import static android.view.ViewGroup.LayoutParams.*;
import static dev.tcg2005.board.FixtureSession.Scene;
import static dev.tcg2005.board.TableStyle.*;

import android.os.Bundle;
import android.view.Gravity;
import android.widget.LinearLayout;
import android.widget.ScrollView;

/** Scripted sample entry point. Included only in the fixture APK. */
public final class TableActivity extends TableHost<FixtureSession> {
    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        session = state == null ? new FixtureSession(Scene.OPENING)
                : new FixtureSession(state.getBundle("fixture"));
        if (state != null && state.getBoolean("menu")) menu();
        else showTable();
    }

    @Override protected void onSaveInstanceState(Bundle out) {
        super.onSaveInstanceState(out);
        out.putBundle("fixture", session.checkpoint());
        out.putBoolean("menu", table == null);
    }

    private void start(Scene scene) {
        discard();
        session = new FixtureSession(scene);
        showTable();
    }

    @Override void showTable() {
        showTable("FIXTURE", () -> start(Scene.OPENING));
    }

    @Override void menu() {
        hideTable();
        TableStyle ui = new TableStyle(this);
        LinearLayout page = new LinearLayout(this);
        page.setGravity(Gravity.CENTER_VERTICAL);
        pad(page, ui.dp(20));

        LinearLayout intro = ui.column();
        intro.setPadding(0, 0, ui.dp(24), 0);
        ui.add(intro, ui.text("TCG 2005    /    FIXTURE", 13, MINT, true), 0);
        ui.add(intro, ui.text("Free Duel", 34, PAPER, true), 6);
        ui.add(intro, ui.text("Scripted sample boards. No live engine or saved progress.", 15, MUTED, false), 6);
        if (session.current().result() == null) {
            ui.add(intro, ui.button("Resume", true, this::showTable), 14);
        }
        ui.add(intro, ui.button("Exit demo", false, this::finish), 6);
        page.addView(intro, new LinearLayout.LayoutParams(0, WRAP_CONTENT, 1));

        LinearLayout picker = ui.column();
        ui.add(picker, ui.text("START A SAMPLE", 13, MUTED, true), 0);
        ui.add(picker, ui.button("Opening hand", false, () -> start(Scene.OPENING)), 7);
        ui.add(picker, ui.button("Trap window", false, () -> start(Scene.FIRST)), 6);
        ui.add(picker, ui.button("Victory", false, () -> start(Scene.WIN)), 6);
        ui.add(picker, ui.button("Defeat", false, () -> start(Scene.LOSS)), 6);
        page.addView(picker, new LinearLayout.LayoutParams(0, WRAP_CONTENT, 1));
        ScrollView scroll = new ScrollView(this);
        scroll.setFillViewport(true);
        scroll.addView(page);
        root.addView(scroll);
    }
}
