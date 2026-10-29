// Unported.cpp - stand-ins for the functions of Chaos.exe that WinMain and
// the main loop call but that are not reconstructed yet. Each logs its
// first call and does what lets start-up go on (usually: report success
// without doing anything). An entry leaves this file when its module is
// reconstructed; re/symbols/functions.csv keeps their status "named".

#include <stdio.h>
#include <string.h>

#include "Chaos.h"
#include "DDraw.h"
#include "mana_platform.h"

#define UNPORTED(address, name)                                          \
    do {                                                                 \
        static int logged;                                               \
        if (!logged) {                                                   \
            logged = 1;                                                  \
            ManaLog("unported: %s (Chaos.exe %s)", name, address);       \
        }                                                                \
    } while (0)

void *Mem_SetErrorHandler(void *handler)
{
    UNPORTED("0x00579AE0", "SmartHeap MemSetErrorHandler");
    (void)handler;
    return NULL;
}

// The string table (common dialog texts); the texts appear only in error
// message boxes so far.
const char *Text_Get(int id)
{
    static char text[32];

    UNPORTED("0x0056F170", "Text_Get");
    sprintf(text, "STR_%d", id);
    return text;
}

// The Mac starts the game without arguments; the original only sets
// defaults (0x004BE300, the start time) before parsing them.
void Main_ParseCommandLine()
{
    UNPORTED("0x004D9310", "Main_ParseCommandLine");
}

void Cpu_Detect()
{
    UNPORTED("0x0047D270", "Cpu_Detect");
}

// Empty in the release build.
void DebugWindow_Create(int, const RECT *, HWND, HINSTANCE, int, const char *)
{
}

// Empty in the release build.
void Unknown_004B0A70()
{
}

int Sound_Init(HWND, HINSTANCE, const char *)
{
    UNPORTED("0x00555F20", "Sound_Init (DirectSound)");
    return 0;
}

int Sound_Start(int)
{
    UNPORTED("0x00556750", "Sound_Start");
    return 0;
}

const char *Sound_ErrorString()
{
    return "DirectSound is not ported yet";
}

void Sound_SetVolume(int)
{
    UNPORTED("0x00557730", "Sound_SetVolume");
}

void Sound_StartMixer()
{
    UNPORTED("0x00557C80", "Sound_StartMixer");
}

int Sound_Shutdown()
{
    UNPORTED("0x00556590", "Sound_Shutdown");
    return 0;
}

// The platform layer provides DirectX 6 (0x600) and Windows 9x.
void DirectX_GetVersion(DWORD *version, DWORD *platform)
{
    UNPORTED("0x004B20A0", "DirectX_GetVersion");
    *version = 0x600;
    *platform = 1;
}

int AMStream_Check()
{
    UNPORTED("0x0047CD70", "AMStream_Check");
    return 1;
}


int Video_Init()
{
    UNPORTED("0x005225B0", "Video_Init (AMStream)");
    return 1;
}

void Video_Shutdown()
{
    UNPORTED("0x00522760", "Video_Shutdown");
}

char Movie_Play(const char *path, int, int, int)
{
    UNPORTED("0x00464A10", "Movie_Play");
    ManaLog("unported: intro movie %s skipped", path);
    return 0;
}



int Spells_Load(const char *)
{
    UNPORTED("0x005615D0", "Spells_Load");
    return 1;
}

int Objects_Load(const char *)
{
    UNPORTED("0x005300B0", "Objects_Load");
    return 1;
}

int AI_LoadDecisionData(const char *)
{
    UNPORTED("0x00407E60", "AI_LoadDecisionData");
    return 1;
}

int ChatMessages_Load(const char *)
{
    UNPORTED("0x0047C780", "ChatMessages_Load");
    return 1;
}

int ChatMessages_LoadText(const char *)
{
    UNPORTED("0x0047CD40", "ChatMessages_LoadText");
    return 1;
}

GUID *g_pDirectDrawGuid;

void DDraw_ReportError(HRESULT hr)
{
    UNPORTED("0x0047D630", "DDraw_ReportError");
    if (hr != 0)
        ManaLog("DirectDraw error 0x%08X", (unsigned)hr);
}

void Surfaces_RedrawAll()
{
    UNPORTED("0x00499930", "Surfaces_RedrawAll");
}

void Main_ConfigError(const char *file)
{
    UNPORTED("0x00495700", "Main_ConfigError");
    ManaLogAlways("config error: %s", file);
}

void Main_FrameTick()
{
    UNPORTED("0x004D4D40", "Main_FrameTick (frame limiter)");
}

void Cursor_Init()
{
    UNPORTED("0x00499FC0", "Cursor_Init");
}

void Cursor_Release()
{
    UNPORTED("0x00521F90", "Cursor_Release");
}

void Cursor_SetY(int)
{
    UNPORTED("0x0049A0A0", "Cursor_SetY");
}

void Game_FreeEventLog()
{
    UNPORTED("0x004959F0", "Game_FreeEventLog");
}

void Input_Reset()
{
    UNPORTED("0x0049AB80", "Input_Reset");
}

// WinMain decrypts Cfg/Encrypted/*.cfg into cfg/ with the CfgFile class
// (0x00497F30 open, 0x004981A0 size, 0x00498380 decrypt, 0x004982F0
// write); Main_Shutdown deletes the plain copies again. Until the format
// is reconstructed (Phase 2) the bundle's plain cfg files are used.
int CfgFile_DecryptAll()
{
    UNPORTED("WinMain/0x00497F30", "CfgFile_DecryptAll (encrypted CFG)");
    return 0;
}

void CfgFile_DeleteDecrypted()
{
    UNPORTED("Main_Shutdown/0x00497F30", "CfgFile_DeleteDecrypted");
}

// Stand-in for the first screen (the object at 0x006348F0, the main menu
// path of the front end, reconstructed in Phase 2/3). It starts the main
// menu music as the menu does (music.cfg [GENERAL] mainTrack as a looping
// playlist) and, to check the DirectDraw path until real screens exist,
// draws a test picture (colour bars and a moving block, not from the
// game) into the back buffer and copies it to the primary surface.
class FirstScreenStandIn : public Screen
{
public:
    virtual void Enter()
    {
        UNPORTED("0x006348F0", "first screen (stand-in: plays mainTrack)");
        char path[0x100];
        GetCurrentDirectoryA(0x100, path);
        size_t length = strlen(path);
        if (length != 0 && path[length - 1] != '\\' && path[length - 1] != '/')
            strcat(path, "\\");
        strcat(path, "cfg\\music.cfg");
        int track = (int)GetPrivateProfileIntA("GENERAL", "mainTrack", 2, path);
        g_CdPlayer.Stop(1);
        g_CdPlayer.ClearPlaylist();
        g_CdPlayer.AddTrack(track);
        MCIERROR error = g_CdPlayer.Play(1);
        ManaLog("first screen stand-in: mainTrack %d, Play -> %d (%s)", track, (int)error,
                error ? CdPlayer::ErrorString(error) : "ok");
        m_nFrame = 0;
    }

    virtual void Update()
    {
        static const DWORD bars[8] = {0xFFFF, 0xFFE0, 0x07FF, 0x07E0, 0xF81F, 0xF800, 0x001F, 0x0000};
        int width = g_BackSurface.m_nWidth, height = g_BackSurface.m_nHeight;
        if (width == 0)
            return;
        for (int i = 0; i < 8; i++) {
            RECT bar = {i * width / 8, 0, (i + 1) * width / 8, height * 2 / 3};
            g_BackSurface.FillRect(&bar, bars[i]);
        }
        RECT lower = {0, height * 2 / 3, width, height};
        g_BackSurface.FillRect(&lower, 0x4208);
        int x = (m_nFrame * 4) % (width - 32);
        RECT block = {x, height * 5 / 6 - 16, x + 32, height * 5 / 6 + 16};
        g_BackSurface.FillRect(&block, 0xFFFF);
        g_BackSurface.BltTo(&g_PrimarySurface, 0, 0);
        m_nFrame++;
    }

    int m_nFrame;
};

static FirstScreenStandIn s_FirstScreen;
Screen *g_pFirstScreen = &s_FirstScreen;
