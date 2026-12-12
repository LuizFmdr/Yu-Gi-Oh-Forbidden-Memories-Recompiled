#pragma once

#include "duel.h"
#include <optional>

namespace tcg2005 {
// Shared low-level Normal Monster pool for starters and custom test openings.
Deck starterDeck(Cards opening);

// No seed preserves the scripted opening. A seed shuffles both Main Decks.
std::array<Deck, 2> starterDecks(std::optional<uint64_t> shuffleSeed = {});
}  // namespace tcg2005
