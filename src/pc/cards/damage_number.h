/* A battle damage as its effect keeps and draws it. A mod's "limits" take it
 * past 32767, which the effect request's halfword cannot hold
 * (notes/gameplay-tables.md, "Limits"). No game types here: the test builds
 * it alone (tests/pc/damage_number_test.c). */
#ifndef PC_DAMAGE_NUMBER_H
#define PC_DAMAGE_NUMBER_H

#define DAMAGE_NUMBER_DIGITS 5

/* The request's halfword for `damage`: itself when it fits, with *magnitude
 * 0, else 32767 with its sign (the number's colour) and *magnitude the whole
 * of it without the sign, up to 65535. */
static __inline__ short DamageNumber_Pack(int damage, unsigned short *magnitude)
{
    int size = damage < 0 ? -damage : damage;

    *magnitude = 0;
    if (size <= 32767) {
        return (short)damage;
    }
    *magnitude = (unsigned short)(size > 65535 ? 65535 : size);
    return damage < 0 ? -32767 : 32767;
}

/* What is drawn for that halfword, without its sign. */
static __inline__ int DamageNumber_Magnitude(int number, unsigned short magnitude)
{
    int size = number < 0 ? -number : number;

    return size == 32767 && magnitude > 32767 ? magnitude : size;
}

/* The digits of `value`, first to last, its sign left out: how many (none
 * for 0, as the disc's routine has it). */
static __inline__ int DamageNumber_Digits(int value, unsigned short digits[DAMAGE_NUMBER_DIGITS])
{
    int rest, count = 0, i;

    value = value < 0 ? -value : value;
    value = value > 99999 ? 99999 : value;
    for (rest = value; rest > 0; rest /= 10) {
        count++;
    }
    for (i = count - 1; i >= 0; i--) {
        digits[i] = (unsigned short)(value % 10);
        value /= 10;
    }
    return count;
}

/* Half a glyph's width. Five digits, which the disc's cards never deal, are
 * drawn with their sign as wide as four and its own, so they stay on the
 * screen. */
static __inline__ int DamageNumber_GlyphSize(int size, int count)
{
    return count > 4 ? size * 5 / (count + 1) : size;
}
#endif
