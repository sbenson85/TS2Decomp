#pragma once
// nGZEvent::cVectorEvent<cVector<4, float>, 0x5b5b331a> (lane FD): the four-float event (a colour, or four scales) the
// shader sources fill through cIShaderEventSource::GetEvent. An event body on nGZEvent::cIEventHeader (0x14 bytes:
// vtable, four floats), seven slots as the window events' (gz/cCanvasEvents.h): the deleting destructor, the copy (slots
// 1 and 2, one body), the event type, the size and the size past the vtable, and a copy built in caller memory.
//
// Our code builds it with our compiler's table (a vtable pair, tests/vt_pairs.cpp). The game's table (0xdb07d4) is still
// stored by game code and by our hand-built callers through ts2_rva_db07d4 (an image-free program: aliased to our table,
// standalone/owned_statics.cpp). The slots only this class has (1/2 0x258ca0, 3 0x269ba0, 6 0x25b130) are hooked to the
// adapters below; the folded ones (0 0x154eb0, shared with cKeyEvent and cGraphConnChanged; 4 0x1559e0 and 5 0x1561d0,
// the window events' sizes) stay game code on the game's objects.
#include "game/owned.h"
#include "gz/cIEventHeader.h"

#include <cstddef>
#include <cstdint>

TS2_OWNED_STATIC(const OwnedVTable, db07d4); // cVectorEvent<cVector<4, float>>, for hand-built events

namespace nGZEvent {

class cVector4fEvent : public cIEventHeader {
public:
    static constexpr uint32_t kGameVTable = 0xdb07d4;
    static constexpr uint32_t kType = 0x5b5b331a;
    static const void *OwnVTable(); // ours (a vtable pair, tests/vt_pairs.cpp)

    cVector4fEvent(float x, float y, float z, float w) : mValue{x, y, z, w} {}
    ~cVector4fEvent() override {}                              // 0: folded 0x154eb0 (frees 0x14 on flags & 1)
    cIEventHeader *Assign(const cIEventHeader *other) override;   // 1, 2: 0x258ca0 (the original is void)
    cIEventHeader *CopyFrom(const cIEventHeader *other) override;
    uint32_t GetEventType() const override;                    // 3: 0x269ba0
    uint32_t GetSize() const override;                         // 4: folded 0x1559e0
    uint32_t GetBodySize() const override;                     // 5: folded 0x1561d0
    cIEventHeader *CloneInto(void *memory) const override;       // 6: 0x25b130 (memory is never null; the original is void)

    float mValue[4]; // +4
};
static_assert(sizeof(cVector4fEvent) == 0x14, "cVector4fEvent layout");
static_assert(offsetof(cVector4fEvent, mValue) == 4, "cVector4fEvent layout");

// The hooked slots of the game's table.
struct cVector4fEventAdapters {
    static cIEventHeader *__fastcall Assign(cVector4fEvent *self, void *, const cIEventHeader *other);
    static uint32_t __fastcall GetEventType(const cVector4fEvent *self, void *);
    static cIEventHeader *__fastcall CloneInto(const cVector4fEvent *self, void *, void *memory);
};

} // namespace nGZEvent

extern "C" const OwnedVTable ts2_cVector4fEvent_vftable;
inline const void *nGZEvent::cVector4fEvent::OwnVTable() { return &ts2_cVector4fEvent_vftable; }
