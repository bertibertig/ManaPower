/* Mana PPC: AVI reader (see avi.h). */

#include <stdlib.h>
#include <string.h>

#include "avi.h"
#include "mana_platform.h"

static int ReadAt(FILE *file, unsigned long offset, void *buffer, unsigned long size)
{
    return fseek(file, (long)offset, SEEK_SET) == 0 && fread(buffer, 1, size, file) == size;
}

/* Walks the chunks in [start, end); handles hdrl/strl lists and records
   movi's position. stream is the index of the strl being read. */
static int ParseList(AviFile *avi, unsigned long start, unsigned long end, int *stream, int types[2],
                     unsigned long *movi)
{
    unsigned char header[12];
    unsigned long offset = start;

    while (offset + 8 <= end && ReadAt(avi->file, offset, header, 12)) {
        unsigned long size = ManaReadLE32(header + 4);
        unsigned long data = offset + 8;

        if (memcmp(header, "LIST", 4) == 0) {
            if (memcmp(header + 8, "movi", 4) == 0) {
                *movi = data;
            } else {
                if (memcmp(header + 8, "strl", 4) == 0)
                    ++*stream;
                if (!ParseList(avi, data + 4, data + size, stream, types, movi))
                    return 0;
            }
        } else if (memcmp(header, "avih", 4) == 0) {
            unsigned char avih[4];
            if (!ReadAt(avi->file, data, avih, 4))
                return 0;
            avi->microsecondsPerFrame = ManaReadLE32(avih);
        } else if (memcmp(header, "strh", 4) == 0 && *stream >= 0 && *stream < 2) {
            unsigned char strh[8];
            if (!ReadAt(avi->file, data, strh, 8))
                return 0;
            types[*stream] = memcmp(strh, "vids", 4) == 0 ? 1 : memcmp(strh, "auds", 4) == 0 ? 2 : 0;
        } else if (memcmp(header, "strf", 4) == 0 && *stream >= 0 && *stream < 2) {
            unsigned char strf[20];
            if (!ReadAt(avi->file, data, strf, 20))
                return 0;
            if (types[*stream] == 1) {
                /* BITMAPINFOHEADER */
                avi->width = (int)ManaReadLE32(strf + 4);
                avi->height = (int)ManaReadLE32(strf + 8);
                memcpy(avi->videoCodec, strf + 16, 4);
                avi->videoCodec[4] = 0;
            } else if (types[*stream] == 2) {
                /* WAVEFORMATEX */
                if (ManaReadLE16(strf) != 1)
                    ManaLog("avi: audio is not PCM");
                avi->audioChannels = ManaReadLE16(strf + 2);
                avi->audioRate = (int)ManaReadLE32(strf + 4);
                avi->audioBits = ManaReadLE16(strf + 14);
            }
        }
        offset = data + ((size + 1) & ~1UL);
    }
    return 1;
}

int AviOpen(AviFile *avi, const char *windowsPath)
{
    unsigned char riff[12], chunk[8];
    unsigned long fileEnd, offset, movi = 0;
    int stream = -1, types[2] = {0, 0};

    memset(avi, 0, sizeof(*avi));
    avi->file = ManaFOpen(windowsPath, "rb");
    if (avi->file == NULL)
        return 0;
    /* Unbuffered: newlib's buffered fread fills a 1 KB buffer per read
       call, 300 ms for a 256 KB window on the PowerBook; unbuffered it
       reads straight into the window. */
    setvbuf(avi->file, NULL, _IONBF, 0);
    fseek(avi->file, 0, SEEK_END);
    avi->fileSize = (unsigned long)ftell(avi->file);
    if (!ReadAt(avi->file, 0, riff, 12) || memcmp(riff, "RIFF", 4) != 0 || memcmp(riff + 8, "AVI ", 4) != 0)
        goto bad;
    fileEnd = 8 + ManaReadLE32(riff + 4);
    if (!ParseList(avi, 12, fileEnd, &stream, types, &movi) || movi == 0)
        goto bad;
    /* idx1 follows movi at the top level. */
    for (offset = 12; offset + 8 <= fileEnd && ReadAt(avi->file, offset, chunk, 8);
         offset += 8 + ((ManaReadLE32(chunk + 4) + 1) & ~1UL)) {
        unsigned long size = ManaReadLE32(chunk + 4), count, index;
        unsigned char *entries;
        /* idx1 offsets count from the 'movi' fourcc, or are absolute. */
        unsigned long base;

        if (memcmp(chunk, "idx1", 4) != 0)
            continue;
        count = size / 16;
        entries = (unsigned char *)malloc(size ? size : 1);
        avi->videoChunks = (AviChunk *)calloc(count + 1, sizeof(AviChunk));
        avi->audioChunks = (AviChunk *)calloc(count + 1, sizeof(AviChunk));
        if (entries == NULL || avi->videoChunks == NULL || avi->audioChunks == NULL ||
            !ReadAt(avi->file, offset + 8, entries, size)) {
            free(entries);
            goto bad;
        }
        base = count && ManaReadLE32(entries + 8) >= movi ? 0 : movi;
        for (index = 0; index < count; ++index) {
            const unsigned char *entry = entries + index * 16;
            int number = (entry[0] - '0') * 10 + (entry[1] - '0');
            AviChunk item;

            if (number < 0 || number > 1)
                continue;
            item.offset = base + ManaReadLE32(entry + 8) + 8;
            item.size = ManaReadLE32(entry + 12);
            if (types[number] == 1)
                avi->videoChunks[avi->videoChunkCount++] = item;
            else if (types[number] == 2 && item.size)
                avi->audioChunks[avi->audioChunkCount++] = item;
        }
        free(entries);
        break;
    }
    if (avi->videoChunks == NULL)
        goto bad;
    ManaLog("avi: %s %dx%d %s, %d frames at %lu us, audio %d Hz %d ch %d bit (%d chunks)", windowsPath,
            avi->width, avi->height, avi->videoCodec, avi->videoChunkCount, avi->microsecondsPerFrame,
            avi->audioRate, avi->audioChannels, avi->audioBits, avi->audioChunkCount);
    return 1;
bad:
    ManaLog("avi: %s: unsupported or damaged AVI", windowsPath);
    AviClose(avi);
    return 0;
}

/* Chunks are served from two windows of the file (least recently used one
   replaced). The movie player reads the video chunks in order and the
   audio up to seconds ahead; read one by one, the two streams made the
   disk seek back and forth for every frame (20-40 ms per read on the
   PowerBook). With a window each, both streams read sequentially. */
#define AVI_WINDOW (256 * 1024UL)

int AviRead(AviFile *avi, const AviChunk *chunk, void *buffer)
{
    AviWindow *window;
    int index;

    ++avi->reads;
    for (index = 0; index < 2; ++index) {
        window = &avi->windows[index];
        if (window->data && chunk->offset >= window->offset &&
            chunk->offset + chunk->size <= window->offset + window->size) {
            memcpy(buffer, window->data + (chunk->offset - window->offset), chunk->size);
            window->used = avi->reads;
            return 1;
        }
    }
    if (chunk->size > AVI_WINDOW)
        return ReadAt(avi->file, chunk->offset, buffer, chunk->size);
    window = avi->windows[0].used <= avi->windows[1].used ? &avi->windows[0] : &avi->windows[1];
    if (window->data == NULL && (window->data = (unsigned char *)malloc(AVI_WINDOW)) == NULL)
        return ReadAt(avi->file, chunk->offset, buffer, chunk->size);
    window->offset = chunk->offset;
    window->size = avi->fileSize - chunk->offset < AVI_WINDOW ? avi->fileSize - chunk->offset : AVI_WINDOW;
    window->used = avi->reads;
    if (window->size < chunk->size || !ReadAt(avi->file, window->offset, window->data, window->size)) {
        window->size = 0;
        return 0;
    }
    memcpy(buffer, window->data, chunk->size);
    return 1;
}

void AviClose(AviFile *avi)
{
    if (avi->file)
        fclose(avi->file);
    free(avi->windows[0].data);
    free(avi->windows[1].data);
    free(avi->videoChunks);
    free(avi->audioChunks);
    memset(avi, 0, sizeof(*avi));
}
