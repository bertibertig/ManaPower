// Prefs.cpp - the user preferences (CFG\prefs.cfg).
// Reconstructed from Chaos.exe; module name inferred (see Chaos.h).
// Prefs::Load covers the MOUSE, VIDEO and SOUND sections; the NETGAME and
// TOOLTIP part of the original function is not reconstructed yet.

#include <stdlib.h>
#include <string.h>

#include "Chaos.h"

// Chaos.exe 0x006BB370. The constructor that sets these defaults has not
// been located yet; the values are those of the shipped prefs.cfg (the
// loader only changes fields whose keys exist).
Prefs g_Prefs = {
    "cfg\\prefs.cfg", 0, 32, 0, 0, 0, 1, 1, 256, 1, 1, 0, 0, 0, 0, 1, 1, 9, -250
};
char g_bIntroSeen;     // 0x006BB36D

// Chaos.exe 0x006D0334/0x006D0434: path and value buffers of the loader.
static char s_szPath[0x100];
static char s_szValue[0x100];

// The clamp the original applies to numeric keys: atoi below min gives
// min-or-zero, above max gives max (each branch re-reads the value).
static int Clamp(int below, int min, int max)
{
    if (atoi(s_szValue) >= min && atoi(s_szValue) >= max)
        return max;
    if (atoi(s_szValue) < min)
        return below;
    return atoi(s_szValue);
}

// Chaos.exe 0x005364D0 (__thiscall, this = 0x006BB370)
void Prefs::Load()
{
    GetCurrentDirectoryA(0x100, s_szPath);
    size_t length = strlen(s_szPath);
    if (length != 0 && s_szPath[length - 1] != '\\' && s_szPath[length - 1] != '/')
        strcat(s_szPath, "\\");
    strcat(s_szPath, m_pszFile);

    if (GetPrivateProfileStringA("MOUSE", "MouseScrollBtn", "", s_szValue, 0x100, s_szPath)) {
        if (_strcmpi(s_szValue, "NONE") == 0)
            m_nMouseScrollBtn = 0;
        else if (_strcmpi(s_szValue, "LEFT") == 0)
            m_nMouseScrollBtn = 1;
        else if (_strcmpi(s_szValue, "RIGHT") == 0)
            m_nMouseScrollBtn = 2;
    }
    if (GetPrivateProfileStringA("MOUSE", "MouseScrollSpeed", "", s_szValue, 0x100, s_szPath)) {
        int speed = Clamp(2, 3, 0x80);
        // Only multiples of 8 are taken.
        if ((speed & 7) == 0)
            m_nMouseScrollSpeed = speed;
    }
    if (GetPrivateProfileStringA("MOUSE", "AllowUnselectMode", "", s_szValue, 0x100, s_szPath))
        m_bAllowUnselectMode = _strcmpi(s_szValue, "TRUE") == 0;

    if (GetPrivateProfileStringA("VIDEO", "IsHighRes", "", s_szValue, 0x100, s_szPath) &&
        _strcmpi(s_szValue, "TRUE") == 0)
        m_bHighRes = 1;
    if (g_nInstallType == 2)
        m_bHighRes = 0;
    if (GetPrivateProfileStringA("VIDEO", "PlayFMV", "", s_szValue, 0x100, s_szPath))
        m_bPlayFMV = _strcmpi(s_szValue, "TRUE") == 0;
    if (GetPrivateProfileStringA("VIDEO", "PlayFMVOut", "", s_szValue, 0x100, s_szPath))
        m_bPlayFMVOut = _strcmpi(s_szValue, "TRUE") == 0;
    if (GetPrivateProfileStringA("VIDEO", "CutDownAnims", "", s_szValue, 0x100, s_szPath))
        m_bCutDownAnims = _strcmpi(s_szValue, "TRUE") == 0;
    if (GetPrivateProfileStringA("VIDEO", "WindowSize", "", s_szValue, 0x100, s_szPath))
        m_nWindowSize = Clamp(0, 1, 0xF);
    if (GetPrivateProfileStringA("VIDEO", "TransParentBlits", "", s_szValue, 0x100, s_szPath) &&
        _strcmpi(s_szValue, "TRUE") == 0)
        m_bTransparentBlits = 1;
    if (GetPrivateProfileStringA("VIDEO", "AlphaBlending", "", s_szValue, 0x100, s_szPath) &&
        _strcmpi(s_szValue, "FALSE") == 0)
        m_bAlphaBlending = 0;
    if (GetPrivateProfileStringA("VIDEO", "TerrainLightLevels", "", s_szValue, 0x100, s_szPath))
        m_nTerrainLightLevels = Clamp(2, 3, 0x100);
    if (GetPrivateProfileStringA("VIDEO", "DialogSpeed", "", s_szValue, 0x100, s_szPath))
        m_nDialogSpeed = Clamp(0, 1, 2);
    if (GetPrivateProfileStringA("VIDEO", "MaxFramesPerSec", "", s_szValue, 0x100, s_szPath)) {
        m_nMaxFramesPerSec = Clamp(1, 2, 200);
        m_nFrameMilliseconds = 1000 / m_nMaxFramesPerSec;
    }

    if (GetPrivateProfileStringA("SOUND", "SoundEnabled", "", s_szValue, 0x100, s_szPath))
        m_bSoundEnabled = _strcmpi(s_szValue, "FALSE") != 0;
    if (GetPrivateProfileStringA("SOUND", "CDMusicEnabled", "", s_szValue, 0x100, s_szPath))
        m_bCDMusicEnabled = _strcmpi(s_szValue, "FALSE") != 0;
    if (GetPrivateProfileStringA("SOUND", "MusicVolume", "", s_szValue, 0x100, s_szPath))
        m_nMusicVolume = atoi(s_szValue);
    else
        m_nMusicVolume = 9;
    if (GetPrivateProfileStringA("SOUND", "SFXVolume", "", s_szValue, 0x100, s_szPath))
        m_nSFXVolume = atoi(s_szValue);
    else
        m_nSFXVolume = -250;
}
