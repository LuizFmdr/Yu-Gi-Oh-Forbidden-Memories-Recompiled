#pragma once

#include "duel.h"
#include <filesystem>
#include <istream>
#include <map>

namespace tcg2005 {
using Inventory = std::map<uint32_t, uint32_t>; // passcode -> owned count

struct Profile {
    Inventory collection;
    std::map<std::string, Deck> decks;

    void validate(const Catalog& pool) const;
    // Always uses tcg2005.profile inside the supplied private directory.
    void save(const Catalog& pool, const std::filesystem::path& directory) const;
    static Profile load(const Catalog& pool, const std::filesystem::path& directory);
    static Profile read(const Catalog& pool, std::istream& input);
};

// Convert a separate, explicitly supplied inventory using the generated retail.tsv.
// No classic save reader, automatic merge or mutation of a live profile.
Inventory retailInventory(const Catalog& pool, std::istream& report,
                          const std::map<uint32_t, uint32_t>& discCounts);
} // namespace tcg2005
