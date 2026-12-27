// Differential tests for the helpers GenericSimCall (0x58bc50) cases reach: CheckStackObject (0x54b2d0), the rectangle-list
// constructor (0x57c6d0) and destructor (0x1d20f0). Each runs the original and ours on the same inputs and compares the
// result, the bytes the call leaves behind and the fake calls it makes (the object's attribute-table accessor, the table's
// flag word, the allocator service's free).
#include "difftest.h"
#include "scoped_restore.h"
#include "app/AppInit.h"
#include "simantics/PrimGenericSimCallHelpers.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

namespace {

std::vector<uint32_t> gLog;

// The attribute table: slot 3 answers the flag word the seed gave for index 0xcb.
uint32_t gFlagAnswer = 0;
uint32_t __fastcall TableFlags(void *, void *, uint32_t index)
{
    gLog.push_back(0x3000u);
    gLog.push_back(index);
    return gFlagAnswer;
}
void *gTableVTable[8];
struct FakeTable {
    void **vtable = gTableVTable;
} gTable;

// The object: slot 64 (0x100) answers the table.
void *__fastcall ObjectTable(void *, void *)
{
    gLog.push_back(0x64u);
    return &gTable;
}
void *gObjectVTable[96];
struct FakeObject {
    void **vtable = gObjectVTable;
    uint32_t pad[7] = {};
} gObject;

void SetupFakes()
{
    std::memset(gTableVTable, 0, sizeof(gTableVTable));
    std::memset(gObjectVTable, 0, sizeof(gObjectVTable));
    gTableVTable[3] = reinterpret_cast<void *>(&TableFlags);
    gObjectVTable[64] = reinterpret_cast<void *>(&ObjectTable);
}

} // namespace

DIFF_TEST(GscHelpers_CheckStackObject, 0x54b2d0)
{
    SetupFakes();
    using Fn = uint8_t(__cdecl *)(void *);
    Fn original = ctx.Original<Fn>(0x54b2d0);
    Fn ours = &gschelpers::GscHelperAdapters::CheckStackObject;
    uint32_t *maskGlobal = ctx.image.At<uint32_t>(appinit::kOptionMaskRva);
    ScopedRestore restoreMask(*maskGlobal);
    std::mt19937 rng(0x54b2d0);
    const uint32_t answers[] = {0xd07b9ce9u, 0xd07b9ce8u, 0xd07b9cebu, 0u, 0xffffffffu, 0x17b9ce9u, 0x907b9ce9u};
    const uint32_t masks[] = {1u, 8u, 0x10u, 0x7fu, 0xfffffff7u, 0xffffffffu, 0x80000008u, 0x1000u};
    for (uint32_t answer : answers) {
        for (uint32_t mask : masks) {
            gFlagAnswer = answer;
            *maskGlobal = mask;
            gLog.clear();
            const uint8_t a = original(&gObject);
            const std::vector<uint32_t> logA = gLog;
            gLog.clear();
            const uint8_t b = ours(&gObject);
            ++ctx.cases;
            if (a != b || logA != gLog) ctx.Fail("answer %08x mask %08x: original %02x (%zu calls), ours %02x (%zu calls)", answer, mask, a, logA.size(), b, gLog.size());
            if (a > 1) ctx.Fail("answer %08x mask %08x: result %02x is not a flag", answer, mask, a);
        }
    }
}

DIFF_TEST(GscHelpers_RectListConstruct, 0x57c6d0)
{
    using Fn = void *(__thiscall *)(void *);
    Fn original = ctx.Original<Fn>(0x57c6d0);
    std::mt19937 rng(0x57c6d0);
    for (int i = 0; i < 12; ++i) {
        alignas(16) uint8_t a[0x30], b[0x30];
        for (int j = 0; j < 0x30; ++j) a[j] = b[j] = static_cast<uint8_t>(rng());
        void *const returnedA = original(a);
        void *const returnedB = gschelpers::GscHelperAdapters::ConstructRectList(reinterpret_cast<RectBuffer *>(b), nullptr);
        ++ctx.cases;
        if (returnedA != a || returnedB != b) ctx.Fail("case %d: the constructor must return its argument (original %p, ours %p)", i, returnedA, returnedB);
        if (std::memcmp(a, b, sizeof(a)) != 0) ctx.Fail("case %d: bytes differ after construction", i);
    }
}

namespace {

std::vector<const void *> gFreed;
uint32_t __fastcall ServiceNop(void *, void *) { return 0; }
void *__fastcall ServiceAlloc(void *, void *, uint32_t n) { return std::malloc(n ? n : 1); }
void __fastcall ServiceFree(void *, void *, void *p)
{
    gFreed.push_back(p);
}
void *gServiceVTable[5] = {reinterpret_cast<void *>(&ServiceNop), reinterpret_cast<void *>(&ServiceNop), reinterpret_cast<void *>(&ServiceNop),
                           reinterpret_cast<void *>(&ServiceAlloc), reinterpret_cast<void *>(&ServiceFree)};
void *gServiceObject = gServiceVTable;

} // namespace

// The destructor frees a non-empty vector through the allocator service (cache 0x10c95d4, guard 0x10c95d8) and zeroes the
// vector's three words; an empty one is left alone. The extent words are not touched.
DIFF_TEST(GscHelpers_RectListDestruct, 0x1d20f0)
{
    using Fn = void *(__thiscall *)(void *);
    Fn original = ctx.Original<Fn>(0x1d20f0);
    void **cache = ctx.image.At<void *>(0x10c95d4);
    int32_t *guard = ctx.image.At<int32_t>(0x10c95d8);
    ScopedRestore restoreCache(*cache);
    ScopedRestore restoreGuard(*guard);
    *cache = &gServiceObject;
    *guard = INT32_MIN;
    std::mt19937 rng(0x1d20f0);
    for (int i = 0; i < 24; ++i) {
        alignas(16) uint8_t a[0x30], b[0x30];
        for (int j = 0; j < 0x30; ++j) a[j] = b[j] = static_cast<uint8_t>(rng());
        uint32_t words[3];
        words[0] = (i % 3 == 0) ? 0u : (0x100000u + 16u * (rng() & 0xff));
        words[1] = words[0] + 16u * (rng() & 7);
        words[2] = words[0] + 16u * (rng() & 15);
        std::memcpy(a, words, 12);
        std::memcpy(b, words, 12);
        gFreed.clear();
        original(a);
        const std::vector<const void *> freedA = gFreed;
        gFreed.clear();
        gschelpers::GscHelperAdapters::DestructRectList(reinterpret_cast<RectBuffer *>(b), nullptr);
        ++ctx.cases;
        if (std::memcmp(a, b, sizeof(a)) != 0) ctx.Fail("case %d: bytes differ after destruction", i);
        if (freedA != gFreed) ctx.Fail("case %d: original freed %zu blocks, ours %zu", i, freedA.size(), gFreed.size());
        if (words[0] != 0 && freedA.size() != 1) ctx.Fail("case %d: a non-empty list was not freed once", i);
    }
}
