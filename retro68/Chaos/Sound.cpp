// Sound.cpp - the sound manager: Sounds\Sounds.ini lists every sound by
// id; [Randomised] ids pick one of several sounds; "<n> Load Permanent" /
// "<n> Load Temporary" sections name what level n keeps loaded. Loaded
// sounds live in a ring of cache nodes (about 1 MB in all, the least
// valuable one is replaced), and playing sounds take voices ordered by
// volume (MaxSimultaneousSounds of them). Reconstructed from Chaos.exe;
// module name inferred (0x00555060-0x00559CD0). Reconstructed so far:
// set-up, level loading, the cache, playing, volume and shutdown; the
// positional functions (0x00555060-0x00555E10, 0x00557D00-0x00558DD0,
// 0x00559680-0x00559CD0) follow with their callers.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Chaos.h"
#include "Sound.h"
#include "mana_platform.h"

SoundManager g_SoundManager;            // 0x0068CE40
SoundTuning g_SoundTuning = {{0, 0, 0, 0}, 60, 20, -65, 5}; // 0x00634D18

static IDirectSound *s_pDirectSound;    // 0x006D2420
static SoundManager *s_pSoundManager = &g_SoundManager; // 0x006D2424
static int s_nMaxSimultaneousSounds = 12; // 0x005CD058

#define SOUND_E_FAIL ((HRESULT)0x80004005L)

static int CompareIds(const void *a, const void *b) // 0x00557880
{
    return *(const int *)a - *(const int *)b;
}

static bool SoundsActive()
{
    return s_pSoundManager->m_bEnabled && s_pSoundManager->m_bPrimaryPlaying;
}

static bool BufferPlaying(IDirectSoundBuffer *buffer)
{
    DWORD status = 0;
    return buffer->GetStatus(&status) != DS_OK || (status & DSBSTATUS_PLAYING);
}

// ---------------------------------------------------------------------------
// Cache nodes

// Chaos.exe 0x00559850
void SoundNode::Reset()
{
    m_pBuffer = NULL;
    m_nId = -1;
    m_nBytes = 0;
    m_nState = 2;
    m_nVolume = 99;
    m_nCurrentVolume = 99;
    m_pDuplicate = NULL;
    m_nDurationMs = 0;
}

static SoundNode *NewNode()
{
    SoundNode *node = new SoundNode;
    node->m_pNext = NULL;
    node->m_pPrev = NULL;
    node->Reset();
    return node;
}

// Chaos.exe 0x005579B0: releases the buffer and every duplicate.
void SoundNode::Free()
{
    SoundNode *duplicate = m_pDuplicate;
    if (duplicate != NULL) {
        duplicate->Free();
        delete duplicate;
        m_pDuplicate = NULL;
    }
    if (m_pBuffer != NULL) {
        m_pBuffer->Release();
        Reset();
    }
}

// Chaos.exe 0x00557A10: loads the WAV into a new static buffer.
int SoundNode::Load(const char *path, int id, int state)
{
    Free();
    WaveFile wave;
    if (!wave.Open(path)) {
        MessageBoxA(NULL, path, "Sound Manager Load Error !", MB_ICONEXCLAMATION | MB_TOPMOST);
        return SOUND_E_FAIL;
    }
    WAVEFORMATEX format;
    memset(&format, 0, sizeof(format));
    DWORD bytes = wave.GetDataSize();
    wave.GetFormat(&format);
    format.cbSize = 0;
    DSBUFFERDESC desc;
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DSBCAPS_STATIC | DSBCAPS_CTRLPAN | DSBCAPS_CTRLVOLUME | DSBCAPS_CTRLFREQUENCY; // 0xEA
    desc.dwBufferBytes = bytes;
    desc.dwReserved = 0;
    desc.lpwfxFormat = &format;
    void *audio;
    HRESULT hr = s_pDirectSound->CreateSoundBuffer(&desc, &m_pBuffer, NULL);
    if (hr == DS_OK && (hr = m_pBuffer->Lock(0, bytes, &audio, &bytes, NULL, NULL, 0)) == DS_OK) {
        bytes = wave.ReadData(&audio, bytes);
        hr = m_pBuffer->Unlock(audio, bytes, NULL, 0);
        if (hr == DS_OK) {
            DWORD duration = 0;
            wave.GetDurationMs(&duration);
            m_nBytes = bytes;
            m_nId = id;
            m_nState = state;
            m_nDurationMs = duration;
            return 0;
        }
    }
    m_pBuffer->Release();
    m_pBuffer = NULL;
    return hr;
}

// Chaos.exe 0x004EF3E0 (__thiscall, module of its caller): the volume of
// the node (and its duplicates); the voice priority follows it.
int SoundNode::SetVolume(int volume, int all)
{
    if (m_nCurrentVolume == volume)
        return 0;
    m_nVolume = volume;
    m_nCurrentVolume = volume;
    if (!SoundsActive())
        return 0;
    HRESULT hr = m_pBuffer->SetVolume(volume);
    if (hr != DS_OK)
        return hr;
    if (volume != 0)
        s_pSoundManager->m_Voices.Reprioritize(this, volume);
    if (all) {
        for (SoundNode *copy = m_pDuplicate; copy != NULL; copy = copy->m_pDuplicate) {
            hr = copy->SetVolume(volume, 1);
            if (hr != DS_OK)
                return hr;
            if (volume != 0)
                s_pSoundManager->m_Voices.Reprioritize(copy, volume);
        }
    }
    return 0;
}

// Chaos.exe 0x005599B0
int SoundNode::SetPan(int pan, int all)
{
    if (!SoundsActive())
        return 0;
    HRESULT hr = m_pBuffer->SetPan(pan);
    if (hr != DS_OK)
        return hr;
    if (all) {
        for (SoundNode *copy = m_pDuplicate; copy != NULL; copy = copy->m_pDuplicate) {
            hr = copy->SetPan(pan, 0);
            if (hr != DS_OK)
                return hr;
        }
    }
    return 0;
}

static Voice *FindVoiceOf(SoundNode *node)
{
    Voice *head = s_pSoundManager->m_Voices.m_pHead;
    Voice *voice = head;
    while (voice->m_pNode != node) {
        voice = voice->m_pNext;
        if (voice == head)
            return NULL;
    }
    return voice;
}

// Chaos.exe 0x004EF4A0: stops the node (and its duplicates), rewinding
// it; with freeVoices the voices are released too.
int SoundNode::Stop(int all, int freeVoices)
{
    if (!SoundsActive())
        return 0;
    HRESULT hr;
    if (m_pBuffer != NULL && BufferPlaying(m_pBuffer)) {
        hr = m_pBuffer->Stop();
        if (freeVoices)
            s_pSoundManager->m_Voices.Release(FindVoiceOf(this));
        if (hr != DS_OK)
            return hr;
        hr = m_pBuffer->SetCurrentPosition(0);
        if (hr != DS_OK)
            return hr;
    }
    if (all) {
        for (SoundNode *copy = m_pDuplicate; copy != NULL; copy = copy->m_pDuplicate) {
            hr = copy->Stop(0, 1);
            if (freeVoices)
                s_pSoundManager->m_Voices.Release(FindVoiceOf(copy));
            if (hr != DS_OK)
                return hr;
        }
    }
    return 0;
}

// Chaos.exe 0x00559880: plays a copy of the node's buffer (the original
// is still playing) and appends it to the duplicate chain.
int SoundNode::Duplicate(int volume, int pan, int loop, SoundNode **copy)
{
    IDirectSoundBuffer *buffer;
    HRESULT hr = s_pDirectSound->DuplicateSoundBuffer(m_pBuffer, &buffer);
    if (hr != DS_OK)
        return hr;
    SoundNode *created = NewNode();
    created->m_pBuffer = buffer;
    hr = created->SetVolume(volume, 0);
    if (hr == 0 && (hr = created->SetPan(pan, 0)) == 0)
        hr = created->m_pBuffer->Play(0, 0, loop != 0 ? DSBPLAY_LOOPING : 0);
    created->m_nId = m_nId;
    created->m_nBytes = m_nBytes;
    created->m_nState = m_nState;
    created->m_nDurationMs = m_nDurationMs;
    SoundNode *last = this;
    while (last->m_pDuplicate != NULL)
        last = last->m_pDuplicate;
    last->m_pDuplicate = created;
    m_nVolume = volume;
    if (copy != NULL)
        *copy = created;
    return hr;
}

// ---------------------------------------------------------------------------
// Voices

static void ClearVoice(Voice *voice)
{
    if (voice->m_ppHandle != NULL)
        *voice->m_ppHandle = NULL;
    voice->m_nEndTick = 0;
    voice->m_nPriority = -5000;
    voice->m_pNode = NULL;
    voice->m_ppHandle = NULL;
    voice->m_nY = -1;
    voice->m_nX = -1;
}

// Unlinks voice and puts it at the end of the ring (head->m_pPrev).
static void MoveToEnd(VoiceList *list, Voice *voice)
{
    Voice *head = list->m_pHead, *last = head->m_pPrev;
    if (voice == head) {
        list->m_pHead = head->m_pNext;
    } else if (voice != last) {
        voice->m_pPrev->m_pNext = voice->m_pNext;
        voice->m_pNext->m_pPrev = voice->m_pPrev;
        voice->m_pPrev = last;
        voice->m_pNext = head;
        last->m_pNext = voice;
        head->m_pPrev = voice;
    }
}

// Chaos.exe 0x005591C0: MaxSimultaneousSounds free voices in a ring.
void VoiceList::Init()
{
    if (m_pVoices != NULL)
        delete[] m_pVoices;
    int count = s_nMaxSimultaneousSounds;
    Voice *voices = new Voice[count];
    for (int i = 0; i < count; i++) {
        voices[i].m_pNext = voices[i].m_pPrev = NULL;
        voices[i].m_nEndTick = 0;
        voices[i].m_nPriority = -5000;
        voices[i].m_pNode = NULL;
        voices[i].m_ppHandle = NULL;
        voices[i].m_nY = voices[i].m_nX = -1;
    }
    m_pVoices = voices;
    m_pHead = voices;
    for (int i = 0; i < count; i++) {
        voices[i].m_pNext = &voices[(i + 1) % count];
        voices[i].m_pPrev = &voices[(i + count - 1) % count];
    }
}

// Chaos.exe 0x005594E0
void VoiceList::Release(Voice *voice)
{
    MoveToEnd(this, voice);
    ClearVoice(voice);
}

// Chaos.exe 0x005593F0: takes the last (lowest priority) voice, stopping
// what it plays.
Voice *VoiceList::Steal(Voice *voice)
{
    Voice *last = m_pHead->m_pPrev;
    if (voice == m_pHead) {
        m_pHead = last;
        voice = last;
    } else if (voice != last) {
        Voice *before = voice->m_pPrev;
        last->m_pPrev->m_pNext = last->m_pNext;
        last->m_pNext->m_pPrev = last->m_pPrev;
        last->m_pPrev = before;
        last->m_pNext = voice;
        before->m_pNext = last;
        voice->m_pPrev = last;
        voice = last;
    }
    if (voice->m_pNode != NULL) {
        if ((voice->m_nEndTick == (DWORD)-1 || GetTickCount() < voice->m_nEndTick) && SoundsActive() &&
            voice->m_pNode->m_pBuffer != NULL) {
            IDirectSoundBuffer *buffer = voice->m_pNode->m_pBuffer;
            if (BufferPlaying(buffer) && buffer->Stop() == DS_OK)
                buffer->SetCurrentPosition(0);
        }
        if (voice->m_ppHandle != NULL)
            *voice->m_ppHandle = NULL;
    }
    voice->m_nEndTick = 0;
    voice->m_nPriority = -5000;
    voice->m_pNode = NULL;
    voice->m_ppHandle = NULL;
    voice->m_nY = -1;
    voice->m_nX = -1;
    return voice;
}

// Chaos.exe 0x005592C0: a free voice (finished ones are freed on the
// way), or the first one quieter than priority, stolen; NULL when all are
// louder.
Voice *VoiceList::Find(int priority)
{
    Voice *voice = m_pHead;
    for (;;) {
        for (;;) {
            if (voice->m_pNode == NULL)
                return voice;
            if (voice->m_nEndTick == (DWORD)-1 || GetTickCount() < voice->m_nEndTick)
                break;
            Voice *next = voice->m_pNext;
            bool last = voice == m_pHead->m_pPrev;
            MoveToEnd(this, voice);
            ClearVoice(voice);
            if (last)
                return voice;
            voice = next;
        }
        if (voice->m_nPriority < priority)
            return Steal(voice);
        voice = voice->m_pNext;
        if (voice == m_pHead)
            return NULL;
    }
}

// Chaos.exe 0x00559540: moves the node's voice to its place for the new
// priority (the ring is ordered loudest first).
void VoiceList::Reprioritize(SoundNode *node, int priority)
{
    Voice *head = m_pHead;
    Voice *voice = head;
    while (voice->m_pNode != node) {
        voice = voice->m_pNext;
        if (voice == head)
            return;
    }
    int old = voice->m_nPriority;
    if (old == priority)
        return;
    if (priority < old) {
        Voice *next = voice->m_pNext;
        for (Voice *after = next; after != head; after = after->m_pNext) {
            if (after->m_nPriority <= old) {
                if (after->m_pPrev != voice) {
                    if (head == voice)
                        m_pHead = next;
                    Voice *before = after->m_pPrev;
                    voice->m_pPrev->m_pNext = voice->m_pNext;
                    voice->m_pNext->m_pPrev = voice->m_pPrev;
                    voice->m_pPrev = before;
                    voice->m_pNext = after;
                    before->m_pNext = voice;
                    after->m_pPrev = voice;
                }
                voice->m_nPriority = priority;
                return;
            }
        }
        Voice *last = head->m_pPrev;
        if (last != voice) {
            if (head == voice) {
                m_pHead = next;
            } else {
                voice->m_pPrev->m_pNext = next;
                voice->m_pNext->m_pPrev = voice->m_pPrev;
                voice->m_pPrev = last;
                voice->m_pNext = head;
                last->m_pNext = voice;
                head->m_pPrev = voice;
            }
        }
    } else {
        Voice *last = head->m_pPrev;
        Voice *before = voice->m_pPrev;
        for (Voice *ahead = before; ahead != last; ahead = ahead->m_pPrev) {
            if (old <= ahead->m_nPriority) {
                Voice *following = ahead->m_pNext;
                if (following != voice) {
                    before->m_pNext = voice->m_pNext;
                    voice->m_pNext->m_pPrev = voice->m_pPrev;
                    voice->m_pPrev = ahead;
                    voice->m_pNext = following;
                    ahead->m_pNext = voice;
                    following->m_pPrev = voice;
                }
                voice->m_nPriority = priority;
                return;
            }
        }
        if (head != voice) {
            if (last != voice) {
                before->m_pNext = voice->m_pNext;
                voice->m_pNext->m_pPrev = voice->m_pPrev;
                voice->m_pPrev = last;
                voice->m_pNext = head;
                last->m_pNext = voice;
                head->m_pPrev = voice;
            }
            m_pHead = voice;
        }
    }
    voice->m_nPriority = priority;
}

// ---------------------------------------------------------------------------
// Randomised sets

// Chaos.exe 0x00557890: "12,13" -> the ids 12 and 13.
void RandomSet::Parse(const char *list)
{
    char copy[0x100];
    if (m_pIds != NULL) {
        delete[] m_pIds;
        m_pIds = NULL;
        m_nCount = 0;
    }
    strcpy(copy, list);
    for (char *token = strtok(copy, ","); token != NULL; token = strtok(NULL, ",")) {
        if (atoi(token) > 0)
            m_nCount++;
    }
    if (m_nCount == 0)
        return;
    m_pIds = new int[m_nCount];
    strcpy(copy, list);
    int index = 0;
    for (char *token = strtok(copy, ","); token != NULL; token = strtok(NULL, ",")) {
        int id = atoi(token);
        if (id > 0)
            m_pIds[index++] = id;
    }
}

// ---------------------------------------------------------------------------
// The manager

// Reads the ids of a profile section: lines "<id>=..." with 1-6 digit
// keys, comments skipped. Returns false on a malformed key.
static bool CountIds(const char *section, DWORD length, int *count)
{
    *count = 0;
    for (DWORD offset = 0; offset < length; offset += (DWORD)strlen(section + offset) + 1) {
        const char *line = section + offset;
        if (*line == ';')
            continue;
        const char *equals = strchr(line, '=');
        int keyLength = (int)(equals - line);
        if (keyLength < 1 || keyLength > 6)
            return false;
        char key[8];
        strncpy(key, line, (size_t)keyLength);
        key[keyLength] = 0;
        if (atoi(key) > 0)
            (*count)++;
    }
    return true;
}

static void CollectIds(const char *section, DWORD length, int *ids, int *count)
{
    int *next = ids;
    for (DWORD offset = 0; offset < length; offset += (DWORD)strlen(section + offset) + 1) {
        const char *line = section + offset;
        if (*line == ';')
            continue;
        const char *equals = strchr(line, '=');
        char key[8];
        size_t keyLength = (size_t)(equals - line);
        strncpy(key, line, keyLength);
        key[keyLength] = 0;
        int id = atoi(key);
        // _lfind over the whole (zero-filled) array
        bool known = false;
        for (int i = 0; i < *count && !known; i++)
            known = ids[i] == id;
        if (id > 0 && !known)
            *next++ = id;
    }
    ManaQsort(ids, (size_t)*count, sizeof(int), CompareIds);
}

// Chaos.exe 0x00555F20 (this 0x0068CE40): reads Sounds.ini, creates
// DirectSound, the primary buffer and the voices. 0 on success.
int SoundManager::Init(HWND hWnd, HINSTANCE hInstance, const char *folder)
{
    m_hInstance = hInstance;
    m_hWnd = hWnd;
    strcpy(m_szFolder, folder);
    strcpy(m_szIni, folder);
    strcat(m_szIni, "\\Sounds.ini");
    if (ManaFileSize(m_szIni) < 0) // _access(m_szIni, 0) == -1
        return SOUND_E_FAIL;
    char *section = new char[0x4000];
    DWORD length = GetPrivateProfileSectionA("Sounds", section, 0x4000, m_szIni);
    if (length == 0 || length == 0x3FFE || !CountIds(section, length, &m_nSounds) || m_nSounds == 0) {
        delete[] section;
        return SOUND_E_FAIL;
    }
    m_pSoundIds = new int[m_nSounds];
    memset(m_pSoundIds, 0, (size_t)m_nSounds * sizeof(int));
    m_pStates = new int[m_nSounds];
    CollectIds(section, length, m_pSoundIds, &m_nSounds);

    length = GetPrivateProfileSectionA("Randomised", section, 0x4000, m_szIni);
    if (length != 0x3FFE) {
        if (!CountIds(section, length, &m_nRandom)) {
            delete[] section;
            return SOUND_E_FAIL;
        }
        if (m_nRandom != 0) {
            m_pRandomIds = new int[m_nRandom];
            memset(m_pRandomIds, 0, (size_t)m_nRandom * sizeof(int));
            m_pRandomSets = new RandomSet[m_nRandom];
            for (int i = 0; i < m_nRandom; i++) {
                m_pRandomSets[i].m_nCount = 0;
                m_pRandomSets[i].m_pIds = NULL;
            }
            CollectIds(section, length, m_pRandomIds, &m_nRandom);
            for (int i = 0; i < m_nRandom; i++) {
                char key[16], value[0x100];
                sprintf(key, "%d", m_pRandomIds[i]);
                if (GetPrivateProfileStringA("Randomised", key, "", value, 0x100, m_szIni))
                    m_pRandomSets[i].Parse(value);
            }
        }
    }
    delete[] section;

    HRESULT hr = DirectSoundCreate(NULL, &m_pDirectSound, NULL);
    if (hr == DS_OK) {
        m_bEnabled = 1;
        hr = m_pDirectSound->SetCooperativeLevel(m_hWnd, DSSCL_PRIORITY);
        if (hr == DS_OK) {
            m_nUnknown14 = 0;
            m_pPrimary = NULL;
            hr = CreatePrimary();
            if (hr == DS_OK && m_bEnabled)
                hr = m_pPrimary->GetVolume(&m_nSavedVolume);
            if (hr == DS_OK && m_bEnabled && !m_bPrimaryPlaying) {
                hr = m_pPrimary->Play(0, 0, DSBPLAY_LOOPING);
                if (hr == DS_OK)
                    m_bPrimaryPlaying = 1;
            }
            if (hr == DS_OK) {
                s_pDirectSound = m_pDirectSound;
                s_nMaxSimultaneousSounds = (int)GetPrivateProfileIntA("Optimisation", "MaxSimultaneousSounds",
                                                                      s_nMaxSimultaneousSounds, m_szIni);
                m_Voices.Init();
                return 0;
            }
        }
        Shutdown();
        m_bEnabled = 0;
    }
    delete[] m_pStates;
    m_pStates = NULL;
    delete[] m_pSoundIds;
    m_pSoundIds = NULL;
    return hr;
}

// Chaos.exe 0x00557750: the primary buffer in 22 kHz 16-bit, stereo if
// the hardware has it.
int SoundManager::CreatePrimary()
{
    DSBUFFERDESC desc;
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DSBCAPS_PRIMARYBUFFER | DSBCAPS_CTRLVOLUME;
    desc.dwBufferBytes = 0;
    desc.dwReserved = 0;
    desc.lpwfxFormat = NULL;
    HRESULT hr = m_pDirectSound->CreateSoundBuffer(&desc, &m_pPrimary, NULL);
    if (hr != DS_OK)
        return hr;
    DSCAPS caps;
    memset(&caps, 0, sizeof(caps));
    caps.dwSize = 0x60;
    hr = m_pDirectSound->GetCaps(&caps);
    if (hr != DS_OK)
        return hr;
    WAVEFORMATEX format;
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = (WORD)(((caps.dwFlags & 2) != 0) + 1);
    format.nSamplesPerSec = 22050;
    format.nAvgBytesPerSec = 88200;
    format.nBlockAlign = 4;
    format.wBitsPerSample = 16;
    format.cbSize = 0;
    hr = m_pPrimary->SetFormat(&format);
    if (hr == DS_OK) {
        DSBCAPS bufferCaps;
        bufferCaps.dwSize = sizeof(bufferCaps);
        m_pPrimary->GetCaps(&bufferCaps);
        m_nPrimaryCaps = bufferCaps.dwSize;
        m_pDirectSound->Compact();
    }
    return hr;
}

// Frees the ring of cache nodes.
static void FreeCache(SoundManager *manager)
{
    SoundNode *node = manager->m_pCache;
    if (node == NULL)
        return;
    SoundNode *first = node->m_pPrev;
    if (first == NULL) {
        if (node->m_pDuplicate != NULL) {
            node->m_pDuplicate->Free();
            node->m_pDuplicate = NULL;
        }
        if (node->m_pBuffer != NULL) {
            node->m_pBuffer->Release();
            node->m_pBuffer = NULL;
            node->Reset();
        }
        delete node;
    } else {
        SoundNode *current = first;
        do {
            SoundNode *next = current->m_pPrev;
            current->Free();
            delete current;
            current = next;
        } while (current != first);
    }
    manager->m_pCache = NULL;
}

// Chaos.exe 0x00556590: stops every voice, releases all buffers and
// DirectSound.
int SoundManager::Shutdown()
{
    if (!m_bEnabled)
        return 0;
    m_pPrimary->SetVolume(m_nSavedVolume);
    if (m_bEnabled && m_bPrimaryPlaying) {
        Voice *voice = m_Voices.m_pHead;
        do {
            if (voice->m_pNode != NULL) {
                if (voice->m_nEndTick == (DWORD)-1 || GetTickCount() < voice->m_nEndTick)
                    voice->m_pNode->Stop(0, 0);
                if (voice->m_ppHandle != NULL)
                    *voice->m_ppHandle = NULL;
            }
            voice->m_nEndTick = 0;
            voice->m_nPriority = -5000;
            voice->m_pNode = NULL;
            voice->m_ppHandle = NULL;
            voice->m_nY = -1;
            voice->m_nX = -1;
            voice = voice->m_pNext;
        } while (voice != m_Voices.m_pHead);
        m_bPrimaryPlaying = 0;
        m_pPrimary->Stop();
    }
    FreeCache(this);
    s_pDirectSound = NULL;
    if (m_pDirectSound != NULL) {
        m_pDirectSound->Release();
        m_pDirectSound = NULL;
    }
    delete[] m_pStates;
    m_pStates = NULL;
    delete[] m_pSoundIds;
    m_pSoundIds = NULL;
    delete[] m_pRandomIds;
    m_pRandomIds = NULL;
    if (m_pRandomSets != NULL) {
        for (int i = 0; i < m_nRandom; i++)
            delete[] m_pRandomSets[i].m_pIds;
        delete[] m_pRandomSets;
        m_pRandomSets = NULL;
    }
    m_bEnabled = 0;
    return 0;
}

// The file name of a sound: [Sounds] <id>='<name>'. A trailing comment
// is cut at the closing quote (the quote itself stays, as in the
// original).
static bool SoundPath(SoundManager *manager, int id, char *path)
{
    char key[16], name[0x105];
    sprintf(key, "%d", id);
    if (!GetPrivateProfileStringA("Sounds", key, "", name + 1, 0x104, manager->m_szIni))
        return false;
    char *cursor = name;
    while (cursor[1] != 0) {
        cursor++;
        if (*cursor == ';') {
            while (cursor[-1] != '\'')
                cursor--;
            *cursor = 0;
            break;
        }
    }
    strcpy(path, manager->m_szFolder);
    strcat(path, "\\");
    strcat(path, name + 1);
    strcat(path, ".wav");
    return true;
}

// Chaos.exe 0x00556750: the sounds of a level: "<level> Load Permanent"
// (loaded now, kept) and "<level> Load Temporary"; the cache gets the
// remaining memory of 1 MB in 46 KB nodes.
int SoundManager::Start(int level)
{
    if (!m_bEnabled)
        return 0;
    FreeCache(this);
    m_nLevel = level;
    for (int i = 0; i < m_nSounds; i++)
        m_pStates[i] = 1;
    char *section = new char[0x4000];
    m_nPermanent = 0;
    for (int kind = 0; kind <= 2; kind += 2) {
        char name[0x20];
        sprintf(name, "%d%s", level, kind ? " Load Temporary" : " Load Permanent");
        DWORD length = GetPrivateProfileSectionA(name, section, 0x4000, m_szIni);
        if (length == 0x3FFE) {
            delete[] section;
            return SOUND_E_FAIL;
        }
        for (DWORD offset = 0; offset < length; offset += (DWORD)strlen(section + offset) + 1) {
            const char *line = section + offset;
            if (*line == ';')
                continue;
            int lineLength = (int)strlen(line);
            if (lineLength < 1 || lineLength > 6) {
                delete[] section;
                return SOUND_E_FAIL;
            }
            int id = atoi(line);
            int *found = (int *)bsearch(&id, m_pSoundIds, (size_t)m_nSounds, sizeof(int), CompareIds);
            if (found != NULL) {
                m_pStates[found - m_pSoundIds] = kind;
                if (kind == 0)
                    m_nPermanent++;
            }
        }
    }
    delete[] section;

    m_nPermanentBytes = 0;
    for (int i = 0; i < m_nSounds; i++) {
        char path[0x208];
        long size;
        // _stat(path) == 0: st_size
        if (m_pStates[i] == 0 && SoundPath(this, m_pSoundIds[i], path) && (size = ManaFileSize(path)) >= 0)
            m_nPermanentBytes += (DWORD)size;
    }
    m_nNodes = (int)((0x100000UL - m_nPermanentBytes) / 0xB400 + (DWORD)m_nPermanent);
    SoundNode *first = NewNode(), *last = first;
    m_pCache = first;
    for (int i = 1; i < m_nNodes; i++) {
        SoundNode *node = NewNode();
        last->m_pNext = node;
        node->m_pPrev = last;
        last = node;
    }
    last->m_pNext = m_pCache;
    m_pCache->m_pPrev = last;
    for (int i = 0; i < m_nSounds; i++) {
        if (m_pStates[i] == 0) {
            int hr = LoadSound(m_pSoundIds[i], NULL);
            if (hr != 0)
                return hr;
        }
    }
    return 0;
}

// Moves node to the front of the cache ring (most recently used).
static void MakeMostRecent(SoundManager *manager, SoundNode *node)
{
    if (manager->m_pCache == node)
        return;
    if (manager->m_pCache->m_nId != node->m_nId) {
        node->m_pPrev->m_pNext = node->m_pNext;
        node->m_pNext->m_pPrev = node->m_pPrev;
        node->m_pPrev = manager->m_pCache->m_pPrev;
        node->m_pNext = manager->m_pCache;
        node->m_pPrev->m_pNext = node;
        manager->m_pCache->m_pPrev = node;
    }
    manager->m_pCache = node;
}

// Chaos.exe 0x005571C0: makes sure the sound is loaded (a [Randomised]
// id loads all of its sounds) and returns its cache node. A node is
// reused by cost: its distance from the front, its volume and its size;
// permanent and playing nodes are never replaced.
int SoundManager::LoadSound(int id, SoundNode **result)
{
    if (!m_bEnabled || !m_bPrimaryPlaying) {
        if (result != NULL)
            *result = m_pNoSound;
        return 0;
    }
    int *randomId = (int *)bsearch(&id, m_pRandomIds, (size_t)m_nRandom, sizeof(int), CompareIds);
    if (randomId != NULL) {
        RandomSet &set = m_pRandomSets[randomId - m_pRandomIds];
        for (int i = 0; i < set.m_nCount; i++) {
            if (LoadSound(set.m_pIds[i], NULL) != 0)
                return SOUND_E_FAIL;
        }
        return 0;
    }
    int *soundId = (int *)bsearch(&id, m_pSoundIds, (size_t)m_nSounds, sizeof(int), CompareIds);
    if (soundId == NULL)
        return SOUND_E_FAIL;
    int index = (int)(soundId - m_pSoundIds);

    // Already loaded and intact?
    SoundNode *node = m_pCache;
    bool loaded = false;
    for (;;) {
        if (node->m_nId == id) {
            DWORD status;
            if (node->m_pBuffer->GetStatus(&status) == DS_OK) {
                if (status & DSBSTATUS_BUFFERLOST)
                    node->m_nState = 2;
                else
                    loaded = true;
            }
            break;
        }
        node = node->m_pNext;
        if (node == m_pCache)
            break;
    }
    if (loaded)
        return 0;

    // The cheapest node to replace, from the back of the ring.
    long cheapest = 999999;
    SoundNode *victim = NULL;
    long step = (long)(240000UL / (unsigned long)(m_nNodes - m_nPermanent));
    long position = 1;
    SoundNode *start = m_pCache->m_pPrev;
    node = start;
    do {
        if (node->m_nState != 0) {
            bool busy = false;
            if (node->m_pBuffer != NULL) {
                busy = BufferPlaying(node->m_pBuffer);
                for (SoundNode *copy = node->m_pDuplicate; !busy && copy != NULL; copy = copy->m_pDuplicate)
                    busy = copy->m_pBuffer != NULL && BufferPlaying(copy->m_pBuffer);
            }
            if (!busy) {
                if (node->m_nState == 2) {
                    victim = node;
                    break;
                }
                long cost = step * position + (5000 - node->m_nVolume) * 0x12 + (long)node->m_nBytes;
                if (cost < cheapest) {
                    victim = node;
                    cheapest = cost;
                }
            }
        }
        node = node->m_pPrev;
        position++;
    } while (node != start);
    if (victim == NULL)
        return SOUND_E_FAIL;
    char path[0x208];
    if (!SoundPath(this, id, path))
        return SOUND_E_FAIL;
    int hr = victim->Load(path, id, m_pStates[index]);
    if (hr == 0) {
        MakeMostRecent(this, victim);
        if (result != NULL)
            *result = victim;
    }
    return hr;
}

// Chaos.exe 0x00556DC0: plays sound id (a [Randomised] id picks one of its
// sounds) at volume and pan; loop plays until stopped. A sound that is
// already playing plays again as a duplicate. 0 on success.
int SoundManager::Play(int id, int volume, int pan, SoundNode **handle, int loop, int x, int y)
{
    if (!m_bEnabled || !m_bPrimaryPlaying) {
        if (handle != NULL)
            *handle = m_pNoSound;
        return 0;
    }
    Voice *voice = m_Voices.Find(volume);
    if (voice == NULL)
        return 0;
    int *randomId = (int *)bsearch(&id, m_pRandomIds, (size_t)m_nRandom, sizeof(int), CompareIds);
    if (randomId != NULL) {
        RandomSet &set = m_pRandomSets[randomId - m_pRandomIds];
        id = set.m_pIds[(int)((R250_Next(&g_Random) & 0x7FFFFFFF) % (unsigned)set.m_nCount)];
    }
    if (bsearch(&id, m_pSoundIds, (size_t)m_nSounds, sizeof(int), CompareIds) == NULL)
        id = 0x19A; // the sound for missing ones

    SoundNode *node = m_pCache;
    bool loaded = false;
    for (;;) {
        if (node->m_nId == id) {
            DWORD status;
            if (node->m_pBuffer->GetStatus(&status) == DS_OK) {
                if (status & DSBSTATUS_BUFFERLOST)
                    node->m_nState = 2;
                else
                    loaded = true;
            }
            break;
        }
        node = node->m_pNext;
        if (node == m_pCache)
            break;
    }
    int hr = 0;
    if (!loaded) {
        hr = LoadSound(id, &node);
        if (hr != 0)
            return hr;
    }
    if (node->m_pBuffer != NULL && BufferPlaying(node->m_pBuffer)) {
        SoundNode *copy;
        hr = node->Duplicate(volume, pan, loop, &copy);
        if (hr != 0)
            return hr;
        voice->m_pNode = copy;
        voice->m_ppHandle = handle;
        voice->m_nEndTick = loop == 0 ? GetTickCount() + copy->m_nDurationMs : (DWORD)-1;
        voice->m_nPriority = copy->m_nCurrentVolume;
        voice->m_nX = x;
        voice->m_nY = y;
        if (handle != NULL)
            *handle = copy;
    } else {
        hr = node->SetVolume(volume, 0);
        if (hr == 0 && (hr = node->SetPan(pan, 0)) == 0)
            hr = node->m_pBuffer->Play(0, 0, loop != 0 ? DSBPLAY_LOOPING : 0);
        if (hr == 0) {
            voice->m_pNode = node;
            voice->m_ppHandle = handle;
            voice->m_nEndTick = loop == 0 ? GetTickCount() + node->m_nDurationMs : (DWORD)-1;
            voice->m_nPriority = node->m_nCurrentVolume;
            voice->m_nX = x;
            voice->m_nY = y;
            SoundNode *returned = node;
            // The duplicates move to the cache ring in the node's place.
            if (node->m_pDuplicate != NULL) {
                SoundNode *last = node->m_pDuplicate;
                while (last->m_pDuplicate != NULL)
                    last = last->m_pDuplicate;
                SoundNode *original = node;
                last->m_pDuplicate = original;
                node = original->m_pDuplicate;
                original->m_pDuplicate = NULL;
                node->m_nVolume = volume;
                node->m_pPrev = original->m_pPrev;
                node->m_pNext = original->m_pNext;
                node->m_pPrev->m_pNext = node;
                node->m_pNext->m_pPrev = node;
                returned = original;
            }
            if (handle != NULL)
                *handle = returned;
        }
    }
    MakeMostRecent(this, node);
    return hr;
}

// Chaos.exe 0x00557730: the primary (effects) volume.
int SoundManager::SetVolume(LONG volume)
{
    if (!m_bEnabled)
        return 0;
    return m_pPrimary->SetVolume(volume);
}

// Chaos.exe 0x00556CC0
const char *SoundManager::ErrorString(HRESULT hr)
{
    switch ((unsigned)hr) {
    case 0x8878000AU: return "The request failed because resources, such\nas a priority level, were already in use\nby another caller.";
    case 0x8878001EU: return "The control (volume, pan, and so forth) requested\nby the caller is not available.";
    case 0x88780032U: return "This function is not valid for the\ncurrent state of this object.";
    case 0x88780046U: return "The caller does not have the priority level\nrequired for the function to succeed.";
    case 0x80070057U: return "An invalid parameter was passed to\nthe returning function.";
    case 0x80040110U: return "The object does not support aggregation.";
    case 0x80004001U: return "The function called is not supported at this time.";
    case 0x80004005U: return "An undetermined error occurred inside\nthe DirectSound subsystem.";
    case 0x8007000EU: return "The DirectSound subsystem could not allocate\nsufficient memory to complete the caller's\nrequest.";
    case 0x88780096U: return "The buffer memory has been lost and must be restored.";
    case 0x88780064U: return "The specified wave format is not supported.";
    case 0x88780078U: return "No sound driver is available for use.";
    case 0x88780082U: return "The object is already initialized.";
    case 0x887800A0U: return "This value is obsolete and is not used.";
    case 0x887800AAU: return "The IDirectSound::Initialize method has not been\ncalled or has not been called successfully\nbefore other methods were called.";
    case 0: return "False error condition: check code !";
    }
    return "Undefined Error !";
}

// Chaos.exe 0x00557C80 (this 0x00634D18): [Tuning] of Sounds.ini.
void SoundTuning::Load()
{
    if (!g_SoundManager.m_bEnabled)
        return;
    const char *ini = g_SoundManager.m_szIni;
    m_nMaxSoundDistance = (int)GetPrivateProfileIntA("Tuning", "MaxSoundDistance", 60, ini);
    m_nMaxPanDistance = (int)GetPrivateProfileIntA("Tuning", "MaxPanDistance", 20, ini);
    m_nSoundsInDarkness = (int)GetPrivateProfileIntA("Tuning", "SoundsInDarkness", m_nSoundsInDarkness, ini);
    m_nSingleSoundDistance = (int)GetPrivateProfileIntA("Tuning", "SingleSoundDistance", m_nSingleSoundDistance, ini);
}
