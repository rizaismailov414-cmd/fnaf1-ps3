#include <stdio.h>
#include <unistd.h>
#include <sys/systime.h>
#include "gameover.h"
#include "gfx.h"
#include "video.h"
#include "audio.h"

#define FRAME_US 50000

static uint64_t now_us(void)
{
    u64 sec, nsec;
    sysGetCurrentTime(&sec, &nsec);
    return sec * 1000000u + nsec / 1000u;
}

/* Один кадр: загрузить, показать, сразу освободить */
static void show_frame(const char *fmt, int index, uint32_t color)
{
    char name[48];
    uint64_t start = now_us(), spent;
    Image *frame;

    snprintf(name, sizeof(name), fmt, index + 1);
    frame = gfx_load_png(name);
    if (frame) {
        gfx_rect(0, 0, SCREEN_W, SCREEN_H, 0);
        gfx_draw_fit(frame);
        gfx_free(frame);
    } else {
        int size = 200 + index * 50;
        gfx_rect(0, 0, SCREEN_W, SCREEN_H, (index & 1) ? 0x300000 : 0);
        gfx_sprite(NULL, (SCREEN_W - size) / 2, (SCREEN_H - size) / 2, size, size,
                   color, name);
    }
    video_present();
    spent = now_us() - start;
    if (spent < FRAME_US)
        usleep((useconds_t)(FRAME_US - spent));
}

void gameover_play(int (*pump)(void))
{
    int i;
    audio_stop_all();
    audio_play(SND_GAMEOVER);
    for (i = 0; i < 12 && pump(); i++)
        show_frame("gameover_1_%02d.png", i, 0xA01010);
}

void gameover_phantom(int (*pump)(void))
{
    uint64_t end;
    int i = 0;
    audio_stop_all();
    audio_play(SND_SCREAM_LOW);
    end = now_us() + 1500000;            /* 5 кадров по кругу, чтобы звук успел */
    while (now_us() < end && pump())
        show_frame("gameover_phantom_%02d.png", i++ % 5, 0xB09000);
    audio_stop_all();
}
