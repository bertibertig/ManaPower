// File.cpp - the game's stdio file wrapper; files missing from the hard
// disk of a standard or minimal installation are looked for on the CD.
// Reconstructed from Chaos.exe; module name inferred (0x00497F30-
// 0x00498720), with the encrypted CFG files of Cfg/Encrypted
// (re/formats/cfg-encrypted.md). Not reconstructed yet: their encoder
// (0x00498320, 0x00498580, method 1 0x004987F0/0x00498990, LZSS
// 0x004992D0 with the tree 0x00498A00-0x00498E40), which Main_Shutdown
// uses to write the plain copies back.

#include <stdlib.h>
#include <string.h>

#include "Chaos.h"
#include "Random.h"
#include "Sound.h"
#include "mana_platform.h"

static FILE *s_pFile;              // 0x0061E40C
static char s_szCdPath[0x100];     // 0x006112F8
static char s_szCaption[0x100];    // 0x0061E410
static char s_szText[0x100];       // 0x0061E510

// Chaos.exe 0x00497F30 (__thiscall)
bool GameFile::Open(const char *path, const char *mode)
{
    if (m_pFile != NULL) {
        fclose(m_pFile);
        m_pFile = NULL;
    }
    m_bEncrypted = 0;
    if (*mode == 'r') {
        s_pFile = ManaFOpen(path, mode);
        if (s_pFile == NULL && g_nInstallType != 0) {
            strcpy(s_szCdPath, g_szCdDrive);
            strcat(s_szCdPath, path);
            for (;;) {
                g_CdPlayer.Stop(1);
                s_pFile = ManaFOpen(s_szCdPath, mode);
                if (s_pFile != NULL)
                    break;
                s_szCaption[0] = 0;
                s_szText[0] = 0;
                strcpy(s_szCaption, Text_Get(9, g_szCommonDialogText));
                strcpy(s_szText, Text_Get(10, g_szCommonDialogText));
                Cursor_Show(0x16);
                ShowCursor(TRUE);
                int answer = MessageBoxA(g_hMainWnd, s_szText, s_szCaption,
                                         MB_RETRYCANCEL | MB_ICONEXCLAMATION | MB_TASKMODAL | MB_SETFOREGROUND);
                ShowCursor(FALSE);
                Cursor_Show(0x10);
                if (answer != IDRETRY || s_pFile != NULL)
                    break;
            }
        }
        m_pFile = s_pFile;
    } else {
        m_pFile = ManaFOpen(path, mode);
    }
    strcpy(m_szName, path);
    return m_pFile != NULL;
}

// Chaos.exe 0x00497CF0 (__fastcall): fopen; a file missing from a
// standard or minimal installation is looked for on the CD (retry box).
FILE *File_Open(const char *path, const char *mode)
{
    s_pFile = ManaFOpen(path, mode);
    if (s_pFile == NULL && g_nInstallType != 0) {
        strcpy(s_szCdPath, g_szCdDrive);
        strcat(s_szCdPath, path);
        for (;;) {
            g_CdPlayer.Stop(1);
            s_pFile = ManaFOpen(s_szCdPath, mode);
            if (s_pFile != NULL)
                break;
            s_szCaption[0] = 0;
            s_szText[0] = 0;
            strcpy(s_szCaption, Text_Get(9, g_szCommonDialogText));
            strcpy(s_szText, Text_Get(10, g_szCommonDialogText));
            Cursor_Show(0x16);
            ShowCursor(TRUE);
            int answer = MessageBoxA(g_hMainWnd, s_szText, s_szCaption,
                                     MB_RETRYCANCEL | MB_ICONEXCLAMATION | MB_TASKMODAL | MB_SETFOREGROUND);
            ShowCursor(FALSE);
            Cursor_Show(0x10);
            if (answer != IDRETRY || s_pFile != NULL)
                break;
        }
    }
    return s_pFile;
}

// Chaos.exe 0x00498120 (__fastcall)
void GameFile::Close()
{
    if (m_pFile != NULL) {
        fclose(m_pFile);
        m_pFile = NULL;
    }
}

// Chaos.exe 0x00498160 (__thiscall): _filelength of the file; the
// decrypted size for an encrypted one unless raw is 1.
DWORD GameFile::Size(char raw)
{
    if (m_bEncrypted && raw != 1)
        return CfgFile_DecryptedSize(this);
    if (m_pFile == NULL)
        return 0;
    long position = ftell(m_pFile);
    fseek(m_pFile, 0, SEEK_END);
    long size = ftell(m_pFile);
    fseek(m_pFile, position, SEEK_SET);
    return (DWORD)size;
}

// Chaos.exe 0x004982C0 (__thiscall)
bool GameFile::Read(void *buffer, int bytes)
{
    return (int)fread(buffer, 1, (size_t)bytes, m_pFile) == bytes;
}

// Chaos.exe 0x004982F0 (__thiscall)
bool GameFile::Write(const void *buffer, int bytes)
{
    return (int)fwrite(buffer, 1, (size_t)bytes, m_pFile) == bytes;
}

// ---------------------------------------------------------------------------
// Encrypted CFG files. A 0x14-byte header of little-endian words: +0 seed,
// +4 decoded size, +8 checksum of the payload, +0xC checksum of the
// decoded data, +0x10 method (0 stored, 1 not reconstructed, 2 LZSS).
// Everything after the seed is XORed with an R250 stream.

// The ring buffer of the LZSS decoder (and encoder).
static unsigned char s_aWindow[0x1000];  // 0x006113F8

// Alternately XOR and add the little-endian words, as the original
// does over its buffers in memory.
static uint32_t Checksum(const unsigned char *data, int bytes)
{
    uint32_t sum = 0;
    int words = bytes / 4; // the original rounds towards zero
    for (int i = 0; i < words; i++, data += 4) {
        uint32_t word = ManaReadLE32(data);
        sum = (i & 1) == 0 ? sum ^ word : sum + word;
    }
    return sum;
}

// Chaos.exe 0x00498720: XORs everything after the seed word with the R250
// stream it seeds (the tail bytes with the low byte); its own inverse.
static bool Cfg_Xor(unsigned char *data, int length)
{
    R250 rng;
    R250_Seed(&rng, 1234567890); // the local object's constructor
    if (length <= 12)
        return false;
    R250_Seed(&rng, ManaReadLE32(data));
    unsigned char *word = data + 4;
    int rest = length - 4;
    for (int i = rest / 4; i > 0; i--, word += 4)
        ManaWriteLE32(word, ManaReadLE32(word) ^ R250_Next(&rng));
    for (int i = rest % 4; i > 0; i--, word++)
        *word ^= (unsigned char)R250_Next(&rng);
    return true;
}

// The bit reader of the LZSS decoder: bits from the high one down.
struct BitInput {
    const unsigned char *m_pData; // +0
    unsigned char m_nMask;        // +4
    int m_nRack;                  // +5 (the byte, sign-extended)

    int Bit()
    {
        unsigned char mask = m_nMask;
        if (mask == 0x80)
            m_nRack = (signed char)*m_pData++;
        m_nMask = (unsigned char)(mask >> 1);
        if (m_nMask == 0)
            m_nMask = 0x80;
        return (m_nRack & mask) != 0;
    }
    unsigned Bits(unsigned top)
    {
        unsigned value = 0;
        for (; top != 0; top >>= 1)
            if (Bit())
                value |= top;
        return value;
    }
};

// Chaos.exe 0x00499150: LZSS with bit input (a 4 KB window starting at 1;
// flag 1: an 8-bit literal; 0: 12-bit position, 0 ends, and a 4-bit
// length of a copy of length + 2 bytes).
static void Cfg_Unpack(BitInput *input, unsigned char *target, int size)
{
    int written = 0;
    unsigned position = 1;
    for (;;) {
        if (input->Bit()) {
            unsigned char c = (unsigned char)input->Bits(0x80);
            *target++ = c;
            written++;
            s_aWindow[position] = c;
            position = (position + 1) & 0xFFF;
        } else {
            unsigned from = input->Bits(0x800);
            if (from == 0)
                return;
            unsigned length = input->Bits(8);
            for (unsigned i = 0; (int)i <= (int)(length + 1); i++) {
                unsigned char c = s_aWindow[(from + i) & 0xFFF];
                *target++ = c;
                if (++written == size)
                    return;
                s_aWindow[position] = c;
                position = (position + 1) & 0xFFF;
            }
        }
        if (written == size)
            return;
    }
}

// Chaos.exe 0x004981A0 (__fastcall): the decoded size when the payload
// checksum holds, else the file's own size; the position is kept.
DWORD CfgFile_DecryptedSize(GameFile *file)
{
    DWORD result = 0;
    if (file->m_pFile == NULL)
        return 0;
    DWORD length = file->Size(1);
    if (length < 0x15)
        return length;
    unsigned char *data = (unsigned char *)malloc(length);
    if (fread(data, 1, length, file->m_pFile) == length) {
        Cfg_Xor(data, (int)length);
        result = length;
        if (Checksum(data + 0x14, (int)(length - 0x14)) == ManaReadLE32(data + 8))
            result = ManaReadLE32(data + 4);
        fseek(file->m_pFile, -(long)length, SEEK_CUR);
    }
    free(data);
    return result;
}

// Chaos.exe 0x00498410 (__thiscall): decodes source (the whole file,
// length bytes) into target; false when the payload checksum or, for a
// complete result, the data checksum fails. Sets m_bEncrypted to the
// result.
bool GameFile::Decode(unsigned char *source, unsigned char *target, DWORD *size, int length)
{
    bool ok = true;
    if (length < 0x15)
        return false;
    Cfg_Xor(source, length);
    DWORD decoded = ManaReadLE32(source + 4);
    if (Checksum(source + 0x14, length - 0x14) != ManaReadLE32(source + 8)) {
        Cfg_Xor(source, length);
        return false;
    }
    switch (ManaReadLE32(source + 0x10)) {
    case 0:
        memcpy(target, source + 0x14, decoded);
        break;
    case 1:
        ManaLog("unported: CFG method 1 (Chaos.exe 0x00498990): %s", m_szName);
        ok = false;
        break;
    case 2: {
        BitInput input = {source + 0x14, 0x80, 0};
        memset(s_aWindow, 0, sizeof(s_aWindow));
        Cfg_Unpack(&input, target, (int)*size);
        ok = true;
        break;
    }
    }
    if (decoded == *size && Checksum(target, (int)decoded) != ManaReadLE32(source + 0xC))
        ok = false;
    m_bEncrypted = ok;
    return ok;
}

// Chaos.exe 0x00498380 (__thiscall)
bool GameFile::ReadDecrypted(void *buffer, DWORD size)
{
    DWORD length = Size(1);
    bool ok = true;
    unsigned char *data = (unsigned char *)malloc(length * 2);
    if (fread(data, 1, length, m_pFile) == length) {
        if (!Decode(data, (unsigned char *)buffer, &size, (int)length))
            memcpy(buffer, data, size);
    } else {
        ok = false;
    }
    free(data);
    return ok;
}
