#pragma once
// nGZEvent::cVectorEvent<cVector<2, long>, 0x5b661bfd> (vtable 0xda226c, 0xc bytes): the position a motion event
// carries (gz/cInputDeviceMap.h builds it for a behaviour's OnQuery; the camera controllers build and read it). The
// two-float sibling is gz/cFloatEvents.h's cVector2fEvent. The slots it has of its own (0x1a8b92 destructor, 0x1a93c2
// type, 0x1a8d31 copy) are hooked to the adapters below; slots 1 and 2 are the folded 0x1a8cf0, 4 and 5 are 4-byte
// constants (0xc and 8: too small to hook). The originals 0x1a8cf0 (Assign) and 0x1a8d31 (CloneInto) leave the copied mY
// in eax; their callers ignore it, so ours return the object.
#include "gz/cIEventHeader.h"

#include <cstddef>
#include <cstdint>

namespace nGZEvent {

class cVectorEvent : public cIEventHeader {
public:
    static constexpr uint32_t kGameVTable = 0xda226c;
    static constexpr uint32_t kType = 0x5b661bfd;
    static const void *OwnVTable(); // ours (a vtable pair, tests/vt_pairs.cpp)

    cVectorEvent(int32_t x, int32_t y) : mX(x), mY(y) {}
    ~cVectorEvent() override {}
    cIEventHeader *Assign(const cIEventHeader *other) override;
    cIEventHeader *CopyFrom(const cIEventHeader *other) override;
    uint32_t GetEventType() const override;
    uint32_t GetSize() const override;
    uint32_t GetBodySize() const override;
    cIEventHeader *CloneInto(void *memory) const override;

    int32_t mX; // +4
    int32_t mY; // +8
};
static_assert(sizeof(cVectorEvent) == 0xc, "cVectorEvent layout");
static_assert(offsetof(cVectorEvent, mX) == 4, "cVectorEvent layout");
static_assert(offsetof(cVectorEvent, mY) == 8, "cVectorEvent layout");

// The hooked slots of the game's table.
struct cVectorEventAdapters {
    static cVectorEvent *__fastcall DeletingDestructor(cVectorEvent *self, void *, uint32_t flags);
    static uint32_t __fastcall EventType(const cVectorEvent *self, void *);
    static cIEventHeader *__fastcall CloneInto(const cVectorEvent *self, void *, void *memory);
};

} // namespace nGZEvent

extern "C" const OwnedVTable ts2_cVectorEvent_vftable;
inline const void *nGZEvent::cVectorEvent::OwnVTable() { return &ts2_cVectorEvent_vftable; }
