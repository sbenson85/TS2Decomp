#pragma once
#include "game/owned.h"
#include "rz/cRZCriticalSection.h"
#include "rz/cRZThread.h" // cRZCallbackThread, cIGZCallbackThread

#include <cstddef>
#include <cstdint>
#include <set>

// cRZCallbackTimer (0x28 bytes, the game's vtable 0xe61bb8, 13 slots; RVAs 1.18.0.187): calls a cdecl callback with
// its data once after a delay, or repeatedly at a period, through a callback service (a cRZCallbackThread: its slot 3
// AddCallback, slot 4 RemoveCallback). The service is the framework's (asked for through slot 5 of RZFramework()) or,
// without one, the static callback thread at 0x10f59e8. Every live timer's address is in a game-global
// std::set of pointers (0x10f59d8) under the lock at 0x10f59e0, so a callback that arrives after the timer died is
// dropped (OnTimer). Other classes embed the timer as a value member (cGZWinBtn, cGZWinScrollbar2, cTSEffectsManager,
// cGZDBSegmentDirectoryFiles) or allocate it (cGZSndSys).
//
// A real class (lane 261204i): the compiler lays its vtable (`??_7cRZCallbackTimer@@6B@`) and its constructor and
// destructor store it; the game's table and ours are a vtable pair to the differential tests (tests/vt_pairs.h). The
// game's constructor and destructor RVAs are hooked to ours by C names (below), the slots to cRZCallbackTimerAdapters.
// Slots 2 and 4 (folded with unrelated classes' getters: 0x95ad0f, 0x95acf3), 8 (shared 0x156110) and 12 (shared
// 0x15e550) are ours in our table and never hooked. Slots 9 and 10 have one body in the image (0x9cd18a); the second
// name is ours, the original's is not known.
class cRZCallbackTimer {
public:
    static constexpr uint32_t kVTable = 0xe61bb8;             // the game's
    static const void *OwnVTable();                           // ours: the word our constructor stores
    static constexpr uint32_t kLiveSetRva = 0x10f59d8;        // std::set of timer pointers: the live timers
    static constexpr uint32_t kLiveLockRva = 0x10f59e0;       // cRZCriticalSection guarding it
    static constexpr uint32_t kDefaultServiceRva = 0x10f59e8; // the static cRZCallbackThread
    static constexpr uint32_t kServiceIid = 0xa76c78e7, kServiceClsid = 0x276c784b; // the framework's slot 5 query
    using Callback = void(__cdecl *)(void *data);

    // 0x9ccf32: an idle timer (+0x10 holds 100, period 1000 ms) in the live set, on the framework's service if it has
    // one (SetUseService(true)), else the default.
    cRZCallbackTimer();
    // 0x9ccfa9: out of the live set, stopped, the holder and the framework's service released. The deleting destructor
    // (slot 0) is 0x9cd02c.
    virtual ~cRZCallbackTimer();
    cRZCallbackTimer(const cRZCallbackTimer &) = delete;
    cRZCallbackTimer &operator=(const cRZCallbackTimer &) = delete;

    // +0x10 has no effect: slot 1 stores it and restarts the timer as SetPeriod does, slot 2 reads it back, and nothing
    // else uses it. The callers give slot 1 the period they then start the timer with (cGZSndSys, cFreshPlayer, the
    // tooltips).
    virtual bool SetUnidentified10(uint32_t value);       // slot 1, 0x9cd1f3: restarts an active timer
    virtual bool GetUnidentified10(uint32_t *out) const;  // slot 2 (folded, 0x95ad0f)
    virtual bool SetPeriod(uint32_t period);              // slot 3, 0x9cd19d: restarts an active timer
    virtual bool GetPeriod(uint32_t *out) const;          // slot 4 (folded, 0x95acf3)
    virtual bool StartRepeating(uint32_t period, cIGZUnknown *holder); // slot 5, 0x9cd2b7: period 0 keeps the current one
    virtual bool StartOnce(uint32_t delay, cIGZUnknown *holder); // slot 6, 0x9cd249: delay 0 uses the period (not stored)
    virtual bool Stop();                                  // slot 7, 0x9cd32b
    virtual bool IsActive() const;                        // slot 8 (shared 0x156110: a byte getter of +0x18)
    virtual bool SetCallback(Callback callback, void *data); // slot 9, 0x9cd18a
    virtual bool SetCallbackData(Callback callback, void *data); // slot 10: the same body as slot 9
    virtual bool SetUseService(bool use);                 // slot 11, 0x9cd04b
    virtual cIGZCallbackThread *GetService() const;       // slot 12 (shared 0x15e550: a word getter of +0x20)

    static void __cdecl OnTimer(void *timer); // 0x9cd0ec: the callback the service calls

    uint8_t mUseService = 0;        // 0x04 the service is the framework's (a reference held)
    Callback mCallback = nullptr;   // 0x08
    void *mData = nullptr;          // 0x0c (the original constructor leaves it unset; read only with a callback)
    uint32_t mUnidentified10 = 100; // 0x10 only stored (slot 1) and read back (slot 2)
    uint32_t mPeriod = 1000;        // 0x14 the repeat period and the default delay
    uint8_t mActive = 0;            // 0x18
    uint8_t mOnce = 0;              // 0x19
    uint32_t mId = 0;               // 0x1c the service's callback id, 0 when none
    cIGZCallbackThread *mService = nullptr; // 0x20 the callback service
    cIGZUnknown *mHolder = nullptr; // 0x24 kept alive (a reference) while the timer runs

private:
    // Slots 1 and 3: set the value; an active timer is stopped and started again the same way, keeping its holder.
    template <uint32_t cRZCallbackTimer::*Value> bool SetAndRestart(uint32_t value);
};
static_assert(sizeof(cRZCallbackTimer) == 0x28, "cRZCallbackTimer size");
static_assert(offsetof(cRZCallbackTimer, mUseService) == 4 && offsetof(cRZCallbackTimer, mCallback) == 8
                  && offsetof(cRZCallbackTimer, mData) == 0xc && offsetof(cRZCallbackTimer, mUnidentified10) == 0x10
                  && offsetof(cRZCallbackTimer, mPeriod) == 0x14 && offsetof(cRZCallbackTimer, mActive) == 0x18
                  && offsetof(cRZCallbackTimer, mOnce) == 0x19 && offsetof(cRZCallbackTimer, mId) == 0x1c
                  && offsetof(cRZCallbackTimer, mService) == 0x20 && offsetof(cRZCallbackTimer, mHolder) == 0x24,
              "cRZCallbackTimer layout");

static_assert(sizeof(std::set<const cRZCallbackTimer *>) == 8, "the live set ends where the lock (0x10f59e0) begins");

// The class's statics (built by the image's static initialisers; standalone/owned_statics.cpp without the image).
TS2_OWNED_STATIC(std::set<const cRZCallbackTimer *>, 10f59d8); // the live timers
TS2_OWNED_STATIC(cRZCriticalSection, 10f59e0);                 // guards the live set
// The static default cRZCallbackThread (0x10f59e8, 0x50 bytes, .bss in the image). Declared as raw storage so
// standalone/owned_statics.cpp can zero-initialise it without pulling cRZThread's Win32 import slots into noimage_gates.
TS2_OWNED_STATIC(uint8_t, 10f59e8)[0x50];
static_assert(sizeof(ts2_rva_10f59e8) == sizeof(cRZCallbackThread), "default callback thread storage size");

// The constructor and destructor as C names for their hook rows (`??0` / `??1`, cRZCallbackTimer.size.cpp,
// /alternatename): the game's RVAs are these functions themselves.
// Only their addresses are used: they are thiscall members under these names, never to be called through them.
extern "C" void cRZCallbackTimer_Constructor(); // 0x9ccf32
extern "C" void cRZCallbackTimer_Destructor();  // 0x9ccfa9

// The game's slot RVAs (src/hook/tables/Threads.cpp): `this` in ecx (a timer built with the game's table or ours),
// each running the member qualified, never through the timer's vtable.
struct cRZCallbackTimerAdapters {
    using Self = cRZCallbackTimer;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);              // 0x9cd02c
    static bool __fastcall SetUnidentified10(Self *self, void *, uint32_t value);                       // 0x9cd1f3
    static bool __fastcall SetPeriod(Self *self, void *, uint32_t period);                       // 0x9cd19d
    static bool __fastcall StartRepeating(Self *self, void *, uint32_t period, cIGZUnknown *holder); // 0x9cd2b7
    static bool __fastcall StartOnce(Self *self, void *, uint32_t delay, cIGZUnknown *holder);       // 0x9cd249
    static bool __fastcall Stop(Self *self);                                                     // 0x9cd32b
    static bool __fastcall SetCallback(Self *self, void *, Self::Callback callback, void *data); // 0x9cd18a
    static bool __fastcall SetUseService(Self *self, void *, bool use);                          // 0x9cd04b
};

// Our vtable's address as a link-time constant: a name for `??_7cRZCallbackTimer@@6B@` (cRZCallbackTimer.size.cpp).
extern "C" const OwnedVTable ts2_cRZCallbackTimer_vftable;
inline const void *cRZCallbackTimer::OwnVTable() { return &ts2_cRZCallbackTimer_vftable; }
