#ifndef MANA_MCI_H
#define MANA_MCI_H

/* Mana PPC: the WINMM MCI "cdaudio" device and the aux (CD audio volume)
 * functions Chaos.exe imports, implemented in mci_cdaudio.c. There is no
 * CD on the Mac: the Redbook tracks come from Music/TrackNN.aiff (CD track
 * numbers) and Music/toc.txt, both made by tools/extract_cd.py from the
 * user's CD image. Lengths and positions are reported in the CD's frames
 * (75 per second) from that table of contents, so the game's CD check
 * (disc length 75:43:10) and its track logic see the original disc. */

#include "win32.h"

typedef UINT MCIDEVICEID;
typedef DWORD MCIERROR;

#define MCI_OPEN 0x0803
#define MCI_CLOSE 0x0804
#define MCI_PLAY 0x0806
#define MCI_SEEK 0x0807
#define MCI_STOP 0x0808
#define MCI_PAUSE 0x0809
#define MCI_SET 0x080D
#define MCI_STATUS 0x0814
#define MCI_RESUME 0x0855

#define MCI_NOTIFY 0x00000001L
#define MCI_WAIT 0x00000002L
#define MCI_FROM 0x00000004L
#define MCI_TO 0x00000008L
#define MCI_TRACK 0x00000010L

#define MCI_OPEN_SHAREABLE 0x00000100L
#define MCI_OPEN_ELEMENT 0x00000200L
#define MCI_OPEN_TYPE_ID 0x00001000L
#define MCI_OPEN_TYPE 0x00002000L

#define MCI_SET_DOOR_OPEN 0x00000100L
#define MCI_SET_TIME_FORMAT 0x00000400L

#define MCI_STATUS_ITEM 0x00000100L
#define MCI_STATUS_LENGTH 0x00000001L
#define MCI_STATUS_POSITION 0x00000002L
#define MCI_STATUS_NUMBER_OF_TRACKS 0x00000003L
#define MCI_STATUS_MODE 0x00000004L
#define MCI_STATUS_MEDIA_PRESENT 0x00000005L
#define MCI_STATUS_TIME_FORMAT 0x00000006L
#define MCI_STATUS_READY 0x00000007L
#define MCI_STATUS_CURRENT_TRACK 0x00000008L

#define MCI_FORMAT_MILLISECONDS 0
#define MCI_FORMAT_MSF 2
#define MCI_FORMAT_TMSF 10

#define MCI_MODE_NOT_READY 524
#define MCI_MODE_STOP 525
#define MCI_MODE_PLAY 526
#define MCI_MODE_SEEK 528
#define MCI_MODE_PAUSE 529
#define MCI_MODE_OPEN 530

#define MCI_NOTIFY_SUCCESSFUL 0x0001
#define MCI_NOTIFY_SUPERSEDED 0x0002
#define MCI_NOTIFY_ABORTED 0x0004
#define MCI_NOTIFY_FAILURE 0x0008

#define MCIERR_BASE 256
#define MCIERR_INVALID_DEVICE_ID (MCIERR_BASE + 1)
#define MCIERR_UNRECOGNIZED_COMMAND (MCIERR_BASE + 5)
#define MCIERR_HARDWARE (MCIERR_BASE + 6)
#define MCIERR_INVALID_DEVICE_NAME (MCIERR_BASE + 7)
#define MCIERR_DEVICE_NOT_READY (MCIERR_BASE + 20)
#define MCIERR_OUTOFRANGE (MCIERR_BASE + 26)
#define MCIERR_BAD_TIME_FORMAT (MCIERR_BASE + 37)
#define MCIERR_UNSUPPORTED_FUNCTION (MCIERR_BASE + 18)

#define MCI_MAKE_TMSF(t, m, s, f) ((DWORD)(((BYTE)(t) | ((WORD)(m) << 8)) | ((DWORD)(BYTE)(s) | ((WORD)(f) << 8)) << 16))
#define MCI_MAKE_MSF(m, s, f) ((DWORD)(((BYTE)(m) | ((WORD)(s) << 8)) | ((DWORD)(BYTE)(f)) << 16))
#define MCI_TMSF_TRACK(tmsf) ((BYTE)(tmsf))

typedef struct {
    DWORD_PTR dwCallback;
    MCIDEVICEID wDeviceID;
    LPCSTR lpstrDeviceType;
    LPCSTR lpstrElementName;
    LPCSTR lpstrAlias;
} MCI_OPEN_PARMSA;

typedef struct {
    DWORD_PTR dwCallback;
} MCI_GENERIC_PARMS;

typedef struct {
    DWORD_PTR dwCallback;
    DWORD dwFrom;
    DWORD dwTo;
} MCI_PLAY_PARMS;

typedef struct {
    DWORD_PTR dwCallback;
    DWORD dwTimeFormat;
    DWORD dwAudio;
} MCI_SET_PARMS;

typedef struct {
    DWORD_PTR dwCallback;
    DWORD_PTR dwReturn;
    DWORD dwItem;
    DWORD dwTrack;
} MCI_STATUS_PARMS;

/* auxGetDevCapsA */
typedef struct {
    WORD wMid;
    WORD wPid;
    UINT vDriverVersion;
    CHAR szPname[32];
    WORD wTechnology;
    WORD wReserved1;
    DWORD dwSupport;
} AUXCAPSA, *LPAUXCAPSA;
#define AUXCAPS_CDAUDIO 1
#define AUXCAPS_VOLUME 0x0001
#define AUXCAPS_LRVOLUME 0x0002
#define MMSYSERR_NOERROR 0
#define MMSYSERR_BADDEVICEID 2

#ifdef __cplusplus
extern "C" {
#endif

MCIERROR mciSendCommandA(MCIDEVICEID device, UINT message, DWORD_PTR flags, DWORD_PTR param);
BOOL mciGetErrorStringA(MCIERROR error, LPSTR buffer, UINT length);
UINT auxGetNumDevs(void);
MMRESULT auxGetDevCapsA(UINT_PTR device, LPAUXCAPSA caps, UINT size);
MMRESULT auxGetVolume(UINT device, LPDWORD volume);
MMRESULT auxSetVolume(UINT device, DWORD volume);

/* Port side: refills the music stream and posts the end-of-track
   notification; the message pump calls it. */
void ManaMciService(void);

#ifdef __cplusplus
}
#endif

#endif
