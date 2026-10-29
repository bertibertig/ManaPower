/* Mana PPC: mmio* and Global* (see mmio.h). */

#include <stdlib.h>
#include <string.h>

#include "mmio.h"
#include "mana_platform.h"

typedef struct {
    FILE *file;            /* file I/O, or */
    unsigned char *memory; /* a memory file of size bytes */
    long size;
    long position;
} ManaMmio;

HMMIO mmioOpenA(LPSTR fileName, LPMMIOINFO info, DWORD flags)
{
    ManaMmio *handle = (ManaMmio *)calloc(1, sizeof(ManaMmio));

    if (handle == NULL)
        return NULL;
    if (info != NULL && info->fccIOProc == FOURCC_MEM) {
        handle->memory = (unsigned char *)info->pchBuffer;
        handle->size = info->cchBuffer;
    } else if (fileName != NULL) {
        handle->file = ManaFOpen(fileName, (flags & (MMIO_WRITE | MMIO_READWRITE)) ? "r+b" : "rb");
        if (handle->file == NULL) {
            free(handle);
            if (info)
                info->wErrorRet = 257;
            return NULL;
        }
        fseek(handle->file, 0, SEEK_END);
        handle->size = ftell(handle->file);
    } else {
        free(handle);
        return NULL;
    }
    if (info)
        info->wErrorRet = 0;
    return (HMMIO)handle;
}

MMRESULT mmioClose(HMMIO handle, UINT flags)
{
    ManaMmio *mmio = (ManaMmio *)handle;

    (void)flags;
    if (mmio == NULL)
        return 1;
    if (mmio->file)
        fclose(mmio->file);
    free(mmio);
    return 0;
}

LONG mmioRead(HMMIO handle, HPSTR buffer, LONG count)
{
    ManaMmio *mmio = (ManaMmio *)handle;

    if (mmio == NULL || count < 0)
        return -1;
    if (count > mmio->size - mmio->position)
        count = mmio->size - mmio->position;
    if (count <= 0)
        return 0;
    if (mmio->memory) {
        memcpy(buffer, mmio->memory + mmio->position, (size_t)count);
    } else if (fseek(mmio->file, mmio->position, SEEK_SET) != 0 ||
               fread(buffer, 1, (size_t)count, mmio->file) != (size_t)count) {
        return -1;
    }
    mmio->position += count;
    return count;
}

LONG mmioSeek(HMMIO handle, LONG offset, int origin)
{
    ManaMmio *mmio = (ManaMmio *)handle;
    long position;

    if (mmio == NULL)
        return -1;
    position = origin == 0 ? offset : origin == 1 ? mmio->position + offset : mmio->size + offset;
    if (position < 0)
        return -1;
    mmio->position = position;
    return position;
}

/* Reads the 8-byte chunk header (and the form type of RIFF/LIST). */
static int ReadHeader(ManaMmio *mmio, LPMMCKINFO chunk)
{
    unsigned char header[12];

    if (mmioRead((HMMIO)mmio, (HPSTR)header, 8) != 8)
        return 0;
    chunk->ckid = ManaReadLE32(header);
    chunk->cksize = ManaReadLE32(header + 4);
    chunk->fccType = 0;
    chunk->dwFlags = 0;
    chunk->dwDataOffset = (DWORD)mmio->position;
    if (chunk->ckid == FOURCC_RIFF || chunk->ckid == FOURCC_LIST) {
        if (mmioRead((HMMIO)mmio, (HPSTR)header + 8, 4) != 4)
            return 0;
        chunk->fccType = ManaReadLE32(header + 8);
    }
    return 1;
}

MMRESULT mmioDescend(HMMIO handle, LPMMCKINFO chunk, const MMCKINFO *parent, UINT flags)
{
    ManaMmio *mmio = (ManaMmio *)handle;
    FOURCC wantedId = chunk->ckid, wantedType = chunk->fccType;
    long end = parent ? (long)(parent->dwDataOffset + parent->cksize) : mmio->size;

    for (;;) {
        MMCKINFO found;
        if (mmio->position + 8 > end || !ReadHeader(mmio, &found))
            return MMIOERR_CHUNKNOTFOUND;
        if ((flags & MMIO_FINDCHUNK) ? found.ckid == wantedId
            : (flags & MMIO_FINDRIFF) ? found.ckid == FOURCC_RIFF && found.fccType == wantedType
            : (flags & MMIO_FINDLIST) ? found.ckid == FOURCC_LIST && found.fccType == wantedType
            : 1) {
            *chunk = found;
            return 0;
        }
        mmio->position = (long)found.dwDataOffset + (long)((found.cksize + 1) & ~1UL);
    }
}

MMRESULT mmioAscend(HMMIO handle, LPMMCKINFO chunk, UINT flags)
{
    ManaMmio *mmio = (ManaMmio *)handle;

    (void)flags;
    mmio->position = (long)chunk->dwDataOffset + (long)((chunk->cksize + 1) & ~1UL);
    return 0;
}

HGLOBAL GlobalAlloc(UINT flags, DWORD bytes)
{
    return (flags & GMEM_ZEROINIT) ? calloc(1, bytes ? bytes : 1) : malloc(bytes ? bytes : 1);
}

LPVOID GlobalLock(HGLOBAL memory)
{
    return memory;
}

BOOL GlobalUnlock(HGLOBAL memory)
{
    (void)memory;
    return FALSE;
}

HGLOBAL GlobalFree(HGLOBAL memory)
{
    free(memory);
    return NULL;
}

HGLOBAL GlobalHandle(const void *memory)
{
    return (HGLOBAL)memory;
}

BOOL FreeResource(HGLOBAL resource)
{
    (void)resource;
    return FALSE;
}
