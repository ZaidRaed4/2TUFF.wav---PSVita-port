#include <string.h>
#include <vita2d.h>

#include "gfx_dev.h"

#define POOL_SIZE (8 * 1024 * 1024)

int gfxdev_init(void)
{
    if (vita2d_init_advanced(POOL_SIZE) < 0) return -1;
    vita2d_set_clear_color(RGBA8(0, 0, 0, 255));
    vita2d_set_vblank_wait(1);
    return 0;
}

void gfxdev_shutdown(void)
{
    vita2d_fini();
}

void gfxdev_wait_idle(void)
{
    vita2d_wait_rendering_done();
}

void gfxdev_begin(void)
{
    vita2d_start_drawing();
    vita2d_clear_screen();
}

void gfxdev_end(void)
{
    vita2d_end_drawing();
    vita2d_swap_buffers();
}

void *gfxdev_tex_create(int w, int h, const uint32_t *rgba)
{
    vita2d_texture *t = vita2d_create_empty_texture((unsigned int)w, (unsigned int)h);
    unsigned int stride;
    uint8_t *dst;
    int y;
    if (!t) return NULL;
    stride = vita2d_texture_get_stride(t);
    dst = (uint8_t *)vita2d_texture_get_datap(t);
    for (y = 0; y < h; y++)
        memcpy(dst + (size_t)y * stride, rgba + (size_t)y * w, (size_t)w * 4);
    return t;
}

void gfxdev_tex_free(void *tex)
{
    vita2d_free_texture((vita2d_texture *)tex);
}

static void put_colour(vita2d_color_vertex *v, float x, float y, unsigned int c)
{
    v->x = x; v->y = y; v->z = 0.5f; v->color = c;
}

void gfxdev_quads(const DevQuad *q, int n)
{
    vita2d_color_vertex *v = (vita2d_color_vertex *)
        vita2d_pool_memalign((unsigned int)n * 6 * sizeof(*v), 16);
    int i;
    if (!v) return;
    for (i = 0; i < n; i++) {
        vita2d_color_vertex *o = v + i * 6;
        put_colour(&o[0], q[i].x0, q[i].y0, q[i].top);
        put_colour(&o[1], q[i].x1, q[i].y0, q[i].top);
        put_colour(&o[2], q[i].x1, q[i].y1, q[i].bot);
        put_colour(&o[3], q[i].x0, q[i].y0, q[i].top);
        put_colour(&o[4], q[i].x1, q[i].y1, q[i].bot);
        put_colour(&o[5], q[i].x0, q[i].y1, q[i].bot);
    }
    vita2d_draw_array(SCE_GXM_PRIMITIVE_TRIANGLES, v, (size_t)n * 6);
}

static void put_tex(vita2d_texture_vertex *v, float x, float y, float s, float t)
{
    v->x = x; v->y = y; v->z = 0.5f; v->u = s; v->v = t;
}

void gfxdev_sprites(void *tex, const DevSprite *s, int n, unsigned int tint, int linear)
{
    SceGxmTextureFilter flt = linear ? SCE_GXM_TEXTURE_FILTER_LINEAR
                                     : SCE_GXM_TEXTURE_FILTER_POINT;
    vita2d_texture_vertex *v = (vita2d_texture_vertex *)
        vita2d_pool_memalign((unsigned int)n * 6 * sizeof(*v), 16);
    int i;
    if (!v) return;
    for (i = 0; i < n; i++) {
        vita2d_texture_vertex *o = v + i * 6;
        put_tex(&o[0], s[i].x0, s[i].y0, s[i].u0, s[i].v0);
        put_tex(&o[1], s[i].x1, s[i].y0, s[i].u1, s[i].v0);
        put_tex(&o[2], s[i].x1, s[i].y1, s[i].u1, s[i].v1);
        put_tex(&o[3], s[i].x0, s[i].y0, s[i].u0, s[i].v0);
        put_tex(&o[4], s[i].x1, s[i].y1, s[i].u1, s[i].v1);
        put_tex(&o[5], s[i].x0, s[i].y1, s[i].u0, s[i].v1);
    }
    vita2d_texture_set_filters((vita2d_texture *)tex, flt, flt);
    vita2d_draw_array_textured((vita2d_texture *)tex, SCE_GXM_PRIMITIVE_TRIANGLES,
                               v, (size_t)n * 6, tint);
}
