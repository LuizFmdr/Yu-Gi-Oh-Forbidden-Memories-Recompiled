#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* C boundary to the classic game's translated runtime. All text and values
 * are copied. Only the engine owns the match and any C++ objects. */
typedef struct TcgMatch TcgMatch;
enum { TCG_HAND_PAGE = 6, TCG_FUSIONS = 63 }; /* unique Fusion Monsters in this pool */
typedef struct {
    unsigned count, mirror;
    uint32_t codes[3 * TCG_FUSIONS];
} TcgCollection;
typedef struct {
    int present, art, face_down, defense_position, attack, defense;
    uint32_t code;
} TcgCard;

typedef struct {
    int turn, turn_player, cpu, winner, reason;
    int lp[2], deck[2], hand_size[2], grave[2];
    TcgCard field[2][10], hand[TCG_HAND_PAGE];
    int hand_start, highlight, choices, cursor, pass;
    int grouped, submenu, placing, field_row, field_col;
    char options[3][64]; /* up to three visible choices for the selected card */
    int sets[2], spells[2], traps[2], fusions[2];
    uint64_t choice;
    char status[128], action[192];
} TcgFrame;

/* Deck keys are positive disc IDs or negated passcodes for added cards.
 * The game has already shuffled both sides and staged their 80 textures. */
#define TCG_API __attribute__((visibility("default")))
TCG_API TcgMatch *tcg_start(const char *folder, const int keys[80], uint64_t seed,
                            const TcgCollection *collection, TcgFrame *frame);
TCG_API int tcg_show(TcgMatch *match, int cursor, int page, TcgFrame *frame);
TCG_API int tcg_back(TcgMatch *match, TcgFrame *frame);
TCG_API int tcg_inspect(TcgMatch *match, int index, TcgFrame *frame);
TCG_API int tcg_play(TcgMatch *match, uint64_t id, TcgFrame *frame);
TCG_API void tcg_close(TcgMatch *match);

#ifdef __cplusplus
}
#endif
