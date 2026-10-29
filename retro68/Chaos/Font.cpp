// Font.cpp - bitmap fonts: loading (.sft), glyph widths with per-line
// kerning, text layout (wrapping, alignment) and the anti-aliased glyph
// blitter. Reconstructed from Chaos.exe; module name inferred (font code
// 0x0049BF90-0x0049CF90 between Intrface.cpp and Main.cpp, glyph blitter
// and palette levels 0x00567D20/0x00568130 after the sprite code). The
// x87 arithmetic runs in MSVC's 53-bit precision, which double matches.

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "Chaos.h"
#include "DDraw.h"
#include "Font.h"
#include "Sound.h"
#include "mana_platform.h"

Font g_HeadingFont;     // 0x0068D0A8
Font g_BodyFont;        // 0x00633220
Font g_TooltipFont;     // 0x006BBE68
Font g_YellowFont;      // 0x00681DE0
int g_nLanguage;        // 0x006BEB7C

// The static constructors (0x004B31xx).
Font::Font()
{
    memset(this, 0, sizeof(*this));
    m_nTabWidth = 0x14;
    m_nSpacing = 1;
    m_nUnknown234 = 1;
}

static void SwapInts(void *data, unsigned count)
{
    unsigned char *bytes = (unsigned char *)data;
    for (unsigned i = 0; i < count; i++, bytes += 4)
        *(unsigned *)bytes = ManaReadLE32(bytes);
}

SpriteFrame *Font::Glyph(unsigned char c) const
{
    return (SpriteFrame *)(m_pGlyphs + m_pGlyphOffsets[c - 0x21]);
}

// Port: header, kerning table, glyph table and glyph headers/line tables
// to native order (the glyph pixels are bytes).
static void FontToNative(unsigned char *image, unsigned long size)
{
    SwapInts(image, 10);
    int *fields = (int *)image;
    int version = fields[2], glyphs = fields[3], lines = fields[4];
    unsigned char *cursor = image + (version == 2 ? 0x24 : 0x28);
    if (fields[8] != 0)
        cursor += 0x300;
    int kerningGlyphs = version == 3 ? fields[9] : glyphs;
    SwapInts(cursor, (unsigned)(kerningGlyphs * lines * 2));
    cursor += kerningGlyphs * lines * 8;
    int *offsets = (int *)cursor;
    SwapInts(offsets, (unsigned)glyphs);
    unsigned char *base = cursor + glyphs * 4;
    for (int i = 0; i < glyphs; i++) {
        SpriteFrame *frame = (SpriteFrame *)(base + offsets[i]);
        if ((unsigned char *)frame + sizeof(SpriteFrame) > image + size)
            break;
        SwapInts(frame, 5);
        SwapInts(&frame->m_nPalette, 3);
        if (frame->m_nWidth != 0 && frame->m_nHeight != 0)
            SwapInts(frame + 1, (unsigned)frame->m_nHeight * 2);
    }
}

// Chaos.exe 0x0049BF90: frees a list of palette tables.
static void FreeList(void *list)
{
    while (list != NULL) {
        void *next = *(void **)list;
        free(list);
        list = next;
    }
}

// Chaos.exe 0x0049C100 (__thiscall): loads the font; levels != 0 builds
// its palette levels (the boot screen passes 2).
int Font::Load(const char *path, int levels)
{
    FILE *file = ManaFOpen(path, "rb");
    if (file == NULL)
        return 0;
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fseek(file, 0, SEEK_SET);
    if (size == 0) {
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
    FontToNative(m_pImage, (unsigned long)size);
    int *fields = (int *)m_pImage;
    if (fields[1] != size) {
        if (m_pImage != NULL)
            free(m_pImage);
        FreeList(m_pPaletteList);
        m_pImage = NULL;
        m_pKerning = NULL;
        m_pGlyphOffsets = NULL;
        m_pGlyphs = NULL;
        m_pPaletteList = NULL;
        fclose(file);
        return 0;
    }
    int version = fields[2];
    if (fields[8] == 0) {
        // Without a palette the glyph table is placed after the old one
        // (the original adds to the stale pointer).
        if (version != 2) {
            if (version == 3) {
                m_pPalette = NULL;
                m_pKerning = (int *)(m_pImage + 0x28);
                m_pGlyphOffsets = (int *)((unsigned char *)m_pGlyphOffsets + fields[9] * fields[4] * 8);
                m_pGlyphs = (unsigned char *)m_pGlyphOffsets + fields[3] * 4;
            }
            goto done;
        }
        fields[9] = 0;
        m_pPalette = NULL;
        m_pKerning = (int *)(m_pImage + 0x24);
        m_pGlyphOffsets = (int *)((unsigned char *)m_pGlyphOffsets + fields[4] * fields[3] * 8);
    } else if (version == 2) {
        fields[9] = 0;
        m_pPalette = m_pImage + 0x24;
        m_pKerning = (int *)(m_pImage + 0x324);
        m_pGlyphOffsets = (int *)(m_pImage + 0x324 + fields[4] * fields[3] * 8);
    } else {
        if (version != 3)
            goto done;
        m_pPalette = m_pImage + 0x28;
        m_pKerning = (int *)(m_pImage + 0x328);
        m_pGlyphOffsets = (int *)(m_pImage + 0x328 + fields[9] * fields[4] * 8);
    }
    m_pGlyphs = (unsigned char *)m_pGlyphOffsets + fields[3] * 4;
done:
    fclose(file);
    m_nLineHeight = fields[6] + fields[5];
    if (fields[8] != 0 && levels != 0) {
        Palette_BuildLevels(levels, &m_pPaletteList, m_pPalette);
        for (unsigned i = 0; i < (unsigned)fields[3]; i++)
            ((SpriteFrame *)(m_pGlyphs + m_pGlyphOffsets[i]))->m_nPalette = (int)(long)m_pPaletteList;
    }
    return 1;
}

// Chaos.exe 0x0049CF90 (__fastcall)
int Font::Height() const
{
    const int *fields = (const int *)m_pImage;
    return fields[6] + fields[5];
}

// Chaos.exe 0x0049BFB0 (__thiscall): the advance of c: spacing plus the
// largest overlap of the glyph's left edge with the previous glyph's
// right edge over all lines; advance stores the glyph's right edges.
int Font::CharWidth(unsigned char c, int advance)
{
    int lines = ((int *)m_pImage)[4];
    int overlap = 0;
    if (c == ' ' || c == '_') {
        c = 'a';
    } else {
        if (c == '\t')
            return m_nTabWidth;
        if (c == '\n')
            return 0;
        if (c < 0x20)
            return 0;
    }
    if ((unsigned)c >= (unsigned)((int *)m_pImage)[3] + 0x21)
        return 0;
    if (lines != 0) {
        const int *edge = m_pKerning + (c - 0x21) * lines * 2;
        for (int line = 0; line < lines; line++, edge += 2) {
            int value = m_aEdges[line] - edge[0];
            if (overlap < value)
                overlap = value;
            if (advance)
                m_aEdges[line] = edge[1];
        }
    }
    int extra = 0;
    if (strchr("!?:;", c) != NULL && g_nLanguage == 1)
        extra = m_nSpacing + 1;
    if (c == 0x60 || c == 0x91 || c == 0x92 || c == 0x27 || c == 0xB4)
        extra = 2;
    return m_nSpacing + extra + overlap;
}

// The x of a line: left, right or centred in rect.
static int LineX(const int *rect, unsigned width, unsigned char flags, int halfWidth)
{
    if (flags & FONT_CENTRE)
        return (rect[0] - (int)(width >> 1)) + halfWidth;
    if (flags & FONT_RIGHT)
        return rect[2] - (int)width;
    return rect[0];
}

// Chaos.exe 0x0049C300 (__thiscall): lays out text in rect (left, top,
// right, bottom) - wrapping at spaces with FONT_WRAP, at '\n' always - and
// draws it in the colour. Returns the width of the last line; *end gets
// the position after each drawn character.
unsigned Font::DrawText(const char *text, const int *rect, int red, int green, int blue, unsigned char flags,
                        const char **end)
{
    unsigned width = 0;
    int count = 0;
    bool wrapped = false;
    int widths[512];
    m_nLines = 0;
    if (strcmp(text, "") == 0)
        return 0;
    int halfWidth = (rect[2] - rect[0]) / 2;
    int halfHeight = (rect[3] - rect[1]) / 2;
    m_nX = rect[0];
    m_nY = ((int *)m_pImage)[5] + rect[1];
    memset(m_aEdges, 0, sizeof(m_aEdges));
    const char *lineStart = text;
    const unsigned char *p = (const unsigned char *)text;
    for (;;) {
        int w = CharWidth(*p, 1);
        width += (unsigned)w;
        if (flags & FONT_WRAP)
            widths[count] = w;
        const unsigned char *after = p + 1;
        unsigned x = (unsigned)(m_nX + w);
        m_nX = (int)x;
        unsigned char next = *after;
        int total = count + 1;
        int *pending;
        unsigned char c;
        if (next != ' ' && next != '\n' && next != '\t') {
            if (next == 0)
                next = ' ';
            x = (unsigned)(CharWidth(next, 0) + m_nX);
        }
        if (((flags & FONT_WRAP) && (unsigned)rect[2] < x) || *p == '\n') {
            if (*p == '\n') {
                if ((const unsigned char *)text < p - 1)
                    width += (unsigned)CharWidth(p[-1], 1);
                if (wrapped)
                    goto scanWord;
            } else {
                // Back to the last space; a word without one breaks here.
                pending = &widths[count];
                width -= (unsigned)widths[count];
                for (total = count; p--, total != 0; total--) {
                    if (*p == ' ' || *p == '\t' || p == (const unsigned char *)lineStart) {
                        if (wrapped)
                            goto scanWord;
                        goto lineDone;
                    }
                    width -= (unsigned)*--pending;
                }
                wrapped = true;
            scanWord:
                c = *p;
                do {
                    width += (unsigned)CharWidth(c, 1);
                    c = p[1];
                    total++;
                    p++;
                    if (c == ' ')
                        break;
                } while (c != '\t');
            }
        lineDone:
            m_aLines[m_nLines].m_nX = LineX(rect, width, flags, halfWidth);
            m_aLines[m_nLines].m_nCount = total;
            m_aLines[m_nLines].m_pStart = lineStart;
            m_nLines++;
            m_nX = rect[0];
            memset(m_aEdges, 0, sizeof(m_aEdges));
            after = p + 1;
            count = 0;
            width = 0;
            total = 0;
            lineStart = (const char *)after;
        }
        count = total;
        if (*after == 0 || m_nLines > 0xFE) {
            width += (unsigned)CharWidth(after[-1], 1);
            m_aLines[m_nLines].m_nX = LineX(rect, width, flags, halfWidth);
            m_aLines[m_nLines].m_nCount = count;
            m_aLines[m_nLines].m_pStart = lineStart;
            m_nLines++;
            if (flags & FONT_VCENTRE)
                m_nY += halfHeight - (int)((unsigned)(Height() * (int)m_nLines) >> 1);
            for (unsigned line = 0; line < m_nLines; line++) {
                Line &record = m_aLines[line];
                m_nX = record.m_nX;
                memset(m_aEdges, 0, sizeof(m_aEdges));
                for (int i = 0; i < record.m_nCount; i++) {
                    unsigned char c = (unsigned char)*record.m_pStart++;
                    if (end != NULL)
                        *end = record.m_pStart;
                    if ((c > 0x1F && (unsigned)c < (unsigned)((int *)m_pImage)[3] + 0x21) || c == '\n' || c == '\t') {
                        m_nX += CharWidth(c, 1);
                        if (c != ' ' && c != '\t' && c != '\n' && c != '_')
                            Glyph_Blit(Glyph(c), m_nX, m_nY, red, green, blue);
                    }
                }
                m_nY += m_nLineHeight;
            }
            return width;
        }
        p = after;
    }
}

// Chaos.exe 0x00568130 (__fastcall)
int Palette_BuildLevels(int levels, void **table, const unsigned char *rgb)
{
    static double s_dDark, s_dLight;          // 0x005CE538 / 0x005CE540
    static const int s_nOne = 1, s_nOne2 = 1;  // 0x005CE520 / 0x005CE524
    unsigned n = (unsigned)(levels - 1) >> 1;
    unsigned char *block = (unsigned char *)malloc((size_t)(levels * 0x200 - 0x1F0));
    *table = block;
    if (block == NULL)
        return 0;
    int shift;
    switch (levels) {
    case 2: shift = 7; break;
    case 4: shift = 6; break;
    case 8: shift = 5; break;
    case 0x10: shift = 4; break;
    case 0x20: shift = 3; break;
    case 0x40: shift = 2; break;
    case 0x80: shift = 1; break;
    default: shift = 0; break;
    }
    ((int *)block)[1] = shift;
    ((int *)block)[2] = (int)n;
    ((int *)block)[0] = 0;
    s_dDark = pow((double)s_nOne, 2.0);
    s_dLight = pow((double)s_nOne2, 2.0);
    unsigned short *out = (unsigned short *)(block + 0xC);
    // Dark levels: towards the luminance, then darker.
    for (unsigned level = 1; n != 0 && level <= n; level++) {
        int v = (int)((n * 127 - (level - 1) * 127) / n);
        double factor = pow((double)v, 2.0);
        const unsigned char *in = rgb;
        for (int i = 0; i < 256; i++, in += 3) {
            int r = in[0], g = in[1], b = in[2];
            double luminance = g * 0.59 + r * 0.3 + b * 0.11;
            int rr = 0, gg = 0, bb = 0;
            if (r != 0)
                rr = (int)((r + factor / (s_dLight + factor) * (luminance - r)) * (s_dDark / (s_dDark + factor)));
            if (g != 0)
                gg = (int)((g + factor / (s_dLight + factor) * (luminance - g)) * (s_dDark / (s_dDark + factor)));
            if (b != 0)
                bb = (int)((b + factor / (s_dLight + factor) * (luminance - b)) * (s_dDark / (s_dDark + factor)));
            rr = rr <= 0 ? 0 : rr; if (rr >= 0xFF) rr = 0xFF;
            gg = gg <= 0 ? 0 : gg; if (gg >= 0xFF) gg = 0xFF;
            bb = bb <= 0 ? 0 : bb; if (bb >= 0xFF) bb = 0xFF;
            if (level == 1)
                rr = gg = bb = 0;
            unsigned short pixel = g_bRGB555 ? (unsigned short)(((rr & 0xF8) << 5 | (gg & 0xF8)) << 2)
                                             : (unsigned short)(((rr & 0xFFF8) << 5 | (gg & 0xFC)) << 3);
            *out++ = (unsigned short)(pixel | ((bb >> 3) & 0x1F));
        }
    }
    // The palette itself.
    const unsigned char *in = rgb;
    for (int i = 0; i < 256; i++, in += 3) {
        unsigned short pixel = g_bRGB555 ? (unsigned short)(((in[0] & 0xF8) << 5 | (in[1] & 0xF8)) << 2)
                                         : (unsigned short)(((in[0] & 0xFFF8) << 5 | (in[1] & 0xFC)) << 3);
        *out++ = (unsigned short)(pixel | (in[2] >> 3));
    }
    // Bright levels: towards white.
    if (n != (unsigned)(levels - 2)) {
        for (unsigned level = 1; n != 0 && level <= n; level++) {
            in = rgb;
            for (int i = 0; i < 256; i++, in += 3) {
                int rr = (int)(((0xFF - (unsigned)in[0]) * level) / n + in[0]);
                int gg = (int)(((0xFF - (unsigned)in[1]) * level) / n + in[1]);
                int bb = (int)(((0xFF - (unsigned)in[2]) * level) / n + in[2]);
                rr = rr <= 0 ? 0 : rr; if (rr > 0xFE) rr = 0xFF;
                gg = gg <= 0 ? 0 : gg; if (gg > 0xFE) gg = 0xFF;
                bb = bb <= 0 ? 0 : bb; if (bb > 0xFE) bb = 0xFF;
                unsigned short pixel = g_bRGB555 ? (unsigned short)(((rr & 0xF8) << 5 | (gg & 0xF8)) << 2)
                                                 : (unsigned short)(((rr & 0xFFF8) << 5 | (gg & 0xFC)) << 3);
                *out++ = (unsigned short)(pixel | ((bb >> 3) & 0x1F));
            }
        }
    }
    return 1;
}

// Chaos.exe 0x006D3E54: alpha a (0-63) as a / 63 in single precision.
static float s_aAlpha[64];
static float s_fAlphaDone; // 0x006D3F54 (the table's end, compared with 0.0)

// Chaos.exe 0x00567D20 (__fastcall): returns 0 when the glyph is off the
// target, 4/5 for vertical clipping, 3 for a short line; glyphs that
// would be cut at the left or right are not drawn.
unsigned Glyph_Blit(SpriteFrame *glyph, int x, int y, int red, int green, int blue)
{
    int shift = g_bRGB555 ? 10 : 11;
    int r = red / 8;
    int g = green / (g_bRGB555 ? 8 : 4);
    int b = blue / 8;
    unsigned short status = 0;
    if (s_fAlphaDone == 0.0f) {
        for (int i = 0; i < 64; i++)
            s_aAlpha[i] = (float)i * 0.015873017f;
    }
    int height = glyph->m_nHeight;
    if (height == 0 && glyph->m_nWidth == 0)
        return 0;
    x -= glyph->m_nHotX;
    y -= glyph->m_nHotY;
    int width = glyph->m_nWidth;
    if (x + width <= g_nBlitLeft || height + y <= g_nBlitTop || x >= g_nBlitRight || y >= g_nBlitBottom)
        return 0;
    unsigned first = 0, last = (unsigned)height;
    if (y < g_nBlitTop)
        first = (unsigned)(g_nBlitTop - y);
    if (height + y > g_nBlitBottom)
        last = (unsigned)(g_nBlitBottom - y);
    if (first >= (unsigned)height)
        status = 4;
    if (last > (unsigned)height)
        status = 5;
    unsigned short *to = g_pBlitTarget + ((int)first + y) * g_nBlitPitch + x;
    const SpriteRow *row = (const SpriteRow *)(glyph + 1) + first;
    int skip = g_nBlitPitch - width;
    if (x + width > g_nBlitRight || x < g_nBlitLeft || first >= last)
        return status;
    for (unsigned lines = last - first; lines > 0; lines--, row++) {
        const unsigned char *control = (const unsigned char *)glyph + row->m_nControl;
        const unsigned char *alpha = (const unsigned char *)glyph + row->m_nPixels;
        int column = 0;
        while (column < width) {
            unsigned run = *control++;
            column += (int)run;
            to += run;
            if (column >= width)
                break;
            unsigned count = *control++;
            column += (int)count;
            for (; count != 0; count--) {
                unsigned short pixel = *to;
                double a = s_aAlpha[*alpha++];
                double rest = 1.0 - a;
                unsigned short dr = (unsigned short)((pixel & g_nRedMask) >> shift);
                unsigned short dg = (unsigned short)((pixel >> 5) & ((unsigned short)g_nGreenMask >> 5));
                unsigned short db = (unsigned short)(pixel & g_nBlueMask);
                int nr = (int)(dr * rest + r * a);
                int ng = (int)(dg * rest + g * a);
                int nb = (int)(db * rest + b * a);
                *to++ = (unsigned short)((nr << shift) | (ng << 5) | nb);
            }
        }
        if (column != width)
            status = 3;
        to += skip;
    }
    return status;
}
