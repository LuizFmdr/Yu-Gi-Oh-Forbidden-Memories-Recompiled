#include "controller.h"
#include "cpu.h"
#include "starter_decks.h"
#include <jni.h>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace {
using namespace tcg2005;

struct Game {
    Catalog catalog;  // Controller borrows the catalog until OCG_DestroyDuel.
    Controller controller;
    bool watch;

    Game(const std::string& root, uint64_t seed, bool watch, const std::array<Deck, 2>& decks)
        : catalog(root + "/duel.tsv"),
          controller(catalog, root + "/scripts", decks[0], decks[1], seed),
          watch(watch) {}
};

const char* phase(uint16_t phase) {
    switch (phase) {
        case PHASE_DRAW: return "Draw";
        case PHASE_STANDBY: return "Standby";
        case PHASE_MAIN1: return "Main 1";
        case PHASE_MAIN2: return "Main 2";
        case PHASE_DAMAGE:
        case PHASE_DAMAGE_CAL: return "Damage";
        case PHASE_END: return "End";
        default: return "Battle";
    }
}

const char* prompt(const BoardView& board) {
    for (const auto& choice : board.choices) {
        switch (choice.action) {
            case Action::Pass: return "Respond or pass";
            case Action::Place: return "Choose a slot";
            case Action::Position: return "Choose a position";
            case Action::Target: return "Choose a target";
            case Action::Tribute: return "Choose a tribute";
            case Action::Discard: return "Choose a discard";
            default: break;
        }
    }
    return "Choose a move";
}

// Send only the public projection. No engine messages, raw responses or rival hand
// entries cross JNI. The labels below are fixed ASCII strings from the controller.
std::string snapshot(const Game& game) {
    const auto view = game.controller.view(0);
    std::ostringstream out;
    out << R"({"turn":)" << view.turn << R"(,"active":)" << int(view.turnPlayer)
        << R"(,"phase":)" << std::quoted(phase(view.phase))
        << R"(,"winner":)" << (view.result ? int(view.result->winner) : -1)
        << R"(,"players":[)";
    for (int i = 0; i < 2; ++i) {
        const auto& p = view.players[i];
        if (i) out << ',';
        out << '[' << p.lp << ',' << p.deckCount << ',' << p.hand.size() << ','
            << p.graveyard.size() << ',' << p.banishedCount << ',' << p.fusionCount << ']';
    }
    out << R"(],"cards":[)";
    bool comma = false;
    auto cards = [&](int side, int location, const auto& row) {
        for (size_t i = 0; i < row.size(); ++i) {
            const auto& c = row[i];
            if (!c.position && !c.code) continue;
            if (comma) out << ',';
            comma = true;
            out << '[' << side << ',' << location << ',' << i << ',' << c.code << ','
                << c.type << ',' << c.level << ',' << c.attack << ',' << c.defense << ','
                << c.position << ']';
        }
    };
    cards(0, LOCATION_HAND, view.players[0].hand);
    for (int i = 0; i < 2; ++i) {
        cards(i, LOCATION_MZONE, view.players[i].monsters);
        cards(i, LOCATION_SZONE, view.players[i].spells);
    }
    const bool human = !game.watch && view.actor == 0;
    out << R"(],"prompt":)" << std::quoted(human ? prompt(view) :
        (game.watch ? "Watching CPU duel" : "Rival is playing")) << R"(,"choices":[)";
    comma = false;
    if (human) {
        for (const auto& choice : view.choices) {
            if (comma) out << ',';
            comma = true;
            out << '[' << std::quoted(std::to_string(choice.id)) << ',' << std::quoted(choice.label);
            if (choice.zone) {
                const auto& z = *choice.zone;
                out << ',' << int(z.player) << ',' << int(z.location) << ',' << z.sequence;
            }
            out << ']';
        }
    }
    out << "]}";
    return out.str();
}

void fail(JNIEnv* env, const std::exception& error) {
    env->ThrowNew(env->FindClass("java/lang/IllegalStateException"), error.what());
}
}  // namespace

extern "C" JNIEXPORT jlong JNICALL
Java_dev_tcg2005_board_LiveSession_create(JNIEnv* env, jclass, jstring root, jlong seed, jboolean watch) {
    const char* chars = env->GetStringUTFChars(root, nullptr);
    if (!chars) return 0;
    try {
        const std::string directory(chars);
        env->ReleaseStringUTFChars(root, chars);
        chars = nullptr;
        auto decks = seed ? starterDecks(seed) : starterDecks();
        return reinterpret_cast<jlong>(new Game(directory, seed ? seed : 71, watch, decks));
    } catch (const std::exception& e) {
        if (chars) env->ReleaseStringUTFChars(root, chars);
        fail(env, e);
        return 0;
    }
}

extern "C" JNIEXPORT jstring JNICALL
Java_dev_tcg2005_board_LiveSession_read(JNIEnv* env, jclass, jlong handle) {
    try {
        auto json = snapshot(*reinterpret_cast<Game*>(handle));
        return env->NewStringUTF(json.c_str());
    } catch (const std::exception& e) {
        fail(env, e);
        return nullptr;
    }
}

extern "C" JNIEXPORT void JNICALL
Java_dev_tcg2005_board_LiveSession_move(JNIEnv* env, jclass, jlong handle, jlong choice) {
    try {
        auto& game = *reinterpret_cast<Game*>(handle);
        auto& controller = game.controller;
        auto actor = controller.view(0).actor;
        if (!actor) throw std::logic_error("Duel has ended");
        bool cpu = game.watch || *actor == 1;
        if (cpu != (choice == 0)) throw std::logic_error("Wrong player");
        auto id = cpu ? chooseCpu(controller.view(*actor)) : static_cast<ChoiceId>(choice);
        if (!controller.submit(*actor, id)) throw std::logic_error("Expired move");
    } catch (const std::exception& e) {
        fail(env, e);
    }
}

extern "C" JNIEXPORT void JNICALL
Java_dev_tcg2005_board_LiveSession_destroy(JNIEnv*, jclass, jlong handle) {
    delete reinterpret_cast<Game*>(handle);
}
