/* Mana PPC: the shell on SDL2 (sdl2macos9), the only file that uses SDL.
 * It opens the window, turns SDL events into the window messages Windows
 * would have queued for the game's window (WM_KEYDOWN/UP with the Windows
 * virtual-key codes and lParam layout, mouse messages in game
 * coordinates), presents the DirectDraw primary surface, and calls the
 * reconstructed WinMain. Taken over from JA2 PPC's sgp_sdl.c.
 *
 * Display (docs/plan.md "Display modes"): the game keeps its 640x480 or
 * 800x600 picture; the present step scales it to the screen.
 * options.cfg display_scale=fill (default: full screen, scaled with the
 * aspect kept, nearest neighbour), center (full screen, 1:1 with a black
 * border) or window (a window of the game's size). */

#include <SDL.h>
#include <stdarg.h>
/* Toolbox headers before win32.h (ShowWindow etc. clash). */
#ifdef macintosh
#include <Menus.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "win32.h"
#include "ddraw.h"
#include "mana_platform.h"

static SDL_Window *gSdlWindow;

/* The game's screen and where it lands in the window. */
static int gGameWidth = 640, gGameHeight = 480;
static int gOutX, gOutY, gOutWidth, gOutHeight;
enum { SCALE_FILL, SCALE_CENTER, SCALE_WINDOW };
static int gScaleMode = SCALE_FILL;
/* Nearest-neighbour maps: window column/row -> game column/row. */
static unsigned short *gColumnMap, *gRowMap;

/* ------------------------------------------------------------------ */
/* Log                                                                 */

static void WriteLog(const char *format, va_list arguments)
{
    char line[512];
    FILE *file;

    vsnprintf(line, sizeof(line), format, arguments);
    /* Opened per line so the log survives a crash. */
    file = fopen("ManaPPC-Debug.log", "a");
    if (file != NULL) {
        fprintf(file, "%7lu ", (unsigned long)SDL_GetTicks());
        fputs(line, file);
        fputc('\n', file);
        fclose(file);
    }
}

void ManaLog(const char *format, ...)
{
#if defined(MANA_DEBUG_BUILD)
    va_list arguments;

    va_start(arguments, format);
    WriteLog(format, arguments);
    va_end(arguments);
#else
    (void)format;
#endif
}

void ManaLogAlways(const char *format, ...)
{
    va_list arguments;

    va_start(arguments, format);
    WriteLog(format, arguments);
    va_end(arguments);
}

/* ------------------------------------------------------------------ */
/* Mouse                                                               */

static LONG gMouseX, gMouseY;
static int gRightFromControlClick;

/* Window coordinates -> game coordinates, clamped to the game screen. */
static void Clamp(LONG *x, LONG *y)
{
    if (gOutWidth > 0 && gOutHeight > 0) {
        *x = (*x - gOutX) * gGameWidth / gOutWidth;
        *y = (*y - gOutY) * gGameHeight / gOutHeight;
    }
    if (*x < 0)
        *x = 0;
    if (*y < 0)
        *y = 0;
    if (*x >= gGameWidth)
        *x = gGameWidth - 1;
    if (*y >= gGameHeight)
        *y = gGameHeight - 1;
}

static void CursorPos(LONG *x, LONG *y)
{
    *x = gMouseX;
    *y = gMouseY;
}

static LPARAM MouseLParam(void)
{
    return (LPARAM)((gMouseY << 16) | (gMouseX & 0xffff));
}

static WPARAM MouseKeys(void)
{
    return (WPARAM)(((GetKeyState(VK_LBUTTON) & 0x8000) ? 0x0001 : 0) |
                    ((GetKeyState(VK_RBUTTON) & 0x8000) ? 0x0002 : 0) |
                    ((GetKeyState(VK_SHIFT) & 0x8000) ? 0x0004 : 0) |
                    ((GetKeyState(VK_CONTROL) & 0x8000) ? 0x0008 : 0));
}

static void MouseButton(const SDL_MouseButtonEvent *button, int down)
{
    int right = button->button == SDL_BUTTON_RIGHT;

    gMouseX = button->x;
    gMouseY = button->y;
    Clamp(&gMouseX, &gMouseY);
    /* One-button Mac mice and the PowerBook trackpad: Control-click is the
       right button, as for contextual menus in Mac OS. */
    if (button->button == SDL_BUTTON_LEFT) {
        if (down && (SDL_GetModState() & KMOD_CTRL)) {
            gRightFromControlClick = 1;
            right = 1;
        } else if (!down && gRightFromControlClick) {
            gRightFromControlClick = 0;
            right = 1;
        }
    } else if (!right) {
        return;
    }
    if (right)
        ManaPostInput(down ? WM_RBUTTONDOWN : WM_RBUTTONUP, MouseKeys(), MouseLParam());
    else
        ManaPostInput(down ? WM_LBUTTONDOWN : WM_LBUTTONUP, MouseKeys(), MouseLParam());
}

/* ------------------------------------------------------------------ */
typedef struct {
    SDL_Keycode key;
    unsigned char virtualKey;
    unsigned char scanCode; /* PC set 1, as Windows reports it */
    unsigned char extended;
} ManaKeyMap;

/* Windows virtual-key codes and scan codes of a German keyboard (the
   letters and digits are mapped below by character). The scan codes matter
   for the numeric keypad: the game may tell keypad keys from the separate
   navigation keys by them, as JA2's input code did. */
static const ManaKeyMap gKeyMap[] = {
    {SDLK_BACKSPACE, 8, 14, 0},
    {SDLK_TAB, 9, 15, 0},
    {SDLK_RETURN, 13, 28, 0},
    {SDLK_KP_ENTER, 13, 28, 1},
    {SDLK_LSHIFT, 16, 42, 0},
    {SDLK_RSHIFT, 16, 54, 0},
    {SDLK_LCTRL, 17, 29, 0},
    {SDLK_RCTRL, 17, 29, 1},
    {SDLK_LALT, 18, 56, 0},
    {SDLK_RALT, 18, 56, 1},
    {SDLK_PAUSE, 19, 69, 0},
    {SDLK_CAPSLOCK, 20, 58, 0},
    {SDLK_ESCAPE, 27, 1, 0},
    {SDLK_SPACE, 32, 57, 0},
    {SDLK_PAGEUP, 33, 73, 1},
    {SDLK_PAGEDOWN, 34, 81, 1},
    {SDLK_END, 35, 79, 1},
    {SDLK_HOME, 36, 71, 1},
    {SDLK_LEFT, 37, 75, 1},
    {SDLK_UP, 38, 72, 1},
    {SDLK_RIGHT, 39, 77, 1},
    {SDLK_DOWN, 40, 80, 1},
    {SDLK_PRINTSCREEN, 44, 55, 1},
    {SDLK_INSERT, 45, 82, 1},
    {SDLK_DELETE, 46, 83, 1},
    {SDLK_KP_0, 96, 82, 0},
    {SDLK_KP_1, 97, 79, 0},
    {SDLK_KP_2, 98, 80, 0},
    {SDLK_KP_3, 99, 81, 0},
    {SDLK_KP_4, 100, 75, 0},
    {SDLK_KP_5, 101, 76, 0},
    {SDLK_KP_6, 102, 77, 0},
    {SDLK_KP_7, 103, 71, 0},
    {SDLK_KP_8, 104, 72, 0},
    {SDLK_KP_9, 105, 73, 0},
    {SDLK_KP_MULTIPLY, 106, 55, 0},
    {SDLK_KP_PLUS, 107, 78, 0},
    {SDLK_KP_MINUS, 109, 74, 0},
    {SDLK_KP_PERIOD, 110, 83, 0},
    {SDLK_KP_DIVIDE, 111, 53, 1},
    {SDLK_F1, 112, 59, 0},
    {SDLK_F2, 113, 60, 0},
    {SDLK_F3, 114, 61, 0},
    {SDLK_F4, 115, 62, 0},
    {SDLK_F5, 116, 63, 0},
    {SDLK_F6, 117, 64, 0},
    {SDLK_F7, 118, 65, 0},
    {SDLK_F8, 119, 66, 0},
    {SDLK_F9, 120, 67, 0},
    {SDLK_F10, 121, 68, 0},
    {SDLK_F11, 122, 87, 0},
    {SDLK_F12, 123, 88, 0},
    {SDLK_NUMLOCKCLEAR, 144, 69, 0},
    {SDLK_SCROLLLOCK, 145, 70, 0},
    /* German layout: VK_OEM_* by key position. */
    {0xFC /* ü */, 186, 26, 0},
    {SDLK_PLUS, 187, 27, 0},
    {SDLK_COMMA, 188, 51, 0},
    {SDLK_MINUS, 189, 53, 0},
    {SDLK_PERIOD, 190, 52, 0},
    {SDLK_HASH, 191, 43, 0},
    {0xF6 /* ö */, 192, 39, 0},
    {0xDF /* ß */, 219, 12, 0},
    {SDLK_CARET, 220, 41, 0},
    {0xB4 /* ´ */, 221, 13, 0},
    {0xE4 /* ä */, 222, 40, 0},
    {SDLK_LESS, 226, 86, 0},
};

static const unsigned char gLetterScanCodes[26] = {
    30, 48, 46, 32, 18, 33, 34, 35, 23, 36, 37, 38, 50,
    49, 24, 25, 16, 19, 31, 20, 22, 47, 17, 45, 44, 21,
};
static const unsigned char gDigitScanCodes[10] = {11, 2, 3, 4, 5, 6, 7, 8, 9, 10};

static int VirtualKey(SDL_Keycode key, DWORD *virtualKey, DWORD *scanCode, DWORD *extended)
{
    size_t index;
    *extended = 0;
    if (key >= SDLK_a && key <= SDLK_z) {
        *virtualKey = (DWORD)('A' + (key - SDLK_a));
        *scanCode = gLetterScanCodes[key - SDLK_a];
        return 1;
    }
    if (key >= SDLK_0 && key <= SDLK_9) {
        *virtualKey = (DWORD)key;
        *scanCode = gDigitScanCodes[key - SDLK_0];
        return 1;
    }
    for (index = 0; index < sizeof(gKeyMap) / sizeof(gKeyMap[0]); ++index) {
        if (gKeyMap[index].key == key) {
            *virtualKey = gKeyMap[index].virtualKey;
            *scanCode = gKeyMap[index].scanCode;
            *extended = gKeyMap[index].extended;
            return 1;
        }
    }
    return 0;
}

static void Key(const SDL_KeyboardEvent *event, int down)
{
    DWORD virtualKey, scanCode, extended, keyData;
    UINT message;

    if (down && event->keysym.sym == SDLK_q && (event->keysym.mod & KMOD_GUI)) {
        ManaLog("shell: Command-Q, closing the window");
        if (ManaMainWindow())
            PostMessageA(ManaMainWindow(), WM_CLOSE, 0, 0);
        return;
    }
    if (!VirtualKey(event->keysym.sym, &virtualKey, &scanCode, &extended)) {
        ManaLog("shell: no Windows key for SDL key %d", (int)event->keysym.sym);
        return;
    }
    /* WM_KEYDOWN/WM_KEYUP lParam layout; Alt makes them WM_SYSKEY*. */
    keyData = 1 | (scanCode << 16) | (extended << 24);
    if (!down)
        keyData |= 0xC0000000UL;
    else if (event->repeat)
        keyData |= 0x40000000UL;
    if (virtualKey == VK_MENU || (event->keysym.mod & KMOD_ALT))
        message = down ? WM_SYSKEYDOWN : WM_SYSKEYUP;
    else
        message = down ? WM_KEYDOWN : WM_KEYUP;
    ManaPostInput(message, (WPARAM)virtualKey, (LPARAM)keyData);
}

/* ------------------------------------------------------------------ */
/* Events                                                              */

static void HandleEvent(const SDL_Event *event)
{
    switch (event->type) {
    case SDL_QUIT:
        ManaLog("shell: quit requested");
        if (ManaMainWindow())
            PostMessageA(ManaMainWindow(), WM_CLOSE, 0, 0);
        else
            PostQuitMessage(0);
        break;
    case SDL_KEYDOWN:
        Key(&event->key, 1);
        break;
    case SDL_KEYUP:
        Key(&event->key, 0);
        break;
    case SDL_MOUSEMOTION:
        gMouseX = event->motion.x;
        gMouseY = event->motion.y;
        Clamp(&gMouseX, &gMouseY);
        ManaPostInput(WM_MOUSEMOVE, MouseKeys(), MouseLParam());
        break;
    case SDL_MOUSEBUTTONDOWN:
        MouseButton(&event->button, 1);
        break;
    case SDL_MOUSEBUTTONUP:
        MouseButton(&event->button, 0);
        break;
    case SDL_WINDOWEVENT:
        if (ManaMainWindow() && (event->window.event == SDL_WINDOWEVENT_FOCUS_GAINED ||
                                 event->window.event == SDL_WINDOWEVENT_FOCUS_LOST))
            SendMessageA(ManaMainWindow(), WM_ACTIVATEAPP,
                         event->window.event == SDL_WINDOWEVENT_FOCUS_GAINED, 0);
        break;
    default:
        break;
    }
}

static void PumpEvents(BOOL wait)
{
    SDL_Event event;

    if (wait && SDL_WaitEventTimeout(&event, 10))
        HandleEvent(&event);
    while (SDL_PollEvent(&event))
        HandleEvent(&event);
}

/* ------------------------------------------------------------------ */
/* Options                                                             */

static void LoadOptions(void)
{
    char line[128];
    FILE *file = fopen("options.cfg", "r");

    if (file == NULL)
        return;
    while (fgets(line, sizeof(line), file)) {
        char *value = strchr(line, '=');
        char *end;

        if (line[0] == ';' || value == NULL)
            continue;
        *value++ = 0;
        for (end = value + strlen(value); end > value && (end[-1] == '\n' || end[-1] == '\r' || end[-1] == ' ');)
            *--end = 0;
        if (strcmp(line, "display_scale") == 0) {
            if (strcmp(value, "center") == 0)
                gScaleMode = SCALE_CENTER;
            else if (strcmp(value, "window") == 0)
                gScaleMode = SCALE_WINDOW;
            else
                gScaleMode = SCALE_FILL;
        }
    }
    fclose(file);
}

/* ------------------------------------------------------------------ */
/* Presentation                                                        */

/* Fits the game screen into the window and rebuilds the scaling maps. */
static void Layout(void)
{
    SDL_Surface *window = SDL_GetWindowSurface(gSdlWindow);
    int x;

    if (window == NULL)
        return;
    if (gScaleMode == SCALE_FILL) {
        /* All modes are 4:3; keep the aspect on other screens. */
        if (window->w * gGameHeight <= window->h * gGameWidth) {
            gOutWidth = window->w;
            gOutHeight = window->w * gGameHeight / gGameWidth;
        } else {
            gOutHeight = window->h;
            gOutWidth = window->h * gGameWidth / gGameHeight;
        }
    } else {
        gOutWidth = gGameWidth < window->w ? gGameWidth : window->w;
        gOutHeight = gGameHeight < window->h ? gGameHeight : window->h;
    }
    gOutX = (window->w - gOutWidth) / 2;
    gOutY = (window->h - gOutHeight) / 2;
    free(gColumnMap);
    free(gRowMap);
    gColumnMap = (unsigned short *)malloc(sizeof(unsigned short) * (size_t)gOutWidth);
    gRowMap = (unsigned short *)malloc(sizeof(unsigned short) * (size_t)gOutHeight);
    for (x = 0; x < gOutWidth; ++x)
        gColumnMap[x] = (unsigned short)(x * gGameWidth / gOutWidth);
    for (x = 0; x < gOutHeight; ++x)
        gRowMap[x] = (unsigned short)(x * gGameHeight / gOutHeight);
    SDL_FillRect(window, NULL, 0);
    SDL_UpdateWindowSurface(gSdlWindow);
    ManaLog("shell: game %dx%d shown at %d,%d size %dx%d in a %dx%d window (%s)", gGameWidth, gGameHeight,
            gOutX, gOutY, gOutWidth, gOutHeight, window->w, window->h,
            SDL_GetPixelFormatName(window->format->format));
}

static void SetMode(unsigned int width, unsigned int height)
{
    gGameWidth = (int)width;
    gGameHeight = (int)height;
    if (gScaleMode == SCALE_WINDOW)
        SDL_SetWindowSize(gSdlWindow, gGameWidth, gGameHeight);
    Layout();
}

/* Copies game rectangle area (RGB565) scaled into the window surface. */
static void ScaleArea(const unsigned short *pixels, unsigned int pitch, SDL_Surface *window, const SDL_Rect *out)
{
    int x, y;
    unsigned char *base = (unsigned char *)window->pixels;
    Uint32 format = window->format->format;

    for (y = out->y; y < out->y + out->h; ++y) {
        const unsigned short *from = (const unsigned short *)((const unsigned char *)pixels +
                                                              gRowMap[y - gOutY] * pitch);
        const unsigned short *columns = gColumnMap - gOutX;
        unsigned char *row = base + y * window->pitch;

        if (format == SDL_PIXELFORMAT_RGB565) {
            unsigned short *to = (unsigned short *)row;
            for (x = out->x; x < out->x + out->w; ++x)
                to[x] = from[columns[x]];
        } else if (format == SDL_PIXELFORMAT_RGB555) {
            unsigned short *to = (unsigned short *)row;
            for (x = out->x; x < out->x + out->w; ++x) {
                unsigned short p = from[columns[x]];
                to[x] = (unsigned short)(((p >> 1) & 0x7FE0) | (p & 0x1F));
            }
        } else if (window->format->BytesPerPixel == 4) {
            Uint32 *to = (Uint32 *)row;
            for (x = out->x; x < out->x + out->w; ++x) {
                unsigned short p = from[columns[x]];
                unsigned r = (p >> 11) & 0x1F, g = (p >> 5) & 0x3F, b = p & 0x1F;
                to[x] = SDL_MapRGB(window->format, (Uint8)((r << 3) | (r >> 2)), (Uint8)((g << 2) | (g >> 4)),
                                   (Uint8)((b << 3) | (b >> 2)));
            }
        }
    }
}

/* Game rectangle -> covering window rectangle. */
static void OutRect(const RECT *rect, SDL_Rect *out)
{
    int left = gOutX + (int)rect->left * gOutWidth / gGameWidth;
    int top = gOutY + (int)rect->top * gOutHeight / gGameHeight;
    int right = gOutX + ((int)rect->right * gOutWidth + gGameWidth - 1) / gGameWidth;
    int bottom = gOutY + ((int)rect->bottom * gOutHeight + gGameHeight - 1) / gGameHeight;

    if (right > gOutX + gOutWidth)
        right = gOutX + gOutWidth;
    if (bottom > gOutY + gOutHeight)
        bottom = gOutY + gOutHeight;
    out->x = left;
    out->y = top;
    out->w = right - left;
    out->h = bottom - top;
}

static void Present(const unsigned short *pixels, unsigned int pitch, unsigned int width, unsigned int height,
                    const RECT *rects, unsigned int count)
{
    SDL_Surface *window = SDL_GetWindowSurface(gSdlWindow);
    SDL_Rect areas[64];
    unsigned int index;
    int used = 0;

    if (window == NULL || gColumnMap == NULL)
        return;
    if ((int)width != gGameWidth || (int)height != gGameHeight)
        SetMode(width, height);
    if (SDL_MUSTLOCK(window))
        SDL_LockSurface(window);
    if (rects == NULL || count > sizeof(areas) / sizeof(areas[0])) {
        RECT all = {0, 0, (LONG)width, (LONG)height};
        OutRect(&all, &areas[0]);
        ScaleArea(pixels, pitch, window, &areas[0]);
        used = 1;
    } else {
        for (index = 0; index < count; ++index) {
            OutRect(&rects[index], &areas[used]);
            if (areas[used].w > 0 && areas[used].h > 0) {
                ScaleArea(pixels, pitch, window, &areas[used]);
                ++used;
            }
        }
    }
    if (SDL_MUSTLOCK(window))
        SDL_UnlockSurface(window);
    if (used > 0 && SDL_UpdateWindowSurfaceRects(gSdlWindow, areas, used) != 0)
        ManaLog("shell: SDL_UpdateWindowSurfaceRects failed: %s", SDL_GetError());
}

/* ------------------------------------------------------------------ */

int ManaPlatformInitialize(void)
{
    SDL_Surface *surface;

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0)
        return 0;
    ManaLog("Mana PPC startup (language %s)",
#if defined(MANA_LANGUAGE_GERMAN)
            "german"
#else
            "english"
#endif
    );
    LoadOptions();
    gSdlWindow = SDL_CreateWindow("Mana", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, gGameWidth,
                                  gGameHeight, SDL_WINDOW_SHOWN);
    if (gSdlWindow == NULL) {
        ManaLogAlways("shell: SDL_CreateWindow failed: %s", SDL_GetError());
        SDL_Quit();
        return 0;
    }
    if (gScaleMode != SCALE_WINDOW) {
        if (SDL_SetWindowFullscreen(gSdlWindow, SDL_WINDOW_FULLSCREEN_DESKTOP) != 0)
            ManaLog("shell: full screen failed: %s", SDL_GetError());
#ifdef macintosh
        /* The full screen window lies under the menu bar otherwise. */
        HideMenuBar();
#endif
    }
    surface = SDL_GetWindowSurface(gSdlWindow);
    if (surface != NULL)
        ManaLog("shell: window surface format %s", SDL_GetPixelFormatName(surface->format->format));
    Layout();
    /* The game draws its own mouse cursor. */
    SDL_ShowCursor(SDL_DISABLE);
    gpManaGetCursorPos = CursorPos;
    gpManaPumpEvents = PumpEvents;
    gpManaDDPresent = Present;
    gpManaDDSetMode = SetMode;
    return 1;
}

void ManaPlatformShutdown(void)
{
#ifdef macintosh
    ShowMenuBar();
#endif
    if (gSdlWindow)
        SDL_DestroyWindow(gSdlWindow);
    gSdlWindow = NULL;
    SDL_Quit();
}

int main(int argc, char *argv[])
{
    int result;

    (void)argc;
    (void)argv;
    if (!ManaPlatformInitialize())
        return 1;
    result = WinMain((HINSTANCE)1, NULL, GetCommandLineA(), SW_SHOWNORMAL);
    ManaLog("shell: WinMain returned %d", result);
    ManaPlatformShutdown();
    return result;
}
