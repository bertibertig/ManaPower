// WaveFile.cpp - a WAV file read into memory and parsed with mmio.
// Reconstructed from Chaos.exe; module name inferred (0x005727A0-
// 0x00572CE0). The fmt chunk is read field by field (little-endian);
// the original copied it as a struct.

#include <string.h>

#include "Chaos.h"
#include "Sound.h"
#include "mana_platform.h"

#define FOURCC_WAVE mmioFOURCC('W', 'A', 'V', 'E')
#define FOURCC_FMT mmioFOURCC('f', 'm', 't', ' ')
#define FOURCC_DATA mmioFOURCC('d', 'a', 't', 'a')

// Chaos.exe 0x005727A0
WaveFile::WaveFile() : m_pImage(NULL), m_nImageSize(0), m_bResource(0), m_pInfo(NULL), m_pMmio(NULL)
{
}

// Chaos.exe 0x00572850
WaveFile::~WaveFile()
{
    if (m_pMmio != NULL) {
        mmioClose(*m_pMmio, 0);
        delete m_pMmio;
        m_pMmio = NULL;
    }
    if (m_pInfo != NULL) {
        delete m_pInfo;
        m_pInfo = NULL;
    }
    if (m_pImage != NULL) {
        HGLOBAL memory = GlobalHandle(m_pImage);
        if (memory != NULL) {
            if (m_bResource) {
                FreeResource(memory);
            } else {
                GlobalUnlock(memory);
                GlobalFree(memory);
            }
            m_pImage = NULL;
            m_nImageSize = 0;
        }
    }
}

// Chaos.exe 0x005728D0: reads the whole file and opens it as an mmio
// memory file. Non-zero on success.
int WaveFile::Open(const char *path)
{
    if (m_pImage != NULL) {
        HGLOBAL memory = GlobalHandle(m_pImage);
        if (memory != NULL) {
            if (!m_bResource) {
                GlobalUnlock(memory);
                GlobalFree(memory);
            } else {
                FreeResource(memory);
            }
            m_pImage = NULL;
            m_nImageSize = 0;
        }
    }
    m_bResource = 0;
    GameFile file;
    if (!file.Open(path, "rb"))
        return 0;
    m_nImageSize = file.Size(0);
    if (m_nImageSize == 0)
        return 0;
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, m_nImageSize);
    if (memory == NULL)
        return 0;
    m_pImage = GlobalLock(memory);
    if (m_pImage == NULL)
        return 0;
    int result = file.Read(m_pImage, (int)m_nImageSize);
    if (result) {
        MMIOINFO *info = new MMIOINFO;
        memset(info, 0, sizeof(*info));
        info->pchBuffer = (HPSTR)m_pImage;
        info->cchBuffer = (LONG)m_nImageSize;
        info->pIOProc = NULL;
        info->fccIOProc = FOURCC_MEM;
        info->adwInfo[0] = 0;
        m_pInfo = info;
        m_pMmio = new HMMIO;
        *m_pMmio = mmioOpenA(NULL, m_pInfo, MMIO_READWRITE);
    }
    return result;
}

// Descends into RIFF WAVE and then into the chunk id.
static bool FindChunk(HMMIO mmio, FOURCC id, MMCKINFO *chunk)
{
    MMCKINFO riff;
    mmioSeek(mmio, 0, 0);
    riff.fccType = FOURCC_WAVE;
    mmioDescend(mmio, &riff, NULL, MMIO_FINDRIFF);
    chunk->ckid = id;
    return mmioDescend(mmio, chunk, &riff, MMIO_FINDCHUNK) == 0;
}

static void ReadFormat(HMMIO mmio, WAVEFORMATEX *format)
{
    unsigned char bytes[0x12];
    memset(bytes, 0, sizeof(bytes));
    MMCKINFO chunk;
    FindChunk(mmio, FOURCC_FMT, &chunk);
    mmioRead(mmio, (HPSTR)bytes, 0x12);
    mmioAscend(mmio, &chunk, 0);
    format->wFormatTag = ManaReadLE16(bytes);
    format->nChannels = ManaReadLE16(bytes + 2);
    format->nSamplesPerSec = ManaReadLE32(bytes + 4);
    format->nAvgBytesPerSec = ManaReadLE32(bytes + 8);
    format->nBlockAlign = ManaReadLE16(bytes + 12);
    format->wBitsPerSample = ManaReadLE16(bytes + 14);
    format->cbSize = ManaReadLE16(bytes + 16);
}

// Chaos.exe 0x00572AB0
int WaveFile::GetFormat(WAVEFORMATEX *format)
{
    if (m_pImage == NULL)
        return 0;
    ReadFormat(*m_pMmio, format);
    return 1;
}

// Chaos.exe 0x00572B50: the data length in milliseconds.
int WaveFile::GetDurationMs(DWORD *milliseconds)
{
    if (m_pImage == NULL)
        return 0;
    WAVEFORMATEX format;
    memset(&format, 0, sizeof(format));
    ReadFormat(*m_pMmio, &format);
    MMCKINFO chunk;
    chunk.cksize = 0;
    if (m_pImage != NULL)
        FindChunk(*m_pMmio, FOURCC_DATA, &chunk);
    *milliseconds = chunk.cksize * 1000 / format.nAvgBytesPerSec;
    return 1;
}

// Chaos.exe 0x00572C70
DWORD WaveFile::GetDataSize()
{
    if (m_pImage == NULL)
        return 0;
    MMCKINFO chunk;
    FindChunk(*m_pMmio, FOURCC_DATA, &chunk);
    return chunk.cksize;
}

// Chaos.exe 0x00572CE0: the sample data into *data (allocated when NULL,
// else at most maximum bytes); returns the bytes read.
DWORD WaveFile::ReadData(void **data, DWORD maximum)
{
    if (m_pImage == NULL)
        return 0;
    MMCKINFO chunk;
    FindChunk(*m_pMmio, FOURCC_DATA, &chunk);
    if (*data == NULL)
        *data = GlobalLock(GlobalAlloc(GMEM_MOVEABLE, chunk.cksize));
    else if (maximum < chunk.cksize)
        chunk.cksize = maximum;
    if (*data != NULL)
        mmioRead(*m_pMmio, (HPSTR)*data, (LONG)chunk.cksize);
    return chunk.cksize;
}
