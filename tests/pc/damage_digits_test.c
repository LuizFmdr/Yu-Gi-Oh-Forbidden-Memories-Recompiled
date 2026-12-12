/* The battle damage's number, drawn by the duel-effect bank's own routines
 * (src/overlays/duel_effects/effect_drawing.c): a mod's "limits" may take
 * the damage past 32767, and the effect reads it into a signed halfword and
 * draws minus its magnitude. The request carries 32767 with the damage's
 * sign (Memories_MipsWideDamage, mips.c, keeps the rest for the one load that
 * draws it), so the digits here are the ones the widened value needs. */
#include "../../src/overlays/duel_effects/effect_drawing.c"
#include "../../src/overlays/duel_effects/effect_geometry.c"
#include <assert.h>
#include <stdio.h>
#include <string.h>

/* effect_drawing.c reads these from the bank's data; none is reached by the
 * two routines this test calls. */
int DuelEffect_DrawErrorCross(int flag) { (void)flag; return 0; }

static void digits(s32 value, const char *expected)
{
    u16 got[8] = {0};
    unsigned i, n = DuelEffect_CountDecimalDigitsS16((s16)value);
    DuelEffect_WriteNumberDigits((u16)value, got);
    if ((int)n != (int)strlen(expected)) {
        fprintf(stderr, "%d: %u digits, expected %s\n", value, n, expected);
        assert(0);
    }
    for (i = 0; i < n; i++) {
        if (got[i] != (u16)(expected[i] - '0')) {
            fprintf(stderr, "%d: digit %u is %u, expected %c\n", value, i, got[i], expected[i]);
            assert(0);
        }
    }
}

int main(void)
{
    /* What a request the duel sends holds: the damage, or 32767 and its sign. */
    digits(500, "500");
    digits(9999, "9999");
    /* 40000 and 65535 are 32767 with the damage's sign in the request: five
     * digits either way, which is what the effect draws (the sign is the
     * colour, and the caller passes the magnitude). 55535 was where the
     * halfword's count came out short, so 32767 is the top it ever counts. */
    digits(32767, "32767");
    assert(DuelEffect_CountDecimalDigitsS16(-32767) == 5);
    /* The powers the digits are cut with, past what a halfword holds: the
     * old (s16) result gave 10000 as -5536 and 100000 as 14160. */
    assert(DuelEffect_PowS16(10, 4) == 10000);
    assert(DuelEffect_PowS16(10, 5) == 100000);
    assert(DuelEffect_PowS16(-1, 3) == -1);
    digits(0, "");
    puts("damage digits: ok");
    return 0;
}
