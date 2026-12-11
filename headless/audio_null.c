#include <math.h>
#include <stdio.h>

#include "audio_dev.h"
#include "plat.h"

static int   g_channels = 2, g_version = 3, g_grain = 0, g_rate = 44100;
static float g_ph[3];

int decoder_open(int channels, int version)
{
    g_channels = channels;
    g_version  = version;
    return 0;
}

int decoder_decode(const unsigned char *frame, int size, short *stereo, int max_samples)
{
    int n = (g_version == 3) ? 1152 : 576, i;
    unsigned int h = 0;
    float amp;
    if (n > max_samples) n = max_samples;
    if (size < 8 || frame[0] != 0xFF) return -1;
    for (i = 4; i < size; i++) h = h * 31u + frame[i];
    amp = 4000.0f + (float)(h % 9000u);
    for (i = 0; i < n; i++) {
        float v;
        g_ph[0] += 0.012f; g_ph[1] += 0.11f; g_ph[2] += 0.71f;
        v = amp * (0.5f * sinf(g_ph[0]) + 0.3f * sinf(g_ph[1]) + 0.2f * sinf(g_ph[2]));
        stereo[2 * i] = stereo[2 * i + 1] = (short)v;
    }
    return n;
}

void decoder_reset(void) {}
void decoder_close(void) {}

int audio_out_open(int grain, int rate)
{
    g_grain = grain;
    g_rate  = rate;
    return 0;
}

int audio_out_write(const short *stereo)
{
    (void)stereo;
    plat_sleep_us((unsigned int)((long long)g_grain * 1000000 / g_rate));
    return 0;
}

void audio_out_close(void) {}
