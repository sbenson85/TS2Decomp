// Differential test for the string property set's base constructor 0x1bec45 (cGZPropertySetT<string traits>, 0x18 bytes;
// hooked to cGZPropertySetStringAdapters::ConstructBase, src/gz/cGZPropertySet.h). 0x22b157 (cGZPropertySetString's
// constructor) is tested in tests/gz_property_set.cpp; the other constructors once here moved with their classes (0xd0b6c0
// tests/world_db.cpp, 0xc26045 tests/gz_property_manager.cpp, 0xc644aa tests/rz_net_ssl_manager.cpp).
//
// Method: two blocks with the same random fill, the original constructor on one and ours on the other. Compared: the result
// pointer and the whole block, the object's 0x18 bytes and 16 bytes past it (left as they were). The vtable word at +0 is the
// game's 0xda3dc0 on the original side and our base's table on ours (a registered pair, tests/vt_pairs.cpp).
#include "difftest.h"
#include "vt_pairs.h"
#include "gz/cGZPropertySet.h"

#include <random>

namespace {

constexpr size_t kSize = sizeof(cGZPropertySetStringBase), kTail = 16;

} // namespace

DIFF_TEST(AppInit_PropertySetBase_Construct, 0x1bec45)
{
    static_assert(kSize == 0x18);
    auto orig = ctx.Original<void *(__thiscall *)(void *)>(0x1bec45);
    for (uint32_t seed = 1; seed <= 4; ++seed) {
        alignas(8) uint8_t a[kSize + kTail], b[kSize + kTail];
        std::mt19937 rng(seed);
        for (size_t i = 0; i < sizeof(a); ++i) a[i] = b[i] = static_cast<uint8_t>(rng());
        void *ra = orig(a);
        void *rb = cGZPropertySetStringAdapters::ConstructBase(b, nullptr);
        ++ctx.cases;
        if (ra != a || rb != b) ctx.Fail("seed %u: result differs", seed);
        if (const size_t first = vtpair::FirstDiffBytes(a, b, sizeof(a)); first != sizeof(a))
            ctx.Fail("seed %u: blocks differ at +0x%zx (original %02x, ours %02x)", seed, first, a[first], b[first]);
    }
}
