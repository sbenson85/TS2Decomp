#pragma once
// What the DirectShow players (gz/cGZVideoDecoderDshow.h) need of DirectShow: the sample grabber's and the media detector's
// interfaces, which the Windows SDK no longer declares (they were in qedit.h), media types, and finding a filter's pins.
// RVAs 1.18.0.187.
#include <windows.h>

#include <dshow.h>
#include <dvdmedia.h> // VIDEOINFOHEADER2
#include <wrl/client.h>

#include <cstddef>
#include <cstdint>

class cGZVideoDecoderDshow;

// ---- qedit.h's declarations: names, identifiers and slot orders are the published interfaces' ----

struct __declspec(uuid("0579154a-2b53-4994-b0d0-e773148eff85")) ISampleGrabberCB : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE SampleCB(double time, IMediaSample *sample) = 0;
    virtual HRESULT STDMETHODCALLTYPE BufferCB(double time, BYTE *buffer, long size) = 0;
};

struct __declspec(uuid("6b652fff-11fe-4fce-92ad-0266b5d7c78f")) ISampleGrabber : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE SetOneShot(BOOL oneShot) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetMediaType(const AM_MEDIA_TYPE *type) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetConnectedMediaType(AM_MEDIA_TYPE *type) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetBufferSamples(BOOL buffer) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetCurrentBuffer(long *size, long *buffer) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetCurrentSample(IMediaSample **sample) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetCallback(ISampleGrabberCB *callback, long which) = 0; // which: 0 SampleCB, 1 BufferCB
};

struct __declspec(uuid("65bd0710-24d2-4ff7-9324-ed2e5d3abafa")) IMediaDet : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE get_Filter(IUnknown **filter) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Filter(IUnknown *filter) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_OutputStreams(long *count) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_CurrentStream(long *stream) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_CurrentStream(long stream) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_StreamType(GUID *majorType) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_StreamTypeB(BSTR *majorType) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_StreamLength(double *seconds) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Filename(BSTR *name) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Filename(BSTR name) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetBitmapBits(double time, long *size, char *buffer, long width, long height) = 0;
    virtual HRESULT STDMETHODCALLTYPE WriteBitmapBits(double time, long width, long height, BSTR name) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_StreamMediaType(AM_MEDIA_TYPE *type) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetSampleGrabber(ISampleGrabber **grabber) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_FrameRate(double *framesPerSecond) = 0;
    virtual HRESULT STDMETHODCALLTYPE EnterBitmapGrabMode(double time) = 0;
};

class __declspec(uuid("c1f400a0-3f08-11d3-9f0b-006008039e37")) SampleGrabber; // a filter that shows each sample passing
class __declspec(uuid("c1f400a4-3f08-11d3-9f0b-006008039e37")) NullRenderer;  // a filter that throws its samples away
class __declspec(uuid("65bd0711-24d2-4ff7-9324-ed2e5d3abafa")) MediaDet;      // tells about a file's streams

namespace dshow {

// ---- Media types, as the DirectShow base classes' of the same names ----

void WINAPI FreeMediaType(AM_MEDIA_TYPE &type);   // 0xc61d10: what it holds
void WINAPI DeleteMediaType(AM_MEDIA_TYPE *type); // 0xc61cc0: and the type itself, which COM allocated; null is none

class CMediaType : public AM_MEDIA_TYPE {
public:
    CMediaType();                              // 0xc61c50
    ~CMediaType() { FreeMediaType(*this); }    // 0xc61c80
    CMediaType(const CMediaType &) = delete;
    CMediaType &operator=(const CMediaType &) = delete;

    void SetType(const GUID *type) { majortype = *type; }  // 0xc61d50
    void SetSubtype(const GUID *type) { subtype = *type; } // 0x1f0e70, folded
};
static_assert(sizeof(CMediaType) == 0x48);

// ---- Pins ----

// 0xc61d60 (__cdecl): the filter's pin number `index` of those in `direction`. E_FAIL, `pin` null, when there are fewer.
HRESULT GetPin(IBaseFilter *filter, PIN_DIRECTION direction, int32_t index, IPin **pin);
// 0xc5ea80, 0xc5eac0 (__thiscall on the player, which they do not use): null when there is none. The original's hand out a
// pin whose count they have let go; the filter keeps it.
Microsoft::WRL::ComPtr<IPin> InputPin(IBaseFilter *filter, int32_t index);
Microsoft::WRL::ComPtr<IPin> OutputPin(IBaseFilter *filter, int32_t index);
// 0xc5eb00 (as the two above): the first pin that offers a media type of this major type.
Microsoft::WRL::ComPtr<IPin> PinOfType(IBaseFilter *filter, const GUID &majorType);

} // namespace dshow

// What a sample grabber calls with each sample it has seen. It belongs to its player: COM's counting does nothing.
class cSampleGrabberCallback : public ISampleGrabberCB {
public:
    cSampleGrabberCallback(cGZVideoDecoderDshow *player, bool isPicture) : mPlayer(player), mIsPicture(isPicture) {}

    HRESULT __stdcall QueryInterface(REFIID riid, void **out) override; // 0xc5f0a0
    ULONG __stdcall AddRef() override { return 2; }                     // 0xc5dde0
    ULONG __stdcall Release() override { return 1; }
    HRESULT __stdcall SampleCB(double, IMediaSample *) override { return S_OK; }
    HRESULT __stdcall BufferCB(double time, BYTE *buffer, long size) override; // 0xc5ddf0

private:
    cGZVideoDecoderDshow *mPlayer;
    uint32_t mSamples = 0; // nothing reads the two
    uint32_t mBytes = 0;
    bool mIsPicture;
};
static_assert(sizeof(cSampleGrabberCallback) == 0x14);
