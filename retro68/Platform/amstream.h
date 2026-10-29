#ifndef MANA_AMSTREAM_H
#define MANA_AMSTREAM_H

/* Mana PPC: the DirectShow multimedia streaming (AMStream) interfaces the
 * game's movie player uses (amstream.cpp), in the vtable order of the
 * DirectX Media 5.2 SDK (mmstream.h, amstream.h, ddstream.h). The game
 * creates CLSID_AMMultiMediaStream, adds a DirectDraw video stream and the
 * default audio renderer, opens an AVI and pulls frames with
 * IDirectDrawStreamSample::Update. */

#include "ddraw.h"

typedef GUID MSPID;
typedef const MSPID *REFMSPID;

#define STREAMTYPE_READ 0
#define STREAMSTATE_STOP 0
#define STREAMSTATE_RUN 1
#define AMMSF_ADDDEFAULTRENDERER 0x00000001
#define MS_S_ENDOFSTREAM ((HRESULT)0x00040003L)

extern const CLSID CLSID_AMMultiMediaStream;
extern const IID IID_IAMMultiMediaStream;
extern const IID IID_IDirectDrawMediaStream;
extern const MSPID MSPID_PrimaryVideo;
extern const MSPID MSPID_PrimaryAudio;

#ifdef __cplusplus

struct IMediaStream;
struct IStreamSample;
struct IDirectDrawStreamSample;

struct IMultiMediaStream : public IUnknown {
    virtual HRESULT GetInformation(DWORD *flags, DWORD *streamType) = 0;            /* 0x0C */
    virtual HRESULT GetMediaStream(REFMSPID purposeId, IMediaStream **stream) = 0;    /* 0x10 */
    virtual HRESULT EnumMediaStreams(long index, IMediaStream **stream) = 0;          /* 0x14 */
    virtual HRESULT GetState(DWORD *state) = 0;                                       /* 0x18 */
    virtual HRESULT SetState(DWORD state) = 0;                                        /* 0x1C */
    virtual HRESULT GetTime(long long *time) = 0;                                     /* 0x20 */
    virtual HRESULT GetDuration(long long *duration) = 0;                             /* 0x24 */
    virtual HRESULT Seek(long long time) = 0;                                         /* 0x28 */
    virtual HRESULT GetEndOfStreamEventHandle(HANDLE *event) = 0;                     /* 0x2C */
};

struct IAMMultiMediaStream : public IMultiMediaStream {
    virtual HRESULT Initialize(DWORD streamType, DWORD flags, IUnknown *graph) = 0;  /* 0x30 */
    virtual HRESULT GetFilterGraph(IUnknown **graph) = 0;                             /* 0x34 */
    virtual HRESULT GetFilter(IUnknown **filter) = 0;                                 /* 0x38 */
    virtual HRESULT AddMediaStream(IUnknown *streamObject, const MSPID *purposeId, DWORD flags,
                                   IMediaStream **stream) = 0;                        /* 0x3C */
    virtual HRESULT OpenFile(LPCWSTR fileName, DWORD flags) = 0;                      /* 0x40 */
    virtual HRESULT OpenMoniker(void *context, void *moniker, DWORD flags) = 0;       /* 0x44 */
    virtual HRESULT Render(DWORD flags) = 0;                                          /* 0x48 */
};

struct IMediaStream : public IUnknown {
    virtual HRESULT GetMultiMediaStream(IMultiMediaStream **stream) = 0;              /* 0x0C */
    virtual HRESULT GetInformation(MSPID *purposeId, DWORD *type) = 0;                /* 0x10 */
    virtual HRESULT SetSameFormat(IMediaStream *other, DWORD flags) = 0;              /* 0x14 */
    virtual HRESULT AllocateSample(DWORD flags, IStreamSample **sample) = 0;          /* 0x18 */
    virtual HRESULT CreateSharedSample(IStreamSample *existing, DWORD flags, IStreamSample **sample) = 0; /* 0x1C */
    virtual HRESULT SendEndOfStream(DWORD flags) = 0;                                 /* 0x20 */
};

struct IDirectDrawMediaStream : public IMediaStream {
    virtual HRESULT GetFormat(LPDDSURFACEDESC current, IDirectDrawPalette **palette, LPDDSURFACEDESC desired,
                              DWORD *flags) = 0;                                      /* 0x24 */
    virtual HRESULT SetFormat(const DDSURFACEDESC *format, IDirectDrawPalette *palette) = 0; /* 0x28 */
    virtual HRESULT GetDirectDraw(IDirectDraw **directDraw) = 0;                      /* 0x2C */
    virtual HRESULT SetDirectDraw(IDirectDraw *directDraw) = 0;                       /* 0x30 */
    virtual HRESULT CreateSample(IDirectDrawSurface *surface, const RECT *rect, DWORD flags,
                                 IDirectDrawStreamSample **sample) = 0;               /* 0x34 */
    virtual HRESULT GetTimePerFrame(long long *frameTime) = 0;                        /* 0x38 */
};

struct IStreamSample : public IUnknown {
    virtual HRESULT GetMediaStream(IMediaStream **stream) = 0;                        /* 0x0C */
    virtual HRESULT GetSampleTimes(long long *start, long long *end, long long *current) = 0; /* 0x10 */
    virtual HRESULT SetSampleTimes(const long long *start, const long long *end) = 0; /* 0x14 */
    virtual HRESULT Update(DWORD flags, HANDLE event, void *apc, DWORD apcData) = 0;  /* 0x18 */
    virtual HRESULT CompletionStatus(DWORD flags, DWORD milliseconds) = 0;            /* 0x1C */
};

struct IDirectDrawStreamSample : public IStreamSample {
    virtual HRESULT GetSurface(IDirectDrawSurface **surface, RECT *clipRect) = 0;     /* 0x20 */
    virtual HRESULT SetRect(const RECT *rect) = 0;                                    /* 0x24 */
};

extern "C" {
#endif

/* CoCreateInstance(CLSID_AMMultiMediaStream) lands here (win32_msg.c). */
HRESULT ManaAMStreamCreate(REFIID iid, void **object);
/* Port side: the movie's audio, 16-bit PCM, into a Sound Manager channel
   (silent on the host). Returns 0 when there is no sound output. */
int ManaPcmOpen(int rate, int channels);
/* Queues interleaved 16-bit little-endian samples; returns 0 while all
   buffers are busy (call again later). */
int ManaPcmQueue(const void *samples, unsigned long bytes);
void ManaPcmClose(void);

#ifdef __cplusplus
}
#endif

#endif
