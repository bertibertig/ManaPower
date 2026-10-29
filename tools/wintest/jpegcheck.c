/* Reference for the port's jpeg_read: calls the game's own jpeg.dll
 * (bool __fastcall jpeg_read(char *path, void *pixels, int width,
 * int pitch, int height, int rgb555)) under Wine and writes the 16-bit
 * pixels (little-endian) to a file.
 *
 *   i686-w64-mingw32-gcc -O2 -o jpegcheck.exe jpegcheck.c
 *   wine jpegcheck.exe <jpeg.dll> <image.jpg> <width> <height> <rgb555> <out.raw>
 */
#include <stdio.h>
#include <stdlib.h>
#include <windows.h>

typedef int(__fastcall *JpegRead)(char *, void *, int, int, int, int);

int main(int argc, char **argv)
{
    HMODULE dll;
    JpegRead jpegRead;
    int width, height, ok;
    unsigned short *pixels;
    FILE *out;

    if (argc != 7)
        return 2;
    dll = LoadLibraryA(argv[1]);
    jpegRead = dll ? (JpegRead)GetProcAddress(dll, "?jpeg_read@@YI_NPADPAXHHHH@Z") : NULL;
    if (!jpegRead) {
        fprintf(stderr, "jpeg.dll or jpeg_read not found\n");
        return 1;
    }
    width = atoi(argv[3]);
    height = atoi(argv[4]);
    pixels = (unsigned short *)calloc((size_t)width * height, 2);
    ok = jpegRead(argv[2], pixels, width, width * 2, height, atoi(argv[5]));
    out = fopen(argv[6], "wb");
    fwrite(pixels, 2, (size_t)width * height, out);
    fclose(out);
    printf("jpeg_read -> %d\n", ok & 0xff);
    return ok & 0xff ? 0 : 1;
}
