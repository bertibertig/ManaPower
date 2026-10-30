// Mana PPC: DirectShow multimedia streaming (AMStream) for the game's
// movies (see amstream.h). One file is played at a time: the AVI is read
// with avi.c, the IV41 video decoded with FFmpeg's Indeo 4 decoder
// (third_party/indeo4), converted from YUV 4:1:0 to the RGB565/555 sample
// surface, and the PCM audio fed to ManaPcm*. Update() returns each frame
// at its time from SetState(STREAMSTATE_RUN) on, as the synchronous
// IDirectDrawStreamSample::Update did; a decoder error keeps the last
// picture (Intel's codec repeated it as well).

#include <stdlib.h>
#include <string.h>

#include "amstream.h"
#include "avi.h"
#include "indeo4_api.h"
#include "mana_platform.h"
#include "mana_prof.h"

const CLSID CLSID_AMMultiMediaStream = {0x49C47CE5, 0x9BA4, 0x11D0, {0x82, 0x12, 0x00, 0xC0, 0x4F, 0xC3, 0x2C, 0x45}};
const IID IID_IAMMultiMediaStream = {0xBEBE595C, 0x9A6F, 0x11D0, {0x8F, 0xDE, 0x00, 0xC0, 0x4F, 0xD9, 0x18, 0x9D}};
const IID IID_IDirectDrawMediaStream = {0xF4104FCE, 0x9A70, 0x11D0, {0x8F, 0xDE, 0x00, 0xC0, 0x4F, 0xD9, 0x18, 0x9D}};
const MSPID MSPID_PrimaryVideo = {0xA35FF56A, 0x9FDA, 0x11D0, {0x8F, 0xDF, 0x00, 0xC0, 0x4F, 0xD9, 0x18, 0x9D}};
const MSPID MSPID_PrimaryAudio = {0xA35FF56B, 0x9FDA, 0x11D0, {0x8F, 0xDF, 0x00, 0xC0, 0x4F, 0xD9, 0x18, 0x9D}};

static bool SameGUID(const GUID *a, const GUID &b)
{
    return a != NULL && memcmp(a, &b, sizeof(GUID)) == 0;
}

// ---------------------------------------------------------------------------
// YUV 4:1:0 -> RGB565 or RGB555 (ITU-R BT.601, video range)

static int s_aY[256], s_aRV[256], s_aGU[256], s_aGV[256], s_aBU[256];
static unsigned char s_aClamp[1024];
static bool s_bTables;

static void InitTables()
{
    if (s_bTables)
        return;
    for (int i = 0; i < 256; i++) {
        s_aY[i] = (i - 16) * 76309 >> 16;     // 1.164
        s_aRV[i] = (i - 128) * 104597 >> 16;  // 1.596
        s_aGU[i] = (i - 128) * 25675 >> 16;   // 0.392
        s_aGV[i] = (i - 128) * 53279 >> 16;   // 0.813
        s_aBU[i] = (i - 128) * 132201 >> 16;  // 2.017
    }
    for (int i = 0; i < 1024; i++) {
        int value = i - 384;
        s_aClamp[i] = (unsigned char)(value < 0 ? 0 : value > 255 ? 255 : value);
    }
    s_bTables = true;
}

static void ConvertRow(const unsigned char *luma, const unsigned char *cb, const unsigned char *cr, int width,
                       unsigned short *to)
{
    const unsigned char *clamp = s_aClamp + 384;
    int redShift = ManaDDrawIsRGB555() ? 10 : 11, greenShift = ManaDDrawIsRGB555() ? 3 : 2;
    for (int x = 0; x < width; x += 4) {
        int u = cb[x >> 2], v = cr[x >> 2];
        int rv = s_aRV[v], g = s_aGU[u] + s_aGV[v], bu = s_aBU[u];
        int end = width - x < 4 ? width - x : 4;
        for (int i = 0; i < end; i++) {
            int l = s_aY[luma[x + i]];
            to[x + i] = (unsigned short)((clamp[l + rv] >> 3) << redShift | (clamp[l - g] >> greenShift) << 5 |
                                         clamp[l + bu] >> 3);
        }
    }
}

static void ConvertFrame(const unsigned char *const planes[3], const int pitches[3], int width, int height,
                         unsigned char *pixels, long pitch)
{
    for (int y = 0; y < height; y++)
        ConvertRow(planes[0] + y * pitches[0], planes[1] + (y >> 2) * pitches[1], planes[2] + (y >> 2) * pitches[2],
                   width, (unsigned short *)(pixels + y * pitch));
}

// The locked sample surface the decoder's luma rows are converted into
// while it recomposes them (indeo4_set_row_output): the Y plane of the
// Haar-coded movies never goes to memory.
struct RowTarget {
    unsigned char *pixels;
    long pitch;
    int width, height;
};

static void ConvertRows(void *user, int y, const uint8_t *row0, const uint8_t *row1, const uint8_t *cb,
                        const uint8_t *cr, int width)
{
    const RowTarget *target = (const RowTarget *)user;
    if (width > target->width)
        width = target->width;
    if (y < target->height)
        ConvertRow(row0, cb, cr, width, (unsigned short *)(target->pixels + y * target->pitch));
    if (y + 1 < target->height)
        ConvertRow(row1, cb, cr, width, (unsigned short *)(target->pixels + (y + 1) * target->pitch));
}

// ---------------------------------------------------------------------------

class MultiMediaStream;

template <class Interface> class RefCounted : public Interface
{
public:
    RefCounted() : m_nRefs(1) {}
    virtual ~RefCounted() {}
    ULONG AddRef() { return ++m_nRefs; }
    ULONG Release()
    {
        ULONG refs = --m_nRefs;
        if (refs == 0)
            delete this;
        return refs;
    }
    ULONG m_nRefs;
};

class Sample : public RefCounted<IDirectDrawStreamSample>
{
public:
    Sample(MultiMediaStream *owner, IDirectDrawSurface *surface, const RECT &rect);
    ~Sample();
    HRESULT QueryInterface(REFIID, void **object) { *object = NULL; return E_NOINTERFACE; }
    HRESULT GetMediaStream(IMediaStream **stream) { *stream = NULL; return E_FAIL; }
    HRESULT GetSampleTimes(long long *, long long *, long long *) { return E_FAIL; }
    HRESULT SetSampleTimes(const long long *, const long long *) { return E_FAIL; }
    HRESULT Update(DWORD flags, HANDLE event, void *apc, DWORD apcData);
    HRESULT CompletionStatus(DWORD, DWORD) { return S_OK; }
    HRESULT GetSurface(IDirectDrawSurface **surface, RECT *clipRect)
    {
        if (surface) {
            *surface = m_pSurface;
            m_pSurface->AddRef();
        }
        if (clipRect)
            *clipRect = m_Rect;
        return S_OK;
    }
    HRESULT SetRect(const RECT *rect) { m_Rect = *rect; return S_OK; }

    MultiMediaStream *m_pOwner;
    IDirectDrawSurface *m_pSurface;
    RECT m_Rect;
};

class VideoStream : public RefCounted<IDirectDrawMediaStream>
{
public:
    VideoStream(MultiMediaStream *owner, IDirectDraw *directDraw) : m_pOwner(owner), m_pDirectDraw(directDraw) {}
    HRESULT QueryInterface(REFIID iid, void **object)
    {
        if (SameGUID(iid, IID_IDirectDrawMediaStream)) {
            AddRef();
            *object = static_cast<IDirectDrawMediaStream *>(this);
            return S_OK;
        }
        *object = NULL;
        return E_NOINTERFACE;
    }
    HRESULT GetMultiMediaStream(IMultiMediaStream **stream);
    HRESULT GetInformation(MSPID *purposeId, DWORD *type)
    {
        if (purposeId)
            *purposeId = MSPID_PrimaryVideo;
        if (type)
            *type = STREAMTYPE_READ;
        return S_OK;
    }
    HRESULT SetSameFormat(IMediaStream *, DWORD) { return E_FAIL; }
    HRESULT AllocateSample(DWORD, IStreamSample **sample) { *sample = NULL; return E_FAIL; }
    HRESULT CreateSharedSample(IStreamSample *, DWORD, IStreamSample **sample) { *sample = NULL; return E_FAIL; }
    HRESULT SendEndOfStream(DWORD) { return E_FAIL; }
    HRESULT GetFormat(LPDDSURFACEDESC, IDirectDrawPalette **, LPDDSURFACEDESC, DWORD *) { return E_FAIL; }
    HRESULT SetFormat(const DDSURFACEDESC *, IDirectDrawPalette *) { return E_FAIL; }
    HRESULT GetDirectDraw(IDirectDraw **directDraw)
    {
        *directDraw = m_pDirectDraw;
        if (m_pDirectDraw)
            m_pDirectDraw->AddRef();
        return S_OK;
    }
    HRESULT SetDirectDraw(IDirectDraw *directDraw) { m_pDirectDraw = directDraw; return S_OK; }
    HRESULT CreateSample(IDirectDrawSurface *surface, const RECT *rect, DWORD flags, IDirectDrawStreamSample **sample);
    HRESULT GetTimePerFrame(long long *frameTime);

    MultiMediaStream *m_pOwner;
    IDirectDraw *m_pDirectDraw;
};

// The default audio renderer: only its presence matters to the game.
class AudioStream : public RefCounted<IMediaStream>
{
public:
    HRESULT QueryInterface(REFIID, void **object) { *object = NULL; return E_NOINTERFACE; }
    HRESULT GetMultiMediaStream(IMultiMediaStream **stream) { *stream = NULL; return E_FAIL; }
    HRESULT GetInformation(MSPID *purposeId, DWORD *type)
    {
        if (purposeId)
            *purposeId = MSPID_PrimaryAudio;
        if (type)
            *type = STREAMTYPE_READ;
        return S_OK;
    }
    HRESULT SetSameFormat(IMediaStream *, DWORD) { return E_FAIL; }
    HRESULT AllocateSample(DWORD, IStreamSample **sample) { *sample = NULL; return E_FAIL; }
    HRESULT CreateSharedSample(IStreamSample *, DWORD, IStreamSample **sample) { *sample = NULL; return E_FAIL; }
    HRESULT SendEndOfStream(DWORD) { return E_FAIL; }
};

class MultiMediaStream : public RefCounted<IAMMultiMediaStream>
{
public:
    MultiMediaStream()
        : m_pVideo(NULL), m_pAudio(NULL), m_bOpen(false), m_bRunning(false), m_pDecoder(NULL), m_pChunk(NULL),
          m_nChunkSize(0), m_nNextFrame(0), m_nNextAudio(0), m_nShown(0), m_nSkipped(0), m_bAudio(false), m_bHaveFrame(false)
    {
        memset(&m_Avi, 0, sizeof(m_Avi));
    }
    ~MultiMediaStream()
    {
        Close();
        if (m_pVideo)
            m_pVideo->Release();
        if (m_pAudio)
            m_pAudio->Release();
    }

    HRESULT QueryInterface(REFIID iid, void **object)
    {
        if (SameGUID(iid, IID_IAMMultiMediaStream)) {
            AddRef();
            *object = static_cast<IAMMultiMediaStream *>(this);
            return S_OK;
        }
        *object = NULL;
        return E_NOINTERFACE;
    }
    HRESULT GetInformation(DWORD *flags, DWORD *streamType)
    {
        if (flags)
            *flags = 0;
        if (streamType)
            *streamType = STREAMTYPE_READ;
        return S_OK;
    }
    HRESULT GetMediaStream(REFMSPID purposeId, IMediaStream **stream)
    {
        IMediaStream *found = NULL;
        if (SameGUID(purposeId, MSPID_PrimaryVideo))
            found = m_pVideo;
        else if (SameGUID(purposeId, MSPID_PrimaryAudio))
            found = m_pAudio;
        *stream = found;
        if (found == NULL)
            return E_NOINTERFACE;
        found->AddRef();
        return S_OK;
    }
    HRESULT EnumMediaStreams(long, IMediaStream **stream) { *stream = NULL; return S_FALSE; }
    HRESULT GetState(DWORD *state) { *state = m_bRunning ? STREAMSTATE_RUN : STREAMSTATE_STOP; return S_OK; }
    HRESULT SetState(DWORD state)
    {
        if (state == STREAMSTATE_RUN && !m_bRunning) {
            m_bRunning = true;
            m_nStartTick = GetTickCount();
            if (m_Avi.audioChunkCount > 0 && m_Avi.audioBits == 16 && m_pAudio != NULL)
                m_bAudio = ManaPcmOpen(m_Avi.audioRate, m_Avi.audioChannels) != 0;
            FeedAudio();
        } else if (state == STREAMSTATE_STOP) {
            Stop();
        }
        return S_OK;
    }
    HRESULT GetTime(long long *time) { *time = 0; return E_FAIL; }
    HRESULT GetDuration(long long *duration)
    {
        *duration = (long long)m_Avi.videoChunkCount * m_Avi.microsecondsPerFrame * 10;
        return S_OK;
    }
    HRESULT Seek(long long) { return E_FAIL; }
    HRESULT GetEndOfStreamEventHandle(HANDLE *event) { *event = NULL; return E_FAIL; }
    HRESULT Initialize(DWORD streamType, DWORD, IUnknown *graph)
    {
        return streamType == STREAMTYPE_READ && graph == NULL ? S_OK : E_FAIL;
    }
    HRESULT GetFilterGraph(IUnknown **graph) { *graph = NULL; return E_FAIL; }
    HRESULT GetFilter(IUnknown **filter) { *filter = NULL; return E_FAIL; }
    HRESULT AddMediaStream(IUnknown *streamObject, const MSPID *purposeId, DWORD flags, IMediaStream **stream)
    {
        IMediaStream *added;
        if (SameGUID(purposeId, MSPID_PrimaryVideo) && m_pVideo == NULL)
            added = m_pVideo = new VideoStream(this, (IDirectDraw *)streamObject);
        else if (SameGUID(purposeId, MSPID_PrimaryAudio) && m_pAudio == NULL && (flags & AMMSF_ADDDEFAULTRENDERER))
            added = m_pAudio = new AudioStream;
        else
            return E_FAIL;
        if (stream) {
            added->AddRef();
            *stream = added;
        }
        return S_OK;
    }
    HRESULT OpenFile(LPCWSTR fileName, DWORD)
    {
        char path[MAX_PATH];
        int i;
        for (i = 0; fileName[i] && i < MAX_PATH - 1; i++)
            path[i] = fileName[i] < 256 ? (char)fileName[i] : '?';
        path[i] = 0;
        if (!AviOpen(&m_Avi, path))
            return E_FAIL;
        if (strcmp(m_Avi.videoCodec, "IV41") != 0 && strcmp(m_Avi.videoCodec, "iv41") != 0) {
            ManaLog("amstream: %s: video %s not supported", path, m_Avi.videoCodec);
            AviClose(&m_Avi);
            return E_FAIL;
        }
        m_pDecoder = indeo4_open();
        if (m_pDecoder == NULL) {
            AviClose(&m_Avi);
            return E_FAIL;
        }
        InitTables();
        m_bOpen = true;
        return S_OK;
    }
    HRESULT OpenMoniker(void *, void *, DWORD) { return E_FAIL; }
    HRESULT Render(DWORD) { return E_FAIL; }

    void Stop()
    {
        if (m_bAudio)
            ManaPcmClose();
        m_bAudio = false;
        m_bRunning = false;
    }

    void Close()
    {
        Stop();
        if (m_bOpen) {
            ManaLog("amstream: %d of %d frames read, %d shown, %d skipped late, %lu ms", m_nNextFrame,
                    m_Avi.videoChunkCount, m_nShown, m_nSkipped, (unsigned long)(GetTickCount() - m_nStartTick));
            indeo4_close(m_pDecoder);
            AviClose(&m_Avi);
        }
        m_pDecoder = NULL;
        m_bOpen = false;
        free(m_pChunk);
        m_pChunk = NULL;
        m_nChunkSize = 0;
    }

    bool ReadChunk(const AviChunk &chunk)
    {
        if ((long)chunk.size > m_nChunkSize) {
            free(m_pChunk);
            m_nChunkSize = (long)chunk.size;
            m_pChunk = (unsigned char *)malloc((size_t)m_nChunkSize);
            if (m_pChunk == NULL) {
                m_nChunkSize = 0;
                return false;
            }
        }
        MANA_PROF_BEGIN(MANA_PROF_FILE);
        bool ok = chunk.size == 0 || AviRead(&m_Avi, &chunk, m_pChunk);
        MANA_PROF_END(MANA_PROF_FILE);
        return ok;
    }

    // Hands the audio chunks to the sound output as far as it takes them.
    void FeedAudio()
    {
        MANA_PROF_BEGIN(MANA_PROF_AUDIO);
        while (m_bAudio && m_nNextAudio < m_Avi.audioChunkCount) {
            const AviChunk &chunk = m_Avi.audioChunks[m_nNextAudio];
            if (!ReadChunk(chunk) || !ManaPcmQueue(m_pChunk, chunk.size))
                break;
            m_nNextAudio++;
        }
        MANA_PROF_END(MANA_PROF_AUDIO);
    }

    // The next frame into surface, at its time.
    HRESULT NextFrame(IDirectDrawSurface *surface)
    {
        MANA_PROF_BEGIN(MANA_PROF_MOVIE);
        HRESULT hr = DecodeNextFrame(surface);
        MANA_PROF_END(MANA_PROF_MOVIE);
        return hr;
    }

    // Decodes frames until one is due to be shown and converts that one.
    // A frame that starts more than one period late is decoded (the stream
    // needs it) but skipped, so the picture catches up without the game
    // copying and presenting an unchanged sample for it; when decoding
    // alone is too slow, every 200 ms one is shown anyway.
    HRESULT DecodeNextFrame(IDirectDrawSurface *surface)
    {
        if (!m_bOpen || !m_bRunning)
            return E_FAIL;
        const unsigned char *planes[3];
        int pitches[3], width, height;
        for (;;) {
            if (m_nNextFrame >= m_Avi.videoChunkCount)
                return MS_S_ENDOFSTREAM;
            DWORD due = m_nStartTick + (DWORD)((unsigned long long)m_nNextFrame * m_Avi.microsecondsPerFrame / 1000);
            MANA_PROF_BEGIN(MANA_PROF_IDLE);
            while ((long)(GetTickCount() - due) < 0)
                FeedAudio();
            MANA_PROF_END(MANA_PROF_IDLE);
            FeedAudio();
            bool late = m_bHaveFrame &&
                        (long)(GetTickCount() - due) > (long)(m_Avi.microsecondsPerFrame / 1000) &&
                        GetTickCount() - m_nLastShown < 200;
            const AviChunk &chunk = m_Avi.videoChunks[m_nNextFrame++];
            if (chunk.size == 0 || !ReadChunk(chunk))
                return S_OK;
            if (late) {
                MANA_PROF_BEGIN(MANA_PROF_DECODE);
                int decoded = indeo4_decode(m_pDecoder, m_pChunk, (int)chunk.size, 1, planes, pitches, &width, &height);
                MANA_PROF_END(MANA_PROF_DECODE);
                if (decoded <= 0)
                    return S_OK;
                m_nSkipped++;
                continue;
            }
            // Shown: the luma rows go straight into the locked surface.
            DDSURFACEDESC desc;
            memset(&desc, 0, sizeof(desc));
            desc.dwSize = sizeof(desc);
            if (surface->Lock(NULL, &desc, DDLOCK_WAIT, NULL) != DD_OK)
                return S_OK;
            RowTarget target = {(unsigned char *)desc.lpSurface, desc.lPitch, (int)desc.dwWidth, (int)desc.dwHeight};
            indeo4_set_row_output(m_pDecoder, ConvertRows, &target);
            MANA_PROF_BEGIN(MANA_PROF_DECODE);
            int decoded = indeo4_decode(m_pDecoder, m_pChunk, (int)chunk.size, 0, planes, pitches, &width, &height);
            MANA_PROF_END(MANA_PROF_DECODE);
            indeo4_set_row_output(m_pDecoder, NULL, NULL);
            if (decoded > 0 && planes[0] != NULL) {
                // Not Haar-coded: the planes are complete, convert them.
                if ((int)desc.dwWidth < width)
                    width = (int)desc.dwWidth;
                if ((int)desc.dwHeight < height)
                    height = (int)desc.dwHeight;
                MANA_PROF_BEGIN(MANA_PROF_VIDEO);
                ConvertFrame(planes, pitches, width, height, (unsigned char *)desc.lpSurface, desc.lPitch);
                MANA_PROF_END(MANA_PROF_VIDEO);
            }
            surface->Unlock(desc.lpSurface);
            if (decoded <= 0)
                return S_OK;
            m_bHaveFrame = true;
            m_nShown++;
            m_nLastShown = GetTickCount();
            return S_OK;
        }
    }

    VideoStream *m_pVideo;
    AudioStream *m_pAudio;
    bool m_bOpen, m_bRunning;
    AviFile m_Avi;
    Indeo4 *m_pDecoder;
    unsigned char *m_pChunk;
    long m_nChunkSize;
    int m_nNextFrame, m_nNextAudio, m_nShown, m_nSkipped;
    bool m_bAudio, m_bHaveFrame;
    DWORD m_nStartTick, m_nLastShown;
};

HRESULT VideoStream::GetMultiMediaStream(IMultiMediaStream **stream)
{
    *stream = m_pOwner;
    m_pOwner->AddRef();
    return S_OK;
}

HRESULT VideoStream::GetTimePerFrame(long long *frameTime)
{
    *frameTime = (long long)m_pOwner->m_Avi.microsecondsPerFrame * 10;
    return S_OK;
}

// A sample on a surface of the movie's size in the display format.
HRESULT VideoStream::CreateSample(IDirectDrawSurface *surface, const RECT *rect, DWORD flags,
                                  IDirectDrawStreamSample **sample)
{
    (void)flags;
    *sample = NULL;
    if (!m_pOwner->m_bOpen)
        return E_FAIL;
    RECT area = {0, 0, m_pOwner->m_Avi.width, m_pOwner->m_Avi.height};
    if (surface == NULL) {
        if (m_pDirectDraw == NULL)
            return E_FAIL;
        DDSURFACEDESC desc;
        memset(&desc, 0, sizeof(desc));
        desc.dwSize = sizeof(desc);
        desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
        desc.dwWidth = (DWORD)area.right;
        desc.dwHeight = (DWORD)area.bottom;
        desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
        if (m_pDirectDraw->CreateSurface(&desc, &surface, NULL) != DD_OK)
            return E_FAIL;
        ManaDDrawMarkStreamSample(surface);
    } else {
        surface->AddRef();
    }
    if (rect)
        area = *rect;
    *sample = new Sample(m_pOwner, surface, area);
    surface->Release();
    return S_OK;
}

Sample::Sample(MultiMediaStream *owner, IDirectDrawSurface *surface, const RECT &rect)
    : m_pOwner(owner), m_pSurface(surface), m_Rect(rect)
{
    m_pOwner->AddRef();
    m_pSurface->AddRef();
}

Sample::~Sample()
{
    m_pSurface->Release();
    m_pOwner->Release();
}

HRESULT Sample::Update(DWORD flags, HANDLE event, void *apc, DWORD apcData)
{
    (void)flags;
    (void)event;
    (void)apc;
    (void)apcData;
    return m_pOwner->NextFrame(m_pSurface);
}

extern "C" HRESULT ManaAMStreamCreate(REFIID iid, void **object)
{
    MultiMediaStream *stream = new MultiMediaStream;
    HRESULT hr = stream->QueryInterface(iid, object);
    stream->Release();
    return hr;
}
