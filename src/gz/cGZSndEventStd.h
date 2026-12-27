#pragma once
// cGZSndEventStd (lane 261215y): the framework's standard sound event, a cRZMessage2Standard carrying an event id
// (cIGZSndEventStd at +0x2c, iid 0x5b523ba4). Object size 0x38; vtables 0xe813ec (+0, 38 slots) and 0xe81488 (+0x2c,
// 7 slots). Blocks come from cRZFastAllocator<cGZSndEventStd> at 0x10fad94 under the lock at 0x10fada0.
// RVAs are 1.18.0.187.
#include "game/owned.h"
#include "gz/cIGZSndEventStd.h"
#include "rz/RZFastFixedAllocators.h"
#include "rz/cRZCriticalSection.h"
#include "rz/cRZMessage2Standard.h"

#include <cstddef>
#include <cstdint>

TS2_OWNED_STATIC(rz::cRZFastAllocator<rz::pooled::cGZSndEventStd>, 10fad94);
TS2_OWNED_STATIC(cRZCriticalSection, 10fada0);

class cGZSndEventStd : public cRZMessage2Standard, public cIGZSndEventStd {
public:
    static constexpr uint32_t kVTable = 0xe813ec;
    static constexpr uint32_t kEventVTable = 0xe81488;
    static const void *OwnVTable();
    static const void *OwnEventVTable();

    static constexpr uint32_t kSize = 0x38;
    static constexpr uint32_t kMessageType = 0xdb53383b;
    static constexpr uint32_t kPool = 0x10fad94;
    static constexpr uint32_t kPoolLock = 0x10fada0;

    static void *operator new(size_t size);                // 0xb2878d: 0x38 bytes from pool under lock, else ::operator new
    static void operator delete(void *block, size_t size); // 0xb287c6: null-safe; 0x38 bytes back to pool under lock
    static void *operator new(size_t, void *where) noexcept { return where; }
    static void operator delete(void *, void *) noexcept {}

    cGZSndEventStd(uint32_t eventId, uint32_t data1, uint32_t data2, uint32_t data3, uint32_t data4); // 0xb286d4
    cGZSndEventStd();                                                                                 // 0xb28731
    // 0xb28876: the class's COM factory (class 0xdb523be0); a new event's cIGZSndEventStd.
    static cIGZSndEventStd *__cdecl Create();
    // 0xb2877b; deleting destructor slot 37 is 0xb28808 (runs ~cGZSndEventStd, then when flags&1 frees via
    // operator delete unless flags&4 is also set, in which case the original calls global sized delete 0x140fe0,
    // a no-op; our compiler-generated deleting destructor frees whenever flags&1 because the only caller,
    // cRZMessage2Standard::Release at 0x1c0804, always passes flags=1, never bit 2).
    ~cGZSndEventStd() override;
    cGZSndEventStd(const cGZSndEventStd &) = delete;
    cGZSndEventStd &operator=(const cGZSndEventStd &) = delete;

    // cIGZUnknown (both faces; +0x2c adjustor thunks at 0xb288c7, 0xb28835, 0xb288d4)
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0xb2889d
    uint32_t AddRef() override;                              // slot 1 (inherited folded 0x148fb0)
    uint32_t Release() override;                             // slot 2 (stub 0xb288cf -> 0x1c0804)

    // cRZMessage2Standard overrides whose folded bodies differ from cRZMessage2Standard:
    // pointer-typed data accessors, HasIGZUnknown, HasExtra, and SetExtra are disabled on sound events.
    void *GetVoid1() override;                    // slot 10 (folded 0x6c6b0: nullptr)
    void SetVoid1(void *value) override;          // slot 12 (folded 0x300a0: no-op)
    void *GetVoid2() override;                    // slot 15 (folded 0x6c6b0: nullptr)
    void SetVoid2(void *value) override;          // slot 17 (folded 0x300a0: no-op)
    void *GetVoid3() override;                    // slot 20 (folded 0x6c6b0: nullptr)
    void SetVoid3(void *value) override;          // slot 22 (folded 0x300a0: no-op)
    void *GetVoid4() override;                    // slot 25 (folded 0x6c6b0: nullptr)
    void SetVoid4(void *value) override;          // slot 27 (folded 0x300a0: no-op)
    bool HasIGZUnknown() override;                // slot 31 (folded 0x147480: false)
    bool HasExtra() override;                     // slot 34 (folded 0x147480: false)
    void SetExtra(cIGZUnknown *object) override;  // slot 36 (folded 0x300a0: no-op)

    // cIGZSndEventStd (+0x2c face)
    bool IsEvent() override;                      // slot 3 (folded 0x1480a0: mHasEventId)
    uint32_t GetEventId() override;               // slot 4 (folded 0x147a30: mEventId)
    uint32_t SetEventId(uint32_t id) override;    // slot 5, 0xb288dc
    cIGZMessage2Standard *AsMessage() override;   // slot 6, 0xa20f60 (4-byte leaf: this - 0x2c)

    uint32_t mEventId = 0;    // +0x30
    bool mHasEventId = false; // +0x34
};

static_assert(sizeof(cGZSndEventStd) == cGZSndEventStd::kSize, "cGZSndEventStd layout");
static_assert(offsetof(cGZSndEventStd, mEventId) == 0x30, "cGZSndEventStd layout");
static_assert(offsetof(cGZSndEventStd, mHasEventId) == 0x34, "cGZSndEventStd layout");

// Constructor entry points as C names for hooks and test stand-ins (/alternatename in cGZSndEventStd.size.cpp).
extern "C" const uint8_t cGZSndEventStd_Constructor;        // 0xb286d4
extern "C" const uint8_t cGZSndEventStd_DefaultConstructor; // 0xb28731

extern "C" const OwnedVTable ts2_cGZSndEventStd_vftable;
extern "C" const OwnedVTable ts2_cGZSndEventStd_event_vftable;
inline const void *cGZSndEventStd::OwnVTable() { return &ts2_cGZSndEventStd_vftable; }
inline const void *cGZSndEventStd::OwnEventVTable() { return &ts2_cGZSndEventStd_event_vftable; }
