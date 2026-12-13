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
        case LOCATION_DECK: return "Deck";
        case LOCATION_REMOVED: name = "banished"; break;
        case LOCATION_HAND: name = "hand"; break;
        case LOCATION_MZONE: name = "monster"; break;
        case LOCATION_SZONE:
            if (zone.sequence == 5) return "Field Spell";
            name = "spell/trap";
            break;
        case LOCATION_EXTRA: name = "Fusion Deck"; break;
        case LOCATION_GRAVE: name = "Graveyard"; break;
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
        if (zone.player > 1 || !code) throw std::runtime_error("Invalid v11 card reference");
        if (zone.location == LOCATION_DECK) {
            if (zone.player != player || zone.sequence >= board.players[player].deckCount)
                throw std::runtime_error("Unexpected deck search");
            if (format == Format::WithPosition) in.word();
            decision.searches.emplace_back(zone, code);
            return zone;
        }
        const auto& card = board.card(zone);
        if (card.code != code) throw std::runtime_error("Prompt disagrees with field query");
        if (format == Format::WithPosition) {
            auto pos = in.word();
            if ((zone.location == LOCATION_MZONE || zone.location == LOCATION_SZONE) &&
                pos != card.position)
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
                if (zone.player != player || (action != Action::Activate && action != Action::SpecialSummon &&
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
        if (available & ~0x3f1f3f1fu) throw std::runtime_error("Unsupported placement mask");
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
        const bool toggle = type == MSG_SELECT_UNSELECT_CARD;
        const bool finishable = toggle && in.flag();
        const bool cancelable = in.flag();
        const auto min = in.word(), max = in.word(), count = in.word();
        if (min > max || (!toggle && max > 2) || count > 256)
            throw std::runtime_error("Unsupported card selection range");
        const bool tribute = type == MSG_SELECT_TRIBUTE;
        std::vector<Zone> zones;
        std::vector<unsigned> values;
        for (uint32_t i = 0; i < count; ++i) {
            zones.push_back(reference(tribute ? Format::Standard : Format::WithPosition));
            values.push_back(tribute ? in.byte() : 1);
            if (!values.back()) throw std::runtime_error("Invalid tribute value");
        }
        // Core uses the interactive toggle prompt both for Fusion Materials
        // and when the monster row is full during a Tribute Summon.
        bool fullRow = toggle && board.phase != PHASE_END && max <= 2;
        for (const auto& c : board.players[player].monsters) fullRow &= c.position != 0;
        for (uint32_t i = 0; i < count; ++i) {
            auto zone = zones[i];
            bool discard = !tribute && board.phase == PHASE_END && zone.location == LOCATION_HAND;
            auto action = tribute || fullRow ? Action::Tribute : toggle ? Action::Material :
                          discard ? Action::Discard : Action::Target;
            std::string label = action == Action::Tribute ? "Tribute" : toggle ? "Material" :
                                discard ? "Discard" : zone.location == LOCATION_EXTRA ? "Fusion Summon" : "Target";
            if (toggle) {
                add(action, label, words({1, i}), zone);
                continue;
            }
            if (max && values[i] >= min) add(action, label, words({0, 1, i}), zone);
            if (max >= 2) {
                for (uint32_t j = i + 1; j < count; ++j)
                    if (values[i] + values[j] >= min)
                        add(action, label + " " + slot(zone) + " +", words({0, 2, i, j}), zones[j]);
            }
        }
        if (toggle) {
            auto selected = in.word();
            for (uint32_t i = 0; i < selected; ++i) {
                auto zone = reference(Format::WithPosition);
                add(Action::Undo, "Deselect", words({1, count + i}), zone);
            }
        }
        if (finishable) add(Action::Finish, "Finish", words({UINT32_MAX}));
        else if (cancelable) add(Action::Cancel, "Cancel", words({UINT32_MAX}));
    }

    void options(bool number) {
        auto count = in.byte();
        for (uint32_t i = 0; i < count; ++i) {
            auto value = in.read<uint64_t>();
            auto label = number ? "Declare " + std::to_string(value)
                                : "Option " + std::to_string(i + 1);
            add(Action::Option, label, words({i}));
        }
    }

    void declare(bool race) {
        if (in.byte() != 1) throw std::runtime_error("Multiple declarations requested");
        auto mask = race ? in.read<uint64_t>() : in.word();
        constexpr const char* types[] = {"Warrior", "Spellcaster", "Fairy", "Fiend", "Zombie",
            "Machine", "Aqua", "Pyro", "Rock", "Winged Beast", "Plant", "Insect", "Thunder",
            "Dragon", "Beast", "Beast-Warrior", "Dinosaur", "Fish", "Sea Serpent", "Reptile"};
        constexpr const char* attributes[] = {"Earth", "Water", "Fire", "Wind", "Light", "Dark"};
        for (int i = 0; i < (race ? 20 : 6); ++i) {
            if (!(mask & (1u << i))) continue;
            add(Action::Option, std::string("Declare ") + (race ? types[i] : attributes[i]),
                race ? words({1u << i, 0}) : words({1u << i}));
        }
    }

    void confirm(bool effect) {
        std::optional<Zone> source;
        if (effect) source = reference(Format::WithPosition);
        in.read<uint64_t>(); // Core description id
        add(Action::Yes, effect ? "Use effect" : "Yes", words({1}), source);
        add(Action::No, "No", words({0}));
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
            case MSG_SELECT_OPTION: options(false); break;
            case MSG_ANNOUNCE_NUMBER: options(true); break;
            case MSG_ANNOUNCE_ATTRIB: declare(false); break;
            case MSG_ANNOUNCE_RACE: declare(true); break;
            case MSG_SELECT_YESNO: confirm(false); break;
            case MSG_SELECT_EFFECTYN: confirm(true); break;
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
