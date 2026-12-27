#include "ts/NeighborDataRef.h"

void NeighborDataRef::Assign(void *object)
{
    void *old = mObject;
    if (object == old) return;
    Hold(object);
    mObject = object;
    Drop(old);
}

void NeighborDataRef::Hold(void *object)
{
    if (object) static_cast<cIGZUnknown *>(object)->AddRef();
}

void NeighborDataRef::Drop(void *object)
{
    if (object) static_cast<cIGZUnknown *>(object)->Release();
}
