package dev.tcg2005.board;

import java.util.ArrayList;
import java.util.Collections;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Objects;

/** One player's immutable, already filtered view of one decision. Indices start at zero. */
public record Board(int turn, Side active, String phase, Player you, Player rival,
                    List<Card> hand, Map<Zone, Card> field, String prompt,
                    List<Choice> choices, String result) {
    public enum Side { YOU, RIVAL }
    public enum Row { HAND, MONSTER, SUPPORT }

    public record Player(int lp, int deck, int hand, int grave, int banished, int fusion) {}

    public record Zone(Side side, Row row, int index) {
        public Zone {
            if (index < 0 || (row != Row.HAND && index >= 5)
                    || (row == Row.HAND && side != Side.YOU)) {
                throw new IllegalArgumentException("Invalid visible zone");
            }
        }

        public String label() {
            String kind = switch (row) {
                case HAND -> "Hand";
                case MONSTER -> "Monster";
                case SUPPORT -> "Spell/Trap";
            };
            return (side == Side.RIVAL ? "Rival " : "") + kind + " " + (index + 1);
        }
    }

    public enum Mark { STAR, WING, WAVE, SUN, FLAME, PEAK, BOLT }

    /** A face-down card can still have an identity visible to its owner. */
    public record Card(String name, String type, String stats, String position, boolean faceDown, Mark mark) {
        public Card(String name, String type, String stats, String position, boolean faceDown) {
            this(name, type, stats, position, faceDown, Mark.STAR);
        }

        public static final Card HIDDEN = new Card("Concealed", "", "", "Face down", true);
    }

    /** zone may be null, including for position, timing and phase choices. */
    public record Choice(String id, String label, Zone zone) {}

    public Board {
        hand = Collections.unmodifiableList(new ArrayList<>(hand));
        choices = Collections.unmodifiableList(new ArrayList<>(choices));
        if (hand.size() != you.hand() || (result != null && !choices.isEmpty())) {
            throw new IllegalArgumentException("Inconsistent board snapshot");
        }
        Map<Zone, Card> visible = new HashMap<>();
        field.forEach((zone, card) -> {
            if (zone.row == Row.HAND) throw new IllegalArgumentException("Hand in field");
            visible.put(zone, zone.side == Side.RIVAL && card.faceDown ? Card.HIDDEN : card);
        });
        field = Collections.unmodifiableMap(visible);
        var ids = new HashSet<String>();
        for (Choice choice : choices) {
            if (!ids.add(Objects.requireNonNull(choice.id))
                    || (choice.zone != null && choice.zone.row == Row.HAND
                    && choice.zone.index >= hand.size())) {
                throw new IllegalArgumentException("Invalid choice");
            }
        }
    }

    public Card at(Zone zone) {
        return zone.row() == Row.HAND ? hand.get(zone.index()) : field.get(zone);
    }
}
