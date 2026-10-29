// Movie.cpp - full-motion video through DirectShow's multimedia streaming
// (the DirectX Media SDK sample "ShowStrm" in all but name). Reconstructed
// from Chaos.exe; module name inferred (0x004646F0-0x00464A10, in the gap
// between game.cpp and Grimoire.cpp).

#include <windows.h>
#include <ddraw.h>
#include <amstream.h>

#include "Chaos.h"
#include "mana_platform.h"

// Chaos.exe 0x005D8AF0/0x005D8AF4/0x005D8AF8/0x005D8AFC
static int s_nMovieX, s_nMovieY;
static char s_bMovieSkipped;
static int s_bMovieNoDraw;

// The original prints its failures with printf (0x0057DCD8), which a GUI
// program never shows; the port logs them.
#define MOVIE_ERROR(text, hr) ManaLog("Movie: " text, (unsigned)(hr))

// Chaos.exe 0x004646F0 (__fastcall): an AMStream on the file with a video
// stream on the given DirectDraw and the default audio renderer.
static HRESULT Movie_OpenStream(const char *path, IDirectDraw *directDraw, IMultiMediaStream **result)
{
    IAMMultiMediaStream *stream = NULL;
    WCHAR widePath[MAX_PATH];

    *result = NULL;
    HRESULT hr = CoCreateInstance(&CLSID_AMMultiMediaStream, NULL, 1, &IID_IAMMultiMediaStream, (void **)&stream);
    if (FAILED(hr)) {
        MOVIE_ERROR("CoCreateInstance(CLSID_AMMultiMediaStream, NULL, CLSCTX_INPROC_SERVER, "
                    "IID_IAMMultiMediaStream, (void **)&pAMStream)  failed with HRESULT(0x%8.8X)", hr);
    } else if (FAILED(hr = stream->Initialize(STREAMTYPE_READ, 0, NULL))) {
        MOVIE_ERROR("pAMStream->Initialize(STREAMTYPE_READ, 0, NULL)  failed with HRESULT(0x%8.8X)", hr);
    } else if (FAILED(hr = stream->AddMediaStream(directDraw, &MSPID_PrimaryVideo, 0, NULL))) {
        MOVIE_ERROR("pAMStream->AddMediaStream(pDD, &MSPID_PrimaryVideo, 0, NULL)  failed with HRESULT(0x%8.8X)", hr);
    } else if (FAILED(hr = stream->AddMediaStream(NULL, &MSPID_PrimaryAudio, AMMSF_ADDDEFAULTRENDERER, NULL))) {
        MOVIE_ERROR("pAMStream->AddMediaStream(NULL, &MSPID_PrimaryAudio, AMMSF_ADDDEFAULTRENDERER, NULL)  "
                    "failed with HRESULT(0x%8.8X)", hr);
    } else {
        MultiByteToWideChar(0, 0, path, -1, widePath, MAX_PATH);
        if (FAILED(hr = stream->OpenFile(widePath, 0))) {
            MOVIE_ERROR("pAMStream->OpenFile(wPath, 0)  failed with HRESULT(0x%8.8X)", hr);
        } else {
            *result = stream;
            stream->AddRef();
        }
    }
    if (stream == NULL) {
        MOVIE_ERROR("Could not create a CLSID_MultiMediaStream object (0x%8.8X)", hr);
        if (stream == NULL)
            return hr;
    }
    stream->Release();
    return hr;
}

// Chaos.exe 0x00464840 (__fastcall): plays the stream into the primary
// surface at (s_nMovieX, s_nMovieY) until it ends or Escape is held.
static HRESULT Movie_RenderToSurface(IDirectDraw *directDraw, IDirectDrawSurface *primary, IMultiMediaStream *stream)
{
    IMediaStream *videoStream = NULL;
    IDirectDrawMediaStream *ddStream = NULL;
    IDirectDrawStreamSample *sample = NULL;
    IDirectDrawSurface *surface = NULL;
    RECT rect = {0, 0, 0, 0};

    (void)directDraw;
    s_bMovieSkipped = 0;
    HRESULT hr = stream->GetMediaStream(&MSPID_PrimaryVideo, &videoStream);
    if (FAILED(hr)) {
        MOVIE_ERROR("pMMStream->GetMediaStream(MSPID_PrimaryVideo, &pPrimaryVidStream)  failed with HRESULT(0x%8.8X)", hr);
    } else if (FAILED(hr = videoStream->QueryInterface(&IID_IDirectDrawMediaStream, (void **)&ddStream))) {
        MOVIE_ERROR("pPrimaryVidStream->QueryInterface(IID_IDirectDrawMediaStream, (void **)&pDDStream)  "
                    "failed with HRESULT(0x%8.8X)", hr);
    } else if (FAILED(hr = ddStream->CreateSample(NULL, NULL, 0, &sample))) {
        MOVIE_ERROR("pDDStream->CreateSample(NULL, NULL, 0, &pSample)  failed with HRESULT(0x%8.8X)", hr);
    } else if (FAILED(hr = sample->GetSurface(&surface, &rect))) {
        MOVIE_ERROR("pSample->GetSurface(&pSurface, &rect)  failed with HRESULT(0x%8.8X)", hr);
    } else if (FAILED(hr = stream->SetState(STREAMSTATE_RUN))) {
        MOVIE_ERROR("pMMStream->SetState(STREAMSTATE_RUN)  failed with HRESULT(0x%8.8X)", hr);
    } else {
        RECT target;
        target.top = rect.top + s_nMovieY;
        target.bottom = rect.bottom + s_nMovieY;
        target.left = rect.left + s_nMovieX;
        target.right = rect.right + s_nMovieX;
        while (GetAsyncKeyState(VK_ESCAPE) >= 0) {
            if (sample->Update(0, NULL, NULL, 0) != S_OK)
                goto done;
            if (!s_bMovieNoDraw)
                primary->Blt(&target, surface, &rect, DDBLT_WAIT, NULL);
        }
        s_bMovieSkipped = 1;
    }
done:
    if (videoStream != NULL)
        videoStream->Release();
    if (ddStream != NULL)
        ddStream->Release();
    if (sample != NULL)
        sample->Release();
    if (surface != NULL)
        surface->Release();
    return hr;
}

// Chaos.exe 0x00464A10 (__fastcall): true when the movie was not
// skipped with Escape.
char Movie_Play(const char *path, IDirectDraw *directDraw, IDirectDrawSurface *primary, int x, int y, char noDraw)
{
    IMultiMediaStream *stream;
    HRESULT hr = Movie_OpenStream(path, directDraw, &stream);
    s_nMovieX = x;
    s_nMovieY = y;
    s_bMovieNoDraw = noDraw;
    if (hr >= 0) {
        Movie_RenderToSurface(directDraw, primary, stream);
        stream->Release();
    }
    return s_bMovieSkipped == 0;
}
