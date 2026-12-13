package dev.tcg2005.board;

import static org.junit.Assert.*;

import android.content.Context;
import androidx.test.ext.junit.runners.AndroidJUnit4;
import androidx.test.platform.app.InstrumentationRegistry;
import java.io.ByteArrayInputStream;
import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Comparator;
import org.junit.Before;
import org.junit.Test;
import org.junit.runner.RunWith;

/** Exercise the signed APK's actual engine, native bridge, pack and projected board. */
@RunWith(AndroidJUnit4.class)
public class LiveSessionTest {
    private Path root;

    @Before public void prepare() throws Exception {
        Context context = InstrumentationRegistry.getInstrumentation().getTargetContext();
        root = DuelData.prepare(context);
    }

    private static String play(LiveSession duel, String label) {
        for (var choice : duel.current().choices()) {
            if (choice.label().equals(label)) {
                duel.submit(choice.id());
                return choice.id();
            }
        }
        throw new AssertionError(label + " unavailable during " + duel.current().prompt());
    }

    private static void runRival(LiveSession duel) {
        for (int i = 0; i < 32 && duel.waitingForCpu(); i++) duel.cpuStep();
        assertFalse(duel.waitingForCpu());
    }

    @Test public void retryWithThePackFromTheInstalledApk() throws Exception {
        Context context = InstrumentationRegistry.getInstrumentation().getTargetContext();
        Path parent = Files.createTempDirectory(context.getCacheDir().toPath(), "test-duel");
        String digest = root.getFileName().toString().substring("duel-".length());
        try (var input = context.getAssets().open("duel.zip")) {
            assertThrows(IOException.class, () -> DuelData.install(parent, digest,
                    new ByteArrayInputStream(new byte[0])));
            assertFalse(Files.exists(parent.resolve(root.getFileName())));
            Path stage = Files.createDirectory(parent.resolve("duel.partial"));
            Files.createFile(stage.resolve("duel.tsv"));
            Path installed = DuelData.install(parent, digest, input);
            assertFalse(Files.exists(stage));
            try (var duel = new LiveSession(installed, 0, false)) {
                assertEquals(6, duel.current().hand().size());
            }
        } finally {
            try (var paths = Files.walk(parent)) {
                for (var path : paths.sorted(Comparator.reverseOrder()).toArray(Path[]::new)) {
                    Files.delete(path);
                }
            }
        }
    }

    @Test public void manualOpeningAndTrap() throws Exception {
        String stale;
        try (var duel = new LiveSession(root, 0, false)) {
            Board first = duel.current();
            assertEquals(6, first.hand().size());
            assertEquals(5, first.rival().hand());
            assertEquals("Elemental HERO Avian", first.hand().get(0).name());
            assertEquals("Torrential Tribute", first.hand().get(1).name());
            assertThrows(IllegalStateException.class, duel::cpuStep);
            assertSame(first, duel.current());
            stale = play(duel, "Normal Summon (hand 1)");
            assertThrows(IllegalArgumentException.class, () -> duel.submit(stale));
            assertEquals(5, duel.current().choices().size());
            play(duel, "Place (monster 1)");
            play(duel, "Set Spell/Trap (hand 1)");
            play(duel, "Place (spell/trap 1)");
            play(duel, "End turn");
            assertTrue(duel.waitingForCpu());
            runRival(duel);
            assertEquals(Board.Side.RIVAL, duel.current().active());
            assertEquals("Respond or pass", duel.current().prompt());
            play(duel, "Pass");
            runRival(duel);
            play(duel, "Activate (spell/trap 1)");
            assertTrue(duel.current().field().isEmpty());
            assertEquals(2, duel.current().you().grave());
            assertEquals(2, duel.current().rival().grave());
            runRival(duel);
            for (int turn : new int[]{3, 5, 7}) {
                assertEquals(turn, duel.current().turn());
                play(duel, "End turn");
                if (turn == 7) play(duel, "Discard (hand 1)");
                runRival(duel);
            }
            assertEquals("Defeat", duel.current().result());
            assertEquals(8, duel.current().turn());
            assertEquals(0, duel.current().you().lp());
        }
        try (var next = new LiveSession(root, 0, false)) {
            assertThrows(IllegalArgumentException.class, () -> next.submit(stale));
            assertEquals(8000, next.current().you().lp());
            assertTrue(next.current().field().isEmpty());
        }
    }

    @Test public void bothSeededResultsMatchHost() throws Exception {
        checkMatch(20051231, 47, 9, "Victory");
        checkMatch(3, 42, 8, "Defeat");
    }

    private void checkMatch(long seed, int steps, int turn, String result) throws Exception {
        try (var duel = new LiveSession(root, seed, true)) {
            for (int i = 0; i < steps; ++i) {
                assertTrue(duel.waitingForCpu());
                assertTrue(duel.current().choices().isEmpty());
                duel.cpuStep();
            }
            assertEquals(turn, duel.current().turn());
            assertEquals(result, duel.current().result());
            assertFalse(duel.waitingForCpu());
            assertThrows(IllegalStateException.class, duel::cpuStep);
        }
    }
}
