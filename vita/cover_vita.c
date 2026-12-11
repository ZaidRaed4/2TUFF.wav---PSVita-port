#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <jpeglib.h>
#include <png.h>

#include "cover_decode.h"

#define MAX_PIXELS (4096 * 4096)

struct jerr_mgr {
    struct jpeg_error_mgr pub;
    jmp_buf jb;
};

static void jerr_exit(j_common_ptr cinfo)
{
    struct jerr_mgr *e = (struct jerr_mgr *)cinfo->err;
    longjmp(e->jb, 1);
}

static void jerr_quiet(j_common_ptr cinfo)
{
    (void)cinfo;
}

static unsigned char *decode_jpeg(const unsigned char *buf, unsigned long len,
                                  int target, int *w, int *h)
{
    struct jpeg_decompress_struct cinfo;
    struct jerr_mgr jerr;
    unsigned char *volatile rgb = NULL;
    int denom = 1;

    cinfo.err = jpeg_std_error(&jerr.pub);
    jerr.pub.error_exit = jerr_exit;
    jerr.pub.output_message = jerr_quiet;
    if (setjmp(jerr.jb)) {
        jpeg_destroy_decompress(&cinfo);
        free(rgb);
        return NULL;
    }

    jpeg_create_decompress(&cinfo);
    jpeg_mem_src(&cinfo, (unsigned char *)buf, len);
    jpeg_read_header(&cinfo, TRUE);
    cinfo.out_color_space = JCS_RGB;

    while (denom < 8) {
        if ((int)cinfo.image_width / (denom * 2) < target ||
            (int)cinfo.image_height / (denom * 2) < target) break;
        denom *= 2;
    }
    cinfo.scale_num = 1;
    cinfo.scale_denom = (unsigned int)denom;

    jpeg_start_decompress(&cinfo);
    *w = (int)cinfo.output_width;
    *h = (int)cinfo.output_height;
    if (cinfo.output_components == 3 && *w > 0 && *h > 0 &&
        (long long)*w * *h <= MAX_PIXELS)
        rgb = (unsigned char *)malloc((size_t)*w * 3 * (size_t)*h);
    if (!rgb) {
        jpeg_destroy_decompress(&cinfo);
        return NULL;
    }
    while (cinfo.output_scanline < cinfo.output_height) {
        JSAMPROW row = rgb + (size_t)cinfo.output_scanline * (size_t)*w * 3;
        jpeg_read_scanlines(&cinfo, &row, 1);
    }
    jpeg_finish_decompress(&cinfo);
    jpeg_destroy_decompress(&cinfo);
    return rgb;
}

static unsigned char *decode_png(const unsigned char *buf, unsigned long len,
                                 int *w, int *h)
{
    png_image img;
    unsigned char *rgb;

    memset(&img, 0, sizeof(img));
    img.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_memory(&img, buf, len)) return NULL;
    img.format = PNG_FORMAT_RGB;
    if ((long long)img.width * img.height > MAX_PIXELS) { png_image_free(&img); return NULL; }
    rgb = (unsigned char *)malloc(PNG_IMAGE_SIZE(img));
    if (!rgb) { png_image_free(&img); return NULL; }
    if (!png_image_finish_read(&img, NULL, rgb, 0, NULL)) {
        free(rgb);
        png_image_free(&img);
        return NULL;
    }
    *w = (int)img.width;
    *h = (int)img.height;
    return rgb;
}

unsigned char *cover_decode(const unsigned char *buf, unsigned long len,
                            int target, int *w, int *h)
{
    if (!buf || len < 4) return NULL;
    if (buf[0] == 0x89 && buf[1] == 'P' && buf[2] == 'N' && buf[3] == 'G')
        return decode_png(buf, len, w, h);
    if (buf[0] == 0xFF && buf[1] == 0xD8)
        return decode_jpeg(buf, len, target, w, h);
    return NULL;
}
