// nGZEvent::cConnectionChangedEvent's copy constructor, destructor and copy-construct entry point (lane 261203i): see gz/cConnectionManager.h. Size-built, as the
// original's are; the slots are in cConnectionChangedEvent.cpp.
#include "gz/cConnectionManager.h"

#include <new>

#pragma comment(linker, "/alternatename:_ts2_cConnectionChangedEvent_vftable=??_7cConnectionChangedEvent@nGZEvent@@6B@")

namespace nGZEvent {

cConnectionChangedEvent::cConnectionChangedEvent(const cConnectionChangedEvent &other)
    : mDisconnected(other.mDisconnected),
      mSource(other.mSource),
      mTarget(other.mTarget),
      mSourceEvent(other.mSourceEvent),
      mTargetEvent(other.mTargetEvent)
{
}

cConnectionChangedEvent *__fastcall cConnectionChangedEventAdapters::DeletingDestructor(cConnectionChangedEvent *self, void *,
                                                                                         uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cConnectionChangedEvent::~cConnectionChangedEvent();
    if (flags & 1) ::operator delete(self, sizeof(cConnectionChangedEvent));
    return self;
}

cConnectionChangedEvent *__fastcall cConnectionChangedEventAdapters::CopyConstruct(cConnectionChangedEvent *self, void *,
                                                                                    const cConnectionChangedEvent *other)
{
    [[msvc::forceinline_calls]] return ::new (self) cConnectionChangedEvent(*other);
}

} // namespace nGZEvent
