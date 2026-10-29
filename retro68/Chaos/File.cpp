// File.cpp - the game's stdio file wrapper; files missing from the hard
// disk of a standard or minimal installation are looked for on the CD.
// Reconstructed from Chaos.exe; module name inferred (0x00497F30-
// 0x00498720). Not yet reconstructed: the encrypted CFG functions
// (0x004981A0, 0x00498380, 0x00498410, 0x00498720).

#include <string.h>

#include "Chaos.h"
#include "Sound.h"
#include "mana_platform.h"

static FILE *s_pFile;              // 0x0061E40C
static char s_szCdPath[0x100];     // 0x006112F8
static char s_szCaption[0x100];    // 0x0061E410
static char s_szText[0x100];       // 0x0061E510

// Chaos.exe 0x00497F30 (__thiscall)
bool GameFile::Open(const char *path, const char *mode)
{
    if (m_pFile != NULL) {
        fclose(m_pFile);
        m_pFile = NULL;
    }
    m_bEncrypted = 0;
    if (*mode == 'r') {
        s_pFile = ManaFOpen(path, mode);
        if (s_pFile == NULL && g_nInstallType != 0) {
            strcpy(s_szCdPath, g_szCdDrive);
            strcat(s_szCdPath, path);
            for (;;) {
                g_CdPlayer.Stop(1);
                s_pFile = ManaFOpen(s_szCdPath, mode);
                if (s_pFile != NULL)
                    break;
                s_szCaption[0] = 0;
                s_szText[0] = 0;
                strcpy(s_szCaption, Text_Get(9, g_szCommonDialogText));
                strcpy(s_szText, Text_Get(10, g_szCommonDialogText));
                Cursor_Show(0x16);
                ShowCursor(TRUE);
                int answer = MessageBoxA(g_hMainWnd, s_szText, s_szCaption,
                                         MB_RETRYCANCEL | MB_ICONEXCLAMATION | MB_TASKMODAL | MB_SETFOREGROUND);
                ShowCursor(FALSE);
                Cursor_Show(0x10);
                if (answer != IDRETRY || s_pFile != NULL)
                    break;
            }
        }
        m_pFile = s_pFile;
    } else {
        m_pFile = ManaFOpen(path, mode);
    }
    strcpy(m_szName, path);
    return m_pFile != NULL;
}

// Chaos.exe 0x00497CF0 (__fastcall): fopen; a file missing from a
// standard or minimal installation is looked for on the CD (retry box).
FILE *File_Open(const char *path, const char *mode)
{
    s_pFile = ManaFOpen(path, mode);
    if (s_pFile == NULL && g_nInstallType != 0) {
        strcpy(s_szCdPath, g_szCdDrive);
        strcat(s_szCdPath, path);
        for (;;) {
            g_CdPlayer.Stop(1);
            s_pFile = ManaFOpen(s_szCdPath, mode);
            if (s_pFile != NULL)
                break;
            s_szCaption[0] = 0;
            s_szText[0] = 0;
            strcpy(s_szCaption, Text_Get(9, g_szCommonDialogText));
            strcpy(s_szText, Text_Get(10, g_szCommonDialogText));
            Cursor_Show(0x16);
            ShowCursor(TRUE);
            int answer = MessageBoxA(g_hMainWnd, s_szText, s_szCaption,
                                     MB_RETRYCANCEL | MB_ICONEXCLAMATION | MB_TASKMODAL | MB_SETFOREGROUND);
            ShowCursor(FALSE);
            Cursor_Show(0x10);
            if (answer != IDRETRY || s_pFile != NULL)
                break;
        }
    }
    return s_pFile;
}

// Chaos.exe 0x00498120 (__fastcall)
void GameFile::Close()
{
    if (m_pFile != NULL) {
        fclose(m_pFile);
        m_pFile = NULL;
    }
}

// Chaos.exe 0x00498160 (__thiscall): _filelength of the file; the
// decrypted size for an encrypted one unless raw is 1.
DWORD GameFile::Size(char raw)
{
    if (m_bEncrypted && raw != 1)
        return CfgFile_DecryptedSize(this);
    if (m_pFile == NULL)
        return 0;
    long position = ftell(m_pFile);
    fseek(m_pFile, 0, SEEK_END);
    long size = ftell(m_pFile);
    fseek(m_pFile, position, SEEK_SET);
    return (DWORD)size;
}

// Chaos.exe 0x004982C0 (__thiscall)
bool GameFile::Read(void *buffer, int bytes)
{
    return (int)fread(buffer, 1, (size_t)bytes, m_pFile) == bytes;
}

// Chaos.exe 0x004982F0 (__thiscall)
bool GameFile::Write(const void *buffer, int bytes)
{
    return (int)fwrite(buffer, 1, (size_t)bytes, m_pFile) == bytes;
}
