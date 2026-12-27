#define NOMINMAX
#include "gz/cGZVideoDecoderDshow.h"

#include "gz/cGZVideoDecoderDshowGraph.h"

#include "gz/cGZDrawContext.h"
#include "gz/cHitTrackPlayerServices.h" // SoundSystemRef
#include "gz/cIGZBuffer.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZDrawContextEngine.h" // cIGZDrawSystem
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZWin.h"
#include "gz/cRZCursor.h" // GetGraphicSystem
#include "ifaces/cIGZGraphicSystem.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h" // GetCachedServiceObjectD
#include "rz/RZTextConvert.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/cRZLock.h"
#include "rz/cRZRefCount.h" // RZAtomicAdd
#include "rz/cRZString.h"

#include <algorithm>
#include <cstring>
#include <string>

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "strmiids.lib")

using Microsoft::WRL::ComPtr;

namespace {

constexpr uint32_t kUnknownIid = 1; // cIGZUnknown
constexpr uint32_t kSoundClass = 0xa99b181a;
constexpr uint32_t kFullVolume = 0x400;

constexpr uint32_t kRingSize = 0x40000;       // about three seconds of 22,050 Hz stereo
constexpr uint32_t kEnoughSound = 0x20000;    // the sound branch waits with more than this ahead
constexpr uint32_t kLittleSound = 0x8000;     // and goes on with less than this
constexpr uint32_t kEnoughPictures = 5, kFewPictures = 2; // the same for the picture branch
constexpr uint32_t kSilence = 1000;           // bytes, for a sound that asks while nothing is waiting
constexpr uint32_t kPictureFormat = 4;        // gz/GZConvertPixels.h: 1555 with its top bit ignored, as RGB555
constexpr long kCallBufferCB = 1;             // ISampleGrabber::SetCallback

// DirectShow's names for files have backslashes only.
cRZString WithBackslashes(const cIGZString &path)
{
    std::string text = path.ToChar();
    std::replace(text.begin(), text.end(), '/', '\\');
    return cRZString(text);
}

// 0xc5e460 makes the string, for its callers to free.
class ComString {
public:
    explicit ComString(const cIGZString &text)
        : mString(::SysAllocString(reinterpret_cast<const OLECHAR *>(RZText::ToUtf16(text).c_str())))
    {
    }
    ~ComString() { ::SysFreeString(mString); }
    ComString(const ComString &) = delete;
    ComString &operator=(const ComString &) = delete;
    BSTR Get() const { return mString; }

private:
    BSTR mString;
};

// Null when there is no such class.
template <class Interface> ComPtr<Interface> CreateObject(const CLSID &classId)
{
    ComPtr<Interface> object;
    ::CoCreateInstance(classId, nullptr, CLSCTX_ALL, __uuidof(Interface), &object);
    return object;
}

template <class Interface, class From> ComPtr<Interface> Ask(const ComPtr<From> &object)
{
    ComPtr<Interface> face;
    object.As(&face);
    return face;
}

// Has the grabber copy each sample and hand it to `callback`.
void StartGrabbing(ISampleGrabber *grabber, ISampleGrabberCB *callback)
{
    grabber->SetOneShot(FALSE);
    grabber->SetBufferSamples(TRUE);
    grabber->SetCallback(callback, kCallBufferCB);
}

} // namespace

// ---- cGZVideoDecoderDshow ----

cIGZVideoDecoder *__cdecl cGZVideoDecoderDshow::Create() { return new cGZVideoDecoderDshow; }

cGZVideoDecoderDshow::cGZVideoDecoderDshow()
{
    constexpr int32_t kMilliseconds = 4;
    mClock.Construct(kMilliseconds);
}

cGZVideoDecoderDshow::~cGZVideoDecoderDshow() noexcept { cGZVideoDecoderDshow::Shutdown(); }

bool cGZVideoDecoderDshow::QueryInterface(uint32_t riid, void **out)
{
    switch (riid) {
    case kUnknownIid:
    case cIGZVideoDecoder::kIid: *out = static_cast<cIGZVideoDecoder *>(this); break;
    case gzsnd::cIGZSndDataSource::kIid: *out = static_cast<gzsnd::cIGZSndDataSource *>(this); break;
    default: return false;
    }
    AddRef();
    return true;
}

uint32_t cGZVideoDecoderDshow::AddRef() { return RZAtomicAdd(&mRefCount, 1); }

uint32_t cGZVideoDecoderDshow::Release()
{
    const int32_t count = RZAtomicAdd(&mRefCount, -1);
    if (count == 0) delete this;
    return count;
}

bool cGZVideoDecoderDshow::Init()
{
    if (mInitialized) return true;
    mPictureCallback = std::make_unique<cSampleGrabberCallback>(this, true);
    mSoundCallback = std::make_unique<cSampleGrabberCallback>(this, false);
    const SoundSystemRef soundSystem;
    if (!soundSystem.Get()) mSoundEnabled = false;
    if (mSoundRing.size() < kRingSize) {
        mSoundRing.resize(kRingSize);
        mSoundHeld = mSoundTaken = 0;
        mSoundWrite = mSoundRead = 0;
    }
    ::CoInitialize(nullptr);
    mInitialized = true;
    return true;
}

bool cGZVideoDecoderDshow::Shutdown()
{
    mFile = nullptr;
    mFiles.clear();
    if (!mInitialized) return true;
    StopGraph();
    if (mSound) {
        mSound->Shutdown();
        mSound = nullptr;
    }
    mSoundCallback = nullptr;
    mPictureCallback = nullptr;
    // DEVIATION(ub-fix): 0xc5f6e0 frees the picture shown and leaves it in the list, whose others are never freed.
    mPicture = nullptr;
    mPictures.clear();
    mInitialized = false;
    return true;
}

void cGZVideoDecoderDshow::Open(cIGZFile *file, uint32_t mode)
{
    if (!mInitialized) cGZVideoDecoderDshow::Init();
    if (file->IsOpen()) file->Close(); // DirectShow opens it by its name
    mFiles.push_back({mode, cRZAutoRefCount<cIGZFile>(file)});
}

bool cGZVideoDecoderDshow::SetSound(cIGZSnd *sound)
{
    mSound = sound;
    mSoundClock = nullptr;
    if (!mSound) return true;
    cRZAutoRefCount<cIGZSndDataSourceHolder> holder;
    if (mSound->QueryInterface(cIGZSndDataSourceHolder::kIid, holder.AsPPVoid())) {
        holder->SetDataSource(static_cast<gzsnd::cIGZSndDataSource *>(this), 1);
        mSound->Init();
    }
    mSound->QueryInterface(cIGZSndGetElapsedTime::kIid, mSoundClock.AsPPVoid());
    return true;
}

void cGZVideoDecoderDshow::SetDisplaySize(uint32_t width, uint32_t height)
{
    mDisplayWidth = width;
    mDisplayHeight = height;
}

bool cGZVideoDecoderDshow::SetFrameRate(uint32_t framesPerSecond)
{
    mFrameInterval = framesPerSecond != 0 ? static_cast<float>(1000.0 / framesPerSecond) : 0.0f;
    return true;
}

bool cGZVideoDecoderDshow::Play()
{
    if (IsPlaying()) return false;
    mUnidentified28 = 0;
    if (BuildGraph()) return true;
    StopGraph();
    return false;
}

// The graph itself runs on until the next Play or the Shutdown.
bool cGZVideoDecoderDshow::Stop()
{
    if (mSound) mSound->Stop();
    mStopped = true;
    return true;
}

// Until the graph has reached the movie's end and all but the last picture has been shown.
bool cGZVideoDecoderDshow::IsPlaying()
{
    if (mStopped) return false;
    if (mSound && mSoundDrained && !mSound->IsPlaying()) {
        mStopped = true;
        return false;
    }
    if (!mEvent) return false;
    if (mPictures.size() > 1) return true;

    OAFilterState state = State_Stopped;
    mGraphLock.Lock();
    const HRESULT known = mControl->GetState(0, &state);
    mGraphLock.Unlock();
    if (FAILED(known) || state == State_Paused) return true;
    if (state == State_Stopped) return false;
    long event = 0;
    if (mEvent->WaitForCompletion(0, &event) == E_ABORT) return true; // not yet
    mStopped = true;
    return false;
}

// Before a movie has begun its size is looked up in the first file. As in the original there must be a file opened by then:
// 0xc5ecd2 takes the queue's front without asking whether there is one.
bool cGZVideoDecoderDshow::GetSize(uint32_t *width, uint32_t *height)
{
    if (mWidth == 0 && mHeight == 0) {
        const bool waiting = !mFile;
        if (waiting) mFile = mFiles.front().file;
        ReadFormats(WithBackslashes(*mFile->GetPath()));
        if (waiting) mFile = nullptr;
    }
    if (mWidth == 0 && mHeight == 0) return false;
    *width = mWidth;
    *height = mHeight;
    return true;
}

// ---- Showing ----

// A new buffer with the picture that is due.
bool cGZVideoDecoderDshow::GetFrame(cIGZBuffer **out)
{
    constexpr uint32_t kScreenFormat = 1;

    if (!IsPlaying()) return false;
    const uint32_t width = mWidth, height = mHeight;
    cRZAutoRefCount<cIGZBuffer> frame;
    if (ifaces::cIGZGraphicSystem *const graphics = GetGraphicSystem()) {
        graphics->CreateBuffer(frame.AsPPVoid());
        if (frame) {
            if (frame->IsReady()) frame->Shutdown();
            if (width != 0 && height != 0) {
                cGZColorType screen;
                graphics->GetScreenColorType(&screen);
                if (screen.bits == 16)
                    frame->Init(width, height, kPictureFormat, 16);
                else
                    frame->Init(width, height, kScreenFormat, 0);
            }
        }
    }
    // DEVIATION(ub-fix): 0xc5e970 goes on to draw into the buffer it could not make.
    if (!frame || !DrawFrame(frame.Get())) return false;
    frame->AddRef();
    *out = frame.Get();
    return true;
}

bool cGZVideoDecoderDshow::DrawFrame(cIGZBuffer *target)
{
    if (mStopped) return false;
    size_t waiting = 0;
    {
        cRZLock lock(&mDataLock);
        float elapsed = 0.0f; // milliseconds
        if (mSound) {
            uint32_t played = 0;
            mSoundClock->GetElapsedTime(&played);
            elapsed = static_cast<float>(played);
        } else {
            mClock.ElapsedAsFloat(&elapsed);
        }
        while (mPictures.size() > 1 && elapsed > mPictures.front().time * 1000.0f) mPictures.pop_front();
        if (!mPictures.empty()) mPicture = mPictures.front().bits.get();
        waiting = mPictures.size();
    }
    if (waiting <= kFewPictures) RunBranch(kPictureBranch);
    if (!mPicture) return false;

    cRZAutoRefCount<cIGZDrawSystem> drawSystem;
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(cIGZDrawSystem::kServiceId, cIGZDrawSystem::kIid, drawSystem.AsPPVoid());
    if (!drawSystem) return true;
    const uint32_t height = std::min(target->GetHeight(), mHeight);
    const uint32_t width = std::min(target->GetWidth(), mWidth);
    const uint32_t format = target->GetNativeColorType().format;
    const uint32_t targetStride = target->GetColorSurfaceStride();
    // Its last row comes first.
    const uint32_t stride = PictureStride();
    const uint8_t *const top = mPicture + static_cast<int32_t>(mHeight - 1) * static_cast<int32_t>(stride);
    drawSystem->ConvertPixels(static_cast<uint8_t *>(target->GetColorSurfaceBits()), targetStride, format, top, 0u - stride,
                              kPictureFormat, static_cast<int32_t>(width), static_cast<int32_t>(height), nullptr);
    return true;
}

// ---- The samples ----

// Called on the sound system's thread. Silence while the graph has not caught up; nothing once the player is stopped and
// what was decoded is used up.
uint32_t cGZVideoDecoderDshow::Read(void *out, uint32_t size)
{
    if (mSoundHeld == 0 && mStopped) {
        mSoundDrained = true;
        return 0;
    }
    auto *const to = static_cast<uint8_t *>(out);
    uint32_t count, left;
    {
        cRZLock lock(&mDataLock);
        if (mSoundHeld == 0) {
            count = std::min(size, kSilence);
            std::memset(to, 0, count);
        } else {
            count = std::min({mSoundHeld, size, kRingSize});
            mSoundHeld -= count;
            const uint32_t first = std::min(count, kRingSize - mSoundRead);
            std::memcpy(to, mSoundRing.data() + mSoundRead, first);
            mSoundRead += first;
            if (first < count) {
                std::memcpy(to + first, mSoundRing.data(), count - first);
                mSoundRead = count - first;
            }
        }
        left = mSoundHeld;
    }
    if (left < kLittleSound) RunBranch(kSoundBranch);
    return count;
}

// ORIGINAL-BUG: with a frame rate set, a picture is to be left out when it comes too soon after the last one, but the
// difference of their times is taken the wrong way round, and is in seconds where the interval is in milliseconds: while a
// picture is waiting every other one is left out (0xc5de3a).
void cGZVideoDecoderDshow::TakePicture(double time, const uint8_t *bits, uint32_t size)
{
    size_t waiting;
    {
        cRZLock lock(&mDataLock);
        const float seconds = static_cast<float>(time);
        if (mFrameInterval != 0.0f && mFrameInterval > mLastPictureTime - seconds && !mPictures.empty()) return;
        const uint32_t pictureSize = PictureStride() * mHeight;
        if (size >= pictureSize) {
            auto copy = std::make_unique_for_overwrite<uint8_t[]>(pictureSize);
            std::memcpy(copy.get(), bits, pictureSize);
            mPictures.push_back({seconds, std::move(copy)});
            mLastPictureTime = seconds;
        }
        waiting = mPictures.size();
    }
    if (waiting >= kEnoughPictures) PauseBranch(kPictureBranch);
}

// ORIGINAL-BUG: a sample there is no room for is dropped but counted as waiting (0xc5df1b): the ring's old bytes are played
// for it.
void cGZVideoDecoderDshow::TakeSound(const uint8_t *samples, uint32_t size)
{
    {
        cRZLock lock(&mDataLock);
        mSoundHeld += size;
        if (mSoundHeld > kRingSize) return;
        mSoundTaken += size;
        const uint32_t first = std::min(size, kRingSize - mSoundWrite);
        std::memcpy(mSoundRing.data() + mSoundWrite, samples, first);
        mSoundWrite += first;
        if (first < size) {
            std::memcpy(mSoundRing.data(), samples + first, size - first);
            mSoundWrite = size - first;
        }
    }
    if (mSoundHeld > kEnoughSound) PauseBranch(kSoundBranch);
}

// ---- The graph ----

bool cGZVideoDecoderDshow::ReadFormats(const cRZString &path)
{
    // What the sound is taken to be until its branch is connected.
    mFormat = {.mFormatTag = WAVE_FORMAT_PCM, .mChannels = 1, .mSamplesPerSecond = 22050, .mBytesPerSecond = 44100,
               .mBlockAlign = 4, .mBitsPerSample = 16};

    const ComPtr<IMediaDet> detector = CreateObject<IMediaDet>(__uuidof(MediaDet));
    if (!detector) return false; // DEVIATION(ub-fix): 0xc5dfe0 does not look
    if (FAILED(detector->put_Filename(ComString(path).Get()))) return false;
    long streams = 0;
    if (FAILED(detector->get_OutputStreams(&streams))) return false;
    for (long stream = 0; stream < streams; ++stream) {
        GUID kind;
        if (FAILED(detector->put_CurrentStream(stream)) || FAILED(detector->get_StreamType(&kind))) return false;
        if (kind != MEDIATYPE_Audio && kind != MEDIATYPE_Video) continue;
        dshow::CMediaType type;
        if (FAILED(detector->get_StreamMediaType(&type))) return false;
        if (kind == MEDIATYPE_Audio) continue;
        const BITMAPINFOHEADER *header = nullptr;
        if (type.formattype == FORMAT_VideoInfo)
            header = &reinterpret_cast<const VIDEOINFOHEADER *>(type.pbFormat)->bmiHeader;
        else if (type.formattype == FORMAT_VideoInfo2)
            header = &reinterpret_cast<const VIDEOINFOHEADER2 *>(type.pbFormat)->bmiHeader;
        if (header) {
            mWidth = header->biWidth;
            mHeight = header->biHeight;
        }
    }
    return mHeight != 0;
}

bool cGZVideoDecoderDshow::BuildGraph()
{
    StopGraph();
    if (mFiles.empty()) return false;
    mStoppable = (mFiles.front().mode & kModeKeepPlaying) == 0;
    mFile = mFiles.front().file;
    mFiles.pop_front();
    mFile->Close();
    const cRZString path = WithBackslashes(*mFile->GetPath());
    if (!ReadFormats(path)) return false;

    const ComPtr<IGraphBuilder> graph = CreateObject<IGraphBuilder>(CLSID_FilterGraph);
    if (!graph) return false;
    mGraph = graph;
    ComPtr<IBaseFilter> splitter;
    if (!AddPictureBranch(graph.Get(), path, splitter)) return false;
    if (mSoundEnabled) {
        // A movie whose sound cannot be decoded plays without it.
        if (const ComPtr<IPin> sound = dshow::PinOfType(splitter.Get(), MEDIATYPE_Audio)) AddSoundBranch(graph.Get(), sound.Get());
    }
    return StartGraph();
}

// The source, the splitter and what comes after its picture pin.
bool cGZVideoDecoderDshow::AddPictureBranch(IGraphBuilder *graph, const cRZString &path, ComPtr<IBaseFilter> &splitter)
{
    const ComPtr<ISampleGrabber> grabber = CreateObject<ISampleGrabber>(__uuidof(SampleGrabber));
    if (!grabber) return false;
    const ComPtr<IBaseFilter> grabberFilter = Ask<IBaseFilter>(grabber);
    mPictureGrabber = grabber;
    const ComPtr<IBaseFilter> source = CreateObject<IBaseFilter>(CLSID_AsyncReader);
    if (!source) return false;
    graph->AddFilter(source.Get(), L"Source");
    graph->AddFilter(grabberFilter.Get(), L"Grabber");
    if (FAILED(Ask<IFileSourceFilter>(source)->Load(ComString(path).Get(), nullptr))) return false;

    dshow::CMediaType wanted;
    wanted.SetType(&MEDIATYPE_Video);
    wanted.SetSubtype(&MEDIASUBTYPE_RGB555);
    grabber->SetMediaType(&wanted);

    const ComPtr<IPin> sourceOut = dshow::OutputPin(source.Get(), 0);
    const ComPtr<IPin> grabberIn = dshow::InputPin(grabberFilter.Get(), 0);
    splitter = CreateObject<IBaseFilter>(CLSID_AviSplitter);
    if (!splitter) return false; // DEVIATION(ub-fix): 0xc5f920 looks at the source again instead (0xc5fd64)
    graph->AddFilter(splitter.Get(), L"Splitter");
    const ComPtr<IPin> splitterIn = dshow::InputPin(splitter.Get(), 0);
    graph->Connect(sourceOut.Get(), splitterIn.Get());
    const ComPtr<IPin> pictures = dshow::PinOfType(splitter.Get(), MEDIATYPE_Video);

    const ComPtr<IBaseFilter> renderer = CreateObject<IBaseFilter>(__uuidof(NullRenderer));
    if (!renderer) return false;
    graph->AddFilter(renderer.Get(), L"NullRendererVideo");
    const ComPtr<IPin> rendererIn = dshow::InputPin(renderer.Get(), 0);
    const ComPtr<IPin> grabberOut = dshow::OutputPin(grabberFilter.Get(), 0);
    if (FAILED(graph->Connect(pictures.Get(), grabberIn.Get()))) return false; // with a decoder between them
    graph->Connect(grabberOut.Get(), rendererIn.Get());
    mPictureRenderer = renderer;

    dshow::CMediaType connected;
    if (FAILED(grabber->GetConnectedMediaType(&connected))) return false;
    const BITMAPINFOHEADER &header = reinterpret_cast<const VIDEOINFOHEADER *>(connected.pbFormat)->bmiHeader;
    mWidth = header.biWidth;
    mHeight = header.biHeight;
    mBitCount = header.biBitCount;
    return true;
}

// From the splitter's pin `sound` on. On failure the graph is left as it was.
bool cGZVideoDecoderDshow::AddSoundBranch(IGraphBuilder *graph, IPin *sound)
{
    const ComPtr<IBaseFilter> filter = CreateObject<IBaseFilter>(__uuidof(SampleGrabber));
    if (!filter) return false;
    const ComPtr<ISampleGrabber> grabber = Ask<ISampleGrabber>(filter);
    dshow::CMediaType wanted;
    wanted.SetType(&MEDIATYPE_Audio);
    wanted.SetSubtype(&MEDIASUBTYPE_PCM);
    if (FAILED(grabber->SetMediaType(&wanted))) return false;
    if (FAILED(graph->AddFilter(filter.Get(), L"AudioGrabber"))) return false;

    const ComPtr<IPin> filterIn = dshow::InputPin(filter.Get(), 0);
    ComPtr<IBaseFilter> renderer;
    if (SUCCEEDED(graph->Connect(sound, filterIn.Get()))) renderer = CreateObject<IBaseFilter>(__uuidof(NullRenderer));
    if (renderer && SUCCEEDED(graph->AddFilter(renderer.Get(), L"NullRendererAudio"))) {
        const ComPtr<IPin> rendererIn = dshow::InputPin(renderer.Get(), 0);
        const ComPtr<IPin> filterOut = dshow::OutputPin(filter.Get(), 0);
        if (SUCCEEDED(graph->Connect(filterOut.Get(), rendererIn.Get()))) {
            mSoundGrabber = grabber;
            mSoundRenderer = renderer;
            return true;
        }
        graph->RemoveFilter(renderer.Get());
    }
    graph->RemoveFilter(filter.Get());
    return false;
}

bool cGZVideoDecoderDshow::StartGraph()
{
    mSeeking = Ask<IMediaSeeking>(mGraph);
    mEvent = Ask<IMediaEvent>(mGraph);
    mControl = Ask<IMediaControl>(mGraph);
    if (!mControl) {
        Shutdown();
        return false;
    }
    StartGrabbing(mPictureGrabber.Get(), mPictureCallback.get());
    if (mSoundGrabber) {
        StartGrabbing(mSoundGrabber.Get(), mSoundCallback.get());
        dshow::CMediaType connected;
        mSoundGrabber->GetConnectedMediaType(&connected);
        // DEVIATION(ub-fix): 0xc60027 copies all of an SndDataFormat, also from a WAVEFORMATEX, which is two bytes shorter.
        mFormat = {};
        std::memcpy(&mFormat, connected.pbFormat, std::min<size_t>(sizeof(mFormat), connected.cbFormat));
    }

    mStopped = false;
    Ask<IMediaFilter>(mGraph)->SetSyncSource(nullptr); // no clock: as fast as it goes
    mRunning[kPictureBranch] = mRunning[kSoundBranch] = SUCCEEDED(mControl->Run());
    if (!mSoundGrabber) {
        mClock.Restart();
        return true;
    }
    if (!mSound) {
        cRZAutoRefCount<cIGZSnd> sound;
        if (GZCOM()->GetClassObject(kSoundClass, cIGZSnd::kIid, sound.AsPPVoid())) SetSound(sound.Get());
    }
    if (mSound && !mSound->IsPlaying()) {
        mSoundDrained = false;
        mSound->Play(kFullVolume, 0, 1);
    }
    mClock.Stop();
    return true;
}

void cGZVideoDecoderDshow::StopGraph()
{
    mStopped = true;
    if (mControl) {
        mGraphLock.Lock();
        mControl->Stop();
        mGraphLock.Unlock();
        mControl = nullptr;
    }
    mPictureRenderer = nullptr;
    if (mPictureGrabber) mPictureGrabber->SetCallback(nullptr, kCallBufferCB);
    mPictureGrabber = nullptr;
    mSoundRenderer = nullptr;
    if (mSoundGrabber) mSoundGrabber->SetCallback(nullptr, kCallBufferCB);
    mSoundGrabber = nullptr;
    mSeeking = nullptr;
    mEvent = nullptr;
    mGraph = nullptr;
    mUnidentifiedF8 = nullptr;
}

IBaseFilter *cGZVideoDecoderDshow::RendererOf(Branch branch) const
{
    return branch == kSoundBranch ? mSoundRenderer.Get() : mPictureRenderer.Get();
}

// A branch runs or waits by its last filter alone. Neither function waits for the graph's lock: a thread of DirectShow's that
// is in here would keep the graph from stopping. Whether the branch runs now.
bool cGZVideoDecoderDshow::RunBranch(Branch branch)
{
    if (mRunning[branch]) return true;
    IBaseFilter *const renderer = RendererOf(branch);
    if (!renderer) return false; // DEVIATION(ub-fix): 0xc60270 does not look; the sound may still ask after StopGraph
    if (mGraphLock.TryLock() <= 0) return false;
    FILTER_STATE state = State_Running;
    const HRESULT known = renderer->GetState(0, &state);
    if (known != VFW_S_STATE_INTERMEDIATE && (state == State_Stopped || state == State_Paused)) mRunning[branch] = SUCCEEDED(renderer->Run(0));
    mGraphLock.Unlock();
    return mRunning[branch];
}

bool cGZVideoDecoderDshow::PauseBranch(Branch branch)
{
    if (!mRunning[branch]) return true;
    IBaseFilter *const renderer = RendererOf(branch);
    if (mGraphLock.TryLock() <= 0) return false;
    HRESULT paused = renderer->Pause();
    if (paused == S_FALSE) { // not yet
        FILTER_STATE state;
        paused = renderer->GetState(0, &state);
    }
    mGraphLock.Unlock();
    mRunning[branch] = false;
    return SUCCEEDED(paused);
}

// ---- cSampleGrabberCallback ----

HRESULT STDMETHODCALLTYPE cSampleGrabberCallback::QueryInterface(REFIID riid, void **out)
{
    if (riid == __uuidof(ISampleGrabberCB) || riid == IID_IUnknown) {
        *out = this;
        return S_OK;
    }
    *out = nullptr;
    return E_NOINTERFACE;
}

HRESULT STDMETHODCALLTYPE cSampleGrabberCallback::BufferCB(double time, BYTE *buffer, long size)
{
    if (mIsPicture)
        mPlayer->TakePicture(time, buffer, size);
    else
        mPlayer->TakeSound(buffer, size);
    mBytes += size;
    ++mSamples;
    return S_OK;
}

// ---- cGZVideoDecoderDshowWin ----

cIGZVideoDecoder *__cdecl cGZVideoDecoderDshowWin::Create() { return new cGZVideoDecoderDshowWin; }

cGZVideoDecoderDshowWin::~cGZVideoDecoderDshowWin() noexcept { cGZVideoDecoderDshowWin::Shutdown(); }

bool cGZVideoDecoderDshowWin::QueryInterface(uint32_t riid, void **out)
{
    if (riid == cIGZVideoDecoder::kIid || riid == gzsnd::cIGZSndDataSource::kIid)
        return cGZVideoDecoderDshow::QueryInterface(riid, out);
    return cGZWin::QueryInterface(riid, out);
}

// False for a window that is active already. The window takes the mouse and the keyboard while the movie plays.
bool cGZVideoDecoderDshowWin::Init()
{
    cGZVideoDecoderDshow::Init();
    if (IsActivated()) return false;
    SetFlag(kFlagCanFocus, 0);
    SetFlag(kFlagIgnoresMouse, 1);
    SetFlag(kFlagCanFocus, 1);
    SetFlag(kFlagOwnBuffer, 0);
    const bool activated = cGZWin::Activate();
    auto *const manager = static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD());
    manager->SetCapture(static_cast<cIGZWin *>(this));
    manager->SetFocus(static_cast<cIGZWin *>(this));
    return activated;
}

// The window's part only; the rest goes with the player.
bool cGZVideoDecoderDshowWin::Shutdown()
{
    cGZWin::Teardown();
    return true;
}

void cGZVideoDecoderDshowWin::SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    SetDisplaySize(static_cast<uint32_t>(right - left), static_cast<uint32_t>(bottom - top));
    cGZWin::SetArea(left, top, right, bottom);
}

// The current picture over the window's whole area: the main window's when it has none.
bool cGZVideoDecoderDshowWin::Draw()
{
    if (!IsPlaying()) return true;
    if (mArea[2] == mArea[0] || mArea[3] == mArea[1]) {
        auto *const screen = static_cast<cIGZWin *>(mWinMgr->GetMainWindow());
        const int32_t height = screen->GetHeight();
        SetArea(0, 0, screen->GetWidth(), height);
    }
    cRZAutoRefCount<cIGZBuffer> frame;
    if (GetFrame(frame.AsOut())) {
        const cGZRect area = {mArea[0], mArea[1], mArea[2], mArea[3]};
        mDrawContext->DrawTextureStretched(frame.Get(), frame->GetBoundsPtr(), &area);
        SetNeedsRedraw(); // the next picture
    }
    return true;
}
