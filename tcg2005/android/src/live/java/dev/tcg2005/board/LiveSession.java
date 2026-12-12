package dev.tcg2005.board;

import static dev.tcg2005.board.Board.*;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.HashMap;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

/** Each handle has a single owner. Create on the loader, then hand off to the UI thread. */
final class LiveSession implements DuelSession {
    static { System.loadLibrary("tcgduel"); }

    private static native long create(String directory, long seed, boolean watch);
    private static native String read(long handle);
    private static native void move(long handle, long choice);
    private static native void destroy(long handle);

    private final JSONObject names;
    private long handle;
    private Board board;

    LiveSession(Path directory, long seed, boolean watch) throws IOException, JSONException {
        names = new JSONObject(new String(Files.readAllBytes(directory.resolve("names.json")),
                StandardCharsets.UTF_8));
        handle = create(directory.toString(), seed, watch);
        try {
            refresh();
        } catch (RuntimeException e) {
            close();
            throw e;
        }
    }

    @Override public Board current() { return board; }

    @Override public void submit(String id) {
        if (board.choices().stream().noneMatch(c -> c.id().equals(id))) {
            throw new IllegalArgumentException("Expired move");
        }
        advance(Long.parseLong(id));
    }

    boolean waitingForCpu() {
        return board.result() == null && board.choices().isEmpty();
    }

    void cpuStep() {
        if (!waitingForCpu()) throw new IllegalStateException("No CPU decision");
        advance(0);
    }

    private void advance(long choice) {
        if (handle == 0) throw new IllegalStateException("Duel is closed");
        move(handle, choice);
        refresh();
    }

    @Override public void close() {
        if (handle != 0) destroy(handle);
        handle = 0;
    }

    private void refresh() {
        try {
            board = decode(new JSONObject(read(handle)), names);
        } catch (JSONException e) {
            throw new IllegalStateException("Invalid board from controller", e);
        }
    }

    private static Player player(JSONArray p) throws JSONException {
        return new Player(p.getInt(0), p.getInt(1), p.getInt(2), p.getInt(3), p.getInt(4), p.getInt(5));
    }

    private static Zone zone(JSONArray a, int start) throws JSONException {
        Row row = switch (a.getInt(start + 1)) {
            case 2 -> Row.HAND;
            case 4 -> Row.MONSTER;
            case 8 -> Row.SUPPORT;
            default -> throw new JSONException("Unsupported location");
        };
        return new Zone(Side.values()[a.getInt(start)], row, a.getInt(start + 2));
    }

    private static Card card(JSONArray a, JSONObject names) throws JSONException {
        int code = a.getInt(3);
        if (code == 0) return Card.HIDDEN;
        int type = a.getInt(4), position = a.getInt(8);
        boolean monster = (type & 1) != 0;
        String kind = monster ? ((type & 32) != 0 ? "Effect" : "Normal") + " · Lv " + a.getInt(5)
                : (type & 4) != 0 ? "Trap" : "Spell";
        String stats = monster ? a.getInt(6) + " / " + a.getInt(7) : "";
        String pose = switch (position) {
            case 0 -> "";
            case 1 -> "Attack";
            case 4 -> "Defense";
            case 5 -> "Face up";
            default -> "Set";
        };
        return new Card(names.getString(Integer.toString(code)), kind, stats, pose,
                (position & 10) != 0, Mark.values()[code % Mark.values().length]);
    }

    static Board decode(JSONObject state, JSONObject names) throws JSONException {
        var hand = new ArrayList<Card>();
        var field = new HashMap<Zone, Card>();
        JSONArray cards = state.getJSONArray("cards");
        for (int i = 0; i < cards.length(); i++) {
            JSONArray entry = cards.getJSONArray(i);
            Zone slot = zone(entry, 0);
            Card value = card(entry, names);
            if (slot.row() == Row.HAND) hand.add(slot.index(), value);
            else field.put(slot, value);
        }
        var choices = new ArrayList<Choice>();
        JSONArray options = state.getJSONArray("choices");
        for (int i = 0; i < options.length(); i++) {
            JSONArray entry = options.getJSONArray(i);
            Zone slot = entry.length() == 2 ? null : zone(entry, 2);
            choices.add(new Choice(entry.getString(0), entry.getString(1), slot));
        }
        // Keep phase changes reachable above the per-card action list.
        choices.sort((a, b) -> Boolean.compare(a.zone() != null, b.zone() != null));
        JSONArray players = state.getJSONArray("players");
        String result = switch (state.getInt("winner")) {
            case -1 -> null;
            case 0 -> "Victory";
            case 1 -> "Defeat";
            case 2 -> "Draw";
            default -> throw new JSONException("Invalid winner");
        };
        return new Board(state.getInt("turn"), Side.values()[state.getInt("active")],
                state.getString("phase"), player(players.getJSONArray(0)), player(players.getJSONArray(1)),
                hand, field, state.getString("prompt"), choices, result);
    }
}
