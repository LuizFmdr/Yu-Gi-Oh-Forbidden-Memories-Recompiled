package dev.tcg2005.board;

import static android.view.ViewGroup.LayoutParams.*;
import static dev.tcg2005.board.FixtureSession.Scene;
import static dev.tcg2005.board.TableStyle.*;

import android.app.Activity;
import android.graphics.Insets;
import android.os.Build;
import android.os.Bundle;
import android.view.Gravity;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.window.OnBackInvokedDispatcher;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;

/** Standalone fixture entry point. An opt-in live host supplies its own session and menu. */
public final class TableActivity extends Activity {
    private FrameLayout root;
    private FixtureSession session;
    private DuelTable table;
    private boolean inMenu, resumed;

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        root = new FrameLayout(this);
        root.setBackgroundColor(0xff0b1927);
        setContentView(root);
        if (Build.VERSION.SDK_INT >= 30) {
            getWindow().setDecorFitsSystemWindows(false);
            root.setOnApplyWindowInsetsListener((v, insets) -> {
                Insets safe = insets.getInsets(WindowInsets.Type.displayCutout()
                        | WindowInsets.Type.mandatorySystemGestures());
                v.setPadding(safe.left, safe.top, safe.right, safe.bottom);
                return insets;
            });
        }
        if (Build.VERSION.SDK_INT >= 33) {
            getOnBackInvokedDispatcher().registerOnBackInvokedCallback(
                    OnBackInvokedDispatcher.PRIORITY_DEFAULT, this::back);
        }
        session = state == null ? new FixtureSession(Scene.OPENING)
                : new FixtureSession(state.getBundle("fixture"));
        if (state != null && state.getBoolean("menu")) menu();
        else showTable();
    }

    @Override protected void onSaveInstanceState(Bundle out) {
        super.onSaveInstanceState(out);
        out.putBundle("fixture", session.checkpoint());
        out.putBoolean("menu", inMenu);
    }

    @Override public void onWindowFocusChanged(boolean focus) {
        super.onWindowFocusChanged(focus);
        if (!focus) return;
        if (Build.VERSION.SDK_INT >= 30) {
            WindowInsetsController bars = getWindow().getInsetsController();
            bars.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
            bars.hide(WindowInsets.Type.systemBars());
        } else {
            root.setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                    | View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION);
        }
    }

    @Override protected void onResume() {
        super.onResume();
        resumed = true;
        if (!inMenu) activate();
    }

    private void activate() {
        session.resume();
        table.resume();
    }

    private void deactivate() {
        table.pause();
        session.pause();
    }

    @Override protected void onPause() {
        if (!inMenu) deactivate();
        resumed = false;
        super.onPause();
    }

    @Override protected void onDestroy() {
        session.close();
        super.onDestroy();
    }

    // Legacy path for API 26–32. On 33+ the platform callback above handles gestures.
    @android.annotation.SuppressLint("GestureBackNavigation")
    @SuppressWarnings("deprecation")
    @Override public void onBackPressed() { back(); }

    private void back() {
        if (inMenu) {
            if (session.current().result() == null) showTable();
            else finish();
        } else if (!table.cancel()) menu();
    }

    private void start(Scene scene) {
        if (resumed && !inMenu) deactivate();
        session.close();
        session = new FixtureSession(scene);
        showTable();
    }

    private void showTable() {
        inMenu = false;
        table = new DuelTable(this, session, "FIXTURE", this::menu, () -> start(Scene.OPENING));
        root.removeAllViews();
        root.addView(table);
        if (resumed) activate();
    }

    private void menu() {
        if (resumed && !inMenu) deactivate();
        inMenu = true;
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
        root.removeAllViews();
        root.addView(scroll);
    }
}
