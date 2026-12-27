#include "difftest.h"
#include "ts/cTSStringSet.h"
#include "ts/cTSResourceFactoryForIGZSerializable.h"
#include "vt_pairs.h"
#include "game/game.h"
#include "game/vtable.h"
#include <array>
#include <cstdint>
#include <cstring>
#include <random>

namespace {
// The string-set object between guard bytes, filled with the same random bytes on both sides before construction.
struct Guarded { uint8_t before[16]; alignas(4) uint8_t object[0x7c]; uint8_t after[16]; };
Guarded Seeded(uint32_t seed)
{
    Guarded value;
    std::mt19937 random(seed);
    for (auto &byte : value.before) byte = uint8_t(random());
    for (auto &byte : value.object) byte = uint8_t(random());
    for (auto &byte : value.after) byte = uint8_t(random());
    return value;
}
constexpr uint32_t kSentinel = 0x99887766;
}

// QueryInterface: the ids the switch distinguishes (1, the interface, the class id, the +4 face, neighbours of each).
// The object is built by the original constructor on both sides, so only the answer, the output and the reference
// count are compared (map head pointers differ between heaps and are not part of the answer).
DIFF_TEST(StringSet_QueryInterface, 0x1ee280) {
    const uint32_t ids[] = {1, 0xfb4cb0de, 0xfb4cbaab, 0x456b8f1d, 0, 2, 0x456b8f1c, 0x456b8f1e, 0xfb4cb0df,
        0xfb4cbaaa, 0xfb4cbaac, 0xffffffff};
    for (uint32_t i = 0; i < 48; ++i) {
        const auto seed = Seeded(0x51c0 + i);
        std::array<uint32_t, 3> summary[2];
        for (int side = 0; side < 2; ++side) {
            Guarded work = seed;
            auto *set = reinterpret_cast<cTSStringSet *>(work.object);
            if (side) ::new (set) cTSStringSet();
            else ctx.Original<cTSStringSet *(__thiscall *)(cTSStringSet *)>(0x1eace0)(set);
            set->mRefCount = 1 + i % 3;
            void *out = reinterpret_cast<void *>(uintptr_t(kSentinel));
            const bool returned = side ? static_cast<cITSStringSet *>(set)->QueryInterface(ids[i % 12], &out) :
                ctx.Original<bool(__thiscall *)(cTSStringSet *, uint32_t, void **)>(0x1ee280)(set, ids[i % 12], &out);
            summary[side] = {uint32_t(returned),
                uint32_t(uintptr_t(out) == kSentinel ? 0xdeadbeef : uintptr_t(out) - uintptr_t(set)), set->mRefCount};
            if (side) set->~cTSStringSet();
            else ctx.Original<void(__thiscall *)(cTSStringSet *)>(0x1eae50)(set);
        }
        if (summary[0] != summary[1]) ctx.Fail("QueryInterface(0x%x) differs: returned/out/refcount", ids[i % 12]);
        ++ctx.cases;
    }
}

// The string-set factory creator (cdecl): a new 8-byte factory with the factory vtable and a zero count.
DIFF_TEST(StringSetFactory_Create, 0x1eba40) {
    for (uint32_t i = 0; i < 8; ++i) {
        std::array<uint32_t, 2> summary[2];
        for (int side = 0; side < 2; ++side) {
            auto *factory = side ? reinterpret_cast<uint32_t *>(cTSResourceFactoryStringSet::Create()) :
                ctx.Original<uint32_t *(__cdecl *)()>(0x1eba40)();
            if (!factory) ctx.Fail("factory creator returned null");
            summary[side] = {uint32_t(vtpair::IsTableOf(factory[0], side ? vtpair::Side::Ours : vtpair::Side::Original,
                                                         cTSResourceFactoryStringSet::kVTable)), factory[1]};
            ::operator delete(factory);
        }
        if (summary[0] != summary[1]) ctx.Fail("string-set factory creator differs");
        ++ctx.cases;
    }
}

// Common factory slots (0 QI 0x1ee250, 1 AddRef 0x148fb0, 2 Release 0x1ee310, 5 Read 0x1474b0) called through the
// factory's real vtable on both sides.
DIFF_TEST(StringSetFactory_CommonSlots, 0x1eba40) {
    using QiFn = bool(__thiscall *)(void *, uint32_t, void **);
    using RcFn = uint32_t(__thiscall *)(void *);
    using ReadFn = bool(__thiscall *)(void *, void *, void *);
    const uint32_t iids[] = {1u, cTSResourceFactoryStringSet::kIid, 0u, 0x12345678u, 0xa56b8f16u, 0xa56b8f18u};
    for (uint32_t iid : iids) {
        std::array<uint32_t, 5> summary[2];
        for (int side = 0; side < 2; ++side) {
            void *fac = side ? static_cast<void *>(cTSResourceFactoryStringSet::Create())
                             : ctx.Original<void *(__cdecl *)()>(0x1eba40)();
            if (!fac) ctx.Fail("factory creator returned null");
            auto *words = static_cast<uint32_t *>(fac);
            void *const vtRaw = reinterpret_cast<void *>(uintptr_t(words[0]));
            auto *const vt = static_cast<void *const *>(vtRaw);
            words[1] = 1;
            void *out = reinterpret_cast<void *>(uintptr_t(kSentinel));
            const bool qi = side ? static_cast<cIGZPersistResourceFactory *>(fac)->QueryInterface(iid, &out)
                                 : reinterpret_cast<QiFn>(vt[0])(fac, iid, &out);
            const uint32_t rcAfterQi = words[1];
            const uint32_t added = side ? static_cast<cIGZPersistResourceFactory *>(fac)->AddRef()
                                        : reinterpret_cast<RcFn>(vt[1])(fac);
            const bool readOk = side ? static_cast<cIGZPersistResourceFactory *>(fac)->Read(nullptr, nullptr)
                                     : reinterpret_cast<ReadFn>(vt[5])(fac, nullptr, nullptr);
            summary[side] = {uint32_t(qi),
                             uint32_t(uintptr_t(out) == kSentinel ? 0xdeadbeef : uintptr_t(out) - uintptr_t(fac)),
                             rcAfterQi, added, uint32_t(readOk)};
            // Release all refs down to 0 and verify deletion happens only on the final release.
            difftest::FreeRecorder frees;
            uint32_t rc = added;
            uint32_t freesBeforeLast = 0;
            while (rc > 0) {
                const bool wasLast = (rc == 1);
                const uint32_t next = side ? static_cast<cIGZPersistResourceFactory *>(fac)->Release()
                                           : reinterpret_cast<RcFn>(vt[2])(fac);
                if (!wasLast) freesBeforeLast = frees.Count();
                if (next != rc - 1) ctx.Fail("Release returned %u, expected %u", next, rc - 1);
                rc = next;
            }
            frees.Stop();
            if (freesBeforeLast != 0 || frees.Count() != 1)
                ctx.Fail("Release free count differs: beforeLast=%u total=%u", freesBeforeLast, frees.Count());
        }
        if (summary[0] != summary[1]) ctx.Fail("StringSetFactory_CommonSlots(0x%x) differs", iid);
        ++ctx.cases;
    }
}

// The generic persist factory creator (cdecl, registered for the factory class id 0xaba91d51).
DIFF_TEST(GenericFactory_Create, 0x1f6740) {
    for (uint32_t i = 0; i < 8; ++i) {
        std::array<uint32_t, 2> summary[2];
        for (int side = 0; side < 2; ++side) {
            auto *factory = side ? reinterpret_cast<uint32_t *>(cTSResourceFactoryForIGZSerializable::Create()) :
                ctx.Original<uint32_t *(__cdecl *)()>(0x1f6740)();
            if (!factory) ctx.Fail("factory creator returned null");
            summary[side] = {uint32_t(vtpair::IsTableOf(factory[0], side ? vtpair::Side::Ours : vtpair::Side::Original,
                                                         cTSResourceFactoryForIGZSerializable::kVTable)), factory[1]};
            ::operator delete(factory);
        }
        if (summary[0] != summary[1]) ctx.Fail("generic factory creator differs");
        ++ctx.cases;
    }
}

// Destruct on a constructed set: the vtables go back and the two map heads are freed (with the map destructors),
// the same number of frees on both sides. The stale map pointers differ, so only the vtables and the frees compare.
DIFF_TEST(StringSet_Destruct, 0x1eae50) {
    for (uint32_t i = 0; i < 8; ++i) {
        const auto seed = Seeded(0x7e57 + i);
        std::array<uint32_t, 3> summary[2];
        for (int side = 0; side < 2; ++side) {
            Guarded work = seed;
            auto *set = reinterpret_cast<cTSStringSet *>(work.object);
            if (side) ::new (set) cTSStringSet();
            else ctx.Original<cTSStringSet *(__thiscall *)(cTSStringSet *)>(0x1eace0)(set);
            difftest::FreeRecorder frees;
            if (side) set->cTSStringSet::~cTSStringSet();
            else ctx.Original<void(__thiscall *)(cTSStringSet *)>(0x1eae50)(set);
            frees.Stop();
            const auto *words = reinterpret_cast<const uint32_t *>(set);
            const auto expectedSide = side ? vtpair::Side::Ours : vtpair::Side::Original;
            summary[side] = {frees.Count(),
                uint32_t(vtpair::IsTableOf(words[0], expectedSide, cTSStringSet::kVTable)),
                uint32_t(vtpair::IsTableOf(words[1], expectedSide, cTSStringSet::kPersistVTable))};
        }
        if (summary[0] != summary[1]) ctx.Fail("Destruct: frees or vtables differ");
        ++ctx.cases;
    }
}
