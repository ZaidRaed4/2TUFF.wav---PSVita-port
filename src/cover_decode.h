#ifndef COVER_DECODE_H
#define COVER_DECODE_H

unsigned char *cover_decode(const unsigned char *buf, unsigned long len,
                            int target, int *w, int *h);

#endif
