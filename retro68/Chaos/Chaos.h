// Chaos.h - declarations shared between the reconstructed modules of
// Chaos.exe: globals (with their original addresses), the classes whose
// layout other modules touch, and the functions of modules that are not
// reconstructed yet (Unported.cpp). Names are ours; re/symbols/functions.csv
// maps them to the original addresses.
#ifndef MANA_CHAOS_H
#define MANA_CHAOS_H

#include <windows.h>
#include <mmsystem.h>

#include "Random.h"

// ---------------------------------------------------------------------------
// Main.cpp

extern HINSTANCE g_hInstance;        // 0x006A8810
extern HWND g_hMainWnd;              // 0x006331B4
extern HANDLE g_hInstanceMutex;      // 0x006BEB68
extern UINT g_uQueryCancelAutoPlay;  // 0x006664C8
extern int g_bWindowed;              // 0x0067F5C8 (command line switch)
extern int g_nScreenWidth;           // 0x006331B0
extern int g_nScreenHeight;          // 0x0063487C
extern WPARAM g_bAppActive;          // 0x006A1CE0 (WM_ACTIVATEAPP)
extern char g_bSkipCdCheck;          // 0x006BECD8
extern char g_bNoCd;                 // 0x006BECD9 (CD check not passed)
extern int g_bCdPlayerWasRunning;    // 0x00634458
extern char g_szCdDrive[0x14];       // 0x005BE15C ("E:\")
extern int g_nInstallType;           // 0x006BEB78 (0 full, 1 standard, 2 minimal)
extern int g_bUseWinCursor;          // 0x0061F804
extern R250 g_Random;                // 0x00634068

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow);
void Main_ParseCommandLine(const char *commandLine);     // 0x004D9310
void Main_FrameTick();                                   // 0x004D4D40 (frame limiter)

// Frame limiter (Main.cpp). g_nFramePeriod is set when a battle starts
// (1000 / 14, 17 or 20 by game speed); 0 in the front end, which is not
// limited then.
extern int g_nFramePeriod;             // 0x006B8B3D (ms)
extern int g_nFramesPerSecond;         // 0x006B8B41
extern int g_bSkipThisFrame;           // 0x006BEBA8 (render nothing this frame)
extern int g_bShowFrameRate;           // 0x006BEB88
extern int g_bNoFrameLimit;            // 0x006BEB60

// The CPU (Cpu.cpp, module inferred).
struct CpuInfo {
    int m_bMMX;          // +0x00
    int m_bCMOV;         // +0x04
    int m_bFPU;          // +0x08
    int m_bCX8;          // +0x0C
    int m_bTSC;          // +0x10
    int m_nUnknown14;    // +0x14
    char m_szVendor[16]; // +0x18 CPUID vendor string
    int m_nType;         // +0x28
    int m_nFamily;       // +0x2C (5 without CPUID)
    int m_nModel;        // +0x30
    int m_nStepping;     // +0x34
    int m_nFeatures;     // +0x38 CPUID edx
};
extern CpuInfo g_Cpu;                  // 0x006815A8
void Cpu_Detect(CpuInfo *cpu);         // 0x0047D270

// The current realm's cfg and name (Realm.cpp, module inferred).
struct RealmPath {
    char m_szPath[0x100]; // +0x000 "realms\celtic\celtic.cfg"
    char m_szName[0x100]; // +0x100 "celtic"
};
extern RealmPath g_Realm;              // 0x006BAA00
bool Realm_SetNameFromPath(RealmPath *realm); // 0x004BE300

// ---------------------------------------------------------------------------
// CdPlayer.cpp (module name inferred from the window class
// "SJE_CdPlayerClass"; between artifact.cpp and effects.cpp). Redbook music
// through MCI "cdaudio": a playlist of CD track numbers, the CD audio volume
// via the aux devices, and the CD check. Layout as in Chaos.exe (0x390+).

class CdPlayer
{
public:
    MCIERROR Open(HWND hWnd);
    MCIERROR Close();
    static const char *ErrorString(MCIERROR error);
    int AddTrack(int track);
    void ClearPlaylist();
    int GetVolume(int *level);
    MCIERROR Play(int loop);
    MCIERROR PlayTrack(DWORD track);
    MCIERROR Next();
    int Stop(int fade);
    int SetVolume(int level);
    int OnNotify(WPARAM status);
    void SetDrive(const char *drive);
    char CheckDisc(LPCSTR drive, HWND hWnd);

    HWND m_hWnd;                      // +0x000
    int m_aPlaylist[99];              // +0x004
    int m_aPlaying[100];              // +0x190 copy taken by Play
    int m_nTracks;                    // +0x31C
    int m_nPlayingTracks;             // +0x320
    int m_nCurrent;                   // +0x324
    int m_bEnabled;                   // +0x328 volume above 0
    int m_bOpen;                      // +0x32C
    int m_nUnknown330;                // +0x330 cleared after play/stop
    int m_bLoop;                      // +0x334
    int m_bSingleTrack;               // +0x338
    MCIDEVICEID m_wDeviceID;          // +0x33C
    UINT *m_pAuxDevices;              // +0x340
    UINT m_nAuxDevices;               // +0x344
    DWORD *m_pSavedVolumes;           // +0x348
    MCI_OPEN_PARMSA m_Open;           // +0x34C
    MCI_SET_PARMS m_Set;              // +0x360
    MCI_PLAY_PARMS m_Play;            // +0x36C
    MCI_GENERIC_PARMS m_Generic;      // +0x378
    MCI_STATUS_PARMS m_Status;        // +0x37C
    char m_szElement[4];              // +0x38C drive letter and colon
};

extern CdPlayer g_CdPlayer;          // 0x006344E8

// ---------------------------------------------------------------------------
// Prefs.cpp (module name inferred; ?script..speechctrl): CFG\prefs.cfg.
// Packed as in Chaos.exe; the object lives at 0x006BB370.

#pragma pack(push, 1)
struct Prefs
{
    const char *m_pszFile;            // +0x00
    int m_nMouseScrollBtn;            // +0x04 0 none, 1 left, 2 right
    int m_nMouseScrollSpeed;          // +0x08
    char m_bAllowUnselectMode;        // +0x0C
    int m_bHighRes;                   // +0x0D 0x006BB37D
    int m_nWindowSize;                // +0x11
    int m_bTransparentBlits;          // +0x15
    int m_bAlphaBlending;             // +0x19
    int m_nTerrainLightLevels;        // +0x1D
    int m_bPlayFMV;                   // +0x21 0x006BB391
    int m_bPlayFMVOut;                // +0x25
    int m_bCutDownAnims;              // +0x29
    int m_nDialogSpeed;               // +0x2D
    int m_nFrameMilliseconds;         // +0x31
    int m_nMaxFramesPerSec;           // +0x35
    int m_bSoundEnabled;              // +0x39 0x006BB3A9
    int m_bCDMusicEnabled;            // +0x3D 0x006BB3AD
    int m_nMusicVolume;               // +0x41 0x006BB3B1
    int m_nSFXVolume;                 // +0x45 0x006BB3B5

    void Load();
};
#pragma pack(pop)

extern Prefs g_Prefs;                // 0x006BB370
extern char g_bIntroSeen;            // 0x006BB36D (skips the intro FMV)

// ---------------------------------------------------------------------------
// Screen.cpp (module name inferred; ?Scanner..script): the stack of screen
// objects. The top screen gets the window's input messages and is updated
// once per main loop pass.

class Screen
{
public:
    virtual void Enter() = 0;                         // vtable +0x00
    virtual void Unknown04();                         // vtable +0x04
    virtual void Suspend();                           // vtable +0x08
    virtual void Unknown0C();                         // vtable +0x0C
    virtual void Update();                            // vtable +0x10
    virtual void OnMessage(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam); // +0x14

    int m_nKind;                                      // +0x04 (7: in-game)
};

extern Screen *g_pScreen;            // 0x006D1588 top of the stack
extern int g_bQuit;                  // 0x006D158C
extern WPARAM g_nExitCode;           // 0x006D1590

void Screen_Push(Screen *screen);
WPARAM Screen_RunMainLoop();

// ---------------------------------------------------------------------------
// Strings.cpp

extern const char g_szCommonDialogText[];               // 0x005B764C
const char *Text_Get(int id, const char *file);          // 0x0056F170

// ---------------------------------------------------------------------------
// Not reconstructed yet (Unported.cpp); each logs its first call.

class GameFile;
struct SpriteFrame;
// 0x00568770, 0x00569020, 0x005698A0, 0x0056B270, 0x0056BCE0, 0x0056A990,
// 0x0056CA80, 0x0056D340, 0x0056D800: effects 1-9 of Sprite_BuildEffects
int Palette_BuildEffect(int effect, int levels, void **table, const unsigned char *rgb);
void Messages_Add(const char *text, int kind, int time); // 0x004CAD90 (this 0x006BAC20)
void Debug_FrameHook();                                  // 0x0047D470 (this 0x006BAC00)
void Main_BadRealm();                                    // 0x00495810
// 0x00565630, 0x005651D0, 0x00565B30: Sprite_Draw with g_bDrawParts
unsigned short Sprite_DrawParts(SpriteFrame *first, int x, int y, int level, int list);
DWORD CfgFile_DecryptedSize(GameFile *file);             // 0x004981A0 (File.cpp)
void Cursor_Show(int mode);                              // 0x0049A1B0

void *Mem_SetErrorHandler(void *handler);               // 0x00579AE0 (SmartHeap)
void DebugWindow_Create(int id, const RECT *rect, HWND parent, HINSTANCE instance,
                        int visible, const char *title);  // 0x0047E5E0 (empty in the release)
void Unknown_004B0A70();                                 // 0x004B0A70 (empty in the release)
void DirectX_GetVersion(DWORD *version, DWORD *platform); // 0x004B20A0
int AMStream_Check();                                    // 0x0047CD70
int Video_Init();                                        // 0x005225B0 (this 0x006BB228)
void Video_Shutdown();                                   // 0x00522760
int Spells_Load(const char *file);                       // 0x005615D0
int Objects_Load(const char *file);                      // 0x005300B0 (this 0x0068DEF0)
int AI_LoadDecisionData(const char *file);               // 0x00407E60
int ChatMessages_Load(const char *file);                 // 0x0047C780
int ChatMessages_LoadText(const char *file);             // 0x0047CD40
void Main_ConfigError(const char *file);                 // 0x00495700
void Cursor_Init();                                      // 0x00499FC0
void Cursor_Release();                                   // 0x00521F90 / 0x0049A070
void Cursor_SetY(int y);                                 // 0x0049A0A0
void Game_FreeEventLog();                                // 0x004959F0 (0x005DB920)
void Input_Reset();                                      // 0x0049AB80
void CfgFile_DecryptAll();                               // WinMain 0x004D9C09: Cfg/Encrypted -> cfg/
void CfgFile_DeleteDecrypted();                          // Main_Shutdown: back into Cfg/Encrypted (stub)
int Game_LoadConfig();                                   // 0x004D5170 (partly)

// The first screen object (0x006348F0); its class is reconstructed with
// the front end (Phase 2/3).
extern Screen *g_pFirstScreen;

#endif
