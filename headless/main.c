#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "app_main.h"
#include "audio.h"
#include "gfx_soft.h"
#include "input.h"
#include "plat.h"

static const struct { const char *name; unsigned int bit; } KEYS[] = {
    { "up", KEY_UP }, { "down", KEY_DOWN }, { "left", KEY_LEFT }, { "right", KEY_RIGHT },
    { "cross", KEY_CROSS }, { "circle", KEY_CIRCLE }, { "square", KEY_SQUARE },
    { "triangle", KEY_TRIANGLE }, { "l", KEY_LTRIGGER }, { "r", KEY_RTRIGGER },
    { "select", KEY_SELECT }, { "start", KEY_START }
};

static unsigned int key_bit(const char *n)
{
    size_t i;
    for (i = 0; i < sizeof(KEYS) / sizeof(KEYS[0]); i++)
        if (!strcmp(KEYS[i].name, n)) return KEYS[i].bit;
    fprintf(stderr, "unknown key %s\n", n);
    exit(2);
}

static void frames(int n, unsigned int held)
{
    while (n-- > 0) {
        app_frame(held);
        plat_sleep_us(16000);
    }
}

static void state(void)
{
    char err[64];
    audio_last_error(err, sizeof(err));
    printf("screen=%d mode=%d albums=%d playlists=%d trees=%d audio=%d ms=%d total=%d "
           "track=%d view=%d shuffle=%d tex=%d prims=%d err=[%s] title=[%s]\n",
           g_app.screen, g_app.mode, g_app.lib.album_count, g_app.lib.playlist_count,
           g_app.lib.tree_count, audio_state(), audio_elapsed_ms(), audio_total_sec(),
           g_app.np_index, g_app.np_view, g_app.shuffle, soft_live_textures(), soft_prims(),
           err, playback_title());
    fflush(stdout);
}

int main(int argc, char **argv)
{
    char cmd[32], arg[256];
    unsigned int held = 0;
    const char *roots[1];

    if (argc < 3) {
        fprintf(stderr, "usage: %s <music-dir> <data-dir/> < script\n", argv[0]);
        return 2;
    }
    roots[0] = argv[1];
    if (app_init(argv[2], roots, 1) < 0) return 1;

    while (scanf("%31s %255s", cmd, arg) == 2) {
        if      (!strcmp(cmd, "press"))   { frames(1, held | key_bit(arg)); frames(2, held); }
        else if (!strcmp(cmd, "hold"))    { held |= key_bit(arg); frames(1, held); }
        else if (!strcmp(cmd, "release")) { held &= ~key_bit(arg); frames(1, held); }
        else if (!strcmp(cmd, "wait"))    frames(atoi(arg), held);
        else if (!strcmp(cmd, "shot"))    soft_write_ppm(arg);
        else if (!strcmp(cmd, "state"))   { printf("%s: ", arg); state(); }
        else { fprintf(stderr, "unknown command %s\n", cmd); return 2; }
    }
    app_shutdown();
    printf("shutdown: live textures=%d\n", soft_live_textures());
    return 0;
}
