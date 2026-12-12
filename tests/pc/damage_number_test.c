/* The battle damage's number (pc/cards/damage_number.h): what the effect's
 * request keeps of it and the digits drawn, up to a mod's 65535. */
#include "pc/cards/damage_number.h"
#include <stdio.h>
#include <string.h>

static int failed;

static void expect(int ok, const char *what, int value)
{
    if (!ok) {
        fprintf(stderr, "FAIL: %s, %d\n", what, value);
        failed = 1;
    }
}

/* The effect passes minus the magnitude, for the minus sign in front. */
static void drawn(int value, const char *expected)
{
    unsigned short digits[DAMAGE_NUMBER_DIGITS] = {0};
    char text[DAMAGE_NUMBER_DIGITS + 1] = {0};
    int count = DamageNumber_Digits(value, digits);

    for (int i = 0; i < count; i++) {
        text[i] = (char)('0' + digits[i]);
    }
    expect(!strcmp(text, expected), text, value);
    /* The sign and the digits, no wider than the disc's four and theirs. */
    expect((count + 1) * 2 * DamageNumber_GlyphSize(16, count) <= 5 * 2 * 16, "too wide", value);
}

static void kept(int damage, int number, int shown)
{
    unsigned short magnitude = 7;
    short packed = DamageNumber_Pack(damage, &magnitude);

    expect(packed == number, "the request's number", damage);
    expect(DamageNumber_Magnitude(packed, magnitude) == shown, "the magnitude shown", damage);
}

int main(void)
{
    drawn(-35, "35");
    drawn(-500, "500");
    drawn(1200, "1200");
    drawn(-9999, "9999");
    drawn(-10000, "10000");
    drawn(-32767, "32767");
    drawn(-35967, "35967");
    drawn(-65535, "65535");
    drawn(0, "");
    expect(DamageNumber_GlyphSize(16, 4) == 16 && DamageNumber_GlyphSize(10, 1) == 10, "four digits keep their size", 4);
    kept(0, 0, 0);
    kept(500, 500, 500);
    kept(-500, -500, 500);
    kept(32767, 32767, 32767);
    kept(32768, 32767, 32768);
    kept(-40000, -32767, 40000);
    kept(70000, 32767, 65535);
    if (!failed) {
        puts("damage number: ok");
    }
    return failed;
}
