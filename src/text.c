#include <string.h>

#include "text.h"
#include "gfx.h"
#include "theme.h"
#include "font_plex.h"

#define RUN_MAX 128

typedef struct {
    Texture *tex;
    int cw, ch;
    int aw, ah;
    const unsigned char *adv;
} GFont;

static GFont F[2][2];
static int   g_face = FACE_PLEX;

static Texture *build_atlas(const unsigned char *cov, int w, int h)
{
    Texture *t = tex_create(w, h);
    int i;
    if (!t) return NULL;
    for (i = 0; i < w * h; i++)
        t->data[i] = ((unsigned int)cov[i] << 24) | 0x00FFFFFFu;
    tex_upload(t);
    return t;
}

static void set_font(int face, int sz, const unsigned char *cov, int w, int h,
                     int cw, int ch, const unsigned char *adv)
{
    F[face][sz].tex = build_atlas(cov, w, h);
    F[face][sz].cw  = cw;
    F[face][sz].ch  = ch;
    F[face][sz].aw  = w;
    F[face][sz].ah  = h;
    F[face][sz].adv = adv;
}

void text_init(void)
{
    set_font(FACE_PLEX,  F_SM, plex_sm, PLEX_SM_W, PLEX_SM_H, PLEX_SM_CW, PLEX_SM_CH, NULL);
    set_font(FACE_PLEX,  F_LG, plex_lg, PLEX_LG_W, PLEX_LG_H, PLEX_LG_CW, PLEX_LG_CH, NULL);

    set_font(FACE_PIXEL, F_SM, pixel_sm, PIX_SM_W, PIX_SM_H, PIX_SM_CW, PIX_SM_CH, pixel_sm_adv);
    set_font(FACE_PIXEL, F_LG, pixel_lg, PIX_LG_W, PIX_LG_H, PIX_LG_CW, PIX_LG_CH, pixel_lg_adv);
}

void text_shutdown(void)
{
    int face, sz;
    for (face = 0; face < 2; face++)
        for (sz = 0; sz < 2; sz++) {
            tex_free(F[face][sz].tex);
            F[face][sz].tex = NULL;
        }
}

void text_set_face(FontFace face)
{
    if (face == FACE_PLEX || face == FACE_PIXEL) g_face = face;
}
FontFace text_current_face(void) { return (FontFace)g_face; }

static int glyph_adv(const GFont *fn, unsigned int c)
{
    if (c >= 128) c = '?';
    return fn->adv ? fn->adv[c] : fn->cw;
}

int font_cw(Font f) { return F[FACE_PLEX][f].cw / GFX_SCALE; }
int font_ch(Font f) { return F[FACE_PLEX][f].ch / GFX_SCALE; }

static int text_w_dev(const GFont *fn, const char *s)
{
    const unsigned char *p = (const unsigned char *)s;
    int w = 0;
    while (*p) w += glyph_adv(fn, *p++);
    return w;
}

int text_w(Font f, const char *s)
{
    return (text_w_dev(&F[g_face][f], s) + GFX_SCALE - 1) / GFX_SCALE;
}

static void draw_run(Font f, float x, float y, unsigned int col,
                     const char *s, float scale, int linear)
{
    const unsigned char *p = (const unsigned char *)s;
    GFont *fn = &F[g_face][f];
    Sprite run[RUN_MAX];
    float inv = scale / GFX_SCALE;
    float pen = x;
    float dw, dh;
    int k = 0;

    if (!fn->tex || !s) return;
    dw = fn->cw * inv;
    dh = fn->ch * inv;

    for (; *p; p++) {
        unsigned int c = *p >= 128 ? '?' : *p;
        if (c != ' ') {
            int gx = (int)(c % PLEX_COLS) * fn->cw;
            int gy = (int)(c / PLEX_COLS) * fn->ch;
            Sprite *g = &run[k++];
            g->x = pen; g->y = y; g->w = dw; g->h = dh;
            g->u0 = (float)gx / fn->aw;
            g->v0 = (float)gy / fn->ah;
            g->u1 = (float)(gx + fn->cw) / fn->aw;
            g->v1 = (float)(gy + fn->ch) / fn->ah;
            if (k == RUN_MAX) {
                gfx_sprites(fn->tex, run, k, col, linear);
                k = 0;
            }
        }
        pen += glyph_adv(fn, c) * inv;
    }
    if (k > 0) gfx_sprites(fn->tex, run, k, col, linear);
}

void text_put(Font f, int x, int y, unsigned int col, const char *s)
{
    draw_run(f, (float)x, (float)y, col, s, 1.0f, 0);
}

void text_put_scaled(Font f, int x, int y, unsigned int col, const char *s, float scale)
{
    draw_run(f, (float)x, (float)y, col, s, scale, 1);
}

void text_put_center(Font f, int cx, int y, unsigned int col, const char *s)
{
    text_put(f, cx - text_w(f, s) / 2, y, col, s);
}

void text_put_right(Font f, int x_right, int y, unsigned int col, const char *s)
{
    text_put(f, x_right - text_w(f, s), y, col, s);
}

void text_put_clip(Font f, int x, int y, unsigned int col, const char *s, int maxw)
{
    const GFont *fn = &F[g_face][f];
    char buf[192];
    int i, w, dotw, keep, room;

    if (maxw <= 0) return;
    if (text_w(f, s) <= maxw) { text_put(f, x, y, col, s); return; }

    room = maxw * GFX_SCALE;
    dotw = 2 * glyph_adv(fn, '.');
    w = 0; keep = 0;
    for (i = 0; s[i] && keep < (int)sizeof(buf) - 3; i++) {
        int a = glyph_adv(fn, (unsigned char)s[i]);
        if (w + a > room - dotw) break;
        w += a;
        buf[keep++] = s[i];
    }
    buf[keep] = '.';
    buf[keep + 1] = '.';
    buf[keep + 2] = '\0';
    text_put(f, x, y, col, buf);
}
