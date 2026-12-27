// nGZEvent::cConnectionChangedEvent (lane 261203i): see gz/cConnectionManager.h. Speed-built, as the original's slots 1, 3 and 6 are; the copy constructor, the destructor and the copy-construct entry point
// are in cConnectionChangedEvent.size.cpp.
#include "gz/cConnectionManager.h"

#include <new>

namespace nGZEvent {

cIEventHeader *cConnectionChangedEvent::Assign(const cIEventHeader *other)
{
    const auto &from = *static_cast<const cConnectionChangedEvent *>(other);
    mDisconnected = from.mDisconnected;
    mSource = from.mSource;
    mTarget = from.mTarget;
    mSourceEvent = from.mSourceEvent;
    mTargetEvent = from.mTargetEvent;
    return this;
}

cIEventHeader *cConnectionChangedEvent::CopyFrom(const cIEventHeader *other) { return cConnectionChangedEvent::Assign(other); }

uint32_t cConnectionChangedEvent::GetEventType() const { return kEventType; }

uint32_t cConnectionChangedEvent::GetSize() const { return sizeof(cConnectionChangedEvent); }

uint32_t cConnectionChangedEvent::GetBodySize() const { return sizeof(cConnectionChangedEvent) - 4; }

cIEventHeader *cConnectionChangedEvent::CloneInto(void *memory) const { return ::new (memory) cConnectionChangedEvent(*this); }

// ---- the hooked entry points ----

cConnectionChangedEvent *__fastcall cConnectionChangedEventAdapters::Assign(cConnectionChangedEvent *self, void *,
                                                                             const cConnectionChangedEvent *other)
{
    [[msvc::forceinline_calls]] self->cConnectionChangedEvent::Assign(other);
    return self;
}

uint32_t __fastcall cConnectionChangedEventAdapters::GetEventType(const cConnectionChangedEvent *self, void *)
{
    [[msvc::forceinline_calls]] return self->cConnectionChangedEvent::GetEventType();
}

void *__fastcall cConnectionChangedEventAdapters::CloneInto(const cConnectionChangedEvent *self, void *, void *memory)
{
    [[msvc::forceinline_calls]] return self->cConnectionChangedEvent::CloneInto(memory);
}

} // namespace nGZEvent
