// nTSSG::cTSSGSystem's sources only: references the system holds and counts through a virtual base.
#pragma once

#include "gz/cIGZUnknown.h"

#include <cstdint>

namespace nTSSG {

// The virtual base `entry` of `object`, whose virtual-base table pointer is at +vbptr (MSVC's layout: the table holds
// offsets from that pointer). Entry 1 is the counted face (cIGZUnknown).
// The system holds these references untyped (the cinematic a cICinematicScene, its selection and actors cIObject faces,
// the controller a cIAnimRequest), so this is the one place that reads the table by hand. Members whose class is ours
// (cConfigParserState) convert to their base in C++ instead.
inline void *VirtualBase(void *ptr, uint32_t vbptr, int entry)
{
    auto *at = static_cast<uint8_t *>(ptr) + vbptr;
    const int32_t *table = *reinterpret_cast<int32_t *const *>(at);
    return at + table[entry];
}

inline cIGZUnknown *CountedBase(void *ptr, uint32_t vbptr)
{
    return static_cast<cIGZUnknown *>(VirtualBase(ptr, vbptr, 1));
}

// Releases `ptr` (when there is one) through its counted virtual base.
inline void ReleaseVirtual(void *ptr, uint32_t vbptr)
{
    if (ptr) CountedBase(ptr, vbptr)->Release();
}

// Clears `ref`, then releases the old object through its counted virtual base.
inline void DropVirtual(void *&ref, uint32_t vbptr)
{
    if (void *old = ref) {
        ref = nullptr;
        CountedBase(old, vbptr)->Release();
    }
}

// Releases a face whose cIGZUnknown is a virtual base when leaving scope.
template <class Face, class ReleaseBase = cIGZUnknown> struct ScopedVirtualFace {
    void *raw = nullptr;
    Face *Get() const { return static_cast<Face *>(raw); }
    ~ScopedVirtualFace()
    {
        if (raw) static_cast<ReleaseBase *>(Get())->Release();
    }
    ScopedVirtualFace() = default;
    ScopedVirtualFace(const ScopedVirtualFace &) = delete;
    ScopedVirtualFace &operator=(const ScopedVirtualFace &) = delete;
};

} // namespace nTSSG
