#pragma once
// Running a function that changes a cTSCASBodyPartSystem's containers on both sides: shared by the tests of its state
// (cas_body_part_system_state.cpp) and of its resets (cas_body_part_system_reset.cpp).
#include "cas_body_part_system_tables.h"

namespace bpt {

template <typename T> void PutAt(Scenario &sc, int ifaceOffset, T value)
{
    std::memcpy(sc.bytes + kIfaceOffset + ifaceOffset, &value, sizeof(value));
}

inline nTSCASCore::cTSCASBodyPartSystem *SystemOf(World &w) { return reinterpret_cast<nTSCASCore::cTSCASBodyPartSystem *>(w.full); }

inline void __fastcall F_ce9690(void *self, void *) { gEvents.push_back({0xce9690, Rel(self)}); }
template <int kSlot> void __fastcall SlotVoid(void *self, void *) { gEvents.push_back({static_cast<uint32_t>(kSlot), Rel(self)}); }

// What a function gets besides the containers: a random object at one of the four ages.
struct Case {
    Scenario sc;
    uint32_t seed;
    explicit Case(std::mt19937 &rng) : sc(RandomScenario(rng)), seed(static_cast<uint32_t>(rng()))
    {
        PutAt<uint32_t>(sc, 0x118, rng() % 4);
    }
};

// `run(world, original)` on `trials` systems with containers; its result (al) and the containers afterwards are compared, and
// that it changed them in some of the trials.
template <typename Prepare, typename Run>
void CheckState(difftest::Context &ctx, const char *name, const VTable &vt, int trials, Prepare prepare, Run run)
{
    std::mt19937 rng(static_cast<uint32_t>(trials) * 31 + static_cast<uint32_t>(std::strlen(name)));
    Env env(ctx);
    ImageHeap heap(ctx);
    int changed = 0;
    for (int i = 0; i < trials; ++i) {
        Case c(rng);
        prepare(c.sc, rng, i);
        Compare(ctx, name, c.sc, vt, [&](World &w, bool original) -> uint64_t {
            Tables tables(w, c.sc, c.seed);
            const uint64_t before = tables.State();
            const uint8_t result = run(w, original);
            const uint64_t after = tables.State();
            changed += before != after;
            return after * 257 + result;
        });
    }
    if (changed == 0) ctx.Fail("%s: no trial changed a container", name);
}

inline const auto kNothing = [](Scenario &, std::mt19937 &, int) {};

} // namespace bpt
