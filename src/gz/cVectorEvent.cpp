// nGZEvent::cVectorEvent<cVector<2, long>> (gz/cVectorEvent.h).
#include "gz/cVectorEvent.h"

#include <new>

// Our vtable under a C name (OwnVTable, the header).
#pragma comment(linker, "/alternatename:_ts2_cVectorEvent_vftable=??_7cVectorEvent@nGZEvent@@6B@")

namespace nGZEvent {

cIEventHeader *cVectorEvent::Assign(const cIEventHeader *other)
{
    const auto *source = static_cast<const cVectorEvent *>(other);
    mX = source->mX;
    mY = source->mY;
    return this;
}
cIEventHeader *cVectorEvent::CopyFrom(const cIEventHeader *other) { return cVectorEvent::Assign(other); }
uint32_t cVectorEvent::GetEventType() const { return kType; }
uint32_t cVectorEvent::GetSize() const { return sizeof(cVectorEvent); }
uint32_t cVectorEvent::GetBodySize() const { return sizeof(cVectorEvent) - 4; }

cIEventHeader *cVectorEvent::CloneInto(void *memory) const
{
    return ::new (memory) cVectorEvent(mX, mY);
}

// ---- the adapters (the game's table's own slots) ----
// 0x1a8b92: the base's destructor leaves the event header's table, then with flags & 1 the 0xc bytes are freed.
cVectorEvent *__fastcall cVectorEventAdapters::DeletingDestructor(cVectorEvent *self, void *, uint32_t flags)
{
    self->cVectorEvent::~cVectorEvent();
    if (flags & 1) ::operator delete(self, sizeof(cVectorEvent));
    return self;
}
uint32_t __fastcall cVectorEventAdapters::EventType(const cVectorEvent *self, void *)
{
    [[msvc::forceinline_calls]] return self->cVectorEvent::GetEventType();
}
cIEventHeader *__fastcall cVectorEventAdapters::CloneInto(const cVectorEvent *self, void *, void *memory)
{
    [[msvc::forceinline_calls]] return self->cVectorEvent::CloneInto(memory);
}

} // namespace nGZEvent
