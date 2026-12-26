#include <stdio.h>
#include <unistd.h>
#include <sys/systime.h>
#include "gameover.h"
#include "gfx.h"
#include "video.h"
#include "audio.h"

#define FRAMES 12
#define FRAME_US 50000

static uint64_t now_us(void)
{
    u64 sec, nsec;
    sysGetCurrentTime(&sec, &nsec);
    return sec * 1000000u + nsec / 1000u;
}

void gameover_play(int (*pump)(void))
{
    char name[32];
    int i;

    audio_stop_all();
    audio_play(SND_GAMEOVER);
    for (i = 0; i < FRAMES && pump(); i++) {
        uint64_t start = now_us(), spent;
        Image *frame;

        /* в памяти всегда не больше одного кадра */
        snprintf(name, sizeof(name), "gameover_1_%02d.png", i + 1);
        frame = gfx_load_png(name);
        if (frame) {
            gfx_rect(0, 0, SCREEN_W, SCREEN_H, 0);
            gfx_draw_fit(frame);
            gfx_free(frame);
        } else {
            int size = 200 + i * 50;
            gfx_rect(0, 0, SCREEN_W, SCREEN_H, (i & 1) ? 0x300000 : 0);
            gfx_sprite(NULL, (SCREEN_W - size) / 2, (SCREEN_H - size) / 2, size, size,
                       0xA01010, "GAMEOVER FRAME");
        }
        video_present();
        spent = now_us() - start;
        if (spent < FRAME_US)
            usleep((useconds_t)(FRAME_US - spent));
    }
}
