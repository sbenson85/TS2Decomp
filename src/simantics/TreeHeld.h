#pragma once
#include "game/vtable.h"
#include "gz/cIGZUnknown.h"

#include <cstdint>

// A reference to a game object (cIGZUnknown layout: slot 1 AddRef, slot 2 Release) held by a stack local. The
// interpreter code takes these where the original calls AddRef after fetching an object and Release on every path
// out (including the unwinding of a thrown error code). The pointer is borrowed until Hold/construct; assigning
// releases the old object after adding the new one's reference (the order of the original's holder helpers).
template <typename T> class TreeHeld {
public:
    TreeHeld() = default;
    explicit TreeHeld(T *object) : mObject(object) { AddRefObject(); }
    TreeHeld(const TreeHeld &) = delete;
    TreeHeld &operator=(const TreeHeld &) = delete;
    ~TreeHeld() { ReleaseObject(); }

    T *get() const { return mObject; }
    T *operator->() const { return mObject; }
    explicit operator bool() const { return mObject != nullptr; }

    // Adds a reference to `target` (when non-null) and holds it; the previous object is not released: use only on an
    // empty holder.
    void Hold(T *target)
    {
        mObject = target;
        AddRefObject();
    }
    // Releases now (the holder is empty afterwards).
    void Reset()
    {
        T *old = mObject;
        mObject = nullptr;
        if (old) As<cIGZUnknown>(old)->Release();
    }
    // The address for an out-parameter that stores a pointer which already carries its own reference (QueryInterface).
    T **Receive() { return &mObject; }
    // Takes over the reference an untyped out-parameter's answer already carries: use only on an empty holder.
    void Adopt(void *answered) { mObject = static_cast<T *>(answered); }

private:
    void AddRefObject()
    {
        if (mObject) As<cIGZUnknown>(mObject)->AddRef();
    }
    void ReleaseObject()
    {
        if (mObject) As<cIGZUnknown>(mObject)->Release();
    }

    T *mObject = nullptr;
};
