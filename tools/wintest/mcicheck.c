/* Prints what MCI cdaudio and the CD-ROM TOC ioctl report for a drive, the
 * same calls Chaos.exe's CD check makes (SJE_CdPlayer, 0x0047BDC0).
 *   i686-w64-mingw32-gcc -O2 -o mcicheck.exe mcicheck.c -lwinmm
 *   wine mcicheck.exe E:                                              */
#include <windows.h>
#include <winioctl.h>
#include <stdio.h>

typedef struct { UCHAR Reserved, Control_Adr, TrackNumber, Reserved1, Address[4]; } TRACK_DATA_;
typedef struct { UCHAR Length[2], FirstTrack, LastTrack; TRACK_DATA_ TrackData[100]; } CDROM_TOC_;
#define IOCTL_CDROM_READ_TOC_ CTL_CODE(0x00000002, 0x0000, METHOD_BUFFERED, FILE_READ_ACCESS)

int main(int argc, char **argv)
{
    const char *drive = argc > 1 ? argv[1] : "E:";
    char path[16], root[8];
    MCI_OPEN_PARMSA open = {0};
    MCI_SET_PARMS set = {0};
    MCI_STATUS_PARMS status = {0};
    MCIERROR err;
    CDROM_TOC_ toc;
    DWORD bytes, i;
    HANDLE h;

    snprintf(root, sizeof root, "%s\\", drive);
    printf("GetDriveTypeA(%s) = %u\n", root, GetDriveTypeA(root));

    snprintf(path, sizeof path, "\\\\.\\%s", drive);
    h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h != INVALID_HANDLE_VALUE &&
        DeviceIoControl(h, IOCTL_CDROM_READ_TOC_, NULL, 0, &toc, sizeof toc, &bytes, NULL)) {
        printf("TOC: %lu bytes, tracks %u-%u\n", bytes, toc.FirstTrack, toc.LastTrack);
        for (i = 0; i <= (DWORD)(toc.LastTrack - toc.FirstTrack + 1); i++)
            printf("  #%u ctrl/adr %02x  %02u:%02u:%02u\n", toc.TrackData[i].TrackNumber,
                   toc.TrackData[i].Control_Adr, toc.TrackData[i].Address[1],
                   toc.TrackData[i].Address[2], toc.TrackData[i].Address[3]);
    } else {
        printf("READ_TOC on %s failed: %lu\n", path, GetLastError());
    }
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);

    open.lpstrDeviceType = "cdaudio";
    open.lpstrElementName = drive;
    err = mciSendCommandA(0, MCI_OPEN, MCI_OPEN_TYPE | MCI_OPEN_ELEMENT | MCI_WAIT, (DWORD_PTR)&open);
    printf("MCI_OPEN %s: err %lu\n", drive, err);
    if (err) return 1;
    set.dwTimeFormat = MCI_FORMAT_TMSF;
    mciSendCommandA(open.wDeviceID, MCI_SET, MCI_SET_TIME_FORMAT | MCI_WAIT, (DWORD_PTR)&set);
    status.dwItem = MCI_STATUS_LENGTH;
    err = mciSendCommandA(open.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM | MCI_WAIT, (DWORD_PTR)&status);
    printf("LENGTH: err %lu, %08lx = %lu:%02lu:%02lu (game wants 75 or 76 min)\n", err,
           (unsigned long)status.dwReturn, (unsigned long)(status.dwReturn & 0xff),
           (unsigned long)((status.dwReturn >> 8) & 0xff), (unsigned long)((status.dwReturn >> 16) & 0xff));
    status.dwItem = MCI_STATUS_NUMBER_OF_TRACKS;
    mciSendCommandA(open.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM | MCI_WAIT, (DWORD_PTR)&status);
    printf("TRACKS: %lu\n", (unsigned long)status.dwReturn);
    status.dwItem = MCI_STATUS_MODE;
    mciSendCommandA(open.wDeviceID, MCI_STATUS, MCI_STATUS_ITEM | MCI_WAIT, (DWORD_PTR)&status);
    printf("MODE: %lx\n", (unsigned long)status.dwReturn);
    mciSendCommandA(open.wDeviceID, MCI_CLOSE, MCI_WAIT, 0);
    return 0;
}
