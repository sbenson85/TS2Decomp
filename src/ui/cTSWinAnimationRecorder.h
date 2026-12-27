#pragma once
#include "gz/PadSlots.h"
#include "game/owned.h"
#include "game/vtable.h"
#include "gz/cGZEventReflector.h"
#include "gz/cGZWin.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/RZCOMDllDirectorShape.h" // rz::cRZStringMember
#include "rz/cRZStopwatch.h"
#include "sg/cAnimationRecorder.h"

#include <cstddef>
#include <cstdint>
#include <set>
#include "rz/MessageIdSet.h"

class cIGZScriptableControlSet;
class cIGZString;

// cTSWinAnimationRecorder (lane 261129a; docs/subsystems/animation/recorder.md, row R4):
// the video-capture control window created by cTSMainToolbar::DoMessage (0x61ce50).
// Size 0x260 bytes, built for size (/O1).
//
// Faces (RTTI order):
//   +0x000 cGZWin (vtable 0xdfbb28, 174 slots: cGZWin's 0..172 + Show at 173; deleting dtor at slot 170)
//   +0x0f8 cITSWinAnimationRecorder (vtable 0xdfbde4, 4 slots: QI/AddRef/Release thunks, GetLastMovieFileName at 3)
//   +0x0fc cIGZMessageTarget2 (vtable 0xdfbdf8, 4 slots: QI/AddRef/Release thunks, DoMessage at 3)
//
// Standalone shape: real C++ inheritance with compiler-emitted vtables and adjustor thunks. Inherited cGZWin slots
// that are verified in src/gz/cGZWin.h or trivial folded bodies are implemented directly on cGZWin; the
// remaining unverified cGZWin base slots forward through OriginalFunction (listed on the constructor's status entry).
// RVAs are 1.18.0.187.

// cITSWinAnimationRecorder (+0xf8 face, vtable 0xdfbde4, 4 slots).
class cITSWinAnimationRecorder : public cIGZUnknown {
public:
    virtual cRZString *GetLastMovieFileName() = 0; // slot 3 (0x776028: this + 0x9c = obj + 0x194)
};

// Minimal typed interfaces for external receivers whose verified slot arities come from the image's classes.
namespace winrec_detail {

// cGZFontSys (iid 0x673960, vtable 0xe50968): slot 11 (0x91025c, ret 0x14) loads/selects a font.
class cIGZFontSysRecorder : public padslots::PadAfter<cIGZUnknown, 8> {
public:
    virtual void *CreateFont(const cRZString *name, uint32_t style, uint32_t size, uint32_t flags,
                             uint32_t flag2) = 0; // slot 11 (+0x2c)
};

// cGZSndEaRenderer (iid 0x899b182d, vtable 0xe7ffe0): slots 6 (0xb13cef, ret 4) and 7 (0xb13d08, ret 0).
class cIGZSndEaRendererRecorder : public padslots::PadAfter<cIGZUnknown, 3> {
public:
    using AudioTapFn = void(__cdecl *)(uint32_t, uint32_t, uint32_t, uint8_t *);
    virtual bool SetAudioTap(AudioTapFn callback) = 0; // slot 6 (+0x18)
    virtual bool ClearAudioTap() = 0;                  // slot 7 (+0x1c)
};

// cGZWinBtn (iid 0x8810, vtable 0xe53e14): slot 3 (0x1c04e0, ret 0) returns the cIGZWin face.
class cIGZWinControlAsWin : public cIGZUnknown {
public:
    virtual void *AsIGZWin() = 0; // slot 3 (+0x0c)
};

// cGZWinTextEdit (+248 face, vtable 0xe56404): slot 47 (0x1c1c61, ret 4) copies text into a cIGZString.
class cIGZWinTextEditRecorder : public padslots::PadAfter<cIGZUnknown, 44> {
public:
    virtual void GetText(cRZString *out) = 0; // slot 47 (+0xbc)
};

// Property/testing service (iid 0x6bb22f38 from AcquireTestingService): slot 3 (+0x0c, ret 0) returns property set.
class cITestingServiceRecorder : public cIGZUnknown {
public:
    virtual void *GetProperties() = 0; // slot 3 (+0x0c)
};

} // namespace winrec_detail

// Owned statics (.data of 1.18.0.187; verified via tools/xrefs.py).
// 0x10dea58: active recorder fed by AudioCallback (only referenced at 0x7764a3, 0x7766a0).
// 0x10dea12: slow-FPS warning already shown flag (only referenced at 0x77683a, 0x7768db).
// 0x10f51c0: cached cIGZFontSys pointer (0x9c59ad; only referenced at 0x9c59b2, 0x9c59c9, 0x9c59d3).
TS2_OWNED_STATIC(nTSSG::cIAnimationRecorder *, 10dea58);
TS2_OWNED_STATIC(bool, 10dea12);
TS2_OWNED_STATIC(winrec_detail::cIGZFontSysRecorder *, 10f51c0);

// cTSWinAnimationRecorder: the animation recorder control window (0x260 bytes).
class cTSWinAnimationRecorder : public cGZWin, public cITSWinAnimationRecorder, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x260;
    static constexpr uint32_t kIidMessageTarget2 = 0x452294aa;
    static constexpr uint32_t kIidMessage2Standard = 0x65297976;
    static constexpr uint32_t kIidGZWin = 0x22ba0121;
    static constexpr uint32_t kIidGZWinBtn = 0x8810;
    static constexpr uint32_t kClsidMessage2Standard = 0x46df45e7;
    static constexpr uint32_t kClsidAnimationRecorder = 0x8ccef6a6;
    static constexpr uint32_t kClsidEventReflector = 0xad6c43e8;
    static constexpr uint32_t kIidEventReflector = 0xad6c43f1;
    static constexpr uint32_t kScriptId = 0x8c364b98;
    static constexpr uint32_t kControlPauseBtn = 0x80293a3;
    static constexpr uint32_t kControlStopBtn = 0x80293a4;
    static constexpr uint32_t kControlPauseToggleA = 0x4cbde9f4;
    static constexpr uint32_t kControlPauseToggleB = 0xad9123ff;
    static constexpr uint32_t kControlReadout = 0xace2cd87;
    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kMsgToggleRecord = 0xecc08534;
    static constexpr uint32_t kMsgTogglePause = 0xecc0851b;
    static constexpr uint32_t kMsgGraphics = 0xed6c1159;
    static constexpr uint32_t kMsgCloseWithFlag = 0x2ccf4bf9;
    static constexpr uint32_t kEventScreenResize = 0x3b6decd1;

    static nTSSG::cIAnimationRecorder *&ActiveRecorder() { return ts2_rva_10dea58; }
    static bool &SlowFpsWarned() { return ts2_rva_10dea12; }
    static winrec_detail::cIGZFontSysRecorder *&CachedFontSys() { return ts2_rva_10f51c0; }

    cTSWinAnimationRecorder();                // 0x775645
    ~cTSWinAnimationRecorder() noexcept override; // body 0x77589b; slot 170 deleting 0x7759bc
    cTSWinAnimationRecorder(const cTSWinAnimationRecorder &) = delete;
    cTSWinAnimationRecorder &operator=(const cTSWinAnimationRecorder &) = delete;

    // cIGZUnknown (shared across all three faces; compiler emits the +0xf8 and +0xfc adjustor thunks)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0: 0x7762b5 (thunks 0x7762e3, 0x7762ee)
    uint32_t AddRef() override;                              // 1: shared_vf_5c51e0 -> 0x15e520 (++[+0xc])
    uint32_t Release() override;                             // 2: shared_vf_5c6ab2 -> 0x932619

    // cGZWin overrides
    bool Activate() override;                                // 4: 0x776042
    bool Teardown() override;                                // 5: 0x7763a2
    void Hide() override;                                    // 85: 0x77602f
    bool OnMouseDown(int32_t x, int32_t y, uint32_t keys) override; // 155: 0x775f38
    bool OnMouseUp(int32_t x, int32_t y, uint32_t keys) override;   // 157: 0x775fa7
    bool OnMouseMove(int32_t x, int32_t y, uint32_t keys) override; // 159: 0x775f5e
    bool OnTick(uint32_t a) override;                        // 164: 0x775fc0
    bool OnCommand(uint32_t cmd, uint32_t id) override;      // 165: 0x775e4a

    // New primary virtual slot (slot 173)
    virtual void Show();                                     // 173: 0x776378

    // cITSWinAnimationRecorder (+0xf8 face)
    cRZString *GetLastMovieFileName() override;              // +0xf8 slot 3: 0x776028

    // cIGZMessageTarget2 (+0xfc face)
    bool DoMessage(void *message) override;                  // +0xfc slot 3: 0x775a3c

    // Non-virtual members
    void CloseWindow(bool warn);                             // 0x7759de (ret 4)
    void ShowError();                                        // 0x775bf5
    void SanitizeFileName(cRZString *name);                  // 0x775d72 (ret 4; this unused)
    void PauseRecording();                                   // 0x776277
    void CaptureAndUpdate();                                 // 0x7762f9
    void ResumeRecording();                                  // 0x776343
    void StartRecording();                                   // 0x7764b9
    void StopRecording(bool warn);                           // 0x77674b (ret 4)
    void UpdateReadout();                                    // 0x776996
    void Relayout();                                         // 0x776a81

    // 0x7764a1 (__cdecl): audio tap callback registered on cIGZSndEaRenderer; forwards (count, samples) to recorder.
    static void __cdecl AudioCallback(uint32_t unused1, uint32_t count, uint32_t unused3, uint8_t *samples);

    // Members in exact original layout and construction order (+0x100..+0x25f).
    cRZAutoRefCount<cIGZUnknown> mScript;                    // +0x100 cIGZScriptableControlSet
    cIGZUnknown *mTextEdit = nullptr;                        // +0x104 cIGZWinTextEdit (released in Teardown)
    struct OwnedInitString {
        union {
            cRZString value;
        };
        explicit OwnedInitString(const char *text) { value.Construct(text); }
        ~OwnedInitString() { value.Destruct(); }
        OwnedInitString(const OwnedInitString &) = delete;
        OwnedInitString &operator=(const OwnedInitString &) = delete;
    };
    OwnedInitString mAnimationDir;                           // +0x108 "Animation"
    cIGZUnknown *mControl128 = nullptr;                      // +0x128 (released in Teardown)
    OwnedInitString mString12c;                              // +0x12c "0"
    cIGZUnknown *mPauseButton = nullptr;                     // +0x14c cIGZWinBtn (non-owning in Activate)
    cIGZUnknown *mStartButton = nullptr;                     // +0x150 cIGZWinBtn (released in Teardown)
    cIGZUnknown *mStopButton = nullptr;                      // +0x154 cIGZWinBtn (released in Teardown)
    cIGZUnknown *mControl158 = nullptr;                      // +0x158 (released in Teardown)
    // Unused: only the ctor (0x775645) touches it.
    uint32_t mUnidentified15c = 0;                           // +0x15c
    int32_t mDragStartX = 0;                                 // +0x160
    int32_t mDragStartY = 0;                                 // +0x164
    rz::cRZStringMember mMoviesPath;                         // +0x168
    uint32_t mUnused188;                                     // +0x188 unwritten by ctor
    MessageIdSet mMessageIds;                          // +0x18c 17 message ids registered in Activate
    rz::cRZStringMember mLastMovieFileName;                  // +0x194 returned by cITSWinAnimationRecorder slot 3
    rz::cRZStringMember mString1b4;                          // +0x1b4
    rz::cRZStringMember mMoviePrefix;                        // +0x1d4
    rz::cRZStringMember mReadoutPrefix;                      // +0x1f4
    int32_t mQualityMode = 2;                                // +0x214
    bool mPaused = false;                                    // +0x218
    bool mRecording = false;                                 // +0x219
    bool mErrorShown = false;                                // +0x21a
    uint32_t mFrameCount = 0;                                // +0x21c
    int32_t mCaptureRect[4] = {0, 0, 0, 0};                  // +0x220
    uint32_t mMaxRecordingSeconds;                           // +0x230 unwritten by ctor; set in StartRecording
    uint32_t mUnused234;                                     // +0x234 unwritten by ctor
    struct OwnedStopwatch : cRZStopwatch {
        OwnedStopwatch() { Construct(4); }
        ~OwnedStopwatch() {}
        OwnedStopwatch(const OwnedStopwatch &) = delete;
        OwnedStopwatch &operator=(const OwnedStopwatch &) = delete;
    };
    OwnedStopwatch mStopwatch;                               // +0x238
    // Unused: only the ctor (0x775645) touches them.
    uint32_t mUnidentified250 = 0;                           // +0x250
    uint32_t mUnidentified254 = 0;                           // +0x254
    cRZAutoRefCount<nTSSG::cIAnimationRecorder> mRecorder;   // +0x258
    cRZAutoRefCount<nGZEvent::cIGZEventReflector> mEventReflector; // +0x25c
};

static_assert(offsetof(cTSWinAnimationRecorder, mScript) == 0x100, "cTSWinAnimationRecorder layout");
static_assert(offsetof(cTSWinAnimationRecorder, mAnimationDir) == 0x108, "cTSWinAnimationRecorder layout");
static_assert(offsetof(cTSWinAnimationRecorder, mString12c) == 0x12c, "cTSWinAnimationRecorder layout");
static_assert(offsetof(cTSWinAnimationRecorder, mPauseButton) == 0x14c, "cTSWinAnimationRecorder layout");
static_assert(offsetof(cTSWinAnimationRecorder, mMoviesPath) == 0x168, "cTSWinAnimationRecorder layout");
static_assert(offsetof(cTSWinAnimationRecorder, mMessageIds) == 0x18c, "cTSWinAnimationRecorder layout");
static_assert(offsetof(cTSWinAnimationRecorder, mLastMovieFileName) == 0x194, "cTSWinAnimationRecorder layout");
static_assert(offsetof(cTSWinAnimationRecorder, mMoviePrefix) == 0x1d4, "cTSWinAnimationRecorder layout");
static_assert(offsetof(cTSWinAnimationRecorder, mReadoutPrefix) == 0x1f4, "cTSWinAnimationRecorder layout");
static_assert(offsetof(cTSWinAnimationRecorder, mQualityMode) == 0x214, "cTSWinAnimationRecorder layout");
static_assert(offsetof(cTSWinAnimationRecorder, mPaused) == 0x218, "cTSWinAnimationRecorder layout");
static_assert(offsetof(cTSWinAnimationRecorder, mRecording) == 0x219, "cTSWinAnimationRecorder layout");
static_assert(offsetof(cTSWinAnimationRecorder, mErrorShown) == 0x21a, "cTSWinAnimationRecorder layout");
static_assert(offsetof(cTSWinAnimationRecorder, mFrameCount) == 0x21c, "cTSWinAnimationRecorder layout");
static_assert(offsetof(cTSWinAnimationRecorder, mCaptureRect) == 0x220, "cTSWinAnimationRecorder layout");
static_assert(offsetof(cTSWinAnimationRecorder, mMaxRecordingSeconds) == 0x230, "cTSWinAnimationRecorder layout");
static_assert(offsetof(cTSWinAnimationRecorder, mStopwatch) == 0x238, "cTSWinAnimationRecorder layout");
static_assert(offsetof(cTSWinAnimationRecorder, mRecorder) == 0x258, "cTSWinAnimationRecorder layout");
static_assert(offsetof(cTSWinAnimationRecorder, mEventReflector) == 0x25c, "cTSWinAnimationRecorder layout");
static_assert(sizeof(cTSWinAnimationRecorder) == cTSWinAnimationRecorder::kSize, "cTSWinAnimationRecorder: 0x260 bytes");

// Hook adapters (this in ecx: __fastcall with dummy edx) using qualified calls for virtuals.
struct cTSWinAnimationRecorderAdapters {
    static cTSWinAnimationRecorder *__fastcall Construct(void *memory, void *);
    static void __fastcall Destruct(cTSWinAnimationRecorder *self, void *);
    static cTSWinAnimationRecorder *__fastcall DeletingDestructor(cTSWinAnimationRecorder *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(cTSWinAnimationRecorder *self, void *, uint32_t riid, void **ppv);
    static bool __fastcall Activate(cTSWinAnimationRecorder *self, void *);
    static bool __fastcall Teardown(cTSWinAnimationRecorder *self, void *);
    static void __fastcall Hide(cTSWinAnimationRecorder *self, void *);
    static bool __fastcall OnMouseDown(cTSWinAnimationRecorder *self, void *, int32_t x, int32_t y, uint32_t keys);
    static bool __fastcall OnMouseUp(cTSWinAnimationRecorder *self, void *, int32_t x, int32_t y, uint32_t keys);
    static bool __fastcall OnMouseMove(cTSWinAnimationRecorder *self, void *, int32_t x, int32_t y, uint32_t keys);
    static bool __fastcall OnTick(cTSWinAnimationRecorder *self, void *, uint32_t a);
    static bool __fastcall OnCommand(cTSWinAnimationRecorder *self, void *, uint32_t cmd, uint32_t id);
    static void __fastcall Show(cTSWinAnimationRecorder *self, void *);
    static cRZString *__fastcall GetLastMovieFileName(cITSWinAnimationRecorder *face, void *);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
    static void __fastcall CloseWindow(cTSWinAnimationRecorder *self, void *, uint32_t warn);
    static void __fastcall ShowError(cTSWinAnimationRecorder *self, void *);
    static void __fastcall SanitizeFileName(cTSWinAnimationRecorder *self, void *, cRZString *name);
    static void __fastcall PauseRecording(cTSWinAnimationRecorder *self, void *);
    static void __fastcall CaptureAndUpdate(cTSWinAnimationRecorder *self, void *);
    static void __fastcall ResumeRecording(cTSWinAnimationRecorder *self, void *);
    static void __fastcall StartRecording(cTSWinAnimationRecorder *self, void *);
    static void __fastcall StopRecording(cTSWinAnimationRecorder *self, void *, uint32_t warn);
    static void __fastcall UpdateReadout(cTSWinAnimationRecorder *self, void *);
    static void __fastcall Relayout(cTSWinAnimationRecorder *self, void *);
};
