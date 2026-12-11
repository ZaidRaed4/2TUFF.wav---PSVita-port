#ifndef GFX_H
#define GFX_H

#include <stdint.h>

#define GFX_SCALE 2

typedef struct Texture {
    int w, h;
    uint32_t *data;
    void *dev;
    unsigned int dead_frame;
    struct Texture *next_dead;
} Texture;

typedef struct {
    float x, y, w, h;
    float u0, v0, u1, v1;
} Sprite;

int   gfx_init(void);
void  gfx_shutdown(void);

void  gfx_begin_frame(void);
void  gfx_end_frame(void);
float gfx_dt(void);
unsigned int gfx_frame(void);

void gfx_quad(float x, float y, float w, float h, unsigned int color);
void gfx_quad_grad_v(float x, float y, float w, float h,
                     unsigned int top, unsigned int bot);
void gfx_rect_outline(float x, float y, float w, float h, float t,
                      unsigned int color);
void gfx_hline(float x, float y, float w, float thick, unsigned int color);

void gfx_clip(int x, int y, int w, int h);
void gfx_clip_reset(void);

void gfx_draw_background(float time);

Texture *tex_create(int w, int h);
void     tex_free(Texture *t);
void     tex_upload(Texture *t);

void gfx_sprites(Texture *t, const Sprite *s, int n, unsigned int tint, int linear);
void gfx_blit(Texture *t, float x, float y, float w, float h, unsigned int tint);
void gfx_blit_nn(Texture *t, float x, float y, float w, float h, unsigned int tint);

#endif
