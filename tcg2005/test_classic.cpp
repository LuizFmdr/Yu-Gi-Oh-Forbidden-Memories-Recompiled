#include "classic.h"
#include "cpu.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <stdexcept>

using namespace tcg2005;

namespace {
using Keys = std::array<int, 80>;
void check(bool ok, const std::string& why) {
    if (!ok) throw std::runtime_error(why);
}

void action(TcgMatch* game, TcgFrame& frame, const char* move, const char* card = "") {
    for (int i = 0; i < frame.choices; ++i) {
        check(tcg_show(game, i, -1, &frame), frame.action);
        if (std::strstr(frame.action, move) && std::strstr(frame.action, card)) {
            check(tcg_play(game, frame.choice, &frame), frame.action);
            return;
        }
    }
    throw std::runtime_error(std::string("Expected ") + move + " " + card + " got " + frame.action);
}

void chooseCard(TcgMatch* game, TcgFrame& frame, const char* name, const char* move) {
    action(game, frame, "Choose action", name);
    check(frame.submenu && frame.highlight >= 0, "Lost the selected hand card");
    for (int i = 0; i < frame.choices; ++i) {
        check(tcg_show(game, i, -1, &frame), frame.action);
        for (const auto& line : frame.options) {
            if (line[0] == '>' && std::strstr(line, move)) {
                check(tcg_play(game, frame.choice, &frame), frame.action);
                return;
            }
        }
    }
    throw std::runtime_error(std::string("Missing action: ") + move);
}

void opening(const char* root, Keys keys) {
    const auto poly = std::find(keys.begin(), keys.begin() + 40, -24094653);
    check(poly != keys.begin() + 40, "Starter lacks Polymerization");
    std::iter_swap(keys.begin() + 5, poly);
    TcgFrame frame{};
    std::unique_ptr<TcgMatch, decltype(&tcg_close)> match(tcg_start(root, keys.data(), 22, nullptr, &frame), tcg_close);
    auto* game = match.get();
    check(game != nullptr, frame.action);
    check(frame.hand_size[0] == 6 && frame.hand_size[1] == 5 && frame.deck[0] == 34, "First draw");
    check(frame.hand[5].code == 24094653 && frame.hand[0].present,
          "Sixth card not accessible");
    auto old = frame.choice;
    check(tcg_inspect(game, 5, &frame) && std::strstr(frame.status, "Polymerization") &&
          std::strstr(frame.action, "Fusion Summon") && frame.choice == old, "Inspect changed pending move");
    action(game, frame, "Choose action", "Avian");
    check(frame.submenu && frame.choices == 2 && frame.hand_size[0] == 6 &&
          std::strstr(frame.options[0], ">  Attack") && std::strstr(frame.options[1], "Defense"),
          "Position menu must precede placing a monster");
    check(tcg_show(game, 1, -1, &frame) && tcg_back(game, &frame) &&
          frame.highlight == 0 && frame.grouped && frame.hand_size[0] == 6 && frame.choice == old,
          "Back should recover the same decision without spending a summon");
    chooseCard(game, frame, "Avian", "Attack");
    check(frame.placing && frame.field_row == 2 && frame.field_col == 0, "Missing monster cursor");
    check(!tcg_play(game, old, &frame), "Accepted a stale choice");
    action(game, frame, "Place", "monster 1");
    check(frame.field[0][0].code == 21844576 && !frame.field[0][0].face_down &&
          !frame.field[0][0].defense_position, "Expected face-up Attack");
    chooseCard(game, frame, "Polymerization", "Activate");
    check(frame.placing && frame.field_row == 3, "Missing Spell/Trap cursor");
    action(game, frame, "Place", "spell/trap");
    action(game, frame, "Fusion Summon", "Flame Wingman");
    action(game, frame, "Material", "Avian");
    action(game, frame, "Material", "Burstinatrix");
    action(game, frame, "Place", "monster 1");
    action(game, frame, "Face-up attack");
    check(frame.field[0][0].code == 35809262 && frame.grave[0] == 3, "Fusion failed");
    check(frame.spells[0] == 1 && frame.fusions[0] == 1, "Missing campaign rank data");
    action(game, frame, "End turn");
    check(frame.cpu && frame.turn == 2, "CPU turn");
    check(tcg_play(game, 0, &frame), frame.action);
    match.reset(tcg_start(root, keys.data(), 22, nullptr, &frame));
    check(match != nullptr, frame.action);
    chooseCard(match.get(), frame, "Avian", "Defense");
    check(frame.placing && frame.choices == 5, "Set must offer empty zones");
    check(tcg_show(match.get(), 3, -1, &frame) && frame.field_row == 2 && frame.field_col == 3,
          "D-pad did not move the placement cursor");
    check(tcg_play(match.get(), frame.choice, &frame), frame.action);
    const auto& set = frame.field[0][3];
    check(set.code == 21844576 && set.face_down && set.defense_position &&
          frame.hand_size[0] == 5 && frame.sets[0] == 1 && !frame.placing, "Expected face-down Defense");
    std::cout << "Card menu, cancel, attack, defense and zone selection passed.\n";
    // Identical cards in adjacent slots must still be two selectable cards.
    auto duplicates = keys;
    auto second = std::find(duplicates.begin() + 6, duplicates.begin() + 40, -21844576);
    check(second != duplicates.begin() + 40, "Need a second Avian in the starter");
    std::iter_swap(second, duplicates.begin() + 1);
    match.reset(tcg_start(root, duplicates.data(), 22, nullptr, &frame));
    check(match != nullptr, frame.action);
    check(frame.highlight == 0 && frame.grouped, "Opening monster missing");
    check(tcg_show(match.get(), frame.cursor + 1, -1, &frame) && frame.highlight == 1 &&
          frame.hand[1].code == 21844576 && frame.grouped, "Duplicate hand cards collapsed");
    check(tcg_play(match.get(), frame.choice, &frame) && frame.highlight == 1 && frame.submenu,
          "Second copy lost its highlight");
    check(tcg_inspect(match.get(), 0, &frame) && tcg_show(match.get(), frame.cursor, -1, &frame) &&
          tcg_back(match.get(), &frame) && frame.highlight == 1, "Wrong card after inspection and back");
    TcgCollection chest{};
    chest.codes[chest.count++] = 1641882; // Fusionist
    match.reset(tcg_start(root, keys.data(), 22, &chest, &frame));
    check(match != nullptr, frame.action);
    bool sawOwned = false, sawStarter = false;
    for (int i = 0; i < 16; ++i) {
        check(tcg_inspect(match.get(), i, &frame), frame.action);
        sawOwned |= std::strstr(frame.status, "Fusionist") != nullptr;
        sawStarter |= std::strstr(frame.status, "Flame Wingman") != nullptr;
        check(!std::strstr(frame.status, "Rival hand"), "Inspection exposed a hidden hand");
    }
    check(sawOwned && sawStarter && frame.deck[0] == 34, "Fusion collection consumed a Main Deck slot");
    chest.codes[0] = 21844576;
    check(!tcg_start(root, keys.data(), 22, &chest, &frame), "Main Deck monster in Fusion Deck");
    keys[0] = 9999;
    check(!tcg_start(root, keys.data(), 22, nullptr, &frame) && frame.winner == -1, "Unmapped deck accepted");
    std::cout << "Classic six-card hand, inspection, summon, Fusion, CPU, stale input and unmapped deck passed.\n";
}

void simulate(const std::string& root, const std::vector<Keys>& pairs) {
    Catalog catalog(root + "/duel.tsv");
    std::ifstream in(root + "/cards.tsv");
    std::unordered_map<int, uint32_t> disc;
    uint32_t code;
    int id;
    std::string name;
    while (in >> id >> code && std::getline(in, name)) if (id) disc[id] = code;
    unsigned games = 0;
    for (unsigned i = 0; i < pairs.size(); ++i) {
        for (unsigned seed = 1; seed <= 4; ++seed) {
            Deck decks[2];
            for (int j = 0; j < 80; ++j) {
                int key = pairs[i][j];
                decks[j / 40].main.push_back(key > 0 ? disc.at(key) : -key);
            }
            std::mt19937 rng(seed * 100 + i);
            for (auto& deck : decks) {
                std::shuffle(deck.main.begin(), deck.main.end(), rng);
                if (std::count(deck.main.begin(), deck.main.end(), 24094653)) deck.fusion = {35809262};
            }
            Controller game(catalog, root + "/scripts", decks[0], decks[1], seed);
            for (int j = 0; j <= 1024; ++j) {
                auto v = game.view(0);
                if (v.result) break;
                if (v.actor == 1) v = game.view(1);
                auto next = chooseCpu(v);
                try {
                    check(j < 1024 && game.submit(v.viewer, next), "Invalid or stalled game");
                } catch (const std::exception& e) {
                    std::cerr << "Opponent " << i+1 << " seed " << seed << " turn " << v.turn << " action ";
                    for (const auto& c : v.choices) if (c.id == next) std::cerr << c.label << " ";
                    throw;
                }
            }
            ++games;
        }
    }
    std::cout << games << " seeded campaign duels finished, including mirror matches.\n";
}
}

int main(int argc, char** argv) {
    try {
        check(argc == 3, "Usage: classic-test folder campaign-decks.tsv");
        std::ifstream input(argv[2]);
        std::string name;
        Keys keys{};
        std::vector<Keys> pairs;
        while (input >> name) {
            int start = name == "starter" ? 0 : 40;
            for (int i = 0; i < 40; ++i) check(bool(input >> keys[start + i]), "Incomplete deck");
            if (start) pairs.push_back(keys);
        }
        check(pairs.size() == 38, "Missing opponents");
        std::copy_n(keys.begin(), 40, keys.begin() + 40);
        pairs.push_back(keys);
        opening(argv[1], pairs.front());
        simulate(argv[1], pairs);
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
