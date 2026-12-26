#include <stdio.h>
#include "cameras.h"
#include "gfx.h"
#include "ai.h"
#include "audio.h"
#include "office.h"
#include "secrets.h"

static Image *views[NUM_CAMS];
static const char *rooms[NUM_CAMS] = {
    "MAIN HALL", "WEST GALLERY", "SEALED NICHE", "WEST CORRIDOR", "WEST DOOR",
    "BOILER ROOM", "EAST GALLERY", "ARCHIVE", "EAST CORRIDOR", "EAST DOOR", "LOADING DOCK"
};
/* подписи на экране; файлы по-прежнему cam_01..cam_11 */
static const char *codes[NUM_CAMS] = {
    "1A", "1B", "1C", "2A", "2B", "6", "4A", "3", "7", "4B", "5"
};
static int was_up;
/* кнопки миниатюрной карты */
static const int map_xy[NUM_CAMS][2] = {
    {1040,420}, {940,470}, {840,520}, {940,540}, {940,610}, {1140,520},
    {1140,470}, {1180,570}, {1100,590}, {1100,650}, {1180,420}
};

void cameras_load(void)
{
    char name[32];
    int i;
    for (i = 0; i < NUM_CAMS; i++) {
        snprintf(name, sizeof(name), "cam_%02d.png", i + 1);
        views[i] = (i == CAM_AUDIO_ONLY) ? NULL : gfx_load_png(name);
    }
}

void cameras_unload(void)
{
    int i;
    for (i = 0; i < NUM_CAMS; i++)
        gfx_free(views[i]);
}

void cameras_reset(void)
{
    was_up = 0;
}

void cameras_update(GameState *g, const Input *in)
{
    int step = (in->right || in->down) - (in->left || in->up);
    int raised = g->tablet && !was_up;

    was_up = g->tablet;
    if (!g->tablet)
        return;
    if (step) {
        g->cam = (g->cam + step + NUM_CAMS) % NUM_CAMS;
        g->static_burst = 0.2f;
        audio_play(SND_CAMERA);
        secrets_cam_opened(g, 1);
    } else if (raised) {
        secrets_cam_opened(g, 0);
    }
}

void cameras_draw(const GameState *g)
{
    char s[64];
    int i, cam = g->cam;

    gfx_rect(0, 0, SCREEN_W, SCREEN_H, 0);
    if (secrets_cam_draw(cam)) {
        /* секретный кадр: обычных врагов в нём нет */
    } else if (cam != CAM_AUDIO_ONLY) {
        if (views[cam]) {
            gfx_draw_fit(views[cam]);
        } else {
            gfx_rect(60, 60, 1160, 600, 0x1C2A30 + (uint32_t)cam * 0x030201);
            gfx_frame(60, 60, 1160, 600, 0x7090A0, 6);
            gfx_text_center(140, 4, 0x80A0B0, rooms[cam]);
        }
        for (i = 0; i < ENEMY_COUNT; i++) {
            int x = 180 + i * 190;
            if (!ai_enemy_in_cam(i, cam))
                continue;
            if (i == ENEMY_RUNNER) {
                if (ai_runner_phase() == 3)
                    x = 900 - (int)(ai_runner_run() * 800);
                else if (ai_runner_phase() == 0)
                    continue;            /* фаза 0: спрятан */
                else                     /* 1 выглядывает, 2 вышел */
                    x = ai_runner_phase() == 1 ? -110 : 300;
            }
            office_draw_enemy(i, x, 230);
        }
    } else {
        gfx_text_center(330, 6, 0xC0C0C0, "AUDIO ONLY");
    }
    gfx_noise(g->static_burst > 0 ? 170 : cam == CAM_AUDIO_ONLY ? 70 : 35);

    snprintf(s, sizeof(s), "CAM %s  %s", codes[cam], rooms[cam]);
    gfx_text(32, 32, 4, 0xFFFFFF, s);
    for (i = 0; i < NUM_CAMS; i++) {
        gfx_rect(map_xy[i][0], map_xy[i][1], 52, 34, i == cam ? 0x2E9E40 : 0x303840);
        gfx_frame(map_xy[i][0], map_xy[i][1], 52, 34, 0xD0D0D0, 2);
        gfx_text(map_xy[i][0] + 14, map_xy[i][1] + 10, 2, 0xFFFFFF, codes[i]);
    }
}
