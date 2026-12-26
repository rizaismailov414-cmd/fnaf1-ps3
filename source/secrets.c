#include <stdio.h>
#include "secrets.h"
#include "ai.h"
#include "audio.h"

typedef enum { PHANTOM_NONE, PHANTOM_ON_CAM, PHANTOM_IN_OFFICE } Phantom;

static Phantom phantom;
static float phantom_timer, halluc_wait, halluc_left;
static Image *cam_image, *phantom_image, *halluc_image, *office_image;
static int cam_override = -1, halluc_index, office_secret;

static float next_halluc_wait(void) { return (float)rng_range(30, 60); }

static void drop_cam_override(void)
{
    gfx_free(cam_image);
    cam_image = NULL;
    cam_override = -1;
}

static void drop_phantom(void)
{
    gfx_free(phantom_image);
    phantom_image = NULL;
    phantom = PHANTOM_NONE;
}

void secrets_reset(void)
{
    drop_cam_override();
    drop_phantom();
    gfx_free(halluc_image);
    gfx_free(office_image);
    halluc_image = office_image = NULL;
    office_secret = 0;
    halluc_left = 0;
    halluc_wait = next_halluc_wait();
}

/* "обычный враг в кадре": спрятанный бегун (фаза 0) не считается */
static int room_occupied(int cam)
{
    int e;
    for (e = 0; e < ENEMY_COUNT; e++)
        if (ai_enemy_in_cam(e, cam) && !(e == ENEMY_RUNNER && ai_runner_phase() == 0))
            return 1;
    return 0;
}

void secrets_cam_opened(const GameState *g, int switched)
{
    const char *file = NULL;
    int cam = g->cam;

    drop_cam_override();
    if (switched && cam == CAM_2B && phantom == PHANTOM_NONE &&
        !ai_enemy_in_cam(ENEMY_LEFT, cam) && rng_range(1, PHANTOM_CHANCE) == 1) {
        phantom = PHANTOM_ON_CAM;
        phantom_image = gfx_load_png("phantom_office.png"); /* заранее, без подвисания */
        cam_image = gfx_load_png("cam_2b_secret.png");
        cam_override = cam;
        audio_play(SND_LAUGH);
        return;
    }
    if (cam == CAM_1A) file = "cam_1a_secret.png";
    else if (cam == CAM_RUNNER) file = "cam_1c_secret.png";
    else if (cam == CAM_4B) file = "cam_4b_secret.png";
    else if (cam == CAM_5) file = "cam_5_secret.png";
    if (file && !room_occupied(cam) && rng_chance(SECRET_CAM_PERCENT)) {
        cam_image = gfx_load_png(file);
        cam_override = cam;      /* без файла будет заглушка */
    }
}

int secrets_cam_draw(int cam)
{
    if (cam != cam_override)
        return 0;
    if (cam_image) {
        gfx_draw_fit(cam_image);
    } else {
        gfx_rect(60, 60, 1160, 600, 0x302800);
        gfx_frame(60, 60, 1160, 600, 0xE0C000, 8);
        gfx_text_center(340, 6, 0xE0C000, "SECRET FRAME");
    }
    return 1;
}

int secrets_update(const GameState *g, float dt)
{
    /* подмена кадра пропадает, если планшет убран или в комнату зашли */
    if (cam_override >= 0 && (!g->tablet || g->cam != cam_override || room_occupied(cam_override)))
        drop_cam_override();

    if (g->blackout_timer > 0) {
        drop_phantom();
    } else if (phantom == PHANTOM_ON_CAM && !g->tablet) {
        phantom = PHANTOM_IN_OFFICE;
        phantom_timer = 0;
    } else if (phantom == PHANTOM_IN_OFFICE) {
        if (g->tablet) {
            drop_phantom();              /* успел поднять планшет */
        } else {
            phantom_timer += dt;
            if (phantom_timer >= PHANTOM_DELAY)
                return 1;
        }
    }

    if (halluc_left > 0) {
        halluc_left -= dt;
        if (halluc_left <= 0) {
            gfx_free(halluc_image);
            halluc_image = NULL;
        }
    } else if ((halluc_wait -= dt) <= 0) {
        halluc_wait = next_halluc_wait();
        if (rng_chance(HALLUC_PERCENT)) {
            char name[32];
            halluc_index = rng_range(1, 3);
            snprintf(name, sizeof(name), "hallucination_%02d.png", halluc_index);
            halluc_image = gfx_load_png(name);
            halluc_left = 0.8f;
            audio_play(SND_STATIC);
        }
    }
    return 0;
}

void secrets_draw_overlay(const GameState *g)
{
    if (phantom == PHANTOM_IN_OFFICE && !g->tablet) {
        if (phantom_image)
            gfx_draw(phantom_image, (SCREEN_W - phantom_image->w) / 2, SCREEN_H - phantom_image->h);
        else
            gfx_sprite(NULL, 490, 220, 300, 500, 0xB09000, "PHANTOM");
    }
    if (halluc_left > 0 && ((int)(halluc_left * 16) & 1)) {   /* мигание */
        if (halluc_image) {
            gfx_draw_fit_alpha(halluc_image, 110);
        } else {
            gfx_blend(0, 0, SCREEN_W, SCREEN_H, 0x600010, 90);
            gfx_text_center(200 + halluc_index * 60, 8, 0xFFB0B0, "HALLUCINATION");
        }
    }
}

void secrets_honk(void)
{
    audio_play(SND_HONK);
    if (!office_secret && rng_chance(OFFICE_SECRET_PERCENT)) {
        office_secret = 1;
        office_image = gfx_load_png("office_secret.png");
    }
}

const Image *secrets_office_image(void) { return office_image; }
int secrets_office_active(void) { return office_secret; }

Image *secrets_load_screen(const char *base)
{
    char name[48];
    Image *img = NULL;
    if (rng_chance(SCREEN_SECRET_PERCENT)) {
        snprintf(name, sizeof(name), "%s_secret.png", base);
        img = gfx_load_png(name);
    }
    if (!img) {
        snprintf(name, sizeof(name), "%s.png", base);
        img = gfx_load_png(name);
    }
    return img;
}
