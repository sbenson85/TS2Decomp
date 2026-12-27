#pragma once
// The players of every other kind of movie (AVI files: the television channels' own), alone and as a window: Windows'
// DirectShow reads and decodes the file. RVAs 1.18.0.187. The filter graph's parts are in gz/cGZVideoDecoderDshowGraph.h.
//
// The graph:
//   source file -> AVI splitter -> picture grabber -> null renderer
//                              \-> sound grabber   -> null renderer     (when the sound is enabled and the movie has any)
// It runs as fast as it can, with no clock. The grabbers hand every decoded sample to the player on DirectShow's threads
// (cSampleGrabberCallback); the player pauses a branch that is far enough ahead and runs it again when its samples are used
// up. Pictures are shown when they are due: by the sound's clock, or by the player's own when there is no sound.
//
// Who makes them: a television channel (nTSSG::cVideoBroadcastChannel::Open) for a file that does not begin with "MAD".
// cGZVideoDecoderDshowWin is only registered, by cGZMadCowCOMDirector.
#include "gz/cGZWin.h"
#include "gz/cIGZFile.h"
#include "gz/cIGZSnd.h"
#include "gz/cIGZSndFaces.h"
#include "gz/cIGZVideoDecoder.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZCriticalSection.h"
#include "rz/cRZStopwatch.h"

#include <wrl/client.h>

#include <cstddef>
#include <cstdint>
#include <deque>
#include <list>
#include <memory>
#include <vector>

struct IBaseFilter;
struct IGraphBuilder;
struct IMediaControl;
struct IMediaEvent;
struct IMediaSeeking;
struct IPin;
struct ISampleGrabber;
class cRZString;
class cSampleGrabberCallback;

class cGZVideoDecoderDshow : public cIGZVideoDecoder, public gzsnd::cIGZSndDataSource {
public:
    static constexpr uint32_t kModeKeepPlaying = 1; // an Open mode, as cGZMadCowPlayer's; Stop does not ask for it here

    static cIGZVideoDecoder *__cdecl Create(); // 0xc5a1d0: class 0x4c574d00

    cGZVideoDecoderDshow();                    // 0xc5da30
    ~cGZVideoDecoderDshow() noexcept override; // 0xc5dbf0; the deleting destructor 0xc5ddb0
    cGZVideoDecoderDshow(const cGZVideoDecoderDshow &) = delete;
    cGZVideoDecoderDshow &operator=(const cGZVideoDecoderDshow &) = delete;

    // cIGZUnknown, shared by both faces. The count is interlocked: the sound system holds the +4 face.
    bool QueryInterface(uint32_t riid, void **out) override; // 0xc5ca20
    uint32_t AddRef() override;                              // 0x99f310
    uint32_t Release() override;                             // 0xc5f300

    // cIGZVideoDecoder (+0)
    bool Init() override;                                                    // 0xc5ed90
    bool Shutdown() override;                                                // 0xc5f6e0
    void Open(cIGZFile *file, uint32_t mode) override;                       // 0xc5f120
    bool SetSound(cIGZSnd *sound) override;                                  // 0xc5f380
    bool Play() override;                                                    // 0xc5f8f0
    bool Stop() override;                                                    // 0xc60300
    bool IsPlaying() override;                                               // 0xc5ef80
    void SetSoundEnabled(bool enabled) override { mSoundEnabled = enabled; } // 0xc5a370
    void SetDisplaySize(uint32_t width, uint32_t height) override;           // 0xac6300
    bool GetSize(uint32_t *width, uint32_t *height) override;                // 0xc5ec80
    bool SetFrameRate(uint32_t framesPerSecond) override;                    // 0xc5f330
    bool GetFrame(cIGZBuffer **frame) override;                              // 0xc5e970
    bool DrawFrame(cIGZBuffer *target) override;                             // 0xc5e670
    void UnidentifiedSlot17(uint32_t, uint32_t, uint32_t) override {}

    // cIGZSndDataSource (+4): the movie's sound track as it has been decoded so far
    void SetStream(cIGZPersistDBSerialRecord *) override {}
    bool SetFileName(const char *) override { return false; }
    bool GetFileName(cIGZString *) override { return false; }
    bool Open() override { return true; }
    bool Close() override { return true; }
    bool IsOpen() override { return true; }
    uint32_t GetDataSize() override { return 0xffffffff; } // not known
    uint32_t Read(void *out, uint32_t size) override;      // 0xc5f1f0
    bool Rewind() override { return true; }
    const gzsnd::SndDataFormat *GetFormat() override { return &mFormat; } // 0xa696d0
    bool IsSupported() override { return false; }
    bool SetSupported(bool) override { return false; }
    uint32_t GetPosition() override { return 0; }
    bool SetPosition(uint32_t) override { return false; }

private:
    friend class cSampleGrabberCallback;

    enum Branch : uint32_t { kPictureBranch, kSoundBranch, kBranches };
    struct QueuedFile {
        uint32_t mode;
        cRZAutoRefCount<cIGZFile> file;
    };
    struct Picture {
        float time; // seconds, from the movie's start
        std::unique_ptr<uint8_t[]> bits;
    };

    // On DirectShow's threads: a decoded sample.
    void TakePicture(double time, const uint8_t *bits, uint32_t size);
    void TakeSound(const uint8_t *samples, uint32_t size);

    bool ReadFormats(const cRZString &path); // 0xc5dfe0: the picture's size, looked up in the file
    bool BuildGraph();                       // 0xc5f920: for the next file opened; starts it
    bool AddPictureBranch(IGraphBuilder *graph, const cRZString &path, Microsoft::WRL::ComPtr<IBaseFilter> &splitter);
    bool AddSoundBranch(IGraphBuilder *graph, IPin *sound); // 0xc5f460
    bool StartGraph();
    void StopGraph();              // 0xc5f7a0: and lets go of it
    bool RunBranch(Branch branch);   // 0xc60270
    bool PauseBranch(Branch branch); // 0xc60320
    IBaseFilter *RendererOf(Branch branch) const;
    uint32_t PictureStride() const { return (mWidth * 2 + 3) & ~3u; }

    volatile int32_t mRefCount = 0;
    bool mInitialized = false;
    uint32_t mDisplayWidth = 0; // nothing reads the two
    uint32_t mDisplayHeight = 0;
    uint32_t mWidth = 0;
    uint32_t mHeight = 0;
    uint32_t mBitCount = 0;
    uint32_t mUnidentified24 = 0; // UNKNOWN: not even the constructor 0xc5da30 touches it
    uint32_t mUnidentified28 = 0; // UNKNOWN: Play 0xc5f8f0 clears it; nothing reads it
    std::unique_ptr<cSampleGrabberCallback> mPictureCallback;
    std::unique_ptr<cSampleGrabberCallback> mSoundCallback;
    uint32_t mUnidentified34 = 0; // UNKNOWN: only the constructor 0xc5da30 touches it
    bool mRunning[kBranches] = {};
    float mFrameInterval = 0.0f;   // milliseconds; 0: every picture is kept
    float mLastPictureTime = 0.0f; // seconds
    cRZAutoRefCount<cIGZFile> mFile; // the one playing
    bool mStoppable = false;         // as cGZMadCowPlayer's; nothing reads it here
    alignas(8) cRZStopwatch mClock;  // in milliseconds
    std::deque<QueuedFile> mFiles;   // opened and not yet played
    const uint8_t *mPicture = nullptr; // the one to show, in mPictures
    cRZCriticalSection mGraphLock; // the graph's running, pausing and stopping
    cRZCriticalSection mDataLock;  // the pictures and the sound samples
    std::list<Picture> mPictures;  // decoded and not yet passed
    std::vector<uint8_t> mSoundRing;
    uint32_t mSoundHeld = 0;  // bytes waiting in the ring
    uint32_t mSoundTaken = 0; // bytes put in it so far; nothing reads it
    uint32_t mSoundWrite = 0;
    uint32_t mSoundRead = 0;
    cRZAutoRefCount<cIGZSnd> mSound;
    cRZAutoRefCount<cIGZSndGetElapsedTime> mSoundClock; // mSound's
    bool mSoundEnabled = true;
    // DEVIATION(init): 0xc5da30 leaves the format and mSoundDrained as they were in memory.
    gzsnd::SndDataFormat mFormat = {};
    bool mStopped = true;
    bool mSoundDrained = false; // the sound was read to its end after a Stop
    Microsoft::WRL::ComPtr<IMediaSeeking> mSeeking; // nothing asks it anything
    Microsoft::WRL::ComPtr<IMediaEvent> mEvent;
    Microsoft::WRL::ComPtr<IGraphBuilder> mGraph;
    Microsoft::WRL::ComPtr<IMediaControl> mControl;
    Microsoft::WRL::ComPtr<ISampleGrabber> mPictureGrabber;
    Microsoft::WRL::ComPtr<ISampleGrabber> mSoundGrabber;
    Microsoft::WRL::ComPtr<IBaseFilter> mPictureRenderer;
    Microsoft::WRL::ComPtr<IBaseFilter> mSoundRenderer;
    Microsoft::WRL::ComPtr<IUnknown> mUnidentifiedF8; // UNKNOWN: 0xc5f7a0 lets it go; nothing sets it

    friend struct cGZVideoDecoderDshowLayout;
};

struct cGZVideoDecoderDshowLayout {
    using T = cGZVideoDecoderDshow;
    static_assert(sizeof(T) == 0x100);
    static_assert(offsetof(T, mRefCount) == 0x08 && offsetof(T, mInitialized) == 0x0c && offsetof(T, mWidth) == 0x18);
    static_assert(offsetof(T, mPictureCallback) == 0x2c && offsetof(T, mSoundCallback) == 0x30 && offsetof(T, mRunning) == 0x38);
    static_assert(offsetof(T, mFrameInterval) == 0x3c && offsetof(T, mFile) == 0x44 && offsetof(T, mStoppable) == 0x48);
    static_assert(offsetof(T, mClock) == 0x50 && offsetof(T, mFiles) == 0x68 && offsetof(T, mPicture) == 0x7c);
    static_assert(offsetof(T, mGraphLock) == 0x80 && offsetof(T, mDataLock) == 0x88 && offsetof(T, mPictures) == 0x90);
    static_assert(offsetof(T, mSoundRing) == 0x98 && offsetof(T, mSoundHeld) == 0xa4 && offsetof(T, mSoundRead) == 0xb0);
    static_assert(offsetof(T, mSound) == 0xb4 && offsetof(T, mSoundClock) == 0xb8 && offsetof(T, mSoundEnabled) == 0xbc);
    static_assert(offsetof(T, mFormat) == 0xc0 && offsetof(T, mStopped) == 0xd4 && offsetof(T, mSoundDrained) == 0xd5);
    static_assert(offsetof(T, mSeeking) == 0xd8 && offsetof(T, mGraph) == 0xe0 && offsetof(T, mPictureGrabber) == 0xe8);
    static_assert(offsetof(T, mSoundRenderer) == 0xf4 && offsetof(T, mUnidentifiedF8) == 0xf8);
};

// A player that is also a window, which shows the movie over its whole area. Counted as a window.
class cGZVideoDecoderDshowWin : public cGZVideoDecoderDshow, public cGZWin {
public:
    static cIGZVideoDecoder *__cdecl Create(); // 0xc5a1f0: class 0x6c574f25

    ~cGZVideoDecoderDshowWin() noexcept override; // the deleting destructor 0xc5a0c0

    bool QueryInterface(uint32_t riid, void **out) override;  // 0xc5f050
    uint32_t AddRef() override { return cGZWin::AddRef(); }   // 0xc5a130
    uint32_t Release() override { return cGZWin::Release(); } // 0xc5a2d0

    // The decoder's Init and Shutdown are the window's Activate and Teardown, which its parent calls.
    bool Init() override;                            // 0xc5eee0
    bool Shutdown() override;                        // 0xc5f790
    bool Activate() override { return Init(); }      // 0xc5a272
    bool Teardown() override { return Shutdown(); }  // 0xc5a388
    void SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom) override; // 0xc5a330
    bool Draw() override;                                                            // 0xc5e890
};
static_assert(sizeof(cGZVideoDecoderDshowWin) == 0x1f8);
