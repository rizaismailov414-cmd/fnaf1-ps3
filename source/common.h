#ifndef COMMON_H
#define COMMON_H
#include <stddef.h>
#include <stdint.h>

#define SCREEN_W 1280
#define SCREEN_H 720
#define DATA_DIR "/dev_hdd0/game/FNAF00001/USRDIR/data/"
#define NUM_CAMS 11
#define NUM_NIGHTS 5
#define HOUR_SECONDS 85.0f
#define CAM_AUDIO_ONLY 5   /* cam_06 (индексы с нуля) */
#define CAM_RUNNER 2       /* cam_03: ниша бегуна */
#define CAM_RUNWAY 3       /* cam_04: западный коридор */

/* Нажатия за кадр + удерживаемое состояние прокрутки */
typedef struct {
    int cross, square, circle, triangle, l1, r1;
    int left, right, up, down;   /* только момент нажатия */
    float scroll;                /* -1..1 */
} Input;

static inline uint32_t rng_next(void)
{
    static uint32_t s = 2463534242u;
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return s;
}
static inline int rng_range(int lo, int hi) { return lo + (int)(rng_next() % (uint32_t)(hi - lo + 1)); }
#endif
