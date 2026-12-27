#pragma once
#include "game/owned.h"
#include "gz/cIGZThreadSignal.h"
#include "rz/cRZCriticalSection.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <new>

// The thread signal: a Win32 event behind cIGZThreadSignal (the game's vtable 0xe61b7c, 8 slots) and a separately
// allocated state block. Construction is in cRZThreadSignal.size.cpp; the signalling slots (SetEvent, PulseEvent,
// WaitForSingleObject, ResetEvent) are in cRZThreadSignalSlots.size.cpp. RVAs are 1.18.0.187.
//
// A real class (lane 261201r): the compiler lays its vtable (`??_7cRZThreadSignal@@6B@`, ours in every build) and its
// constructor and destructor store it; the game's table and ours are a vtable pair to the differential tests
// (tests/vt_pairs.h). The game's constructor and destructor RVAs are hooked to ours by C names (below), the slots to
// cRZThreadSignalAdapters, which run the members qualified on signals built with either table.

// The state block (0x30 bytes).
struct cRZThreadSignalState {
    static constexpr uint32_t kSize = 0x30;

    cRZThreadSignalState();  // 0x9cca8b: the flag cleared, the name and the lock built, no event yet
    ~cRZThreadSignalState(); // 0x9ccaf8: the lock, then the name
    cRZThreadSignalState(const cRZThreadSignalState &) = delete;
    cRZThreadSignalState &operator=(const cRZThreadSignalState &) = delete;

    void *mEvent;               // 0x00 the event handle (set by the signal's constructor)
    uint32_t mManualReset;      // 0x04 the signal's constructor argument as given
    cRZString mName;            // 0x08
    cRZCriticalSection mLock;   // 0x28
};
static_assert(sizeof(cRZThreadSignalState) == cRZThreadSignalState::kSize, "cRZThreadSignalState size");
static_assert(offsetof(cRZThreadSignalState, mName) == 8 && offsetof(cRZThreadSignalState, mLock) == 0x28,
              "cRZThreadSignalState layout");

class cRZThreadSignal : public cIGZThreadSignal {
public:
    static constexpr uint32_t kVTable = 0xe61b7c;          // the game's
    static const void *OwnVTable();                        // ours: the word our constructor stores
    static constexpr uint32_t kIatCreateEventA = 0xd9a244; // the game's import slots
    static constexpr uint32_t kIatCloseHandle = 0xd9a17c;

    // 0x9ccaa9 (ret 4): a new state block, the argument stored in it, and CreateEventA(NULL, argument != 0, FALSE,
    // NULL) as its event.
    explicit cRZThreadSignal(uint32_t manualReset);
    // 0x9ccb13: CloseHandle on the state's event, then the state block destroyed and freed. The deleting destructor
    // (slot 5) is 0x9ccb38.
    ~cRZThreadSignal() override;
    cRZThreadSignal(const cRZThreadSignal &) = delete;
    cRZThreadSignal &operator=(const cRZThreadSignal &) = delete;

    // Construction on raw storage, for holders still built by hand: placement new and an explicit destructor call.
    cRZThreadSignal *Construct(uint32_t manualReset) { return ::new (this) cRZThreadSignal(manualReset); }
    void Destruct() { this->cRZThreadSignal::~cRZThreadSignal(); }

    // Slot 0 (the game's body is folded with cRZMutex::Delete, 0x9ccb85; not hooked): deletes this.
    uint32_t Release() override;
    // Slot 1, 0x9ccb93: an auto-reset signal pulses (PulseEvent; true on success), a manual-reset one is set
    // (SetEvent; its result dropped: false).
    bool Signal() override;
    bool Pulse() override;                     // slot 2, 0x9ccb57: PulseEvent; true on success
    // Slot 3, 0x9ccbb9 (ret 4): waits microseconds / 1000 ms (0xffffffff: INFINITE); 1 signalled, 2 timed out, 0 failed.
    uint32_t Wait(uint32_t microseconds) override;
    bool IsValid() override;                   // slot 4, 0x9ccb7a: whether the event was created
    bool Reset() override;                     // slot 6, 0x9ccbfb: ResetEvent; true on success
    // Slot 7 (folded with cRZMutex::GetHandle, 0x9ccb69; not hooked): stores the event handle, returns 1.
    uint32_t GetHandle(void **out) override;

    cRZThreadSignalState *mState; // 0x04
};
static_assert(sizeof(cRZThreadSignal) == 8, "cRZThreadSignal size");
static_assert(offsetof(cRZThreadSignal, mState) == 4, "cRZThreadSignal layout: the state after the vptr");

// The constructors and destructors as C names for their hook rows (`??0` / `??1`, cRZThreadSignal.size.cpp,
// /alternatename): the game's RVAs are these functions themselves.
extern "C" const uint8_t cRZThreadSignalState_Constructor; // 0x9cca8b
extern "C" const uint8_t cRZThreadSignalState_Destructor;  // 0x9ccaf8
extern "C" const uint8_t cRZThreadSignal_Constructor;      // 0x9ccaa9
extern "C" const uint8_t cRZThreadSignal_Destructor;       // 0x9ccb13

// The game's slot RVAs (src/hook/tables/Threads.cpp, nGZLog.cpp): `this` in ecx (a signal built with the game's table
// or ours), each running the member qualified, never through the signal's vtable.
struct cRZThreadSignalAdapters {
    using Self = cRZThreadSignal;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags); // 0x9ccb38
    static bool __fastcall Signal(Self *self);                                      // 0x9ccb93
    static bool __fastcall Pulse(Self *self);                                       // 0x9ccb57
    static uint32_t __fastcall Wait(Self *self, void *, uint32_t microseconds);     // 0x9ccbb9
    static bool __fastcall IsValid(Self *self);                                     // 0x9ccb7a
    static bool __fastcall Reset(Self *self);                                       // 0x9ccbfb
};

// Our vtable's address as a link-time constant: a name for `??_7cRZThreadSignal@@6B@` (cRZThreadSignal.size.cpp).
extern "C" const OwnedVTable ts2_cRZThreadSignal_vftable;
inline const void *cRZThreadSignal::OwnVTable() { return &ts2_cRZThreadSignal_vftable; }
