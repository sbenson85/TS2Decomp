// Differential tests for cFrameCache's constructor (0xa9d8b0) and the director's factory (0xaa0e60)
// (src/sg/cFrameCache.h, lane 261127h): the constructor on 0x50 random bytes, the 0x50 bytes after and the returned
// pointer compared (the table word paired: ours stores our table); the factory with the game's operator new patched to the CRT's on both sides, the made object's
// bytes compared (the pointers are the allocator's, so only whether one came back). QueryInterface (0xaa21a0) on a probe
// object (tests/slot_probe.h) whose slot 1 (AddRef) logs.
#include "difftest.h"
#include "code_patch.h"
#include "sg/cFrameCache.h"
#include "slot_probe.h"
#include "vt_pairs.h"

#include <cstdio>
#include <cstring>
#include <new>
#include <random>

using nGZSceneGraph::cFrameCache;

namespace {

void *__cdecl GameNew(size_t n) { return ::operator new(n); }

} // namespace

DIFF_TEST(sg_frame_cache_construct, 0xa9d8b0)
{
    using Fn = void *(__thiscall *)(void *);
    auto orig = ctx.Original<Fn>(0xa9d8b0);
    std::mt19937 gen(0xa9d8b0);
    for (int i = 0; i < 200; ++i) {
        alignas(8) uint8_t fill[sizeof(cFrameCache)], a[sizeof(cFrameCache)], b[sizeof(cFrameCache)];
        for (auto &x : fill) x = static_cast<uint8_t>(i % 3 == 0 ? 0xff : gen());
        std::memcpy(a, fill, sizeof(fill));
        std::memcpy(b, fill, sizeof(fill));
        void *const ra = orig(a);
        void *const rb = new (b) cFrameCache;
        char what[64];
        std::snprintf(what, sizeof(what), "Construct case %d", i);
        ++ctx.cases;
        if (reinterpret_cast<uint8_t *>(ra) - a != reinterpret_cast<uint8_t *>(rb) - b) ctx.Fail("%s: returned %p vs %p", what, ra, rb);
        const size_t k = vtpair::FirstDiffBytes(a, b, sizeof(a));
        if (k != sizeof(a)) ctx.Fail("%s: byte +%#x original %02x ours %02x", what, unsigned(k), a[k], b[k]);
    }
}

DIFF_TEST(sg_frame_cache_create, 0xaa0e60)
{
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    using Fn = void *(__cdecl *)();
    auto orig = ctx.Original<Fn>(0xaa0e60);
    for (int i = 0; i < 20; ++i) {
        void *const a = orig();
        cFrameCache *const b = cFrameCache::Create();
        ++ctx.cases;
        if ((a != nullptr) != (b != nullptr)) ctx.Fail("Create case %d: original %p ours %p", i, a, static_cast<void *>(b));
        if (a && b) {
            const size_t k = vtpair::FirstDiffBytes(a, b, sizeof(cFrameCache));
            if (k != sizeof(cFrameCache))
                ctx.Fail("Create case %d: byte +%#x original %02x ours %02x", i, unsigned(k), static_cast<uint8_t *>(a)[k],
                         reinterpret_cast<uint8_t *>(b)[k]);
        }
        ::operator delete(a);
        ::operator delete(b);
    }
}

// QueryInterface: a null out refused; 1 and the class's id answered with this and an AddRef (slot 1); any other id
// refused with the out untouched. Ids near the accepted ones and random ones.
DIFF_TEST(sg_frame_cache_query_interface, 0xaa21a0)
{
    using Fn = bool(__thiscall *)(void *, uint32_t, void **);
    auto orig = ctx.Original<Fn>(0xaa21a0);
    probe::Table table;
    table.Set<1, 0>();
    std::mt19937 gen(0xaa21a0);
    for (int i = 0; i < 400; ++i) {
        const uint32_t ids[] = {1, cFrameCache::kIid, 0, 2, cFrameCache::kIid + 1, cFrameCache::kIid - 1, gen()};
        const uint32_t iid = ids[i % 7];
        const bool nullOut = i % 9 == 0;
        void *outs[2] = {};
        std::vector<uint32_t> logs[2];
        bool results[2];
        probe::Object object = {table.slots, {}};
        for (int side = 0; side < 2; ++side) {
            outs[side] = reinterpret_cast<void *>(uintptr_t(0x5eed0000u + i));
            void **out = nullOut ? nullptr : &outs[side];
            probe::Reset(i);
            results[side] = side == 0 ? orig(&object, iid, out)
                                      : nGZSceneGraph::cFrameCacheAdapters::QueryInterface(reinterpret_cast<cFrameCache *>(&object),
                                                                                    nullptr, iid, out);
            logs[side] = probe::Log();
        }
        ++ctx.cases;
        if (results[0] != results[1] || outs[0] != outs[1] || logs[0] != logs[1])
            ctx.Fail("QueryInterface iid 0x%08x (null out %d): original %d out %p (%zu log words), ours %d out %p (%zu)", iid,
                     nullOut, results[0], outs[0], logs[0].size(), results[1], outs[1], logs[1].size());
    }
}
