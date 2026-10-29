// Font.h - bitmap fonts (.sft, re/formats/sft.md) and text drawing
// (Font.cpp).
#ifndef MANA_CHAOS_FONT_H
#define MANA_CHAOS_FONT_H

#include "Sprite.h"

#define FONT_RIGHT 0x02
#define FONT_CENTRE 0x04
#define FONT_VCENTRE 0x08
#define FONT_WRAP 0x10

// The font object (0xE3C bytes, layout as in Chaos.exe).
class Font
{
public:
    Font();                                       // static constructors at 0x004B31xx
    int Load(const char *path, int levels);       // 0x0049C100
    int CharWidth(unsigned char c, int advance);  // 0x0049BFB0
    int Height() const;                           // 0x0049CF90
    unsigned DrawText(const char *text, const int *rect, int red, int green, int blue, unsigned char flags,
                      const char **end);          // 0x0049C300
    SpriteFrame *Glyph(unsigned char c) const;

    unsigned char *m_pImage;      // +0x000
    unsigned char *m_pPalette;    // +0x004
    int *m_pKerning;              // +0x008 per glyph and line: left, right
    int *m_pGlyphOffsets;         // +0x00C
    unsigned char *m_pGlyphs;     // +0x010
    void *m_pPaletteList;         // +0x014 (0x00568130)
    int m_aEdges[32];             // +0x018 right edge of the last glyph per line
    int m_aUnknown98[96];         // +0x098
    int m_nX;                     // +0x218
    int m_nY;                     // +0x21C
    int m_nLineHeight;            // +0x220
    int m_nTabWidth;              // +0x224
    int m_nUnknown228;            // +0x228
    int m_nUnknown22C;            // +0x22C
    int m_nSpacing;               // +0x230
    int m_nUnknown234;            // +0x234
    struct Line {
        int m_nX;
        int m_nCount;
        const char *m_pStart;
    } m_aLines[256];              // +0x238
    unsigned m_nLines;            // +0xE38
};

// Chaos.exe 0x00568130 (__fastcall): a lighting table of `levels` 16-bit
// palettes from an RGB palette (dark levels, the palette, bright levels).
int Palette_BuildLevels(int levels, void **table, const unsigned char *rgb);

// Chaos.exe 0x00567D20 (__fastcall): an 8-bit alpha glyph (0-63) blended
// over the target in the colour (8-bit channels).
unsigned Glyph_Blit(SpriteFrame *glyph, int x, int y, int red, int green, int blue);

extern Font g_HeadingFont;      // 0x0068D0A8
extern Font g_BodyFont;         // 0x00633220
extern Font g_TooltipFont;      // 0x006BBE68
extern Font g_YellowFont;       // 0x00681DE0
extern int g_nLanguage;         // 0x006BEB7C (1: French spacing before !?:;)

#endif
