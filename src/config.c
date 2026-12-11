#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"
#include "fileio.h"
#include "theme.h"
#include "text.h"
#include "image.h"
#include "app.h"

static char g_cfg_path[256] = "ux0:/data/2TUFFwav/settings.cfg";

void config_init(const char *base)
{
    const char *slash;
    int dirlen;

    if (!base || !base[0]) return;
    slash = strrchr(base, '/');
    if (!slash) return;
    dirlen = (int)(slash - base);
    if (dirlen <= 0 || dirlen > (int)sizeof(g_cfg_path) - 16) return;
    memcpy(g_cfg_path, base, (size_t)dirlen);
    strcpy(g_cfg_path + dirlen, "/settings.cfg");
}

static int read_kv(const char *buf, const char *key, int *out)
{
    const char *p = strstr(buf, key);
    if (!p) return 0;
    *out = atoi(p + strlen(key));
    return 1;
}

void config_load(void)
{
    char *buf = (char *)file_read_all(g_cfg_path, NULL);
    int v;

    if (!buf) return;

    if (read_kv(buf, "theme=", &v) && v >= 0 && v < THEME_COUNT)
        theme_set((ThemeId)v);
    if (read_kv(buf, "font=", &v) && (v == FACE_PLEX || v == FACE_PIXEL))
        text_set_face((FontFace)v);
    if (read_kv(buf, "cover=", &v))
        image_set_dither(v);
    if (read_kv(buf, "view=", &v) && (v == LIBVIEW_LIST || v == LIBVIEW_SHELF))
        libview_set((LibView)v);
    free(buf);
}

void config_save(void)
{
    char buf[64];
    int len = snprintf(buf, sizeof(buf), "theme=%d\nfont=%d\ncover=%d\nview=%d\n",
                       (int)theme_current(), (int)text_current_face(),
                       image_dither(), (int)libview_current());

    if (len > 0) file_write_all(g_cfg_path, buf, len);
}
