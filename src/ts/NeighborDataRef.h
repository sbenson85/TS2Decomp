#pragma once
#include "gz/cIGZUnknown.h"

// A counted reference to a game object whose interface the holder does not know: the value type of the neighbourhood
// containers (families, lots, neighbours, the import/export contexts' lists). Only cIGZUnknown's AddRef and Release are
// used; null is allowed. 4 bytes, so the containers' nodes have the game's layout, and erasing a node releases its object as
// the game's container code does. A holder that knows its interface uses cRZAutoRefCount<T> (gz/cRZAutoRefCount.h).
class NeighborDataRef {
public:
    NeighborDataRef() = default;
    explicit NeighborDataRef(void *object) : mObject(object) { Retain(); }
    NeighborDataRef(const NeighborDataRef &other) : mObject(other.mObject) { Retain(); }
    NeighborDataRef &operator=(const NeighborDataRef &other) { Assign(other.mObject); return *this; }
    ~NeighborDataRef() noexcept(false) { Drop(mObject); }

    // Counts the new object, stores it, then releases the old one (in that order: a throwing AddRef leaves the old object in
    // place); nothing happens for the same pointer.
    void Assign(void *object);
    void *Get() const { return mObject; }

private:
    void Retain() const { Hold(mObject); }
    static void Hold(void *object);
    static void Drop(void *object);
    void *mObject = nullptr;
};
static_assert(sizeof(NeighborDataRef) == 4);
