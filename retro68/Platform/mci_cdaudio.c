/* Mana PPC: MCI "cdaudio" and the aux CD volume on Redbook tracks from
 * the Music folder (see mci.h).
 *
 * Commands as the game sends them (CdPlayer, docs/findings.md): open with
 * element "<letter>:", MCI_SET time format TMSF, MCI_STATUS length, mode
 * and number of tracks, MCI_PLAY from track T to track T+1 with
 * MCI_NOTIFY (or from T to the end for the last track), MCI_STOP, close.
 * The end of a play posts MM_MCINOTIFY (MCI_NOTIFY_SUCCESSFUL) to the
 * callback window; the main loop then starts the next playlist entry.
 *
 * Audio: the Mac streams the AIFF samples into a Sound Manager channel
 * through a ring of buffers that ManaMciService refills from the message
 * pump (the JA2 PPC stream scheme). The host build has no audio output;
 * it advances the play position with the clock and, when MANA_MCI_DUMP
 * names a file, writes what would have been heard there (raw s16le
 * stereo 44.1 kHz) so tools/match_track.py can identify the track. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef macintosh
#include <Sound.h>
#endif

#include "mci.h"
#include "mana_platform.h"

#define CD_FRAMES_PER_SECOND 75
#define CD_SAMPLES_PER_FRAME 588 /* 44100 / 75 */
#define CD_BYTES_PER_SAMPLE 4    /* 16-bit stereo */
#define CD_MAX_TRACKS 99
#define CD_DEVICE_ID 1

#define STREAM_BUFFERS 4
#define STREAM_CHUNK (128 * 1024) /* 0.74 s per buffer */

typedef struct {
    int tracks;                      /* number of the last track */
    long start[CD_MAX_TRACKS + 2];   /* frame of each track, [tracks+1] = lead-out */
    int audio[CD_MAX_TRACKS + 1];
} Toc;

static Toc gToc;
static int gOpen;
static DWORD gTimeFormat = MCI_FORMAT_MSF;
static DWORD gVolume = 0xFFFFFFFFUL;

/* Playback, in absolute frames. */
static int gPlaying;
static int gPaused;
static long gPosition;       /* where play starts or stopped */
static long gPlayTo;         /* end frame (exclusive) */
static DWORD gPlayStartTick; /* GetTickCount at gPosition */
static HWND gNotifyWindow;   /* pending MCI_NOTIFY of the current play */
static int gNotifyPending;

/* The track file being read. */
static FILE *gFile;
static int gFileTrack;
static long gFileFrames;     /* sample frames in the file's sound data */
static long gFileData;       /* file offset of the first sample */
static long long gReadSample; /* reader position, in samples from frame 0 */

#ifdef macintosh
static SndChannelPtr gChannel;
static SndCallBackUPP gCallbackUPP;
static ExtSoundHeader gHeader[STREAM_BUFFERS];
static volatile int gBusy[STREAM_BUFFERS];
static unsigned char *gBuffer[STREAM_BUFFERS];
static int gNext;
#define MCI_CALLBACK_TAG 0x4D434931L /* 'MCI1' */
#else
static FILE *gDump;
#endif

/* ------------------------------------------------------------------ */
/* Table of contents and track files                                   */

static int LoadToc(void)
{
    char line[128];
    FILE *file = ManaFOpen("Music\\toc.txt", "r");
    int number;
    long frame;
    char kind[16];

    memset(&gToc, 0, sizeof(gToc));
    if (file == NULL) {
        ManaLogAlways("MCI cdaudio: Music\\toc.txt missing (run tools/extract_cd.py)");
        return 0;
    }
    while (fgets(line, sizeof(line), file)) {
        if (sscanf(line, "track %d %ld %15s", &number, &frame, kind) == 3 && number >= 1 &&
            number <= CD_MAX_TRACKS) {
            gToc.start[number] = frame;
            gToc.audio[number] = strcmp(kind, "audio") == 0;
            if (number > gToc.tracks)
                gToc.tracks = number;
        } else if (sscanf(line, "leadout %ld", &frame) == 1) {
            gToc.start[CD_MAX_TRACKS + 1] = frame;
        }
    }
    fclose(file);
    gToc.start[gToc.tracks + 1] = gToc.start[CD_MAX_TRACKS + 1];
    ManaLog("MCI cdaudio: %d tracks, lead-out at frame %ld", gToc.tracks, gToc.start[gToc.tracks + 1]);
    return gToc.tracks > 0;
}

static long LeadOut(void)
{
    return gToc.start[gToc.tracks + 1];
}

/* Track containing an absolute frame. */
static int TrackOf(long frame)
{
    int track;

    for (track = gToc.tracks; track > 1; --track) {
        if (frame >= gToc.start[track])
            break;
    }
    return track;
}

static unsigned long BE32(const unsigned char *bytes)
{
    return ((unsigned long)bytes[0] << 24) | ((unsigned long)bytes[1] << 16) |
           ((unsigned long)bytes[2] << 8) | bytes[3];
}

static void CloseTrackFile(void)
{
    if (gFile)
        fclose(gFile);
    gFile = NULL;
    gFileTrack = 0;
}

/* Opens Music\TrackNN.aiff (16-bit stereo 44.1 kHz PCM AIFF). */
static int OpenTrackFile(int track)
{
    char name[32];
    unsigned char header[12], chunk[8], comm[18], ssnd[8];
    long offset = 12;

    CloseTrackFile();
    sprintf(name, "Music\\Track%02d.aiff", track);
    gFile = ManaFOpen(name, "rb");
    if (gFile == NULL) {
        ManaLogAlways("MCI cdaudio: %s missing", name);
        return 0;
    }
    gFileFrames = -1;
    gFileData = -1;
    if (fread(header, 1, 12, gFile) != 12 || memcmp(header, "FORM", 4) != 0 || memcmp(header + 8, "AIFF", 4) != 0)
        goto bad;
    while (fseek(gFile, offset, SEEK_SET) == 0 && fread(chunk, 1, 8, gFile) == 8) {
        unsigned long length = BE32(chunk + 4);

        if (memcmp(chunk, "COMM", 4) == 0) {
            if (fread(comm, 1, sizeof(comm), gFile) != sizeof(comm))
                goto bad;
            /* channels, frames, bits; the 80-bit rate must be 44100. */
            if (comm[0] != 0 || comm[1] != 2 || comm[6] != 0 || comm[7] != 16 || comm[8] != 0x40 ||
                comm[9] != 0x0E || comm[10] != 0xAC || comm[11] != 0x44)
                goto bad;
            gFileFrames = (long)BE32(comm + 2);
        } else if (memcmp(chunk, "SSND", 4) == 0) {
            if (fread(ssnd, 1, sizeof(ssnd), gFile) != sizeof(ssnd))
                goto bad;
            gFileData = offset + 16 + (long)BE32(ssnd);
        }
        offset += 8 + (long)((length + 1) & ~1UL);
    }
    if (gFileFrames < 0 || gFileData < 0)
        goto bad;
    gFileTrack = track;
    return 1;
bad:
    ManaLogAlways("MCI cdaudio: %s is not a 16-bit stereo 44.1 kHz AIFF", name);
    CloseTrackFile();
    return 0;
}

/* Reads up to count sample frames of big-endian PCM from the reader
   position (gReadSample, absolute samples) into buffer, crossing into
   the next track's file where a play continues; stops at gPlayTo.
   Returns the frames read; 0 at the end. */
static long ReadSamples(unsigned char *buffer, long count)
{
    long done = 0;

    while (done < count) {
        long long end = (long long)gPlayTo * CD_SAMPLES_PER_FRAME;
        int track = TrackOf((long)(gReadSample / CD_SAMPLES_PER_FRAME));
        long long trackStart = (long long)gToc.start[track] * CD_SAMPLES_PER_FRAME;
        long long inTrack = gReadSample - trackStart;
        long wanted = count - done;
        long got;

        if (gReadSample >= end || !gToc.audio[track])
            break;
        if (gFileTrack != track && !OpenTrackFile(track))
            break;
        if (inTrack >= gFileFrames) {
            /* The file is shorter than the TOC says: skip to the next track. */
            gReadSample = (long long)gToc.start[track + 1] * CD_SAMPLES_PER_FRAME;
            continue;
        }
        if (wanted > gFileFrames - inTrack)
            wanted = (long)(gFileFrames - inTrack);
        if (wanted > end - gReadSample)
            wanted = (long)(end - gReadSample);
        if (fseek(gFile, gFileData + (long)inTrack * CD_BYTES_PER_SAMPLE, SEEK_SET) != 0)
            break;
        got = (long)fread(buffer + done * CD_BYTES_PER_SAMPLE, CD_BYTES_PER_SAMPLE, (size_t)wanted, gFile);
        done += got;
        gReadSample += got;
        if (got < wanted)
            break;
    }
    return done;
}

/* ------------------------------------------------------------------ */
/* Output                                                              */

#ifdef macintosh

/* Interrupt time: a buffer has been played. */
static pascal void ChannelCallback(SndChannelPtr channel, SndCommand *command)
{
    (void)channel;
    if (command->param2 == MCI_CALLBACK_TAG && command->param1 >= 0 && command->param1 < STREAM_BUFFERS)
        gBusy[command->param1] = 0;
}

static void Immediate(short cmd, short param1, long param2)
{
    SndCommand command;

    command.cmd = cmd;
    command.param1 = param1;
    command.param2 = param2;
    SndDoImmediate(gChannel, &command);
}

static void ApplyVolume(void)
{
    long left = (long)((gVolume & 0xFFFF) * 0x100L / 0xFFFF);
    long right = (long)(((gVolume >> 16) & 0xFFFF) * 0x100L / 0xFFFF);

    if (gChannel)
        Immediate(volumeCmd, 0, (right << 16) | left);
}

static int OutputOpen(void)
{
    int index;

    if (gChannel)
        return 1;
    for (index = 0; index < STREAM_BUFFERS; ++index) {
        if (gBuffer[index] == NULL && (gBuffer[index] = (unsigned char *)NewPtr(STREAM_CHUNK)) == NULL)
            return 0;
    }
    if (!gCallbackUPP)
        gCallbackUPP = NewSndCallBackUPP(ChannelCallback);
    if (SndNewChannel(&gChannel, sampledSynth, initStereo, gCallbackUPP) != noErr) {
        ManaLogAlways("MCI cdaudio: SndNewChannel failed");
        gChannel = NULL;
        return 0;
    }
    ApplyVolume();
    return 1;
}

static void OutputClose(void)
{
    if (gChannel)
        SndDisposeChannel(gChannel, true);
    gChannel = NULL;
}

static void OutputStop(void)
{
    int index;

    if (gChannel) {
        Immediate(flushCmd, 0, 0);
        Immediate(quietCmd, 0, 0);
    }
    for (index = 0; index < STREAM_BUFFERS; ++index)
        gBusy[index] = 0;
    gNext = 0;
}

static void OutputPause(int pause)
{
    if (gChannel)
        Immediate(pause ? pauseCmd : resumeCmd, 0, 0);
}

/* Queues every free buffer; returns 1 while sound is queued or playing. */
static int OutputService(void)
{
    int index, busy = 0;

    for (;;) {
        int slot = gNext;
        long frames;
        SndCommand command;

        if (gBusy[slot])
            break;
        frames = ReadSamples(gBuffer[slot], STREAM_CHUNK / CD_BYTES_PER_SAMPLE);
        if (frames <= 0)
            break;
        memset(&gHeader[slot], 0, sizeof(gHeader[slot]));
        gHeader[slot].samplePtr = (Ptr)gBuffer[slot];
        gHeader[slot].numChannels = 2;
        gHeader[slot].sampleRate = rate44khz;
        gHeader[slot].encode = extSH;
        gHeader[slot].baseFrequency = kMiddleC;
        gHeader[slot].numFrames = frames;
        gHeader[slot].sampleSize = 16;
        gBusy[slot] = 1;
        command.cmd = bufferCmd;
        command.param1 = 0;
        command.param2 = (long)&gHeader[slot];
        SndDoCommand(gChannel, &command, true);
        command.cmd = callBackCmd;
        command.param1 = (short)slot;
        command.param2 = MCI_CALLBACK_TAG;
        SndDoCommand(gChannel, &command, true);
        gNext = (slot + 1) % STREAM_BUFFERS;
    }
    for (index = 0; index < STREAM_BUFFERS; ++index)
        busy |= gBusy[index];
    return busy;
}

#else

static void ApplyVolume(void)
{
}

static int OutputOpen(void)
{
    const char *path = getenv("MANA_MCI_DUMP");

    if (path && *path && gDump == NULL) {
        gDump = fopen(path, "wb");
        ManaLog("MCI cdaudio: dumping played audio to %s", path);
    }
    return 1;
}

static void OutputClose(void)
{
    if (gDump)
        fclose(gDump);
    gDump = NULL;
}

static void OutputStop(void)
{
}

static void OutputPause(int pause)
{
    (void)pause;
}

/* Plays in real time without a device: reads what has been "heard" since
   the play started (into the dump, if any); returns 1 until the end. */
static int OutputService(void)
{
    static unsigned char buffer[16384];
    long long due = (long long)gPosition * CD_SAMPLES_PER_FRAME +
                    (long long)(GetTickCount() - gPlayStartTick) * 44100 / 1000;

    while (gReadSample < due) {
        long wanted = (long)(due - gReadSample);
        long frames, index;

        if (wanted > (long)(sizeof(buffer) / CD_BYTES_PER_SAMPLE))
            wanted = (long)(sizeof(buffer) / CD_BYTES_PER_SAMPLE);
        frames = ReadSamples(buffer, wanted);
        if (frames <= 0)
            return 0;
        if (gDump) {
            for (index = 0; index < frames * CD_BYTES_PER_SAMPLE; index += 2) {
                unsigned char byte = buffer[index];
                buffer[index] = buffer[index + 1];
                buffer[index + 1] = byte;
            }
            fwrite(buffer, CD_BYTES_PER_SAMPLE, (size_t)frames, gDump);
        }
    }
    return gReadSample < (long long)gPlayTo * CD_SAMPLES_PER_FRAME;
}

#endif

/* ------------------------------------------------------------------ */
/* Play state                                                          */

static void Notify(HWND window, WPARAM status)
{
    if (window)
        PostMessageA(window, MM_MCINOTIFY, status, CD_DEVICE_ID);
}

/* Ends a pending play notification with status (superseded/aborted). */
static void CancelNotify(WPARAM status)
{
    if (gNotifyPending)
        Notify(gNotifyWindow, status);
    gNotifyPending = 0;
}

static long CurrentPosition(void)
{
    long position = gPosition;

    if (gPlaying && !gPaused) {
        position += (long)((GetTickCount() - gPlayStartTick) * CD_FRAMES_PER_SECOND / 1000);
        if (position > gPlayTo)
            position = gPlayTo;
    }
    return position;
}

static void StopPlay(void)
{
    gPosition = CurrentPosition();
    gPlaying = 0;
    gPaused = 0;
    OutputStop();
}

static void StartPlay(long from, long to)
{
    OutputStop();
    gPosition = from;
    gPlayTo = to;
    gReadSample = (long long)from * CD_SAMPLES_PER_FRAME;
    gPlaying = 1;
    gPaused = 0;
    gPlayStartTick = GetTickCount();
    ManaLog("MCI cdaudio: play track %d (frames %ld-%ld)", TrackOf(from), from, to);
    OutputService();
}

/* The shell's shutdown: closes the output channel even when the game
   did not send MCI_CLOSE. */
void ManaMciShutdown(void)
{
#ifdef macintosh
    OutputStop();
    OutputClose();
#endif
}

void ManaMciService(void)
{
    if (!gOpen || !gPlaying || gPaused)
        return;
    if (OutputService())
        return;
    /* Everything up to gPlayTo has been played. */
    gPosition = gPlayTo;
    gPlaying = 0;
    ManaLog("MCI cdaudio: play ended at frame %ld", gPlayTo);
    if (gNotifyPending) {
        gNotifyPending = 0;
        Notify(gNotifyWindow, MCI_NOTIFY_SUCCESSFUL);
    }
}

/* ------------------------------------------------------------------ */
/* Time formats                                                        */

static DWORD PackMSF(long frames)
{
    long seconds = frames / CD_FRAMES_PER_SECOND;

    return MCI_MAKE_MSF(seconds / 60, seconds % 60, frames % CD_FRAMES_PER_SECOND);
}

/* An absolute frame as a position in the current time format. Absolute
   MSF counts from the start of the disc including the 2 s lead-in. */
static DWORD FormatPosition(long frame)
{
    int track = TrackOf(frame);
    long relative = frame - gToc.start[track];
    long seconds = relative / CD_FRAMES_PER_SECOND;

    switch (gTimeFormat) {
    case MCI_FORMAT_TMSF:
        return MCI_MAKE_TMSF(track, seconds / 60, seconds % 60, relative % CD_FRAMES_PER_SECOND);
    case MCI_FORMAT_MILLISECONDS:
        return (DWORD)((frame + 150) * 1000 / CD_FRAMES_PER_SECOND);
    default:
        return PackMSF(frame + 150);
    }
}

/* A length (frames) in the current time format: TMSF lengths are MSF. */
static DWORD FormatLength(long frames)
{
    if (gTimeFormat == MCI_FORMAT_MILLISECONDS)
        return (DWORD)(frames * 1000 / CD_FRAMES_PER_SECOND);
    return PackMSF(frames);
}

static int ParsePosition(DWORD value, long *frame)
{
    long m, s, f;

    switch (gTimeFormat) {
    case MCI_FORMAT_TMSF: {
        int track = (int)(value & 0xFF);

        if (track < 1 || track > gToc.tracks)
            return 0;
        m = (long)((value >> 8) & 0xFF);
        s = (long)((value >> 16) & 0xFF);
        f = (long)((value >> 24) & 0xFF);
        *frame = gToc.start[track] + (m * 60 + s) * CD_FRAMES_PER_SECOND + f;
        break;
    }
    case MCI_FORMAT_MILLISECONDS:
        *frame = (long)(value * CD_FRAMES_PER_SECOND / 1000) - 150;
        break;
    default:
        m = (long)(value & 0xFF);
        s = (long)((value >> 8) & 0xFF);
        f = (long)((value >> 16) & 0xFF);
        *frame = (m * 60 + s) * CD_FRAMES_PER_SECOND + f - 150;
        break;
    }
    if (*frame < 0)
        *frame = 0;
    return *frame <= LeadOut();
}

/* Lengths as Windows' cdaudio driver reports them: the last track and
   the whole disc are one frame shorter than the table of contents. */
static long TrackLength(int track)
{
    long length = gToc.start[track + 1] - gToc.start[track];

    return track == gToc.tracks ? length - 1 : length;
}

/* ------------------------------------------------------------------ */
/* Commands                                                            */

static MCIERROR Open(DWORD flags, MCI_OPEN_PARMSA *parms)
{
    const char *type = parms->lpstrDeviceType;

    if (!(flags & MCI_OPEN_TYPE) || (flags & MCI_OPEN_TYPE_ID) || type == NULL || _stricmp(type, "cdaudio") != 0)
        return MCIERR_INVALID_DEVICE_NAME;
    if (!gOpen && (!LoadToc() || !OutputOpen()))
        return MCIERR_HARDWARE;
    ++gOpen;
    gTimeFormat = MCI_FORMAT_MSF;
    parms->wDeviceID = CD_DEVICE_ID;
    ManaLog("MCI cdaudio: open (element %s)",
            (flags & MCI_OPEN_ELEMENT) && parms->lpstrElementName ? parms->lpstrElementName : "-");
    return 0;
}

static MCIERROR Status(DWORD flags, MCI_STATUS_PARMS *parms)
{
    if (!(flags & MCI_STATUS_ITEM))
        return MCIERR_UNSUPPORTED_FUNCTION;
    switch (parms->dwItem) {
    case MCI_STATUS_LENGTH:
        if (flags & MCI_TRACK) {
            if (parms->dwTrack < 1 || (int)parms->dwTrack > gToc.tracks)
                return MCIERR_OUTOFRANGE;
            parms->dwReturn = FormatLength(TrackLength((int)parms->dwTrack));
        } else {
            parms->dwReturn = FormatLength(LeadOut() - gToc.start[1] - 1);
        }
        break;
    case MCI_STATUS_POSITION:
        if (flags & MCI_TRACK) {
            if (parms->dwTrack < 1 || (int)parms->dwTrack > gToc.tracks)
                return MCIERR_OUTOFRANGE;
            parms->dwReturn = FormatPosition(gToc.start[parms->dwTrack]);
        } else {
            parms->dwReturn = FormatPosition(CurrentPosition());
        }
        break;
    case MCI_STATUS_NUMBER_OF_TRACKS:
        parms->dwReturn = (DWORD_PTR)gToc.tracks;
        break;
    case MCI_STATUS_MODE:
        parms->dwReturn = gPlaying ? (gPaused ? MCI_MODE_PAUSE : MCI_MODE_PLAY) : MCI_MODE_STOP;
        break;
    case MCI_STATUS_MEDIA_PRESENT:
    case MCI_STATUS_READY:
        parms->dwReturn = TRUE;
        break;
    case MCI_STATUS_TIME_FORMAT:
        parms->dwReturn = gTimeFormat;
        break;
    case MCI_STATUS_CURRENT_TRACK:
        parms->dwReturn = (DWORD_PTR)TrackOf(CurrentPosition());
        break;
    default:
        return MCIERR_UNSUPPORTED_FUNCTION;
    }
    return 0;
}

static MCIERROR Play(DWORD flags, MCI_PLAY_PARMS *parms)
{
    long from = CurrentPosition(), to = LeadOut();

    if (parms && (flags & MCI_FROM) && !ParsePosition(parms->dwFrom, &from))
        return MCIERR_OUTOFRANGE;
    if (parms && (flags & MCI_TO) && !ParsePosition(parms->dwTo, &to))
        return MCIERR_OUTOFRANGE;
    if (from >= to || !gToc.audio[TrackOf(from)])
        return MCIERR_OUTOFRANGE;
    CancelNotify((flags & MCI_NOTIFY) ? MCI_NOTIFY_SUPERSEDED : MCI_NOTIFY_ABORTED);
    StartPlay(from, to);
    if ((flags & MCI_NOTIFY) && parms) {
        gNotifyWindow = (HWND)parms->dwCallback;
        gNotifyPending = 1;
    }
    return 0;
}

MCIERROR mciSendCommandA(MCIDEVICEID device, UINT message, DWORD_PTR flags, DWORD_PTR param)
{
    MCI_GENERIC_PARMS *generic = (MCI_GENERIC_PARMS *)param;
    MCIERROR error = 0;

    if (message == MCI_OPEN) {
        error = Open((DWORD)flags, (MCI_OPEN_PARMSA *)param);
    } else if (!gOpen || device != CD_DEVICE_ID) {
        return MCIERR_INVALID_DEVICE_ID;
    } else {
        switch (message) {
        case MCI_CLOSE:
            if (--gOpen == 0) {
                CancelNotify(MCI_NOTIFY_ABORTED);
                StopPlay();
                CloseTrackFile();
                OutputClose();
            }
            break;
        case MCI_SET:
            if (flags & MCI_SET_TIME_FORMAT) {
                DWORD format = ((MCI_SET_PARMS *)param)->dwTimeFormat;

                if (format != MCI_FORMAT_MSF && format != MCI_FORMAT_TMSF && format != MCI_FORMAT_MILLISECONDS)
                    return MCIERR_BAD_TIME_FORMAT;
                gTimeFormat = format;
            }
            break;
        case MCI_STATUS:
            error = Status((DWORD)flags, (MCI_STATUS_PARMS *)param);
            break;
        case MCI_PLAY:
            return Play((DWORD)flags, (MCI_PLAY_PARMS *)param);
        case MCI_STOP:
            CancelNotify(MCI_NOTIFY_ABORTED);
            StopPlay();
            break;
        case MCI_PAUSE:
            if (gPlaying && !gPaused) {
                gPosition = CurrentPosition();
                gPaused = 1;
                OutputPause(1);
            }
            break;
        case MCI_RESUME:
            if (gPlaying && gPaused) {
                gPaused = 0;
                gPlayStartTick = GetTickCount();
                OutputPause(0);
            }
            break;
        case MCI_SEEK:
            CancelNotify(MCI_NOTIFY_ABORTED);
            StopPlay();
            if (generic && (flags & MCI_TO) && !ParsePosition(((MCI_PLAY_PARMS *)param)->dwTo, &gPosition))
                return MCIERR_OUTOFRANGE;
            break;
        default:
            ManaLog("MCI cdaudio: command 0x%x not supported", message);
            return MCIERR_UNRECOGNIZED_COMMAND;
        }
    }
    if (error == 0 && (flags & MCI_NOTIFY) && generic)
        Notify((HWND)generic->dwCallback, MCI_NOTIFY_SUCCESSFUL);
    return error;
}

BOOL mciGetErrorStringA(MCIERROR error, LPSTR buffer, UINT length)
{
    const char *text;

    switch (error) {
    case MCIERR_INVALID_DEVICE_ID: text = "Invalid MCI device ID."; break;
    case MCIERR_UNRECOGNIZED_COMMAND: text = "The driver cannot recognize the specified command."; break;
    case MCIERR_HARDWARE: text = "The CD audio tracks (Music folder) could not be read."; break;
    case MCIERR_INVALID_DEVICE_NAME: text = "The specified device is not open or is not recognized by MCI."; break;
    case MCIERR_OUTOFRANGE: text = "The specified parameter is out of range for the specified command."; break;
    case MCIERR_BAD_TIME_FORMAT: text = "The specified value for the time format is invalid."; break;
    default: return FALSE;
    }
    if (buffer == NULL || length == 0)
        return FALSE;
    strncpy(buffer, text, length - 1);
    buffer[length - 1] = 0;
    return TRUE;
}

/* ------------------------------------------------------------------ */
/* aux: one CD audio device with left/right volume                     */

UINT auxGetNumDevs(void)
{
    return 1;
}

MMRESULT auxGetDevCapsA(UINT_PTR device, LPAUXCAPSA caps, UINT size)
{
    if (device != 0)
        return MMSYSERR_BADDEVICEID;
    if (size >= sizeof(*caps)) {
        memset(caps, 0, sizeof(*caps));
        caps->vDriverVersion = 0x0100;
        strcpy(caps->szPname, "Music folder CD audio");
        caps->wTechnology = AUXCAPS_CDAUDIO;
        caps->dwSupport = AUXCAPS_VOLUME | AUXCAPS_LRVOLUME;
    }
    return MMSYSERR_NOERROR;
}

MMRESULT auxGetVolume(UINT device, LPDWORD volume)
{
    if (device != 0)
        return MMSYSERR_BADDEVICEID;
    *volume = gVolume;
    return MMSYSERR_NOERROR;
}

MMRESULT auxSetVolume(UINT device, DWORD volume)
{
    if (device != 0)
        return MMSYSERR_BADDEVICEID;
    gVolume = volume;
    ApplyVolume();
    return MMSYSERR_NOERROR;
}
