#ifndef MEMORIES_TCG_DUEL_H
#define MEMORIES_TCG_DUEL_H
#include "pc/platform/menu.h"

int TcgDuel_CopyLimit(int id);
void TcgDuel_Reset(void);
/* Called between the ordinary camera/deck entrance and the result outro.
 * Returns 1 to go back to deck construction without advancing the story. */
int TcgDuel_Update(void);
unsigned TcgDuel_Signature(void);
void TcgDuel_Draw(MenuCanvas *, int *, int *, int *, int *);
#endif
