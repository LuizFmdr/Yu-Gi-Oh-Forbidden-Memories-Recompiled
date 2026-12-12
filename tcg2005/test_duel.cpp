#include "duel.h"
#include <algorithm>
#include <cstring>
#include <iostream>
#include <stdexcept>

using namespace tcg2005;

namespace {
constexpr uint32_t avian = 21844576, sparkman = 20721928, cyber = 70095154;
constexpr uint32_t torrent = 53582587, wingman = 35809262;

void check(bool value, const std::string& message) {
    if (!value) throw std::runtime_error(message);
}

Deck fixture(Cards opening) {
    // Keep the first six fixed, fill to 40 with low-level Normal Monsters.
    for (auto code : {2311603, 2468169, 3134241, 3573512, 4042268, 4920010, 5265750,
                      5388481, 5434080, 5464695, 5818798, 7459013, 8508055, 8715625})
        for (int i = 0; i < 3 && opening.size() < 40; ++i) opening.push_back(code);
    return {opening, {}};
}

void testLimits(const Catalog& catalog) {
    for (Cards illegal : {Cards{55144522}, Cards{torrent, torrent}, Cards{70368879, 70368879, 70368879},
                          Cards{76812113, 91932350, 27927359, 54415063},
                          Cards{wingman}, Cards{10000000}}) {
        try {
            catalog.validate(fixture(illegal));
            throw std::runtime_error("Accepted illegal deck with " + std::to_string(illegal[0]));
        } catch (const std::invalid_argument&) {}
    }
    Deck deck = fixture({torrent, 70368879, 70368879});
    deck.fusion = {wingman};
    catalog.validate(deck);
}

void testInitializers(const Catalog& catalog, const char* scripts) {
    // Exercise the real parser and initial_effect for every allowed passcode.
    // Stop before taking the opening hand. Card interactions need separate tests.
    auto allowed = catalog.allowed();
    check(allowed.size() == 1820, "Unexpected pool size");
    Deck deck;
    for (auto code : allowed) {
        OCG_CardData card{};
        check(catalog.lookup(code, card), "Missing catalog entry");
        (card.type & TYPE_FUSION ? deck.fusion : deck.main).push_back(code);
        if (deck.main.size() == 40) {
            Duel duel(catalog, scripts, deck, fixture({}), 1);
            deck = {};
        }
    }
    deck.main = fixture(deck.main).main;
    Duel last(catalog, scripts, deck, fixture({}), 1);
    std::cout << "Initialized " << allowed.size() << " eligible cards in ocgcore.\n";
}

uint32_t word(const Message& m, size_t offset) {
    check(offset + 4 <= m.size(), "Short engine message");
    uint32_t value;
    std::memcpy(&value, m.data() + offset, 4);
    return value;
}

void choose(Duel& duel, uint32_t answer) {
    Message response(4);
    std::memcpy(response.data(), &answer, 4);
    duel.answer(response);
}

Message prompt(Duel& duel, int type, int player) {
    auto step = duel.advance();
    // ocgcore also asks for a pass when there are no chainable effects.
    while (!step.finished && !step.messages.empty()) {
        const auto& last = step.messages.back();
        if (last.at(0) != MSG_SELECT_CHAIN || word(last, 12) != 0) break;
        choose(duel, 0xffffffffu);
        step = duel.advance();
    }
    check(!step.finished && !step.messages.empty(), "Expected another decision");
    for (const auto& m : step.messages)
        check(m.at(0) != MSG_RETRY, "Core rejected response");
    const auto& last = step.messages.back();
    check(last.at(0) == type && last.at(1) == player,
          "Expected prompt " + std::to_string(type) + " for player " + std::to_string(player)
          + ", got " + std::to_string(last[0]) + " for " + std::to_string(last.at(1)));
    return last;
}

// The v11 idle prompt has six counted groups, each with its own record width.
int option(const Message& idle, unsigned group, uint32_t card) {
    constexpr size_t widths[] = {10, 10, 7, 10, 10, 19};
    size_t at = 2;
    for (unsigned g = 0; g <= group; ++g) {
        auto n = word(idle, at);
        at += 4;
        for (uint32_t i = 0; i < n; ++i, at += widths[g])
            if (g == group && word(idle, at) == card) return static_cast<int>(i);
    }
    return -1;
}

void play(Duel& duel, const Message& idle, unsigned group, uint32_t card, uint8_t slot) {
    auto index = option(idle, group, card);
    check(index >= 0, "Missing legal play for " + std::to_string(card));
    choose(duel, (index << 16) | group);
    uint8_t player = idle.at(1);
    prompt(duel, MSG_SELECT_PLACE, player);
    uint8_t zone = group == 4 ? LOCATION_SZONE : LOCATION_MZONE;
    duel.answer({player, zone, slot});
    if (group == 1) {
        prompt(duel, MSG_SELECT_POSITION, player);
        choose(duel, POS_FACEUP_ATTACK);
    }
}

void scenario(const Catalog& catalog, const char* scripts) {
    auto first = fixture({avian, torrent, cyber, 58932615, 84327329, sparkman});
    auto second = fixture({cyber, sparkman, avian, 58932615, 84327329, 11091375});
    Duel duel(catalog, scripts, first, second, 20051231);
    auto idle = prompt(duel, MSG_SELECT_IDLECMD, 0);
    check(duel.count(0, LOCATION_HAND) == 6 && duel.count(1, LOCATION_HAND) == 5,
          "First-turn draw missing");
    check(option(idle, 1, cyber) < 0, "Cyber Dragon offered against an empty field");
    play(duel, idle, 0, avian, 0);
    idle = prompt(duel, MSG_SELECT_IDLECMD, 0);
    check(word(idle, 2) == 0, "Second Normal Summon allowed");
    play(duel, idle, 4, torrent, 0);
    idle = prompt(duel, MSG_SELECT_IDLECMD, 0);
    check(!idle.at(idle.size() - 3), "First-turn Battle Phase offered");
    choose(duel, 7);  // End Phase
    std::cout << "Turn 1: 6/5 opening hands, Avian summoned, Torrential Tribute set.\n";

    idle = prompt(duel, MSG_SELECT_IDLECMD, 1);
    play(duel, idle, 1, cyber, 0);
    auto chain = prompt(duel, MSG_SELECT_CHAIN, 0);
    check(word(chain, 12) == 1 && word(chain, 16) == torrent, "Missing optional trap");
    choose(duel, 0xffffffffu);  // Decline the first window.
    idle = prompt(duel, MSG_SELECT_IDLECMD, 1);
    check(duel.count(1, LOCATION_MZONE) == 1, "Cyber Dragon missing");
    play(duel, idle, 0, sparkman, 1);
    chain = prompt(duel, MSG_SELECT_CHAIN, 0);
    check(word(chain, 16) == torrent, "Wrong trap offered");
    choose(duel, 0);
    prompt(duel, MSG_SELECT_IDLECMD, 1);
    for (int p = 0; p < 2; ++p) {
        check(duel.count(p, LOCATION_MZONE) == 0, "Field was not cleared");
        check(duel.count(p, LOCATION_GRAVE) == 2, "Incorrect Graveyard count");
    }
    std::cout << "Turn 2: Cyber Dragon Special Summoned, trap declined, Sparkman Normal Summoned, "
                 "trap resolved. Both fields clear, two cards in each Graveyard.\n";
}
}  // namespace

int main(int argc, char** argv) {
    try {
        check(argc == 3, "Usage: duel-test duel.tsv scripts");
        Catalog catalog(argv[1]);
        testLimits(catalog);
        testInitializers(catalog, argv[2]);
        scenario(catalog, argv[2]);
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
