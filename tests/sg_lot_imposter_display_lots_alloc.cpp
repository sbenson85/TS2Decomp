// Differential test for row LT2c4 of nTSSG::cLotImposterDisplay (lane 261112k, src/sg/cLotImposterDisplayLots.cpp): the
// maps' node allocator AllocateLotNodes 0x2b3560 (GZServiceAllocator<node>::allocate: count * 0x54 bytes from the cached
// allocator service's slot 3), the original at its RVA against ours on the AppDebugger fakes (tests/app_debugger_fakes.h,
// as AppDebugger_AllocateListNodes): the service cached (the guard set) or not yet (the first use asks the fake framework,
// GetAllocatorService). Counts around the wrap of the multiply (0x30c30c31 * 0x54 wraps to 0x14), zero and the top bit;
// the hint and ecx any word. Compared: the calls in order with their arguments (the byte count), the block returned (the
// one the service's slot 3 answered), the cache and guard after a first use.
#include "app_debugger_fakes.h"
#include "difftest.h"

#include "sg/cLotImposterDisplay.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace lotimplots_alloc_test {

constexpr uint32_t kFrameworkGlobal = 0x10c9378;
void *gAllocator = nullptr;
alignas(16) uint8_t gBlocks[64];
uint32_t gNext = 0;

void DefineFramework()
{
    adt::Def(adt::kFramework, 5, 3, "iio", [](void *, const uint32_t *args) {
        void *answer = args[0] == 0x3ae4bea3 && args[1] == 0x3ae4beab ? gAllocator : nullptr;
        *reinterpret_cast<void **>(args[2]) = answer;
        return static_cast<uint32_t>(answer != nullptr);
    });
}

} // namespace lotimplots_alloc_test

using namespace lotimplots_alloc_test;

DIFF_TEST(LotImposterDisplay_AllocateLotNodes, 0x2b3560)
{
    using Fn = void *(__thiscall *)(void *, uint32_t, const void *);
    const auto original = ctx.Original<Fn>(0x2b3560);
    adt::GlobalOverride<void *> framework(ctx, kFrameworkGlobal);
    adt::AllocatorFake alloc(ctx);
    // Slot 3 answers a different place in a test block per call (no real allocation: the wrapped counts are huge).
    adt::Def(adt::kAllocator, 3, 1, "i", [](void *, const uint32_t *) {
        return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&gBlocks[4 * (gNext++ % 16)]));
    });
    DefineFramework();
    adt::Fake fw(adt::kFramework);
    gAllocator = alloc.get();
    static const uint32_t kCounts[] = {0, 1, 2, 3, 7, 100, 0x30c30c30u, 0x30c30c31u, 0x30c30c32u, 0x7fffffffu,
                                       0x80000000u, 0xffffffffu, 0x0186a0u};
    static const uint32_t kWords[] = {0, 1, 0xdeadbeefu, 0x80000000u};
    for (int firstUse = 0; firstUse < 2; ++firstUse) {
        for (uint32_t count : kCounts) {
            for (uint32_t word : kWords) {
                std::vector<std::string> logs[2];
                void *got[2];
                uint32_t answered[2];
                for (int side = 0; side < 2; ++side) {
                    framework.Set(fw.get());
                    if (firstUse) alloc.Disarm();
                    else alloc.Arm();
                    adt::ResetSide();
                    gNext = side * 5 + count % 3; // a different block per side and count
                    answered[side] = gNext;
                    void *const ecx = reinterpret_cast<void *>(uintptr_t(word ^ 0x5a5a5a5au));
                    const void *const hint = reinterpret_cast<const void *>(uintptr_t(word));
                    ctx.Mark(side ? "ours" : "original");
                    got[side] = side == 0 ? original(ecx, count, hint) : nTSSG::AllocateLotNodes(ecx, nullptr, count, hint);
                    logs[side] = adt::gLog;
                    if (got[side] != &gBlocks[4 * (answered[side] % 16)])
                        ctx.Fail("count %#x side %d: not the block the service answered", count, side);
                    if (firstUse && (*ctx.image.At<void *>(adt::AllocatorFake::kCacheRva) != alloc.get() ||
                                     *ctx.image.At<int>(adt::AllocatorFake::kGuardRva) == 0 ||
                                     *ctx.image.At<int>(adt::AllocatorFake::kGuardRva) == -1))
                        ctx.Fail("count %#x side %d: cache or guard not set after the first use", count, side);
                }
                ++ctx.cases;
                if (logs[0] != logs[1])
                    ctx.Fail("count %#x word %#x first use %d: calls differ: %s", count, word, firstUse,
                             adt::FirstDifference(logs[0], logs[1]).c_str());
                char expect[64];
                std::snprintf(expect, sizeof(expect), "alloc.3(0x%x)", count * 0x54u);
                if (logs[0].empty() || logs[0].back() != expect)
                    ctx.Fail("count %#x: expected %s, original logged %s", count, expect, adt::Joined(logs[0]).c_str());
            }
        }
    }
}
