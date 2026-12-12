package dev.tcg2005.board;

import static android.view.ViewGroup.LayoutParams.*;
import static dev.tcg2005.board.TableStyle.*;

import android.graphics.drawable.GradientDrawable;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import android.view.Gravity;
import android.view.View;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.ThreadLocalRandom;

public final class LiveActivity extends TableHost<LiveSession> {
    private enum Mode { PLAY, PRACTICE, WATCH }
    private static final ExecutorService loader = Executors.newSingleThreadExecutor();
    private final Handler handler = new Handler(Looper.getMainLooper());
    private final Runnable cpu = this::cpuStep;
    private Mode mode;
    private int generation;
    private boolean loading;
    private String error;

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        menu();
    }

    private void start(Mode next) {
        discard();
        mode = next;
        loading = true;
        error = null;
        int request = ++generation;
        menu();
        long seed = switch (mode) {
            case PRACTICE -> 0;
            case WATCH -> 20051231;
            case PLAY -> ThreadLocalRandom.current().nextLong(1, Long.MAX_VALUE);
        };
        loader.execute(() -> {
            try {
                var directory = DuelData.prepare(getApplicationContext());
                var duel = new LiveSession(directory, seed, next == Mode.WATCH);
                handler.post(() -> {
                    if (generation != request || isFinishing() || isDestroyed()) {
                        duel.close();
                        return;
                    }
                    loading = false;
                    session = duel;
                    showTable();
                });
            } catch (Exception | LinkageError failure) {
                handler.post(() -> {
                    if (generation == request && !isFinishing() && !isDestroyed()) {
                        failed("Couldn’t open the local duel data. Check storage and the ARM64 build.", failure);
                    }
                });
            }
        });
    }

    @Override void back() {
        if (loading) {
            generation++;
            loading = false;
            menu();
        } else {
            super.back();
        }
    }

    @Override void showTable() {
        showTable(mode == Mode.WATCH ? "WATCH" : "DUEL", () -> start(mode));
    }

    @Override void onTablePaused() { handler.removeCallbacks(cpu); }

    @Override void onDecision() {
        handler.removeCallbacks(cpu);
        if (resumed && table != null && session.waitingForCpu()) {
            handler.postDelayed(cpu, mode == Mode.WATCH ? 500 : 380);
        }
    }

    private void cpuStep() {
        if (!resumed || table == null || !session.waitingForCpu()) return;
        try {
            session.cpuStep();
            table.refresh();
            onDecision();
        } catch (IllegalStateException failure) {
            failed("The duel stopped during a CPU decision.", failure);
        }
    }

    @Override void submit(String id) {
        try {
            super.submit(id);
        } catch (IllegalStateException failure) {
            failed("The engine couldn’t resolve that move.", failure);
        }
    }

    private void failed(String message, Throwable failure) {
        Log.e("FreeDuel", message, failure);
        discard();
        loading = false;
        error = message;
        menu();
    }

    @Override void menu() {
        hideTable();
        TableStyle ui = new TableStyle(this);
        root.setBackground(new GradientDrawable(GradientDrawable.Orientation.TL_BR,
                new int[]{0xff171d30, 0xff0b1625, 0xff0b3036}));
        LinearLayout page = new LinearLayout(this);
        page.setGravity(Gravity.CENTER_VERTICAL);
        page.setPadding(ui.dp(32), ui.dp(16), ui.dp(32), ui.dp(16));
        LinearLayout intro = ui.column();
        intro.setPadding(0, 0, ui.dp(24), 0);
        View crest = new View(this);
        crest.setBackground(new Orbit(MINT));
        intro.addView(crest, new LinearLayout.LayoutParams(ui.dp(82), ui.dp(82)));
        ui.add(intro, ui.text("TCG   /   DEC 2005", 13, MINT, true), 10);
        ui.add(intro, ui.text("Free Duel", 38, PAPER, true), 2);
        ui.add(intro, ui.text("40-card starters   ·   8,000 LP", 15, MUTED, false), 6);
        page.addView(intro, new LinearLayout.LayoutParams(0, WRAP_CONTENT, 1));

        LinearLayout controls = ui.column();
        controls.setBackground(ui.box(0xff111f30, LINE, 18));
        pad(controls, ui.dp(16));
        if (loading) {
            ui.add(controls, ui.text("Preparing the duel…", 18, PAPER, true), 0);
        } else if (error != null) {
            ui.add(controls, ui.text(error, 15, AMBER, false), 0);
            ui.add(controls, ui.button("Retry", true, () -> start(mode)), 12);
            ui.add(controls, ui.button("Menu", false, () -> { error = null; menu(); }), 7);
        } else if (session != null && session.current().result() == null) {
            ui.add(controls, ui.text("PAUSED    /    TURN " + session.current().turn(), 13, MINT, true), 0);
            ui.add(controls, ui.button("Resume", true, this::showTable), 12);
            ui.add(controls, ui.button("End duel", false, () -> { discard(); menu(); }), 7);
        } else {
            if (session != null) discard();
            ui.add(controls, ui.text("START A DUEL", 13, MUTED, true), 0);
            ui.add(controls, ui.button("Play vs CPU", true, () -> start(Mode.PLAY)), 12);
            ui.add(controls, ui.button("Practice opening", false, () -> start(Mode.PRACTICE)), 7);
            ui.add(controls, ui.button("Watch CPU duel", false, () -> start(Mode.WATCH)), 7);
        }
        page.addView(controls, new LinearLayout.LayoutParams(0, WRAP_CONTENT, 1));
        ScrollView scroll = new ScrollView(this);
        scroll.setFillViewport(true);
        scroll.addView(page);
        root.addView(scroll);
    }
}
