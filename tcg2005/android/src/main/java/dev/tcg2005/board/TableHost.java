package dev.tcg2005.board;

import android.app.Activity;
import android.graphics.Insets;
import android.os.Build;
import android.os.Bundle;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.window.OnBackInvokedDispatcher;
import android.widget.FrameLayout;

/** Shared navigation and input lifetime for the fixture and the native board. */
abstract class TableHost<S extends DuelSession> extends Activity {
    FrameLayout root;
    S session;
    DuelTable table;
    boolean resumed;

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
        if (table != null) activate();
    }

    private void activate() {
        session.resume();
        table.resume();
        onDecision();
    }

    private void deactivate() {
        onTablePaused();
        table.pause();
        session.pause();
    }

    @Override protected void onPause() {
        if (table != null) deactivate();
        resumed = false;
        super.onPause();
    }

    @Override protected void onDestroy() {
        discard();
        super.onDestroy();
    }

    // Legacy path for API 26–32. On 33+ the platform callback above handles gestures.
    @android.annotation.SuppressLint("GestureBackNavigation")
    @SuppressWarnings("deprecation")
    @Override public void onBackPressed() { back(); }

    abstract void menu();
    void onDecision() {}
    void onTablePaused() {}

    void back() {
        if (table != null) {
            if (!table.cancel()) menu();
        } else if (session != null && session.current().result() == null) {
            showTable();
        } else {
            finish();
        }
    }

    void submit(String id) {
        session.submit(id);
        onDecision();
    }

    abstract void showTable();

    final void showTable(String label, Runnable restart) {
        table = new DuelTable(this, session, label, this::menu, restart, this::submit);
        root.removeAllViews();
        root.addView(table);
        if (resumed) activate();
    }

    final void hideTable() {
        if (table != null && resumed) deactivate();
        table = null;
        root.removeAllViews();
    }

    final void discard() {
        hideTable();
        if (session != null) session.close();
        session = null;
    }
}
