#include <string.h>
#include "ai.h"
#include "audio.h"

#define AT_DOOR (-1)
#define RUN_TIME 4.0f
#define DOOR_GRACE 4.0f   /* минимум секунд на реакцию у двери */

typedef struct {
    int step;             /* позиция в маршруте */
    float timer, at_door;
} Walker;

/* Маршруты (номера камер с нуля), последняя точка - дверь */
static const int route_left[]  = { 0, 1, 3, 4, AT_DOOR };
static const int route_right[] = { 0, 6, 7, 5, 8, 9, AT_DOOR };
static const int route_boss[]  = { 10, 5, 7, 8, 9, AT_DOOR };

static const int levels[NIGHT_HARD][ENEMY_COUNT] = {
    {  3,  3,  2,  0 },
    {  5,  5,  4,  2 },
    {  8,  8,  7,  4 },
    { 11, 11, 10,  7 },
    { 15, 15, 13, 11 },
    { 18, 18, 17, 15 },
};

static Walker walkers[ENEMY_COUNT];
static int night_index, runner_phase, custom_mode, custom_levels[ENEMY_COUNT];
static float runner_neglect, runner_attention, runner_run;

void ai_reset(int night, const int *custom)
{
    custom_mode = custom != NULL;
    if (custom)
        memcpy(custom_levels, custom, sizeof(custom_levels));
    memset(walkers, 0, sizeof(walkers));
    night_index = (night > NIGHT_HARD ? NIGHT_HARD : night) - 1;
    runner_phase = 0;
    runner_neglect = runner_attention = runner_run = 0;
}

static int level_of(int enemy, int hour)
{
    int level;
    if (custom_mode)
        return custom_levels[enemy];   /* ровно то, что выставил игрок */
    level = levels[night_index][enemy];
    if (level == 0)
        return 0;
    level += (hour >= 4) ? 3 : (hour >= 2) ? 1 : 0;
    return level > 20 ? 20 : level;
}

static const int *route_of(int enemy)
{
    return enemy == ENEMY_LEFT ? route_left : enemy == ENEMY_RIGHT ? route_right : route_boss;
}

static int cam_of(int enemy)
{
    return route_of(enemy)[walkers[enemy].step];
}

int ai_enemy_in_cam(int enemy, int cam)
{
    if (enemy == ENEMY_RUNNER)
        return (cam == CAM_RUNNER && runner_phase < 3) || (cam == CAM_RUNWAY && runner_phase == 3);
    return cam_of(enemy) == cam;
}

int ai_at_left_door(int enemy) { return enemy == ENEMY_LEFT && cam_of(enemy) == AT_DOOR; }

int ai_at_right_door(int enemy)
{
    return (enemy == ENEMY_RIGHT || enemy == ENEMY_BOSS) && cam_of(enemy) == AT_DOOR;
}

int ai_runner_phase(void) { return runner_phase; }
float ai_runner_run(void) { return runner_run / RUN_TIME; }

static void move_walker(GameState *g, int enemy, float dt)
{
    static const float interval[ENEMY_COUNT] = { 4.9f, 5.3f, 0, 6.1f };
    Walker *w = &walkers[enemy];
    int left = (enemy == ENEMY_LEFT);
    int old_cam = cam_of(enemy), new_cam;

    if (old_cam == AT_DOOR)
        w->at_door += dt;
    /* Босс замирает, пока игрок смотрит на его камеру */
    if (enemy == ENEMY_BOSS && g->tablet && g->cam == old_cam)
        return;

    w->timer += dt;
    if (w->timer < interval[enemy])
        return;
    w->timer = 0;
    if (rng_range(1, 20) > level_of(enemy, state_hour(g)))
        return;

    if (old_cam == AT_DOOR) {
        int closed = left ? g->left_door : g->right_door;
        if (closed) {                       /* отступает назад */
            w->step = (enemy == ENEMY_BOSS) ? 1 : rng_range(0, 1);
            audio_play(SND_STEPS);
        } else if (w->at_door >= DOOR_GRACE) {
            g->caught = 1;
        }
        return;
    }
    w->step++;
    w->at_door = 0;
    new_cam = cam_of(enemy);
    if (new_cam == AT_DOOR || new_cam == CAM_AUDIO_ONLY)
        audio_play(SND_STEPS);
    if (g->tablet && (g->cam == old_cam || g->cam == new_cam))
        g->static_burst = 0.5f;
}

static void move_runner(GameState *g, float dt)
{
    Walker *w = &walkers[ENEMY_RUNNER];
    int watched = g->tablet && g->cam == CAM_RUNNER;
    int level = level_of(ENEMY_RUNNER, state_hour(g));

    if (runner_phase == 3) {
        runner_run += dt;
        if (runner_run < RUN_TIME)
            return;
        if (g->left_door) {
            audio_play(SND_KNOCK);
            state_drain(g, (float)rng_range(1, 6));
            runner_phase = 0;
            runner_run = 0;
        } else {
            g->caught = 1;
        }
        return;
    }

    /* Злится и без присмотра, и от слишком долгого наблюдения */
    if (watched) {
        runner_neglect = 0;
        runner_attention += dt;
    } else {
        runner_neglect += dt;
        runner_attention = runner_attention > dt * 0.5f ? runner_attention - dt * 0.5f : 0;
    }
    w->timer += dt;
    if (w->timer < 6.0f)
        return;
    w->timer = 0;
    if ((runner_neglect > 10.0f || runner_attention > 8.0f) && rng_range(1, 20) <= level) {
        if (++runner_phase == 3) {
            runner_run = 0;
            runner_neglect = runner_attention = 0;
            audio_play(SND_STEPS);
        }
        if (watched)
            g->static_burst = 0.5f;
    }
}

void ai_update(GameState *g, float dt)
{
    if (g->blackout_timer > 0 || g->caught)
        return;
    move_walker(g, ENEMY_LEFT, dt);
    move_walker(g, ENEMY_RIGHT, dt);
    move_walker(g, ENEMY_BOSS, dt);
    move_runner(g, dt);
}
