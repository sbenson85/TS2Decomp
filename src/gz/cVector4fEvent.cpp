// nGZEvent::cVectorEvent<cVector<4, float>> (lane FD): src/gz/cVector4fEvent.h.
#include "gz/cVector4fEvent.h"

#include <cstring>
#include <new>

// Our vtable under a C name (cVector4fEvent::OwnVTable, the header).
#pragma comment(linker, "/alternatename:_ts2_cVector4fEvent_vftable=??_7cVector4fEvent@nGZEvent@@6B@")

namespace nGZEvent {

// The floats are copied as bytes, as the game's moves do (any float bit pattern kept).
cIEventHeader *cVector4fEvent::Assign(const cIEventHeader *other)
{
    std::memcpy(mValue, static_cast<const cVector4fEvent *>(other)->mValue, sizeof(mValue));
    return this;
}
cIEventHeader *cVector4fEvent::CopyFrom(const cIEventHeader *other) { return cVector4fEvent::Assign(other); }
uint32_t cVector4fEvent::GetEventType() const { return kType; }
uint32_t cVector4fEvent::GetSize() const { return sizeof(cVector4fEvent); }
uint32_t cVector4fEvent::GetBodySize() const { return sizeof(cVector4fEvent) - 4; }

cIEventHeader *cVector4fEvent::CloneInto(void *memory) const
{
    return ::new (memory) cVector4fEvent(mValue[0], mValue[1], mValue[2], mValue[3]);
}

// ---- the adapters (the game's table's own slots) ----
cIEventHeader *__fastcall cVector4fEventAdapters::Assign(cVector4fEvent *self, void *, const cIEventHeader *other)
{
    [[msvc::forceinline_calls]] return self->cVector4fEvent::Assign(other);
}
uint32_t __fastcall cVector4fEventAdapters::GetEventType(const cVector4fEvent *self, void *)
{
    [[msvc::forceinline_calls]] return self->cVector4fEvent::GetEventType();
}
cIEventHeader *__fastcall cVector4fEventAdapters::CloneInto(const cVector4fEvent *self, void *, void *memory)
{
    [[msvc::forceinline_calls]] return self->cVector4fEvent::CloneInto(memory);
}

} // namespace nGZEvent
