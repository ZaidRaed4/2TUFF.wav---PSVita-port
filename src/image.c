#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "image.h"
#include "cover_decode.h"
#include "fileio.h"
#include "theme.h"

static int g_cover_dither = 1;
void image_set_dither(int on) { g_cover_dither = on ? 1 : 0; }
int  image_dither(void)       { return g_cover_dither; }

static int device_size(int size)
{
    return g_cover_dither ? size : size * GFX_SCALE;
}

static const unsigned char bayer8[8][8] = {
    {  0, 48, 12, 60,  3, 51, 15, 63 },
    { 32, 16, 44, 28, 35, 19, 47, 31 },
    {  8, 56,  4, 52, 11, 59,  7, 55 },
    { 40, 24, 36, 20, 43, 27, 39, 23 },
    {  2, 50, 14, 62,  1, 49, 13, 61 },
    { 34, 18, 46, 30, 33, 17, 45, 29 },
    { 10, 58,  6, 54,  9, 57,  5, 53 },
    { 42, 26, 38, 22, 41, 25, 37, 21 },
};

static void dither_tex(Texture *t)
{
    unsigned int ink = g_theme->cover_ink | 0xFF000000u;
    int invert = g_theme->cover_invert;
    int y, x;
    for (y = 0; y < t->h; y++) {
        for (x = 0; x < t->w; x++) {
            unsigned int px = t->data[y * t->w + x];
            int r = px & 0xFF, g = (px >> 8) & 0xFF, b = (px >> 16) & 0xFF;
            int L = (r * 77 + g * 150 + b * 29) >> 8;
            int thr = bayer8[y & 7][x & 7] * 4 + 2;
            int on = invert ? (L > thr) : ((255 - L) > thr);
            t->data[y * t->w + x] = on ? ink : 0u;
        }
    }
}

static Texture *finish_decode(unsigned char *rgb, int dw, int dh, int size)
{
    Texture *t;
    int crop, ox, oy, y, x;

    crop = (dw < dh) ? dw : dh;
    if (crop <= 0) return NULL;
    ox = (dw - crop) / 2;
    oy = (dh - crop) / 2;

    t = tex_create(size, size);
    if (!t) return NULL;

    for (y = 0; y < size; y++) {
        int sy0 = oy + (int)((long long)y       * crop / size);
        int sy1 = oy + (int)((long long)(y + 1) * crop / size);
        if (sy1 <= sy0) sy1 = sy0 + 1;
        if (sy1 > dh)   sy1 = dh;
        for (x = 0; x < size; x++) {
            int sx0 = ox + (int)((long long)x       * crop / size);
            int sx1 = ox + (int)((long long)(x + 1) * crop / size);
            unsigned int sr = 0, sg = 0, sb = 0, cnt = 0;
            int yy, xx;
            if (sx1 <= sx0) sx1 = sx0 + 1;
            if (sx1 > dw)   sx1 = dw;
            for (yy = sy0; yy < sy1; yy++) {
                const unsigned char *row = rgb + (size_t)yy * dw * 3;
                for (xx = sx0; xx < sx1; xx++) {
                    const unsigned char *p = row + (size_t)xx * 3;
                    sr += p[0]; sg += p[1]; sb += p[2]; cnt++;
                }
            }
            if (cnt == 0) cnt = 1;
            t->data[y * t->w + x] = RGBA(sr / cnt, sg / cnt, sb / cnt, 255);
        }
    }
    if (g_cover_dither) dither_tex(t);
    tex_upload(t);
    return t;
}

Texture *image_load_cover_mem(const unsigned char *buf, unsigned long len,
                              int size)
{
    unsigned char *rgb;
    Texture *t;
    int w = 0, h = 0;

    if (!buf || len < 4) return NULL;
    size = device_size(size);
    rgb = cover_decode(buf, len, size, &w, &h);
    if (!rgb) return NULL;
    t = (w > 0 && h > 0) ? finish_decode(rgb, w, h, size) : NULL;
    free(rgb);
    return t;
}

Texture *image_load_cover_file(const char *path, int size)
{
    long len = 0;
    unsigned char *buf = file_read_all(path, &len);
    Texture *t;
    if (!buf) return NULL;
    t = image_load_cover_mem(buf, (unsigned long)len, size);
    free(buf);
    return t;
}

Texture *image_make_placeholder(int logical, unsigned int seed)
{
    int size = device_size(logical);
    float unit = (float)logical / (float)size;
    Texture *t = tex_create(size, size);
    float cx, cy, rmax, pitch;
    int y, x;

    if (!t) return NULL;
    cx = size * 0.5f;
    cy = size * 0.5f;
    rmax = size * 0.5f;
    pitch = 0.7f + (float)(seed & 7) * 0.12f;

    for (y = 0; y < size; y++) {
        for (x = 0; x < size; x++) {
            float dx = x + 0.5f - cx;
            float dy = y + 0.5f - cy;
            float d  = sqrtf(dx * dx + dy * dy);
            float dn = d / rmax;
            float ring = 0.5f + 0.5f * sinf(d * unit * pitch);
            float base = 1.0f - dn * 0.78f;
            float v;
            int L;
            if (base < 0.0f) base = 0.0f;
            v = base * 0.70f + ring * 0.30f;
            if (d < size * 0.045f) v = 0.05f;
            L = (int)(34.0f + 196.0f * v);
            if (L < 18) L = 18;
            if (L > 232) L = 232;
            t->data[y * t->w + x] = RGBA(L, L, L, 255);
        }
    }
    if (g_cover_dither) dither_tex(t);
    tex_upload(t);
    return t;
}
