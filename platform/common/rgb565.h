#ifndef CDZ_RGB565_H
#define CDZ_RGB565_H
#include "cdz/render.h"
typedef struct { uint16_t *pixels; int stride, width, height; } CdzRgb565;
static void cdz_rgb_fill(void *ctx, int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color)
{
    CdzRgb565 *s = (CdzRgb565 *)ctx;
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    int x1 = x + w, y1 = y + h;
    if (x1 > s->width) x1 = s->width;
    if (y1 > s->height) y1 = s->height;
    if (x0 >= x1 || y0 >= y1) return;
    for (int yy = y0; yy < y1; ++yy) {
        uint16_t *p = s->pixels + yy * s->stride + x0;
        for (int xx = x0; xx < x1; ++xx) *p++ = color;
    }
}
static void cdz_rgb_span(void *ctx, int16_t x, int16_t y, const uint8_t *indices,
                         uint16_t n, const uint16_t *palette)
{
    CdzRgb565 *s = (CdzRgb565 *)ctx;
    if (y < 0 || y >= s->height) return;
    for (unsigned i = 0; i < n; ++i) {
        int xx = x + (int)i;
        if (xx >= 0 && xx < s->width && indices[i])
            s->pixels[y * s->stride + xx] = palette[indices[i]];
    }
}
#endif
