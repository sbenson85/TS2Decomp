// The float parameter events (lane 261128d): src/gz/cFloatEvents.h.
#include "gz/cFloatEvents.h"

#include <cstring>
#include <new>

// Our vtables under C names (each class's OwnVTable, the header).
#pragma comment(linker, "/alternatename:_ts2_cFloatEvent_vftable=??_7cFloatEvent@nGZEvent@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cVector2fEvent_vftable=??_7cVector2fEvent@nGZEvent@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cVector3fEvent_vftable=??_7cVector3fEvent@nGZEvent@@6B@")

namespace nGZEvent {

// The values are copied as bytes, as the game's moves do (any float bit pattern kept).

// ---- cScalarEvent<float> ----
cIEventHeader *cFloatEvent::Assign(const cIEventHeader *other)
{
    std::memcpy(&mValue, &static_cast<const cFloatEvent *>(other)->mValue, sizeof(mValue));
    return this;
}
cIEventHeader *cFloatEvent::CopyFrom(const cIEventHeader *other) { return cFloatEvent::Assign(other); }
uint32_t cFloatEvent::GetEventType() const { return kType; }
uint32_t cFloatEvent::GetSize() const { return sizeof(cFloatEvent); }
uint32_t cFloatEvent::GetBodySize() const { return sizeof(cFloatEvent) - 4; }

cIEventHeader *cFloatEvent::CloneInto(void *memory) const
{
    cFloatEvent *const copy = ::new (memory) cFloatEvent(0.0f);
    std::memcpy(&copy->mValue, &mValue, sizeof(mValue));
    return copy;
}

// ---- cVectorEvent<cVector<2, float>> ----
cIEventHeader *cVector2fEvent::Assign(const cIEventHeader *other)
{
    std::memcpy(mValue, static_cast<const cVector2fEvent *>(other)->mValue, sizeof(mValue));
    return this;
}
cIEventHeader *cVector2fEvent::CopyFrom(const cIEventHeader *other) { return cVector2fEvent::Assign(other); }
uint32_t cVector2fEvent::GetEventType() const { return kType; }
uint32_t cVector2fEvent::GetSize() const { return sizeof(cVector2fEvent); }
uint32_t cVector2fEvent::GetBodySize() const { return sizeof(cVector2fEvent) - 4; }

cIEventHeader *cVector2fEvent::CloneInto(void *memory) const
{
    cVector2fEvent *const copy = ::new (memory) cVector2fEvent(0.0f, 0.0f);
    std::memcpy(copy->mValue, mValue, sizeof(mValue));
    return copy;
}

// ---- cVectorEvent<cVector<3, float>> ----
cIEventHeader *cVector3fEvent::Assign(const cIEventHeader *other)
{
    std::memcpy(mValue, static_cast<const cVector3fEvent *>(other)->mValue, sizeof(mValue));
    return this;
}
cIEventHeader *cVector3fEvent::CopyFrom(const cIEventHeader *other) { return cVector3fEvent::Assign(other); }
uint32_t cVector3fEvent::GetEventType() const { return kType; }
uint32_t cVector3fEvent::GetSize() const { return sizeof(cVector3fEvent); }
uint32_t cVector3fEvent::GetBodySize() const { return sizeof(cVector3fEvent) - 4; }

cIEventHeader *cVector3fEvent::CloneInto(void *memory) const
{
    cVector3fEvent *const copy = ::new (memory) cVector3fEvent(0.0f, 0.0f, 0.0f);
    std::memcpy(copy->mValue, mValue, sizeof(mValue));
    return copy;
}

// ---- the adapters (the game's tables' own slots) ----
uint32_t __fastcall cFloatEventsAdapters::FloatEventType(const cFloatEvent *self, void *)
{
    [[msvc::forceinline_calls]] return self->cFloatEvent::GetEventType();
}
cIEventHeader *__fastcall cFloatEventsAdapters::FloatCloneInto(const cFloatEvent *self, void *, void *memory)
{
    [[msvc::forceinline_calls]] return self->cFloatEvent::CloneInto(memory);
}
uint32_t __fastcall cFloatEventsAdapters::Vector2EventType(const cVector2fEvent *self, void *)
{
    [[msvc::forceinline_calls]] return self->cVector2fEvent::GetEventType();
}
cIEventHeader *__fastcall cFloatEventsAdapters::Vector2CloneInto(const cVector2fEvent *self, void *, void *memory)
{
    [[msvc::forceinline_calls]] return self->cVector2fEvent::CloneInto(memory);
}
// 0x2cbc10: the base's destructor leaves the event header's table, then with flags & 1 the 0x10 bytes are freed.
cVector3fEvent *__fastcall cFloatEventsAdapters::Vector3DeletingDestructor(cVector3fEvent *self, void *, uint32_t flags)
{
    self->cVector3fEvent::~cVector3fEvent();
    if (flags & 1) ::operator delete(self, sizeof(cVector3fEvent));
    return self;
}
cIEventHeader *__fastcall cFloatEventsAdapters::Vector3Assign(cVector3fEvent *self, void *, const cIEventHeader *other)
{
    [[msvc::forceinline_calls]] return self->cVector3fEvent::Assign(other);
}
uint32_t __fastcall cFloatEventsAdapters::Vector3EventType(const cVector3fEvent *self, void *)
{
    [[msvc::forceinline_calls]] return self->cVector3fEvent::GetEventType();
}
cIEventHeader *__fastcall cFloatEventsAdapters::Vector3CloneInto(const cVector3fEvent *self, void *, void *memory)
{
    [[msvc::forceinline_calls]] return self->cVector3fEvent::CloneInto(memory);
}

} // namespace nGZEvent
