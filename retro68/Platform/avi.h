#ifndef MANA_AVI_H
#define MANA_AVI_H

/* Mana PPC: a reader for the AVI files of the game's FMV (RIFF AVI with
 * one video and one audio stream and an idx1 index), used by amstream.cpp.
 * All fields are little-endian on disk and read field by field. */

#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    unsigned long offset; /* file offset of the chunk data */
    unsigned long size;
} AviChunk;

typedef struct {
    FILE *file;
    unsigned long microsecondsPerFrame;
    /* Video */
    char videoCodec[5];
    int width, height;
    AviChunk *videoChunks;
    int videoChunkCount;
    /* Audio (PCM) */
    int audioRate, audioChannels, audioBits;
    AviChunk *audioChunks;
    int audioChunkCount;
} AviFile;

/* Opens a Windows path (mapped like CreateFileA); 0 on failure. */
int AviOpen(AviFile *avi, const char *windowsPath);
/* Reads a chunk into buffer (at least chunk->size bytes); 0 on failure. */
int AviRead(AviFile *avi, const AviChunk *chunk, void *buffer);
void AviClose(AviFile *avi);

#ifdef __cplusplus
}
#endif

#endif
