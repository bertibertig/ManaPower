#ifndef MANA_JPEG_H
#define MANA_JPEG_H

/* Mana PPC: the game's jpeg.dll, which exports one function:
 * ?jpeg_read@@YI_NPADPAXHHHH@Z = bool __fastcall jpeg_read(char *path,
 * void *pixels, int width, int pitch, int height, int rgb555).
 * It decodes the JPEG with the IJG library's defaults and stores up to
 * width x height pixels as 16-bit RGB565 (RGB555 when rgb555 is set),
 * row by row at pitch bytes. Implemented in jpeg.c on libjpeg-turbo's C
 * decoder, bit-identical to the original DLL (tools/wintest/jpegcheck.c). */

#ifdef __cplusplus
extern "C" {
#endif

int jpeg_read(char *path, void *pixels, int width, int pitch, int height, int rgb555);

#ifdef __cplusplus
}
#endif

#endif
