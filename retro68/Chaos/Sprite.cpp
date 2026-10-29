// Sprite.cpp - sprite sheets (.spr, re/formats/spr.md) and the 16-bit
// sprite blitter. Reconstructed from Chaos.exe; module name inferred
// (loader 0x00564110-0x005643E0 after speechctrl.cpp; the blitters are
// hand-written assembler at 0x00576882-0x0057959F, ported here following
// their control flow). The loaded image is used in place, as in the
// original; the port converts its little-endian fields and 16-bit pixels
// to native order once after reading. Not reconstructed yet: the effect
// palettes of paletted sprites (0x005643E0) and the 8-bit blitters.

#include <stdlib.h>
#include <string.h>

#include "Chaos.h"
#include "DDraw.h"
#include "Sound.h"
#include "Sprite.h"
#include "mana_platform.h"

unsigned short *g_pBlitTarget;   // 0x00634D14
int g_nBlitPitch;                // 0x0067FA70
static int s_nBlitUnknown;       // 0x006BBBF8
int g_nBlitTop;                  // 0x006A8814
int g_nBlitLeft;                 // 0x006BCCB0
int g_nBlitRight;                // 0x00681660
int g_nBlitBottom;               // 0x006331B8

// Chaos.exe 0x00564970 (__fastcall)
void Sprite_SetTarget(unsigned short *pixels, int pitch, int unknown)
{
    g_pBlitTarget = pixels;
    g_nBlitPitch = pitch;
    s_nBlitUnknown = unknown;
}

// Chaos.exe 0x00564990
void Sprite_SetClip(int top, int left, int right, int bottom)
{
    g_nBlitTop = top;
    g_nBlitLeft = left;
    g_nBlitRight = right;
    g_nBlitBottom = bottom;
}

unsigned Sprite::FrameCount() const
{
    return (unsigned)((const int *)m_pImage)[3];
}

SpriteFrame *Sprite::Frame(unsigned index) const
{
    return (SpriteFrame *)(m_pFrames + m_pFrameOffsets[index]);
}

static void SwapInts(void *data, unsigned count)
{
    unsigned char *bytes = (unsigned char *)data;
    for (unsigned i = 0; i < count; i++, bytes += 4)
        *(unsigned *)bytes = ManaReadLE32(bytes);
}

// Port: the image as read is little-endian. Header, frame table, frame
// headers and line tables become native ints; the pixels of 16-bit
// frames native words (they end where the original's RGB555 conversion
// stops: the first non-zero of the two section offsets and m_nNext).
static void ImageToNative(unsigned char *image, unsigned long size)
{
    SwapInts(image, 6);
    unsigned count = ((unsigned *)image)[3], palettes = ((unsigned *)image)[4];
    int *offsets = (int *)(image + 0x18 + palettes * 0x300);
    unsigned char *frames = (unsigned char *)(offsets + count);
    SwapInts(offsets, count);
    for (unsigned i = 0; i < count; i++) {
        SpriteFrame *frame = (SpriteFrame *)(frames + offsets[i]);
        if ((unsigned char *)frame + sizeof(SpriteFrame) > image + size)
            break;
        SwapInts(frame, 5);
        SwapInts(&frame->m_nPalette, 3);
        SpriteRow *rows = (SpriteRow *)(frame + 1);
        if (frame->m_nWidth == 0 || frame->m_nHeight == 0)
            continue;
        SwapInts(rows, (unsigned)frame->m_nHeight * 2);
        if (frame->m_nPalette != -1)
            continue;
        int end = frame->m_nSection1;
        if (end == 0 && (end = frame->m_nSection2) == 0)
            end = frame->m_nNext;
        unsigned short *pixel = (unsigned short *)((unsigned char *)frame + rows[0].m_nPixels);
        for (int n = (end - rows[0].m_nPixels) >> 1; n > 0; n--, pixel++)
            *pixel = ManaReadLE16(pixel);
    }
}

// Chaos.exe 0x00564110 (__thiscall): loads the sheet; sprites with
// palettes need palettes != 0 (their effect palettes are derived).
int Sprite::Load(const char *path, int palettes)
{
    if (m_pImage != NULL) {
        free(m_pImage);
        m_pImage = NULL;
        m_pPalettes = NULL;
        m_pFrameOffsets = NULL;
        m_pFrames = NULL;
    }
    for (int i = 0; i < 4; i++)
        m_apEffects[i] = NULL; // the effect lists are not reconstructed yet
    if (m_pUnknown20 != NULL) {
        free(m_pUnknown20);
        m_pUnknown20 = NULL;
    }
    FILE *file = File_Open(path, "rb");
    if (file == NULL)
        return 0;
    long position = ftell(file);
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fseek(file, position, SEEK_SET);
    if (size == 0) {
        fclose(file);
        return 0;
    }
    unsigned char header[0x18];
    if (fread(header, 1, sizeof(header), file) != sizeof(header)) {
        fclose(file);
        return 0;
    }
    fseek(file, 0, SEEK_SET);
    if (ManaReadLE32(header + 8) != 4) {
        MessageBoxA(NULL, path, "Incorrect Sprite Version", MB_ICONEXCLAMATION | MB_TASKMODAL | MB_TOPMOST);
        fclose(file);
        return 0;
    }
    m_pImage = (unsigned char *)malloc((size_t)size);
    if (m_pImage == NULL) {
        fclose(file);
        return 0;
    }
    if ((long)fread(m_pImage, 1, (size_t)size, file) != size) {
        fclose(file);
        return 0;
    }
    ImageToNative(m_pImage, (unsigned long)size);
    int *fields = (int *)m_pImage;
    if (fields[4] == 0) {
        m_pPalettes = NULL;
        m_pFrameOffsets = (int *)(m_pImage + 0x18);
        m_pFrames = m_pImage + 0x18 + fields[3] * 4;
    } else {
        m_pPalettes = m_pImage + 0x18;
        m_pFrameOffsets = (int *)(m_pImage + 0x18 + fields[4] * 0x300);
        m_pFrames = (unsigned char *)m_pFrameOffsets + fields[3] * 4;
    }
    fclose(file);
    unsigned paletteCount = (unsigned)fields[4];
    if ((paletteCount == 0 || palettes != 0) && paletteCount < 5) {
        if (paletteCount == 0) {
            if (g_bRGB555)
                ConvertTo555();
        } else {
            if (!Sprite_BuildEffects(this, 0, palettes))
                return 0;
            for (unsigned i = 0; i < (unsigned)fields[3]; i++) {
                unsigned index = i > (unsigned)fields[3] ? 0 : i;
                SpriteFrame *frame = Frame(index);
                frame->m_nPalette = (int)(long)m_apEffects[frame->m_nPalette];
            }
        }
        return 1;
    }
    return 0;
}

// Chaos.exe 0x00564360 (__fastcall): RGB565 pixels to RGB555.
void Sprite::ConvertTo555()
{
    int count = ((int *)m_pImage)[3];
    for (unsigned i = 0; (int)i < count; i++) {
        unsigned index = (unsigned)((int *)m_pImage)[3] < i ? 0 : i;
        SpriteFrame *frame = Frame(index);
        if (frame->m_nWidth == 0 || frame->m_nHeight == 0)
            continue;
        int end = frame->m_nSection1;
        if (end == 0 && (end = frame->m_nSection2) == 0)
            end = frame->m_nNext;
        int start = ((SpriteRow *)(frame + 1))[0].m_nPixels;
        unsigned short *pixel = (unsigned short *)((unsigned char *)frame + start);
        for (int n = (end - start) >> 1; n > 0; n--, pixel++)
            *pixel = (unsigned short)((*pixel >> 1 & 0x7FE0) | (*pixel & 0x1F));
    }
}

// Copies one opaque run (the original moves a single pixel first when the
// destination is not 4-byte aligned, then pairs from the end; the result
// is the same as a plain copy).
static inline void CopyRun(unsigned short *to, const unsigned short *from, unsigned count)
{
    memcpy(to, from, count * 2);
}

// Chaos.exe 0x00579156 (asm, cdecl)
int Sprite_Blit16(SpriteFrame *frame, int x, int y)
{
    if (frame->m_nHeight == 0 || frame->m_nWidth == 0)
        return 0;
    x -= frame->m_nHotX;
    int width = frame->m_nWidth;
    int firstRow = 0, rows = frame->m_nHeight;
    y -= frame->m_nHotY;
    int destRow = y;
    if (y - g_nBlitTop < 0) {
        firstRow = g_nBlitTop - y;
        destRow += firstRow;
    }
    if (y + frame->m_nHeight >= g_nBlitBottom)
        rows = g_nBlitBottom - y;
    // fild/fimul/fistp: the row offset in 32 bits.
    unsigned short *to = g_pBlitTarget + (x + destRow * g_nBlitPitch);
    const SpriteRow *row = (const SpriteRow *)(frame + 1) + firstRow;
    int skip = (g_nBlitPitch - width);
    int lines = rows - firstRow;
    if (lines <= 0)
        return 0;

    if (x >= g_nBlitLeft && x + width < g_nBlitRight) {
        // Fully inside horizontally.
        for (; lines > 0; lines--, row++) {
            const unsigned char *control = (const unsigned char *)frame + row->m_nControl;
            const unsigned short *pixels = (const unsigned short *)((const unsigned char *)frame + row->m_nPixels);
            int left = width;
            for (;;) {
                unsigned transparent = *control++;
                left -= (int)transparent;
                to += transparent;
                if (left == 0)
                    break;
                unsigned opaque = *control++;
                left -= (int)opaque;
                CopyRun(to, pixels, opaque);
                to += opaque;
                pixels += opaque;
                if (left == 0)
                    break;
            }
            to += skip;
        }
        return 0;
    }

    // Clipped at the left (clipLeft pixels) and/or right edge.
    int clipLeft = x < g_nBlitLeft ? g_nBlitLeft - x : 0;
    int clipRight = x + width >= g_nBlitRight ? width - (x + width - g_nBlitRight) : width;
    for (; lines > 0; lines--, row++) {
        const unsigned char *control = (const unsigned char *)frame + row->m_nControl;
        const unsigned short *pixels = (const unsigned short *)((const unsigned char *)frame + row->m_nPixels);
        int left = width;
        int column = 0;
        for (;;) {
            unsigned transparent = *control++;
            column += (int)transparent;
            to += transparent;
            left -= (int)transparent;
            if (left == 0)
                break;
            int opaque = *control++;
            left -= opaque;
            int after = 0;
            int hidden = clipLeft - column;
            if (hidden > 0) {
                if (hidden >= opaque) {
                    // The whole run lies left of the clip edge.
                    pixels += opaque;
                    column += opaque;
                    to += opaque;
                    goto next;
                }
                pixels += hidden;
                to += hidden;
                opaque -= hidden;
                column += hidden;
            }
            if (column >= clipRight) {
                pixels += opaque;
                column += opaque;
                to += opaque;
                goto next;
            }
            if (column + opaque - clipRight > 0) {
                after = column + opaque - clipRight;
                opaque -= after;
            }
            column += opaque;
            CopyRun(to, pixels, (unsigned)opaque);
            to += opaque;
            pixels += opaque;
            if (after != 0) {
                pixels += after;
                to += after;
                column += after;
            }
        next:
            if (left == 0)
                break;
        }
        to += skip;
    }
    return 0;
}
