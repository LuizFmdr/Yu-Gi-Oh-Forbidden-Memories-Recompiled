#pragma once

#include "duel.h"
#include <optional>

namespace tcg2005 {
using ChoiceId = uint64_t;

struct Zone {
    uint8_t player;
    uint8_t location;
    uint32_t sequence; // zero-based within this player's zone
};

struct CardView {
    uint32_t code = 0; // zero for hidden cards and empty slots
    uint32_t position = 0; // on the field, zero means empty
    uint32_t type = 0;
    uint32_t level = 0;
    int32_t attack = 0;
    int32_t defense = 0;
};

struct PlayerView {
    int32_t lp = 0;
    uint32_t deckCount = 0, fusionCount = 0, banishedCount = 0;
    std::vector<CardView> hand, graveyard, fusion, banished;
    // Only the cards offered for this decision, never the whole deck.
    std::unordered_map<uint32_t, CardView> search;
    CardView fieldSpell;
    std::array<CardView, 5> monsters{}, spells{};
};

enum class Action {
    Summon, SpecialSummon, Reposition, SetMonster, SetSpellTrap, Activate, Pass,
    BattlePhase, MainPhase2, EndTurn, ShuffleHand, Place, Position, Attack,
    Target, Tribute, Discard, Cancel, Material, Undo, Finish, Yes, No, Option
};

struct Choice {
    ChoiceId id;
    Action action;
    std::string label;
    std::optional<Zone> zone;
    uint8_t position = 0; // POS_* for Action::Position
};

struct Result {
    uint8_t winner; // 0 or 1, 2 for a draw
    uint8_t reason;
};

struct BoardView {
    uint8_t viewer = 0, turnPlayer = 0;
    uint32_t turn = 0;
    uint16_t phase = 0; // PHASE_*
    std::array<PlayerView, 2> players;
    std::optional<uint8_t> actor; // can differ from turnPlayer during a chain
    std::vector<Choice> choices; // only present for the actor
    std::optional<Result> result;

    const CardView& card(Zone zone) const;
};

// Keep catalog alive for the session. Construction and each accepted submission
// run until the next decision or MSG_WIN. Engine/protocol errors throw.
class Controller {
public:
    Controller(const Catalog& catalog, const std::string& scripts, const Deck& first,
               const Deck& second, uint64_t seed);
    BoardView view(uint8_t viewer) const;
    bool submit(uint8_t player, ChoiceId id);
private:
    Duel duel;
    BoardView board;
    std::vector<Message> responses;
    void advance();
    void readField();
};
}  // namespace tcg2005
