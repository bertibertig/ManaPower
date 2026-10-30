// Sprite.h - sprite sheets (.spr) and their blitters (Sprite.cpp).
// Format: re/formats/spr.md.
#ifndef MANA_CHAOS_SPRITE_H
#define MANA_CHAOS_SPRITE_H

#include <windows.h>

// A frame header in the loaded image (0x28 bytes), followed by one
// SpriteRow per line.
struct SpriteFrame
{
    int m_nNext;          // +0x00 offset of an attached frame (shadow/overlay)
    int m_nWidth;         // +0x04
    int m_nHeight;        // +0x08
    int m_nHotX;          // +0x0C
    int m_nHotY;          // +0x10
    char m_szName[8];     // +0x14
    int m_nPalette;       // +0x1C -1: 16-bit RGB565 pixels; else palette index
                          //       (a pointer once loaded with palettes)
    int m_nSection1;      // +0x20 offsets of two more sections (open)
    int m_nSection2;      // +0x24
};

// Per line: offsets (from the frame header) of the control bytes - pairs
// of transparent run and opaque count - and of the line's pixels.
struct SpriteRow
{
    int m_nControl;
    int m_nPixels;
};

// The sprite object (0x24 bytes).
class Sprite
{
public:
    int Load(const char *path, int palettes);   // 0x00564110
    void ConvertTo555();                        // 0x00564360
    SpriteFrame *Frame(unsigned index) const;
    unsigned FrameCount() const;

    unsigned char *m_pImage;     // +0x00
    unsigned char *m_pPalettes;  // +0x04
    int *m_pFrameOffsets;        // +0x08
    unsigned char *m_pFrames;    // +0x0C
    void *m_apEffects[4];        // +0x10 lists of derived palettes
    void *m_pUnknown20;          // +0x20
};

// The blit target and clip rectangle of the sprite blitters
// (0x00564970, 0x00564990).
void Sprite_SetTarget(unsigned short *pixels, int pitch, int unknown);
void Sprite_SetClip(int top, int left, int right, int bottom);
// Chaos.exe 0x00579156 (asm; 0x00578D88 is its Pentium Pro twin): a
// 16-bit frame at (x, y) minus its hot spot.
int Sprite_Blit16(SpriteFrame *frame, int x, int y);
// 8-bit frames through light level `level` of the table `list` entries
// down the frame's effect list (Sprite.cpp).
unsigned short Sprite_Blit8(SpriteFrame *frame, int x, int y, int level, int list);    // 0x00564A80
unsigned short Sprite_Blit8Asm(SpriteFrame *frame, int x, int y, int level, int list); // 0x00576882
unsigned short Sprite_BlitBlack(SpriteFrame *frame, int x, int y);                      // 0x00577747
unsigned short Sprite_Draw(SpriteFrame *frame, int x, int y, int level, int list);     // 0x00565050
// Chaos.exe 0x005643E0: effect 0 = light levels, 1-9 Reducer effects.
int Sprite_BuildEffects(Sprite *sprite, int effect, int levels);

extern int (*g_pfnBlit16)(SpriteFrame *, int, int);                       // 0x0066CF78
extern unsigned short (*g_pfnBlit8)(SpriteFrame *, int, int, int, int);   // 0x006A1AE4
extern int g_bBlitSkipClipped;     // 0x006BEC10
extern unsigned char g_bDrawParts; // 0x006BB389

extern unsigned short *g_pBlitTarget;   // 0x00634D14
extern int g_nBlitPitch;                // 0x0067FA70 (pixels)
extern int g_nBlitTop, g_nBlitLeft, g_nBlitRight, g_nBlitBottom; // 0x006A8814 ...

#endif
