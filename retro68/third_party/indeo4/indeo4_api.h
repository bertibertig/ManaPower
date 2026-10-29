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
   errors. The planes stay valid until the next call. */
int indeo4_decode(Indeo4 *decoder, const uint8_t *data, int size, const uint8_t *planes[3], int pitches[3],
                  int *width, int *height);
void indeo4_close(Indeo4 *decoder);

#ifdef __cplusplus
}
#endif

#endif
