// Differential tests for the slots of nTSCASCore::cTSCASBodyPartSystem that empty its containers: ClearData (slot 3 0xcf4f50),
// ResetState (0xcf7110), ClearRegionMasks (0xcf71f0) and ClearStacks (0xcf6e80). As in cas_body_part_system_state.cpp, each runs
// on real containers of its own per side, helpers included; only the other slots they call are recording fakes.
#include "cas_body_part_system_state.h"
#include "code_patch.h"

namespace {

using namespace bpt;
using System = nTSCASCore::cTSCASBodyPartSystem;

// ClearStacks, with how many shapes the call finds.
void __fastcall SlotClearStacks(void *self, void *)
{
    gEvents.push_back({16, Rel(self), static_cast<uint32_t>(static_cast<const Iface *>(self)->mShapes->size())});
}

} // namespace

// ---- The slots that empty containers ----------------------------------------------------------------------------------

DIFF_TEST(cTSCASBodyPartSystem_ClearRegionMasks, 0xcf71f0)
{
    auto orig = ctx.Original<void(__thiscall *)(void *)>(0xcf71f0);
    CheckState(ctx, "ClearRegionMasks", CopyVTable(ctx), 500, kNothing, [&](World &w, bool original) -> uint8_t {
        if (original) orig(w.S());
        else w.S()->ClearRegionMasks();
        return 0;
    });
}

DIFF_TEST(cTSCASBodyPartSystem_ClearStacks, 0xcf6e80)
{
    auto orig = ctx.Original<void(__thiscall *)(void *)>(0xcf6e80);
    CheckState(ctx, "ClearStacks", CopyVTable(ctx), 1000, kNothing, [&](World &w, bool original) -> uint8_t {
        if (original) orig(w.S());
        else w.S()->ClearStacks();
        return 0;
    });
}

DIFF_TEST(cTSCASBodyPartSystem_ResetState, 0xcf7110)
{
    auto orig = ctx.Original<void(__thiscall *)(void *)>(0xcf7110);
    VTable vt = CopyVTable(ctx);
    vt.slots[16] = reinterpret_cast<const void *>(&SlotClearStacks);
    shape::StandIn keys(0xce9690, &System::ResetKeys, &F_ce9690);
    CheckState(ctx, "ResetState", vt, 1000, kNothing, [&](World &w, bool original) -> uint8_t {
        if (original) orig(w.S());
        else w.S()->ResetState();
        return 0;
    });
}

// Slot 3: every flag combination first, then with bits beyond them. The containers it replaces are new objects: each side's
// are put where the fixture finds them, and the stacks are the system's own afterwards.
DIFF_TEST(cTSCASBodyPartSystem_ClearData, 0xcf4f50)
{
    auto orig = ctx.Original<void(__thiscall *)(void *, uint32_t)>(0xcf4f50);
    VTable vt = CopyVTable(ctx);
    vt.slots[16] = reinterpret_cast<const void *>(&SlotClearStacks);
    uint32_t flags = 0;
    CheckState(ctx, "ClearData", vt, 1500,
               [&](Scenario &, std::mt19937 &rng, int i) { flags = i < 64 ? static_cast<uint32_t>(i) : static_cast<uint32_t>(rng()); },
               [&](World &w, bool original) -> uint8_t {
                   if (original) orig(w.S(), flags);
                   else w.S()->ClearData(flags);
                   w.stack = w.S()->mStack;
                   w.redo = w.S()->mRedoStack;
                   return 0;
               });
}
