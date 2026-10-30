/* Mana PPC: a small interface to FFmpeg's Indeo Video Interactive 4
 * decoder (indeo4.c, ivi.c, ivi_dsp.c from FFmpeg 4.3, LGPL 2.1+), used by
 * the platform layer's AMStream for the game's FMV (IV41, 640x360). */
#ifndef MANA_INDEO4_API_H
#define MANA_INDEO4_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct Indeo4 Indeo4;

Indeo4 *indeo4_open(void);
/* Decodes one frame of the stream. Returns 1 with the YUV 4:1:0 planes
   (Y, U, V; U and V a quarter of the size in each direction) when a
   picture is ready, 0 when the frame produced none, a negative value on
   errors. The planes stay valid until the next call. With skipOutput the
   frame is decoded (later frames need it) but no picture is produced;
   1 then only says the frame was decoded and planes are not set. */
int indeo4_decode(Indeo4 *decoder, const uint8_t *data, int size, int skipOutput, const uint8_t *planes[3],
                  int pitches[3], int *width, int *height);
/* Hands the luma plane of Haar-coded (scalable) streams to rows instead
   of planes[0]: for each pair of rows y, y + 1 the decoder calls rows with
   them and the chroma rows of y >> 2, while it computes them, so the
   whole plane is never stored (planes[0] is then NULL). NULL turns it
   off. Other streams still fill planes[0]. */
typedef void (*Indeo4RowProc)(void *user, int y, const uint8_t *row0, const uint8_t *row1, const uint8_t *cb,
                              const uint8_t *cr, int width);
void indeo4_set_row_output(Indeo4 *decoder, Indeo4RowProc rows, void *user);
void indeo4_close(Indeo4 *decoder);

#ifdef __cplusplus
}
#endif

#endif
