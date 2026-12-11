#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "mp3stream.h"
#include "plat.h"

#define BUF_SIZE     (64 * 1024)
#define INDEX_STRIDE 16
#define REOPEN_TRIES 12

#ifndef O_BINARY
#define O_BINARY 0
#endif

static const short BR_V1[16] = {0, 32, 40, 48, 56, 64, 80, 96,
                                112, 128, 160, 192, 224, 256, 320, 0};
static const short BR_V2[16] = {0, 8, 16, 24, 32, 40, 48, 56,
                                64, 80, 96, 112, 128, 144, 160, 0};
static const int RATE[4][3] = {
    {11025, 12000, 8000},
    {0, 0, 0},
    {22050, 24000, 16000},
    {44100, 48000, 32000}
};

int mp3_parse_header(const unsigned char *h, Mp3Frame *out)
{
    int ver, layer, bri, sri, pad, br;

    if (h[0] != 0xFF || (h[1] & 0xE0) != 0xE0) return 0;
    ver   = (h[1] >> 3) & 3;
    layer = (h[1] >> 1) & 3;
    bri   = (h[2] >> 4) & 15;
    sri   = (h[2] >> 2) & 3;
    pad   = (h[2] >> 1) & 1;
    if (ver == 1 || layer != 1 || bri == 0 || bri == 15 || sri == 3) return 0;

    br = (ver == 3) ? BR_V1[bri] : BR_V2[bri];
    out->version  = ver;
    out->channels = ((h[3] >> 6) == 3) ? 1 : 2;
    out->rate     = RATE[ver][sri];
    out->samples  = (ver == 3) ? 1152 : 576;
    out->size     = out->samples / 8 * br * 1000 / out->rate + pad;
    return out->size > 4 && out->size <= MP3_MAX_FRAME;
}

static int compatible(const Mp3Frame *a, const Mp3Frame *b)
{
    return a->version == b->version && a->rate == b->rate;
}

static int try_reopen(Mp3Stream *s)
{
    int i;
    for (i = 0; i < REOPEN_TRIES; i++) {
        if (s->fd >= 0) close(s->fd);
        plat_sleep_us(150000);
        s->fd = open(s->path, O_RDONLY | O_BINARY);
        if (s->fd >= 0) return 1;
    }
    return 0;
}

static int read_at(Mp3Stream *s, long off, unsigned char *dst, int want)
{
    int attempt, got = 0;
    for (attempt = 0; attempt < 2; attempt++) {
        int r = -1;
        got = 0;
        if (s->fd >= 0 && lseek(s->fd, off, SEEK_SET) == off) {
            while (got < want) {
                r = (int)read(s->fd, dst + got, (size_t)(want - got));
                if (r <= 0) break;
                got += r;
            }
        }
        if (r >= 0) return got;
        if (!try_reopen(s)) break;
    }
    return -1;
}

static int ensure(Mp3Stream *s, long off, int need)
{
    int got;
    if (off >= s->buf_off && off + need <= s->buf_off + s->buf_len) return 1;
    got = read_at(s, off, s->buf, BUF_SIZE);
    if (got < 0) { s->buf_len = 0; return MP3S_ERR_READ; }
    s->buf_off = off;
    s->buf_len = got;
    return got >= need;
}

static const unsigned char *at(const Mp3Stream *s, long off)
{
    return s->buf + (off - s->buf_off);
}

static int resync(Mp3Stream *s, long from, long *found, Mp3Frame *f)
{
    long p;
    for (p = from; p + 4 <= s->end; p++) {
        Mp3Frame nf;
        long next;
        int r = ensure(s, p, 4);
        if (r < 0) return r;
        if (r == 0) return 0;
        if (*at(s, p) != 0xFF) continue;
        if (!mp3_parse_header(at(s, p), f)) continue;
        if (s->first.rate && !compatible(&s->first, f)) continue;
        next = p + f->size;
        if (next > s->end) continue;
        if (next + 4 <= s->end) {
            r = ensure(s, p, f->size + 4);
            if (r < 0) return r;
            if (r == 0) continue;
            if (!mp3_parse_header(at(s, next), &nf) || !compatible(f, &nf)) continue;
        }
        *found = p;
        return 1;
    }
    return 0;
}

static int locate(Mp3Stream *s, Mp3Frame *f)
{
    long p = s->pos;
    int r;

    if (p + 4 > s->end) return 0;
    r = ensure(s, p, 4);
    if (r < 0) return r;
    if (r == 0) return 0;
    if (mp3_parse_header(at(s, p), f) && compatible(&s->first, f)) {
        if (p + f->size > s->end) return 0;
    } else {
        r = resync(s, p, &p, f);
        if (r <= 0) return r;
    }
    s->pos = p;

    if (s->frame_no % INDEX_STRIDE == 0) {
        int slot = (int)(s->frame_no / INDEX_STRIDE);
        if (slot == s->index_n) {
            if (s->index_n >= s->index_cap) {
                int nc = s->index_cap ? s->index_cap * 2 : 1024;
                unsigned int *ni =
                    (unsigned int *)realloc(s->index, (size_t)nc * sizeof(*ni));
                if (ni) { s->index = ni; s->index_cap = nc; }
            }
            if (s->index_n < s->index_cap) s->index[s->index_n++] = (unsigned int)p;
        }
    }
    return 1;
}

static long skip_id3v2(Mp3Stream *s)
{
    long off = 0;
    for (;;) {
        const unsigned char *h;
        if (ensure(s, off, 10) <= 0) return off;
        h = at(s, off);
        if (h[0] != 'I' || h[1] != 'D' || h[2] != '3') return off;
        off += 10 + (((long)(h[6] & 0x7f) << 21) | ((h[7] & 0x7f) << 14) |
                     ((h[8] & 0x7f) << 7) | (h[9] & 0x7f)) +
               ((h[5] & 0x10) ? 10 : 0);
        if (off >= s->end) return 0;
    }
}

static int is_info_frame(const unsigned char *d, const Mp3Frame *f)
{
    int side = (f->version == 3) ? (f->channels == 1 ? 17 : 32)
                                 : (f->channels == 1 ? 9 : 17);
    if (f->size >= 4 + side + 8 &&
        (!memcmp(d + 4 + side, "Xing", 4) || !memcmp(d + 4 + side, "Info", 4)))
        return 1;
    return f->size >= 40 && !memcmp(d + 36, "VBRI", 4);
}

int mp3s_open(Mp3Stream *s, const char *path)
{
    long p;
    int r;

    memset(s, 0, sizeof(*s));
    strncpy(s->path, path, sizeof(s->path) - 1);
    s->fd = open(path, O_RDONLY | O_BINARY);
    if (s->fd < 0) return MP3S_ERR_OPEN;
    s->buf = (unsigned char *)malloc(BUF_SIZE);
    if (!s->buf) { mp3s_close(s); return MP3S_ERR_ALLOC; }

    s->end = (long)lseek(s->fd, 0, SEEK_END);
    if (s->end > 128) {
        unsigned char tag[3];
        if (read_at(s, s->end - 128, tag, 3) == 3 && !memcmp(tag, "TAG", 3))
            s->end -= 128;
    }

    r = resync(s, skip_id3v2(s), &p, &s->first);
    if (r <= 0) {
        mp3s_close(s);
        return r < 0 ? r : MP3S_ERR_SYNC;
    }
    if (ensure(s, p, s->first.size) > 0 && is_info_frame(at(s, p), &s->first))
        p += s->first.size;

    s->start = p;
    s->pos   = p;
    return 0;
}

int mp3s_next(Mp3Stream *s, Mp3Frame *f, const unsigned char **data)
{
    int r = locate(s, f);
    if (r <= 0) return r;
    r = ensure(s, s->pos, f->size);
    if (r <= 0) return r;
    *data = at(s, s->pos);
    s->pos += f->size;
    s->frame_no++;
    return 1;
}

long mp3s_seek_frame(Mp3Stream *s, long frame)
{
    long slot;
    if (frame < 0) frame = 0;

    slot = frame / INDEX_STRIDE;
    if (slot >= s->index_n) slot = s->index_n - 1;
    if (frame < s->frame_no || slot * INDEX_STRIDE > s->frame_no) {
        if (slot < 0) { s->pos = s->start; s->frame_no = 0; }
        else {
            s->pos = (long)s->index[slot];
            s->frame_no = slot * INDEX_STRIDE;
        }
    }
    while (s->frame_no < frame) {
        Mp3Frame f;
        if (locate(s, &f) <= 0) break;
        s->pos += f.size;
        s->frame_no++;
    }
    return s->frame_no;
}

void mp3s_close(Mp3Stream *s)
{
    if (s->fd >= 0) close(s->fd);
    s->fd = -1;
    free(s->buf);   s->buf = NULL;
    free(s->index); s->index = NULL;
    s->index_n = s->index_cap = 0;
}
