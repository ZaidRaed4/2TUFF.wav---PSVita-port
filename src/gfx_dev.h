#ifndef GFX_DEV_H
#define GFX_DEV_H

#include <stdint.h>

typedef struct {
    float x0, y0, x1, y1;
    unsigned int top, bot;
} DevQuad;

typedef struct {
    float x0, y0, x1, y1;
    float u0, v0, u1, v1;
} DevSprite;

int   gfxdev_init(void);
void  gfxdev_shutdown(void);
void  gfxdev_begin(void);
void  gfxdev_end(void);
void  gfxdev_wait_idle(void);

void *gfxdev_tex_create(int w, int h, const uint32_t *rgba);
void  gfxdev_tex_free(void *tex);

void  gfxdev_quads(const DevQuad *q, int n);
void  gfxdev_sprites(void *tex, const DevSprite *s, int n, unsigned int tint, int linear);

#endif
