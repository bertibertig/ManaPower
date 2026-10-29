// Strings.cpp - texts of the [STRINGS] sections of the language files
// ("STR_<nn>="). Reconstructed from Chaos.exe; module name inferred
// (0x0056F170, in the gap after speechctrl.cpp).

#include <stdio.h>
#include <string.h>

#include "Chaos.h"

const char g_szCommonDialogText[] = "cfg\\common dialog text.cfg"; // 0x005B764C

// Chaos.exe 0x006D4178/0x006D4278/0x006D4378/0x006D4578
static char s_szPath[0x100];
static char s_szCurrentDir[0x100];
static char s_szKey[0x200];
static char s_szText[0x100];

// Chaos.exe 0x0056F170 (__fastcall): the text, or "Invalid String". The
// returned buffer is overwritten by the next call.
const char *Text_Get(int id, const char *file)
{
    GetCurrentDirectoryA(0x100, s_szCurrentDir);
    strcpy(s_szPath, s_szCurrentDir);
    size_t length = strlen(s_szPath);
    if (length != 0 && s_szPath[length - 1] != '\\' && s_szPath[length - 1] != '/')
        strcat(s_szPath, "\\");
    strcat(s_szPath, file);
    strcpy(s_szKey, "STR_");
    sprintf(s_szText, "%02d", id);
    strcat(s_szKey, s_szText);
    if (GetPrivateProfileStringA("STRINGS", s_szKey, "", s_szText, 0x100, s_szPath) == 0)
        strcpy(s_szText, "Invalid String");
    return s_szText;
}
