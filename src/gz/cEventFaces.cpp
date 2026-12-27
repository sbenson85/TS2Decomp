// The event faces (cEventFaces.h): the image-free program's tables for nGZEvent::cNullEvent and cScalarEvent<unsigned long>.
#include "gz/cEventFaces.h"

#include <new>

namespace rzface {

using nGZEvent::cIEventHeader;

// ---- cNullEvent ----
// No fields: the copy has nothing to take (the game's slots 1 and 2 are a bare `ret 4`; ours gives the body).
cIEventHeader *cNullEvent::Assign(const cIEventHeader *) { return this; }
cIEventHeader *cNullEvent::CopyFrom(const cIEventHeader *other) { return cNullEvent::Assign(other); }
uint32_t cNullEvent::GetEventType() const { return kEventType; }
uint32_t cNullEvent::GetSize() const { return sizeof(cNullEvent); }
uint32_t cNullEvent::GetBodySize() const { return 0; }
cIEventHeader *cNullEvent::CloneInto(void *memory) const { return ::new (memory) cNullEvent; }

// ---- cScalarEvent<T> ----
// The game's copy and clone are void (their result register holds the value); ours give the body.
template <typename T> cIEventHeader *cScalarEvent<T>::Assign(const cIEventHeader *other)
{
    mValue = static_cast<const cScalarEvent *>(other)->mValue;
    return this;
}
template <typename T> cIEventHeader *cScalarEvent<T>::CopyFrom(const cIEventHeader *other) { return cScalarEvent::Assign(other); }
template <> uint32_t cScalarEvent<unsigned long>::GetEventType() const { return 0x7b22dd0f; }
template <typename T> uint32_t cScalarEvent<T>::GetSize() const { return sizeof(cScalarEvent); }
template <typename T> uint32_t cScalarEvent<T>::GetBodySize() const { return sizeof(cScalarEvent) - 4; }
template <typename T> cIEventHeader *cScalarEvent<T>::CloneInto(void *memory) const
{
    return ::new (memory) cScalarEvent(mValue);
}
template class cScalarEvent<unsigned long>;

} // namespace rzface
