#ifndef SECRETS_H
#define SECRETS_H
#include "game_state.h"
#include "gfx.h"

#ifndef PHANTOM_CHANCE
#define PHANTOM_CHANCE 1000       /* 1 к N при переключении на CAM 2B; для теста поставьте 2 */
#endif
#define PHANTOM_DELAY 1.5f
#define SECRET_CAM_PERCENT 3
#define OFFICE_SECRET_PERCENT 5
#define SCREEN_SECRET_PERCENT 1
#define HALLUC_PERCENT 5

void secrets_reset(void);                              /* в начале смены и в конце */
void secrets_cam_opened(const GameState *g, int switched);
int secrets_update(const GameState *g, float dt);      /* 1 - пора запускать скример */
int secrets_cam_draw(int cam);                         /* 1 - кадр камеры подменён */
void secrets_draw_overlay(const GameState *g);
void secrets_honk(void);
const Image *secrets_office_image(void);
int secrets_office_active(void);
/* base = "title" или "gameover": с шансом 1% берётся base_secret.png */
Image *secrets_load_screen(const char *base);
#endif
