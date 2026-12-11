#include <psp2/audiodec.h>
#include <psp2/audioout.h>
#include <psp2/sysmodule.h>

#include <malloc.h>
#include <string.h>

#include "audio_dev.h"

#define OUT_BUFFERS 4
#define OUT_MAX     1152

static SceAudiodecCtrl g_ctrl;
static SceAudiodecInfo g_info;
static int             g_lib_ready = 0;
static int             g_dec_open  = 0;
static unsigned char  *g_es  = NULL;
static unsigned char  *g_pcm = NULL;

#define ES_BYTES  SCE_AUDIODEC_ROUND_UP(SCE_AUDIODEC_MP3_MAX_ES_SIZE)
#define PCM_BYTES SCE_AUDIODEC_ROUND_UP(SCE_AUDIODEC_MP3_MAX_SAMPLES * 2 * sizeof(short))

static short g_out[OUT_BUFFERS][OUT_MAX * 2] __attribute__((aligned(64)));
static int   g_out_next  = 0;
static int   g_out_port  = -1;
static int   g_out_grain = 0;
static int   g_out_rate  = 0;

static int init_library(void)
{
    SceAudiodecInitParam p;
    int r;
    memset(&p, 0, sizeof(p));
    p.mp3.size = sizeof(p.mp3);
    p.mp3.totalStreams = 1;
    r = sceAudiodecInitLibrary(SCE_AUDIODEC_TYPE_MP3, &p);
    return r == (int)SCE_AUDIODEC_ERROR_ALREADY_INITIALIZED ? 0 : r;
}

int decoder_open(int channels, int version)
{
    int r;

    if (!g_lib_ready) {
        r = init_library();
        if (r < 0) {
            sceSysmoduleLoadModule(SCE_SYSMODULE_AUDIOCODEC);
            r = init_library();
        }
        if (r < 0) return r;
        g_lib_ready = 1;
    }

    if (!g_es)  g_es  = (unsigned char *)memalign(SCE_AUDIODEC_ALIGNMENT_SIZE, ES_BYTES);
    if (!g_pcm) g_pcm = (unsigned char *)memalign(SCE_AUDIODEC_ALIGNMENT_SIZE, PCM_BYTES);
    if (!g_es || !g_pcm) return (int)SCE_AUDIODEC_ERROR_OUT_OF_MEMORY;
    memset(g_es, 0, ES_BYTES);
    memset(g_pcm, 0, PCM_BYTES);

    memset(&g_info, 0, sizeof(g_info));
    g_info.mp3.size    = sizeof(g_info.mp3);
    g_info.mp3.ch      = (SceUInt32)channels;
    g_info.mp3.version = (SceUInt32)version;

    memset(&g_ctrl, 0, sizeof(g_ctrl));
    g_ctrl.size       = sizeof(g_ctrl);
    g_ctrl.wordLength = SCE_AUDIODEC_WORD_LENGTH_16BITS;
    g_ctrl.pInfo      = &g_info;
    g_ctrl.pEs        = g_es;
    g_ctrl.maxEsSize  = SCE_AUDIODEC_MP3_MAX_ES_SIZE;
    g_ctrl.pPcm       = g_pcm;
    g_ctrl.maxPcmSize = (SceUInt32)(SCE_AUDIODEC_MP3_MAX_SAMPLES * channels * sizeof(short));

    r = sceAudiodecCreateDecoder(&g_ctrl, SCE_AUDIODEC_TYPE_MP3);
    if (r < 0) return r;
    g_dec_open = 1;
    return 0;
}

int decoder_decode(const unsigned char *frame, int size, short *stereo, int max_samples)
{
    const short *pcm = (const short *)g_pcm;
    int r, i, n, ch;

    if (!g_dec_open) return (int)SCE_AUDIODEC_ERROR_NOT_INITIALIZED;
    if (size <= 0 || size > (int)ES_BYTES) return (int)SCE_AUDIODEC_ERROR_INVALID_SIZE;

    memcpy(g_es, frame, (size_t)size);
    memset(g_es + size, 0, ES_BYTES - (size_t)size);
    g_ctrl.inputEsSize   = (SceUInt32)size;
    g_ctrl.outputPcmSize = 0;

    r = sceAudiodecDecode(&g_ctrl);
    if (r < 0) return r;

    ch = (int)g_info.mp3.ch;
    n  = (int)(g_ctrl.outputPcmSize / (sizeof(short) * (unsigned int)ch));
    if (n > max_samples) n = max_samples;

    if (ch == 2) {
        memcpy(stereo, pcm, (size_t)n * 2 * sizeof(short));
    } else {
        for (i = 0; i < n; i++) {
            stereo[2 * i]     = pcm[i];
            stereo[2 * i + 1] = pcm[i];
        }
    }
    return n;
}

void decoder_reset(void)
{
    if (g_dec_open) sceAudiodecClearContext(&g_ctrl);
}

void decoder_close(void)
{
    if (!g_dec_open) return;
    sceAudiodecDeleteDecoder(&g_ctrl);
    g_dec_open = 0;
}

int audio_out_open(int grain, int rate)
{
    if (g_out_port >= 0 && g_out_grain == grain && g_out_rate == rate) return 0;
    audio_out_close();
    if (grain > OUT_MAX) return (int)SCE_AUDIO_OUT_ERROR_INVALID_SIZE;

    g_out_port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_BGM, grain, rate,
                                     SCE_AUDIO_OUT_MODE_STEREO);
    if (g_out_port < 0) return g_out_port;
    g_out_grain = grain;
    g_out_rate  = rate;
    g_out_next  = 0;
    return 0;
}

int audio_out_write(const short *stereo)
{
    short *b = g_out[g_out_next];
    g_out_next = (g_out_next + 1) % OUT_BUFFERS;
    memcpy(b, stereo, (size_t)g_out_grain * 2 * sizeof(short));
    return sceAudioOutOutput(g_out_port, b);
}

void audio_out_close(void)
{
    if (g_out_port < 0) return;
    sceAudioOutOutput(g_out_port, NULL);
    sceAudioOutReleasePort(g_out_port);
    g_out_port = -1;
    g_out_grain = g_out_rate = 0;
}
