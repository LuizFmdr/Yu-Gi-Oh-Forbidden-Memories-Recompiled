// Deterministic ocgcore API 11 scenarios. See docs/rules-and-saves.md for sources.
#include "duel.h"
#include <algorithm>
#include <cstring>
#include <iostream>
#include <stdexcept>

using namespace tcg2005;

namespace {
constexpr uint32_t avian = 21844576, burstinatrix = 58932615, wingman = 35809262;
constexpr uint32_t polymerization = 24094653, skull = 70781052, blueEyes = 89631139;
constexpr uint32_t scapegoat = 73915051, brainControl = 87910978;
constexpr unsigned summon = 0, activate = 5;

void check(bool ok, const std::string& why) {
    if (!ok) throw std::runtime_error(why);
}

Deck deck(Cards hand = {}, Cards fusion = {}) {
    // No effects or additional Fusion Materials in the filler.
    for (auto code : {2311603, 2468169, 3134241, 3573512, 4042268, 4920010, 5265750,
                      5388481, 5434080, 5464695, 5818798, 7459013, 8508055, 8715625})
        for (int i = 0; i < 3 && hand.size() < 40; ++i) hand.push_back(code);
    return {hand, fusion};
}

uint32_t word(const Message& m, size_t offset) {
    check(offset + 4 <= m.size(), "Truncated core message");
    uint32_t n;
    std::memcpy(&n, m.data() + offset, sizeof n);
    return n;
}

int option(const Message& idle, unsigned group, uint32_t code) {
    constexpr size_t widths[] = {10, 10, 7, 10, 10, 19};
    size_t offset = 2;
    for (unsigned g = 0; g <= group; ++g) {
        const auto n = word(idle, offset);
        offset += 4;
        for (uint32_t i = 0; i < n; ++i, offset += widths[g])
            if (g == group && word(idle, offset) == code) return static_cast<int>(i);
    }
    return -1;
}

struct Scenario {
    Duel duel;
    std::vector<Message> events;

    Scenario(const Catalog& pool, const char* scripts, const Deck& first, const Deck& second = deck())
        : duel(pool, scripts, first, second, 20051231) {}

    void reply(std::initializer_list<uint32_t> words) {
        Message bytes(words.size() * sizeof(uint32_t));
        std::memcpy(bytes.data(), words.begin(), bytes.size());
        duel.answer(bytes);
    }

    Message expect(uint8_t type, uint8_t player = 0) {
        for (;;) {
            auto step = duel.advance();
            check(!step.finished && !step.messages.empty(), "Duel ended before expected prompt");
            for (const auto& m : step.messages) {
                if (m[0] == MSG_RETRY && type != MSG_RETRY)
                    throw std::runtime_error("Core rejected a legal response");
                events.push_back(m);
            }
            const auto& m = step.messages.back();
            // Decline optional chains, including Scapegoat before Main Phase 1.
            if (m[0] == MSG_SELECT_CHAIN && !m.at(3)) {
                reply({UINT32_MAX});
                continue;
            }
            check(m[0] == type && (type == MSG_RETRY || m.at(1) == player),
                  "Expected prompt " + std::to_string(type) + " for player " +
                  std::to_string(player) + ", got " + std::to_string(m[0]));
            return m;
        }
    }

    void play(const Message& idle, unsigned group, uint32_t code) {
        int index = option(idle, group, code);
        check(index >= 0, "Missing play for " + std::to_string(code));
        reply({(uint32_t(index) << 16) | group});
    }

    void place(uint8_t zone, uint8_t slot = 0, uint8_t player = 0) {
        expect(MSG_SELECT_PLACE, player);
        duel.answer({player, zone, slot});
    }

    void select(uint8_t type, uint32_t code, uint8_t player = 0) {
        auto m = expect(type, player);
        check(word(m, 11) == 1 && word(m, 15) == code,
              "Expected a single choice of " + std::to_string(code));
        reply({0, 1, 0}); // one 32-bit index
    }

    void moved(uint32_t code, uint8_t from, uint8_t to, uint8_t player = 0) const {
        // MSG_MOVE carries a passcode and two 10-byte location records.
        check(std::any_of(events.begin(), events.end(), [&](const Message& m) {
            return m[0] == MSG_MOVE && word(m, 1) == code && m.at(6) == from &&
                   m.at(15) == player && m.at(16) == to;
        }), "Missing move of " + std::to_string(code) + " to " + std::to_string(to));
    }
};

void tribute(const Catalog& pool, const char* scripts) {
    Scenario s(pool, scripts, deck({skull, blueEyes, avian}), deck({brainControl}));
    auto idle = s.expect(MSG_SELECT_IDLECMD);
    check(option(idle, summon, skull) < 0, "Level 6 offered without a tribute");
    // The protocol takes indices, not passcodes. Try the first nonexistent summon.
    s.reply({word(idle, 2) << 16});
    s.expect(MSG_RETRY);
    check(s.duel.count(0, LOCATION_HAND) == 6 && !s.duel.count(0, LOCATION_MZONE),
          "Rejected summon changed the field");
    s.play(idle, summon, avian);
    s.place(LOCATION_MZONE);
    s.expect(MSG_SELECT_IDLECMD);
    s.reply({7}); // End Phase
    idle = s.expect(MSG_SELECT_IDLECMD, 1);
    check(option(idle, activate, brainControl) >= 0, "Brain Control missing for a Normal Monster");
    s.reply({7});
    idle = s.expect(MSG_SELECT_IDLECMD);
    check(option(idle, summon, blueEyes) < 0, "Level 8 offered with only one tribute");
    s.play(idle, summon, skull);
    s.select(MSG_SELECT_TRIBUTE, avian);
    s.place(LOCATION_MZONE);
    idle = s.expect(MSG_SELECT_IDLECMD);
    s.moved(avian, LOCATION_MZONE, LOCATION_GRAVE);
    s.moved(skull, LOCATION_HAND, LOCATION_MZONE);
    check(!word(idle, 2) && s.duel.count(0, LOCATION_MZONE) == 1 &&
          s.duel.count(0, LOCATION_GRAVE) == 1 && !s.duel.count(1, LOCATION_GRAVE),
          "Incorrect Tribute Summon result");
    std::cout << "Tribute: insufficient material rejected, Avian released for Summoned Skull.\n";
}

void missingFusion(const Catalog& pool, const char* scripts) {
    for (const auto& first : {deck({polymerization, avian}, {wingman}),
                              deck({polymerization, avian, burstinatrix})}) {
        Scenario s(pool, scripts, first);
        const auto idle = s.expect(MSG_SELECT_IDLECMD);
        check(option(idle, activate, polymerization) < 0, "Incomplete Fusion offered");
        check(s.duel.count(0, LOCATION_HAND) == 6 && !s.duel.count(0, LOCATION_MZONE) &&
              !s.duel.count(0, LOCATION_GRAVE) && !s.duel.count(1, LOCATION_GRAVE) &&
              s.duel.count(0, LOCATION_EXTRA) == first.fusion.size(), "Fusion spent cards");
    }
    std::cout << "Fusion: missing material or missing Fusion Deck target prevents activation.\n";
}

void fusion(const Catalog& pool, const char* scripts, bool historical) {
    Scenario s(pool, scripts, deck({polymerization, avian, burstinatrix}, {wingman}),
               deck({brainControl}));
    s.play(s.expect(MSG_SELECT_IDLECMD), summon, avian);
    s.place(LOCATION_MZONE);
    s.play(s.expect(MSG_SELECT_IDLECMD), activate, polymerization);
    s.place(LOCATION_SZONE);
    s.select(MSG_SELECT_CARD, wingman);
    for (auto code : {avian, burstinatrix}) {
        auto m = s.expect(MSG_SELECT_UNSELECT_CARD);
        auto count = word(m, 12);
        uint32_t i = 0;
        while (i < count && word(m, 16 + 14 * i) != code) ++i;
        check(i < count, "Missing Fusion Material");
        s.reply({1, i});
    }
    s.place(LOCATION_MZONE);
    s.expect(MSG_SELECT_POSITION);
    s.reply({POS_FACEUP_ATTACK});
    s.expect(MSG_SELECT_IDLECMD);
    s.moved(avian, LOCATION_MZONE, LOCATION_GRAVE);
    s.moved(burstinatrix, LOCATION_HAND, LOCATION_GRAVE);
    s.moved(polymerization, LOCATION_SZONE, LOCATION_GRAVE);
    s.moved(wingman, LOCATION_EXTRA, LOCATION_MZONE);
    check(s.duel.count(0, LOCATION_HAND) == 3 && !s.duel.count(0, LOCATION_EXTRA) &&
          s.duel.count(0, LOCATION_MZONE) == 1 && !s.duel.count(0, LOCATION_SZONE) &&
          s.duel.count(0, LOCATION_GRAVE) == 3 && !s.duel.count(1, LOCATION_GRAVE),
          "Unexpected Fusion zones");
    s.reply({7});
    auto idle = s.expect(MSG_SELECT_IDLECMD, 1);
    if (!historical) {
        check(option(idle, activate, brainControl) < 0, "Recheck Brain Control exception");
        std::cout << "Pinned default mismatch: Brain Control cannot target Flame Wingman.\n";
        return;
    }
    s.play(idle, activate, brainControl);
    s.place(LOCATION_SZONE, 0, 1);
    s.select(MSG_SELECT_CARD, wingman, 1);
    s.place(LOCATION_MZONE, 0, 1);
    s.expect(MSG_SELECT_IDLECMD, 1);
    check(std::any_of(s.events.begin(), s.events.end(), [](const Message& m) {
        return m[0] == MSG_PAY_LPCOST && m.at(1) == 1 && word(m, 2) == 800;
    }), "Brain Control did not cost 800 LP");
    check(!s.duel.count(0, LOCATION_MZONE) && s.duel.count(1, LOCATION_MZONE) == 1 &&
          s.duel.count(1, LOCATION_GRAVE) == 1, "Control did not change");
    s.reply({7});
    s.place(LOCATION_MZONE); // End Phase return
    s.expect(MSG_SELECT_IDLECMD);
    check(s.duel.count(0, LOCATION_MZONE) == 1 && !s.duel.count(1, LOCATION_MZONE),
          "Control did not return");
    std::cout << "2005 selection: Flame Wingman fused, taken for 800 LP and returned.\n";
}

void tokens(const Catalog& pool, const char* scripts) {
    Scenario s(pool, scripts, deck({scapegoat, skull, avian}));
    s.play(s.expect(MSG_SELECT_IDLECMD), activate, scapegoat);
    s.place(LOCATION_SZONE);
    for (int i = 0; i < 4; ++i) s.place(LOCATION_MZONE, i);
    auto idle = s.expect(MSG_SELECT_IDLECMD);
    check(!word(idle, 2) && s.duel.count(0, LOCATION_MZONE) == 4 &&
          s.duel.count(0, LOCATION_GRAVE) == 1 && !s.duel.count(0, LOCATION_SZONE),
          "Incorrect Scapegoat resolution");
    s.moved(scapegoat, LOCATION_SZONE, LOCATION_GRAVE);
    for (uint32_t code = scapegoat + 1; code <= scapegoat + 4; ++code) {
        check(std::any_of(s.events.begin(), s.events.end(), [code](const Message& m) {
            return m[0] == MSG_SPSUMMONING && word(m, 1) == code && m.at(5) == 0 &&
                   m.at(6) == LOCATION_MZONE && word(m, 11) == POS_FACEUP_DEFENSE;
        }), "Missing face-up defense Sheep Token " + std::to_string(code));
    }
    s.reply({7});
    s.expect(MSG_SELECT_IDLECMD, 1);
    s.reply({7});
    idle = s.expect(MSG_SELECT_IDLECMD);
    check(option(idle, summon, avian) >= 0 && option(idle, summon, skull) < 0,
          "Sheep Tokens enabled a Tribute Summon");
    for (auto code : {73915052u, 73915053u, 73915054u, 73915055u, 44508094u}) {
        try {
            pool.validate(deck({code}));
            throw std::runtime_error("Accepted token or later card " + std::to_string(code));
        } catch (const std::invalid_argument&) {}
    }
    std::cout << "Scapegoat: four defense tokens, no Tribute Summon or deck eligibility.\n";
}
} // namespace

int main(int argc, char** argv) {
    try {
        check(argc == 4, "Usage: rules-test duel.tsv scripts historical-scripts");
        Catalog pool(argv[1]);
        tribute(pool, argv[2]);
        missingFusion(pool, argv[2]);
        fusion(pool, argv[2], false);
        tokens(pool, argv[2]);
        fusion(pool, argv[3], true);
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
