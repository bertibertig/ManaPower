/* Checks the port's Indeo 4 decoder (third_party/indeo4 through
 * indeo4_api.c and Platform/avi.c) on the host:
 *
 *   P=retro68; gcc -O2 -w -std=gnu99 -I$P/third_party/indeo4/compat \
 *     -I$P/third_party/indeo4 -iquote $P/Platform -o indeo4check \
 *     tools/indeo4check.c $P/Platform/avi.c $P/third_party/indeo4/*.c \
 *     $P/third_party/indeo4/compat/ffcompat.c -lm
 *   indeo4check FMV/Greek.avi > ours.yuv     (compare with ffmpeg -i ... -pix_fmt
 *                                            yuv410p -f rawvideo; 2026-10-30: all
 *                                            261 Greek.avi frames identical)
 *   indeo4check FMV/Intro0.avi 1 > all.yuv; indeo4check FMV/Intro0.avi 3 > skip.yuv
 *                                            (numbered frames; every frame in skip
 *                                            equals the same one in all)
 *
 * Writes every decoded picture as raw YUV 4:1:0 (Y, U, V planes without
 * padding, as `ffmpeg -pix_fmt yuv410p -f rawvideo` writes them) to
 * stdout. With a second argument N, the output of all frames but every
 * Nth is skipped (indeo4_decode skipOutput, as the movie player does for
 * late frames) and only the Nth frames are written, each preceded by its
 * 4-byte frame number; they must equal the same frames of a full run.
 * With a third argument "rows" the luma plane comes from the row output
 * (indeo4_set_row_output) instead; the result must not change. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "avi.h"
#include "indeo4_api.h"

FILE *ManaFOpen(const char *path, const char *mode) { return fopen(path, mode); }

static unsigned char s_luma[640 * 480];

static void Rows(void *user, int y, const uint8_t *row0, const uint8_t *row1, const uint8_t *cb, const uint8_t *cr,
                 int width)
{
    (void)user;
    (void)cb;
    (void)cr;
    memcpy(s_luma + y * width, row0, (size_t)width);
    memcpy(s_luma + (y + 1) * width, row1, (size_t)width);
}
void ManaLog(const char *format, ...) { (void)format; }

int main(int argc, char **argv)
{
    AviFile avi;
    Indeo4 *decoder;
    int every = argc > 2 ? atoi(argv[2]) : 0;
    unsigned char *chunk = NULL;
    unsigned long capacity = 0;
    int frame;

    if (argc < 2 || !AviOpen(&avi, argv[1]) || (decoder = indeo4_open()) == NULL)
        return 1;
    if (argc > 3 && strcmp(argv[3], "rows") == 0)
        indeo4_set_row_output(decoder, Rows, NULL);
    for (frame = 0; frame < avi.videoChunkCount; frame++) {
        const AviChunk *c = &avi.videoChunks[frame];
        const unsigned char *planes[3];
        int pitches[3], width, height, p, y, skip = every > 0 && frame % every != 0;

        if (c->size > capacity && (chunk = realloc(chunk, capacity = c->size)) == NULL)
            return 1;
        if (c->size == 0 || !AviRead(&avi, c, chunk))
            continue;
        if (indeo4_decode(decoder, chunk, (int)c->size, skip, planes, pitches, &width, &height) <= 0 || skip)
            continue;
        if (every > 0)
            fwrite(&frame, 4, 1, stdout);
        for (p = 0; p < 3; p++) {
            int w = p ? (width + 3) >> 2 : width, h = p ? (height + 3) >> 2 : height;
            for (y = 0; y < h; y++)
                fwrite(p == 0 && planes[0] == NULL ? s_luma + y * width : planes[p] + y * pitches[p], 1, (size_t)w,
                       stdout);
        }
    }
    indeo4_close(decoder);
    AviClose(&avi);
    return 0;
}
