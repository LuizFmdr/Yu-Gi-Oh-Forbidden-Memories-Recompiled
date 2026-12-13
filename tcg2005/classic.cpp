#include "classic.h"
#include "cpu.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <stdexcept>

using namespace tcg2005;

namespace {
const char* phase(uint16_t value) {
    switch (value) {
        case PHASE_DRAW: return "Draw";
        case PHASE_STANDBY: return "Standby";
        case PHASE_MAIN1: return "Main 1";
        case PHASE_MAIN2: return "Main 2";
        case PHASE_END: return "End";
        case PHASE_DAMAGE:
        case PHASE_DAMAGE_CAL: return "Damage";
        default: return "Battle";
    }
}

int fail(TcgFrame& frame, const std::exception& error) {
    if (std::getenv("MEMORIES_TRACE_GAMEPLAY")) std::fprintf(stderr, "tcg2005 error: %s\n", error.what());
    frame = {};
    frame.winner = -1;
    std::snprintf(frame.status, sizeof(frame.status), "Duel paused    X  Return to Build Deck");
    std::snprintf(frame.action, sizeof(frame.action), "%s", error.what());
    return 0;
}
}

struct TcgMatch {
    Catalog pool;
    std::unordered_map<uint32_t, std::string> names;
    std::unordered_map<uint32_t, int> art;
    std::unique_ptr<Controller> game;
    struct Stats { int sets = 0, spells = 0, traps = 0, fusions = 0; } stats[2];
    std::unordered_map<uint32_t, std::string> effects;

    TcgMatch(const std::string& root, const int keys[80], uint64_t seed,
             const TcgCollection* collection)
        : pool(root + "/duel.tsv") {
        std::ifstream input(root + "/cards.tsv");
        std::unordered_map<int, uint32_t> disc;
        int id;
        uint32_t code;
        std::string name;
        while (input >> id >> code && input.get() == '\t' && std::getline(input, name)) {
            if (id) disc.emplace(id, code);
            names.emplace(code, name);
        }
        if (!input.eof() || names.empty()) throw std::runtime_error("Missing or invalid campaign card table");
        for (uint32_t i = 73915052; i <= 73915055; ++i) names.emplace(i, "Sheep Token");
        std::ifstream details(root + "/effects.tsv");
        while (details >> code && details.get() == '\t' && std::getline(details, name))
            effects.emplace(code, name);
        Deck decks[2];
        for (int i = 0; i < 80; ++i) {
            auto it = disc.find(keys[i]);
            if (keys[i] >= 0 && it == disc.end())
                throw std::invalid_argument("Outside 2005 pool: card #" + std::to_string(keys[i]));
            code = keys[i] < 0 ? 0u - uint32_t(keys[i]) : it->second;
            decks[i / 40].main.push_back(code);
            art.emplace(code, i);
        }
        // Owned Fusions never consume a Main Deck slot. The starter
        // includes one Wingman with Polymerization, even in a fresh save.
        if (collection) {
            if (collection->count > 3 * TCG_FUSIONS) throw std::invalid_argument("Invalid Fusion Deck");
            decks[0].fusion.assign(collection->codes, collection->codes + collection->count);
            if (collection->mirror) decks[1].fusion = decks[0].fusion;
        }
        for (auto& deck : decks)
            if (std::count(deck.main.begin(), deck.main.end(), 24094653) &&
                !std::count(deck.fusion.begin(), deck.fusion.end(), 35809262))
                deck.fusion.push_back(35809262);
        game = std::make_unique<Controller>(pool, root + "/scripts", decks[0], decks[1], seed);
    }

    TcgCard card(const CardView& c) const {
        if (!c.position && !c.code) return {};
        // No identity crosses the boundary for a set opposing card. Tokens
        // and Fusion cards have no thumbnail among the 80 Main Deck slots.
        uint32_t source = c.code;
        if (source >= 73915052 && source <= 73915055) source = 73915051; // Scapegoat
        if (source == 35809262) source = 21844576; // Avian
        auto entry = art.find(source);
        return {1, entry == art.end() ? 0 : entry->second, bool(c.position & POS_FACEDOWN),
                bool(c.position & POS_DEFENSE), c.attack, c.defense, c.code};
    }

    std::string describe(const CardView& c) const {
        if (!c.code) return "Face down";
        auto name = names.find(c.code);
        std::string label = name == names.end() ? "Token" : name->second;
        if (c.type & TYPE_MONSTER)
            label += "   " + std::to_string(c.attack) + "/" + std::to_string(c.defense);
        return label;
    }

    void inspect(int index, TcgFrame& out) const {
        const auto v = game->view(0);
        struct Item { std::string location; CardView card; std::string text; };
        std::vector<Item> items;
        for (int i = 0; i < 2; ++i) {
            const auto& p = v.players[i];
            std::string side = i ? "Rival " : "Your ";
            auto add = [&](const auto& row, const char* kind) {
                for (size_t j = 0; j < row.size(); ++j) {
                    const auto& c = row[j];
                    if (!c.position && !c.code) continue;
                    std::string location = side + kind + " " + std::to_string(j + 1);
                    auto effect = effects.find(c.code);
                    if (effect == effects.end()) {
                        items.push_back({location, c, "Left/Right   Browse cards       Triangle   Return"});
                        continue;
                    }
                    // Fit the original narrow dialogue frame. Scrolling past
                    // the last line advances to the next card.
                    std::string text = effect->second;
                    while (text.size() > 62) {
                        auto cut = text.rfind(' ', 58);
                        if (cut == std::string::npos || !cut) break;
                        items.push_back({location, c, text.substr(0, cut) + " ..."});
                        text.erase(0, cut + 1);
                    }
                    items.push_back({location, c, text});
                }
            };
            add(p.monsters, "monster");
            add(p.spells, "spell/trap");
            add(std::array<CardView, 1>{p.fieldSpell}, "Field Spell");
            add(p.graveyard, "GY");
            add(p.banished, "banished");
            if (!i) {
                add(p.hand, "hand");
                add(p.fusion, "Fusion");
            }
        }
        if (items.empty()) throw std::runtime_error("No visible cards");
        int count = static_cast<int>(items.size());
        index = (index % count + count) % count;
        const auto& item = items[index];
        std::snprintf(out.status, sizeof(out.status), "%d/%d   %s   %s", index+1, count,
                      item.location.c_str(), describe(item.card).c_str());
        std::snprintf(out.action, sizeof(out.action), "%s", item.text.c_str());
    }

    bool submit(uint64_t id) {
        auto view = game->view(0);
        if (!id && view.actor == 1) {
            view = game->view(1);
            id = chooseCpu(view);
        }
        for (const auto& choice : view.choices) {
            if (choice.id != id) continue;
            if (!game->submit(view.viewer, id)) return false;
            auto& stat = stats[view.viewer];
            if (choice.action == Action::SetMonster || choice.action == Action::SetSpellTrap)
                ++stat.sets;
            if (choice.action == Action::Activate && choice.zone) {
                auto type = view.card(*choice.zone).type;
                if (type & TYPE_TRAP) ++stat.traps;
                if (type & TYPE_SPELL) ++stat.spells;
            }
            if (choice.zone && choice.zone->location == LOCATION_EXTRA &&
                choice.action == Action::Target) ++stat.fusions;
            return true;
        }
        return false;
    }

    void show(int cursor, int page, TcgFrame& out) const {
        auto v = game->view(0);
        out = {};
        out.turn = v.turn;
        out.turn_player = v.turnPlayer;
        out.winner = v.result ? v.result->winner : -1;
        out.reason = v.result ? v.result->reason : 0;
        out.cpu = v.actor == 1;
        out.highlight = out.pass = -1;
        for (size_t i = 0; i < v.choices.size(); ++i) {
            auto a = v.choices[i].action;
            if (a == Action::Cancel || a == Action::Pass || a == Action::EndTurn ||
                a == Action::No) out.pass = i;
        }
        for (int i = 0; i < 2; ++i) {
            const auto& p = v.players[i];
            out.sets[i] = stats[i].sets;
            out.spells[i] = stats[i].spells;
            out.traps[i] = stats[i].traps;
            out.fusions[i] = stats[i].fusions;
            out.lp[i] = p.lp;
            out.deck[i] = p.deckCount;
            out.hand_size[i] = p.hand.size();
            out.grave[i] = p.graveyard.size();
            for (int j = 0; j < 5; ++j) {
                out.field[i][j] = card(p.monsters[j]);
                out.field[i][5+j] = card(p.spells[j]);
            }
        }
        out.choices = v.choices.size();
        std::string label = out.cpu ? "Opponent is thinking..." : "";
        if (out.choices) {
            const auto& pick = v.choices.at(cursor);
            out.choice = pick.id;
            label = std::to_string(cursor + 1) + "/" + std::to_string(out.choices) + "   " + pick.label;
            if (pick.zone) {
                auto z = *pick.zone;
                if (z.location == LOCATION_HAND && !z.player) {
                    out.highlight = z.sequence;
                    if (page < 0) page = out.highlight / TCG_HAND_PAGE;
                }
                const auto& c = v.card(z);
                if (c.code) label += "   " + describe(c);
            }
        }
        int pages = std::max(1, (out.hand_size[0] + TCG_HAND_PAGE - 1) / TCG_HAND_PAGE);
        out.hand_start = (page < 0 ? 0 : page % pages) * TCG_HAND_PAGE;
        for (int i = 0; i < TCG_HAND_PAGE && i + out.hand_start < out.hand_size[0]; ++i)
            out.hand[i] = card(v.players[0].hand[i + out.hand_start]);
        std::snprintf(out.status, sizeof(out.status), "Turn %d  %s  %s    Hand %d/%d    GY %d/%d    %s",
                      out.turn, out.turn_player ? "Rival" : "You", phase(v.phase),
                      out.hand_size[0], out.hand_size[1], out.grave[0], out.grave[1],
                      out.cpu ? "" : "X OK   Triangle View");
        std::snprintf(out.action, sizeof(out.action), "%s", label.c_str());
    }
};

TcgMatch* tcg_start(const char* folder, const int keys[80], uint64_t seed,
                    const TcgCollection* collection, TcgFrame* frame) {
    try {
        auto match = std::make_unique<TcgMatch>(folder, keys, seed, collection);
        match->show(0, -1, *frame);
        return match.release();
    } catch (const std::exception& e) {
        fail(*frame, e);
        return nullptr;
    }
}

int tcg_show(TcgMatch* match, int cursor, int page, TcgFrame* frame) {
    try {
        match->show(cursor, page, *frame);
        return 1;
    } catch (const std::exception& e) { return fail(*frame, e); }
}

int tcg_inspect(TcgMatch* match, int index, TcgFrame* frame) {
    try {
        match->inspect(index, *frame);
        return 1;
    } catch (const std::exception& e) { return fail(*frame, e); }
}

int tcg_play(TcgMatch* match, uint64_t id, TcgFrame* frame) {
    try {
        if (!match->submit(id)) return 0;
        match->show(0, -1, *frame);
        return 1;
    } catch (const std::exception& e) { return fail(*frame, e); }
}

void tcg_close(TcgMatch* match) { delete match; }
