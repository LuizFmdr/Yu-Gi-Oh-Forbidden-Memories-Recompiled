package dev.tcg2005.board;

import static dev.tcg2005.board.Board.*;
import static dev.tcg2005.board.Board.Row.*;
import static dev.tcg2005.board.Board.Side.*;
import static org.junit.Assert.*;

import java.util.HashMap;
import java.util.List;
import java.util.Map;
import org.junit.Test;

public class BoardTest {
    private static final Player YOU_SEAT = new Player(8000, 34, 0, 2, 0, 0);
    private static final Player RIVAL_SEAT = new Player(8000, 34, 5, 0, 0, 0);

    private Board snapshot(Map<Zone, Card> field, Choice... choices) {
        return new Board(2, RIVAL, "Main 1", YOU_SEAT, RIVAL_SEAT,
                List.of(), field, "Respond", List.of(choices), null);
    }

    @Test public void hiddenIdentityCannotSurviveInTheProjection() {
        Card privateCard = new Card("Secret", "Trap", "123", "Set", true);
        Zone ours = new Zone(YOU, SUPPORT, 0), theirs = new Zone(RIVAL, SUPPORT, 0);
        Map<Zone, Card> source = new HashMap<>();
        source.put(theirs, privateCard);
        source.put(ours, privateCard);
        Board board = snapshot(source);
        source.clear();
        assertEquals(Card.HIDDEN, board.at(theirs));
        assertEquals(privateCard, board.at(ours));
        assertThrows(UnsupportedOperationException.class, () -> board.field().clear());
        assertThrows(IllegalArgumentException.class, () -> new Zone(RIVAL, HAND, 0));
    }

    @Test public void rejectAmbiguousIdsOrInvalidLinks() {
        Choice pass = new Choice("1", "Pass", null);
        assertThrows(IllegalArgumentException.class, () -> snapshot(Map.of(), pass, pass));
        assertThrows(IllegalArgumentException.class, () -> snapshot(Map.of(),
                new Choice("2", "Play", new Zone(YOU, HAND, 0))));
        assertThrows(IllegalArgumentException.class, () -> new Zone(YOU, SUPPORT, 5));
    }

    @Test public void firstTrapCanAlsoResolveImmediately() {
        FixtureSession tour = new FixtureSession(FixtureSession.Scene.FIRST);
        Choice trap = tour.current().choices().get(0);
        assertEquals(new Zone(YOU, SUPPORT, 0), trap.zone());
        tour.submit(trap.id());
        assertEquals(2, tour.current().you().grave());
        assertEquals(1, tour.current().rival().grave());
        assertTrue(tour.current().field().isEmpty());
        assertThrows(IllegalArgumentException.class, () -> tour.submit(trap.id()));
        tour.submit(tour.current().choices().get(0).id());
        assertEquals(1, tour.current().rival().grave());
        assertEquals("Battle", tour.current().phase());
    }
}
