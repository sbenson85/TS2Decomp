#include "rz/RZAutoRef.h"

#include "gz/cIGZUnknown.h"

#include <new>

namespace {

// The held objects are cIGZUnknown faces. Results of AddRef and Release are not used by any of these functions.
cIGZUnknown *Unknown(void *held)
{
    return static_cast<cIGZUnknown *>(held);
}

// The cIGZUnknown base of `derived`, a class with a virtual base: the vbptr is at derived+4, and entry 1 of its table
// (at vbptr+4) is the displacement from derived+4 to the base (any such class: the holders' owners are not identified).
cIGZUnknown *VirtualBaseOf(void *derived)
{
    char *const base = static_cast<char *>(derived);
    const char *const vbptr = *reinterpret_cast<char **>(base + 4);
    const int32_t displacement = *reinterpret_cast<const int32_t *>(vbptr + 4);
    return reinterpret_cast<cIGZUnknown *>(base + 4 + displacement);
}

} // namespace

void RZAutoRef::ReleaseObject() noexcept
{
    // The original is `try { p->Release(); } catch (...) {}` compiled with /EHs (FuncInfo flags 5,
    // one try block whose catch(...) is C++ only). Our /EHsc catch(...) does the same.
    if (!mObject) return;
    try {
        Unknown(mObject)->Release();
    } catch (...) {
    }
}

void RZAutoRef::ReleaseUnguarded() noexcept
{
    if (mObject) Unknown(mObject)->Release();
}

RZAutoRef *RZAutoRef::DeletingDestructor(uint32_t flags)
{
    ReleaseUnguarded();
    if (flags & 1) ::operator delete(this, sizeof(RZAutoRef));
    return this;
}

RZAutoRef *RZAutoRef::Reset()
{
    void *object = mObject;
    mObject = nullptr;
    if (object) Unknown(object)->Release();
    return this;
}

void RZAutoRef::ReleaseVirtualBase() noexcept
{
    if (mObject) VirtualBaseOf(mObject)->Release();
}

RZAutoRef *RZAutoRef::ResetVirtualBase()
{
    void *object = mObject;
    mObject = nullptr;
    if (object) VirtualBaseOf(object)->Release();
    return this;
}

template <uint32_t Offset> void RZRefField<Offset>::ReleaseRef() noexcept
{
    if (mRef) Unknown(mRef)->Release();
}

template <uint32_t Offset> void RZRefField<Offset>::AssignRef(void *p)
{
    if (p == mRef) return;
    if (p) Unknown(p)->AddRef();
    void *old = mRef;
    if (old) Unknown(old)->Release();
    mRef = p;
}

template <uint32_t Offset> void RZRefField<Offset>::AssignRefAlways(void *p)
{
    if (p) Unknown(p)->AddRef();
    void *old = mRef;
    if (old) Unknown(old)->Release();
    mRef = p;
}

template struct RZRefField<0x10>;
template struct RZRefField<0x28>;
