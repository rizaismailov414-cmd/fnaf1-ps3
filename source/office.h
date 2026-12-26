#ifndef OFFICE_H
#define OFFICE_H
#include "game_state.h"

void office_load(void);
void office_unload(void);
void office_update(GameState *g, const Input *in, float dt);
void office_draw(const GameState *g);
void office_draw_hud(const GameState *g);
/* спрайты врагов общие для офиса и камер */
void office_draw_enemy(int enemy, int x, int y);
#endif
