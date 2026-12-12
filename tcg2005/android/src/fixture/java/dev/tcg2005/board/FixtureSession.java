package dev.tcg2005.board;

import static dev.tcg2005.board.Board.*;
import static dev.tcg2005.board.Board.Row.*;
import static dev.tcg2005.board.Board.Side.*;

import android.os.Bundle;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashMap;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/** Scripted UI tour. The transitions lead to authored snapshots, including two jump cuts. */
final class FixtureSession implements DuelSession {
    enum Scene {
        OPENING, PLACE, POSITION, SET, BACK_ROW, END, FIRST, SECOND,
        EARLY_CLEAR, CLEAR, DECLINED, EARLY_BATTLE, BATTLE, WIN, LOSS
    }

    private static final List<Card> OPENING = Arrays.asList(
            unit("Kestrel", "1000 / 1000", Mark.WING),
            new Card("Surge", "Trap", "", "", false, Mark.WAVE),
            unit("Aurora", "2100 / 1600", Mark.SUN), unit("Ember", "1200 / 800", Mark.FLAME),
            unit("Basalt", "800 / 2000", Mark.PEAK), unit("Flux", "1600 / 1400", Mark.BOLT));

    private static Card unit(String name, String stats, Mark mark) {
        return new Card(name, "Monster", stats, "", false, mark);
    }

    private static Card deployed(Card c, String position) {
        return new Card(c.name(), c.type(), c.stats(), position, false, c.mark());
    }

    private final Map<Choice, Runnable> routes = new LinkedHashMap<>();
    private Scene scene;
    private int unit, front, back, decision;
    private String stance = "Attack";
    private Board board;

    FixtureSession(Scene scene) {
        this.scene = scene;
        render();
    }

    FixtureSession(Bundle state) {
        scene = Scene.valueOf(state.getString("scene"));
        unit = state.getInt("unit");
        front = state.getInt("front");
        back = state.getInt("back");
        stance = state.getString("stance");
        render();
    }

    Bundle checkpoint() {
        Bundle state = new Bundle();
        state.putString("scene", scene.name());
        state.putInt("unit", unit);
        state.putInt("front", front);
        state.putInt("back", back);
        state.putString("stance", stance);
        return state;
    }

    @Override public Board current() { return board; }

    @Override public void submit(String id) {
        Runnable route = routes.entrySet().stream().filter(e -> e.getKey().id().equals(id))
                .findFirst().orElseThrow(() -> new IllegalArgumentException("Unknown choice")).getValue();
        route.run();
        render();
    }

    private void offer(String label, Zone zone, Runnable next) {
        routes.put(new Choice("fixture-" + decision + "-" + routes.size(), label, zone), next);
    }

    private void next(String label, Scene next) {
        offer(label, null, () -> scene = next);
    }

    private void render() {
        routes.clear();
        decision++;
        List<Card> hand = new ArrayList<>(OPENING);
        Map<Zone, Card> field = new HashMap<>();
        Card chosen = OPENING.get(unit);
        Zone trap = new Zone(YOU, SUPPORT, back);
        int turn = 1, yours = 8000, theirs = 8000, grave = 0, otherGrave = 0;
        int otherHand = 5, otherDeck = 35;
        String phase = "Main 1", prompt, result = null;

        switch (scene) {
            case OPENING -> {
                prompt = "Opening hand";
                for (int i : new int[]{0, 5}) {
                    offer("Summon " + OPENING.get(i).name(), new Zone(YOU, HAND, i),
                            () -> { unit = i; scene = Scene.PLACE; });
                }
            }
            case PLACE, BACK_ROW -> {
                boolean placing = scene == Scene.PLACE;
                prompt = placing ? "Place " + chosen.name() : "Place Surge";
                for (int i = 0; i < 5; i++) {
                    Zone slot = new Zone(YOU, placing ? MONSTER : SUPPORT, i);
                    offer(slot.label(), slot, () -> {
                        if (placing) front = slot.index();
                        else back = slot.index();
                        scene = placing ? Scene.POSITION : Scene.END;
                    });
                }
            }
            case POSITION -> {
                prompt = "Choose position";
                for (String mode : new String[]{"Attack", "Defense"}) {
                    offer(mode, null, () -> { stance = mode; scene = Scene.SET; });
                }
            }
            case SET -> {
                prompt = "Prepare a trap";
                offer("Set Surge", new Zone(YOU, HAND, unit == 0 ? 0 : 1), () -> scene = Scene.BACK_ROW);
            }
            case END -> {
                prompt = "Field ready";
                next("End turn", Scene.FIRST);
            }
            case FIRST, SECOND -> {
                boolean first = scene == Scene.FIRST;
                prompt = first ? "Aurora arrived" : "Flux arrived";
                offer("Use Surge", trap, () -> scene = first ? Scene.EARLY_CLEAR : Scene.CLEAR);
                next("Pass", first ? Scene.SECOND : Scene.DECLINED);
            }
            case EARLY_CLEAR, CLEAR -> {
                prompt = "Field cleared";
                grave = 2;
                otherGrave = scene == Scene.CLEAR ? 2 : 1;
                next("Battle phase", scene == Scene.EARLY_CLEAR ? Scene.EARLY_BATTLE : Scene.BATTLE);
            }
            case DECLINED -> {
                prompt = "Response passed";
                next("Skip to loss", Scene.LOSS);
            }
            case EARLY_BATTLE, BATTLE -> {
                phase = "Battle";
                prompt = "Battle phase";
                grave = 2;
                otherGrave = scene == Scene.BATTLE ? 2 : 1;
                field.put(new Zone(RIVAL, SUPPORT, 2), Card.HIDDEN);
                next("Skip to win", Scene.WIN);
            }
            case WIN, LOSS -> {
                boolean won = scene == Scene.WIN;
                prompt = "Final score";
                turn = 8;
                phase = "End";
                yours = won ? 1200 : 0;
                theirs = won ? 0 : 900;
                grave = otherGrave = 2;
                result = won ? "Victory" : "Defeat";
            }
            default -> throw new AssertionError(scene);
        }

        switch (scene) {
            case OPENING, PLACE, POSITION -> { }
            case SET, BACK_ROW -> {
                hand.remove(chosen);
                field.put(new Zone(YOU, MONSTER, front), deployed(chosen, stance));
            }
            default -> {
                hand.remove(chosen);
                hand.remove(OPENING.get(1));
                if (scene != Scene.END) {
                    if (result == null) turn = 2;
                    otherDeck = 34;
                    otherHand = switch (scene) {
                        case FIRST, EARLY_CLEAR -> 5;
                        case BATTLE -> 3;
                        default -> 4;
                    };
                }
                if (scene == Scene.END || scene == Scene.FIRST || scene == Scene.SECOND
                        || scene == Scene.DECLINED) {
                    field.put(new Zone(YOU, MONSTER, front), deployed(chosen, stance));
                    field.put(trap, new Card("Surge", "Trap", "", "Set", true));
                    if (scene != Scene.END) {
                        field.put(new Zone(RIVAL, MONSTER, 0), deployed(OPENING.get(2), "Attack"));
                        if (scene != Scene.FIRST) {
                            field.put(new Zone(RIVAL, MONSTER, 1), deployed(OPENING.get(5), "Attack"));
                        }
                    }
                }
            }
        }
        board = new Board(turn, turn == 1 ? YOU : RIVAL, phase,
                new Player(yours, 34, hand.size(), grave, 0, 0),
                new Player(theirs, otherDeck, otherHand, otherGrave, 0, 0),
                hand, field, prompt, new ArrayList<>(routes.keySet()), result);
    }
}
