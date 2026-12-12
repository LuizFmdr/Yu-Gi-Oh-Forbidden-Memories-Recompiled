/* The number the battle's damage is drawn with, by the duel-effect bank's own
 * routine (src/overlays/duel_effects/effect_drawing.c). The effect passes
 * minus the damage's magnitude, for the minus sign in front; a mod's "limits"
 * may take it past 32767, which the request's halfword cannot hold
 * (DuelEffect_SetRequestNumber). Each glyph is read back from the quads. */
#include "../../src/overlays/duel_effects/effect_drawing.c"
#include "../../src/overlays/duel_effects/effect_geometry.c"
#include "game/duel_effect_object_pool.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int DuelEffect_DrawErrorCross(int flag) { (void)flag; return 0; }

static int widths[20], quads, narrow;
static const DuelEffectRequest none;

long RotAverage4(SVECTOR *a, SVECTOR *b, SVECTOR *c, SVECTOR *d, PSXLONG *xy0, PSXLONG *xy1, PSXLONG *xy2,
                 PSXLONG *xy3, PSXLONG *p, PSXLONG *flag)
{
    (void)a; (void)c; (void)d; (void)xy0; (void)xy1; (void)xy2; (void)xy3; (void)p;
    widths[quads++] = a->vx;
    narrow = b->vx;
    *flag = 0;
    return 0;
}

static char shown[20];

void DuelEffect_SubmitOffsetFt4(POLY_FT4 *packet, u16 mode)
{
    (void)mode;
    for (int tile = 0; tile < 12; tile++) {
        if (gDuelEffect_aNumberGlyphRects[tile].x == packet->u0) {
            shown[strlen(shown)] = "0123456789+-"[tile];
            return;
        }
    }
    assert(!"a glyph that is no digit");
}

static void draws(s32 value, const char *expected)
{
    CVECTOR color = {1, 2, 3, 0};
    SVECTOR offset = {0, 0, 0, 0};

    memset(shown, 0, sizeof(shown));
    quads = 0;
    DuelEffect_DrawProjectedNumber(value, &color, &offset, 1, 16, 0);
    if (strcmp(shown, expected)) {
        fprintf(stderr, "%d is drawn as %s, not %s\n", value, shown, expected);
        assert(0);
    }
    /* Never wider than the disc's four digits and sign, 160. */
    assert(narrow - widths[0] <= 160);
}

static void request(s32 damage, s32 number, s32 magnitude)
{
    DuelEffectRequest r = none;

    DuelEffect_SetRequestNumber(&r, damage);
    assert(r.number == number);
    assert(DuelEffect_RequestMagnitude(&r, r.number) == magnitude);
}

int main(void)
{
    for (int tile = 0; tile < 12; tile++) {
        gDuelEffect_aNumberGlyphRects[tile].x = 10 * tile + 1;
    }
    draws(-35, "-35");
    draws(-500, "-500");
    draws(-9999, "-9999");
    draws(1200, "+1200");
    draws(-10000, "-10000");
    draws(-32767, "-32767");
    draws(-35967, "-35967");
    draws(-65535, "-65535");
    request(500, 500, 500);
    request(-500, -500, 500);
    request(32767, 32767, 32767);
    request(40000, 32767, 40000);
    request(-40000, -32767, 40000);
    request(70000, 32767, 65535);
    puts("damage digits: ok");
    return 0;
}
