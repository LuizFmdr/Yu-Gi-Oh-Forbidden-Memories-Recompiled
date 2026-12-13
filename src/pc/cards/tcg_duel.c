#ifdef MEMORIES_TCG2005
#include "tcg_duel.h"
#include "../../../tcg2005/classic.h"
#include "cards.h"
#include "box_art.h"
#include "fusion_helper.h"
#include "game/duel_scene.h"
#include "game/display_object_system.h"
#include "game/ai_script.h"
#include "game/input.h"
#include "game/mem_card.h"
#include "game/sound.h"
#include "game/sound_effect.h"
#include "pc/platform/paths.h"
#include "pc/text/overlay_text.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* A match lives only during the playable part of a single-player duel.
 * Keep the camera facing the player, including during an opponent's turn. */
static TcgMatch *match;
static TcgFrame frame;
static int cpu_delay, visible, stopped;
static unsigned revision;
static struct { int id, limit; uint32_t code; } fusion_cards[TCG_FUSIONS];
static int fusion_count;
static int inspecting, inspection_index;

void TcgDuel_Reset(void)
{
    tcg_close(match);
    match = NULL;
    cpu_delay = visible = stopped = inspecting = 0;
}

/* The original quantity turns red and further additions are rejected
 * at the same limit. The engine also checks both full decks on entry. */
static unsigned char limits[CARD_TABLE_ID_END];
static void load_limits(void)
{
    static int loaded;
    if (!loaded) {
        char path[1100], key[64];
        int limit;
        unsigned fusion;
        FILE *file = Paths_Program(path, sizeof(path), "mods/tcg2005/limits.tsv")
            ? NULL : fopen(path, "r");
        if (!file) return;
        while (fscanf(file, "%63s %d %u", key, &limit, &fusion) == 3) {
            int card = key[0] == 't' ? Cards_FindIdentity(key) : atoi(key);
            if (card <= 0 || card >= CARD_TABLE_ID_END || limit < 0 || limit > 3) continue;
            if (!fusion) limits[card] = limit;
            else if (fusion_count < TCG_FUSIONS) {
                fusion_cards[fusion_count].id = card;
                fusion_cards[fusion_count].limit = limit;
                fusion_cards[fusion_count++].code = fusion;
            }
        }
        fclose(file);
        loaded = 1;
    }
}

int TcgDuel_CopyLimit(int id)
{
    load_limits();
    return id > 0 && id < CARD_TABLE_ID_END ? limits[id] : 0;
}

static int key_for(int id)
{
    int passcode, end = 0;
    if (id <= CARD_COUNT) return id;
    const char *identity = Cards_Identity(id);
    if (sscanf(identity, "tcg2005:card-%8d:1%n", &passcode, &end) == 1 &&
        end && !identity[end] && passcode > 0) return -passcode;
    return 0;
}

static void start(void)
{
    int keys[COMBINED_DECK_SIZE];
    uint64_t seed = 0;
    char path[1100];
    for (int i = 0; i < COMBINED_DECK_SIZE; ++i) {
        keys[i] = key_for(gDuel_aDeckCardRecords[i].id);
        seed = seed * 16777619u + (unsigned)keys[i];
    }
    if (Paths_Program(path, sizeof(path), "mods/tcg2005")) path[0] = 0;
    TcgCollection collection = {0};
    collection.mirror = gDuel_bOpponentID == DUEL_MASTER_K_OPPONENT_ID;
    load_limits();
    for (int i = 0; i < fusion_count; ++i) {
        int owned = *Cards_ChestSlot(gDuel_awPlayerDeck, fusion_cards[i].id);
        for (int n = 0; n < owned && n < fusion_cards[i].limit; ++n)
            collection.codes[collection.count++] = fusion_cards[i].code;
    }
    match = tcg_start(path, keys, seed, &collection, &frame);
    gDuel_wSceneStateFlags = DUEL_SCENE_FLAG_INITIALIZED | 5;
    visible = 1;
    stopped = !match;
}

/* Use the original field selection sprite, including on Android when
 * the host overlay is hidden. The hand otherwise covers the back row. */
static void draw_selection(void)
{
    DuelSelectionRecord *marker = &gDuel_abSelectionSides[0].records[1];
    if (marker->cursor_object) {
        DisplayObject_ReleaseIfPresent(marker->cursor_object);
        marker->cursor_object = NULL;
    }
    if (!inspecting && !stopped && frame.field_row >= 0) {
        marker->row = frame.field_row;
        marker->col = frame.field_col;
        Duel_CreateFieldCursorObject(marker);
    }

    /* Classic uses five hand records per seat. While the camera stays
     * on the player we can use the first unused rival record for card 6. */
    int count = frame.hand_size[0] - frame.hand_start;
    if (count > TCG_HAND_PAGE) count = TCG_HAND_PAGE;
    int stride = count == 6 ? 52 : 60;
    for (int i = 0; i < TCG_HAND_PAGE; ++i) {
        int slot = i < HAND_SIZE ? i : DUEL_CARD_SIDE_RECORD_COUNT;
        TcgCard *card = &frame.hand[i];
        DuelCardRecord *rec = &gDuel_aCardRecords[slot];
        DuelCard_DeactivateRecord(rec);
        if (i < HAND_SIZE) gDuelHand_aSlots[i].object = NULL;
        if (inspecting || frame.placing || frame.field_row >= 0 || !card->present) continue;
        Duel_SetupCardRecord(slot, 0x100 | card->art);
        rec->attack = card->attack;
        rec->defense = card->defense;
        rec->status.f.flags = DUEL_CARD_FLAG_OCCUPIED;
        rec->object = Duel_CreateHandCardDisplayObject(rec, 136 + (2 * i - count + 1) * stride / 2,
            frame.highlight == frame.hand_start + i ? 125 : 134);
        if (i < HAND_SIZE) gDuelHand_aSlots[i].object = rec->object;
    }
}

static void project(void)
{
    if (getenv("MEMORIES_TRACE_GAMEPLAY"))
        fprintf(stderr, "tcg2005: %s | %s | winner=%d\n", frame.status, frame.action, frame.winner);
    for (int side = 0; side < 2; ++side) {
        DuelSideState *state = &gDuel_aSideStates[side];
        state->life_points.signed_value = frame.lp[side] > 65535 ? 65535 : frame.lp[side];
        state->deck_draw_cursor = DECK_SIZE - frame.deck[side];
        state->rank.turns_taken = (frame.turn + 1 - side) / 2;
        state->rank.face_down_plays = frame.sets[side];
        state->rank.pure_magic_used = frame.spells[side];
        state->rank.traps_triggered = frame.traps[side];
        state->rank.fusions_initiated = frame.fusions[side];
        for (int n = 0; n < 10; ++n) {
            int index = side * DUEL_CARD_SIDE_RECORD_COUNT + HAND_SIZE + n;
            TcgCard *card = &frame.field[side][n];
            DuelCardRecord *rec = &gDuel_aCardRecords[index];
            DuelCard_DeactivateRecord(rec);
            if (!card->present) continue;
            /* The source texture can belong to the other seat after a
             * change of control. Bit 8 requests an absolute deck index. */
            Duel_SetupFieldCardFromDeck(index, 0x100 | card->art);
            rec->attack = card->attack;
            rec->defense = card->defense;
            if (card->face_down) rec->status.f.flags |= DUEL_CARD_FLAG_FACE_DOWN;
            if (n < 5 && card->defense_position) rec->status.f.flags |= DUEL_CARD_FLAG_DEFENSE_POSITION;
            Duel_ApplyCardObjectFlags(rec->object);
        }
    }
    draw_selection();
    cpu_delay = 25;
    if (frame.winner == 2) {
        /* No draw branch exists in the campaign script. Replay the duel. */
        stopped = 1;
        strcpy(frame.status, "Draw");
        strcpy(frame.action, "X  Return to Build Deck for a rematch");
    } else if (frame.winner >= 0) {
        gDuel_bWinnerSide = frame.winner;
        gDuel_aSideStates[frame.winner].rank.result_adjustment =
            frame.reason == 2 ? DUEL_RANK_ADJUST_DECK_OUT_WIN :
            frame.reason == 0x10 ? DUEL_RANK_ADJUST_EXODIA_WIN : 2;
        gDuel_wSceneStateFlags = 12;
        gDuel_bSceneSubStep = 0;
        TcgDuel_Reset();
    }
}

int TcgDuel_Update(void)
{
    unsigned press = gInput_awPadPressed[0], repeat = gInput_awPadRepeat[0];
    if (!visible) {
        start();
    } else if (stopped) {
        return (press & PAD_BUTTON_CONFIRM_MASK) != 0;
    } else if (inspecting || (press & PAD_BUTTON_TRIANGLE)) {
        if (!inspecting) {
            inspecting = 1;
            inspection_index = 0;
        } else if (press & (PAD_BUTTON_TRIANGLE | PAD_BUTTON_CANCEL | PAD_BUTTON_CROSS)) {
            inspecting = 0;
        } else if (repeat & PAD_DIRECTION_MASK) {
            inspection_index += repeat & (PAD_DIRECTION_RIGHT | PAD_DIRECTION_DOWN) ? 1 : -1;
        } else return 0;
        stopped = inspecting ? !tcg_inspect(match, inspection_index, &frame)
                             : !tcg_show(match, frame.cursor, -1, &frame);
        draw_selection();
        ++revision;
        return 0;
    } else if (frame.cpu) {
        if (--cpu_delay > 0) return 0;
        stopped = !tcg_play(match, 0, &frame);
    } else if (press & PAD_BUTTON_CROSS) {
        SD_SEPlayFull(frame.grouped ? SD_SE_DECIDE : SD_SE_COMMIT);
        stopped = !tcg_play(match, frame.choice, &frame);
    } else if (frame.submenu && (press & PAD_BUTTON_CANCEL)) {
        SD_SEPlayFull(SD_SE_CANCEL);
        stopped = !tcg_back(match, &frame);
        draw_selection();
        ++revision;
        return 0;
    } else if ((repeat & PAD_DIRECTION_MASK) || (press & (PAD_BUTTON_SQUARE | PAD_BUTTON_CANCEL))) {
        int page = -1, cursor = frame.cursor;
        if (press & PAD_BUTTON_SQUARE) {
            if (frame.submenu || frame.placing || frame.hand_size[0] <= TCG_HAND_PAGE) return 0;
            page = frame.hand_start / TCG_HAND_PAGE + 1;
        } else if (press & PAD_BUTTON_CANCEL) {
            if (frame.pass < 0) return 0;
            cursor = frame.pass;
        } else {
            int delta = repeat & (PAD_DIRECTION_RIGHT | PAD_DIRECTION_DOWN) ? 1 : -1;
            cursor = (cursor + delta + frame.choices) % frame.choices;
        }
        SD_SEPlayFull(SD_SE_CURSOR);
        stopped = !tcg_show(match, cursor, page, &frame);
        draw_selection();
        ++revision;
        return 0;
    } else return 0;
    if (!stopped) project();
    ++revision;
    return 0;
}

unsigned TcgDuel_Signature(void)
{
    return visible ? revision | 0x80000000u : 0;
}

static void draw_box(MenuCanvas *canvas, int x, int y, int w, int h, int border)
{
    if (BoxArt_Ready()) {
        DiscArt_Draw(canvas, BoxArt_Part(0), x, y, w, border);
        DiscArt_Draw(canvas, BoxArt_Part(1), x, y + border, w, h - 2 * border);
        DiscArt_Draw(canvas, BoxArt_Part(2), x, y + h - border, w, border);
    } else {
        for (int row = 0; row < h; ++row)
            for (int col = 0; col < w; ++col)
                OverlayText_Blend(canvas, x + col, y + row, 0x161120, 225);
    }
}

void TcgDuel_Draw(MenuCanvas *canvas, int *x, int *y, int *w, int *h)
{
    int vx, vy, vw, vh;
    *x = *y = *w = *h = 0;
    if (!visible) return;
    FusionHelper_GetViewport(&vx, &vy, &vw, &vh);
    if (vw <= 0 || vh < 120) return;
    /* Reuse the campaign dialogue frame and the port's text renderer. */
    *w = vw * 94 / 100;
    *h = vh * 17 / 100;
    *x = vx + (vw - *w) / 2;
    *y = vy + vh - *h;
    int border = vh / 32, pad = *w / 15;
    draw_box(canvas, *x, *y, *w, *h, border);
    const char *lines[] = {frame.status, frame.action};
    for (int i = 0; i < 2; ++i) {
        int pixels = vh / (i ? 22 : 28);
        while (pixels > 10 && OverlayText_Width(lines[i], pixels) > *w - 2 * pad) --pixels;
        OverlayText_Draw(canvas, *x + pad, *y + *h * (i ? 2 : 1) / 3, *x + *w - pad,
                         lines[i], pixels, i ? 0xffffff : 0xffd877);
    }
    if (!inspecting && !stopped && frame.submenu) {
        int count = frame.choices > 3 ? 3 : frame.choices;
        int row_h = vh / 13, box_w = vw * 2 / 3;
        int box_h = row_h * count + 2 * border;
        int box_x = vx + (vw - box_w) / 2;
        int box_y = vy + vh * 51 / 100 - box_h;
        int margin = box_w / 14;
        draw_box(canvas, box_x, box_y, box_w, box_h, border);
        for (int i = 0; i < count; ++i) {
            const char *option = frame.options[i];
            int pixels = vh / 19;
            while (pixels > 10 && OverlayText_Width(option, pixels) > box_w - 2 * margin) --pixels;
            OverlayText_Draw(canvas, box_x + margin, box_y + border + row_h * (2 * i + 1) / 2,
                             box_x + box_w - margin, option, pixels,
                             option[0] == '>' ? 0xffd877 : 0xffffff);
        }
        *h += *y - box_y;
        *y = box_y;
    }
}
#endif
