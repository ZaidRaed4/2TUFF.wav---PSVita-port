#include <stdio.h>
#include <string.h>

#include "audio.h"
#include "audio_dev.h"
#include "mp3stream.h"
#include "plat.h"

#define PREROLL_FRAMES 4
#define MAX_BAD_FRAMES 60

enum { REQ_NONE = 0, REQ_PLAY, REQ_STOP, REQ_PAUSE, REQ_RESUME };

static PlatMutex  *g_lock   = NULL;
static PlatThread *g_thread = NULL;
static volatile int g_thread_run = 1;

static volatile int g_req = REQ_NONE;
static char         g_req_path[512];
static volatile int g_req_total = 0;

static volatile int g_seek_req = 0;
static volatile int g_seek_ms  = 0;

static volatile int g_state = AUDIO_STOPPED;
static volatile int g_elapsed_ms = 0;
static volatile int g_total_sec = 0;
static volatile int g_finished = 0;

static volatile int g_level_q = 0;
static volatile int g_bass_q  = 0;

static volatile int g_band_q[AUDIO_BANDS];

enum {
    AERR_NONE = 0, AERR_OPEN, AERR_SYNC, AERR_READ,
    AERR_CODEC, AERR_DECODE, AERR_ALLOC, AERR_THREAD, AERR_OUT
};
static volatile int g_err_where = AERR_NONE;
static volatile int g_err_code  = 0;

static void set_err(int where, int code) { g_err_code = code; g_err_where = where; }

static Mp3Stream g_stream;
static short     g_pcm[MP3_MAX_SAMPLES * 2];

static void lock(void)   { plat_mutex_lock(g_lock); }
static void unlock(void) { plat_mutex_unlock(g_lock); }

#define BAND_LP (AUDIO_BANDS - 1)

static const float BAND_A[BAND_LP] = {
    0.008f, 0.013f, 0.020f, 0.030f, 0.045f, 0.066f, 0.098f, 0.139f,
    0.192f, 0.269f, 0.366f, 0.481f, 0.604f, 0.723f, 0.819f
};

static const float BAND_GAIN[AUDIO_BANDS] = {
     5.0f,  6.0f,  7.5f,  9.0f, 11.0f, 13.0f, 16.0f, 19.0f,
    23.0f, 27.0f, 32.0f, 38.0f, 45.0f, 54.0f, 64.0f, 76.0f
};

static void publish_env(float lvl, float bass)
{
    float pl = g_level_q / 4096.0f, pb = g_bass_q / 4096.0f;
    pl += ((lvl  > pl) ? 0.50f : 0.12f) * (lvl  - pl);
    pb += ((bass > pb) ? 0.60f : 0.10f) * (bass - pb);
    g_level_q = (int)(pl * 4096.0f);
    g_bass_q  = (int)(pb * 4096.0f);
}

static void publish_bands(const float *band)
{
    int k;
    for (k = 0; k < AUDIO_BANDS; k++) {
        float p = g_band_q[k] / 4096.0f;
        p += ((band[k] > p) ? 0.55f : 0.14f) * (band[k] - p);
        g_band_q[k] = (int)(p * 4096.0f);
    }
}

static void analyze_pcm(const short *buf, int frames, float *lp, float *lpb)
{
    long sum = 0, bsum = 0;
    long bacc[AUDIO_BANDS];
    int i, k;
    float lpv = *lp;
    float lvl, bass, band[AUDIO_BANDS];
    if (frames <= 0) return;
    for (k = 0; k < AUDIO_BANDS; k++) bacc[k] = 0;
    for (i = 0; i < frames; i++) {
        int   m = ((int)buf[2 * i] + (int)buf[2 * i + 1]) >> 1;
        int   a = m < 0 ? -m : m;
        float fm = (float)m, d;
        float b;
        sum += a;
        lpv += 0.018f * (fm - lpv);
        b = lpv < 0 ? -lpv : lpv;
        bsum += (long)b;

        for (k = 0; k < BAND_LP; k++) {
            lpb[k] += BAND_A[k] * (fm - lpb[k]);
            d = (k == 0) ? lpb[0] : (lpb[k] - lpb[k - 1]);
            bacc[k] += (long)(d < 0 ? -d : d);
        }
        d = fm - lpb[BAND_LP - 1];
        bacc[BAND_LP] += (long)(d < 0 ? -d : d);
    }
    *lp = lpv;
    lvl  = (float)sum  / frames / 32768.0f * 3.2f;
    bass = (float)bsum / frames / 32768.0f * 6.5f;
    if (lvl  > 1.0f) lvl  = 1.0f;
    if (bass > 1.0f) bass = 1.0f;
    publish_env(lvl, bass);
    for (k = 0; k < AUDIO_BANDS; k++) {
        float v = (float)bacc[k] / frames / 32768.0f * BAND_GAIN[k];
        band[k] = v > 1.0f ? 1.0f : v;
    }
    publish_bands(band);
}

static void meters_reset(void)
{
    int k;
    g_level_q = 0;
    g_bass_q  = 0;
    for (k = 0; k < AUDIO_BANDS; k++) g_band_q[k] = 0;
}

static long do_seek(Mp3Stream *s, int ms)
{
    long target = (long)((long long)ms * s->first.rate / 1000 / s->first.samples);
    long from   = mp3s_seek_frame(s, target > PREROLL_FRAMES ? target - PREROLL_FRAMES : 0);

    decoder_reset();
    while (from < target) {
        Mp3Frame f;
        const unsigned char *data;
        if (mp3s_next(s, &f, &data) <= 0) break;
        decoder_decode(data, f.size, g_pcm, MP3_MAX_SAMPLES);
        from++;
    }
    return from;
}

static void fail(int where, int code)
{
    set_err(where, code);
    g_state = AUDIO_STOPPED;
}

static void play_file(const char *path, int total)
{
    Mp3Stream *s = &g_stream;
    float lpf = 0.0f;
    float lpb[BAND_LP] = {0};
    long long played = 0;
    int r, rate, grain, channels, bad = 0;

    r = mp3s_open(s, path);
    if (r < 0) {
        fail(r == MP3S_ERR_OPEN ? AERR_OPEN : r == MP3S_ERR_SYNC ? AERR_SYNC
           : r == MP3S_ERR_ALLOC ? AERR_ALLOC : AERR_READ, 0);
        return;
    }
    rate     = s->first.rate;
    grain    = s->first.samples;
    channels = s->first.channels;

    r = decoder_open(channels, s->first.version);
    if (r < 0) { mp3s_close(s); fail(AERR_CODEC, r); return; }

    r = audio_out_open(grain, rate);
    if (r < 0) { decoder_close(); mp3s_close(s); fail(AERR_OUT, r); return; }

    lock();
    g_seek_req = 0;
    unlock();
    g_total_sec  = (total > 0) ? total : 0;
    g_elapsed_ms = 0;
    set_err(AERR_NONE, 0);
    g_state      = AUDIO_PLAYING;

    for (;;) {
        int req, seek, seek_ms, got;
        Mp3Frame f;
        const unsigned char *data;

        lock();
        req = g_req;
        if (req == REQ_STOP) { g_req = REQ_NONE; unlock(); break; }
        if (req == REQ_PLAY) { unlock(); break; }
        if (req == REQ_PAUSE)       { g_req = REQ_NONE; g_state = AUDIO_PAUSED; }
        else if (req == REQ_RESUME) { g_req = REQ_NONE; g_state = AUDIO_PLAYING; }
        seek = g_seek_req; seek_ms = g_seek_ms; g_seek_req = 0;
        unlock();

        if (seek) {
            played = (long long)do_seek(s, seek_ms) * grain;
            g_elapsed_ms = (int)(played * 1000 / rate);
        }

        if (g_state == AUDIO_PAUSED) { plat_sleep_us(12000); continue; }

        r = mp3s_next(s, &f, &data);
        if (r < 0) { set_err(AERR_READ, 0); break; }
        if (r == 0) {
            lock();
            if (g_req != REQ_PLAY) g_finished = 1;
            unlock();
            break;
        }

        if (f.channels != channels) {
            decoder_close();
            channels = f.channels;
            r = decoder_open(channels, f.version);
            if (r < 0) { set_err(AERR_CODEC, r); break; }
        }

        got = decoder_decode(data, f.size, g_pcm, MP3_MAX_SAMPLES);
        if (got < 0) {
            if (++bad >= MAX_BAD_FRAMES) { set_err(AERR_DECODE, got); break; }
            got = 0;
        } else {
            bad = 0;
        }
        if (got < grain)
            memset(g_pcm + got * 2, 0, (size_t)(grain - got) * 2 * sizeof(short));

        analyze_pcm(g_pcm, grain, &lpf, lpb);
        r = audio_out_write(g_pcm);
        if (r < 0) { set_err(AERR_OUT, r); break; }

        played += grain;
        g_elapsed_ms = (int)(played * 1000 / rate);
    }

    decoder_close();
    mp3s_close(s);
    g_state = AUDIO_STOPPED;
    meters_reset();
}

static void audio_thread(void)
{
    while (g_thread_run) {
        int req = REQ_NONE;
        char path[512];
        int total = 0;

        lock();
        if (g_req == REQ_PLAY) {
            req = REQ_PLAY;
            g_req = REQ_NONE;
            memcpy(path, g_req_path, sizeof(path));
            total = g_req_total;
        } else {
            g_req = REQ_NONE;
        }
        unlock();

        if (req == REQ_PLAY) play_file(path, total);
        else                 plat_sleep_us(15000);
    }
}

int audio_init(void)
{
    g_lock = plat_mutex_create();
    if (!g_lock) { set_err(AERR_THREAD, 0); return -1; }

    g_thread_run = 1;
    g_thread = plat_thread_start("2tuff_audio", audio_thread);
    if (!g_thread) { set_err(AERR_THREAD, 0); return -1; }
    return 0;
}

void audio_shutdown(void)
{
    if (!g_lock) return;
    lock(); g_thread_run = 0; g_req = REQ_STOP; unlock();
    if (g_thread) { plat_thread_join(g_thread); g_thread = NULL; }
    audio_out_close();
    plat_mutex_destroy(g_lock);
    g_lock = NULL;
}

void audio_play_file(const char *path, int total_sec)
{
    if (!g_lock) return;
    lock();
    g_req = REQ_PLAY;
    strncpy(g_req_path, path, sizeof(g_req_path) - 1);
    g_req_path[sizeof(g_req_path) - 1] = '\0';
    g_req_total = total_sec;
    g_finished = 0;
    unlock();
}

void audio_pause(void)
{
    if (!g_lock) return;
    lock();
    if (g_state == AUDIO_PLAYING) g_req = REQ_PAUSE;
    unlock();
}

void audio_resume(void)
{
    if (!g_lock) return;
    lock();
    if (g_state == AUDIO_PAUSED) g_req = REQ_RESUME;
    unlock();
}

void audio_toggle_pause(void)
{
    int st = g_state;
    if (st == AUDIO_PLAYING) audio_pause();
    else if (st == AUDIO_PAUSED) audio_resume();
}

void audio_stop(void)
{
    if (!g_lock) return;
    lock(); g_req = REQ_STOP; unlock();
}

void audio_seek(int target_ms)
{
    if (!g_lock) return;
    if (target_ms < 0) target_ms = 0;
    lock();
    if (g_state == AUDIO_PLAYING || g_state == AUDIO_PAUSED) {
        g_seek_ms  = target_ms;
        g_seek_req = 1;
    }
    unlock();
}

AudioState audio_state(void)   { return (AudioState)g_state; }
int audio_total_sec(void)      { return g_total_sec; }
int audio_elapsed_sec(void)    { return g_elapsed_ms / 1000; }
int audio_elapsed_ms(void)     { return g_elapsed_ms; }

float audio_progress(void)
{
    int tot = g_total_sec;
    if (tot <= 0) return 0.0f;
    {
        float p = (float)(g_elapsed_ms / 1000.0f) / (float)tot;
        if (p < 0) p = 0;
        if (p > 1) p = 1;
        return p;
    }
}

int  audio_finished(void)       { return g_finished; }
void audio_clear_finished(void) { g_finished = 0; }

float audio_level(void) { return g_level_q / 4096.0f; }
float audio_bass(void)  { return g_bass_q  / 4096.0f; }

int audio_bands(float *out, int n)
{
    int k;
    if (!out || n <= 0) return 0;
    if (n > AUDIO_BANDS) n = AUDIO_BANDS;
    for (k = 0; k < n; k++) out[k] = g_band_q[k] / 4096.0f;
    return n;
}

int audio_last_error(char *out, int n)
{
    int where = g_err_where;
    int code  = g_err_code;
    const char *label;

    if (!out || n <= 0) return 0;
    if (where == AERR_NONE) { out[0] = '\0'; return 0; }

    switch (where) {
        case AERR_OPEN:    label = "FILE OPEN FAILED";  break;
        case AERR_SYNC:    label = "MP3 NO FRAME SYNC"; break;
        case AERR_READ:    label = "FILE READ FAILED";  break;
        case AERR_CODEC:   label = "CODEC INIT FAILED"; break;
        case AERR_DECODE:  label = "MP3 DECODE FAILED"; break;
        case AERR_ALLOC:   label = "OUT OF MEMORY";     break;
        case AERR_THREAD:  label = "AUDIO THREAD FAIL"; break;
        case AERR_OUT:     label = "AUDIO OUT FAILED";  break;
        default:           label = "AUDIO ERROR";       break;
    }
    if (code) snprintf(out, n, "%s (%08X)", label, (unsigned int)code);
    else      snprintf(out, n, "%s", label);
    return 1;
}
