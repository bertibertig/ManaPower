// Main.cpp - WinMain, the main window procedure, start-up configuration
// and shutdown. Reconstructed from Chaos.exe (module Main.cpp by its
// assert strings). Functions of other modules that are not
// reconstructed yet are stubs in Unported.cpp (see Chaos.h).

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "Chaos.h"
#include "DDraw.h"
#include "Sound.h"
#include "mana_platform.h"

HINSTANCE g_hInstance;          // 0x006A8810
HWND g_hMainWnd;                // 0x006331B4
HANDLE g_hInstanceMutex;        // 0x006BEB68
UINT g_uQueryCancelAutoPlay;    // 0x006664C8
int g_bWindowed;                // 0x0067F5C8
int g_nScreenWidth;             // 0x006331B0
int g_nScreenHeight;            // 0x0063487C
WPARAM g_bAppActive;            // 0x006A1CE0
char g_bSkipCdCheck;            // 0x006BECD8
char g_bNoCd;                   // 0x006BECD9
int g_bCdPlayerWasRunning;      // 0x00634458
char g_szCdDrive[0x14] = "";    // 0x005BE15C
int g_nInstallType;             // 0x006BEB78
int g_bUseWinCursor;            // 0x0061F804
R250 g_Random;                  // 0x00634068
int g_nFrameSkip;               // 0x006BEBA0
int g_nFrameSkipReset;          // 0x006BEBA4

static void *s_pOldMemoryHandler;  // 0x006C4D90
static int s_n6BCD28;              // 0x006BCD28
static HWND s_hCdPlayerWnd;        // 0x006BECD0
static int s_bActivatedInGame;     // 0x006D0D90

// Chaos.exe 0x006BF428/0x006BF630/0x006BF730: buffers of Game_LoadConfig.
static char s_szConfigPath[0x208];
static char s_szCurrentDir[0x100];
static char s_szValue[0x100];

// Chaos.exe 0x004D4BD0: the SmartHeap error handler WinMain installs (not
// reconstructed; the port allocates with the C runtime).
static void MemoryErrorHandler()
{
}

// The prefix of every config path: the current directory with a
// trailing backslash, as Game_LoadConfig builds it.
static void ConfigPath(char *path, const char *file)
{
    strcpy(path, s_szCurrentDir);
    size_t length = strlen(path);
    if (length != 0 && path[length - 1] != '\\' && path[length - 1] != '/')
        strcat(path, "\\");
    strcat(path, file);
}

// Chaos.exe 0x004D5170: reads CDRomDrive.cfg, cfg\Install Type.cfg and
// cfg\chaos.cfg. Reconstructed so far: the CD drive letter, the install
// type, the random seed and [GLOBAL_OPTIONS] UseWinCursor; the remaining
// ~160 keys of chaos.cfg follow with the config work of Phase 2.
int Game_LoadConfig()
{
    GetCurrentDirectoryA(0x100, s_szCurrentDir);
    ConfigPath(s_szConfigPath, "CDRomDrive.cfg");
    if (GetPrivateProfileStringA("CDROM Drive Letter With Colon", "CDROMDrive", ".\\", g_szCdDrive, 0x14,
                                 s_szConfigPath)) {
        size_t length = strlen(g_szCdDrive);
        if (length != 0 && g_szCdDrive[length - 1] != '\\' && g_szCdDrive[length - 1] != '/')
            strcat(g_szCdDrive, "\\");
    }
    R250_Seed(&g_Random, timeGetTime());

    ConfigPath(s_szConfigPath, "cfg\\Install Type.cfg");
    if (GetPrivateProfileStringA("Installation Type", "Type", "Full", s_szValue, 0x100, s_szConfigPath)) {
        if (_strcmpi(s_szValue, "Full") == 0)
            g_nInstallType = 0;
        else
            g_nInstallType = (_strcmpi(s_szValue, "Standard") != 0) + 1;
    }

    ConfigPath(s_szConfigPath, "cfg\\chaos.cfg");
    if (GetPrivateProfileStringA("GLOBAL_OPTIONS", "UseWinCursor", "", s_szValue, 0x100, s_szConfigPath))
        g_bUseWinCursor = _strcmpi(s_szValue, "TRUE") != 0;
    ManaLog("Game_LoadConfig: CD drive \"%s\", install type %d (chaos.cfg only partly read)", g_szCdDrive,
            g_nInstallType);
    return 1;
}

// Chaos.exe 0x004DABD0
static LRESULT CALLBACK MainWndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_CREATE:
        if (g_bUseWinCursor)
            ShowCursor(FALSE);
        Cursor_Init();
        return 0;
    case WM_DESTROY:
        if (g_bUseWinCursor) {
            Cursor_Release();
            ShowCursor(TRUE);
        }
        CloseHandle(g_hInstanceMutex);
        g_hInstanceMutex = NULL;
        DDraw_Release();
        Game_FreeEventLog();
        PostQuitMessage(0);
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(wParam) == WA_INACTIVE)
            return 0;
        if (g_pScreen == NULL || g_pScreen->m_nKind != 7)
            return 0;
        s_bActivatedInGame = 1;
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT paint;
        BeginPaint(hWnd, &paint);
        EndPaint(hWnd, &paint);
        return 1;
    }
    case WM_ACTIVATEAPP:
        g_bAppActive = wParam;
        return 0;
    case WM_KEYDOWN:
    case WM_KEYUP:
    case WM_CHAR:
        if (g_pScreen != NULL)
            g_pScreen->OnMessage(hWnd, message, wParam, lParam);
        return 0;
    case WM_SYSKEYDOWN:
        // Alt+Q quits.
        if (MapVirtualKeyA(wParam, 0) == 0x10)
            PostQuitMessage(0);
        if (wParam == VK_MENU)
            return 0;
        if (g_pScreen != NULL)
            g_pScreen->OnMessage(hWnd, message, wParam, lParam);
        return 0;
    case WM_TIMER:
        return 0;
    case WM_LBUTTONUP:
        if (g_pScreen != NULL && g_pScreen->m_nKind == 7) {
            Cursor_SetY((int)((DWORD)lParam >> 16));
            if (g_pScreen != NULL)
                g_pScreen->OnMessage(hWnd, WM_LBUTTONUP, wParam, lParam);
            return 0;
        }
        Cursor_SetY((int)((DWORD)lParam >> 16));
        return 0;
    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONUP:
        Cursor_SetY((int)((DWORD)lParam >> 16));
        return 0;
    case WM_DEVICECHANGE:
        // A CD was inserted (DBT_DEVICEARRIVAL of a volume): restart the
        // music if the drive stands still.
        if (wParam == 0x8000 && ((const DWORD *)lParam)[1] == 2) {
            g_CdPlayer.m_Status.dwItem = MCI_STATUS_MODE;
            if (mciSendCommandA(g_CdPlayer.m_wDeviceID, MCI_STATUS, MCI_STATUS_ITEM | MCI_WAIT,
                                (DWORD_PTR)&g_CdPlayer.m_Status) == 0 &&
                (g_CdPlayer.m_Status.dwReturn == MCI_MODE_OPEN || g_CdPlayer.m_Status.dwReturn == MCI_MODE_STOP ||
                 g_CdPlayer.m_Status.dwReturn == MCI_MODE_NOT_READY))
                g_CdPlayer.Play(1);
        }
        return 1;
    }
    if (message != g_uQueryCancelAutoPlay)
        return DefWindowProcA(hWnd, message, wParam, lParam);
    return 1;
}

// A message box with the texts of two string table entries; as the
// original, the caption and text are copied to heap buffers first.
static int TextMessageBox(int captionId, int textId, UINT type)
{
    char *caption = new char[0x100];
    char *text = new char[0x100];
    caption[0] = 0;
    text[0] = 0;
    strcpy(caption, Text_Get(captionId, g_szCommonDialogText));
    strcpy(text, Text_Get(textId, g_szCommonDialogText));
    ShowCursor(TRUE);
    int answer = MessageBoxA(NULL, text, caption, type);
    ShowCursor(FALSE);
    delete[] text;
    delete[] caption;
    return answer;
}

static void ErrorMessageBox(int captionId, const char *text)
{
    char *caption = new char[0x100];
    caption[0] = 0;
    strcpy(caption, Text_Get(captionId, g_szCommonDialogText));
    MessageBoxA(NULL, text, caption, MB_ICONEXCLAMATION | MB_TOPMOST);
    delete[] caption;
}

// Chaos.exe 0x004DA8A0
static void Main_Shutdown()
{
    if (!g_bCdPlayerWasRunning) {
        s_hCdPlayerWnd = FindWindowA("SJE_CdPlayerClass", NULL);
        if (s_hCdPlayerWnd != NULL)
            PostMessageA(s_hCdPlayerWnd, WM_CLOSE, 0, 0);
    }
    if (g_Prefs.m_bCDMusicEnabled)
        g_CdPlayer.Close();
    int result;
    if (g_Prefs.m_bSoundEnabled && (result = g_SoundManager.Shutdown()) < 0) {
        ErrorMessageBox(0x17, SoundManager::ErrorString(result));
        DestroyWindow(g_hMainWnd);
    }
    Video_Shutdown();
    CoUninitialize();
    CfgFile_DeleteDecrypted();
}

// Chaos.exe 0x004D9BF0
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
    (void)lpCmdLine;
    (void)nCmdShow;
    s_pOldMemoryHandler = Mem_SetErrorHandler((void *)MemoryErrorHandler);
    g_hInstance = hInstance;
    CfgFile_DecryptAll();
    Main_ParseCommandLine();
    g_hInstanceMutex = CreateMutexA(NULL, FALSE, NULL);
    g_uQueryCancelAutoPlay = RegisterWindowMessageA("QueryCancelAutoPlay");
    CoInitialize(NULL);
    if (!Game_LoadConfig())
        MessageBoxA(NULL, "The configuration file 'CHAOS.CFG' could not be found.\nDefault values will be used",
                    "NO CONFIGURATION FILE", MB_ICONEXCLAMATION | MB_TASKMODAL | MB_TOPMOST);
    Cpu_Detect();
    g_Prefs.Load();
    s_n6BCD28 = 0;
    g_nScreenWidth = g_Prefs.m_bHighRes ? 800 : 640;
    g_nScreenHeight = g_Prefs.m_bHighRes ? 600 : 480;

    if (hPrevInstance == NULL) {
        WNDCLASSA windowClass;
        windowClass.style = CS_HREDRAW | CS_VREDRAW;
        windowClass.lpfnWndProc = MainWndProc;
        windowClass.cbClsExtra = 0;
        windowClass.cbWndExtra = 0;
        windowClass.hInstance = hInstance;
        windowClass.hIcon = LoadIconA(hInstance, MAKEINTRESOURCE(0x65));
        windowClass.hCursor = NULL;
        windowClass.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
        windowClass.lpszMenuName = NULL;
        windowClass.lpszClassName = "CHAOS";
        RegisterClassA(&windowClass);
    }
    Unknown_004B0A70();

    RECT rect;
    DWORD style;
    if (!g_bWindowed) {
        style = 0x92080008;
        rect.left = 0;
        rect.top = 0;
        rect.right = g_Prefs.m_bHighRes ? 800 : 640;
        rect.bottom = g_Prefs.m_bHighRes ? 600 : 480;
    } else {
        style = 0x12CA0000;
        rect.right = g_Prefs.m_bHighRes ? 800 : 640;
        rect.left = 0;
        rect.top = 0;
        rect.bottom = g_Prefs.m_bHighRes ? 600 : 480;
        AdjustWindowRect(&rect, 0x12CA0000, FALSE);
        rect.right -= rect.left;
        rect.bottom -= rect.top;
        rect.top = 0;
        rect.left = 0;
        rect.left += (GetSystemMetrics(SM_CXSCREEN) - rect.right) / 2;
        rect.top += (GetSystemMetrics(SM_CYSCREEN) - rect.bottom) / 2;
    }
    g_hMainWnd = CreateWindowExA(0, "CHAOS", "_chaos_", style, rect.left, rect.top, rect.right, rect.bottom,
                                 NULL, NULL, hInstance, NULL);
    if (g_hMainWnd == NULL)
        return 0;
    HWND hWnd = g_hMainWnd;
    RECT debugRect = {10, 10, 0xA0, 0xA0};
    DebugWindow_Create(0x6E5, &debugRect, hWnd, hInstance, 1, "Debug Window");
    DebugWindow_Create(0x6E6, &debugRect, hWnd, hInstance, 0, "AI Window");

    // The CD check: Abort quits, Retry checks again, Ignore goes on
    // without CD (network play only).
    g_bNoCd = 1;
    char *caption = new char[0x100];
    char *text = new char[0x100];
    caption[0] = 0;
    text[0] = 0;
    strcpy(caption, Text_Get(0x19, g_szCommonDialogText));
    strcpy(text, Text_Get(0x1A, g_szCommonDialogText));
    int answer = 0;
    char passed = g_CdPlayer.CheckDisc(g_szCdDrive, g_hMainWnd);
    while (!passed) {
        ShowCursor(TRUE);
        answer = MessageBoxA(NULL, text, caption, MB_ABORTRETRYIGNORE | MB_ICONEXCLAMATION | MB_TASKMODAL | MB_TOPMOST);
        ShowCursor(FALSE);
        if (answer != IDRETRY)
            goto checked;
        passed = g_CdPlayer.CheckDisc(g_szCdDrive, g_hMainWnd);
    }
    g_bNoCd = 0;
checked:
    delete[] text;
    delete[] caption;
    if (answer == IDABORT)
        return 0;
    ManaLog("WinMain: CD check %s", g_bNoCd ? "ignored" : "passed");

    if (g_Prefs.m_bSoundEnabled) {
        int result = g_SoundManager.Init(g_hMainWnd, g_hInstance, "Sounds");
        if (result < 0) {
            ErrorMessageBox(0x17, SoundManager::ErrorString(result));
            g_Prefs.m_bSoundEnabled = 0;
        } else if ((result = g_SoundManager.Start(1)) < 0) {
            ErrorMessageBox(0x17, SoundManager::ErrorString(result));
            g_Prefs.m_bSoundEnabled = 0;
        } else {
            g_SoundManager.SetVolume(g_Prefs.m_nSFXVolume);
            g_SoundTuning.Load();
        }
    }
    g_bCdPlayerWasRunning = FindWindowA("SJE_CdPlayerClass", NULL) != NULL;
    if (g_bWindowed) {
        HDC dc = GetDC(hWnd);
        int bits = GetDeviceCaps(dc, BITSPIXEL);
        int planes = GetDeviceCaps(dc, PLANES);
        if (bits != 16 || planes != 1) {
            ReleaseDC(hWnd, dc);
            ShowCursor(TRUE);
            MessageBoxA(NULL, "Must be in high colour mode to run in a window.", "ERROR",
                        MB_ICONEXCLAMATION | MB_TASKMODAL | MB_TOPMOST);
            ShowCursor(FALSE);
            return 0;
        }
        ReleaseDC(hWnd, dc);
    }
    UpdateWindow(hWnd);

    DWORD dxVersion = 0, dxPlatform = 0;
    DirectX_GetVersion(&dxVersion, &dxPlatform);
    if (dxVersion < 0x600 && TextMessageBox(0x12, 0x13, MB_YESNO | MB_ICONEXCLAMATION | MB_TASKMODAL | MB_TOPMOST) == IDYES)
        return 0;
    if (!g_bSkipCdCheck && !g_bNoCd && !AMStream_Check() &&
        TextMessageBox(0x14, 0x15, MB_YESNO | MB_ICONEXCLAMATION | MB_TASKMODAL | MB_TOPMOST) == IDYES)
        return 0;
    // The original multiplies the total (not the free) clusters: it wants
    // a disk of at least 50 MB.
    DWORD sectorsPerCluster = 0, bytesPerSector = 0, freeClusters = 0, totalClusters = 0;
    GetDiskFreeSpaceA(NULL, &sectorsPerCluster, &bytesPerSector, &freeClusters, &totalClusters);
    if (totalClusters * bytesPerSector * sectorsPerCluster < 0x3200000 &&
        TextMessageBox(0x10, 0x11, MB_YESNO | MB_ICONEXCLAMATION | MB_TASKMODAL | MB_TOPMOST) == IDYES)
        return 0;

    if (g_Prefs.m_bCDMusicEnabled) {
        if (isalpha((unsigned char)g_szCdDrive[0]) && g_szCdDrive[1] == ':')
            g_CdPlayer.SetDrive(g_szCdDrive);
        MCIERROR error = g_CdPlayer.Open(g_hMainWnd);
        if (error != 0)
            ErrorMessageBox(0x18, CdPlayer::ErrorString(error));
        g_CdPlayer.SetVolume(g_Prefs.m_nMusicVolume);
    }
    Main_InitDirectDraw(hWnd);
    Video_Init();
    if (g_Prefs.m_bPlayFMV && !g_bIntroSeen) {
        POINT origin = {0, 0};
        ClientToScreen(g_hMainWnd, &origin);
        int y = 60, x = 0;
        if (g_Prefs.m_bHighRes) {
            y = 120;
            x = 80;
        }
        origin.x += x;
        origin.y += y;
        char path[0x100];
        sprintf(path, "%sfmv/intro0.avi", g_szCdDrive);
        if (Movie_Play(path, g_pDirectDraw, g_PrimarySurface.m_pSurface, origin.x, origin.y, 0)) {
            sprintf(path, "%sfmv/intro1.avi", g_szCdDrive);
            Movie_Play(path, g_pDirectDraw, g_PrimarySurface.m_pSurface, origin.x, origin.y, 0);
        }
        g_PrimarySurface.Clear(0);
    }
    if (!Spells_Load("cfg\\spells.cfg"))
        Main_ConfigError("cfg\\spells.cfg");
    if (!Objects_Load("cfg\\objects.cfg"))
        Main_ConfigError("cfg\\objects.cfg");
    if (!AI_LoadDecisionData("cfg\\ai.cfg"))
        Main_ConfigError("cfg\\ai.cfg");
    if (!ChatMessages_Load("cfg\\chatmessage.cfg"))
        Main_ConfigError("cfg\\chatmessage.cfg");
    if (!ChatMessages_LoadText("cfg\\chatmessage.cfg"))
        Main_ConfigError("cfg\\chatmessage.cfg");
    Screen_Push(g_pFirstScreen);
    WPARAM result = Screen_RunMainLoop();
    Main_Shutdown();
    return (WORD)result;
}
