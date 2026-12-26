#ifndef GFX_H
#define GFX_H
#include "common.h"

typedef struct {
    int w, h, opaque;
    uint32_t *px;               /* ARGB */
} Image;

extern uint32_t *gfx_fb;        /* кадр в XDR, SCREEN_W x SCREEN_H */

Image *gfx_load_png(const char *name);   /* NULL, если файла нет или он битый */
void gfx_free(Image *img);
void gfx_rect(int x, int y, int w, int h, uint32_t color);
void gfx_blend(int x, int y, int w, int h, uint32_t color, int alpha);
void gfx_frame(int x, int y, int w, int h, uint32_t color, int t);
void gfx_draw(const Image *img, int x, int y);
void gfx_draw_fit(const Image *img);     /* растянуть на весь экран */
void gfx_draw_fit_alpha(const Image *img, int alpha);
/* картинка или, если её нет, прямоугольник с контуром и подписью */
void gfx_sprite(const Image *img, int x, int y, int w, int h, uint32_t color, const char *label);
void gfx_text(int x, int y, int scale, uint32_t color, const char *s);
void gfx_text_center(int y, int scale, uint32_t color, const char *s);
void gfx_noise(int strength);            /* телепомехи, 0..255 */
#endif
