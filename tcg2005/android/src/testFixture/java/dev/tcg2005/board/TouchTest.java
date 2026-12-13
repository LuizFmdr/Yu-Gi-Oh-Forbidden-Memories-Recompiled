package dev.tcg2005.board;

import static android.view.View.MeasureSpec.*;
import static dev.tcg2005.board.Board.*;
import static dev.tcg2005.board.Board.Row.*;
import static dev.tcg2005.board.Board.Side.*;
import static org.junit.Assert.*;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Rect;
import android.os.Looper;
import android.os.SystemClock;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.TextView;
import org.junit.Before;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.Robolectric;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.Shadows;
import org.robolectric.android.controller.ActivityController;
import org.robolectric.annotation.Config;
import org.robolectric.annotation.GraphicsMode;

import java.io.File;
import java.io.FileOutputStream;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.Map;
import java.util.function.Predicate;

@RunWith(RobolectricTestRunner.class)
@Config(sdk = 33, qualifiers = "w640dp-h320dp-land-mdpi")
@GraphicsMode(GraphicsMode.Mode.NATIVE)
public class TouchTest {
    private ActivityController<TableActivity> host;
    private ViewGroup root;
    private int width = 640, height = 320;

    @Before public void open() {
        host = Robolectric.buildActivity(TableActivity.class).setup();
        attach();
    }

    private void attach() {
        ViewGroup content = host.get().findViewById(android.R.id.content);
        root = (ViewGroup) content.getChildAt(0);
        layout();
    }

    private void layout() {
        Shadows.shadowOf(Looper.getMainLooper()).idle();
        root.measure(makeMeasureSpec(width, EXACTLY), makeMeasureSpec(height, EXACTLY));
        root.layout(0, 0, width, height);
    }

    private View find(View view, Predicate<View> test) {
        if (test.test(view)) return view;
        if (view instanceof ViewGroup group) {
            for (int i = 0; i < group.getChildCount(); i++) {
                View hit = find(group.getChildAt(i), test);
                if (hit != null) return hit;
            }
        }
        return null;
    }

    private View label(String text) {
        return find(root, v -> v instanceof TextView t && text.contentEquals(t.getText()));
    }

    private View target(Object key) {
        View v = key instanceof Zone ? root.findViewWithTag(key) : label(key.toString());
        assertNotNull(key.toString(), v);
        return v;
    }

    private void tap(Object key) { tapView(target(key)); }

    private void tapView(View v) {
        Rect box = new Rect(0, 0, v.getWidth(), v.getHeight());
        root.offsetDescendantRectToMyCoords(v, box);
        assertTrue(v + " " + box, box.centerX() >= 0 && box.centerY() >= 0
                && box.centerX() < width && box.centerY() < height);
        long now = SystemClock.uptimeMillis();
        for (int action : new int[]{MotionEvent.ACTION_DOWN, MotionEvent.ACTION_UP}) {
            MotionEvent e = MotionEvent.obtain(now, now, action, box.centerX(), box.centerY(), 0);
            assertTrue("Unhandled touch on " + v, root.dispatchTouchEvent(e));
            e.recycle();
        }
        layout();
    }

    private void snapshot(String name) throws Exception {
        File directory = new File("build/boards");
        directory.mkdirs();
        Bitmap image = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888);
        root.draw(new Canvas(image));
        try (FileOutputStream out = new FileOutputStream(new File(directory, name + ".png"))) {
            assertTrue(image.compress(Bitmap.CompressFormat.PNG, 100, out));
        }
    }

    private void swipe(int x, int y, int dx, int dy) {
        long now = SystemClock.uptimeMillis();
        // Hold at the end so a fling cannot consume the next tap.
        for (int i = 0; i <= 12; i++) {
            int action = i == 0 ? MotionEvent.ACTION_DOWN : i == 12 ? MotionEvent.ACTION_UP : MotionEvent.ACTION_MOVE;
            MotionEvent event = MotionEvent.obtain(now, now + i * 80L, action,
                    x + dx * Math.min(i, 8) / 8, y + dy * Math.min(i, 8) / 8, 0);
            assertTrue(root.dispatchTouchEvent(event));
            event.recycle();
        }
        layout();
    }

    @Config(sdk = 34)
    @Test public void sizes() throws Exception {
        for (int[] size : new int[][]{{916, 412}, {568, 288}, {480, 270}}) {
            width = size[0];
            height = size[1];
            layout();
            for (Side side : Side.values()) {
                for (Row row : new Row[]{MONSTER, SUPPORT}) {
                    for (int i = 0; i < 5; i++) {
                        View slot = target(new Zone(side, row, i));
                        assertTrue(slot.getWidth() >= 48);
                        assertTrue(slot.getHeight() >= 48);
                    }
                }
            }
            for (int i = 0; i < 6; i++) {
                View card = target(new Zone(YOU, HAND, i));
                assertTrue(card.getWidth() >= 48);
                assertTrue(card.getHeight() >= 48);
                assertTrue(card.getRight() <= ((View)card.getParent().getParent()).getWidth());
            }
            snapshot("opening-" + width);
        }
    }

    @Test public void scrollToLastZoneOnCompactScreen() {
        width = 480;
        height = 270;
        layout();
        tap("Summon Kestrel");
        tap("Confirm");
        swipe(405, 235, 0, -155);
        swipe(405, 235, 0, -155);
        tap("Monster 5");
        tap("Confirm");
        tap("Attack");
        tap("Confirm");
        assertTrue(target(new Zone(YOU, MONSTER, 4)).getContentDescription().toString().contains("Kestrel"));
    }

    @Test public void playOpeningAndCounterSecondSummon() throws Exception {
        snapshot("opening");
        tap(new Zone(YOU, HAND, 0));
        snapshot("inspect");
        tap("Summon Kestrel");
        tap("Confirm");
        snapshot("placement");
        tap(new Zone(YOU, MONSTER, 2));
        tap("Confirm");
        tap("Defense");
        tap("Confirm");
        tap("Set Surge");
        tap("Confirm");
        tap(new Zone(YOU, SUPPORT, 4));
        tap("Confirm");
        tap("End turn");
        tap("Confirm");
        snapshot("trap");
        tap("Pass");
        tap("Confirm");
        tap("Use Surge");
        tap("Confirm");
        target("Field cleared");
        tapView(find(root, v -> v instanceof Score));
        target("Rival piles");
        assertNotNull(find(root, v -> v instanceof TextView t
                && t.getText().toString().contains("Graveyard   2")));
        tap("Close");
        snapshot("clear");
        tap("Battle phase");
        tap("Confirm");
        tap(new Zone(RIVAL, SUPPORT, 2));
        target("Concealed");
        target("Face down");
        tap("Cancel");
        tap("Skip to win");
        tap("Confirm");
        target("Victory");
        snapshot("victory");
        tap("Menu");
        snapshot("menu");
        tap("Opening hand");
        target("Summon Kestrel");
    }

    @Test public void pauseBackAndRecreationKeepOnlyAcceptedDecisions() {
        tap("Summon Flux");
        host.pause();
        target("Confirm").performClick();
        host.resume();
        layout();
        target("Confirm");
        host.get().onBackPressed();
        layout();
        target("Opening hand");
        View oldChoice = target("Summon Flux");
        tap("Summon Flux");
        tap("Confirm");
        oldChoice.performClick();
        assertNull(label("Confirm"));
        tap(new Zone(YOU, MONSTER, 3));
        host.recreate();
        attach();
        target("Place Flux");
        assertNull(label("Confirm"));
        tap(new Zone(YOU, MONSTER, 4));
        tap("Confirm");
        host.get().onBackPressed();
        layout();
        target("Resume");
        host.recreate();
        attach();
        tap("Resume");
        tap("Attack");
        tap("Confirm");
        assertTrue(target(new Zone(YOU, MONSTER, 4)).getContentDescription().toString().contains("Flux"));
        tap(new Zone(YOU, HAND, 1));
        target("Set Surge");
    }

    @Test public void passTwiceThenRestart() {
        tap("☰  FIXTURE");
        tap("Trap window");
        tap("Pass");
        tap("Confirm");
        tap("Pass");
        tap("Confirm");
        tap("Skip to loss");
        tap("Confirm");
        target("Defeat");
        tap("New duel");
        target("Summon Flux");
    }

    @Test public void confirmSendsOnlyTheSelectedIdAndRejectsStaleInput() {
        List<String> replies = new ArrayList<>();
        Zone last = new Zone(YOU, HAND, 9);
        Player player = new Player(5000, 30, 10, 0, 0, 0);
        Board first = new Board(4, YOU, "Main 2", player, player,
                Collections.nCopies(10, new Card("Wave", "Unit", "", "", false)),
                Map.of(), "Select", List.of(new Choice("00A/#", "Place", last),
                new Choice("b-99?", "Move", last), new Choice("73", "Stop", null)), null);
        Board end = new Board(4, YOU, "End", player, player, first.hand(),
                Map.of(), "Final", List.of(), "Complete");
        class Probe implements DuelSession {
            Board now = first;
            @Override public Board current() { return now; }
            @Override public void submit(String id) { replies.add(id); now = end; }
        }
        Probe probe = new Probe();
        DuelTable table = new DuelTable(host.get(), probe, "TEST", () -> {}, () -> {}, probe::submit);
        root.removeAllViews();
        root.addView(table);
        table.resume();
        layout();

        tap("Stop");
        tap("Cancel");
        swipe(400, 275, -235, 0);
        tap(last);
        assertNull(label("Stop"));
        tap("Place");
        View stale = target("Confirm");
        tap("Cancel");
        stale.performClick();
        assertTrue(replies.isEmpty());
        tap(last);
        tap("Move");
        View confirm = target("Confirm");
        tap("Confirm");
        confirm.performClick();
        assertEquals(List.of("b-99?"), replies);
        target("Complete");

        probe.now = first;
        table.resume();
        layout();
        tap("Stop");
        probe.now = end;
        tap("Confirm");
        assertEquals(List.of("b-99?"), replies);
        target("Complete");
    }
}
