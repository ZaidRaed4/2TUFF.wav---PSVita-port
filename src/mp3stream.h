#ifndef MP3STREAM_H
#define MP3STREAM_H

#define MP3_MAX_FRAME   1441
#define MP3_MAX_SAMPLES 1152

typedef struct {
    int version;
    int channels;
    int rate;
    int samples;
    int size;
} Mp3Frame;

typedef struct {
    int   fd;
    char  path[512];
    long  start, end, pos;
    long  frame_no;

    unsigned char *buf;
    long  buf_off;
    int   buf_len;

    unsigned int *index;
    int   index_n, index_cap;

    Mp3Frame first;
} Mp3Stream;

int  mp3_parse_header(const unsigned char *h, Mp3Frame *out);

int  mp3s_open(Mp3Stream *s, const char *path);
int  mp3s_next(Mp3Stream *s, Mp3Frame *f, const unsigned char **data);
long mp3s_seek_frame(Mp3Stream *s, long frame);
void mp3s_close(Mp3Stream *s);

#define MP3S_ERR_OPEN  (-1)
#define MP3S_ERR_READ  (-2)
#define MP3S_ERR_SYNC  (-3)
#define MP3S_ERR_ALLOC (-4)

#endif
