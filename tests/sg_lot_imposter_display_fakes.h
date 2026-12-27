// Shared helpers of the cLotImposterDisplay tests (tests/sg_lot_imposter_display.cpp and
// tests/sg_lot_imposter_display_geometry.cpp): the game allocator's stand-ins, the text helpers, a counted hand-out of a
// fake and the outcome taker. Moved from sg_lot_imposter_display.cpp (lane 261112i).
#pragma once

#include "ts_services_fixture.h"

#include <cstdint>
#include <cstring>
#include <new>

namespace lotimpdisp_test {

using namespace svcfx;

// ---- stand-ins ----
inline void *__cdecl GameNew(size_t n) { return ::operator new(n); }
inline void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

// ---- text ----
inline uint32_t Hash(const char *s)
{
    if (!s) return 0;
    uint32_t h = 2166136261u;
    for (; *s; ++s) h = (h ^ uint8_t(*s)) * 16777619u;
    return h;
}
inline const char *Text(uint32_t p) { return reinterpret_cast<const char *>(uintptr_t(p)); }
inline float Bits(uint32_t v)
{
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}

// ---- fakes ----
inline void HandOutFake(uint32_t at, unsigned which)
{
    *reinterpret_cast<void **>(uintptr_t(at)) = &F(which);
    ++F(which).refs;
}

// ---- outcomes ----
inline Blob Take(uint32_t result)
{
    Blob o = gEv;
    gEv.clear();
    o.push_back(0xeeee);
    o.push_back(result);
    return o;
}

} // namespace lotimpdisp_test
