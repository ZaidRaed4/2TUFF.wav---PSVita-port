#include <stdio.h>
#include <stdlib.h>

#include "fileio.h"

unsigned char *file_read_all(const char *path, long *len)
{
    FILE *f;
    long n;
    unsigned char *b;

    if (len) *len = 0;
    if (!path || !path[0]) return NULL;
    f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n <= 0) { fclose(f); return NULL; }
    b = (unsigned char *)malloc((size_t)n + 1);
    if (!b) { fclose(f); return NULL; }
    if (fread(b, 1, (size_t)n, f) != (size_t)n) {
        free(b);
        fclose(f);
        return NULL;
    }
    fclose(f);
    b[n] = '\0';
    if (len) *len = n;
    return b;
}

int file_write_all(const char *path, const void *data, long len)
{
    FILE *f = fopen(path, "wb");
    int ok;
    if (!f) return 0;
    ok = fwrite(data, 1, (size_t)len, f) == (size_t)len;
    if (fclose(f) != 0) ok = 0;
    return ok;
}
