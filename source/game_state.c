#include <string.h>
#include "game_state.h"

static uint32_t rng_state = 2463534242u;

void rng_seed(uint32_t seed) { rng_state = seed ? seed : 2463534242u; }

uint32_t rng_next(void)
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}

int rng_range(int lo, int hi) { return lo + (int)(rng_next() % (uint32_t)(hi - lo + 1)); }

#define DRAIN_PER_UNIT 0.085f  /* % в секунду на одного потребителя */

void state_reset(GameState *g, int night)
{
    memset(g, 0, sizeof(*g));
    g->night = night;
    g->power = 100.0f;
    g->office_x = 160.0f;
}

int state_usage(const GameState *g)
{
    return 1 + g->left_door + g->right_door + g->light + g->tablet;
}

int state_hour(const GameState *g)
{
    return (int)(g->elapsed / HOUR_SECONDS);
}

void state_drain(GameState *g, float percent)
{
    if (g->blackout_timer > 0)
        return;
    g->power -= percent;
    if (g->power <= 0) {
        g->power = 0;
        g->left_door = g->right_door = g->light = g->tablet = 0;
        g->blackout_timer = (float)rng_range(5, 15);
    }
}

ShiftResult state_update(GameState *g, float dt)
{
    g->elapsed += dt;
    if (g->static_burst > 0)
        g->static_burst -= dt;
    if (g->elapsed >= 6 * HOUR_SECONDS)
        return SHIFT_WON;               /* 6 AM спасает даже без энергии */
    if (g->caught)
        return SHIFT_LOST;
    if (g->blackout_timer > 0) {
        g->blackout_timer -= dt;
        return g->blackout_timer <= 0 ? SHIFT_LOST : SHIFT_RUNNING;
    }
    state_drain(g, DRAIN_PER_UNIT * state_usage(g) * dt);
    return SHIFT_RUNNING;
}
