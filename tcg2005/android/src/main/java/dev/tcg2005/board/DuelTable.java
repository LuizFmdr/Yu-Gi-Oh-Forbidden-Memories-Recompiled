package dev.tcg2005.board;

import static android.view.ViewGroup.LayoutParams.*;
import static dev.tcg2005.board.Board.*;
import static dev.tcg2005.board.Board.Row.*;
import static dev.tcg2005.board.Board.Side.*;
import static dev.tcg2005.board.TableStyle.*;

import android.content.Context;
import android.graphics.drawable.GradientDrawable;
import android.view.Gravity;
import android.view.View;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import java.util.ArrayList;
import java.util.List;
import java.util.function.Consumer;

/** Displays one projection. Selection, preview and cancellation are always local. */
final class DuelTable extends LinearLayout {
    private final TableStyle ui;
    private final DuelSession session;
    private final String menuLabel;
    private final Runnable menu, restart;
    private final Consumer<String> submit;
    private final List<Tile> tiles = new ArrayList<>();
    private Board board;
    private Zone selection;
    private Choice pending;
    private Side piles;
    private LinearLayout inspector;
    private ScrollView scroll;
    private boolean accepting;

    DuelTable(Context context, DuelSession session, String menuLabel, Runnable menu, Runnable restart,
              Consumer<String> submit) {
        super(context);
        this.session = session;
        this.menuLabel = menuLabel;
        this.menu = menu;
        this.restart = restart;
        this.submit = submit;
        ui = new TableStyle(context);
        setBackground(new GradientDrawable(GradientDrawable.Orientation.TL_BR,
                new int[]{0xff171d30, 0xff0b1625, 0xff0b2831}));
        setPadding(ui.dp(9), ui.dp(7), ui.dp(9), ui.dp(7));
        refresh();
    }

    void resume() {
        refresh();
        accepting = true;
    }

    void pause() { accepting = false; }

    boolean cancel() {
        if (pending == null && selection == null && piles == null) return false;
        selection = null;
        pending = null;
        piles = null;
        showChoices();
        return true;
    }

    void refresh() {
        Board next = session.current();
        if (board == next) return;
        board = next;
        selection = null;
        pending = null;
        piles = null;
        removeAllViews();
        tiles.clear();
        if (board.result() != null) {
            showResult();
            return;
        }

        LinearLayout play = ui.column();
        addView(play, new LayoutParams(0, MATCH_PARENT, 2.5f));
        LinearLayout arena = new LinearLayout(getContext());
        play.addView(arena, new LayoutParams(MATCH_PARENT, 0, 3.7f));
        LinearLayout scores = ui.column();
        for (Side side : new Side[]{RIVAL, YOU}) {
            Score score = new Score(ui, board, side);
            score.setFocusable(true);
            score.setOnClickListener(v -> {
                if (!accepting) return;
                pending = null;
                selection = null;
                piles = piles == side ? null : side;
                showChoices();
            });
            scores.addView(score, share());
        }
        LayoutParams rail = new LayoutParams(0, MATCH_PARENT, 1);
        rail.rightMargin = ui.dp(6);
        arena.addView(scores, rail);

        LinearLayout field = ui.column();
        field.setBackground(new Orbit(0));
        arena.addView(field, new LayoutParams(0, MATCH_PARENT, 3.65f));
        addRow(field, RIVAL, SUPPORT);
        addRow(field, RIVAL, MONSTER);
        View line = new View(getContext());
        line.setBackground(new GradientDrawable(GradientDrawable.Orientation.LEFT_RIGHT,
                new int[]{0x003a6270, 0xff648393, 0x003a6270}));
        LayoutParams rule = new LayoutParams(MATCH_PARENT, ui.dp(1));
        rule.topMargin = rule.bottomMargin = ui.dp(2);
        field.addView(line, rule);
        addRow(field, YOU, MONSTER);
        addRow(field, YOU, SUPPORT);

        HorizontalScrollView tray = new HorizontalScrollView(getContext());
        tray.setFillViewport(true);
        LayoutParams trayParams = share();
        trayParams.topMargin = ui.dp(4);
        play.addView(tray, trayParams);
        LinearLayout hand = new LinearLayout(getContext());
        tray.addView(hand, new HorizontalScrollView.LayoutParams(WRAP_CONTENT, MATCH_PARENT));
        for (int i = 0; i < board.hand().size(); i++) {
            hand.addView(tile(new Zone(YOU, HAND, i)), new LayoutParams(ui.dp(52), MATCH_PARENT, 1));
        }

        LinearLayout panel = ui.column();
        panel.setBackground(ui.box(0xff111f30, LINE, 15));
        pad(panel, ui.dp(10));
        LayoutParams params = new LayoutParams(0, MATCH_PARENT, 1);
        params.leftMargin = ui.dp(8);
        addView(panel, params);
        LinearLayout top = new LinearLayout(getContext());
        top.setGravity(Gravity.CENTER_VERTICAL);
        TextView home = ui.button("☰  " + menuLabel, false, menu);
        home.setTextSize(12);
        home.setPadding(0, 0, 0, 0);
        home.setMinWidth(0);
        home.setMinimumWidth(0);
        home.setTextColor(MINT);
        home.setContentDescription(menuLabel + " menu");
        top.addView(home, new LayoutParams(0, WRAP_CONTENT, 1));
        TextView turn = ui.text("Turn " + board.turn(), 13, MUTED, true);
        turn.setPadding(ui.dp(7), 0, ui.dp(2), 0);
        top.addView(turn);
        panel.addView(top, fill());

        scroll = new ScrollView(getContext());
        scroll.setFillViewport(true);
        scroll.setVerticalFadingEdgeEnabled(true);
        scroll.setFadingEdgeLength(ui.dp(5));
        panel.addView(scroll, share());
        inspector = ui.column();
        scroll.addView(inspector, new ScrollView.LayoutParams(MATCH_PARENT, WRAP_CONTENT));
        showChoices();
    }

    private void addRow(LinearLayout field, Side side, Row row) {
        LinearLayout line = new LinearLayout(getContext());
        field.addView(line, share());
        for (int slot = 0; slot < 5; slot++) {
            line.addView(tile(new Zone(side, row, slot)), new LayoutParams(0, MATCH_PARENT, 1));
        }
    }

    private Tile tile(Zone zone) {
        Card card = board.at(zone);
        List<Choice> options = new ArrayList<>();
        for (Choice choice : board.choices()) {
            if (zone.equals(choice.zone())) options.add(choice);
        }
        Tile tile = new Tile(ui, zone, card, !options.isEmpty());
        tiles.add(tile);
        if (card != null || !options.isEmpty()) {
            Board decision = board;
            tile.setFocusable(true);
            tile.setOnClickListener(v -> {
                if (!accepting || decision != board) return;
                piles = null;
                selection = zone.equals(selection) ? null : zone;
                pending = selection != null && card == null && options.size() == 1 ? options.get(0) : null;
                showChoices();
            });
        }
        return tile;
    }

    private void showChoices() {
        for (Tile tile : tiles) tile.setSelected(tile.getTag().equals(selection));
        inspector.removeAllViews();
        scroll.scrollTo(0, 0);
        boolean ours = board.active() == YOU;
        ui.add(inspector, ui.text((ours ? "You" : "Rival") + "   /   " + board.phase(),
                14, ours ? MINT : AMBER, true), 11);

        if (piles != null) {
            Player player = piles == YOU ? board.you() : board.rival();
            ui.add(inspector, ui.text(piles == YOU ? "Your piles" : "Rival piles", 21, PAPER, true), 8);
            String counts = "Deck   " + player.deck() + "     Hand   " + player.hand()
                    + "\nGraveyard   " + player.grave() + "\nBanished   " + player.banished()
                    + "\nFusion   " + player.fusion();
            ui.add(inspector, ui.text(counts, 15, MUTED, false), 8);
            inspector.addView(new View(getContext()), share());
            ui.add(inspector, ui.button("Close", false, this::cancel), 8);
            return;
        }

        if (pending != null) {
            Choice choice = pending;
            ui.add(inspector, ui.text(choice.label(), 19, PAPER, true), 8);
            if (selection != null && !selection.label().equals(choice.label())) {
                Card source = board.at(selection);
                String detail = source == null ? selection.label() : source.name();
                ui.add(inspector, ui.text(detail, 13, MUTED, false), 4);
            }
            inspector.addView(new View(getContext()), share());
            Board decision = board;
            ui.add(inspector, ui.button("Confirm", true, () -> {
                if (!accepting || pending != choice) return;
                if (decision != session.current()) {
                    refresh();
                    return;
                }
                pending = null;
                submit.accept(choice.id());
                refresh();
            }), 12);
            ui.add(inspector, ui.button("Cancel", false, this::cancel), 6);
            return;
        }

        if (selection == null) {
            ui.add(inspector, ui.text(board.prompt(), 19, PAPER, true), 9);
            boolean placing = board.choices().stream()
                    .anyMatch(c -> c.zone() != null && board.at(c.zone()) == null);
            boolean actionable = board.choices().stream().anyMatch(c -> c.zone() != null);
            String hint = placing ? "Tap a lit slot to place."
                    : actionable ? "Tap a lit card to act." : "Inspect cards or scores.";
            ui.add(inspector, ui.text(hint, 13, MUTED, false), 5);
        } else {
            Card card = board.at(selection);
            ui.add(inspector, ui.text(card == null ? selection.label() : card.name(), 19, PAPER, true), 9);
            if (card != null) {
                String detail = card.type() + (card.position().isEmpty() ? "" : "  " + card.position());
                ui.add(inspector, ui.text(detail.trim(), 14, MUTED, false), 4);
                if (!card.stats().isEmpty()) {
                    ui.add(inspector, ui.text("ATK / DEF   " + card.stats(), 13, PAPER, true), 5);
                }
            }
        }
        inspector.addView(new View(getContext()), share());
        int count = 0;
        Board decision = board;
        for (Choice choice : board.choices()) {
            if (selection != null && !selection.equals(choice.zone())) continue;
            boolean first = count++ == 0;
            ui.add(inspector, ui.button(choice.label(), first, () -> {
                if (!accepting || decision != board) return;
                selection = choice.zone();
                pending = choice;
                showChoices();
            }), first ? 12 : 6);
        }
        if (selection != null) {
            if (count == 0) ui.add(inspector, ui.text("No actions here", 13, MUTED, false), 10);
            ui.add(inspector, ui.button("Cancel", false, this::cancel), 6);
        }
    }

    private void showResult() {
        setGravity(Gravity.CENTER);
        LinearLayout content = ui.column();
        content.setGravity(Gravity.CENTER_HORIZONTAL);
        content.addView(ui.text(menuLabel + "    /    Turn " + board.turn(), 14, MINT, true));
        content.addView(ui.text(board.result(), 40, PAPER, true));
        content.addView(ui.text("You " + board.you().lp() + " LP     ·     Rival "
                + board.rival().lp() + " LP", 16, MUTED, true));
        ui.add(content, ui.button("New duel", true, restart), 16);
        ui.add(content, ui.button("Menu", false, menu), 6);
        View crest = new View(getContext());
        crest.setBackground(new Orbit(MINT));
        addView(crest, new LayoutParams(0, MATCH_PARENT, 1));
        ScrollView scroller = new ScrollView(getContext());
        scroller.addView(content);
        LayoutParams summary = new LayoutParams(0, WRAP_CONTENT, 1);
        summary.leftMargin = ui.dp(10);
        summary.rightMargin = ui.dp(24);
        addView(scroller, summary);
    }
}
