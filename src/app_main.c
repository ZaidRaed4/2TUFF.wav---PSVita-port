#include <string.h>

#include "app.h"
#include "app_main.h"
#include "audio.h"
#include "config.h"
#include "favorites.h"
#include "gfx.h"
#include "library.h"
#include "metacache.h"
#include "plat.h"
#include "text.h"
#include "theme.h"

int app_init(const char *data_dir, const char *const *roots, int nroots)
{
    if (gfx_init() < 0) return -1;
    text_init();
    audio_init();

    config_init(data_dir);
    config_load();
    metacache_init(data_dir);
    metacache_load();
    favorites_init(data_dir);
    favorites_load();

    memset(&g_app, 0, sizeof(g_app));
    g_app.screen = SCREEN_LIBRARY;
    g_app.mode = MODE_ALBUMS;
    g_app.preview_for = -1;
    library_scan(&g_app.lib, roots, nroots);
    favorites_attach(&g_app.lib);
    return 0;
}

void app_frame(unsigned int buttons)
{
    g_held = buttons;
    g_pressed = g_held & ~g_app.btn_prev;
    g_app.btn_prev = g_held;

    g_app.time += gfx_dt();
    handle_auto_advance();

    gfx_begin_frame();
    gfx_draw_background(g_app.time);
    switch (g_app.screen) {
    case SCREEN_LIBRARY:    scr_library();    break;
    case SCREEN_RECORD:     scr_record();     break;
    case SCREEN_NOWPLAYING: scr_nowplaying(); break;
    }
    gfx_end_frame();
}

void app_shutdown(void)
{
    audio_shutdown();
#if LYRICS_ENABLED
    lyrics_free(&g_app.lyrics);
#endif
    tex_free(g_app.preview_tex);
    tex_free(g_app.rec_thumb_tex);
    tex_free(g_app.play_tex);
    library_free(&g_app.lib);
    metacache_save();
    metacache_free();
    favorites_save();
    favorites_free();
    text_shutdown();
    gfx_shutdown();
}
