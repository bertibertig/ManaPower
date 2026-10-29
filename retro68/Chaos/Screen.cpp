// Screen.cpp - the stack of screen objects and the main loop.
// Reconstructed from Chaos.exe; module name inferred (the functions lie in
// the gap between Scanner.cpp and script.cpp).

#include "Chaos.h"

// Chaos.exe 0x006D1544/0x006D1548: depth and entries of the stack (entry
// 0 stays unused: the depth starts at 0 and is raised before storing).
static int s_nScreenDepth;
static Screen *s_apScreens[16];

Screen *g_pScreen;     // 0x006D1588
int g_bQuit;           // 0x006D158C
WPARAM g_nExitCode;    // 0x006D1590

// The frame counter that Screen_Push resynchronises (0x006BEBA0 from
// 0x006BEBA4); both belong to the frame limiter in Main.cpp.
extern int g_nFrameSkip;      // 0x006BEBA0
extern int g_nFrameSkipReset; // 0x006BEBA4

void Screen::Unknown04() {}
void Screen::Suspend() {}
void Screen::Unknown0C() {}
void Screen::Update() {}
void Screen::OnMessage(HWND, UINT, WPARAM, LPARAM) {}

// Chaos.exe 0x00540460 (__thiscall on the new screen): suspends the
// current screen, drops pending keyboard and left-click messages and
// enters the new one.
void Screen_Push(Screen *screen)
{
    if (s_nScreenDepth < 15) {
        if (g_pScreen != NULL)
            g_pScreen->Suspend();
        g_nFrameSkip = g_nFrameSkipReset;
        HWND hWnd = g_hMainWnd;
        s_nScreenDepth++;
        s_apScreens[s_nScreenDepth] = screen;
        g_pScreen = screen;
        MSG msg;
        while (PeekMessageA(&msg, hWnd, WM_KEYFIRST, WM_KEYLAST, PM_REMOVE)) {
        }
        while (PeekMessageA(&msg, g_hMainWnd, WM_LBUTTONDOWN, WM_LBUTTONDOWN, PM_REMOVE)) {
        }
        Input_Reset();
        g_pScreen->Enter();
        return;
    }
    MessageBoxA(NULL, "the screen class call stack has overflowed", "SCREEN CLASS ERROR",
                MB_ICONEXCLAMATION | MB_TASKMODAL | MB_TOPMOST);
}

// Chaos.exe 0x005406E0: the message loop. While the application is active
// the frame limiter runs and the top screen is updated once per pass.
WPARAM Screen_RunMainLoop()
{
    for (;;) {
        if (g_bQuit)
            return g_nExitCode;
        MSG msg;
        while (PeekMessageA(&msg, NULL, 0, 0, PM_NOREMOVE)) {
            if (!GetMessageA(&msg, NULL, 0, 0)) {
                g_bQuit = 1;
                g_nExitCode = msg.wParam;
                return msg.wParam;
            }
            if (msg.message == MM_MCINOTIFY)
                g_CdPlayer.OnNotify(msg.wParam);
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
        if (g_bAppActive)
            Main_FrameTick();
        if (g_pScreen == NULL)
            break;
        if (g_bAppActive)
            g_pScreen->Update();
    }
    return g_nExitCode;
}
