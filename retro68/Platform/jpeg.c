/* Mana PPC: jpeg.dll's jpeg_read (see jpeg.h). The DLL is the IJG
 * example decoder (read_JPEG_file) with a scanline callback that packs
 * RGB into 16 bits by truncation. */

#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>

#include "jpeglib.h"
#include "jpeg.h"
#include "mana_platform.h"

typedef struct {
    struct jpeg_error_mgr pub;
    jmp_buf setjmpBuffer;
} ErrorManager;

static void ErrorExit(j_common_ptr cinfo)
{
    ErrorManager *manager = (ErrorManager *)cinfo->err;
    char message[JMSG_LENGTH_MAX];

    (*cinfo->err->format_message)(cinfo, message);
    ManaLog("jpeg: %s", message);
    longjmp(manager->setjmpBuffer, 1);
}

int jpeg_read(char *path, void *pixels, int width, int pitch, int height, int rgb555)
{
    struct jpeg_decompress_struct cinfo;
    ErrorManager error;
    JSAMPARRAY buffer;
    unsigned char *row = (unsigned char *)pixels;
    int rows = 0, stride;
    FILE *file = ManaFOpen(path, "rb");

    if (file == NULL) {
        ManaLog("jpeg: can't open %s", path);
        return 0;
    }
    cinfo.err = jpeg_std_error(&error.pub);
    error.pub.error_exit = ErrorExit;
    if (setjmp(error.setjmpBuffer)) {
        jpeg_destroy_decompress(&cinfo);
        fclose(file);
        return 0;
    }
    jpeg_create_decompress(&cinfo);
    jpeg_stdio_src(&cinfo, file);
    jpeg_read_header(&cinfo, TRUE);
    jpeg_start_decompress(&cinfo);
    stride = (int)(cinfo.output_width * cinfo.output_components);
    buffer = (*cinfo.mem->alloc_sarray)((j_common_ptr)&cinfo, JPOOL_IMAGE, (JDIMENSION)stride, 1);
    while (cinfo.output_scanline < cinfo.output_height) {
        jpeg_read_scanlines(&cinfo, buffer, 1);
        if (rows < height) {
            const unsigned char *from = buffer[0];
            unsigned short *to = (unsigned short *)row;
            int x, count = width < stride / 3 ? width : stride / 3;

            for (x = 0; x < count; ++x, from += 3) {
                if (rgb555)
                    to[x] = (unsigned short)(((from[0] & 0xF8) << 7) | ((from[1] & 0xF8) << 2) | (from[2] >> 3));
                else
                    to[x] = (unsigned short)(((from[0] & 0xF8) << 8) | ((from[1] & 0xFC) << 3) | (from[2] >> 3));
            }
            row += pitch;
            ++rows;
        }
    }
    jpeg_finish_decompress(&cinfo);
    jpeg_destroy_decompress(&cinfo);
    fclose(file);
    return 1;
}
