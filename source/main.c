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

SYS_PROCESS_PARAM(1001, 0x100000);

typedef enum { SCREEN_TITLE, SCREEN_SHIFT, SCREEN_LOST, SCREEN_WON, SCREEN_COMPLETE } Screen;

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
       B_LEFT = 64, B_RIGHT = 128, B_UP = 256, B_DOWN = 512 };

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
               (d.BTN_UP ? B_UP : 0) | (d.BTN_DOWN ? B_DOWN : 0);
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

static void draw_message(const char *title, const char *hint, uint32_t color)
{
    gfx_rect(0, 0, SCREEN_W, SCREEN_H, 0x050508);
    gfx_text_center(260, 9, color, title);
    gfx_text_center(430, 3, 0xC0C0C0, hint);
}

int main(void)
{
    static GameState game;
    Screen screen = SCREEN_TITLE;
    int night = 1;
    char text[48];
    Input in;

    if (!video_init())
        return 1;
    ioPadInit(7);
    sysUtilRegisterCallback(SYSUTIL_EVENT_SLOT0, sysutil_callback, NULL);

    draw_message("LOADING", "PLEASE WAIT", 0xFFFFFF);
    video_present();
    office_load();
    cameras_load();
    audio_init();

    while (pump()) {
        float dt = frame_time();
        read_input(&in);
        if (menu_open) {          /* пауза, пока открыто меню XMB */
            memset(&in, 0, sizeof(in));
            dt = 0;
        }

        switch (screen) {
        case SCREEN_TITLE:
            snprintf(text, sizeof(text), "NIGHT %d", night);
            draw_message("NIGHT SHIFT", "X - START   R1/L1 CAMERAS   SQUARE/CIRCLE DOORS", 0xFFFFFF);
            gfx_text_center(360, 4, 0xE0C020, text);
            gfx_text_center(470, 3, 0xC0C0C0, "TRIANGLE - LIGHT");
            if (in.cross) {
                /* момент нажатия X делает каждую смену разной */
                u64 sec, nsec;
                sysGetCurrentTime(&sec, &nsec);
                for (int i = (int)(nsec / 1000 % 97); i > 0; i--) rng_next();
                state_reset(&game, night);
                ai_reset(night);
                audio_stop_all();
                audio_play(SND_AMBIENT);
                screen = SCREEN_SHIFT;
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
                screen = SCREEN_WON;
            } else if (result == SHIFT_LOST) {
                gameover_play(pump);
                screen = SCREEN_LOST;
            }
            if (screen != SCREEN_SHIFT)
                continue;        /* не показываем офис после финала смены */
            if (game.tablet)
                cameras_draw(&game);
            else
                office_draw(&game);
            office_draw_hud(&game);
            break;
        }

        case SCREEN_LOST:
            draw_message("GAME OVER", "X - RETRY", 0xE03030);
            if (in.cross) screen = SCREEN_TITLE;
            break;

        case SCREEN_WON:
            draw_message("6 AM", "SHIFT COMPLETE - PRESS X", 0x40E060);
            if (in.cross) {
                if (night == NUM_NIGHTS) screen = SCREEN_COMPLETE;
                else { night++; screen = SCREEN_TITLE; }
            }
            break;

        case SCREEN_COMPLETE:
            draw_message("YOU SURVIVED", "ALL 5 NIGHTS - PRESS X", 0xE0C020);
            if (in.cross) { night = 1; screen = SCREEN_TITLE; }
            break;
        }
        video_present();
    }

    audio_shutdown();
    cameras_unload();
    office_unload();
    sysUtilUnregisterCallback(SYSUTIL_EVENT_SLOT0);
    ioPadEnd();
    video_shutdown();
    return 0;
}
