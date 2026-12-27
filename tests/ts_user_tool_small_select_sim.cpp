// Differential tests for the tool that selects a Sim (src/ts/cTSUserToolSelectSim.h, vtable 0xde92bc).
//
// Tools are built, called through their own tables and destroyed by their own side's code in the world of
// tests/user_tool_object_fx.h. What is under the mouse is replaced in the tool's table.
//
// 0x68b531 narrowed: there is a UI bridge; 0x68b5d9 calls through it unchecked.
#include "ts_user_tool_small_fx.h"

#include "sg/cIPerson.h"
#include "ts/cTSUserToolSelectSim.h"

#include <cstdint>
#include <cstring>

using namespace smallfx;

namespace {

using SelectSim = cTSUserToolSelectSim;

constexpr uint32_t kTrials = 3000;
constexpr int kToolSlots = 38;

const void *OwnVTable()
{
    const SelectSim probe;
    const void *table;
    std::memcpy(&table, &probe, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {{"cTSUserToolSelectSim", SelectSim::kVTable, &OwnVTable}};
REGISTER_VT_PAIRS(kPairs);

FakeModel *gUnderMouse;

struct SimServices {
    SmallServices lot;

    void Reset(Rng &rng)
    {
        lot.Reset(rng, 0);
        // Models of people have the person's interface, which counts through the same virtual base.
        static Table aggregate = [] {
            Table table = T().aggregate;
            return table.On(0, [](FakeModel::Aggregate *self, void *, uint32_t iid, void **out) -> uint32_t {
                Log("model%d interface %#x", self->model->id, iid);
                const bool person = iid == nTSSG::cIPerson::kIid && self->model->nodes;
                if (person) {
                    self->model->count.Add();
                    *out = self->model;
                }
                return fuzz::DirtyBool(person);
            });
        }();
        static Table bridge = [] {
            Table table = ServiceT().bridge;
            return table.On(8, [](Plain *, void *, uint32_t guid) -> uint32_t {
                Log("selects person %u", guid);
                return fuzz::DirtyBool(guid % 2 != 0);
            });
        }();
        S().bridge.vt = bridge.Slots();
        S().noBridge = false;
        for (FakeModel &model : W().model) model.aggregate.vt = aggregate.Slots();
        for (FakeObject &object : W().object) object.person = rng.Chance(75);
        gUnderMouse = rng.Chance(85) ? &W().model[rng.Below(kObjects)] : nullptr;
        if (gUnderMouse && rng.Chance(15)) gUnderMouse->owner = nullptr;
    }
};

struct MadeSelect : madefx::Made<SelectSim> {
    explicit MadeSelect(difftest::Context &ctx) : madefx::Made<SelectSim>(ctx, 0x68b4b7, 0x68b4cf)
    {
        Replace(29, kToolSlots, [](void *, void *, int32_t x, int32_t y, uint32_t structures, float *point,
                                   float *distance) -> void * {
            Log("pick %d %d %u %s", x, y, structures & 0xff, Name(distance).c_str());
            if (!point) Die("pick object", "point");
            return gUnderMouse;
        });
    }
};

} // namespace

DIFF_TEST(SelectSimTool_Constructor, 0x68b4b7)
{
    SimServices services;
    CompareSides(ctx, 1, 4, [&](Rng &rng) {
        services.Reset(rng);
        MadeSelect tool(ctx);
        Log("count %u mouse %d %d", tool->mRefCount, tool->mLastMouseX, tool->mLastMouseY);
    });
}
DIFF_TEST(SelectSimTool_Create, 0x68b4f9)
{
    CompareCreated<SelectSim>(ctx, 0x68b4f9, &SelectSim::Create,
                              [](Rng &, SelectSim *tool) { Log("mouse %d", tool->mLastMouseX); });
}
DIFF_TEST(SelectSimTool_Destructor, 0x68b4cf)
{
    CompareCreated<SelectSim>(ctx, 0x68b4f9, &SelectSim::Create, [](Rng &rng, SelectSim *tool) {
        if (!rng.Chance(50)) return;
        W().window.count.Add();
        tool->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&W().window);
    });
}
DIFF_TEST(SelectSimTool_DeletingDestructor, 0x68b4da)
{
    CompareCreated<SelectSim>(ctx, 0x68b4f9, &SelectSim::Create, [](Rng &, SelectSim *) {});
}
DIFF_TEST(SelectSimTool_ClassId, 0x68b52b)
{
    CompareCreated<SelectSim>(ctx, 0x68b4f9, &SelectSim::Create, [](Rng &, SelectSim *) {});
}
DIFF_TEST(SelectSimTool_Click, 0x68b531)
{
    uint64_t clicked = 0, nothing = 0;
    SimServices services;
    CompareSeeded(ctx, 100, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        MadeSelect tool(ctx);
        const int32_t place[2] = {int32_t(rng.Below(400)), int32_t(rng.Below(300))};
        const int32_t *const pos = place;
        const uint32_t event = rng.Chance(80) ? 4u : rng.Below(9);
        const auto answer = uint8_t(tool.Slot<uint32_t>(17, rng.Next(), event, pos)); // the callers read a byte
        ++(answer ? clicked : nothing);
        Log("answers %d", answer);
    });
    fuzz::RequireOccurred(ctx, "a Sim was clicked", clicked, 500);
    fuzz::RequireOccurred(ctx, "something else was", nothing, 500);
}
