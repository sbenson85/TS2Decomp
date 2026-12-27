#pragma once
// nGZEvent::cIEventHeader: an event body as the event system stores and copies it (vtable 0xd9ca58, slots 0-6). Every
// event body derives from it (cEventBodyBase<T> in the RTTI). Slot 0 is the destructor (called with 0 when the owner
// holds the memory).
#include <cstdint>

#include "game/owned.h"

// The interface's own table, what the destructors of the game's bodies leave (owned: an image-free program aliases it to
// our compiler's table, standalone/owned_statics.cpp).
TS2_OWNED_STATIC(const OwnedVTable, d9ca58);

namespace nGZEvent {

class cIEventHeader {
public:
    static constexpr uint32_t kOriginalVTable = 0xd9ca58;
    static const void *OwnVTable(); // ours: the word the destructor leaves (a vtable pair, tests/vt_pairs.cpp)

    virtual ~cIEventHeader() {}                                         // 0, 0x154e80 (deleting: 4 bytes)
    virtual cIEventHeader *Assign(const cIEventHeader *other) = 0;      // 1
    // 2: every body seen points it at the same code as Assign (cVector4fEvent 0x258ca0, the canvas events' stubs).
    virtual cIEventHeader *CopyFrom(const cIEventHeader *other) = 0;
    virtual uint32_t GetEventType() const = 0;                          // 3
    virtual uint32_t GetSize() const = 0;                               // 4: the bytes a copy takes
    virtual uint32_t GetBodySize() const = 0;                           // 5
    virtual cIEventHeader *CloneInto(void *memory) const = 0;           // 6: a copy built in `memory` (GetSize bytes)
};
static_assert(sizeof(cIEventHeader) == 4);

// The RVA hook's entry point (src/hook/tables/DeletingDestructors.cpp): slot 0 of the game's table, reached only by an
// object whose derived destructor has already run.
struct cIEventHeaderAdapters {
    // 0x154e80: the interface's destructor (its own vtable stored), then with flags & 1 the 4 bytes freed.
    static cIEventHeader *__fastcall DeletingDestructor(cIEventHeader *self, void *, uint32_t flags);
};

} // namespace nGZEvent

// Our compiler's table for the interface, under a C name (src/gz/cIEventHeader.cpp).
extern "C" const OwnedVTable ts2_cIEventHeader_vftable;
inline const void *nGZEvent::cIEventHeader::OwnVTable() { return &ts2_cIEventHeader_vftable; }
