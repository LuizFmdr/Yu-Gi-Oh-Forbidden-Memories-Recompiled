#include "title_font.h"
#include "art.h"
#include "card_layout.h"
#include "cards.h"
#include "pc/mods/mods.h"
#include <stdio.h>
#include <string.h>

const char *TitleFont_Of(int card, int *size)
{
    static char refused[1024];   /* the last font that would not open, noted once */
    int mod;
    const char *font = CardLayout_TitleFont(card, size, &mod);
    if (!*font || CardArt_FontOpens(font)) return font;
    if (strcmp(refused, font)) {
        snprintf(refused, sizeof(refused), "%s", font);
        Mods_Note(Mods_Id(mod), "card_layout: \"title\" \"font\": %s is not a font it could read", font);
    }
    return "";
}

void TitleFont_Apply(int card, void *plate)
{
    char name[128];
    int size;
    const char *font;
    if (Cards_ArtOverrideFired() || Cards_HasTitlePicture(card)) return;
    font = TitleFont_Of(card, &size);
    if (*font && Cards_NameUtf8(card, name, sizeof(name))) CardArt_TitleFromNameIn(font, size, name, plate);
}
