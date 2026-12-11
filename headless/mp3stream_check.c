#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mp3stream.h"

static unsigned int sum(const unsigned char *d, int n)
{
    unsigned int h = 2166136261u;
    while (n-- > 0) { h ^= *d++; h *= 16777619u; }
    return h;
}

int main(int argc, char **argv)
{
    int i, failed = 0;
    for (i = 1; i < argc; i++) {
        static Mp3Stream s;
        Mp3Frame f;
        const unsigned char *d;
        unsigned int *h = NULL;
        long n = 0, cap = 0, k;
        int r = mp3s_open(&s, argv[i]);
        if (r < 0) { printf("open=%d  %s\n", r, argv[i]); failed++; continue; }
        while ((r = mp3s_next(&s, &f, &d)) > 0) {
            if (n == cap) { cap = cap ? cap * 2 : 4096; h = realloc(h, (size_t)cap * sizeof(*h)); }
            h[n++] = sum(d, f.size);
        }
        printf("frames=%ld sec=%.2f v=%d ch=%d rate=%d start=%ld end=%ld stop=%ld r=%d  %s\n",
               n, (double)n * s.first.samples / s.first.rate, s.first.version,
               s.first.channels, s.first.rate, s.start, s.end, s.pos, r, argv[i]);
        srand(7);
        for (k = 0; k < 400 && n > 0; k++) {
            long t = rand() % n;
            long g = mp3s_seek_frame(&s, t);
            if (g != t || mp3s_next(&s, &f, &d) <= 0 || sum(d, f.size) != h[t]) {
                printf("  SEEK MISMATCH target=%ld got=%ld\n", t, g);
                failed++;
                break;
            }
        }
        if (mp3s_seek_frame(&s, n + 1000) != n || mp3s_next(&s, &f, &d) != 0) {
            printf("  END SEEK MISMATCH\n");
            failed++;
        }
        mp3s_close(&s);
        free(h);
    }
    printf("%s\n", failed ? "FAILED" : "OK");
    return failed != 0;
}
