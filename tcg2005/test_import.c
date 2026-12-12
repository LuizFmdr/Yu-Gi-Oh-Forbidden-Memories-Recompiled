#include "pc/mods/import.h"
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    if (argc != 3)
        return 2;
    char why[1024] = "";
    ModsImport *archive = Mods_ImportOpen(argv[1], why, sizeof(why));
    if (!archive) {
        fprintf(stderr, "Cannot open mod: %s\n", why);
        return 1;
    }
    ModsImportMod *mod = Mods_ImportMod(archive, 0);
    int ok = Mods_ImportCount(archive) == 1 && mod && !mod->code && !strcmp(mod->id, "tcg2005-preview")
             && Mods_ImportInstall(archive, argv[2], why, sizeof(why));
    Mods_ImportClose(archive);
    if (!ok)
        fprintf(stderr, "Cannot import preview: %s\n", why);
    return !ok;
}
