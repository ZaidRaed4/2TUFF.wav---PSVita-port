#include <stdlib.h>
#include <string.h>

#include "gfx.h"
#include "gfx_dev.h"
#include "plat.h"
#include "theme.h"

#define QUAD_MAX    2048
#define SPRITE_MAX  256
#define DEAD_FRAMES 4

static DevQuad g_quads[QUAD_MAX];
static int     g_nquads = 0;

static float g_cx0 = 0, g_cy0 = 0, g_cx1 = SCR_W, g_cy1 = SCR_H;

static Texture *g_dead = NULL;

static unsigned int       g_frame_ctr = 0;
static float              g_dt = 1.0f / 60.0f;
static unsigned long long g_last_us = 0;

static void flush_quads(void)
{
    if (g_nquads > 0) gfxdev_quads(g_quads, g_nquads);
    g_nquads = 0;
}

static void reap_dead(int all)
{
    Texture **pp = &g_dead;
    while (*pp) {
        Texture *t = *pp;
        if (all || g_frame_ctr - t->dead_frame >= DEAD_FRAMES) {
            *pp = t->next_dead;
            if (t->dev) gfxdev_tex_free(t->dev);
            free(t);
        } else {
            pp = &t->next_dead;
        }
    }
}

int gfx_init(void)
{
    if (gfxdev_init() < 0) return -1;
    gfx_clip_reset();
    g_last_us = plat_time_us();
    return 0;
}

void gfx_shutdown(void)
{
    gfxdev_wait_idle();
    reap_dead(1);
    gfxdev_shutdown();
}

void gfx_begin_frame(void)
{
    reap_dead(0);
    g_nquads = 0;
    gfx_clip_reset();
    gfxdev_begin();
}

void gfx_end_frame(void)
{
    unsigned long long now;

    flush_quads();
    gfxdev_end();

    g_frame_ctr++;
    now = plat_time_us();
    g_dt = (float)(now - g_last_us) / 1000000.0f;
    if (g_dt > 0.1f) g_dt = 0.1f;
    if (g_dt <= 0.0f) g_dt = 1.0f / 60.0f;
    g_last_us = now;
}

float gfx_dt(void)           { return g_dt; }
unsigned int gfx_frame(void) { return g_frame_ctr; }

static unsigned int mix(unsigned int a, unsigned int b, float t)
{
    unsigned int out = 0;
    int s;
    for (s = 0; s < 32; s += 8) {
        float ca = (float)((a >> s) & 0xFFu), cb = (float)((b >> s) & 0xFFu);
        out |= ((unsigned int)(ca + (cb - ca) * t + 0.5f) & 0xFFu) << s;
    }
    return out;
}

void gfx_quad_grad_v(float x, float y, float w, float h,
                     unsigned int top, unsigned int bot)
{
    float x0 = x, y0 = y, x1 = x + w, y1 = y + h;
    DevQuad *q;

    if (x1 < x0) { float t = x0; x0 = x1; x1 = t; }
    if (y1 < y0) { float t = y0; y0 = y1; y1 = t; }
    if (x0 >= g_cx1 || x1 <= g_cx0 || y0 >= g_cy1 || y1 <= g_cy0) return;
    if (x1 <= x0 || y1 <= y0) return;
    if (((top | bot) >> 24) == 0) return;

    if (y0 < g_cy0 || y1 > g_cy1) {
        float cy0 = y0 < g_cy0 ? g_cy0 : y0;
        float cy1 = y1 > g_cy1 ? g_cy1 : y1;
        if (top != bot) {
            unsigned int a = mix(top, bot, (cy0 - y0) / (y1 - y0));
            unsigned int b = mix(top, bot, (cy1 - y0) / (y1 - y0));
            top = a; bot = b;
        }
        y0 = cy0; y1 = cy1;
    }
    if (x0 < g_cx0) x0 = g_cx0;
    if (x1 > g_cx1) x1 = g_cx1;

    if (g_nquads >= QUAD_MAX) flush_quads();
    q = &g_quads[g_nquads++];
    q->x0 = x0 * GFX_SCALE; q->y0 = y0 * GFX_SCALE;
    q->x1 = x1 * GFX_SCALE; q->y1 = y1 * GFX_SCALE;
    q->top = top; q->bot = bot;
}

void gfx_quad(float x, float y, float w, float h, unsigned int c)
{
    gfx_quad_grad_v(x, y, w, h, c, c);
}

void gfx_hline(float x, float y, float w, float thick, unsigned int c)
{
    gfx_quad(x, y, w, thick, c);
}

void gfx_rect_outline(float x, float y, float w, float h, float t,
                      unsigned int c)
{
    gfx_quad(x, y, w, t, c);
    gfx_quad(x, y + h - t, w, t, c);
    gfx_quad(x, y, t, h, c);
    gfx_quad(x + w - t, y, t, h, c);
}

void gfx_clip(int x, int y, int w, int h)
{
    g_cx0 = (float)(x < 0 ? 0 : x);
    g_cy0 = (float)(y < 0 ? 0 : y);
    g_cx1 = (float)(x + w > SCR_W ? SCR_W : x + w);
    g_cy1 = (float)(y + h > SCR_H ? SCR_H : y + h);
}

void gfx_clip_reset(void)
{
    gfx_clip(0, 0, SCR_W, SCR_H);
}

void gfx_draw_background(float time)
{
    int i;
    (void)time;

    gfx_quad(0, 0, SCR_W, SCR_H, TH.bg);

    for (i = GRID; i < SCR_W; i += GRID)
        gfx_quad((float)i, 0, 1, SCR_H, TH.grid);
    for (i = GRID; i < SCR_H; i += GRID)
        gfx_quad(0, (float)i, SCR_W, 1, TH.grid);
}

Texture *tex_create(int w, int h)
{
    Texture *t = (Texture *)calloc(1, sizeof(Texture));
    if (!t) return NULL;
    t->w = w;
    t->h = h;
    t->data = (uint32_t *)calloc((size_t)w * h, 4);
    if (!t->data) { free(t); return NULL; }
    return t;
}

void tex_free(Texture *t)
{
    if (!t) return;
    free(t->data);
    t->data = NULL;
    t->dead_frame = g_frame_ctr;
    t->next_dead = g_dead;
    g_dead = t;
}

void tex_upload(Texture *t)
{
    if (!t || !t->data || t->dev) return;
    t->dev = gfxdev_tex_create(t->w, t->h, t->data);
    free(t->data);
    t->data = NULL;
}

static int clip_sprite(const Sprite *s, DevSprite *o)
{
    float x0 = s->x, y0 = s->y, x1 = s->x + s->w, y1 = s->y + s->h;
    float u0 = s->u0, v0 = s->v0, u1 = s->u1, v1 = s->v1;
    float du, dv;

    if (s->w <= 0 || s->h <= 0) return 0;
    if (x0 >= g_cx1 || x1 <= g_cx0 || y0 >= g_cy1 || y1 <= g_cy0) return 0;
    du = (u1 - u0) / s->w;
    dv = (v1 - v0) / s->h;
    if (x0 < g_cx0) { u0 += (g_cx0 - x0) * du; x0 = g_cx0; }
    if (x1 > g_cx1) { u1 -= (x1 - g_cx1) * du; x1 = g_cx1; }
    if (y0 < g_cy0) { v0 += (g_cy0 - y0) * dv; y0 = g_cy0; }
    if (y1 > g_cy1) { v1 -= (y1 - g_cy1) * dv; y1 = g_cy1; }

    o->x0 = x0 * GFX_SCALE; o->y0 = y0 * GFX_SCALE;
    o->x1 = x1 * GFX_SCALE; o->y1 = y1 * GFX_SCALE;
    o->u0 = u0; o->v0 = v0; o->u1 = u1; o->v1 = v1;
    return 1;
}

void gfx_sprites(Texture *t, const Sprite *s, int n, unsigned int tint, int linear)
{
    DevSprite out[SPRITE_MAX];
    int i, k = 0;

    if (!t || !t->dev || n <= 0 || (tint >> 24) == 0) return;
    flush_quads();
    for (i = 0; i < n; i++) {
        if (clip_sprite(&s[i], &out[k])) k++;
        if (k == SPRITE_MAX) {
            gfxdev_sprites(t->dev, out, k, tint, linear);
            k = 0;
        }
    }
    if (k > 0) gfxdev_sprites(t->dev, out, k, tint, linear);
}

static void blit(Texture *t, float x, float y, float w, float h,
                 unsigned int tint, int linear)
{
    Sprite s;
    s.x = x; s.y = y; s.w = w; s.h = h;
    s.u0 = 0; s.v0 = 0; s.u1 = 1; s.v1 = 1;
    gfx_sprites(t, &s, 1, tint, linear);
}

void gfx_blit(Texture *t, float x, float y, float w, float h, unsigned int tint)
{
    blit(t, x, y, w, h, tint, 1);
}

void gfx_blit_nn(Texture *t, float x, float y, float w, float h, unsigned int tint)
{
    blit(t, x, y, w, h, tint, 0);
}
