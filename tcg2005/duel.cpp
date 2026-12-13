#include "duel.h"
#include <algorithm>
#include <cstring>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace tcg2005 {
Catalog::Catalog(const std::string& file) {
    std::ifstream input(file);
    if (!input) throw std::runtime_error("Cannot open " + file);
    std::string line;
    while (std::getline(input, line)) {
        std::istringstream row(line);
        Entry entry{};
        auto& c = entry.data;
        uint64_t setcode;
        std::string extra;
        if (!(row >> c.code >> entry.limit >> c.alias >> setcode >> c.type
                  >> c.attack >> c.defense >> c.level >> c.race >> c.attribute)
            || row >> extra || !c.code || entry.limit < 0 || entry.limit > 3)
            throw std::runtime_error("Bad catalog record: " + line);
        for (int i = 0; i < 4; ++i, setcode >>= 16)
            entry.sets[i] = static_cast<uint16_t>(setcode);
        if (!entries.emplace(c.code, entry).second)
            throw std::runtime_error("Duplicate passcode " + std::to_string(c.code));
    }
    if (input.bad() || entries.empty()) throw std::runtime_error("Unreadable catalog");
}

bool Catalog::lookup(uint32_t code, OCG_CardData& out) const {
    auto it = entries.find(code);
    if (it == entries.end()) return false;
    out = it->second.data;
    // The API takes a non-const pointer, then copies the zero-terminated set list.
    out.setcodes = const_cast<uint16_t*>(it->second.sets.data());
    return true;
}

Cards Catalog::allowed() const {
    Cards codes;
    for (auto& [code, entry] : entries)
        if (entry.limit) codes.push_back(code);
    std::sort(codes.begin(), codes.end());
    return codes;
}

void Catalog::validate(const Deck& deck) const {
    if (deck.main.size() < 40) throw std::invalid_argument("Main Deck needs 40 or more cards");
    std::unordered_map<uint32_t, int> copies;
    for (auto pile : {&deck.main, &deck.fusion}) {
        for (uint32_t code : *pile) {
            auto it = entries.find(code);
            if (it == entries.end())
                throw std::invalid_argument("Outside the 2005 pool: " + std::to_string(code));
            const auto& c = it->second.data;
            if (bool(c.type & TYPE_FUSION) != (pile == &deck.fusion))
                throw std::invalid_argument("Wrong deck for " + std::to_string(code));
            if (++copies[c.alias ? c.alias : code] > it->second.limit)
                throw std::invalid_argument("Exceeds October limit for " + std::to_string(code));
        }
    }
}

void Duel::readCard(void* user, uint32_t code, OCG_CardData* data) {
    auto& self = *static_cast<Duel*>(user);
    if (!self.catalog.lookup(code, *data)) {
        *data = {};
        if (code) self.error = "Missing runtime card " + std::to_string(code);
    }
}

int Duel::readScript(void* user, OCG_Duel duel, const char* name) {
    auto& self = *static_cast<Duel*>(user);
    std::string file(name);
    if (file.find_first_of("/\\:") != std::string::npos || file.find("..") != std::string::npos)
        return 0;
    if (file == "proc_unofficial.lua") file = "unofficial/" + file;
    else if (file.size() > 1 && file[0] == 'c' && file[1] >= '0' && file[1] <= '9')
        file = "official/" + file;
    std::ifstream input(self.scripts + "/" + file, std::ios::binary);
    if (!input) return 0;  // Most Normal Monsters have no Lua script.
    std::string source(std::istreambuf_iterator<char>(input), {});
    return OCG_LoadScript(duel, source.data(), static_cast<uint32_t>(source.size()), name);
}

void Duel::log(void* user, const char* message, int type) {
    if (type == OCG_LOG_TYPE_ERROR) static_cast<Duel*>(user)->error = message;
}

void Duel::add(uint8_t player, const Cards& cards, uint32_t location) {
    for (auto it = cards.rbegin(); it != cards.rend(); ++it) {
        OCG_NewCardInfo info{player, 0, *it, player, location, 0, POS_FACEDOWN_DEFENSE};
        OCG_DuelNewCard(handle, &info);
        if (!error.empty()) throw std::runtime_error(error);
    }
    if (count(player, location) != cards.size()) throw std::runtime_error("Incomplete deck load");
}

Duel::Duel(const Catalog& pool, std::string directory, const Deck& first,
           const Deck& second, uint64_t seed) : catalog(pool), scripts(std::move(directory)) {
    catalog.validate(first);
    catalog.validate(second);
    OCG_DuelOptions options{};
    options.seed[0] = seed;
    options.flags = DUEL_MODE_GOAT;  // Historical mechanics baseline, not the card list.
    options.team1 = options.team2 = {8000, 5, 1};
    options.cardReader = readCard;
    options.scriptReader = readScript;
    options.logHandler = log;
    options.payload1 = options.payload2 = options.payload3 = this;
    int status = OCG_CreateDuel(&handle, &options);
    if (status != OCG_DUEL_CREATION_SUCCESS)
        throw std::runtime_error("OCG_CreateDuel failed: " + std::to_string(status));
    try {
        for (auto file : {"constant.lua", "utility.lua"}) {
            if (!readScript(this, handle, file) || !error.empty())
                throw std::runtime_error(std::string("Could not load ") + file + " " + error);
        }
        for (uint8_t player : {0, 1}) {
            auto& deck = player ? second : first;
            add(player, deck.main, LOCATION_DECK);
            add(player, deck.fusion, LOCATION_EXTRA);
        }
        OCG_StartDuel(handle);
    } catch (...) {
        OCG_DestroyDuel(handle);
        throw;
    }
}

Duel::~Duel() { OCG_DestroyDuel(handle); }

uint32_t Duel::count(uint8_t player, uint32_t location) const {
    if (player > 1) throw std::invalid_argument("Invalid player");
    return OCG_DuelQueryCount(handle, player, location);
}

Message Duel::queryField() const {
    uint32_t size = 0;
    auto data = static_cast<const uint8_t*>(OCG_DuelQueryField(handle, &size));
    if (!data || !size) throw std::runtime_error("Missing field query");
    return {data, data + size};
}

Message Duel::queryCard(uint8_t player, uint32_t location, uint32_t sequence) const {
    auto flags = QUERY_CODE | QUERY_TYPE | QUERY_LEVEL | QUERY_ATTACK | QUERY_DEFENSE;
    if (location == LOCATION_REMOVED) flags |= QUERY_POSITION;
    OCG_QueryInfo info{uint32_t(flags), player, location, sequence, 0};
    uint32_t size = 0;
    auto data = static_cast<const uint8_t*>(OCG_DuelQuery(handle, &size, &info));
    if (!data || !size) throw std::runtime_error("Missing card query");
    return {data, data + size};
}

Step Duel::advance() {
    if (awaiting || finished) throw std::logic_error("Duel is waiting or finished");
    Step step{};
    do {
        int state = OCG_DuelProcess(handle);
        if (!error.empty()) throw std::runtime_error(error);
        uint32_t left;
        auto data = static_cast<const uint8_t*>(OCG_DuelGetMessage(handle, &left));
        while (left) {
            if (left < 4) throw std::runtime_error("Truncated message length");
            uint32_t size;
            std::memcpy(&size, data, 4);
            left -= 4;
            data += 4;
            if (!size || size > left) throw std::runtime_error("Invalid message size");
            step.messages.emplace_back(data, data + size);
            // API 11 can keep scheduling processors after announcing the result.
            if (data[0] == MSG_WIN) finished = true;
            data += size;
            left -= size;
        }
        finished = finished || state == OCG_DUEL_STATUS_END;
        awaiting = !finished && state == OCG_DUEL_STATUS_AWAITING;
    } while (!awaiting && !finished);
    step.finished = finished;
    return step;
}

void Duel::answer(const Message& bytes) {
    if (!awaiting || bytes.empty()) throw std::logic_error("No pending choice or empty response");
    OCG_DuelSetResponse(handle, bytes.data(), static_cast<uint32_t>(bytes.size()));
    awaiting = false;
}
}  // namespace tcg2005
