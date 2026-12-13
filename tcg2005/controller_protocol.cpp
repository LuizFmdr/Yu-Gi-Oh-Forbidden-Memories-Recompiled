#include "controller_protocol.h"
#include <utility>

namespace tcg2005::protocol {
namespace {
static_assert(OCG_VERSION_MAJOR == 11, "Review the message layout before updating Core");

Message words(std::initializer_list<uint32_t> values) {
    Message data(values.size() * sizeof(uint32_t));
    std::memcpy(data.data(), values.begin(), data.size());
    return data;
}

std::string slot(Zone zone) {
    std::string name;
    switch (zone.location) {
        case LOCATION_HAND: name = "hand"; break;
        case LOCATION_MZONE: name = "monster"; break;
        case LOCATION_SZONE: name = "spell/trap"; break;
        default: throw std::runtime_error("Unsupported prompt location");
    }
    return name + " " + std::to_string(zone.sequence + 1);
}

enum class Format { Short, Standard, WithPosition };

class Decoder {
    Reader in;
    const BoardView& board;
    Decision decision{};
    uint8_t player;

    void add(Action action, std::string label, Message response,
             std::optional<Zone> zone = {}, uint8_t position = 0) {
        if (zone) label += " (" + slot(*zone) + ")";
        decision.choices.push_back({0, action, std::move(label), zone, position});
        decision.responses.push_back(std::move(response));
    }

    Zone reference(Format format) {
        const auto code = in.word();
        Zone zone{in.byte(), in.byte(), format == Format::Short ? in.byte() : in.word()};
        if (zone.player > 1 || !code ||
            (zone.location != LOCATION_HAND && zone.location != LOCATION_MZONE &&
             zone.location != LOCATION_SZONE))
            throw std::runtime_error("Invalid v11 card reference");
        const auto& side = board.players[zone.player];
        if (zone.sequence >= (zone.location == LOCATION_HAND ? side.hand.size() : 5)
            || board.card(zone).code != code)
            throw std::runtime_error("Prompt disagrees with field query");
        if (format == Format::WithPosition) {
            auto pos = in.word();
            if (zone.location != LOCATION_HAND && pos != board.card(zone).position)
                throw std::runtime_error("Prompt disagrees with position");
        }
        // Never include the prompt's passcode in a choice, even for a target.
        return zone;
    }

    void effect() {
        in.read<uint64_t>(); // description
        if (in.byte() > EFFECT_CLIENT_MODE_RESET)
            throw std::runtime_error("Invalid effect mode");
    }

    void commands(bool battle) {
        if (player != board.turnPlayer) throw std::runtime_error("Wrong command player");
        constexpr Action idle[] = {Action::Summon, Action::SpecialSummon, Action::Reposition,
                                   Action::SetMonster, Action::SetSpellTrap, Action::Activate};
        constexpr const char* labels[] = {"Normal Summon", "Special Summon", "Change position",
                                          "Set monster", "Set Spell/Trap", "Activate"};
        for (unsigned group = 0; group < (battle ? 2u : 6u); ++group) {
            Action action = battle ? (group ? Action::Attack : Action::Activate) : idle[group];
            auto count = in.word();
            if (count > 0x8000) throw std::runtime_error("Invalid command count");
            for (uint32_t i = 0; i < count; ++i) {
                bool shortRef = action == Action::Attack || action == Action::Reposition;
                auto zone = reference(shortRef ? Format::Short : Format::Standard);
                if (zone.player != player || (action != Action::Activate &&
                    zone.location != (shortRef ? LOCATION_MZONE : LOCATION_HAND)))
                    throw std::runtime_error("Unexpected command source");
                std::string label = battle ? "Activate" : labels[group];
                if (action == Action::Activate) effect();
                if (action == Action::Attack) label = in.flag() ? "Attack directly" : "Attack";
                add(action, label, words({(i << 16) | group}), zone);
            }
        }
        if (battle) {
            if (in.flag()) add(Action::MainPhase2, "Main Phase 2", words({2}));
            if (in.flag()) add(Action::EndTurn, "End turn", words({3}));
        } else {
            if (in.flag()) add(Action::BattlePhase, "Battle Phase", words({6}));
            if (in.flag()) add(Action::EndTurn, "End turn", words({7}));
            if (in.flag()) add(Action::ShuffleHand, "Shuffle hand", words({8}));
        }
    }

    void chain() {
        in.byte(); // special count
        bool forced = in.flag();
        in.word(); in.word(); // timing hints
        auto count = in.word();
        for (uint32_t i = 0; i < count; ++i) {
            auto zone = reference(Format::WithPosition);
            if (zone.player != player) throw std::runtime_error("Unexpected chain source");
            effect();
            add(Action::Activate, "Activate", words({i}), zone);
        }
        if (!forced) {
            add(Action::Pass, "Pass", words({UINT32_MAX}));
            decision.emptyChain = count == 0;
        }
    }

    void place() {
        if (in.byte() != 1) throw std::runtime_error("Unsupported placement count");
        // A clear bit means available. The low half belongs to the acting player.
        auto available = ~in.word();
        if (available & ~0x1f1f1f1fu) throw std::runtime_error("Unsupported placement mask");
        for (unsigned bit = 0; bit < 32; ++bit) {
            if (!(available & (1u << bit))) continue;
            uint8_t owner = bit < 16 ? player : 1 - player;
            uint8_t location = (bit & 8) ? LOCATION_SZONE : LOCATION_MZONE;
            uint8_t index = bit % 8;
            Zone zone{owner, location, index};
            if (board.card(zone).position) throw std::runtime_error("Occupied placement slot");
            add(Action::Place, "Place", {owner, location, index}, zone);
        }
    }

    void position() {
        if (!in.word()) throw std::runtime_error("Missing position card");
        uint8_t mask = in.byte();
        if (mask & ~0xf) throw std::runtime_error("Invalid position mask");
        constexpr const char* names[] = {"Face-up attack", "Face-down attack",
                                         "Face-up defense", "Face-down defense"};
        for (unsigned i = 0; i < 4; ++i)
            if (mask & (1u << i)) add(Action::Position, names[i], words({1u << i}), {}, 1u << i);
    }

    void select(uint8_t type) {
        // A full monster row uses SELECT_UNSELECT_CARD for the same one-tribute
        // summon. Its reply omits the list encoding word used by SELECT_CARD.
        bool toggle = type == MSG_SELECT_UNSELECT_CARD;
        if (toggle && in.flag()) throw std::runtime_error("Unsupported finishable selection");
        bool cancelable = in.flag();
        if (in.word() != 1 || in.word() != 1)
            throw std::runtime_error("Unsupported selection range (expected one card)");
        auto count = in.word();
        if (!count) throw std::runtime_error("Empty card selection");
        for (uint32_t i = 0; i < count; ++i) {
            auto zone = reference(type == MSG_SELECT_TRIBUTE ? Format::Standard : Format::WithPosition);
            bool tribute = type != MSG_SELECT_CARD;
            bool discard = !tribute && board.phase == PHASE_END;
            uint8_t owner = tribute || discard ? player : 1 - player;
            if (zone.player != owner || zone.location != (discard ? LOCATION_HAND : LOCATION_MZONE))
                throw std::runtime_error("Unsupported card selection");
            if (type == MSG_SELECT_TRIBUTE && !in.byte())
                throw std::runtime_error("Invalid tribute value");
            add(tribute ? Action::Tribute : discard ? Action::Discard : Action::Target,
                tribute ? "Tribute" : discard ? "Discard" : "Target",
                toggle ? words({1, i}) : words({0, 1, i}), zone);
        }
        if (toggle && in.word()) throw std::runtime_error("Unsupported deselection");
        if (cancelable) add(Action::Cancel, "Cancel", words({UINT32_MAX}));
    }

public:
    Decoder(const Message& prompt, const BoardView& board) : in(prompt), board(board) {}

    Decision run() {
        auto type = in.byte();
        player = decision.player = in.byte();
        if (player > 1) throw std::runtime_error("Invalid decision player");
        switch (type) {
            case MSG_SELECT_IDLECMD: commands(false); break;
            case MSG_SELECT_BATTLECMD: commands(true); break;
            case MSG_SELECT_CHAIN: chain(); break;
            case MSG_SELECT_PLACE: place(); break;
            case MSG_SELECT_POSITION: position(); break;
            case MSG_SELECT_CARD:
            case MSG_SELECT_TRIBUTE:
            case MSG_SELECT_UNSELECT_CARD: select(type); break;
            default: throw std::runtime_error("Unsupported v11 prompt " + std::to_string(type));
        }
        in.finish();
        if (decision.choices.empty()) throw std::runtime_error("No legal choices in prompt");
        return std::move(decision);
    }
};
}  // namespace

Decision decode(const Message& prompt, const BoardView& board) {
    return Decoder(prompt, board).run();
}
}  // namespace tcg2005::protocol
