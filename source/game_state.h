#ifndef GAME_STATE_H
#define GAME_STATE_H
#include "common.h"

typedef enum { SHIFT_RUNNING, SHIFT_WON, SHIFT_LOST } ShiftResult;

typedef struct {
    int night;                 /* 1..5 */
    float elapsed, power;      /* секунды смены, проценты */
    int left_door, right_door; /* 1 = закрыта */
    int light, tablet, cam;
    float office_x;            /* 0..320 */
    float blackout_timer;      /* >0: энергия кончилась */
    float static_burst;        /* сильные помехи после событий */
    int caught;                /* враг проник в офис */
} GameState;

void state_reset(GameState *g, int night);
void state_drain(GameState *g, float percent);
int state_usage(const GameState *g);
int state_hour(const GameState *g);   /* 0 = 12 AM */
ShiftResult state_update(GameState *g, float dt);
#endif
