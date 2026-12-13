#include "profile.h"
#include <cerrno>
#include <csignal>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <sys/resource.h>

using namespace tcg2005;
namespace fs = std::filesystem;

namespace {
void check(bool ok, const std::string& why) {
    if (!ok) throw std::runtime_error(why);
}

template<typename Error = std::invalid_argument, typename Action>
void rejected(const std::string& label, Action action) {
    try {
        action();
    } catch (const Error&) {
        return;
    }
    throw std::runtime_error("Accepted " + label);
}

std::string contents(const fs::path& path) {
    std::ifstream input(path, std::ios::binary);
    check(bool(input), "Cannot read " + path.string());
    return {std::istreambuf_iterator<char>(input), {}};
}

Profile fixture(const Catalog& pool, const fs::path& report) {
    std::ifstream input(report);
    Profile p;
    p.collection = retailInventory(pool, input, {{1, 1}, {132, 2}, {703, 1}});
    check(p.collection == Inventory{{89631139, 1}, {32864, 2}, {76232340, 1}},
          "Password or passwordless disc mapping failed");
    // Alternate lists may share owned copies. Test both historical size boundaries
    // and a build that would exceed today's limits.
    Deck large{{32864, 32864, 76232340, 89631139, 21844576}, {35809262}};
    p.collection[21844576] = p.collection[35809262] = 1;
    for (auto code : pool.allowed()) {
        if (p.collection.count(code)) continue;
        OCG_CardData data{};
        check(pool.lookup(code, data), "Missing allowed card");
        if (data.alias) continue;
        if ((data.type & TYPE_FUSION) && large.fusion.size() < 16)
            large.fusion.push_back(code);
        else if (data.type == (TYPE_MONSTER | TYPE_NORMAL) && large.main.size() < 61)
            large.main.push_back(code);
        else
            continue;
        p.collection[code] = 1;
        if (large.main.size() == 61 && large.fusion.size() == 16) break;
    }
    check(large.main.size() == 61 && large.fusion.size() == 16, "Incomplete synthetic inventory");
    p.decks["Large"] = large;
    large.main.resize(40);
    large.fusion.resize(1);
    p.decks["Starter A"] = large;
    p.validate(pool);
    return p;
}

void validation(const Catalog& pool, const Profile& base) {
    auto invalid = [&](const std::string& label, auto change) {
        auto p = base;
        change(p, p.decks.at("Starter A"));
        rejected(label, [&] { p.validate(pool); });
    };
    invalid("39 Main plus 1 Fusion", [](Profile&, Deck& d) { d.main.pop_back(); });
    invalid("Fusion in Main", [](Profile&, Deck& d) { d.main[0] = d.fusion[0]; });
    invalid("Main in Fusion", [](Profile&, Deck& d) { d.fusion[0] = d.main[2]; });
    invalid("unowned Fusion", [](Profile& p, Deck& d) { p.collection.erase(d.fusion[0]); });
    invalid("too few owned copies", [](Profile& p, Deck&) { p.collection[32864] = 1; });
    invalid("empty deck name", [](Profile& p, Deck& d) { p.decks[""] = d; });
    invalid("injected record", [](Profile& p, Deck& d) { p.decks["X\nend"] = d; });
    invalid("zero count", [](Profile& p, Deck&) { p.collection[32864] = 0; });
    for (auto code : {73915052u, 44508094u, 723u})
        invalid("token, later card or slot", [code](Profile& p, Deck&) { p.collection[code] = 1; });

    // Give the player enough copies that only the tournament rules can reject them.
    for (auto cards : {Cards{83764718}, Cards{53129443, 53129443},
                       Cards{70368879, 70368879, 70368879}, Cards{20721928, 20721928, 20721928, 20721928},
                       Cards{76812113, 91932350, 27927359, 54415063}}) {
        auto p = base;
        for (auto code : cards) ++p.collection[code];
        Deck& d = p.decks.at("Starter A");
        d.main.insert(d.main.end(), cards.begin(), cards.end());
        rejected("over-limit deck", [&] { p.validate(pool); });
        d.main.pop_back();
        p.validate(pool);
    }
    auto p = base;
    p.collection[76812113] = 3;
    p.decks.at("Starter A").main.push_back(91932350);
    rejected("substituting ownership of an alias", [&] { p.validate(pool); });
    std::cout << "Validated Main/Fusion sizes, placement, exact ownership and October limits.\n";
}

void interruptedWrite(const Catalog& pool, const Profile& replacement, const fs::path& dir) {
    // Force a real filesystem failure after a short prefix, even when running as root.
    struct rlimit original{};
    check(getrlimit(RLIMIT_FSIZE, &original) == 0, "Cannot read file size limit");
    auto limit = original;
    limit.rlim_cur = 32;
    auto handler = std::signal(SIGXFSZ, SIG_IGN);
    check(handler != SIG_ERR && setrlimit(RLIMIT_FSIZE, &limit) == 0, "Cannot set file size limit");
    bool failed = false;
    try {
        replacement.save(pool, dir);
    } catch (const std::system_error& e) {
        failed = e.code().value() == EFBIG;
    }
    check(setrlimit(RLIMIT_FSIZE, &original) == 0, "Cannot restore file size limit");
    std::signal(SIGXFSZ, handler);
    check(failed, "Expected a write failure");
}

void persistence(const Catalog& pool, const Profile& base, const fs::path& dir,
                 const fs::path& report, const char* scripts) {
    const auto file = dir / "tcg2005.profile";
    const auto classic = dir / "classic.sav";
    std::ofstream(classic) << "synthetic classic sentinel";
    rejected<std::runtime_error>("missing profile", [&] { Profile::load(pool, dir); });
    check(!fs::exists(file), "Loading created a profile");
    auto p = base;
    p.save(pool, dir);
    ++p.collection[32864];
    p.save(pool, dir);
    const auto saved = contents(file);
    check(saved.find("00032864\t3\n") != std::string::npos &&
          saved.find("main\t00032864\t00032864\t76232340") != std::string::npos,
          "Leading zeros lost or disc IDs persisted");
    auto loaded = Profile::load(pool, dir);
    check(loaded.collection == p.collection && loaded.decks.size() == p.decks.size(),
          "Round-trip lost inventory or decks");
    for (const auto& [name, deck] : p.decks)
        check(loaded.decks.at(name).main == deck.main && loaded.decks.at(name).fusion == deck.fusion,
              "Deck order or contents changed");
    Duel duel(pool, scripts, loaded.decks.at("Starter A"), loaded.decks.at("Large"), 20051231);
    check(!duel.advance().finished && duel.count(0, LOCATION_HAND) == 6 &&
          duel.count(0, LOCATION_EXTRA) == 1 && duel.count(1, LOCATION_EXTRA) == 16,
          "Could not start a duel from the restored decks");
    const std::string header = "TCG2005\t1\ncollection\n";
    auto duplicate = saved;
    duplicate.replace(duplicate.find("Starter A"), 9, "Large");
    for (const auto& bad : {std::string{}, std::string("TCG2005\t2\ncollection\nend\n"),
                            header + "00032864\t0\nend\n", header + "00032864\t-1\nend\n",
                            header + "00032864\t4294967296\nend\n", header + "723\t1\nend\n",
                            header + "0003286X\t1\nend\n", header + "00032864\t1\n00032864\t1\nend\n",
                            header + "deck\tA\nmain\nend\n", header + "deck\tA\nmain\nfusion\nend\n",
                            duplicate, saved.substr(0, saved.size() - 4), saved + "garbage\n"}) {
        std::istringstream in(bad);
        rejected("bad profile import", [&] { loaded = Profile::read(pool, in); });
    }
    std::ifstream real(report);
    rejected("unmatched disc ID", [&] { loaded.collection = retailInventory(pool, real, {{1, 1}, {8, 1}}); });
    for (const auto* text : {"1\tambiguous\n", "1\t89631139\n1\t00032864\n", "2\t00032864\n",
                             "1\t89631139\n2\t89631139\n", "1\t89631139\n2\tgarbage\n",
                             "1\t723\n", "1\t73915052\n", "1\t44508094\n"}) {
        std::istringstream in(text);
        rejected("unresolved retail import", [&] { loaded.collection = retailInventory(pool, in, {{1, 1}}); });
    }
    check(loaded.collection == p.collection, "Failed import changed current inventory");
    auto invalid = p;
    invalid.collection.clear();
    rejected("invalid replacement", [&] { invalid.save(pool, dir); });
    interruptedWrite(pool, base, dir);
    check(contents(file) == saved && Profile::load(pool, dir).collection == p.collection,
          "Failed import or save changed previous profile");
    check(std::distance(fs::directory_iterator(dir), fs::directory_iterator{}) == 2,
          "Temporary file leaked");
    std::ofstream(file) << "TCG2005\t2\n";
    rejected("overwriting a newer format", [&] { base.save(pool, dir); });
    check(contents(file) == "TCG2005\t2\n" && contents(classic) == "synthetic classic sentinel",
          "Overwrote unrelated data");
    std::cout << "Profile v1 round-trip, malformed inputs and failed writes preserved prior data.\n";
}
} // namespace

int main(int argc, char** argv) {
    try {
        check(argc == 5, "Usage: profile-test duel.tsv retail.tsv empty-test-directory scripts");
        Catalog pool(argv[1]);
        check(fs::is_empty(argv[3]), "Expected a new empty test directory");
        auto p = fixture(pool, argv[2]);
        validation(pool, p);
        persistence(pool, p, argv[3], argv[2], argv[4]);
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
