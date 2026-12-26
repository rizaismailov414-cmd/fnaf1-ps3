#include <stdio.h>
#include "office.h"
#include "gfx.h"
#include "ai.h"
#include "audio.h"
#include "secrets.h"

#define OFFICE_W 1600
#define SCROLL_SPEED 520.0f
#define DOOR_W 260
#define DOOR_H 580
#define DOOR_Y 140
#define LEFT_X 40
#define RIGHT_X 1300

static Image *office, *doors[2], *enemies[ENEMY_COUNT];

void office_load(void)
{
    static const char *enemy_files[ENEMY_COUNT] = {
        "enemy_left.png", "enemy_right.png", "enemy_runner.png", "enemy_boss.png"
    };
    int i;
    office = gfx_load_png("office.png");
    doors[0] = gfx_load_png("door_left.png");
    doors[1] = gfx_load_png("door_right.png");
    for (i = 0; i < ENEMY_COUNT; i++)
        enemies[i] = gfx_load_png(enemy_files[i]);
}

void office_unload(void)
{
    int i;
    gfx_free(office);
    gfx_free(doors[0]);
    gfx_free(doors[1]);
    for (i = 0; i < ENEMY_COUNT; i++)
        gfx_free(enemies[i]);
}

void office_draw_enemy(int enemy, int x, int y)
{
    static const uint32_t colors[ENEMY_COUNT] = { 0x2255AA, 0x22884A, 0xAA5522, 0x772288 };
    static const char *labels[ENEMY_COUNT] = { "LEFT", "RIGHT", "RUNNER", "BOSS" };
    gfx_sprite(enemies[enemy], x, y, 220, 440, colors[enemy], labels[enemy]);
}

void office_update(GameState *g, const Input *in, float dt)
{
    if (!g->tablet) {
        g->office_x += in->scroll * SCROLL_SPEED * dt;
        if (g->office_x < 0) g->office_x = 0;
        if (g->office_x > OFFICE_W - SCREEN_W) g->office_x = OFFICE_W - SCREEN_W;
    }
    if (g->blackout_timer > 0)
        return;
    if (in->r1 && !g->tablet) {
        g->tablet = 1;
        g->light = 0;
        audio_play(SND_CAMERA);
    } else if (in->l1 && g->tablet) {
        g->tablet = 0;
        audio_play(SND_CAMERA);
    }
    if (g->tablet)
        return;                 /* двери и свет - только с опущенным планшетом */
    if ((in->l3 || in->select) && g->office_x <= 100)
        secrets_honk();
    if (in->square) { g->left_door = !g->left_door; audio_play(SND_DOOR); }
    if (in->circle) { g->right_door = !g->right_door; audio_play(SND_DOOR); }
    if (in->triangle) g->light = !g->light;
}

static void draw_side(const GameState *g, int side, int x)
{
    int e;
    if (g->light) {
        gfx_blend(x, DOOR_Y, DOOR_W, DOOR_H, 0xFFE8A0, 90);
        for (e = 0; e < ENEMY_COUNT; e++)
            if (side == 0 ? ai_at_left_door(e) : ai_at_right_door(e))
                office_draw_enemy(e, x + 20, DOOR_Y + 90);
    }
    if (side == 0 ? g->left_door : g->right_door)
        gfx_sprite(doors[side], x, DOOR_Y, DOOR_W, DOOR_H, 0x666A70,
                   side == 0 ? "LEFT DOOR" : "RIGHT DOOR");
}

void office_draw(const GameState *g)
{
    int cam = (int)g->office_x;
    const Image *secret = secrets_office_image();
    const Image *bg = secret ? secret : office;
    if (bg) {
        gfx_rect(0, 0, SCREEN_W, SCREEN_H, 0);
        gfx_draw(bg, -cam, 0);
    } else {
        /* без картинок секретный офис виден по фиолетовым стенам */
        gfx_rect(0, 0, SCREEN_W, SCREEN_H, secrets_office_active() ? 0x3A1840 : 0x2B2620);
        gfx_frame(-cam + 4, 4, OFFICE_W - 8, SCREEN_H - 8, 0x8A7A60, 6);
        gfx_rect(LEFT_X - cam, DOOR_Y, DOOR_W, DOOR_H, 0x08080A);
        gfx_rect(RIGHT_X - cam, DOOR_Y, DOOR_W, DOOR_H, 0x08080A);
        gfx_frame(LEFT_X - cam - 8, DOOR_Y - 8, DOOR_W + 16, DOOR_H + 8, 0xB09060, 8);
        gfx_frame(RIGHT_X - cam - 8, DOOR_Y - 8, DOOR_W + 16, DOOR_H + 8, 0xB09060, 8);
        gfx_sprite(NULL, 520 - cam, 520, 560, 200, 0x5A3A22, "DESK");
    }
    draw_side(g, 0, LEFT_X - cam);
    draw_side(g, 1, RIGHT_X - cam);
    if (g->blackout_timer > 0)
        gfx_blend(0, 0, SCREEN_W, SCREEN_H, 0, 225);
}

void office_draw_hud(const GameState *g)
{
    char s[64];
    int i, usage = state_usage(g), hour = state_hour(g);

    snprintf(s, sizeof(s), "%d AM", hour == 0 ? 12 : hour);
    gfx_text(1100, 24, 5, 0xFFFFFF, s);
    snprintf(s, sizeof(s), "NIGHT %d", g->night);
    gfx_text(1100, 72, 3, 0xCCCCCC, s);
    snprintf(s, sizeof(s), "POWER %.1f%%", g->power);
    gfx_text(32, 650, 3, g->power < 20 ? 0xFF4040 : 0xFFFFFF, s);
    for (i = 0; i < usage; i++)
        gfx_rect(32 + i * 26, 685, 20, 20, i < 2 ? 0x30D050 : i < 4 ? 0xE0C020 : 0xE03030);
}
