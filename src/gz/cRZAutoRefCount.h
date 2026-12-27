#pragma once
#include <cstdint>

#include "gz/cIGZUnknown.h"

// A counted interface pointer (the game's cRZAutoRefCount<T>, inlined almost everywhere): AddRef when a pointer is taken
// in, Release when it is dropped. T is a generated interface or ::cIGZUnknown; only slots 1 (AddRef) and 2 (Release) are
// used. Hoisted from ts/cTSFamilyRelationshipArray.h by lane 261126f.
//
// The image keeps one out-of-line copy of the assignment, 0x257cb0 (__thiscall, ret 4, returns this; every instantiation
// folded into it, about 28 callers): nothing when assigned to itself; otherwise Assign. It is hooked to
// cRZAutoRefCount<cIGZUnknown>::operator= (src/hook/tables/cRZAutoRefCount.cpp). Assigning a plain pointer has one too,
// 0x1ab60e (__thiscall, ret 4, returns this: Assign; the expat parser's handler setters and two fresh players call it), hooked
// to operator=(T *) (src/hook/tables/cGZExpatXmlParser.cpp).
template <class T> class cRZAutoRefCount {
public:
    cRZAutoRefCount() = default;
    explicit cRZAutoRefCount(T *pointer) : mObject(pointer)
    {
        if (pointer) pointer->AddRef();
    }
    cRZAutoRefCount(const cRZAutoRefCount &other) : cRZAutoRefCount(other.Get()) {}
    cRZAutoRefCount &operator=(const cRZAutoRefCount &other)
    {
        if (&other != this) Assign(other.Get());
        return *this;
    }
    cRZAutoRefCount &operator=(T *pointer)
    {
        Assign(pointer);
        return *this;
    }
    ~cRZAutoRefCount() noexcept(false) // noexcept(false): as NeighborDataRef (the EH frames of the callers)
    {
        if (mObject) Get()->Release();
    }

    // Counts the new object, stores it, then releases the old one; nothing for the same pointer (NeighborDataRef::Assign's
    // order, which the SetRelationship difftest checks).
    void Assign(T *pointer)
    {
        T *old = Get();
        if (pointer == old) return;
        if (pointer) pointer->AddRef();
        mObject = pointer;
        if (old) old->Release();
    }
    // For an out-parameter (QueryInterface, GetClassObject, GetResource): releases what is held, the slot nulled first, and
    // hands out the slot. The original's `if (p) { t = p; p = 0; t->Release(); } f(..., &p)`. The slot is held as a void *,
    // the type the out-parameter callers fill, so handing it out aliases nothing.
    void **AsPPVoid()
    {
        if (mObject) {
            T *old = Get();
            mObject = nullptr;
            old->Release();
        }
        return &mObject;
    }
    // The same for a typed out-parameter (T **): the call fills a T * of its own, taken over (no AddRef) when the full
    // expression holding the call ends, so `if (!f(..., ref.AsOut())) return;` sees the pointer once f returns.
    class TypedOut {
    public:
        explicit TypedOut(cRZAutoRefCount &owner) : mOwner(owner) {}
        TypedOut(const TypedOut &) = delete;
        TypedOut &operator=(const TypedOut &) = delete;
        ~TypedOut() { mOwner.mObject = mSlot; }
        operator T **() { return &mSlot; }

    private:
        cRZAutoRefCount &mOwner;
        T *mSlot = nullptr;
    };
    TypedOut AsOut()
    {
        AsPPVoid();
        return TypedOut(*this);
    }
    T *Get() const { return static_cast<T *>(mObject); }
    T *operator->() const { return Get(); }
    explicit operator bool() const { return mObject != nullptr; }

private:
    void *mObject = nullptr;
};
static_assert(sizeof(cRZAutoRefCount<cIGZUnknown>) == 4);
