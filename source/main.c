#include <stdio.h>
#include <string.h>
#include <ppu-types.h>
#include <sys/process.h>
#include <sys/systime.h>
#include <sysutil/sysutil.h>
#include <io/pad.h>

#include "common.h"
#include "gfx.h"
#include "video.h"
#include "audio.h"
#include "game_state.h"
#include "ai.h"
#include "office.h"
#include "cameras.h"
#include "gameover.h"
#include "secrets.h"

SYS_PROCESS_PARAM(1001, 0x100000);

typedef enum { SCREEN_TITLE, SCREEN_CUSTOM, SCREEN_SHIFT, SCREEN_LOST, SCREEN_WON, SCREEN_COMPLETE } Screen;

static volatile int running = 1, menu_open = 0;

static void sysutil_callback(u64 status, u64 param, void *userdata)
{
    (void)param;
    (void)userdata;
    if (status == SYSUTIL_EXIT_GAME) running = 0;
    else if (status == SYSUTIL_MENU_OPEN) menu_open = 1;
    else if (status == SYSUTIL_MENU_CLOSE) menu_open = 0;
}

static int pump(void)
{
    sysUtilCheckCallback();
    return running;
}

enum { B_CROSS = 1, B_SQUARE = 2, B_CIRCLE = 4, B_TRIANGLE = 8, B_L1 = 16, B_R1 = 32,
       B_LEFT = 64, B_RIGHT = 128, B_UP = 256, B_DOWN = 512,
       B_L3 = 1024, B_SELECT = 2048, B_START = 4096 };

/* Читает первый подключённый DualShock 3 */
static void read_input(Input *in)
{
    static unsigned held, previous;
    static float stick_x, stick_y;
    padInfo info;
    padData d;
    unsigned now, pressed;
    int i;

    memset(in, 0, sizeof(*in));
    if (ioPadGetInfo(&info) != 0)
        return;
    for (i = 0; i < MAX_PORT_NUM; i++)
        if (info.status[i])
            break;
    if (i == MAX_PORT_NUM) {
        held = previous = 0;
        stick_x = stick_y = 0;
        return;
    }
    /* len == 0: изменений нет, оставляем прошлое состояние */
    if (ioPadGetData(i, &d) == 0 && d.len > 0) {
        held = (d.BTN_CROSS ? B_CROSS : 0) | (d.BTN_SQUARE ? B_SQUARE : 0) |
               (d.BTN_CIRCLE ? B_CIRCLE : 0) | (d.BTN_TRIANGLE ? B_TRIANGLE : 0) |
               (d.BTN_L1 ? B_L1 : 0) | (d.BTN_R1 ? B_R1 : 0) |
               (d.BTN_LEFT ? B_LEFT : 0) | (d.BTN_RIGHT ? B_RIGHT : 0) |
               (d.BTN_UP ? B_UP : 0) | (d.BTN_DOWN ? B_DOWN : 0) |
               (d.BTN_L3 ? B_L3 : 0) | (d.BTN_SELECT ? B_SELECT : 0) |
               (d.BTN_START ? B_START : 0);
        stick_x = ((int)d.ANA_L_H - 128) / 127.0f;
        stick_y = ((int)d.ANA_L_V - 128) / 127.0f;
    }
    now = held;
    /* стик как виртуальные направления (для камер) */
    if (stick_x < -0.6f) now |= B_LEFT;
    if (stick_x > 0.6f) now |= B_RIGHT;
    if (stick_y < -0.6f) now |= B_UP;
    if (stick_y > 0.6f) now |= B_DOWN;
    pressed = now & ~previous;
    previous = now;

    in->cross = !!(pressed & B_CROSS);   in->square = !!(pressed & B_SQUARE);
    in->circle = !!(pressed & B_CIRCLE); in->triangle = !!(pressed & B_TRIANGLE);
    in->l1 = !!(pressed & B_L1);         in->r1 = !!(pressed & B_R1);
    in->left = !!(pressed & B_LEFT);     in->right = !!(pressed & B_RIGHT);
    in->up = !!(pressed & B_UP);         in->down = !!(pressed & B_DOWN);
    in->l3 = !!(pressed & B_L3);         in->select = !!(pressed & B_SELECT);
    in->start = !!(pressed & B_START);
    if (held & B_LEFT) in->scroll = -1;
    else if (held & B_RIGHT) in->scroll = 1;
    else if (stick_x < -0.25f || stick_x > 0.25f) in->scroll = stick_x;
}

static float frame_time(void)
{
    static u64 last_sec, last_nsec;
    u64 sec, nsec;
    float dt;
    sysGetCurrentTime(&sec, &nsec);
    dt = last_sec ? (float)(sec - last_sec) + ((float)nsec - (float)last_nsec) / 1e9f : 0;
    last_sec = sec;
    last_nsec = nsec;
    return dt > 0.1f ? 0.1f : dt;
}

static void draw_message(const Image *bg, const char *title, const char *hint, uint32_t color)
{
    gfx_rect(0, 0, SCREEN_W, SCREEN_H, 0x050508);
    gfx_draw_fit(bg);
    gfx_text_center(260, 9, color, title);
    gfx_text_center(430, 3, 0xC0C0C0, hint);
}

static int load_unlocked(void)
{
    FILE *f;
    int n = 1, c;
    if (DEBUG_UNLOCK_ALL)
        return NIGHT_CUSTOM;
    f = fopen(SAVE_PATH, "rb");
    if (f) {
        c = fgetc(f);
        if (c >= 1 && c <= NIGHT_CUSTOM)
            n = c;
        fclose(f);
    }
    return n;
}

static void save_unlocked(int n)
{
    FILE *f = fopen(SAVE_PATH, "wb");
    if (f) {                 /* не получилось сохранить - играем дальше */
        fputc(n, f);
        fclose(f);
    }
}

/* Порядок строк на экране Custom Night */
static const int custom_enemy[ENEMY_COUNT] = { ENEMY_BOSS, ENEMY_LEFT, ENEMY_RIGHT, ENEMY_RUNNER };
static const char *custom_name[ENEMY_COUNT] = { "ENEMY BOSS", "ENEMY LEFT", "ENEMY RIGHT", "ENEMY RUNNER" };

static void draw_custom(const int *values, int row)
{
    char text[64];
    int i;
    gfx_rect(0, 0, SCREEN_W, SCREEN_H, 0x080410);
    gfx_text_center(80, 7, 0xE0C020, "CUSTOM NIGHT");
    for (i = 0; i < ENEMY_COUNT; i++) {
        snprintf(text, sizeof(text), "%c %-13s %2d", i == row ? '>' : ' ', custom_name[i], values[i]);
        gfx_text_center(230 + i * 70, 5, i == row ? 0xFFFFFF : 0x808080, text);
    }
    gfx_text_center(580, 3, 0xC0C0C0, "UP/DOWN: LEVEL   LEFT/RIGHT: ENEMY");
    gfx_text_center(620, 3, 0xC0C0C0, "X / START: PLAY   CIRCLE: BACK");
}

static void start_shift(GameState *g, int night, const int *custom)
{
    draw_message(NULL, "LOADING", "", 0xFFFFFF);
    video_present();
    audio_stop_all();
    audio_load_call(night);
    state_reset(g, night);
    ai_reset(night, custom);
    cameras_reset();
    secrets_reset();
    audio_play(SND_AMBIENT);
    audio_play(SND_CALL);
}

int main(void)
{
    static GameState game;
    Screen screen = SCREEN_TITLE;
    Image *title, *lost_image = NULL;
    int unlocked, night, row = 0;
    int values[ENEMY_COUNT] = { 0, 0, 0, 0 };   /* в порядке строк экрана */
    char text[48];
    u64 sec, nsec;
    Input in;

    if (!video_init())
        return 1;
    ioPadInit(7);
    sysUtilRegisterCallback(SYSUTIL_EVENT_SLOT0, sysutil_callback, NULL);
    sysGetCurrentTime(&sec, &nsec);
    rng_seed((uint32_t)(sec ^ nsec));

    draw_message(NULL, "LOADING", "PLEASE WAIT", 0xFFFFFF);
    video_present();
    title = secrets_load_screen("title");
    office_load();
    cameras_load();
    audio_init();
    night = unlocked = load_unlocked();

    while (pump()) {
        float dt = frame_time();
        read_input(&in);
        if (menu_open) {          /* пауза, пока открыто меню XMB */
            memset(&in, 0, sizeof(in));
            dt = 0;
        }

        switch (screen) {
        case SCREEN_TITLE:
            night += in.right - in.left;
            if (night < 1) night = 1;
            if (night > unlocked) night = unlocked;
            if (night == NIGHT_CUSTOM) snprintf(text, sizeof(text), "< CUSTOM NIGHT >");
            else snprintf(text, sizeof(text), "< NIGHT %d >", night);
            draw_message(title, "NIGHT SHIFT", "X - START   LEFT/RIGHT - SELECT NIGHT", 0xFFFFFF);
            gfx_text_center(360, 4, 0xE0C020, text);
            gfx_text_center(470, 3, 0xC0C0C0, "R1/L1 CAMERAS  SQUARE/CIRCLE DOORS  TRIANGLE LIGHT");
            if (in.cross || in.start) {
                if (night == NIGHT_CUSTOM) {
                    screen = SCREEN_CUSTOM;
                } else {
                    start_shift(&game, night, NULL);
                    screen = SCREEN_SHIFT;
                }
                continue;
            }
            break;

        case SCREEN_CUSTOM:
            row = (row + ENEMY_COUNT + in.right - in.left) % ENEMY_COUNT;
            values[row] += in.up - in.down;
            if (values[row] < 0) values[row] = 20;
            if (values[row] > 20) values[row] = 0;
            draw_custom(values, row);
            if (in.circle) screen = SCREEN_TITLE;
            if (in.cross || in.start) {
                int levels[ENEMY_COUNT], i;
                if (values[0] == 1 && values[1] == 9 && values[2] == 8 && values[3] == 7) {
                    gameover_phantom(pump);      /* пасхалка 1-9-8-7 */
                    running = 0;
                    continue;
                }
                for (i = 0; i < ENEMY_COUNT; i++)
                    levels[custom_enemy[i]] = values[i];
                start_shift(&game, NIGHT_CUSTOM, levels);
                screen = SCREEN_SHIFT;
                continue;
            }
            break;

        case SCREEN_SHIFT: {
            ShiftResult result;
            office_update(&game, &in, dt);
            cameras_update(&game, &in);
            ai_update(&game, dt);
            result = state_update(&game, dt);
            if (result == SHIFT_WON) {
                audio_stop_all();
                secrets_reset();
                if (game.night < NIGHT_CUSTOM && game.night + 1 > unlocked) {
                    unlocked = game.night + 1;
                    save_unlocked(unlocked);
                }
                screen = SCREEN_WON;
                continue;
            }
            if (result == SHIFT_LOST) {
                secrets_reset();
                gameover_play(pump);
                lost_image = secrets_load_screen("gameover");
                screen = SCREEN_LOST;
                continue;
            }
            if (secrets_update(&game, dt)) {
                gameover_phantom(pump);
                running = 0;                     /* намеренный выход в XMB */
                continue;
            }
            if (game.tablet)
                cameras_draw(&game);
            else
                office_draw(&game);
            secrets_draw_overlay(&game);
            office_draw_hud(&game);
            break;
        }

        case SCREEN_LOST:
            draw_message(lost_image, lost_image ? "" : "GAME OVER", "X - CONTINUE", 0xE03030);
            if (in.cross) {
                gfx_free(lost_image);
                lost_image = NULL;
                screen = SCREEN_TITLE;
            }
            break;

        case SCREEN_WON:
            draw_message(NULL, "6 AM", "SHIFT COMPLETE - PRESS X", 0x40E060);
            if (in.cross) {
                if (game.night == NIGHT_CUSTOM) screen = SCREEN_COMPLETE;
                else { night = game.night + 1; screen = SCREEN_TITLE; }
            }
            break;

        case SCREEN_COMPLETE:
            draw_message(NULL, "YOU SURVIVED", "CUSTOM NIGHT COMPLETE - PRESS X", 0xE0C020);
            if (in.cross) screen = SCREEN_TITLE;
            break;
        }
        video_present();
    }

    audio_shutdown();
    secrets_reset();
    gfx_free(lost_image);
    gfx_free(title);
    cameras_unload();
    office_unload();
    sysUtilUnregisterCallback(SYSUTIL_EVENT_SLOT0);
    ioPadEnd();
    video_shutdown();
    return 0;
}
