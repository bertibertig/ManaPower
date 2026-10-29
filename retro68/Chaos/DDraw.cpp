// DDraw.cpp - the game's DirectDraw wrapper: the DirectDraw objects, the
// surface wrapper (DDSurface) and its blits. Reconstructed from Chaos.exe;
// module name inferred (0x0056F310-0x00571240, in the gap after
// speechctrl.cpp). Reconstructed so far: set-up and release, surface
// creation, lock, fills, the two whole-surface blits and the pixel format;
// the queued blits (0x005706A0-0x00570BC0, 0x005710C0, 0x00571150), the
// image loaders (0x00570E10-0x00570FE0) and 0x00571240 follow when the
// screens that use them are reconstructed.

#include <string.h>

#include "Chaos.h"
#include "DDraw.h"
#include <jpeg.h>
#include "mana_platform.h"

IDirectDraw *g_pDirectDraw;        // 0x006D796C
IDirectDraw2 *g_pDirectDraw2;      // 0x006D7970
IDirectDraw2 *g_pDirectDraw4;      // 0x006D7974 (IDirectDraw4; only released)
IDirectDrawClipper *g_pClipper;    // 0x006D7978
DDSurface *g_pPrimarySurface;      // 0x006D7968
int g_bExclusive;                  // 0x006D4980
int g_bPaletted;                   // 0x006D621C (desktop of 8 bits or less)
DDSurface *g_apSurfaces[0x80];     // 0x006D49F8
int g_nSurfaces;                   // 0x006D61FC
int g_bQueuedBlit;                 // 0x006D7980
int g_bRGB555;                     // 0x006BEC30
short g_nRedMask, g_nGreenMask, g_nBlueMask; // 0x006BEC24/26/28
int g_bColorKeyOnRestore;          // 0x006BB385 (prefs byte)
int g_bAutoUnlock;                 // 0x006BEBC4 ([DEBUG] autounlock)

DDSurface g_PrimarySurface;        // 0x00681C88
DDSurface g_BackSurface;           // 0x00681688

static DDSURFACEDESC s_LockDesc;   // 0x006D4988
static HRESULT s_hrLock;           // 0x006D61F8

// Chaos.exe 0x0056F650: releases every surface, the clipper or the
// exclusive mode, and the DirectDraw objects.
void DDraw_Release()
{
    if (g_pDirectDraw2 == NULL)
        return;
    while (g_apSurfaces[0] != NULL)
        g_apSurfaces[0]->Release();
    if (!g_bExclusive) {
        if (g_pClipper == NULL)
            goto objects;
        g_pClipper->Release();
        g_pClipper = NULL;
        if (!g_bExclusive)
            goto objects;
    }
    g_pDirectDraw2->RestoreDisplayMode();
    g_bExclusive = 0;
objects:
    g_pDirectDraw->Release();
    g_pDirectDraw2->Release();
    g_pDirectDraw4->Release();
    g_pDirectDraw4 = NULL;
    g_pDirectDraw2 = NULL;
    g_pDirectDraw = NULL;
    g_pPrimarySurface = NULL;
}

// The original inlines DDraw_Release followed by DestroyWindow wherever
// DirectDraw fails beyond repair.
static void DDraw_Abort()
{
    DDraw_Release();
    DestroyWindow(g_hMainWnd);
}

// The original inlines this wherever a call returns DDERR_SURFACELOST:
// restore the surface, its colour key, and let its owner redraw it.
static void DDSurface_RestoreLost(DDSurface *surface)
{
    if (surface->m_pSurface2 == NULL || surface->m_pSurface2->Restore() != DD_OK)
        return;
    if (g_bColorKeyOnRestore) {
        DDCOLORKEY key;
        key.dwColorSpaceLowValue = key.dwColorSpaceHighValue = surface->m_wColorKey;
        surface->m_pSurface2->SetColorKey(DDCKEY_SRCBLT, &key);
    }
    if (surface->m_pOwner == (SurfaceOwner *)-1)
        Surfaces_RedrawAll();
    else if (surface->m_pOwner != NULL)
        surface->m_pOwner->Redraw(0);
}

// Chaos.exe 0x0056F310 (__fastcall): exclusive full screen mode.
void DDraw_InitFullscreen(HWND hWnd, int width, int height, int bpp)
{
    HRESULT hr = DirectDrawCreate(g_pDirectDrawGuid, &g_pDirectDraw, NULL);
    if (hr != DD_OK)
        DDraw_ReportError(hr);
    hr = g_pDirectDraw->SetCooperativeLevel(hWnd, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN);
    if (hr != DD_OK)
        DDraw_ReportError(hr);
    hr = g_pDirectDraw->QueryInterface(&IID_IDirectDraw2, (void **)&g_pDirectDraw2);
    if (hr != DD_OK)
        DDraw_ReportError(hr);
    hr = g_pDirectDraw->QueryInterface(&IID_IDirectDraw4, (void **)&g_pDirectDraw4);
    if (hr != DD_OK)
        DDraw_ReportError(hr);
    hr = g_pDirectDraw2->SetDisplayMode(width, height, bpp, 0, 0);
    if (hr != DD_OK)
        DDraw_ReportError(hr);
    g_bExclusive = 1;
    g_bPaletted = bpp < 9;
    atexit(DDraw_Release);
}

// Chaos.exe 0x0056F3F0 (__fastcall): windowed, with a clipper on the
// window.
void DDraw_InitWindowed(HWND hWnd)
{
    HRESULT hr = DirectDrawCreate(g_pDirectDrawGuid, &g_pDirectDraw, NULL);
    if (hr != DD_OK)
        DDraw_ReportError(hr);
    hr = g_pDirectDraw->SetCooperativeLevel(hWnd, DDSCL_NORMAL);
    if (hr != DD_OK)
        DDraw_ReportError(hr);
    hr = g_pDirectDraw->QueryInterface(&IID_IDirectDraw2, (void **)&g_pDirectDraw2);
    if (hr != DD_OK)
        DDraw_ReportError(hr);
    hr = g_pDirectDraw->QueryInterface(&IID_IDirectDraw4, (void **)&g_pDirectDraw4);
    if (hr != DD_OK)
        DDraw_ReportError(hr);
    if (!g_bExclusive) {
        hr = g_pDirectDraw2->CreateClipper(0, &g_pClipper, NULL);
        if (hr != DD_OK)
            DDraw_ReportError(hr);
        if (g_pClipper->SetHWnd(0, hWnd) != DD_OK)
            DDraw_Abort();
    }
    g_bExclusive = 0;
    HDC dc = GetDC(hWnd);
    if (dc == NULL)
        DDraw_Abort();
    g_bPaletted = GetDeviceCaps(dc, BITSPIXEL) < 9;
    ReleaseDC(hWnd, dc);
    atexit(DDraw_Release);
}

// Chaos.exe 0x0056F6F0 (__thiscall): creates the surface described by
// desc (file/line of the caller for the debug build's messages), queries
// IDirectDrawSurface2, registers it, and for the primary surface sets up
// the palette (8-bit desktops) and the clipper.
void DDSurface::Create(LPDDSURFACEDESC desc, const char *file, int line)
{
    (void)file;
    (void)line;
    if (g_nSurfaces > 0x7F)
        return;
    HRESULT hr = g_pDirectDraw2->CreateSurface(desc, (IDirectDrawSurface **)&m_pSurface, NULL);
    if (hr != DD_OK)
        DDraw_ReportError(hr);
    hr = m_pSurface->QueryInterface(&IID_IDirectDrawSurface2, (void **)&m_pSurface2);
    if (hr != DD_OK) {
        DDraw_ReportError(hr);
        DDraw_Abort();
    }
    if (g_bAutoUnlock)
        hr = m_pSurface2->PageLock(0);
    if (hr == DDERR_SURFACELOST) {
        DDSurface_RestoreLost(this);
        DDraw_Abort();
    } else if (hr != DD_OK) {
        DDraw_Abort();
    }
    m_nIndex = g_nSurfaces;
    g_apSurfaces[g_nSurfaces] = this;
    g_nSurfaces++;
    if (desc->dwFlags == DDSD_CAPS && desc->ddsCaps.dwCaps == DDSCAPS_PRIMARYSURFACE) {
        g_pPrimarySurface = this;
        if (g_bPaletted) {
            PALETTEENTRY entries[256];
            for (int i = 0; i < 256; i++) {
                entries[i].peRed = entries[i].peGreen = entries[i].peBlue = (BYTE)i;
                entries[i].peFlags = 0;
            }
            if (g_pDirectDraw2->CreatePalette(DDPCAPS_8BIT, entries, &m_pPalette, NULL) != DD_OK)
                DDraw_Abort();
            m_pSurface2->SetPalette(m_pPalette);
        }
        if (!g_bExclusive) {
            hr = m_pSurface2->SetClipper(g_pClipper);
            if (hr != DD_OK)
                DDraw_ReportError(hr);
        }
    }
    DDSURFACEDESC created;
    memset(&created, 0, sizeof(created));
    created.dwSize = sizeof(created);
    if (m_pSurface->GetSurfaceDesc(&created) != DD_OK)
        DDraw_Abort();
    if (created.dwWidth == 0) {
        // The primary surface without a size: the screen.
        m_nWidth = DDraw_HasMultiMonitor() ? g_pfnGetSystemMetrics(SM_CXSCREEN) : GetSystemMetrics(SM_CXSCREEN);
        m_nHeight = DDraw_HasMultiMonitor() ? g_pfnGetSystemMetrics(SM_CYSCREEN) : GetSystemMetrics(SM_CYSCREEN);
    } else {
        m_nWidth = (int)created.dwWidth;
        m_nHeight = (int)created.dwHeight;
    }
    m_bVideoMemory = (created.ddsCaps.dwCaps & DDSCAPS_VIDEOMEMORY) != 0;
    m_nBytes = 0;
    m_wColorKey = 0;
    m_pOwner = NULL;
    m_nBytes = (DWORD)(m_nHeight * m_nWidth * 2);
}

// Chaos.exe 0x0056FBD0: the multi-monitor functions of USER32 (Windows 98).
FARPROC g_pfnGetSystemMetricsProc;   // 0x006D7948
static FARPROC s_apfnMonitor[6];     // 0x006D794C-0x006D7960
static int s_bMonitorChecked;        // 0x006D7964

int DDraw_HasMultiMonitor()
{
    if (s_bMonitorChecked)
        return s_apfnMonitor[4] != NULL;
    HMODULE user32 = GetModuleHandleA("USER32");
    if (user32 != NULL) {
        static const char *const names[] = {"MonitorFromWindow", "MonitorFromRect", "MonitorFromPoint",
                                            "EnumDisplayMonitors", "GetMonitorInfoA", "EnumDisplayDevicesA"};
        g_pfnGetSystemMetricsProc = GetProcAddress(user32, "GetSystemMetrics");
        bool all = g_pfnGetSystemMetricsProc != NULL;
        for (int i = 0; all && i < 6; i++)
            all = (s_apfnMonitor[i] = GetProcAddress(user32, names[i])) != NULL;
        if (all) {
            s_bMonitorChecked = 1;
            return 1;
        }
    }
    g_pfnGetSystemMetricsProc = NULL;
    memset(s_apfnMonitor, 0, sizeof(s_apfnMonitor));
    s_bMonitorChecked = 1;
    return 0;
}

int g_pfnGetSystemMetrics(int index)
{
    return ((int (WINAPI *)(int))g_pfnGetSystemMetricsProc)(index);
}

// Chaos.exe 0x0056FCD0 (__fastcall): releases the surface (retrying up to
// 1000 times while DirectDraw reports it busy) and removes it from the
// list.
void DDSurface::Release()
{
    if (m_pSurface2 == NULL)
        return;
    if (g_bAutoUnlock)
        m_pSurface2->PageUnlock(0);
    int tries = 0;
    do {
        tries++;
    } while (m_pSurface->Release() != 0 && tries < 1000);
    do {
        tries++;
    } while (m_pSurface2->Release() != 0 && tries < 1000);
    if (m_pPalette != NULL) {
        m_pPalette->Release();
        m_pPalette = NULL;
    }
    if (this == g_pPrimarySurface)
        g_pPrimarySurface = NULL;
    // Close the gap in the list.
    while ((unsigned)m_nIndex < 0x7F) {
        g_apSurfaces[m_nIndex] = g_apSurfaces[m_nIndex + 1];
        if (g_apSurfaces[m_nIndex] == NULL)
            break;
        g_apSurfaces[m_nIndex]->m_nIndex = m_nIndex;
        m_nIndex++;
    }
    g_nSurfaces--;
    g_apSurfaces[m_nIndex] = NULL;
    m_pSurface = NULL;
    m_pSurface2 = NULL;
    m_nPitch = 0;
    m_nHeight = 0;
    m_nWidth = 0;
    m_pOwner = NULL;
}

// Chaos.exe 0x0056FDB0 (__fastcall): locks the whole surface and returns
// its pixels (the pitch goes to m_nPitch); with [DEBUG] autounlock the
// lock is released at once.
void *DDSurface::Lock()
{
    memset(&s_LockDesc, 0, sizeof(s_LockDesc));
    s_LockDesc.dwSize = sizeof(s_LockDesc);
    if (m_pSurface2 == NULL)
        return NULL;
    s_hrLock = m_pSurface2->Lock(NULL, &s_LockDesc, DDLOCK_WAIT, NULL);
    DDraw_ReportError(s_hrLock);
    m_nPitch = s_LockDesc.lPitch;
    if (s_hrLock == DDERR_SURFACELOST) {
        if (m_pSurface2 == NULL)
            s_hrLock = DDERR_GENERIC;
        else {
            s_hrLock = m_pSurface2->Restore();
            if (s_hrLock == DD_OK) {
                if (g_bColorKeyOnRestore) {
                    DDCOLORKEY key;
                    key.dwColorSpaceLowValue = key.dwColorSpaceHighValue = m_wColorKey;
                    m_pSurface2->SetColorKey(DDCKEY_SRCBLT, &key);
                }
                if (m_pOwner == (SurfaceOwner *)-1)
                    Surfaces_RedrawAll();
                else if (m_pOwner != NULL)
                    m_pOwner->Redraw(0);
            }
        }
        m_pSurface2->Lock(NULL, &s_LockDesc, DDLOCK_WAIT, NULL);
    }
    if (s_hrLock != DD_OK)
        DDraw_Abort();
    m_nPitch = s_LockDesc.lPitch;
    void *pixels = s_LockDesc.lpSurface;
    if (g_bAutoUnlock)
        m_pSurface->Unlock(pixels);
    return pixels;
}

// Chaos.exe 0x0056FF70 (__thiscall): fills a rectangle with a colour.
void DDSurface::FillRect(LPRECT rect, DWORD color)
{
    DDBLTFX fx;
    memset(&fx, 0, sizeof(fx));
    fx.dwSize = sizeof(fx);
    fx.dwFillColor = color & 0xFFFF;
    if (m_pSurface2 == NULL)
        return;
    HRESULT hr = m_pSurface2->Blt(rect, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx);
    if (hr != DD_OK)
        DDraw_ReportError(hr);
    if (hr == DDERR_SURFACELOST)
        DDSurface_RestoreLost(this);
}

// Chaos.exe 0x00570040 (__thiscall): fills the whole surface, once more
// after restoring a lost surface.
void DDSurface::Clear(DWORD color)
{
    DDBLTFX fx;
    memset(&fx, 0, sizeof(fx));
    fx.dwSize = sizeof(fx);
    fx.dwFillColor = color & 0xFFFF;
    if (m_pSurface2 == NULL)
        return;
    HRESULT hr = m_pSurface2->Blt(NULL, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx);
    DDraw_ReportError(hr);
    if (hr == DDERR_SURFACELOST) {
        if (m_pSurface2 == NULL)
            hr = (HRESULT)0x80004005L;
        else
            DDSurface_RestoreLost(this);
        DDraw_ReportError(hr);
        hr = m_pSurface2->Blt(NULL, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx);
        DDraw_ReportError(hr);
    }
}

// Window origin of the primary surface in windowed mode (the primary is
// the whole desktop there).
static void ClientOrigin(POINT *origin)
{
    origin->x = 0;
    origin->y = 0;
    HWND hWnd = NULL;
    if (g_pClipper != NULL && g_pClipper->GetHWnd(&hWnd) != DD_OK)
        hWnd = NULL;
    ClientToScreen(hWnd, origin);
}

// Chaos.exe 0x00570140 (__thiscall on the source): copies the whole
// surface to dest at (x, y); retried until DirectDraw accepts it.
void DDSurface::BltTo(DDSurface *dest, int x, int y)
{
    if (m_pSurface2 == NULL || dest->m_pSurface2 == NULL)
        return;
    RECT source = {0, 0, m_nWidth, m_nHeight};
    RECT target = {x, y, x + m_nWidth, y + m_nHeight};
    if (!g_bExclusive && dest == g_pPrimarySurface) {
        POINT origin;
        ClientOrigin(&origin);
        OffsetRect(&target, origin.x, origin.y);
    }
    for (;;) {
        HRESULT hr;
        if (!g_bExclusive)
            hr = dest->m_pSurface2->Blt(&target, m_pSurface2, &source, DDBLT_WAIT, NULL);
        else
            hr = dest->m_pSurface2->BltFast(x, y, m_pSurface2, &source, DDBLTFAST_WAIT);
        if (hr == DD_OK)
            break;
        DDraw_ReportError(hr);
        if (hr == DDERR_SURFACELOST) {
            DDSurface_RestoreLost(this);
            DDSurface_RestoreLost(dest);
        }
    }
}

// Chaos.exe 0x00570340 (__thiscall on the source): as BltTo with the
// source colour key; without DDBLT_WAIT while the queued blits run.
void DDSurface::BltKeyedTo(DDSurface *dest, int x, int y)
{
    if (m_pSurface2 == NULL || dest->m_pSurface2 == NULL)
        return;
    RECT source = {0, 0, m_nWidth, m_nHeight};
    RECT target = {x, y, x + m_nWidth, y + m_nHeight};
    if (!g_bExclusive && dest == g_pPrimarySurface) {
        POINT origin;
        ClientOrigin(&origin);
        OffsetRect(&target, origin.x, origin.y);
    }
    for (;;) {
        HRESULT hr;
        if (!g_bExclusive)
            hr = dest->m_pSurface2->Blt(&target, m_pSurface2, &source,
                                        g_bQueuedBlit ? DDBLT_KEYSRC : DDBLT_KEYSRC | DDBLT_WAIT, NULL);
        else
            hr = dest->m_pSurface2->BltFast(x, y, m_pSurface2, &source,
                                            g_bQueuedBlit ? DDBLTFAST_SRCCOLORKEY
                                                          : DDBLTFAST_SRCCOLORKEY | DDBLTFAST_WAIT);
        if (hr == DD_OK)
            break;
        DDraw_ReportError(hr);
        if (hr == DDERR_SURFACELOST) {
            DDSurface_RestoreLost(this);
            DDSurface_RestoreLost(dest);
        }
    }
}

// Chaos.exe 0x00570F90 (__thiscall): the JPEG into the surface (the
// display format decides 555/565).
bool DDSurface::LoadJpeg(char *path)
{
    void *pixels = Lock();
    bool loaded = false;
    if (pixels != NULL) {
        loaded = jpeg_read(path, pixels, m_nWidth, m_nPitch, m_nHeight, g_bRGB555) != 0;
        m_pSurface->Unlock(pixels);
    }
    return loaded;
}

// Chaos.exe 0x00570D50 (__thiscall): the colour key from 8-bit RGB in the
// display's 16-bit format; true when it is black.
bool DDSurface::SetColorKeyRGB(BYTE red, BYTE green, BYTE blue)
{
    DWORD color;
    if (!g_bRGB555)
        color = (((red & 0xFFF8u) << 5 | (green & 0xFCu)) << 3);
    else
        color = (((red & 0xF8u) << 5 | (green & 0xF8u)) << 2);
    color |= blue >> 3;
    DDCOLORKEY key;
    key.dwColorSpaceLowValue = color;
    key.dwColorSpaceHighValue = color;
    HRESULT hr = m_pSurface2->SetColorKey(DDCKEY_SRCBLT, &key);
    if (hr != DD_OK)
        DDraw_ReportError(hr);
    m_wColorKey = (WORD)color;
    return color == 0;
}

// Chaos.exe 0x00571050 (__fastcall): reads the pixel format; 1 when the
// display is RGB555 (the masks do not cover all 16 bits).
int DDSurface::IsRGB555()
{
    DDPIXELFORMAT format;
    memset(&format, 0, sizeof(format));
    format.dwSize = sizeof(format);
    HRESULT hr = m_pSurface2->GetPixelFormat(&format);
    if (hr != DD_OK)
        DDraw_ReportError(hr);
    g_nBlueMask = (short)format.dwBBitMask;
    g_nRedMask = (short)format.dwRBitMask;
    g_nGreenMask = (short)format.dwGBitMask;
    return (int)(~(format.dwBBitMask | format.dwGBitMask | format.dwRBitMask) >> 15 & 1);
}

// Chaos.exe 0x004D4FD0 (Main.cpp, __fastcall): the display mode, the
// primary surface and the back buffer (with 0x60 pixels to spare at the
// right when g_bWideBackBuffer is set).
int g_bWideBackBuffer;             // 0x006BEC20
int g_nBackExtraWidth;             // 0x006BEC18
int g_nBackExtraHeight;            // 0x006BEC1C
const int g_nDisplayBpp = 16;      // 0x005BE274

int Main_InitDirectDraw(HWND hWnd)
{
    DDSURFACEDESC desc;
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    if (g_bWindowed)
        DDraw_InitWindowed(hWnd);
    else
        DDraw_InitFullscreen(hWnd, g_Prefs.m_bHighRes ? 800 : 640, g_Prefs.m_bHighRes ? 600 : 480,
                             g_nDisplayBpp);
    desc.dwFlags = DDSD_CAPS;
    desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
    g_PrimarySurface.Create(&desc, "c:\\Projects\\Chaos\\Main.cpp", 0x16C);
    if (g_bWideBackBuffer) {
        g_nBackExtraWidth = 0x60;
        g_nBackExtraHeight = 0;
    }
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwWidth = (g_Prefs.m_bHighRes ? 800 : 640) + g_nBackExtraWidth;
    desc.dwHeight = (g_Prefs.m_bHighRes ? 600 : 480) + g_nBackExtraHeight;
    desc.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH;
    desc.ddsCaps.dwCaps = DDSCAPS_SYSTEMMEMORY | DDSCAPS_OFFSCREENPLAIN;
    g_BackSurface.Create(&desc, "c:\\Projects\\Chaos\\Main.cpp", 0x17F);
    g_BackSurface.Clear(0);
    // A third description is filled but never used.
    g_bRGB555 = g_PrimarySurface.IsRGB555();
    return 1;
}
