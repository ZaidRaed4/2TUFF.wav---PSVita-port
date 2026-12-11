#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gfx_dev.h"
#include "gfx_soft.h"

typedef struct { int w, h; uint32_t *px; } SoftTex;

static uint32_t g_fb[SOFT_W * SOFT_H];
static int      g_live_tex = 0;
static int      g_draws = 0, g_prims = 0;

int  gfxdev_init(void)      { return 0; }
void gfxdev_shutdown(void)  {}
void gfxdev_wait_idle(void) {}

void gfxdev_begin(void)
{
    int i;
    for (i = 0; i < SOFT_W * SOFT_H; i++) g_fb[i] = 0xFF000000u;
    g_draws = g_prims = 0;
}

void gfxdev_end(void) {}

int soft_live_textures(void) { return g_live_tex; }
int soft_prims(void)         { return g_prims; }

void *gfxdev_tex_create(int w, int h, const uint32_t *rgba)
{
    SoftTex *t = (SoftTex *)malloc(sizeof(*t));
    t->w = w; t->h = h;
    t->px = (uint32_t *)malloc((size_t)w * h * 4);
    memcpy(t->px, rgba, (size_t)w * h * 4);
    g_live_tex++;
    return t;
}

void gfxdev_tex_free(void *tex)
{
    SoftTex *t = (SoftTex *)tex;
    free(t->px);
    free(t);
    g_live_tex--;
}

static void blend(uint32_t *d, float r, float g, float b, float a)
{
    float ia = 1.0f - a;
    unsigned int dr = *d & 255, dg = (*d >> 8) & 255, db = (*d >> 16) & 255;
    unsigned int nr = (unsigned int)(r * a * 255.0f + dr * ia + 0.5f);
    unsigned int ng = (unsigned int)(g * a * 255.0f + dg * ia + 0.5f);
    unsigned int nb = (unsigned int)(b * a * 255.0f + db * ia + 0.5f);
    *d = 0xFF000000u | (nb << 16) | (ng << 8) | nr;
}

static int lo(float v) { return (int)ceilf(v - 0.5f); }

static void bounds(float x0, float y0, float x1, float y1, int *b)
{
    b[0] = lo(x0); b[1] = lo(y0); b[2] = lo(x1); b[3] = lo(y1);
    if (b[0] < 0) b[0] = 0;
    if (b[1] < 0) b[1] = 0;
    if (b[2] > SOFT_W) b[2] = SOFT_W;
    if (b[3] > SOFT_H) b[3] = SOFT_H;
}

void gfxdev_quads(const DevQuad *q, int n)
{
    int i, x, y, b[4];
    g_draws++; g_prims += n;
    for (i = 0; i < n; i++) {
        bounds(q[i].x0, q[i].y0, q[i].x1, q[i].y1, b);
        for (y = b[1]; y < b[3]; y++) {
            float t = (y + 0.5f - q[i].y0) / (q[i].y1 - q[i].y0);
            float c[4];
            int k;
            for (k = 0; k < 4; k++) {
                float a = (float)((q[i].top >> (k * 8)) & 255);
                float z = (float)((q[i].bot >> (k * 8)) & 255);
                c[k] = (a + (z - a) * t) / 255.0f;
            }
            for (x = b[0]; x < b[2]; x++)
                blend(&g_fb[y * SOFT_W + x], c[0], c[1], c[2], c[3]);
        }
    }
}

static uint32_t texel(const SoftTex *t, int x, int y)
{
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x >= t->w) x = t->w - 1;
    if (y >= t->h) y = t->h - 1;
    return t->px[y * t->w + x];
}

static void sample(const SoftTex *t, float u, float v, int linear, float *c)
{
    int k;
    if (!linear) {
        uint32_t p = texel(t, (int)floorf(u * t->w), (int)floorf(v * t->h));
        for (k = 0; k < 4; k++) c[k] = (float)((p >> (k * 8)) & 255) / 255.0f;
    } else {
        float fx = u * t->w - 0.5f, fy = v * t->h - 0.5f;
        int   x = (int)floorf(fx), y = (int)floorf(fy);
        uint32_t p00, p10, p01, p11;
        fx -= x; fy -= y;
        p00 = texel(t, x, y);     p10 = texel(t, x + 1, y);
        p01 = texel(t, x, y + 1); p11 = texel(t, x + 1, y + 1);
        for (k = 0; k < 4; k++) {
            float a = (float)((p00 >> (k * 8)) & 255), b = (float)((p10 >> (k * 8)) & 255);
            float d = (float)((p01 >> (k * 8)) & 255), e = (float)((p11 >> (k * 8)) & 255);
            c[k] = ((a + (b - a) * fx) * (1 - fy) + (d + (e - d) * fx) * fy) / 255.0f;
        }
    }
}

void gfxdev_sprites(void *tex, const DevSprite *s, int n, unsigned int tint, int linear)
{
    const SoftTex *t = (const SoftTex *)tex;
    float tc[4];
    int i, x, y, k, b[4];
    g_draws++; g_prims += n;
    for (k = 0; k < 4; k++) tc[k] = (float)((tint >> (k * 8)) & 255) / 255.0f;
    for (i = 0; i < n; i++) {
        float du = (s[i].u1 - s[i].u0) / (s[i].x1 - s[i].x0);
        float dv = (s[i].v1 - s[i].v0) / (s[i].y1 - s[i].y0);
        bounds(s[i].x0, s[i].y0, s[i].x1, s[i].y1, b);
        for (y = b[1]; y < b[3]; y++)
            for (x = b[0]; x < b[2]; x++) {
                float c[4];
                sample(t, s[i].u0 + (x + 0.5f - s[i].x0) * du,
                       s[i].v0 + (y + 0.5f - s[i].y0) * dv, linear, c);
                if (c[3] <= 0.0f) continue;
                blend(&g_fb[y * SOFT_W + x], c[0] * tc[0], c[1] * tc[1], c[2] * tc[2],
                      c[3] * tc[3]);
            }
    }
}

int soft_write_ppm(const char *path)
{
    FILE *f = fopen(path, "wb");
    int i;
    if (!f) return 0;
    fprintf(f, "P6\n%d %d\n255\n", SOFT_W, SOFT_H);
    for (i = 0; i < SOFT_W * SOFT_H; i++) {
        unsigned char p[3] = { (unsigned char)g_fb[i], (unsigned char)(g_fb[i] >> 8),
                               (unsigned char)(g_fb[i] >> 16) };
        fwrite(p, 1, 3, f);
    }
    fclose(f);
    return 1;
}
