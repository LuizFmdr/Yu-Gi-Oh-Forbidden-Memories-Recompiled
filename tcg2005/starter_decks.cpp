#include "starter_decks.h"
#include <random>
#include <utility>

namespace tcg2005 {
Deck starterDeck(Cards opening) {
    for (auto code : {2311603, 2468169, 3134241, 3573512, 4042268, 4920010, 5265750,
                      5388481, 5434080, 5464695, 5818798, 7459013, 8508055, 8715625})
        for (int i = 0; i < 3 && opening.size() < 40; ++i) opening.push_back(code);
    return {std::move(opening), {}};
}

std::array<Deck, 2> starterDecks(std::optional<uint64_t> shuffleSeed) {
    std::array<Deck, 2> decks{
        starterDeck({21844576, 53582587, 70095154, 58932615, 84327329, 20721928}),
        starterDeck({70095154, 20721928, 21844576, 58932615, 84327329, 11091375})
    };
    if (shuffleSeed) {
        // Specify the Fisher-Yates index mapping too. std::shuffle can differ
        // between the host and Android standard libraries for the same seed.
        std::mt19937_64 random(*shuffleSeed);
        for (auto& deck : decks) {
            for (uint64_t n = deck.main.size(); n > 1; --n) {
                uint64_t value;
                do { value = random(); } while (value < -n % n);
                std::swap(deck.main[n - 1], deck.main[value % n]);
            }
        }
    }
    return decks;
}
}  // namespace tcg2005
