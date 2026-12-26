#include <png.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gfx.h"

static uint32_t backbuffer[SCREEN_W * SCREEN_H];
uint32_t *gfx_fb = backbuffer;

/* Шрифт 5x7, символы 32..90, по столбцам (бит 0 - верхний) */
static const uint8_t font[59][5] = {
{0,0,0,0,0},{0,0,0x5F,0,0},{0,7,0,7,0},{0x14,0x7F,0x14,0x7F,0x14},{0x24,0x2A,0x7F,0x2A,0x12},
{0x23,0x13,8,0x64,0x62},{0x36,0x49,0x55,0x22,0x50},{0,5,3,0,0},{0,0x1C,0x22,0x41,0},{0,0x41,0x22,0x1C,0},
{0x14,8,0x3E,8,0x14},{8,8,0x3E,8,8},{0,0x50,0x30,0,0},{8,8,8,8,8},{0,0x60,0x60,0,0},{0x20,0x10,8,4,2},
{0x3E,0x51,0x49,0x45,0x3E},{0,0x42,0x7F,0x40,0},{0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},
{0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{1,0x71,9,5,3},
{0x36,0x49,0x49,0x49,0x36},{6,0x49,0x49,0x29,0x1E},{0,0x36,0x36,0,0},{0,0x56,0x36,0,0},{8,0x14,0x22,0x41,0},
{0x14,0x14,0x14,0x14,0x14},{0,0x41,0x22,0x14,8},{2,1,0x51,9,6},{0x32,0x49,0x79,0x41,0x3E},
{0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},{0x7F,0x41,0x41,0x22,0x1C},
{0x7F,0x49,0x49,0x49,0x41},{0x7F,9,9,9,1},{0x3E,0x41,0x49,0x49,0x7A},{0x7F,8,8,8,0x7F},{0,0x41,0x7F,0x41,0},
{0x20,0x40,0x41,0x3F,1},{0x7F,8,0x14,0x22,0x41},{0x7F,0x40,0x40,0x40,0x40},{0x7F,2,0x0C,2,0x7F},
{0x7F,4,8,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},{0x7F,9,9,9,6},{0x3E,0x41,0x51,0x21,0x5E},
{0x7F,9,0x19,0x29,0x46},{0x46,0x49,0x49,0x49,0x31},{1,1,0x7F,1,1},{0x3F,0x40,0x40,0x40,0x3F},
{0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},{0x63,0x14,8,0x14,0x63},{7,8,0x70,8,7},
{0x61,0x51,0x49,0x45,0x43}
};

Image *gfx_load_png(const char *name)
{
    char path[256];
    FILE *f;
    png_structp png = NULL;
    png_infop info = NULL;
    Image *volatile img = NULL;          /* volatile: переживает longjmp */
    uint8_t *volatile row = NULL;
    png_uint_32 w, h, x, y;
    int depth, type, passes, pass;

    snprintf(path, sizeof(path), "%s%s", DATA_DIR, name);
    f = fopen(path, "rb");
    if (!f)
        return NULL;

    png = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    if (png)
        info = png_create_info_struct(png);
    if (!info)
        goto fail;
    if (setjmp(png_jmpbuf(png)))
        goto fail;

    png_init_io(png, f);
    png_read_info(png, info);
    png_get_IHDR(png, info, &w, &h, &depth, &type, NULL, NULL, NULL);
    if (w == 0 || h == 0 || w > 2048 || h > 2048)
        goto fail;

    /* любой PNG приводим к RGBA8 */
    if (depth == 16) png_set_strip_16(png);
    if (type == PNG_COLOR_TYPE_PALETTE) png_set_palette_to_rgb(png);
    if (type == PNG_COLOR_TYPE_GRAY && depth < 8) png_set_expand_gray_1_2_4_to_8(png);
    if (png_get_valid(png, info, PNG_INFO_tRNS)) png_set_tRNS_to_alpha(png);
    if (type == PNG_COLOR_TYPE_GRAY || type == PNG_COLOR_TYPE_GRAY_ALPHA) png_set_gray_to_rgb(png);
    png_set_add_alpha(png, 0xFF, PNG_FILLER_AFTER);
    passes = png_set_interlace_handling(png);
    png_read_update_info(png, info);

    img = calloc(1, sizeof(Image));
    if (!img)
        goto fail;
    img->w = (int)w;
    img->h = (int)h;
    img->opaque = 1;
    img->px = calloc((size_t)w * h, 4);
    row = malloc((size_t)w * 4);
    if (!img->px || !row)
        goto fail;

    for (pass = 0; pass < passes; pass++) {
        for (y = 0; y < h; y++) {
            uint32_t *dst = img->px + y * w;
            /* для interlace восстанавливаем строку прошлого прохода */
            for (x = 0; x < w; x++) {
                row[x * 4] = dst[x] >> 16; row[x * 4 + 1] = dst[x] >> 8;
                row[x * 4 + 2] = dst[x];   row[x * 4 + 3] = dst[x] >> 24;
            }
            png_read_row(png, row, NULL);
            for (x = 0; x < w; x++)
                dst[x] = ((uint32_t)row[x * 4 + 3] << 24) | ((uint32_t)row[x * 4] << 16) |
                         ((uint32_t)row[x * 4 + 1] << 8) | row[x * 4 + 2];
        }
    }
    for (x = 0; x < w * h; x++)
        if ((img->px[x] >> 24) != 0xFF) { img->opaque = 0; break; }

    free(row);
    png_destroy_read_struct(&png, &info, NULL);
    fclose(f);
    return img;

fail:
    free(row);
    gfx_free(img);
    if (png)
        png_destroy_read_struct(&png, info ? &info : NULL, NULL);
    fclose(f);
    return NULL;
}

void gfx_free(Image *img)
{
    if (img) {
        free(img->px);
        free(img);
    }
}

/* обрезка прямоугольника по экрану; 0 - рисовать нечего */
static int clip(int *x, int *y, int *w, int *h)
{
    if (*x < 0) { *w += *x; *x = 0; }
    if (*y < 0) { *h += *y; *y = 0; }
    if (*x + *w > SCREEN_W) *w = SCREEN_W - *x;
    if (*y + *h > SCREEN_H) *h = SCREEN_H - *y;
    return *w > 0 && *h > 0;
}

static uint32_t mix(uint32_t d, uint32_t s, unsigned a)
{
    uint32_t rb = (((s & 0xFF00FF) * a + (d & 0xFF00FF) * (256 - a)) >> 8) & 0xFF00FF;
    uint32_t g = (((s & 0x00FF00) * a + (d & 0x00FF00) * (256 - a)) >> 8) & 0x00FF00;
    return rb | g;
}

void gfx_rect(int x, int y, int w, int h, uint32_t color)
{
    int i, j;
    if (!clip(&x, &y, &w, &h)) return;
    for (j = y; j < y + h; j++) {
        uint32_t *p = gfx_fb + j * SCREEN_W + x;
        for (i = 0; i < w; i++) p[i] = color;
    }
}

void gfx_blend(int x, int y, int w, int h, uint32_t color, int alpha)
{
    int i, j;
    if (!clip(&x, &y, &w, &h)) return;
    for (j = y; j < y + h; j++) {
        uint32_t *p = gfx_fb + j * SCREEN_W + x;
        for (i = 0; i < w; i++) p[i] = mix(p[i], color, (unsigned)alpha);
    }
}

void gfx_frame(int x, int y, int w, int h, uint32_t color, int t)
{
    gfx_rect(x, y, w, t, color);
    gfx_rect(x, y + h - t, w, t, color);
    gfx_rect(x, y, t, h, color);
    gfx_rect(x + w - t, y, t, h, color);
}

void gfx_draw(const Image *img, int x, int y)
{
    int dx = x, dy = y, w, h, i, j;
    if (!img) return;
    w = img->w; h = img->h;
    if (!clip(&dx, &dy, &w, &h)) return;
    for (j = 0; j < h; j++) {
        const uint32_t *s = img->px + (dy - y + j) * img->w + (dx - x);
        uint32_t *d = gfx_fb + (dy + j) * SCREEN_W + dx;
        if (img->opaque) {
            memcpy(d, s, (size_t)w * 4);
            continue;
        }
        for (i = 0; i < w; i++) {
            unsigned a = s[i] >> 24;
            if (a == 255) d[i] = s[i];
            else if (a) d[i] = mix(d[i], s[i], a);
        }
    }
}

void gfx_draw_fit(const Image *img)
{
    int x, y;
    if (!img) return;
    if (img->w == SCREEN_W && img->h == SCREEN_H) { gfx_draw(img, 0, 0); return; }
    for (y = 0; y < SCREEN_H; y++) {
        const uint32_t *s = img->px + (y * img->h / SCREEN_H) * img->w;
        uint32_t *d = gfx_fb + y * SCREEN_W;
        for (x = 0; x < SCREEN_W; x++) d[x] = s[x * img->w / SCREEN_W];
    }
}

void gfx_draw_fit_alpha(const Image *img, int alpha)
{
    int x, y;
    if (!img) return;
    for (y = 0; y < SCREEN_H; y++) {
        const uint32_t *s = img->px + (y * img->h / SCREEN_H) * img->w;
        uint32_t *d = gfx_fb + y * SCREEN_W;
        for (x = 0; x < SCREEN_W; x++) {
            uint32_t c = s[x * img->w / SCREEN_W];
            unsigned a = (c >> 24) * (unsigned)alpha / 255;
            if (a) d[x] = mix(d[x], c, a);
        }
    }
}

void gfx_sprite(const Image *img, int x, int y, int w, int h, uint32_t color, const char *label)
{
    if (img) { gfx_draw(img, x, y); return; }
    gfx_rect(x, y, w, h, color);
    gfx_frame(x, y, w, h, 0xFFFFFF, 4);
    gfx_text(x + 10, y + 12, 2, 0xFFFFFF, label);
}

void gfx_text(int x, int y, int scale, uint32_t color, const char *s)
{
    int col, bit, c;
    for (; *s; s++, x += 6 * scale) {
        c = (unsigned char)*s;
        if (c >= 'a' && c <= 'z') c -= 32;
        if (c < 32 || c > 90) c = '?';
        for (col = 0; col < 5; col++)
            for (bit = 0; bit < 7; bit++)
                if (font[c - 32][col] & (1 << bit))
                    gfx_rect(x + col * scale, y + bit * scale, scale, scale, color);
    }
}

void gfx_text_center(int y, int scale, uint32_t color, const char *s)
{
    gfx_text((SCREEN_W - (int)strlen(s) * 6 * scale) / 2, y, scale, color, s);
}

void gfx_noise(int strength)
{
    int x, y, band = rng_range(0, SCREEN_H - 1);
    /* зерно блоками 2x2 в каждой второй паре строк: дёшево для PPU */
    for (y = 0; y < SCREEN_H - 1; y += 4) {
        uint32_t *p = gfx_fb + y * SCREEN_W;
        for (x = 0; x < SCREEN_W; x += 2) {
            uint32_t r = rng_next();
            uint32_t c = (r & 0xFF) * 0x010101u;
            uint32_t v = mix(p[x], c, (unsigned)strength);
            p[x] = p[x + 1] = p[x + SCREEN_W] = p[x + SCREEN_W + 1] = v;
        }
    }
    gfx_blend(0, band, SCREEN_W, 24, 0xFFFFFF, strength / 3);
}
