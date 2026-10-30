// Sound.h - the game's sound manager (DirectSound) and its WAV and file
// helpers. Module names inferred (see Sound.cpp, WaveFile.cpp, File.cpp).
#ifndef MANA_CHAOS_SOUND_H
#define MANA_CHAOS_SOUND_H

#include <stdio.h>
#include <windows.h>
#include <mmsystem.h>
#include <dsound.h>

// ---------------------------------------------------------------------------
// File.cpp: the game's stdio file wrapper (0x00497F30-0x00498720), also
// used for the encrypted CFGs. Layout as in Chaos.exe.

FILE *File_Open(const char *path, const char *mode); // 0x00497CF0

class GameFile
{
public:
    GameFile() : m_pFile(NULL), m_bEncrypted(0) { m_szName[0] = 0; }
    ~GameFile() { Close(); }
    bool Open(const char *path, const char *mode);       // 0x00497F30
    void Close();                                         // 0x00498120
    DWORD Size(char raw);                                 // 0x00498160
    bool Read(void *buffer, int bytes);                   // 0x004982C0
    bool Write(const void *buffer, int bytes);            // 0x004982F0
    // Encrypted CFG files (File.cpp, Cfg/Encrypted): the whole file
    // decoded into buffer (size from CfgFile_DecryptedSize); an undecodable
    // file is copied as it is.
    bool ReadDecrypted(void *buffer, DWORD size);         // 0x00498380
    bool Decode(unsigned char *source, unsigned char *target, DWORD *size, int length); // 0x00498410

    FILE *m_pFile;        // +0x00
    int m_bEncrypted;     // +0x04
    char m_szName[0x100]; // +0x08
};

// ---------------------------------------------------------------------------
// WaveFile.cpp: a WAV file read into memory and parsed with mmio
// (0x005727A0-0x00572CE0). Layout as in Chaos.exe (0x18 bytes + vtable).

class WaveFile
{
public:
    WaveFile();                                           // 0x005727A0
    virtual ~WaveFile();                                  // 0x00572850
    int Open(const char *path);                           // 0x005728D0
    int GetFormat(WAVEFORMATEX *format);                  // 0x00572AB0
    int GetDurationMs(DWORD *milliseconds);               // 0x00572B50
    DWORD GetDataSize();                                  // 0x00572C70
    DWORD ReadData(void **data, DWORD maximum);           // 0x00572CE0

    void *m_pImage;       // +0x04
    DWORD m_nImageSize;   // +0x08
    int m_bResource;      // +0x0C
    MMIOINFO *m_pInfo;    // +0x10
    HMMIO *m_pMmio;       // +0x14
};

// ---------------------------------------------------------------------------
// Sound.cpp: the sound manager (object at 0x0068CE40).

// A loaded sound: a DirectSound buffer, kept in a ring of cache nodes
// (most recently used first). Copies that play at the same time hang off
// m_pDuplicate. 0x28 bytes.
struct SoundNode
{
    IDirectSoundBuffer *m_pBuffer; // +0x00
    int m_nId;                     // +0x04 (-1: empty)
    DWORD m_nBytes;                // +0x08
    int m_nState;                  // +0x0C 0 permanent, 1 normal, 2 temporary/free
    int m_nVolume;                 // +0x10
    int m_nCurrentVolume;          // +0x14
    SoundNode *m_pPrev;            // +0x18
    SoundNode *m_pNext;            // +0x1C
    SoundNode *m_pDuplicate;       // +0x20
    DWORD m_nDurationMs;           // +0x24

    void Reset();                  // 0x00559850
    void Free();                   // 0x005579B0
    int Load(const char *path, int id, int state); // 0x00557A10
    int SetVolume(int volume, int all);            // 0x004EF3E0
    int SetPan(int pan, int all);                  // 0x005599B0
    int Stop(int all, int freeVoices);             // 0x004EF4A0
    int Duplicate(int volume, int pan, int loop, SoundNode **copy); // 0x00559880
};

// A playing sound. 0x20 bytes, in a ring ordered by priority.
struct Voice
{
    Voice *m_pNext;       // +0x00
    Voice *m_pPrev;       // +0x04
    DWORD m_nEndTick;     // +0x08 (-1: looping)
    int m_nPriority;      // +0x0C (the volume; -5000 when free)
    SoundNode *m_pNode;   // +0x10
    SoundNode **m_ppHandle; // +0x14 cleared when the voice ends
    int m_nX, m_nY;       // +0x18 map position (-1: none)
};

struct VoiceList
{
    Voice *m_pVoices;     // +0x00
    Voice *m_pHead;       // +0x04

    void Init();                                  // 0x005591C0
    Voice *Find(int priority);                    // 0x005592C0
    Voice *Steal(Voice *voice);                   // 0x005593F0
    void Release(Voice *voice);                   // 0x005594E0
    void Reprioritize(SoundNode *node, int priority); // 0x00559540
};

// A [Randomised] entry: the sounds one id picks from. 8 bytes.
struct RandomSet
{
    int m_nCount;
    int *m_pIds;

    void Parse(const char *list);                 // 0x00557890
};

#pragma pack(push, 1)
class SoundManager
{
public:
    int Init(HWND hWnd, HINSTANCE hInstance, const char *folder); // 0x00555F20
    int Shutdown();                                              // 0x00556590
    int Start(int level);                                        // 0x00556750
    static const char *ErrorString(HRESULT hr);                  // 0x00556CC0
    int Play(int id, int volume, int pan, SoundNode **handle, int loop, int x, int y); // 0x00556DC0
    int LoadSound(int id, SoundNode **node);                     // 0x005571C0
    int SetVolume(LONG volume);                                  // 0x00557730
    int CreatePrimary();                                         // 0x00557750

    HINSTANCE m_hInstance;          // +0x000
    HWND m_hWnd;                    // +0x004
    IDirectSound *m_pDirectSound;   // +0x008
    IDirectSoundBuffer *m_pPrimary; // +0x00C
    DWORD m_nPrimaryCaps;           // +0x010
    int m_nUnknown14;               // +0x014
    int m_bPrimaryPlaying;          // +0x018
    int m_bEnabled;                 // +0x01C
    char m_szFolder[0x104];         // +0x020
    char m_szIni[0x104];            // +0x124
    int m_nLevel;                   // +0x228
    int m_nPermanent;               // +0x22C
    DWORD m_nPermanentBytes;        // +0x230
    int m_nNodes;                   // +0x234
    int *m_pSoundIds;               // +0x238
    int m_nSounds;                  // +0x23C
    int *m_pRandomIds;              // +0x240
    int m_nRandom;                  // +0x244
    RandomSet *m_pRandomSets;       // +0x248
    int *m_pStates;                 // +0x24C
    SoundNode *m_pCache;            // +0x250 most recently used
    SoundNode *m_pNoSound;          // +0x254 handed out while disabled
    LONG m_nSavedVolume;            // +0x258
    VoiceList m_Voices;             // +0x25C
};
#pragma pack(pop)

// The [Tuning] values of Sounds.ini (object at 0x00634D18).
struct SoundTuning
{
    int m_nUnknown[4];
    int m_nMaxSoundDistance;        // +0x10
    int m_nMaxPanDistance;          // +0x14
    int m_nSoundsInDarkness;        // +0x18
    int m_nSingleSoundDistance;     // +0x1C

    void Load();                    // 0x00557C80
};

extern SoundManager g_SoundManager;     // 0x0068CE40
extern SoundTuning g_SoundTuning;       // 0x00634D18

#endif
