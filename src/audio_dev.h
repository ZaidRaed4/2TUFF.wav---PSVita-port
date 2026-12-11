#ifndef AUDIO_DEV_H
#define AUDIO_DEV_H

int  decoder_open(int channels, int version);
int  decoder_decode(const unsigned char *frame, int size, short *stereo, int max_samples);
void decoder_reset(void);
void decoder_close(void);

int  audio_out_open(int grain, int rate);
int  audio_out_write(const short *stereo);
void audio_out_close(void);

#endif
