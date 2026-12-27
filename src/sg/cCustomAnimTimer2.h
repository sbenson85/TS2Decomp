#pragma once
#include "rz/cRZStopwatch.h"
#include "sg/cICustomAnimTimer2.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nTSSG {

// nTSSG::cCustomAnimTimer2 (lane 261118j, row AN-3a; real C++ inheritance since lane 261123c): the game's animation
// clock, cAnimTimer with limits. Update caps the time one call counts (the max delta), carries what is over the max step
// into the next call (at most 1000), caps the scaled ticks at 200, all only while the clamp flag is set; a nonzero
// override time replaces the stopwatch's time and, in Update, the ticks. The total adds up the unscaled steps.
//
// The layout (from the compiler, checked below): the RTTI's base virtual cICustomAnimTimer2 (on virtual cIAnimTimer, on
// virtual cIGZUnknown); 0x90 bytes, as the image's. The stopwatch is 8-aligned, which aligns the class to 8 (the padding
// at +4, +0xc, +0x14). Our cRZStopwatch is pack(4), so the union gives the member its alignment the natural way: with
// alignas(8) our compiler also puts each vtordisp at an 8-aligned offset (the third at +0x88, the face at +0x8c,
// sizeof 0x98), which the image's does not; a natural alignment leaves them where the image has them.
//   +0x00 primary vtable (the image's 0xdb3fec: 0 the deleting destructor 0x2b7320); +0x04 padding
//   +0x08 vbptr (the image's 0xdb4074 {-8, 0x6c, 0x74, 0x80}); +0x0c padding; +0x10 the count; +0x14 padding
//   +0x18 the stopwatch; +0x30 the rate; +0x34 the max step; +0x38 the max delta; +0x3c the ticks; +0x40 the total;
//   +0x44 the carry; +0x48 the override time; +0x4c the fraction; +0x50 the listeners; +0x5c the last time;
//   +0x60 the callbacks; +0x6c the clamp flag
//   +0x70 vtordisp, +0x74 cIGZUnknown (the image's 0xdb3ff4)
//   +0x78 vtordisp, +0x7c the cIAnimTimer face (0xdb4004, 19 slots), its vbptr +0x80 (0xdb4084)
//   +0x84 vtordisp, +0x88 the cICustomAnimTimer2 face (0xdb4054, 8 slots), its vbptr +0x8c (0xdb408c)
// The image's bodies take `this` at the face's static place (the cIGZUnknown's object + 0x74, the cIAnimTimer face's
// + 0x7c); the hooks reach our overrides through cCustomAnimTimer2Adapters. Face slots 10, 11, 13, 15, 16 and 18 and all
// eight of the custom face's are bodies the image folds with other classes (shared, not hooked): ours are overrides of
// their own.
class cCustomAnimTimer2 : public virtual cICustomAnimTimer2 {
public:
    static constexpr uint32_t kSize = 0x90;
    static constexpr uint32_t kTypeId = 0xea675064;
    static constexpr int32_t kWrapTicks = 0x3dcc5000;
    static constexpr int32_t kMaxCarry = 1000;
    static constexpr float kMaxScaled = 200.0f;      // the image's constant at 0xdb1df0
    static constexpr int32_t kUnknownOffset = 0x74;  // the cIGZUnknown's static place
    static constexpr int32_t kFaceOffset = 0x7c;     // the cIAnimTimer face's

    // 0x2b7080 (ret 4, the most-derived flag): as cAnimTimer's, plus max step 42, max delta 200, the clamp flag 1.
    cCustomAnimTimer2();
    // 0x2b71e0: as cAnimTimer's (the callbacks cleared, each listener asked to drop the timer, Stop, the vectors freed).
    virtual ~cCustomAnimTimer2() noexcept(false); // primary slot 0: the deleting destructor 0x2b7320 (sized delete 0x90)
    cCustomAnimTimer2(const cCustomAnimTimer2 &) = delete;
    cCustomAnimTimer2 &operator=(const cCustomAnimTimer2 &) = delete;

    // 0x2b7420 (__cdecl): a new timer; its cIGZUnknown. The original's null checks are dead (its operator new throws).
    static cIGZUnknown *__cdecl Create();
    // 0x2b7490 (__cdecl): the class's type id.
    static uint32_t __cdecl TypeId();

    // ---- cIGZUnknown (this = object + 0x74) ----
    // 0x2b7570: false with no ppv or an unknown iid; iid 1 the cIGZUnknown, 0x3afef2ed the cIAnimTimer face, 0xea67505d
    // the cICustomAnimTimer2 face, AddRef'd; true.
    bool QueryInterface(uint32_t riid, void **ppv) override;
    uint32_t AddRef() override;  // 1, 0x2b7390
    uint32_t Release() override; // 2, 0x2b75f0: at 0 the object deleted, 0 returned

    // ---- cIAnimTimer (this = object + 0x7c) ----
    void Start() override;                          // 0, 0x2b7730
    void Stop() override;                           // 1, 0x2b7740: stopwatch stopped, carry, fraction 0, last = slot 12
    void Reset(int32_t ticks) override;             // 2, 0x2b7680: ticks and total set, the rest 0, stopwatch reset
    void SetRate(float rate) override;              // 3, 0x2b76c0: the carry dropped unless the rate is unchanged
    int32_t Update() override;                      // 4, 0x2b77b0 (see the .cpp)
    void AddListener(void *listener) override;      // 5, 0x2b7360
    void RemoveListenerAt(int32_t index) override;  // 6, 0x2b7620: no range check
    void AddCallback(void *callback) override;      // 7, 0x2b73a0
    void RemoveCallbackAt(int32_t index) override;  // 8, 0x2b7650: no range check
    bool IsRunning() override;                      // 9, 0x2b7520: the stopwatch's IsRunning (0x1c95cf, ours)
    float GetRate() override;                       // 10 (shared)
    int32_t GetTicks() override;                    // 11 (shared)
    uint32_t GetTime() override;                    // 12, 0x2b73f0: the override time, or the stopwatch's elapsed time
    void *GetListener(int32_t index) override;      // 13 (shared, body 0x2b73d0): no range check
    int32_t FindListener(void *listener) override;  // 14, 0x2b74a0
    int32_t ListenerCount() override;               // 15 (shared, body 0x2b7530)
    void *GetCallback(uint32_t index) override;     // 16 (shared): no range check
    int32_t FindCallback(void *callback) override;  // 17, 0x2b74e0
    uint32_t CallbackCount() override;              // 18 (shared)

    // ---- cICustomAnimTimer2 (this = object + 0x88; all shared) ----
    void SetMaxStep(int32_t step) override;
    void SetMaxDelta(int32_t delta) override;
    void SetClamp(uint8_t clamp) override;
    void SetOverrideTime(uint32_t time) override;
    int32_t GetTotal() override;
    int32_t GetCarry() override;
    int32_t GetMaxStep() override;
    int32_t GetMaxDelta() override;

    uint32_t mRefCount;                  // +0x10
    union {
        cRZStopwatch mStopwatch;         // +0x18 (8-aligned, as in the image: see the layout above)
        uint64_t mStopwatchAlignment;    // never used: the stopwatch's 8 alignment, natural (not alignas)
    };
    float mRate;                         // +0x30
    int32_t mMaxStep;                    // +0x34
    int32_t mMaxDelta;                   // +0x38
    int32_t mTicks;                      // +0x3c
    int32_t mTotal;                      // +0x40 the unscaled steps added up
    int32_t mCarry;                      // +0x44 the time over the max step, for the next Update
    uint32_t mOverrideTime;              // +0x48 nonzero: the time GetTime gives and the ticks Update sets
    float mFraction;                     // +0x4c
    std::vector<void *> mListeners;      // +0x50 AnimTimerListener faces
    uint32_t mLastTime;                  // +0x5c
    std::vector<void *> mCallbacks;      // +0x60 cdecl void(int32_t delta)
    uint8_t mClamp;                      // +0x6c
};


static_assert(offsetof(cCustomAnimTimer2, mRefCount) == 0x10, "cCustomAnimTimer2 layout: the count");
static_assert(offsetof(cCustomAnimTimer2, mStopwatch) == 0x18 && offsetof(cCustomAnimTimer2, mRate) == 0x30 &&
                  offsetof(cCustomAnimTimer2, mMaxStep) == 0x34 && offsetof(cCustomAnimTimer2, mMaxDelta) == 0x38 &&
                  offsetof(cCustomAnimTimer2, mTicks) == 0x3c && offsetof(cCustomAnimTimer2, mTotal) == 0x40 &&
                  offsetof(cCustomAnimTimer2, mCarry) == 0x44 && offsetof(cCustomAnimTimer2, mOverrideTime) == 0x48 &&
                  offsetof(cCustomAnimTimer2, mFraction) == 0x4c && offsetof(cCustomAnimTimer2, mListeners) == 0x50 &&
                  offsetof(cCustomAnimTimer2, mLastTime) == 0x5c && offsetof(cCustomAnimTimer2, mCallbacks) == 0x60 &&
                  offsetof(cCustomAnimTimer2, mClamp) == 0x6c,
              "cCustomAnimTimer2 layout: the members");
static_assert(alignof(cCustomAnimTimer2) == 8 && sizeof(cCustomAnimTimer2) == cCustomAnimTimer2::kSize,
              "cCustomAnimTimer2 layout: the image's 0x90 bytes");

// The RVA hooks' entry points (src/hook/tables/AnimEvents.cpp): each the class's member, called qualified, `this` from
// the static place the image's body takes (the cIGZUnknown's, the face's); the destructors take the object.
struct cCustomAnimTimer2Adapters {
    static void __fastcall Destruct(cCustomAnimTimer2 *self, void *);                                       // 0x2b71e0
    static cCustomAnimTimer2 *__fastcall DeletingDestructor(cCustomAnimTimer2 *self, void *, uint32_t flags); // 0x2b7320
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv); // 0x2b7570
    static uint32_t __fastcall AddRef(void *unknown, void *);                                // 0x2b7390
    static uint32_t __fastcall Release(void *unknown, void *);                               // 0x2b75f0
    static void __fastcall Start(void *face, void *);                                        // 0x2b7730
    static void __fastcall Stop(void *face, void *);                                         // 0x2b7740
    static void __fastcall Reset(void *face, void *, int32_t ticks);                         // 0x2b7680
    static void __fastcall SetRate(void *face, void *, float rate);                          // 0x2b76c0
    static int32_t __fastcall Update(void *face, void *);                                    // 0x2b77b0
    static void __fastcall AddListener(void *face, void *, void *listener);                  // 0x2b7360
    static void __fastcall RemoveListenerAt(void *face, void *, int32_t index);              // 0x2b7620
    static void __fastcall AddCallback(void *face, void *, void *callback);                  // 0x2b73a0
    static void __fastcall RemoveCallbackAt(void *face, void *, int32_t index);              // 0x2b7650
    static bool __fastcall IsRunning(void *face, void *);                                    // 0x2b7520
    static uint32_t __fastcall GetTime(void *face, void *);                                  // 0x2b73f0
    static int32_t __fastcall FindListener(void *face, void *, void *listener);              // 0x2b74a0
    static int32_t __fastcall FindCallback(void *face, void *, void *callback);              // 0x2b74e0
};

// The constructor's hook: our compiler's constructor (thiscall, the most-derived flag on the stack, ret 4), by a C name
// the linker resolves (/alternatename in cCustomAnimTimer2.cpp). A code address.
extern "C" const uint8_t AN_cCustomAnimTimer2_Constructor;

} // namespace nTSSG
