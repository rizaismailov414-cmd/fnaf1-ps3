/* Красный экран 1280x720. Выход: Cross или PS -> "Выйти из игры". */
#include <malloc.h>
#include <string.h>
#include <unistd.h>

#include <ppu-types.h>
#include <sys/process.h>
#include <sysutil/sysutil.h>
#include <sysutil/video.h>
#include <rsx/rsx.h>
#include <io/pad.h>

#define WIDTH     1280
#define HEIGHT    720
#define PITCH     (WIDTH * sizeof(u32))
#define BUFFERS   2
#define RED       0x00FF0000          /* XRGB */
#define CB_SIZE   0x80000             /* командный буфер RSX: 512 КБ */
#define HOST_SIZE (32 * 1024 * 1024)  /* память, видимая RSX */

SYS_PROCESS_PARAM(1001, 0x100000);

static volatile int running = 1;
static gcmContextData *context = NULL;

/* Системные события: без этого не работает выход через кнопку PS */
static void sysutil_callback(u64 status, u64 param, void *userdata)
{
    (void)param;
    (void)userdata;

    if (status == SYSUTIL_EXIT_GAME)
        running = 0;
}

static int init_video(void)
{
    videoConfiguration config;
    videoState state;
    void *host;
    u32 *buffer;
    u32 offset;
    int i, p;

    host = memalign(1024 * 1024, HOST_SIZE);
    if (!host)
        return 0;
    if (rsxInit(&context, CB_SIZE, HOST_SIZE, host) != 0)
        return 0;

    memset(&config, 0, sizeof(config));
    config.resolution = VIDEO_RESOLUTION_720;
    config.format     = VIDEO_BUFFER_FORMAT_XRGB;
    config.aspect     = VIDEO_ASPECT_16_9;
    config.pitch      = PITCH;

    if (videoConfigure(VIDEO_PRIMARY, &config, NULL, 0) != 0)
        return 0;
    if (videoGetState(VIDEO_PRIMARY, 0, &state) != 0)
        return 0;

    gcmSetFlipMode(GCM_FLIP_VSYNC);

    /* Картинка не меняется, поэтому заливаем оба буфера один раз */
    for (i = 0; i < BUFFERS; i++) {
        buffer = (u32 *)rsxMemalign(64, PITCH * HEIGHT);
        if (!buffer)
            return 0;

        for (p = 0; p < WIDTH * HEIGHT; p++)
            buffer[p] = RED;

        if (rsxAddressToOffset(buffer, &offset) != 0)
            return 0;
        if (gcmSetDisplayBuffer(i, offset, PITCH, WIDTH, HEIGHT) != 0)
            return 0;
    }

    gcmResetFlipStatus();
    return 1;
}

static void flip(u8 buffer)
{
    gcmSetFlip(context, buffer);
    rsxFlushBuffer(context);
    gcmSetWaitFlip(context);

    while (gcmGetFlipStatus() != 0)
        usleep(200);
    gcmResetFlipStatus();
}

/* 1, если Cross нажат на любом из подключённых геймпадов */
static int cross_pressed(void)
{
    static u8 held[MAX_PORT_NUM];
    padInfo info;
    padData data;
    int i;

    if (ioPadGetInfo(&info) != 0)
        return 0;

    for (i = 0; i < MAX_PORT_NUM; i++) {
        if (!info.status[i]) {
            held[i] = 0;
            continue;
        }
        /* len == 0 означает, что новых данных нет */
        if (ioPadGetData(i, &data) == 0 && data.len > 0)
            held[i] = data.BTN_CROSS;
        if (held[i])
            return 1;
    }
    return 0;
}

int main(void)
{
    u8 current = 0;
    int armed = 0;

    if (!init_video())
        return 1;

    ioPadInit(7);
    sysUtilRegisterCallback(SYSUTIL_EVENT_SLOT0, sysutil_callback, NULL);

    while (running) {
        sysUtilCheckCallback();

        /* Ждём отпускания: Cross мог остаться нажатым после запуска из XMB */
        if (!cross_pressed())
            armed = 1;
        else if (armed)
            running = 0;

        flip(current);
        current ^= 1;
    }

    sysUtilUnregisterCallback(SYSUTIL_EVENT_SLOT0);
    ioPadEnd();
    gcmSetWaitFlip(context);
    rsxFinish(context, 1);
    return 0;
}
