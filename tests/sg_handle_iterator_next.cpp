// Differential test for the handle iterators' shared Next (0xacc480; src/sg/cMaterialIterators.h, lane 261127h): the
// material, texture and string handle iterators (one family, one body) move their index on past the empty entries of
// their vector. Hooked to cMaterialHandleIterator::Next. Random vectors of 0-9 entries with random holes (all empty, all
// set, the last set or not), every start index from 0 to past the end and 0xffffffff (the increment wraps to 0); the
// object's 16 bytes after the call compared.
#include "difftest.h"
#include "sg/cMaterialIterators.h"

#include <cstdio>
#include <cstring>
#include <random>
#include <vector>

namespace {
// As the hook table's adapter: our body called directly on the raw object (the vtable word is not read).
void __fastcall OursNext(void *self, void *)
{
    static_cast<nGZSceneGraph::cMaterialHandleIterator *>(self)->nGZSceneGraph::cMaterialHandleIterator::Next();
}
} // namespace

DIFF_TEST(sg_handle_iterator_next, 0xacc480)
{
    using Fn = void(__thiscall *)(void *);
    auto orig = ctx.Original<Fn>(0xacc480);
    auto ours = reinterpret_cast<void(__fastcall *)(void *, void *)>(&OursNext);
    std::mt19937 gen(0xacc480);
    for (int round = 0; round < 300; ++round) {
        const size_t size = round % 10;
        std::vector<void *> entries(size);
        const int pattern = round / 10 % 4; // 0 random, 1 all empty, 2 all set, 3 random with the last set
        for (size_t k = 0; k < size; ++k) {
            const uint32_t word = gen();
            const bool set = pattern == 2 || (pattern != 1 && (gen() & 1));
            entries[k] = set ? reinterpret_cast<void *>(static_cast<uintptr_t>(word | 1)) : nullptr;
        }
        if (pattern == 3 && size) entries[size - 1] = reinterpret_cast<void *>(uintptr_t{0x100});
        std::vector<uint32_t> starts;
        for (uint32_t s = 0; s <= size + 1; ++s) starts.push_back(s);
        starts.push_back(0xffffffffu);
        for (uint32_t start : starts) {
            uint32_t a[4] = {0x11111111u, 0x22222222u, start, reinterpret_cast<uint32_t>(&entries)};
            uint32_t b[4];
            std::memcpy(b, a, sizeof(a));
            orig(a);
            ours(b, nullptr);
            ++ctx.cases;
            if (std::memcmp(a, b, sizeof(a)) != 0)
                ctx.Fail("round %d size %u start %#x: original index %#x ours %#x (other words %08x %08x %08x / %08x %08x %08x)",
                         round, unsigned(size), start, a[2], b[2], a[0], a[1], a[3], b[0], b[1], b[3]);
        }
    }
}
