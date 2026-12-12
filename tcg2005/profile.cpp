#include "profile.h"
#include <cerrno>
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <set>
#include <sstream>
#include <stdexcept>
#include <system_error>
#include <unistd.h>
#include <utility>

namespace tcg2005 {
namespace {
constexpr auto filename = "tcg2005.profile";
constexpr auto header = "TCG2005\t1";

uint32_t number(const std::string& text) {
    uint32_t value = 0;
    auto end = text.data() + text.size();
    auto result = std::from_chars(text.data(), end, value);
    if (result.ec != std::errc{} || result.ptr != end || !value)
        throw std::invalid_argument("Expected a positive 32-bit integer");
    return value;
}

uint32_t passcode(const std::string& text) {
    if (text.size() != 8) throw std::invalid_argument("Expected an eight-digit passcode");
    return number(text);
}

void checkOwned(const Catalog& pool, uint32_t code, uint32_t count) {
    OCG_CardData data{};
    if (!count || !code || code > 99999999 || !pool.lookup(code, data) || (data.type & TYPE_TOKEN))
        throw std::invalid_argument("Invalid inventory entry for " + std::to_string(code));
}

std::string line(std::istream& input) {
    std::string text;
    if (!std::getline(input, text) || input.eof())
        throw std::invalid_argument("Truncated TCG profile");
    return text;
}

Cards pile(const std::string& text, const std::string& tag) {
    if (text.substr(0, tag.size()) != tag)
        throw std::invalid_argument("Expected " + tag + " pile");
    Cards cards;
    for (size_t pos = tag.size(); pos < text.size(); pos += 9) {
        if (text[pos] != '\t') throw std::invalid_argument("Invalid deck separator");
        cards.push_back(passcode(text.substr(pos + 1, 8)));
    }
    return cards;
}

void replaceFile(const std::filesystem::path& path, const std::string& bytes) {
    // A unique sibling keeps incomplete writes out of the live file. mkstemp
    // creates it with mode 0600 and rename is atomic on the same filesystem.
    auto temp = path.string() + ".XXXXXX";
    int fd = mkstemp(temp.data());
    if (fd < 0) throw std::system_error(errno, std::generic_category(), "Create TCG profile");
    int error = 0;
    for (size_t pos = 0; pos < bytes.size();) {
        auto n = write(fd, bytes.data() + pos, bytes.size() - pos);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) {
            error = n < 0 ? errno : EIO;
            break;
        }
        pos += n;
    }
    if (!error && fsync(fd) < 0) error = errno;
    if (close(fd) < 0 && !error) error = errno;
    if (!error && std::rename(temp.c_str(), path.c_str()) < 0) error = errno;
    if (error) {
        unlink(temp.c_str());
        throw std::system_error(error, std::generic_category(), "Write TCG profile");
    }
}
} // namespace

void Profile::validate(const Catalog& pool) const {
    for (auto [code, count] : collection) checkOwned(pool, code, count);
    for (const auto& [name, deck] : decks) {
        if (name.find_first_not_of(' ') == std::string::npos ||
            name.find_first_of("\t\r\n\0", 0, 4) != std::string::npos)
            throw std::invalid_argument("Invalid deck name");
        pool.validate(deck);
        // Decks are alternative builds. Aliases share the limit but not ownership.
        Inventory used;
        for (auto cards : {&deck.main, &deck.fusion}) {
            for (auto code : *cards) {
                auto it = collection.find(code);
                if (it == collection.end() || ++used[code] > it->second)
                    throw std::invalid_argument("Insufficient copies of " + std::to_string(code));
            }
        }
    }
}

Profile Profile::read(const Catalog& pool, std::istream& input) {
    Profile profile;
    if (line(input) != header || line(input) != "collection")
        throw std::invalid_argument("Missing or unsupported TCG profile header");
    auto row = line(input);
    while (row.size() > 8 && row[8] == '\t') {
        auto code = passcode(row.substr(0, 8));
        if (!profile.collection.emplace(code, number(row.substr(9))).second)
            throw std::invalid_argument("Duplicate inventory entry");
        row = line(input);
    }
    while (row.compare(0, 5, "deck\t") == 0) {
        Deck deck{pile(line(input), "main"), pile(line(input), "fusion")};
        if (!profile.decks.emplace(row.substr(5), std::move(deck)).second)
            throw std::invalid_argument("Duplicate deck name");
        row = line(input);
    }
    if (row != "end" || input.peek() != std::istream::traits_type::eof() || input.bad())
        throw std::invalid_argument("Unexpected TCG profile data");
    profile.validate(pool);
    return profile;
}

Profile Profile::load(const Catalog& pool, const std::filesystem::path& directory) {
    std::ifstream input(directory / filename, std::ios::binary);
    if (!input) throw std::runtime_error("Cannot open TCG profile");
    return read(pool, input);
}

void Profile::save(const Catalog& pool, const std::filesystem::path& directory) const {
    validate(pool);
    auto path = directory / filename;
    if (std::filesystem::exists(path)) {
        std::ifstream previous(path, std::ios::binary);
        if (line(previous) != header) throw std::invalid_argument("Refusing to replace unknown data");
    }
    std::ostringstream out;
    out.exceptions(std::ios::badbit | std::ios::failbit);
    out.imbue(std::locale::classic());
    out << header << "\ncollection\n" << std::setfill('0');
    for (auto [code, count] : collection)
        out << std::setw(8) << code << '\t' << count << '\n';
    for (const auto& [name, deck] : decks) {
        out << "deck\t" << name << "\nmain";
        for (auto code : deck.main) out << '\t' << std::setw(8) << code;
        out << "\nfusion";
        for (auto code : deck.fusion) out << '\t' << std::setw(8) << code;
        out << '\n';
    }
    out << "end\n";
    replaceFile(path, out.str());
}

Inventory retailInventory(const Catalog& pool, std::istream& report,
                          const std::map<uint32_t, uint32_t>& discCounts) {
    std::set<uint32_t> seenIds, seenCodes;
    Inventory inventory;
    std::string row;
    while (std::getline(report, row)) {
        auto tab = row.find('\t');
        auto id = number(row.substr(0, tab));
        if (tab == std::string::npos || !seenIds.insert(id).second)
            throw std::invalid_argument("Invalid or duplicate retail mapping");
        auto value = row.substr(tab + 1);
        auto requested = discCounts.find(id);
        if (value == "unmatched" || value == "ambiguous") {
            if (requested != discCounts.end())
                throw std::invalid_argument("Disc ID " + std::to_string(id) + " is " + value);
            continue;
        }
        auto code = passcode(value);
        if (!seenCodes.insert(code).second)
            throw std::invalid_argument("Ambiguous retail passcode " + value);
        if (requested != discCounts.end()) {
            checkOwned(pool, code, requested->second);
            inventory.emplace(code, requested->second);
        }
    }
    if (report.bad() || seenIds.empty()) throw std::runtime_error("Cannot read retail report");
    for (const auto& [id, count] : discCounts)
        if (!seenIds.count(id)) throw std::invalid_argument("Unknown disc ID " + std::to_string(id));
    return inventory;
}
} // namespace tcg2005
