#ifndef COMMON_H
#define COMMON_H
#include <stddef.h>
#include <stdint.h>

#define SCREEN_W 1280
#define SCREEN_H 720
#define DATA_DIR "/dev_hdd0/game/FNAF00001/USRDIR/data/"
#define NUM_CAMS 11
#define NIGHT_HARD 6
#define NIGHT_CUSTOM 7
#define DEBUG_UNLOCK_ALL 0   /* 1 - сразу доступны все 7 ночей (для тестов) */
#define SAVE_PATH "/dev_hdd0/game/FNAF00001/USRDIR/save.dat"
#define HOUR_SECONDS 85.0f
#define CAM_1A 0
#define CAM_2B 4
#define CAM_4B 9
#define CAM_5  10
#define CAM_AUDIO_ONLY 5   /* cam_06 (индексы с нуля) */
#define CAM_RUNNER 2       /* cam_03: ниша бегуна */
#define CAM_RUNWAY 3       /* cam_04: западный коридор */

/* Нажатия за кадр + удерживаемое состояние прокрутки */
typedef struct {
    int cross, square, circle, triangle, l1, r1, l3, select, start;
    int left, right, up, down;   /* только момент нажатия */
    float scroll;                /* -1..1 */
} Input;

void rng_seed(uint32_t seed);
uint32_t rng_next(void);
int rng_range(int lo, int hi);
static inline int rng_chance(int percent) { return rng_range(1, 100) <= percent; }
#endif
