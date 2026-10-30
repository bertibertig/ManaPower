/* Mana PPC: 16-bit PCM output for the movie sound (see amstream.h): a
 * Sound Manager channel fed with a ring of buffers, as the CD music
 * (mci_cdaudio.c). The AVI's little-endian samples are swapped into
 * big-endian buffers. The host build accepts and drops the samples. */

#include <stdlib.h>
#include <string.h>

#ifdef macintosh
#include <Sound.h>
#endif

#include "amstream.h"
#include "mana_platform.h"

/* 12 x 32 KB = 4.5 s of 22 kHz stereo. */
#define PCM_BUFFERS 12
#define PCM_CHUNK (32 * 1024)

#ifdef macintosh

static SndChannelPtr gChannel;
static SndCallBackUPP gCallbackUPP;
static ExtSoundHeader gHeader[PCM_BUFFERS];
static volatile int gBusy[PCM_BUFFERS];
static unsigned char *gBuffer[PCM_BUFFERS];
static int gNext, gRate, gChannels;
#define PCM_CALLBACK_TAG 0x50434D31L /* 'PCM1' */

/* Interrupt time: a buffer has been played. */
static pascal void ChannelCallback(SndChannelPtr channel, SndCommand *command)
{
    (void)channel;
    if (command->param2 == PCM_CALLBACK_TAG && command->param1 >= 0 && command->param1 < PCM_BUFFERS)
        gBusy[command->param1] = 0;
}

int ManaPcmOpen(int rate, int channels)
{
    int index;

    if (gChannel)
        ManaPcmClose();
    for (index = 0; index < PCM_BUFFERS; ++index) {
        if (gBuffer[index] == NULL && (gBuffer[index] = (unsigned char *)NewPtr(PCM_CHUNK)) == NULL)
            return 0;
        gBusy[index] = 0;
    }
    if (!gCallbackUPP)
        gCallbackUPP = NewSndCallBackUPP(ChannelCallback);
    if (SndNewChannel(&gChannel, sampledSynth, channels == 2 ? initStereo : initMono, gCallbackUPP) != noErr) {
        ManaLogAlways("pcm: SndNewChannel failed");
        gChannel = NULL;
        return 0;
    }
    gNext = 0;
    gRate = rate;
    gChannels = channels;
    return 1;
}

/* Queues bytes [0, bytes) into one buffer of the ring. */
static void QueueSlot(int slot, const unsigned char *from, unsigned long bytes)
{
    unsigned long index;
    SndCommand command;

    for (index = 0; index + 1 < bytes; index += 2) {
        gBuffer[slot][index] = from[index + 1];
        gBuffer[slot][index + 1] = from[index];
    }
    memset(&gHeader[slot], 0, sizeof(gHeader[slot]));
    gHeader[slot].samplePtr = (Ptr)gBuffer[slot];
    gHeader[slot].numChannels = gChannels;
    gHeader[slot].sampleRate = (UnsignedFixed)((unsigned long)gRate << 16);
    gHeader[slot].encode = extSH;
    gHeader[slot].baseFrequency = kMiddleC;
    gHeader[slot].numFrames = (long)(bytes / (unsigned long)(2 * gChannels));
    gHeader[slot].sampleSize = 16;
    gBusy[slot] = 1;
    command.cmd = bufferCmd;
    command.param1 = 0;
    command.param2 = (long)&gHeader[slot];
    SndDoCommand(gChannel, &command, true);
    command.cmd = callBackCmd;
    command.param1 = (short)slot;
    command.param2 = PCM_CALLBACK_TAG;
    SndDoCommand(gChannel, &command, true);
}

/* A chunk larger than one buffer (the intro's are 64 KB) goes into
   several; it is taken only when all of them are free. */
int ManaPcmQueue(const void *samples, unsigned long bytes)
{
    const unsigned char *from = (const unsigned char *)samples;
    unsigned long pieces = (bytes + PCM_CHUNK - 1) / PCM_CHUNK, piece;

    if (gChannel == NULL)
        return 1;
    if (pieces > PCM_BUFFERS) {
        ManaLog("pcm: %lu-byte chunk does not fit the ring; dropped", bytes);
        return 1;
    }
    for (piece = 0; piece < pieces; ++piece)
        if (gBusy[(gNext + piece) % PCM_BUFFERS])
            return 0;
    for (piece = 0; piece < pieces; ++piece) {
        unsigned long size = bytes - piece * PCM_CHUNK < PCM_CHUNK ? bytes - piece * PCM_CHUNK : PCM_CHUNK;
        QueueSlot(gNext, from + piece * PCM_CHUNK, size);
        gNext = (gNext + 1) % PCM_BUFFERS;
    }
    return 1;
}

void ManaPcmClose(void)
{
    if (gChannel)
        SndDisposeChannel(gChannel, true);
    gChannel = NULL;
}

#else

int ManaPcmOpen(int rate, int channels)
{
    ManaLog("pcm: %d Hz, %d channels (no output on the host)", rate, channels);
    return 1;
}

int ManaPcmQueue(const void *samples, unsigned long bytes)
{
    (void)samples;
    (void)bytes;
    return 1;
}

void ManaPcmClose(void)
{
}

#endif
