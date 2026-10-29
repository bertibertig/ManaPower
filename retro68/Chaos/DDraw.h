// DDraw.h - the game's DirectDraw wrapper (DDraw.cpp).
#ifndef MANA_CHAOS_DDRAW_H
#define MANA_CHAOS_DDRAW_H

#include <windows.h>
#include <ddraw.h>

// The owner of a surface redraws it after DirectDraw lost it (vtable +0).
class SurfaceOwner
{
public:
    virtual void Redraw(int reason) = 0;
};

// The surface wrapper (0x32 bytes, packed as in Chaos.exe).
#pragma pack(push, 1)
struct DDSurface
{
    void Create(LPDDSURFACEDESC desc, const char *file, int line);
    void Release();
    void *Lock();
    void FillRect(LPRECT rect, DWORD color);
    void Clear(DWORD color);
    void BltTo(DDSurface *dest, int x, int y);
    void BltKeyedTo(DDSurface *dest, int x, int y);
    bool SetColorKeyRGB(BYTE red, BYTE green, BYTE blue);
    bool LoadJpeg(char *path);
    int IsRGB555();

    int m_bVideoMemory;                 // +0x00
    IDirectDrawSurface *m_pSurface;     // +0x04
    IDirectDrawSurface2 *m_pSurface2;   // +0x08
    IDirectDrawPalette *m_pPalette;     // +0x0C
    int m_nWidth;                       // +0x10
    int m_nHeight;                      // +0x14
    int m_nPitch;                       // +0x18 (bytes, from Lock)
    int m_nIndex;                       // +0x1C in g_apSurfaces
    int m_nUnknown20;                   // +0x20
    int m_nUnknown24;                   // +0x24
    SurfaceOwner *m_pOwner;             // +0x28 (-1: Surfaces_RedrawAll)
    WORD m_wColorKey;                   // +0x2C
    DWORD m_nBytes;                     // +0x2E
};
#pragma pack(pop)

extern IDirectDraw *g_pDirectDraw;
extern IDirectDraw2 *g_pDirectDraw2;
extern DDSurface *g_pPrimarySurface;
extern DDSurface g_PrimarySurface;      // 0x00681C88
extern DDSurface g_BackSurface;         // 0x00681688
extern int g_bExclusive;
extern int g_bRGB555;
extern short g_nRedMask, g_nGreenMask, g_nBlueMask; // 0x006BEC24/26/28

void DDraw_InitFullscreen(HWND hWnd, int width, int height, int bpp);
void DDraw_InitWindowed(HWND hWnd);
void DDraw_Release();
int DDraw_HasMultiMonitor();
int g_pfnGetSystemMetrics(int index);
int Main_InitDirectDraw(HWND hWnd);
char Movie_Play(const char *path, IDirectDraw *directDraw, IDirectDrawSurface *primary, int x, int y,
                char noDraw);                   // Movie.cpp

// Not reconstructed yet (Unported.cpp).
extern GUID *g_pDirectDrawGuid;         // 0x006BEB74 (command line: display driver)
void DDraw_ReportError(HRESULT hr);     // 0x0047D630
void Surfaces_RedrawAll();              // 0x00499930

#endif
