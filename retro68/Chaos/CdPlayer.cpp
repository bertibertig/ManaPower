// CdPlayer.cpp - Redbook music through MCI "cdaudio" and the CD check.
// Reconstructed from Chaos.exe; module name inferred (see Chaos.h).

#include <ctype.h>
#include <string.h>

#include "Chaos.h"
#include "mana_platform.h"

// Chaos.exe 0x006344E8
CdPlayer g_CdPlayer;

// The MSVC runtime's clock(): milliseconds since the process started.
static long MsvcClock()
{
    static DWORD start = GetTickCount();

    return (long)(GetTickCount() - start);
}

// Chaos.exe 0x0047B320
MCIERROR CdPlayer::Open(HWND hWnd)
{
    m_bOpen = 0;
    m_hWnd = hWnd;
    if (hWnd == NULL)
        return (MCIERROR)-1;
    m_Play.dwCallback = (DWORD_PTR)hWnd;
    m_Generic.dwCallback = (DWORD_PTR)hWnd;
    m_Open.lpstrDeviceType = "cdaudio";
    MCIERROR error;
    if (strlen(m_szElement) < 2) {
        m_Open.lpstrElementName = NULL;
        error = mciSendCommandA(0, MCI_OPEN, MCI_OPEN_TYPE | MCI_OPEN_SHAREABLE | MCI_WAIT,
                                (DWORD_PTR)&m_Open);
    } else {
        m_Open.lpstrElementName = m_szElement;
        error = mciSendCommandA(0, MCI_OPEN, MCI_OPEN_TYPE | MCI_OPEN_ELEMENT | MCI_OPEN_SHAREABLE | MCI_WAIT,
                                (DWORD_PTR)&m_Open);
    }
    if (error != 0)
        return error;
    m_wDeviceID = m_Open.wDeviceID;
    m_Set.dwTimeFormat = MCI_FORMAT_TMSF;
    error = mciSendCommandA(m_wDeviceID, MCI_SET, MCI_SET_TIME_FORMAT | MCI_WAIT, (DWORD_PTR)&m_Set);
    if (error != 0)
        return error;
    m_nAuxDevices = 0;
    UINT devices = auxGetNumDevs();
    if (devices != 0) {
        if (m_pAuxDevices != NULL)
            delete[] m_pAuxDevices;
        if (m_pSavedVolumes != NULL)
            delete[] m_pSavedVolumes;
        m_pAuxDevices = new UINT[devices];
        memset(m_pAuxDevices, 0x9F, devices * sizeof(UINT));
        m_pSavedVolumes = new DWORD[devices];
        memset(m_pSavedVolumes, 0, devices * sizeof(DWORD));
        // Every CD audio device with a volume control.
        for (UINT device = 0; device < devices; device++) {
            AUXCAPSA caps;
            if (auxGetDevCapsA(device, &caps, sizeof(caps)) != 0)
                return (MCIERROR)-7;
            if ((caps.dwSupport & AUXCAPS_VOLUME) && (caps.wTechnology & 3))
                m_pAuxDevices[m_nAuxDevices++] = device;
        }
        for (UINT index = 0; index < m_nAuxDevices; index++) {
            if (auxGetVolume(m_pAuxDevices[index], &m_pSavedVolumes[index]) != 0)
                return (MCIERROR)-5;
        }
    }
    m_bOpen = 1;
    return 0;
}

// Chaos.exe 0x0047B550: restores the CD volume found at Open.
MCIERROR CdPlayer::Close()
{
    if (m_bOpen) {
        if (m_bEnabled) {
            Stop(1);
            m_bEnabled = 0;
        }
        for (UINT index = 0; index < m_nAuxDevices; index++)
            auxSetVolume(m_pAuxDevices[index], m_pSavedVolumes[index]);
        if (m_pSavedVolumes != NULL) {
            delete[] m_pSavedVolumes;
            m_pSavedVolumes = NULL;
        }
        if (m_pAuxDevices != NULL) {
            delete[] m_pAuxDevices;
            m_pAuxDevices = NULL;
        }
        m_nAuxDevices = 0;
        MCIERROR error = mciSendCommandA(m_wDeviceID, MCI_CLOSE, MCI_WAIT, 0);
        if (error != 0)
            return error;
        m_bOpen = 0;
    }
    return 0;
}

// Chaos.exe 0x0047B240
const char *CdPlayer::ErrorString(MCIERROR error)
{
    static char buffer[0x100];        // 0x005D9E40
    static BOOL found;                // 0x005D9F44

    switch ((int)error) {
    case 0x123:
        strcpy(buffer, Text_Get(0x1B, g_szCommonDialogText));
        return buffer;
    case 0:
        return "False error condition: check code !";
    case -8:
        return "Error trying to play the CD.";
    case -7:
        return "No AUX sound device found.";
    case -6:
        return "Error setting the CD volume level.";
    case -5:
        return "Error getting the CD volume level.";
    case -4:
        return "Play list empty.";
    case -3:
        return "Play list has finished. Play again to restart.";
    case -2:
        return "Play list is now full.";
    case -1:
        return "No window handle supplied.";
    }
    found = mciGetErrorStringA(error, buffer, sizeof(buffer));
    return found ? buffer : "Undefined Error !";
}

// Chaos.exe 0x0047B610
int CdPlayer::AddTrack(int track)
{
    if ((unsigned)m_nTracks >= 99)
        return -2;
    m_aPlaylist[m_nTracks] = track;
    m_nTracks++;
    return 0;
}

// Chaos.exe 0x0047B640: clears only the first ten entries, as the original.
void CdPlayer::ClearPlaylist()
{
    memset(m_aPlaylist, 0, 10 * sizeof(int));
    m_nTracks = 0;
}

// Chaos.exe 0x0047B660: the volume level 0-15 of the first aux device.
int CdPlayer::GetVolume(int *level)
{
    if (!m_bOpen || !m_bEnabled) {
        *level = 0;
        return 0;
    }
    DWORD volume = 0;
    if (m_nAuxDevices != 0 && auxGetVolume(m_pAuxDevices[0], &volume) != 0)
        return -5;
    *level = (int)(((unsigned long long)volume * 0xF0000001ULL) >> 60);
    return 0;
}

// Chaos.exe 0x0047B6D0: plays the playlist from its first track.
MCIERROR CdPlayer::Play(int loop)
{
    if (!m_bOpen || !m_bEnabled)
        return 0;
    int tracks = m_nTracks;
    m_bLoop = loop;
    m_bSingleTrack = 0;
    m_nCurrent = 0;
    if (tracks == 0)
        return (MCIERROR)-4;
    memcpy(m_aPlaying, m_aPlaylist, 99 * sizeof(int));
    m_nPlayingTracks = tracks;
    return PlayTrack((DWORD)m_aPlaying[0]);
}

// Chaos.exe 0x0047B990: plays one CD track (TMSF track number) to its end.
// The last track of the disc has no successor to play to; it is played
// from its start without an end.
MCIERROR CdPlayer::PlayTrack(DWORD track)
{
    if (m_bOpen && m_bEnabled) {
        m_Play.dwFrom = track & 0xFF;
        m_Play.dwTo = (BYTE)(track + 1);
        MCIERROR error = mciSendCommandA(m_wDeviceID, MCI_PLAY, MCI_NOTIFY | MCI_FROM | MCI_TO,
                                         (DWORD_PTR)&m_Play);
        if (error != 0) {
            m_Status.dwItem = MCI_STATUS_NUMBER_OF_TRACKS;
            if (mciSendCommandA(m_wDeviceID, MCI_STATUS, MCI_STATUS_ITEM | MCI_WAIT, (DWORD_PTR)&m_Status) == 0 &&
                m_Status.dwReturn == track)
                error = mciSendCommandA(m_wDeviceID, MCI_PLAY, MCI_NOTIFY | MCI_FROM, (DWORD_PTR)&m_Play);
            return error;
        }
        m_nUnknown330 = 0;
    }
    return 0;
}

// Chaos.exe 0x0047BA60: the next playlist entry, after MM_MCINOTIFY.
MCIERROR CdPlayer::Next()
{
    if (!m_bOpen || !m_bEnabled)
        return 0;
    if (m_nPlayingTracks == 0)
        return (MCIERROR)-4;
    if (!m_bSingleTrack) {
        unsigned current = (unsigned)m_nCurrent;
        if (current < (unsigned)m_nPlayingTracks && current < 0x62 && m_aPlaying[current + 1] != 0) {
            m_nCurrent = (int)current + 1;
            return PlayTrack((DWORD)m_aPlaying[current + 1]);
        }
        if (!m_bLoop)
            return (MCIERROR)-3;
        m_nCurrent = 0;
        return PlayTrack((DWORD)m_aPlaying[0]);
    }
    if (!m_bLoop)
        return (MCIERROR)-3;
    m_Play.dwFrom = (DWORD)m_aPlaying[0] & 0xFF;
    MCIERROR error = mciSendCommandA(m_wDeviceID, MCI_PLAY, MCI_NOTIFY | MCI_FROM, (DWORD_PTR)&m_Play);
    if (error != 0)
        return error;
    m_nUnknown330 = 0;
    return 0;
}

// Chaos.exe 0x0047BB40: stops the CD, fading the volume out step by step
// (half a second over the whole range) when fade is set.
int CdPlayer::Stop(int fade)
{
    if (!m_bOpen || !m_bEnabled)
        return 0;
    m_Status.dwItem = MCI_STATUS_MODE;
    if (mciSendCommandA(m_wDeviceID, MCI_STATUS, MCI_STATUS_ITEM | MCI_WAIT, (DWORD_PTR)&m_Status) == 0) {
        DWORD mode = m_Status.dwReturn;
        if (mode == MCI_MODE_OPEN || mode == MCI_MODE_STOP || mode == MCI_MODE_NOT_READY)
            return 0;
    }
    int original = 0;
    if (fade) {
        int error;
        original = 15;
        if (m_bOpen && m_bEnabled) {
            DWORD volume = 0;
            if (m_nAuxDevices != 0 && auxGetVolume(m_pAuxDevices[0], &volume) != 0) {
                error = -5;
                goto faded;
            }
            original = (int)(((unsigned long long)volume * 0xF0000001ULL) >> 60);
        } else {
            original = 0;
        }
        error = 0;
    faded:
        int level = original;
        while (error == 0 && level > 0) {
            level--;
            error = SetVolume(level);
            long until = MsvcClock() + (1000 / original) / 2;
            while (until > MsvcClock()) {
            }
        }
    }
    mciSendCommandA(m_wDeviceID, MCI_STOP, 0, (DWORD_PTR)&m_Generic);
    if (fade)
        SetVolume(original);
    m_nUnknown330 = 0;
    return 0;
}

// Chaos.exe 0x0047BCC0: level 0-15 on every aux device; 0 stops the CD
// and disables playing.
int CdPlayer::SetVolume(int level)
{
    if (!m_bOpen)
        return 0;
    if (level < 0) {
        level = 0;
        Stop(0);
        m_bEnabled = 0;
    } else if (level < 16) {
        if (level == 0) {
            Stop(0);
            m_bEnabled = 0;
            goto apply;
        }
        if (!m_bEnabled)
            m_bEnabled = 1;
    } else {
        level = 15;
        if (!m_bEnabled)
            m_bEnabled = 1;
    }
apply:
    for (UINT index = 0; index < m_nAuxDevices; index++) {
        if (auxSetVolume(m_pAuxDevices[index], (DWORD)level * 0x11111111UL) != 0)
            return -5;
    }
    return 0;
}

// Chaos.exe 0x0047BD70: MM_MCINOTIFY from the main loop.
int CdPlayer::OnNotify(WPARAM status)
{
    if (status == MCI_NOTIFY_SUCCESSFUL)
        return (int)Next();
    return status == MCI_NOTIFY_FAILURE ? -8 : 0;
}

// Chaos.exe 0x0047BDA0
void CdPlayer::SetDrive(const char *drive)
{
    strncpy(m_szElement, drive, 2);
}

// Chaos.exe 0x0047BDC0: the CD in the drive must be the Mana CD - an MCI
// CD audio device of 75 or 76 minutes with one of four movies (picked at
// random) of the exact size on it. Skipped when g_bSkipCdCheck is set.
char CdPlayer::CheckDisc(LPCSTR drive, HWND hWnd)
{
    if (g_bSkipCdCheck)
        return 1;
    bool openedHere = false;
    if (!m_bOpen) {
        if (isalpha((unsigned char)g_szCdDrive[0]) && g_szCdDrive[1] == ':')
            strncpy(m_szElement, g_szCdDrive, 2);
        Open(hWnd);
        openedHere = true;
    } else {
        // Wait until a playing CD has stopped.
        for (;;) {
            m_Status.dwItem = MCI_STATUS_MODE;
            if (mciSendCommandA(m_wDeviceID, MCI_STATUS, MCI_STATUS_ITEM | MCI_WAIT, (DWORD_PTR)&m_Status) == 0) {
                DWORD mode = m_Status.dwReturn;
                if (mode == MCI_MODE_OPEN || mode == MCI_MODE_STOP || mode == MCI_MODE_NOT_READY)
                    break;
            }
            Stop(1);
        }
    }
    char passed = 0;
    if (GetDriveTypeA(drive) == DRIVE_CDROM) {
        m_Status.dwItem = MCI_STATUS_LENGTH;
        if (mciSendCommandA(m_wDeviceID, MCI_STATUS, MCI_STATUS_ITEM | MCI_WAIT, (DWORD_PTR)&m_Status) == 0 &&
            ((char)m_Status.dwReturn == 'K' || (char)m_Status.dwReturn == 'L')) {
            char path[0x100];
            DWORD size = 0;
            strcpy(path, drive);
            switch (R250_Next(&g_Random) & 3) {
            case 0:
                strcat(path, "fmv\\intro0.avi");
                size = 37825536;
                break;
            case 1:
                strcat(path, "fmv\\intro1.avi");
                size = 21665792;
                break;
            case 2:
                strcat(path, "fmv\\Medieval.avi");
                size = 14652416;
                break;
            case 3:
                strcat(path, "fmv\\Greek.avi");
                size = 5533184;
                break;
            }
            HANDLE file = CreateFileA(path, GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
            // The original tests for NULL, not INVALID_HANDLE_VALUE.
            if (file != NULL && GetFileSize(file, NULL) == size)
                passed = 1;
            CloseHandle(file);
        }
    }
    if (openedHere)
        Close();
    return passed;
}
