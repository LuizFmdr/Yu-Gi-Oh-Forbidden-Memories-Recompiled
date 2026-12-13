#include "controller_protocol.h"
#include "cpu.h"
#include "starter_decks.h"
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

void testLimits(const Catalog& catalog) {
    for (Cards illegal : {Cards{55144522}, Cards{torrent, torrent}, Cards{70368879, 70368879, 70368879},
                          Cards{76812113, 91932350, 27927359, 54415063},
                          Cards{wingman}, Cards{10000000}}) {
        try {
            catalog.validate(starterDeck(illegal));
            throw std::runtime_error("Accepted illegal deck with " + std::to_string(illegal[0]));
        } catch (const std::invalid_argument&) {}
    }
    Deck deck = starterDeck({torrent, 70368879, 70368879});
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
            Duel duel(catalog, scripts, deck, starterDeck({}), 1);
            deck = {};
        }
    }
    deck.main = starterDeck(deck.main).main;
    Duel last(catalog, scripts, deck, starterDeck({}), 1);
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

void testSearchAndFieldSpell(const Catalog& catalog, const char* scripts) {
    constexpr uint32_t reinforcement = 32807846, umi = 22702055, release = 5758500;
    auto deck = starterDeck({reinforcement, umi, release, 58932615, 84327329, 20721928, avian});
    Controller game(catalog, scripts, deck, starterDeck({}), 20051231);
    play(game, 0, Action::Activate, reinforcement);
    play(game, 0, Action::Place);
    check(find(game.view(0), Action::Target, avian) &&
          game.view(1).players[0].search.empty(), "Search options were missing or leaked");
    play(game, 0, Action::Target, avian);
    check(find(game.view(0), Action::Summon, avian), "Warrior did not reach hand");
    play(game, 0, Action::Activate, umi);
    if (find(game.view(0), Action::Place)) play(game, 0, Action::Place);
    check(game.view(1).players[0].fieldSpell.code == umi, "Missing Field Spell");
    play(game, 0, Action::Activate, release);
    play(game, 0, Action::Place);
    play(game, 0, Action::Target, reinforcement);
    check(game.view(1).players[0].banished.at(0).code == reinforcement, "Missing banished card");
    std::cout << "Deck search, Field Spell and banished pile passed.\n";
}

void scenario(const Catalog& catalog, const char* scripts) {
    auto decks = starterDecks();
    Controller game(catalog, scripts, decks[0], decks[1], 20051231);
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
    check(chooseCpu(chain) == find(chain, Action::Pass), "CPU should wait with equal rows");
    play(game, 0, Action::Pass);
    check(game.view(1).players[1].monsters[0].code == cyber, "Cyber Dragon missing");
    play(game, 1, Action::Summon, sparkman);
    check(!find(game.view(1), Action::Place, 0, 0), "Occupied zone offered");
    play(game, 1, Action::Place, 0, 1);
    auto secondWindow = game.view(0);
    check(chooseCpu(secondWindow) == find(secondWindow, Action::Activate, torrent),
          "CPU missed the two-for-one trap");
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
        auto first = starterDeck({cyber, avian});
        Controller game(catalog, scripts, first, starterDeck({}), 17);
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

void testDoubleTribute(const Catalog& catalog, const char* scripts) {
    constexpr uint32_t dragon = 89631139;
    Controller game(catalog, scripts, starterDeck({dragon, avian, sparkman}), starterDeck({}), 19);
    for (auto code : {avian, sparkman}) {
        check(!find(game.view(0), Action::Summon, dragon), "Too few Tributes accepted");
        play(game, 0, Action::Summon, code);
        play(game, 0, Action::Place);
        play(game, 0, Action::EndTurn);
        play(game, 1, Action::EndTurn);
        if (find(game.view(1), Action::Discard)) play(game, 1, Action::Discard);
    }
    play(game, 0, Action::Summon, dragon);
    play(game, 0, Action::Tribute);
    play(game, 0, Action::Place);
    auto side = game.view(0).players[0];
    check(side.graveyard.size() == 2 && side.monsters.front().code == dragon &&
          !side.monsters[1].position, "Double Tribute failed");
}

void testPositions(const Catalog& catalog, const char* scripts) {
    auto decks = starterDecks();
    Controller game(catalog, scripts, decks[0], decks[1], 71);
    play(game, 0, Action::ShuffleHand);
    check(!find(game.view(0), Action::ShuffleHand), "Hand shuffle still enabled");
    play(game, 0, Action::SetMonster, avian);
    play(game, 0, Action::Place, 0, 1);
    play(game, 0, Action::EndTurn);
    play(game, 1, Action::SpecialSummon, cyber);
    play(game, 1, Action::Place, 0, 2);
    auto positions = game.view(1).choices;
    auto defense = std::find_if(positions.begin(), positions.end(), [](const Choice& choice) {
        return choice.action == Action::Position && choice.position == POS_FACEUP_DEFENSE;
    });
    check(defense != positions.end() && game.submit(1, defense->id), "No defense choice");
    check(game.view(0).players[1].monsters[2].position == POS_FACEUP_DEFENSE, "Bad stance");
    play(game, 1, Action::EndTurn);
    play(game, 0, Action::Reposition, avian);
    check(game.view(1).players[0].monsters[1].code == avian, "Flip summon not visible");
    play(game, 0, Action::EndTurn);
    play(game, 1, Action::Reposition, cyber);
    check(game.view(0).players[1].monsters[2].position == POS_FACEUP_ATTACK, "Bad stance change");
}

void battle(const Catalog& catalog, const char* scripts) {
    Controller game(catalog, scripts, starterDeck({avian}), starterDeck({cyber, 11091375}), 42);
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
    play(game, 1, Action::Cancel);
    play(game, 1, Action::Attack, cyber);
    check(!game.submit(1, find(targets, Action::Target)), "Reused target from cancelled attack");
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

void compareChoices(const BoardView& left, const BoardView& right, Action expected) {
    check(left.choices.size() == right.choices.size(), "Hidden cards changed legal moves");
    for (size_t i = 0; i < left.choices.size(); ++i) {
        const auto& a = left.choices[i];
        const auto& b = right.choices[i];
        check(a.action == b.action && a.label == b.label && a.position == b.position
              && bool(a.zone) == bool(b.zone)
              && (!a.zone || (a.zone->player == b.zone->player && a.zone->location == b.zone->location
                              && a.zone->sequence == b.zone->sequence)), "Different legal choices");
    }
    // IDs differ across sessions. Compare which legal action each ID selects.
    auto first = chooseCpu(left), second = chooseCpu(right);
    check(first == find(left, expected) && second == find(right, expected),
          "CPU choice changed with hidden information");
}

void testHiddenChoices(const Catalog& catalog, const char* scripts) {
    auto decks = starterDecks();
    auto changed = decks[0];
    std::swap(changed.main.at(0), changed.main.at(18)); // 2000 DEF in place of Avian
    std::swap(changed.main.at(1), changed.main.at(10)); // different hand as well
    Controller left(catalog, scripts, decks[0], decks[1], 33);
    Controller right(catalog, scripts, changed, decks[1], 33);
    check(!right.submit(0, chooseCpu(left.view(0))), "Accepted a choice from another duel");
    for (auto* game : {&left, &right}) {
        play(*game, 0, Action::SetMonster, 0, 0);
        play(*game, 0, Action::Place, 0, 4);
        play(*game, 0, Action::EndTurn);
        play(*game, 1, Action::Summon, sparkman);
        play(*game, 1, Action::Place, 0, 2);
        play(*game, 1, Action::BattlePhase);
        auto view = game->view(1);
        hidden(view.players[0].monsters[4]);
        for (const auto& card : view.players[0].hand) hidden(card);
    }
    auto a = left.view(0).players[0], b = right.view(0).players[0];
    check(a.hand.front().code != b.hand.front().code && a.monsters[4].defense < 1600
          && b.monsters[4].defense > 1600, "Hidden test did not change cards");
    compareChoices(left.view(1), right.view(1), Action::Attack);
    for (auto* game : {&left, &right})
        check(game->submit(1, chooseCpu(game->view(1))), "CPU attack rejected");
    compareChoices(left.view(1), right.view(1), Action::Target);
}

void cpuMatch(const Catalog& catalog, const char* scripts, uint64_t seed) {
    auto decks = starterDecks(seed);
    auto repeat = starterDecks(seed);
    auto ordered = starterDecks();
    for (int i : {0, 1}) {
        check(decks[i].main == repeat[i].main && decks[i].main != ordered[i].main,
              "Unreproducible shuffle");
        check(std::is_permutation(decks[i].main.begin(), decks[i].main.end(),
                                  ordered[i].main.begin(), ordered[i].main.end()), "Deck changed");
    }
    Controller game(catalog, scripts, decks[0], decks[1], seed);
    for (int moves = 0; moves < 1024; ++moves) {
        auto view = game.view(0);
        if (view.result) {
            auto result = *view.result;
            check(result.winner < 2 && result.reason == 1 && view.players[1 - result.winner].lp == 0,
                  "Expected a Core-confirmed LP win");
            if (seed == 20051231)
                check(result.winner == 0 && view.turn == 9, "Seeded result changed");
            std::cout << "CPU seed " << seed << ": player " << int(result.winner + 1)
                      << " won on turn " << view.turn << " after " << moves << " decisions.\n";
            return;
        }
        check(view.actor.has_value(), "Missing decision during CPU match");
        if (*view.actor == 1) view = game.view(1);
        auto id = chooseCpu(view);
        check(game.submit(view.viewer, id), "CPU submitted an invalid choice");
    }
    throw std::runtime_error("Stalled CPU match for seed " + std::to_string(seed));
}
}  // namespace

int main(int argc, char** argv) {
    try {
        check(argc == 3, "Usage: duel-test duel.tsv scripts");
        Catalog catalog(argv[1]);
        testLimits(catalog);
        testInitializers(catalog, argv[2]);
        testProtocol();
        testSearchAndFieldSpell(catalog, argv[2]);
        scenario(catalog, argv[2]);
        battle(catalog, argv[2]);
        testTributes(catalog, argv[2]);
        testDoubleTribute(catalog, argv[2]);
        testPositions(catalog, argv[2]);
        testHiddenChoices(catalog, argv[2]);
        cpuMatch(catalog, argv[2], 20051231);
        cpuMatch(catalog, argv[2], 3);
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
