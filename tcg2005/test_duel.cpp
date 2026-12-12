#include "controller_protocol.h"
#include <algorithm>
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

ChoiceId find(const BoardView& view, Action action, uint32_t code = 0, int slot = -1) {
    for (const auto& choice : view.choices) {
        check(choice.id && !choice.label.empty(), "Unusable choice");
        if (choice.action != action) continue;
        if (code && (!choice.zone || view.card(*choice.zone).code != code)) continue;
        if (slot >= 0 && (!choice.zone || int(choice.zone->sequence) != slot)) continue;
        if (action == Action::Position && choice.position != POS_FACEUP_ATTACK) continue;
        return choice.id;
    }
    return 0;
}

void play(Controller& game, uint8_t player, Action action, uint32_t code = 0, int slot = -1) {
    auto view = game.view(player);
    auto id = find(view, action, code, slot);
    check(id && game.submit(player, id), "Missing play " + std::to_string(int(action))
          + " for card " + std::to_string(code) + " on turn " + std::to_string(view.turn));
}

void hidden(const CardView& card) {
    check(!card.code && !card.type && !card.level && !card.attack && !card.defense,
          "Leaked hidden card information");
}

void testProtocol() {
    BoardView board;
    Message emptyChain(16);
    emptyChain[0] = MSG_SELECT_CHAIN;
    check(protocol::decode(emptyChain, board).emptyChain, "Empty chain not identified");
    auto reject = [&](const Message& msg, const std::string& expected) {
        try {
            protocol::decode(msg, board);
        } catch (const std::runtime_error& error) {
            check(std::string(error.what()).find(expected) != std::string::npos, error.what());
            return;
        }
        throw std::runtime_error("Invalid prompt accepted");
    };
    for (size_t n = 0; n < emptyChain.size(); ++n)
        reject(Message(emptyChain.begin(), emptyChain.begin() + n), "Truncated");
    emptyChain[3] = 1;
    reject(emptyChain, "No legal choices");
    emptyChain[3] = 0;
    emptyChain.push_back(0);
    reject(emptyChain, "Trailing");
    reject({MSG_SELECT_SUM, 0}, "Unsupported v11 prompt");
    reject({MSG_SELECT_IDLECMD, 2}, "player");
    reject({MSG_SELECT_IDLECMD, 0, 255, 255, 255, 255}, "count");
    reject({MSG_SELECT_PLACE, 0, 1, 255, 255, 255, 255}, "No legal choices");
    reject({MSG_SELECT_POSITION, 0, 1, 0, 0, 0, 16}, "mask");
}

void scenario(const Catalog& catalog, const char* scripts) {
    auto first = fixture({avian, torrent, cyber, 58932615, 84327329, sparkman});
    auto second = fixture({cyber, sparkman, avian, 58932615, 84327329, 11091375});
    Controller game(catalog, scripts, first, second, 20051231);
    auto opening = game.view(0);
    check(opening.turn == 1 && opening.phase == PHASE_MAIN1 && opening.turnPlayer == 0
          && opening.actor == 0 && opening.players[0].lp == 8000, "Bad opening state");
    check(opening.players[0].hand.size() == 6 && opening.players[1].hand.size() == 5
          && opening.players[0].deckCount == 34 && opening.players[1].deckCount == 35,
          "First-turn draw missing");
    for (const auto& card : opening.players[1].hand) hidden(card);
    check(game.view(1).choices.empty(), "Opponent saw opening moves");
    check(!find(opening, Action::SpecialSummon, cyber), "Cyber Dragon offered against empty field");
    auto id = find(opening, Action::Summon, avian);
    check(id && !game.submit(1, id) && !game.submit(0, 0) && game.submit(0, id),
          "Wrong actor or invalid choice advanced the game");
    auto place = game.view(0);
    check(place.choices.size() == 5 && !game.submit(0, id)
          && game.view(0).choices.front().id == place.choices.front().id, "Stale choice accepted");
    play(game, 0, Action::Place, 0, 0);
    check(!find(game.view(0), Action::Summon), "Second Normal Summon allowed");
    play(game, 0, Action::SetSpellTrap, torrent);
    play(game, 0, Action::Place, 0, 0);
    check(!find(game.view(0), Action::BattlePhase), "First-turn Battle Phase offered");
    auto other = game.view(1);
    check(other.players[0].monsters[0].code == avian && other.players[0].spells[0].position
          && game.view(0).players[0].spells[0].code == torrent, "Bad field visibility");
    hidden(other.players[0].spells[0]);
    play(game, 0, Action::EndTurn);
    std::cout << "Turn 1: 6/5 opening hands, Avian summoned, Torrential Tribute set.\n";

    play(game, 1, Action::SpecialSummon, cyber);
    play(game, 1, Action::Place, 0, 0);
    check(game.view(1).choices.size() == 2, "Expected position decision");
    play(game, 1, Action::Position);
    auto chain = game.view(0);
    check(chain.turn == 2 && chain.turnPlayer == 1 && chain.actor == 0
          && chain.choices.size() == 2 && find(chain, Action::Activate, torrent)
          && game.view(1).choices.empty(), "Missing or exposed optional trap");
    play(game, 0, Action::Pass);
    check(game.view(1).players[1].monsters[0].code == cyber, "Cyber Dragon missing");
    play(game, 1, Action::Summon, sparkman);
    check(!find(game.view(1), Action::Place, 0, 0), "Occupied zone offered");
    play(game, 1, Action::Place, 0, 1);
    play(game, 0, Action::Activate, torrent);
    auto resolved = game.view(1);
    check(resolved.actor == 1 && resolved.phase == PHASE_MAIN1, "No return to Main Phase");
    for (const auto& side : resolved.players) {
        for (const auto& card : side.monsters) check(!card.position, "Field was not cleared");
        check(side.graveyard.size() == 2 && side.graveyard[0].code && side.graveyard[1].code,
              "Incorrect Graveyard");
    }
    std::cout << "Turn 2: Cyber Dragon Special Summoned, trap declined, Sparkman Normal Summoned, "
                 "trap resolved. Both fields clear, two cards in each Graveyard.\n";
}

void testTributes(const Catalog& catalog, const char* scripts) {
    for (int count : {1, 5}) {
        auto first = fixture({cyber, avian});
        Controller game(catalog, scripts, first, fixture({}), 17);
        for (int i = 0; i < count; ++i) {
            play(game, 0, Action::Summon, first.main[i + 1]);
            play(game, 0, Action::Place, 0, i);
            play(game, 0, Action::EndTurn);
            play(game, 1, Action::EndTurn);
            if (find(game.view(1), Action::Discard)) play(game, 1, Action::Discard);
        }
        play(game, 0, Action::Summon, cyber);
        play(game, 0, Action::Tribute, avian);
        play(game, 0, Action::Place, 0, 0);
        auto side = game.view(0).players[0];
        check(side.monsters[0].code == cyber && side.graveyard.at(0).code == avian,
              "Tribute summon failed");
    }
}

void battle(const Catalog& catalog, const char* scripts) {
    Controller game(catalog, scripts, fixture({avian}), fixture({cyber, 11091375}), 42);
    play(game, 0, Action::SetMonster, avian);
    play(game, 0, Action::Place, 0, 3);
    play(game, 0, Action::EndTurn);
    play(game, 1, Action::SpecialSummon, cyber);
    play(game, 1, Action::Place, 0, 4);
    play(game, 1, Action::Position);
    play(game, 1, Action::Summon, 11091375);
    play(game, 1, Action::Place, 0, 2);
    play(game, 1, Action::BattlePhase);
    play(game, 1, Action::Attack, cyber);
    auto targets = game.view(1);
    hidden(targets.players[0].monsters[3]);
    check(targets.players[0].monsters[3].position == POS_FACEDOWN_DEFENSE
          && !find(targets, Action::Target, avian), "Revealed attack target");
    for (const auto& c : targets.choices)
        check(c.label.find(std::to_string(avian)) == std::string::npos, "Hidden code in label");
    play(game, 1, Action::Target, 0, 3);
    play(game, 1, Action::Attack, 11091375);
    auto damaged = game.view(1);
    check(damaged.players[0].lp == 6100 && damaged.players[0].graveyard.at(0).code == avian,
          "Battle did not resolve");
    play(game, 1, Action::MainPhase2);
    check(game.view(1).phase == PHASE_MAIN2, "Missing Main Phase 2");
    play(game, 1, Action::EndTurn);
    for (int i = 0; i < 2; ++i) {
        play(game, 0, Action::EndTurn);
        if (find(game.view(0), Action::Discard)) play(game, 0, Action::Discard);
        play(game, 1, Action::BattlePhase);
        play(game, 1, Action::Attack, cyber);
        if (!i) {
            play(game, 1, Action::Attack, 11091375);
            play(game, 1, Action::EndTurn);
        }
    }
    auto done = game.view(0);
    check(done.result && done.result->winner == 1 && done.result->reason == 1
          && done.turn == 6 && done.players[0].lp == 0 && !done.actor
          && done.choices.empty() && !game.submit(1, targets.choices.front().id),
          "Missing final result or accepted input after victory");
    std::cout << "Battle: hidden target, direct attacks, discard, player 2 wins on turn 6.\n";
}
}  // namespace

int main(int argc, char** argv) {
    try {
        check(argc == 3, "Usage: duel-test duel.tsv scripts");
        Catalog catalog(argv[1]);
        testLimits(catalog);
        testInitializers(catalog, argv[2]);
        testProtocol();
        scenario(catalog, argv[2]);
        battle(catalog, argv[2]);
        testTributes(catalog, argv[2]);
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
