#ifndef CAMERAS_H
#define CAMERAS_H
#include "game_state.h"

void cameras_load(void);
void cameras_unload(void);
void cameras_reset(void);    /* в начале смены */
void cameras_update(GameState *g, const Input *in);
void cameras_draw(const GameState *g);
#endif
