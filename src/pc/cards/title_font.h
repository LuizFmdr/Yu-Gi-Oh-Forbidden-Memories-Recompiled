#ifndef MEMORIES_PC_TITLE_FONT_H
#define MEMORIES_PC_TITLE_FONT_H
/* A frame style's own font for the card's name: "title": {"font": "file.ttf"}
 * in a "card_layout" (notes/modding.md). The name plate the disc or a mod
 * gives is drawn anew in it, at 1x here and at the HD text's size in
 * hd_text.c. No style with a font, no change. */

/* The style's font for `card`'s name, "" for none (or one that is no font,
 * which its mod is told), and its height in *size (a plate's pixels). */
const char *TitleFont_Of(int card, int *size);
/* `card`'s name plate (CARD_TITLE_BYTES, as the card's record has it), about
 * to go to VRAM: set in its style's font. A plate that is a picture of the
 * mod's ("title" in the card's entry) or a card pack's stays as it is. */
void TitleFont_Apply(int card, void *plate);

#endif
