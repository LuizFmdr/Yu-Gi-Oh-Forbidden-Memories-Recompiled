#pragma once

#include "ocgapi.h"
#include "ocgapi_constants.h"
#include <array>
#include <string>
#include <unordered_map>
#include <vector>

namespace tcg2005 {
using Cards = std::vector<uint32_t>;
struct Deck {
    Cards main;  // Top card first. The caller supplies the order.
    Cards fusion;
};

class Catalog {
public:
    explicit Catalog(const std::string& file);
    void validate(const Deck& deck) const;
    Cards allowed() const;
    bool lookup(uint32_t code, OCG_CardData& out) const;
private:
    struct Entry {
        OCG_CardData data{};
        std::array<uint16_t, 5> sets{};
        int limit;
    };
    std::unordered_map<uint32_t, Entry> entries;
};

using Message = std::vector<uint8_t>;
struct Step {
    std::vector<Message> messages;
    bool finished;
};

// The catalog must outlive the duel. The UI receives copies of ocgcore's
// messages because the next OCG_DuelProcess invalidates its buffer.
class Duel {
public:
    Duel(const Catalog& catalog, std::string scripts, const Deck& first,
         const Deck& second, uint64_t seed);
    ~Duel();
    Duel(const Duel&) = delete;
    Duel& operator=(const Duel&) = delete;
    Step advance();
    void answer(const Message& bytes);
    uint32_t count(uint8_t player, uint32_t location) const;
private:
    friend class Controller;
    Message queryField() const;
    Message queryCard(uint8_t player, uint32_t location, uint32_t sequence) const;
    const Catalog& catalog;
    std::string scripts;
    std::string error;
    OCG_Duel handle = nullptr;
    bool awaiting = false;
    bool finished = false;
    static void readCard(void*, uint32_t, OCG_CardData*);
    static int readScript(void*, OCG_Duel, const char*);
    static void log(void*, const char*, int);
    void add(uint8_t player, const Cards& cards, uint32_t location);
};
}  // namespace tcg2005
