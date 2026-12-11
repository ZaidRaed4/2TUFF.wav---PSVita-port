#include <stdlib.h>

#include "cover_decode.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#include "stb_image.h"

unsigned char *cover_decode(const unsigned char *buf, unsigned long len,
                            int target, int *w, int *h)
{
    int comp;
    (void)target;
    return stbi_load_from_memory(buf, (int)len, w, h, &comp, 3);
}
