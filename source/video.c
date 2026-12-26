#include <malloc.h>
#include <string.h>
#include <unistd.h>
#include <ppu-types.h>
#include <sysutil/video.h>
#include <rsx/rsx.h>
#include "gfx.h"
#include "video.h"

#define PITCH     (SCREEN_W * 4)
#define CB_SIZE   0x80000
#define HOST_SIZE (32 * 1024 * 1024)

static gcmContextData *context;
static u32 *screen[2];
static int current;

int video_init(void)
{
    videoConfiguration config;
    void *host = memalign(1024 * 1024, HOST_SIZE);
    u32 offset;
    int i;

    if (!host || rsxInit(&context, CB_SIZE, HOST_SIZE, host) != 0)
        return 0;

    memset(&config, 0, sizeof(config));
    config.resolution = VIDEO_RESOLUTION_720;
    config.format = VIDEO_BUFFER_FORMAT_XRGB;
    config.aspect = VIDEO_ASPECT_16_9;
    config.pitch = PITCH;
    if (videoConfigure(VIDEO_PRIMARY, &config, NULL, 0) != 0)
        return 0;
    gcmSetFlipMode(GCM_FLIP_VSYNC);

    for (i = 0; i < 2; i++) {
        screen[i] = (u32 *)rsxMemalign(64, PITCH * SCREEN_H);
        if (!screen[i])
            return 0;
        memset(screen[i], 0, PITCH * SCREEN_H);
        if (rsxAddressToOffset(screen[i], &offset) != 0 ||
            gcmSetDisplayBuffer(i, offset, PITCH, SCREEN_W, SCREEN_H) != 0)
            return 0;
    }
    gcmResetFlipStatus();
    return 1;
}

void video_present(void)
{
    /* рисуем в XDR, в GDDR3 только пишем: чтение VRAM с PPU очень медленное */
    memcpy(screen[current], gfx_fb, PITCH * SCREEN_H);
    gcmSetFlip(context, current);
    rsxFlushBuffer(context);
    gcmSetWaitFlip(context);
    while (gcmGetFlipStatus() != 0)
        usleep(200);
    gcmResetFlipStatus();
    current ^= 1;
}

void video_shutdown(void)
{
    gcmSetWaitFlip(context);
    rsxFinish(context, 1);
}
