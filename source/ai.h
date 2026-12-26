#ifndef AI_H
#define AI_H
#include "game_state.h"

enum { ENEMY_LEFT, ENEMY_RIGHT, ENEMY_RUNNER, ENEMY_BOSS, ENEMY_COUNT };

/* custom != NULL только для 7-й ночи: уровни в порядке enum выше */
void ai_reset(int night, const int *custom);
void ai_update(GameState *g, float dt);
int ai_enemy_in_cam(int enemy, int cam);
int ai_at_left_door(int enemy);
int ai_at_right_door(int enemy);
int ai_runner_phase(void);   /* 0..2 в нише, 3 - бежит */
float ai_runner_run(void);   /* 0..1 прогресс бега */
#endif
