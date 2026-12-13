#include "controller_protocol.h"
#include <algorithm>
#include <atomic>
#include <utility>

namespace tcg2005 {
using protocol::Reader;

const CardView& BoardView::card(Zone zone) const {
    const auto& player = players.at(zone.player);
    switch (zone.location) {
        case LOCATION_DECK: return player.search.at(zone.sequence);
        case LOCATION_REMOVED: return player.banished.at(zone.sequence);
        case LOCATION_HAND: return player.hand.at(zone.sequence);
        case LOCATION_MZONE: return player.monsters.at(zone.sequence);
        case LOCATION_EXTRA: return player.fusion.at(zone.sequence);
        case LOCATION_SZONE: return zone.sequence == 5 ? player.fieldSpell : player.spells.at(zone.sequence);
        case LOCATION_GRAVE: return player.graveyard.at(zone.sequence);
        default: throw std::invalid_argument("Invalid card location");
    }
}

Controller::Controller(const Catalog& catalog, const std::string& scripts, const Deck& first,
                       const Deck& second, uint64_t seed)
    : duel(catalog, scripts, first, second, seed) {
    advance();
}

BoardView Controller::view(uint8_t viewer) const {
    if (viewer > 1) throw std::invalid_argument("Invalid viewer");
    BoardView result = board;
    result.viewer = viewer;
    if (viewer != board.actor) result.choices.clear();
    auto& opponent = result.players[1 - viewer];
    opponent.fusion.clear();
    opponent.search.clear();
    for (auto& c : opponent.banished)
        if (c.position & POS_FACEDOWN) c = CardView{0, c.position};
    if (opponent.fieldSpell.position & POS_FACEDOWN)
        opponent.fieldSpell = CardView{0, opponent.fieldSpell.position};
    std::fill(opponent.hand.begin(), opponent.hand.end(), CardView{});
    for (auto* row : {&opponent.monsters, &opponent.spells})
        for (auto& card : *row)
            if (card.position & POS_FACEDOWN) card = CardView{0, card.position};
    return result;
}

bool Controller::submit(uint8_t player, ChoiceId id) {
    if (player != board.actor) return false;
    for (size_t i = 0; i < board.choices.size(); ++i) {
        if (board.choices[i].id != id) continue;
        duel.answer(responses.at(i));
        board.actor.reset();
        board.choices.clear();
        responses.clear();
        advance();
        return true;
    }
    return false;
}

namespace {
CardView readCard(const Message& bytes, bool removed = false) {
    Reader in(bytes);
    // v11 query results are length-prefixed (tag, value) pairs in flag order.
    auto field = [&](uint32_t tag) {
        if (in.read<uint16_t>() != 8 || in.word() != tag)
            throw std::runtime_error("Invalid v11 card query");
        return in.word();
    };
    CardView card;
    card.code = field(QUERY_CODE);
    if (removed) card.position = field(QUERY_POSITION);
    card.type = field(QUERY_TYPE);
    card.level = field(QUERY_LEVEL);
    card.attack = static_cast<int32_t>(field(QUERY_ATTACK));
    card.defense = static_cast<int32_t>(field(QUERY_DEFENSE));
    // This pin appends QUERY_IS_PUBLIC even when it wasn't requested.
    if (in.read<uint16_t>() != 5 || in.word() != QUERY_IS_PUBLIC)
        throw std::runtime_error("Missing v11 visibility field");
    in.flag();
    if (in.read<uint16_t>() != 4 || in.word() != QUERY_END)
        throw std::runtime_error("Missing v11 query terminator");
    in.finish();
    return card;
}
}  // namespace

void Controller::readField() {
    auto bytes = duel.queryField();
    Reader in(bytes);
    in.word(); // duel options
    for (uint8_t p : {0, 1}) {
        auto& side = board.players[p];
        // Core can report a negative total after lethal damage.
        side.lp = std::max<int32_t>(0, in.read<int32_t>());
        // Core always serializes seven monster and eight spell slots. The
        // Field Spell is the sixth Spell/Trap slot under these rules.
        side.fieldSpell = {};
        side.search.clear();
        auto row = [&](auto& slots, uint8_t location, unsigned capacity) {
            slots = {};
            for (unsigned i = 0; i < capacity; ++i) {
                if (!in.flag()) continue;
                uint8_t pos = in.byte();
                // Spell/trap slots have a facing, not an attack/defense stance.
                if (location == LOCATION_SZONE ? (pos != POS_FACEUP && pos != POS_FACEDOWN)
                                               : (!pos || pos > 8 || (pos & (pos - 1))))
                    throw std::runtime_error("Invalid v11 field position");
                const bool field = location == LOCATION_SZONE && i == 5;
                if (in.word() || (!field && i >= slots.size()))
                    throw std::runtime_error("Unsupported field slot or overlay");
                auto& card = field ? side.fieldSpell : slots[i];
                card = readCard(duel.queryCard(p, location, i));
                card.position = pos;
            }
        };
        row(side.monsters, LOCATION_MZONE, 7);
        row(side.spells, LOCATION_SZONE, 8);
        side.deckCount = in.word();
        auto pile = [&](std::vector<CardView>& cards, uint8_t location) {
            uint32_t count = in.word();
            if (count != duel.count(p, location)) throw std::runtime_error("Invalid pile count");
            cards.clear();
            for (uint32_t i = 0; i < count; ++i)
                cards.push_back(readCard(duel.queryCard(p, location, i), location == LOCATION_REMOVED));
        };
        pile(side.hand, LOCATION_HAND);
        pile(side.graveyard, LOCATION_GRAVE);
        pile(side.banished, LOCATION_REMOVED);
        side.banishedCount = side.banished.size();
        pile(side.fusion, LOCATION_EXTRA);
        side.fusionCount = side.fusion.size();
        in.word(); // face-up extra count
    }
    for (auto links = in.word(); links; --links) {
        // Skip each packed chain record. Never forward its raw identifiers.
        in.word();
        in.byte(); in.byte(); in.word(); in.word();
        in.byte(); in.byte(); in.word(); in.read<uint64_t>();
    }
    in.finish();
}

void Controller::advance() {
    // A broken engine/script must not leave the caller in an endless pass loop.
    for (unsigned passes = 0; passes < 256; ++passes) {
        auto step = duel.advance();
        for (const auto& message : step.messages) {
            Reader in(message);
            switch (in.byte()) {
                case MSG_RETRY:
                    throw std::runtime_error("Core rejected controller response");
                case MSG_NEW_TURN:
                    board.turnPlayer = in.byte();
                    if (board.turnPlayer > 1) throw std::runtime_error("Invalid turn player");
                    ++board.turn;
                    break;
                case MSG_NEW_PHASE:
                    board.phase = in.read<uint16_t>();
                    if (!board.phase || board.phase > PHASE_END || (board.phase & (board.phase - 1)))
                        throw std::runtime_error("Invalid phase");
                    break;
                case MSG_WIN:
                    board.result = Result{in.byte(), in.byte()};
                    if (board.result->winner > 2) throw std::runtime_error("Invalid winner");
                    break;
                default:
                    continue; // animations and other notifications do not define state
            }
            in.finish();
        }
        readField();
        if (board.result) return;
        if (step.finished || step.messages.empty())
            throw std::runtime_error("Core stopped without a result or prompt");
        auto decision = protocol::decode(step.messages.back(), board);
        for (const auto& [zone, code] : decision.searches) {
            auto card = readCard(duel.queryCard(zone.player, LOCATION_DECK, zone.sequence));
            if (card.code != code) throw std::runtime_error("Search disagrees with deck query");
            board.players[zone.player].search.emplace(zone.sequence, card);
        }
        if (decision.emptyChain) {
            duel.answer(decision.responses.front());
            continue;
        }
        // A rematch in the same process must also reject late taps from this duel.
        static std::atomic<ChoiceId> nextId{1};
        for (auto& choice : decision.choices)
            choice.id = nextId.fetch_add(1, std::memory_order_relaxed);
        board.actor = decision.player;
        board.choices = std::move(decision.choices);
        responses = std::move(decision.responses);
        return;
    }
    throw std::runtime_error("Core stalled passing empty chain windows");
}
}  // namespace tcg2005
