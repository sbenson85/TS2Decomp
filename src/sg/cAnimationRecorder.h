#pragma once
#include "game/owned.h"
#include "game/vtable.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/RZCOMDllDirectorShape.h" // rz::cRZStringMember
#include "rz/cRZStopwatch.h"
#include "gz/PadSlots.h" // padslots::PurePadAfter
#include "sg/SGLightingReceivers.h"

#include <windows.h>
#include <vfw.h>

#include <cstddef>
#include <cstdint>
#include <list>
#include <vector>

class cIGZString;
namespace nGZEvent {
class cIGZEventReflector;
}
namespace nGZGraphic4 {
class cITexture;
}

// nTSSG::cAnimationRecorder (lanes 261128b scout, 261128c class, 261128f Start; docs/subsystems/animation/recorder.md): the game's
// video capture, behind the live-mode toolbar's "record a movie" window (cTSWinAnimationRecorder). Start (slot 3)
// reads VideoCapture.ini, opens the AVI file and its streams, the codec and the GPU readback (cImageReadback) and asks
// the scene graph to render a capture texture each frame (a request in the capture queue); the window's frame callback
// then calls CaptureFrame, which reads the texture back (24-bit rows or YUV planes), compresses it (ICSeqCompressFrame)
// and writes it to the video stream. Without audio capture the game step is fixed (1000 / fps ms, +0x44) and the game
// clock is driven by the capture: one step per frame written, the clock's override time set to it. AddAudio packs sound into the audio
// stream. Stop lets everything go. RVAs are 1.18.0.187.
//
// The AVIFIL32 and MSVFW32 calls go through the game's import address table (ImportSlot; in the harness the test
// points those slots at its stand-ins, so both sides call the same script).
namespace nTSSG {

class cICustomAnimTimer2;
class cImageReadback;

// The preferred capture codec's fcc: Start writes it, CollectCodec reads it.
TS2_OWNED_STATIC(uint32_t, 1009c54);

// The recorder's interface (iid 0x6ccef68e, vtable 0xdbbee8, 15 slots): a cIGZUnknown with the recording's controls and
// counters. The window (cTSWinAnimationRecorder) holds it and calls it only through these slots.
class cIAnimationRecorder : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x6ccef68e;

    // 3 (ret 0xc): opens the recording. The three arguments (by their names a capture rectangle, a mode and a file
    // name) are not read by the game's recorder: the size, quality and file come from VideoCapture.ini and the options.
    virtual bool Start(const int32_t *rect, int32_t mode, const cRZString *fileName) = 0;
    virtual void Stop() = 0;                          // 4: everything let go; no result (eax not set)
    virtual bool CaptureFrame() = 0;                  // 5: false on a failure (Status says which)
    virtual void AddAudio(uint32_t count, uint8_t *samples) = 0; // 6 (ret 8): count 4-byte frames of 16-bit samples
    virtual bool Pause() = 0;                         // 7: always true
    virtual bool Resume() = 0;                        // 8: always true
    virtual uint32_t FrameIndex() = 0;                // 9: the next frame's index in the stream
    virtual uint32_t FramesWritten() = 0;             // 10
    virtual uint32_t FramesPerSecond() = 0;           // 11
    virtual const cIGZString *FileName() = 0;         // 12: the output file's name
    virtual uint32_t Status() = 0;                    // 13: 0 fine, 1 readback failed or device lost, 2 no compressor, 3 other
    virtual ~cIAnimationRecorder() = default;         // 14 (the deleting destructor)
};

// The system service's (nTSSG::cTSSGSystem, the state service GetCachedStateService returns) slots the recorder calls.
class cITSSGSystemRecorderFixedStep : public vtable_detail::Pad<18> {
public:
    virtual void SetFixedStep(uint32_t step) = 0; // 18: 0x254d60 ([+0x38] = step): the scene's fixed frame step, 0 none
};
class cITSSGSystemRecorderTimer : public padslots::PurePadAfter<cITSSGSystemRecorderFixedStep, 33> {
public:
    virtual cICustomAnimTimer2 *GetAnimTimer() = 0; // 52: shared_vf_24ad70: the game's animation clock (not counted)
};
class cICaptureQueue;
class cITSSGSystemRecorderView : public padslots::PurePadAfter<cITSSGSystemRecorderTimer, 14> {
public:
    virtual cICaptureQueue *GetCaptureQueue() = 0; // 67: 0x247f80: the render-to-texture request queue (not counted)
};

// A capture request (0x18 bytes, the recorder's +0x198): Start fills it and adds it to the queue; the scene graph
// renders into the surface each frame and sets ready (or failed).
struct cCaptureRequest {
    void *mSurface;     // +0x00 the capture texture's level 0 target surface
    int32_t mRect[4];   // +0x04 0, 0, width, height
    uint8_t mFlags[2];  // +0x14 Start writes 1, 1 (the word 0x101)
    bool mReady;        // +0x16 a frame rendered
    bool mFailed;       // +0x17 the render failed
};
static_assert(sizeof(cCaptureRequest) == 0x18, "cCaptureRequest layout");

// The capture queue (the service's slot 67): a cIGZUnknown with requests added (slot 9, Start) and removed (slot 10, Stop).
class cICaptureQueue : public padslots::PurePadAfter<cIGZUnknown, 6> {
public:
    virtual bool AddRequest(cCaptureRequest *request) = 0;    // 9
    virtual bool RemoveRequest(cCaptureRequest *request) = 0; // 10
};

// 0x37b670's object. Layout (0x1b0 bytes; the compiler's, checked below):
//   +0x00 cIAnimationRecorder vptr (0xdbbee8), +0x04 cIGZMessageTarget2 vptr (0xdbbf28; slots 0-2 thunks, 3 DoMessage)
class cAnimationRecorder : public cIAnimationRecorder, public cIGZMessageTarget2 {
public:
    // The codec the player picked last (the global 0x1009c54); the codec list leaves it out.
    static uint32_t &PreferredCodec() { return ts2_rva_1009c54; }

public:
    static constexpr uint32_t kSize = 0x1b0;
    static constexpr uint32_t kIid = cIAnimationRecorder::kIid;
    static constexpr uint32_t kMessageTargetIid = 0x452294aa;
    static constexpr uint32_t kTextureClass = 0xbb892198, kTextureIid = 0x5b891e1e; // the capture texture's
    static constexpr uint32_t kGraphicsMessage = 0xed6c1159; // the framework's graphics message
    static constexpr uint32_t kDeviceEvent = 0x9b6c3e15;     // its data 1 for a device event (data 3 its record)
    static constexpr uint32_t kDeviceLost = 4;               // the record's word 1 when the device was lost
    static constexpr uint32_t kAudioBytes = 0x800, kAudioFlushAt = 0x400; // the audio buffer and its flush level
    static constexpr HRESULT kNoFrame = AVIERR_COMPRESSOR; // 0x80044070, CaptureFrame's code for no compressed frame

    // 0x37adb0: the members as declared (strings empty, the stopwatch in milliseconds), then the ini defaults: the
    // output directory 0x1009c78 ("Movies") and base name 0x1009c74 ("movie"), the audio buffer (0x800 zero bytes), and
    // the codec settings (COMPVARS) zeroed.
    cAnimationRecorder();
    // 0x37b0c0: the members in reverse (the buffers, strings, list and counted pointers let go); no Stop.
    ~cAnimationRecorder() noexcept override; // slot 14 (0x37b3a0 deleting, operator delete 0x1b0)
    cAnimationRecorder(const cAnimationRecorder &) = delete;
    cAnimationRecorder &operator=(const cAnimationRecorder &) = delete;

    // 0x37b670 (cdecl): the director's factory (class 0x8ccef6a6): a new recorder (null when out of memory).
    static cAnimationRecorder *__cdecl Create();

    // cIGZUnknown. 0 (0x37e320, ret 8): ids 1 and 0x6ccef68e answer the object, 0x452294aa the message face, each
    // AddRef'd; any other id false with *ppv untouched. 1 (shared_vf_146a40, not hooked): ++count. 2 (0x37e620): at a
    // count of 1 the deleting destructor (the count left at 1), else --count.
    bool QueryInterface(uint32_t riid, void **ppv) override;
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override;

    // 3 (0x37b8d0, ret 0xc; the arguments unused): already recording: true. Reads VideoCapture.ini (in the directory
    // of app option 0xade2e3ba) and the options' video settings: a multisampled device refused unless AllowAntialiasing
    // (status 4); the file <Folder>/<FilenameBase>NNN.avi (the first unused number); the codec list (PreferredCodec,
    // default VP60, then the [Codecs] keys); quality and size from the options (videoCaptureQuality 1-4,
    // videoCaptureSize 1-3) through the tables, then the ini's GlobalSettings / <size>Settings /
    // <quality>QualitySettings / <size><quality>Settings lists (ParseCodecSettings); the audio keys. Then the capture
    // size (within the back buffer, multiples of 8), the AVI file (an old one deleted) and video stream (the first codec
    // the file takes), the readback, the codec (the first that opens and takes YV12 or 24-bit rows; none: the player
    // told, quality set to 4 and message 0xdd0342c posted; quality 4: none searched), its sequence, the audio stream,
    // the capture texture, the device-event reflector and the capture request. Failures: false, with the AVI/codec
    // ones' status and Stop; the device not ready status 1 without Stop; the readback, texture or queue missing false
    // only.
    bool Start(const int32_t *rect, int32_t mode, const cRZString *fileName) override;
    // 4 (0x37e6b0): with a fixed step, when recording and not paused, the game clock handed back (as Pause); the
    // device-event reflector reset and dropped, the request taken out of the queue, the texture's device resource
    // released and the texture dropped, the streams and file released (AVIFileExit when inited), the readback's
    // resources let go and the readback dropped, the codec's sequence ended, closed and freed.
    void Stop() override;
    // 5 (0x37e380): the frame due (from the stopwatch and fps; with a fixed step never past the next one) read back from
    // the capture texture, compressed when compressing, and written as frame `due` (a key frame as the codec says).
    // Not recording or a failed render: status 3. Paused, no render yet or no frame due: true, nothing written.
    bool CaptureFrame() override;
    // 6 (0x37b6e0, ret 8): count frames of big-endian 16-bit sample pairs at samples, packed in place to the stream's
    // format (stereo: the pairs byte-swapped; mono: their mean), buffered to kAudioBytes and written (FlushAudio).
    // Nothing while paused, after a failure, or without an audio stream.
    void AddAudio(uint32_t count, uint8_t *samples) override;
    bool Pause() override;  // 7 (0x37e280): the stopwatch stopped; with a fixed step, the game clock handed back
    bool Resume() override; // 8 (0x37e640): the stopwatch restarted; with a fixed step, the clock driven again

    // 9-13: folded getters (shared_vf_1694c0, _1674b0, _254bb0, _158f90, _255730), our overrides, not hooked.
    uint32_t FrameIndex() override { return mFrame; }
    uint32_t FramesWritten() override { return mFramesWritten; }
    uint32_t FramesPerSecond() override { return mFramesPerSecond; }
    const cIGZString *FileName() override { return mFileName.value.AsInterface(); }
    uint32_t Status() override { return mStatus; }

    // cIGZMessageTarget2 (this = object + 4). 3 (0x37b5c0, ret 4): a graphics message (0xed6c1159) answers true; when
    // its standard face's data 1 is a device event (0x9b6c3e15) whose record (data 3) says the device was lost (word
    // 1 == 4), the status becomes 1. Other messages: false.
    bool DoMessage(void *message) override;

    // 0x37e880 (__thiscall, ret 4; this unused): an AVI/VfW result as a status: 0 fine, 2 for AVIERR_FILEWRITE
    // (0x8004406e) and AVIERR_FILEOPEN (0x8004406f), 3 for anything else.
    uint32_t AviErrorToStatus(HRESULT result);
    // 0x37e8b0: the buffered audio written at the audio position (the bytes over the frame size as samples); the
    // position advanced and the buffer emptied. A failure: the status from it, false (the buffer kept).
    bool FlushAudio();
    // 0x37b3d0 (called by Start): the capture texture made (a render target of the closest 24-bit colour format, the
    // capture size fitted to the device; the size once more without the power-of-two rounding when that came out
    // smaller). True when there is one; false when no format or size fits.
    bool EnsureCaptureTexture();

    // 0x37dcc0 (cdecl): a codec settings list ("key: value" items joined by commas; keys case-insensitive, trimmed)
    // applied: size ("W x H"), fps, datarate and keyinterval to the outputs; minq, maxq, vbr, keyinterval and mode into
    // the VP6 codec's state block (+0x94, +0x18, +0xbc, +0x38, +0xb8); reset writes the block's defaults. Other keys and
    // empty items are skipped.
    static void __cdecl ParseCodecSettings(const char *text, void *codecState, uint32_t *width, uint32_t *height,
                                           uint32_t *fps, uint32_t *dataRate, uint32_t *keyInterval);
    // 0x37b880 (cdecl; cRZIniFile::ForEachKey's callback over [Codecs]): the value's first four characters as an fcc,
    // appended to the list (a std::list<uint32_t>) unless it is the preferred codec.
    static void __cdecl CollectCodec(const cIGZString *key, const cIGZString *value, void *list);

    // Members in the original's offset order (the constructor's and destructor's orders follow it).
    cRZAutoRefCount<cICaptureQueue> mCaptureQueue;        // +0x08 the service's capture queue (Start)
    cRZAutoRefCount<nGZGraphic4::cITexture> mTexture;    // +0x0c the capture texture (EnsureCaptureTexture)
    uint32_t mRefCount = 0;                              // +0x10
    bool mStarted = false;                               // +0x14 Start succeeded
    bool mAviInited = false;                             // +0x15 AVIFileInit called
    bool mCompressing = false;                           // +0x16 ICSeqCompressFrameStart called
    rz::cRZStringMember mFileName;                       // +0x18 the output file's path
    uint32_t mFrame = 0;                                 // +0x38 the next frame's stream index
    uint32_t mFramesWritten = 0;                         // +0x3c
    uint32_t mClockTime;                                 // +0x40 the game clock's time (fixed step; set before use)
    uint32_t mFixedStep = 0;                             // +0x44 ms of game time per frame, 0 real time
    PAVIFILE mFile = nullptr;                            // +0x48
    PAVISTREAM mVideoStream = nullptr;                   // +0x4c
    PAVISTREAM mAudioStream = nullptr;                   // +0x50
    PAVISTREAM mThirdStream = nullptr;                   // +0x54 released by Stop; Start leaves it null
    // UNKNOWN: the constructor 0x37adb0 zeroes it; nothing else in the class reads or writes it
    uint32_t mUnidentified58 = 0;                        // +0x58
    uint32_t mAudioPosition;                             // +0x5c the audio stream's next sample (Start sets it)
    uint32_t mChannels = 1;                              // +0x60 input samples per frame (AddAudio's step)
    bool mStereo = false;                                // +0x64 the audio stream's format is stereo
    uint32_t mFramesPerSecond = 10;                      // +0x68
    uint32_t mStatus = 0;                                // +0x6c Status
    std::vector<char> mFrameBuffer;                      // +0x70 the read-back frame (16 bytes extra for alignment)
    cRZAutoRefCount<cImageReadback> mReadback;           // +0x7c
    cRZAutoRefCount<nGZEvent::cIGZEventReflector> mDeviceReflector; // +0x80 the device events' reflector (Start)
    std::list<uint32_t> mList;                           // +0x84 the codec fccs to try (Start: preferred first, then [Codecs])
    uint32_t mPadding8c;                                 // +0x8c before the 8-aligned stopwatch
    struct OwnedStopwatch : cRZStopwatch {
        OwnedStopwatch() { Construct(4); } // milliseconds; no destructor work (0x140fe0)
        OwnedStopwatch(const OwnedStopwatch &) = delete;
        OwnedStopwatch &operator=(const OwnedStopwatch &) = delete;
    };
    OwnedStopwatch mStopwatch;                           // +0x90 the recording's real time (stopped while paused)
    uint32_t mStartElapsed = 0;                          // +0xa8 the stopwatch at frame 0
    rz::cRZStringMember mDirectory;                      // +0xac the output directory (ini "Folder" under the movies directory)
    rz::cRZStringMember mBaseName;                       // +0xcc the file name prefix (ini "FilenameBase")
    bool mPaused = false;                                // +0xec
    uint32_t mQuality = 7500;                            // +0xf0 the codec quality (from the options' quality choice)
    uint32_t mDataRate = 300;                            // +0xf4 the data rate asked of a crunching codec (0 none)
    uint32_t mKeyInterval = 5;                           // +0xf8 frames between key frames
    bool mAudioCapture = true;                           // +0xfc an audio stream (off: the game clock follows the capture)
    std::vector<char> mAudioBuffer;                      // +0x100 kAudioBytes
    uint32_t mAudioPending = 0;                          // +0x10c bytes buffered
    bool mNoFillFrames = true;                           // +0x110 ini NoFillFrames (not read by the class's own code)
    // UNKNOWN: the constructor 0x37adb0 sets 50; nothing in the class reads it
    uint32_t mUnidentified114 = 50;                      // +0x114
    uint32_t mWidth = 0;                                 // +0x118 the capture size
    uint32_t mHeight = 0;                                // +0x11c
    BITMAPINFOHEADER mFormat;                            // +0x120 the input frame's format (Start)
    std::vector<char> mCompressedFormat;                 // +0x148 the video stream's format (the codec's output)
    COMPVARS mCompVars;                                  // +0x154 the codec (Start; zeroed by the constructor)
    uint32_t mFrameSizeLimit;                            // +0x194 0: none (0xffffff asked of the codec)
    cCaptureRequest mRequest;                            // +0x198 the capture request (Start)
};

static_assert(offsetof(cAnimationRecorder, mCaptureQueue) == 0x08, "cAnimationRecorder layout");
static_assert(offsetof(cAnimationRecorder, mFileName) == 0x18, "cAnimationRecorder layout");
static_assert(offsetof(cAnimationRecorder, mClockTime) == 0x40, "cAnimationRecorder layout");
static_assert(offsetof(cAnimationRecorder, mStatus) == 0x6c, "cAnimationRecorder layout");
static_assert(offsetof(cAnimationRecorder, mList) == 0x84, "cAnimationRecorder layout");
static_assert(offsetof(cAnimationRecorder, mStopwatch) == 0x90, "cAnimationRecorder layout");
static_assert(offsetof(cAnimationRecorder, mDirectory) == 0xac, "cAnimationRecorder layout");
static_assert(offsetof(cAnimationRecorder, mPaused) == 0xec, "cAnimationRecorder layout");
static_assert(offsetof(cAnimationRecorder, mAudioBuffer) == 0x100, "cAnimationRecorder layout");
static_assert(offsetof(cAnimationRecorder, mWidth) == 0x118, "cAnimationRecorder layout");
static_assert(offsetof(cAnimationRecorder, mFormat) == 0x120, "cAnimationRecorder layout");
static_assert(offsetof(cAnimationRecorder, mCompVars) == 0x154, "cAnimationRecorder layout");
static_assert(offsetof(cAnimationRecorder, mFrameSizeLimit) == 0x194, "cAnimationRecorder layout");
static_assert(offsetof(cAnimationRecorder, mRequest) == 0x198, "cAnimationRecorder layout");
static_assert(sizeof(cAnimationRecorder) == cAnimationRecorder::kSize, "cAnimationRecorder: 0x1b0 bytes");

// The constructor's own symbol (the hook's target; /alternatename in the .cpp).
extern "C" const uint8_t AN_cAnimationRecorder_Constructor;

// The hooks' entries for the virtuals (this in ecx: __fastcall with the dummy edx), forwarded with qualified calls.
struct cAnimationRecorderAdapters {
    static cAnimationRecorder *__fastcall Destruct(cAnimationRecorder *self, void *);
    static cAnimationRecorder *__fastcall DeletingDestructor(cAnimationRecorder *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(cAnimationRecorder *self, void *, uint32_t riid, void **ppv);
    static uint32_t __fastcall Release(cAnimationRecorder *self, void *);
    static bool __fastcall Start(cAnimationRecorder *self, void *, const int32_t *rect, int32_t mode,
                                 const cRZString *fileName);
    static void __fastcall Stop(cAnimationRecorder *self, void *);
    static bool __fastcall CaptureFrame(cAnimationRecorder *self, void *);
    static void __fastcall AddAudio(cAnimationRecorder *self, void *, uint32_t count, uint8_t *samples);
    static bool __fastcall Pause(cAnimationRecorder *self, void *);
    static bool __fastcall Resume(cAnimationRecorder *self, void *);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
};

} // namespace nTSSG
