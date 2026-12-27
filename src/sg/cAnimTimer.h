#pragma once
#include "rz/cRZStopwatch.h"
#include "sg/cIAnimTimer.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nGZSceneDBAnim {

// nGZSceneDBAnim::cAnimTimer (lane 261118j, row AN-3a; real C++ inheritance since lane 261123c): an animation clock. A
// stopwatch (mode 4) gives the elapsed time; Update turns the time since the last call into ticks at a rate, keeps the
// fraction, and when the ticks reach 0x3dcc5000 starts the count again from zero and tells the listeners and callbacks
// how far it went back. RVAs are 1.18.0.187.
//
// The layout (from the compiler, checked below): the RTTI's base virtual cIAnimTimer; 0x6c bytes, as the image's. The
// stopwatch is 8-aligned, which aligns the class to 8 (the padding at +4, +0xc, +0x14); a class with virtual bases is
// not rounded up to its natural alignment. Our cRZStopwatch is pack(4), so the union gives the member its alignment the
// natural way: alignas(8) would round sizeof up to 0x70 and put each vtordisp at an 8-aligned offset.
//   +0x00 primary vtable (the image's 0xe679c0: 0 the deleting destructor 0xa24f00); +0x04 padding
//   +0x08 vbptr (the image's 0xe67a24 {-8, 0x54, 0x5c}: the cIGZUnknown and the face); +0x0c padding
//   +0x10 reference count; +0x14 padding; +0x18 the stopwatch; +0x30 the rate; +0x34 the ticks; +0x38 the fraction;
//   +0x3c the listeners; +0x48 the last time; +0x4c the callbacks
//   +0x58 vtordisp, +0x5c cIGZUnknown (the image's 0xe679c8)
//   +0x60 vtordisp, +0x64 the cIAnimTimer face (the image's 0xe679d8, 19 slots), its vbptr +0x68 (0xe67a30)
// The image's face bodies take `this` = object + 0x64 (each slot a vtordisp thunk `sub ecx,[ecx-4]; jmp body`, the
// image's, not hooked), the cIGZUnknown's object + 0x5c; the hooks reach our overrides through cAnimTimerAdapters. The
// image's bodies find the face again through the vbtable (re-read) before each call through it: ours are virtual calls,
// the same path. Face slots 3, 10, 11, 16 and 18 are bodies the image folds with other classes (shared, not hooked):
// ours are overrides of their own.
class cAnimTimer : public virtual cIAnimTimer {
public:
    static constexpr uint32_t kSize = 0x6c;
    static constexpr uint32_t kTypeId = 0xfafef2f2;
    static constexpr int32_t kWrapTicks = 0x3dcc5000;
    static constexpr int32_t kMaxStep = 100;          // the most milliseconds one Update counts
    static constexpr int32_t kUnknownOffset = 0x5c;   // the cIGZUnknown's static place
    static constexpr int32_t kFaceOffset = 0x64;      // the cIAnimTimer face's

    // 0xa24cf0 (ret 4, the most-derived flag): the count 0, the stopwatch (mode 4), rate 1, the rest zero.
    cAnimTimer();
    // 0xa24dd0: the callbacks cleared; each listener asked to drop the timer (its slot 0 with null, which takes it off
    // the list) until none is left; Stop; both vectors freed. The count, the listener and Stop are our members, called
    // directly. A throw from a listener leaves it (the image's destructors are not noexcept).
    virtual ~cAnimTimer() noexcept(false); // primary slot 0: the deleting destructor 0xa24f00 (sized delete 0x6c)
    cAnimTimer(const cAnimTimer &) = delete;
    cAnimTimer &operator=(const cAnimTimer &) = delete;

    // 0xa24fd0 (__cdecl): a new timer; its cIGZUnknown. The original's null checks are dead (its operator new throws).
    static cIGZUnknown *__cdecl Create();
    // 0xa25040 (__cdecl): the class's type id.
    static uint32_t __cdecl TypeId();

    // ---- cIGZUnknown (this = object + 0x5c) ----
    // 0xa25100: false with no ppv or an unknown iid; iid 1 gives the cIGZUnknown, 0x3afef2ed the face, AddRef'd; true.
    bool QueryInterface(uint32_t riid, void **ppv) override;
    uint32_t AddRef() override;  // 1, 0xa24f60: the count, incremented
    uint32_t Release() override; // 2, 0xa25160: the count decremented; at 0 the object deleted, 0 returned

    // ---- cIAnimTimer (this = object + 0x64) ----
    void Start() override;                          // 0, 0xa25220: the stopwatch started
    void Stop() override;                           // 1, 0xa25230: stopwatch stopped, fraction 0, last time = slot 12
    void Reset(int32_t ticks) override;             // 2, 0xa251f0: ticks set, fraction and last time 0, stopwatch reset
    void SetRate(float rate) override;              // 3 (the image's shared 0xa10460)
    int32_t Update() override;                      // 4, 0xa25260 (see the .cpp)
    void AddListener(void *listener) override;      // 5, 0xa24f30
    void RemoveListenerAt(int32_t index) override;  // 6, 0xa25190: no range check
    void AddCallback(void *callback) override;      // 7, 0xa24f70
    void RemoveCallbackAt(int32_t index) override;  // 8, 0xa251c0: no range check
    bool IsRunning() override;                      // 9, 0xa250d0: the stopwatch's IsRunning (0x1c95cf, ours)
    float GetRate() override;                       // 10 (the image's shared 0xa106b0)
    int32_t GetTicks() override;                    // 11 (the image's shared 0x262980)
    uint32_t GetTime() override;                    // 12, 0xa24fc0: the stopwatch's elapsed time
    void *GetListener(int32_t index) override;      // 13, body 0xa24fa0: no range check
    int32_t FindListener(void *listener) override;  // 14, 0xa25050
    int32_t ListenerCount() override;               // 15, body 0xa250e0
    void *GetCallback(uint32_t index) override;     // 16 (the image's shared 0x9e6290): no range check
    int32_t FindCallback(void *callback) override;  // 17, 0xa25090
    uint32_t CallbackCount() override;              // 18 (the image's shared 0x9e6430)

    uint32_t mRefCount;              // +0x10
    union {
        cRZStopwatch mStopwatch;         // +0x18 (8-aligned, as in the image: see the layout above)
        uint64_t mStopwatchAlignment;    // never used: the stopwatch's 8 alignment, natural (not alignas)
    };
    float mRate;                     // +0x30
    int32_t mTicks;                  // +0x34
    float mFraction;                 // +0x38 the part of a tick Update carried over
    std::vector<void *> mListeners;  // +0x3c AnimTimerListener faces
    uint32_t mLastTime;              // +0x48 the stopwatch time Update or Stop last read
    std::vector<void *> mCallbacks;  // +0x4c cdecl void(int32_t delta)
};

static_assert(sizeof(std::vector<void *>) == 12, "the Release build's vector has no proxy");
static_assert(offsetof(cAnimTimer, mRefCount) == 0x10, "cAnimTimer layout: the count");
static_assert(offsetof(cAnimTimer, mStopwatch) == 0x18 && offsetof(cAnimTimer, mRate) == 0x30 &&
                  offsetof(cAnimTimer, mTicks) == 0x34 && offsetof(cAnimTimer, mFraction) == 0x38 &&
                  offsetof(cAnimTimer, mListeners) == 0x3c && offsetof(cAnimTimer, mLastTime) == 0x48 &&
                  offsetof(cAnimTimer, mCallbacks) == 0x4c,
              "cAnimTimer layout: the members");
static_assert(alignof(cAnimTimer) == 8 && sizeof(cAnimTimer) == cAnimTimer::kSize, "cAnimTimer layout: the image's 0x6c bytes");

// The RVA hooks' entry points (src/hook/tables/AnimEvents.cpp): each the class's member, called qualified, `this` from
// the static place the image's body takes (the cIGZUnknown's, the face's); the destructors take the object.
struct cAnimTimerAdapters {
    static void __fastcall Destruct(cAnimTimer *self, void *);                                // 0xa24dd0
    static cAnimTimer *__fastcall DeletingDestructor(cAnimTimer *self, void *, uint32_t flags); // 0xa24f00
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);  // 0xa25100
    static uint32_t __fastcall AddRef(void *unknown, void *);                                 // 0xa24f60
    static uint32_t __fastcall Release(void *unknown, void *);                                // 0xa25160
    static void __fastcall Start(void *face, void *);                                         // 0xa25220
    static void __fastcall Stop(void *face, void *);                                          // 0xa25230
    static void __fastcall Reset(void *face, void *, int32_t ticks);                          // 0xa251f0
    static int32_t __fastcall Update(void *face, void *);                                     // 0xa25260
    static void __fastcall AddListener(void *face, void *, void *listener);                   // 0xa24f30
    static void __fastcall RemoveListenerAt(void *face, void *, int32_t index);               // 0xa25190
    static void __fastcall AddCallback(void *face, void *, void *callback);                   // 0xa24f70
    static void __fastcall RemoveCallbackAt(void *face, void *, int32_t index);               // 0xa251c0
    static bool __fastcall IsRunning(void *face, void *);                                     // 0xa250d0
    static uint32_t __fastcall GetTime(void *face, void *);                                   // 0xa24fc0
    static void *__fastcall GetListener(void *face, void *, int32_t index);                   // 0xa24fa0
    static int32_t __fastcall FindListener(void *face, void *, void *listener);               // 0xa25050
    static int32_t __fastcall ListenerCount(void *face, void *);                              // 0xa250e0
    static int32_t __fastcall FindCallback(void *face, void *, void *callback);               // 0xa25090
};

// The constructor's hook: our compiler's constructor (thiscall, the most-derived flag on the stack, ret 4), by a C name
// the linker resolves (/alternatename in cAnimTimer.cpp). A code address.
extern "C" const uint8_t AN_cAnimTimer_Constructor;

} // namespace nGZSceneDBAnim
