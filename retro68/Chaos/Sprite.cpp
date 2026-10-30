// Sprite.cpp - sprite sheets (.spr, re/formats/spr.md) and the 16-bit
// sprite blitter. Reconstructed from Chaos.exe; module name inferred
// (loader 0x00564110-0x005643E0 after speechctrl.cpp; the blitters are
// hand-written assembler at 0x00576882-0x0057959F, ported here following
// their control flow). The loaded image is used in place, as in the
// original; the port converts its little-endian fields and 16-bit pixels
// to native order once after reading. 8-bit frames are drawn through a
// light level of their palette's effect tables. Not reconstructed yet:
// the Reducer effects 1-9 (0x00568770 ...) and the three-part draw of
// Sprite_Draw (0x00565630, 0x005651D0, 0x00565B30).

#include <stdlib.h>
#include <string.h>

#include "Chaos.h"
#include "DDraw.h"
#include "Font.h"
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
// Set by Cpu_Detect (0x0047D270) from the CPU family; the port keeps the
// Pentium choice (the Pentium Pro twins draw the same pixels).
int (*g_pfnBlit16)(SpriteFrame *, int, int) = Sprite_Blit16;                     // 0x0066CF78
unsigned short (*g_pfnBlit8)(SpriteFrame *, int, int, int, int) = Sprite_Blit8Asm; // 0x006A1AE4
int g_bBlitSkipClipped;          // 0x006BEC10 Sprite_Blit8 leaves clipped frames out
unsigned char g_bDrawParts;      // 0x006BB389 Sprite_Draw draws three parts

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
    for (int i = 0; i < 4; i++) {
        void *list = m_apEffects[i];
        if (list == NULL)
            continue;
        do {
            void *next = *(void **)list;
            free(list);
            list = next;
        } while (list != NULL);
        m_apEffects[i] = NULL;
    }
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

// Chaos.exe 0x005643E0 (__thiscall): appends one table per palette to
// the end of that palette's list in m_apEffects. Effect 0 is the light
// levels (Palette_BuildLevels, also used by fonts); 1-9 are the
// "Reducer" effects of cfg\tables.cfg (STONE, METAL, REDTINT, ...),
// which the game adds later to creature sprites.
int Sprite_BuildEffects(Sprite *sprite, int effect, int levels)
{
    if ((unsigned)effect > 9)
        return 1;
    unsigned count = (unsigned)((int *)sprite->m_pImage)[4];
    for (unsigned i = 0; i < count; i++) {
        void **tail = &sprite->m_apEffects[i];
        if (*tail != NULL) {
            void *node = *tail;
            while (*(void **)node != NULL)
                node = *(void **)node;
            tail = (void **)node; // a table starts with its next pointer
        }
        const unsigned char *rgb = sprite->m_pPalettes + i * 0x300;
        int ok = effect == 0 ? Palette_BuildLevels(levels, tail, rgb)
                             : Palette_BuildEffect(effect, levels, tail, rgb);
        if (!ok)
            return 0;
    }
    return 1;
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

// The 256 colors of light level `level` in the frame's table list: the
// list is walked `list` entries on; level >> shift counts from the
// middle (unlit) table, with negative results moved one towards it.
static const unsigned short *LevelColors(const SpriteFrame *frame, int level, int list)
{
    const int *table = (const int *)(long)frame->m_nPalette;
    for (; list != 0; list--)
        table = *(const int *const *)table;
    int shift = table[1];
    int index = level;
    if (shift != 0) {
        index >>= shift;
        if (index < 0)
            index++;
    }
    return (const unsigned short *)((const unsigned char *)table + 0xC + (table[2] + index) * 0x200);
}

// Chaos.exe 0x00564A80 (cdecl): an 8-bit frame through a light level.
// Returns 0 when off the target, 4/5 for vertical clipping, 3 for a
// line cut at the right; with g_bBlitSkipClipped set, frames cut at the
// left or right are not drawn.
unsigned short Sprite_Blit8(SpriteFrame *frame, int x, int y, int level, int list)
{
    unsigned short status = 0;
    unsigned height = (unsigned)frame->m_nHeight;
    if (height == 0 && frame->m_nWidth == 0)
        return 0;
    const unsigned short *colors = LevelColors(frame, level, list);
    x -= frame->m_nHotX;
    unsigned width = (unsigned)frame->m_nWidth;
    y -= frame->m_nHotY;
    if ((int)width + x <= g_nBlitLeft || (int)height + y <= g_nBlitTop || x >= g_nBlitRight || y >= g_nBlitBottom)
        return 0;
    unsigned first = 0, last = height;
    if (y < g_nBlitTop)
        first = (unsigned)(g_nBlitTop - y);
    if ((int)height + y > g_nBlitBottom)
        last = (unsigned)(g_nBlitBottom - y);
    if (first >= height)
        status = 4;
    if (last > height)
        status = 5;
    unsigned short *to = g_pBlitTarget + ((y + (int)first) * g_nBlitPitch + x);
    int skip = g_nBlitPitch - (int)width;
    const SpriteRow *row = (const SpriteRow *)(frame + 1) + first;
    unsigned clipLeft = 0, clipRight = width;
    int clipped = 0;
    if (x < g_nBlitLeft) {
        clipLeft = (unsigned)(g_nBlitLeft - x);
        clipped = 1;
    }
    if ((int)width + x > g_nBlitRight) {
        clipRight = (unsigned)(g_nBlitRight - x);
        clipped = 1;
    }
    if (clipped && g_bBlitSkipClipped)
        return status;
    if (first >= last)
        return status;

    if (!clipped) {
        for (unsigned lines = last - first; lines > 0; lines--, row++) {
            const unsigned char *control = (const unsigned char *)frame + row->m_nControl;
            const unsigned char *pixels = (const unsigned char *)frame + row->m_nPixels;
            unsigned column = 0;
            while (column < width) {
                unsigned transparent = *control++;
                column += transparent;
                to += transparent;
                if (column >= width)
                    break;
                unsigned opaque = *control++;
                column += opaque;
                for (; opaque != 0; opaque--)
                    *to++ = colors[*pixels++];
            }
            to += skip;
        }
        return status;
    }

    for (unsigned lines = last - first; lines > 0; lines--, row++) {
        const unsigned char *control = (const unsigned char *)frame + row->m_nControl;
        const unsigned char *pixels = (const unsigned char *)frame + row->m_nPixels;
        unsigned column = 0;
        while (column < width) {
            unsigned transparent = *control++;
            column += transparent;
            to += transparent;
            if (column >= width)
                break;
            unsigned opaque = *control++;
            unsigned shown;
            if (column < clipLeft) {
                unsigned hidden = clipLeft - column;
                if (opaque < hidden) {
                    pixels += opaque;
                    to += opaque;
                    column += opaque;
                    continue;
                }
                column += opaque;
                to += hidden;
                pixels += hidden;
                opaque -= hidden;
            } else if (column >= clipRight) {
                column += opaque;
                to += opaque;
                pixels += opaque;
                continue;
            } else {
                column += opaque;
            }
            // column is now the end of the run.
            shown = column > clipRight ? opaque - (column - clipRight) : opaque;
            opaque -= shown;
            for (; shown != 0; shown--)
                *to++ = colors[*pixels++];
            to += opaque;
            pixels += opaque;
        }
        if (column != width)
            status = 3;
        to += skip;
    }
    return status;
}

// Chaos.exe 0x00576882 (asm, cdecl; 0x005772EA is its Pentium Pro twin):
// Sprite_Blit16's clipping with the colors of a light level. Always
// returns 0. (The asm keeps the frame width in the upper bytes of the
// run count register; frames 256 or more wide would break it, and no
// paletted frame of the game is.)
unsigned short Sprite_Blit8Asm(SpriteFrame *frame, int x, int y, int level, int list)
{
    if (frame->m_nHeight == 0 || frame->m_nWidth == 0)
        return 0;
    x -= frame->m_nHotX;
    int width = frame->m_nWidth;
    int clipLeft = -1, clipRight = 0;
    if (x < g_nBlitLeft || x + width >= g_nBlitRight) {
        clipLeft = x < g_nBlitLeft ? g_nBlitLeft - x : 0;
        clipRight = x + width >= g_nBlitRight ? width - (x + width - g_nBlitRight) : width;
    }
    int firstRow = 0, rows = frame->m_nHeight;
    y -= frame->m_nHotY;
    int destRow = y;
    if (y - g_nBlitTop < 0) {
        firstRow = g_nBlitTop - y;
        destRow += firstRow;
    }
    if (y + frame->m_nHeight >= g_nBlitBottom)
        rows = g_nBlitBottom - y;
    const unsigned short *colors = LevelColors(frame, level, list);
    unsigned short *to = g_pBlitTarget + (x + destRow * g_nBlitPitch);
    const SpriteRow *row = (const SpriteRow *)(frame + 1) + firstRow;
    int skip = g_nBlitPitch - width;
    int lines = rows - firstRow;
    if (lines <= 0)
        return 0;

    if (clipLeft < 0) {
        for (; lines > 0; lines--, row++) {
            const unsigned char *control = (const unsigned char *)frame + row->m_nControl;
            const unsigned char *pixels = (const unsigned char *)frame + row->m_nPixels;
            int left = width;
            for (;;) {
                unsigned transparent = *control++;
                left -= (int)transparent;
                to += transparent;
                if (left == 0)
                    break;
                unsigned opaque = *control++;
                left -= (int)opaque;
                for (; opaque != 0; opaque--)
                    *to++ = colors[*pixels++];
                if (left == 0)
                    break;
            }
            to += skip;
        }
        return 0;
    }

    for (; lines > 0; lines--, row++) {
        const unsigned char *control = (const unsigned char *)frame + row->m_nControl;
        const unsigned char *pixels = (const unsigned char *)frame + row->m_nPixels;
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
            for (; opaque != 0; opaque--)
                *to++ = colors[*pixels++];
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

// Chaos.exe 0x00577747 (asm, cdecl): the frame's shape in black (light
// level -0x7F). Returns 1, without drawing, when the frame is cut at the
// left or right; Sprite_Draw then uses Sprite_Blit8.
unsigned short Sprite_BlitBlack(SpriteFrame *frame, int x, int y)
{
    if (frame->m_nHeight == 0 || frame->m_nWidth == 0)
        return 0;
    x -= frame->m_nHotX;
    if (x < g_nBlitLeft || x + frame->m_nWidth >= g_nBlitRight)
        return 1;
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
    unsigned short *to = g_pBlitTarget + (x + destRow * g_nBlitPitch);
    const SpriteRow *row = (const SpriteRow *)(frame + 1) + firstRow;
    int skip = g_nBlitPitch - width;
    for (int lines = rows - firstRow; lines > 0; lines--, row++) {
        const unsigned char *control = (const unsigned char *)frame + row->m_nControl;
        int left = width;
        do {
            unsigned transparent = control[0];
            unsigned opaque = control[1];
            control += 2;
            to += transparent;
            left -= (int)transparent;
            if (left == 0)
                break;
            left -= (int)opaque;
            for (; opaque != 0; opaque--)
                *to++ = 0;
        } while (left != 0);
        to += skip;
    }
    return 0;
}

// The 8-bit part of Sprite_Draw: level -0x7F is black.
static unsigned short DrawPaletted(SpriteFrame *frame, int x, int y, int level, int list)
{
    unsigned short status;
    if (level == -0x7F)
        status = Sprite_BlitBlack(frame, x, y) == 1;
    else
        status = g_pfnBlit8(frame, x, y, level, list);
    if (status == 1)
        status = Sprite_Blit8(frame, x, y, level, list);
    return status;
}

// Chaos.exe 0x00565050 (__fastcall): a frame and the one attached to it
// (m_nNext; or three parts with g_bDrawParts) at a light level.
unsigned short Sprite_Draw(SpriteFrame *frame, int x, int y, int level, int list)
{
    unsigned short status;
    if (frame->m_nPalette == -1)
        status = (unsigned short)g_pfnBlit16(frame, x, y);
    else
        status = DrawPaletted(frame, x, y, level, list);
    SpriteFrame *attached = (SpriteFrame *)((unsigned char *)frame + frame->m_nNext);
    if (g_bDrawParts)
        return (unsigned short)(status | Sprite_DrawParts(attached, x, y, level, list));
    unsigned short more;
    if (attached->m_nPalette == -1)
        more = (unsigned short)g_pfnBlit16(attached, x, y);
    else
        more = DrawPaletted(attached, x, y, level, list);
    return (unsigned short)(status | more);
}
