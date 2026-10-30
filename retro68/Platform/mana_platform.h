#ifndef MANA_PLATFORM_H
#define MANA_PLATFORM_H

/* Mana PPC: port helpers shared by the platform layer and the
 * reconstructed game code: the debug log, little-endian field access for
 * on-disk formats, the MSVC runtime functions whose exact behaviour the
 * game depends on, and the shell entry points (sdl.c on the Mac, host.c
 * on the Linux host build). */

#include <stdio.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ManaPPC-Debug.log next to the application (stderr on the host). Only
   written in MANA_DEBUG_BUILD builds, except ManaLogAlways. */
void ManaLog(const char *format, ...);
void ManaLogAlways(const char *format, ...);

/* Little-endian fields of the game's data files and save games. */
static inline unsigned short ManaReadLE16(const void *source)
{
    const unsigned char *bytes = (const unsigned char *)source;

    return (unsigned short)(bytes[0] | (bytes[1] << 8));
}

static inline unsigned int ManaReadLE32(const void *source)
{
    const unsigned char *bytes = (const unsigned char *)source;

    return (unsigned int)bytes[0] | ((unsigned int)bytes[1] << 8) |
           ((unsigned int)bytes[2] << 16) | ((unsigned int)bytes[3] << 24);
}

static inline void ManaWriteLE16(void *destination, unsigned short value)
{
    unsigned char *bytes = (unsigned char *)destination;

    bytes[0] = (unsigned char)value;
    bytes[1] = (unsigned char)(value >> 8);
}

static inline void ManaWriteLE32(void *destination, unsigned int value)
{
    unsigned char *bytes = (unsigned char *)destination;

    bytes[0] = (unsigned char)value;
    bytes[1] = (unsigned char)(value >> 8);
    bytes[2] = (unsigned char)(value >> 16);
    bytes[3] = (unsigned char)(value >> 24);
}

/* MSVC 6 runtime rand() (LCG, RAND_MAX 0x7fff) and qsort() (not stable;
   equal keys must end up in the order Windows produced). */
int ManaRand(void);
void ManaSrand(unsigned int seed);
void ManaQsort(void *base, size_t count, size_t width,
               int (*compare)(const void *, const void *));

/* fopen with a Windows path, mapped like CreateFileA. */
FILE *ManaFOpen(const char *windowsPath, const char *mode);
/* Size of the file at a Windows path, -1 when it does not exist (the
   game's _access/_stat checks). */
long ManaFileSize(const char *windowsPath);

/* Audio teardown for the shell's shutdown (dsound.cpp, mci_cdaudio.c,
   pcm.c): Sound Manager channels must not outlive the application. */
void ManaDSoundShutdown(void);
void ManaMciShutdown(void);
void ManaPcmClose(void);

/* The switches GetCommandLineA returns after "Chaos.exe" (win32_file.c). */
void ManaSetCommandLine(const char *arguments);

/* Shell (sdl.c / host.c). */
int ManaPlatformInitialize(void);
void ManaPlatformShutdown(void);

#ifdef __cplusplus
}
#endif

#endif
