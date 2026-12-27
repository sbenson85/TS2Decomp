// Differential tests for the tool that opens an object in Edith (src/ts/cTSUserToolInvokeEdith.h, vtable 0xde8ebc).
//
// Tools are built, called through their own table and destroyed by their own side's code, in the world of
// tests/user_tool_object_fx.h. The base's PickObject (slot 29) is a fake. Compared: answers, what is asked of the fake and
// the message sent.
#include "user_tool_undoable_fx.h"

#include "ts/cTSUserToolInvokeEdith.h"

#include <cstdint>

using namespace madefx;

namespace {

using Edith = cTSUserToolInvokeEdith;

constexpr int kSlots = 38;
enum Slot { kClassId = 15, kDeletingDestructor = 16, kOnMouseEventInternal = 17, kPickObject = 29 };

const vtpair::Entry kPairs[] = {{"cTSUserToolInvokeEdith", Edith::kVTable, &undofx::OwnVTable<Edith, 0>}};
REGISTER_VT_PAIRS(kPairs);

FakeModel *gPicked;

void LogTool(const Edith &tool)
{
    Log("table %d, window %s, %u references, %#x, captured %d, mouse at %d %d", HasTable(&tool, 0, Edith::kVTable),
        Name(tool.mSceneGraphWin).c_str(), tool.mRefCount, tool.mUnidentified0C, tool.mMouseCaptured, tool.mLastMouseX,
        tool.mLastMouseY);
}

struct MadeEdith : Made<Edith> {
    explicit MadeEdith(difftest::Context &ctx) : Made(ctx, 0x685f0e, 0x685f26) {}
};

void CompareClick(difftest::Context &ctx)
{
    uint64_t found = 0, missed = 0;
    CompareSeeded(ctx, 100, 1000, [&](Rng &rng) {
        MadeEdith tool(ctx);
        tool.Replace(kPickObject, kSlots,
                     [](void *, void *, int32_t x, int32_t y, uint32_t nearStructures, float *point, float *distance) -> void * {
                         Log("pick at %d %d, near structures %d, wants %d %d", x, y, nearStructures & 0xff, point != nullptr,
                             distance != nullptr);
                         return gPicked;
                     });
        gPicked = rng.Chance(70) ? &W().model[rng.Below(kObjects)] : nullptr;
        if (gPicked) gPicked->owner->id = int(rng.Next()); // the message has the id as a signed word
        const uint32_t type = rng.Chance(70) ? 4 : rng.Below(8);
        const int32_t at[2] = {int32_t(rng.Below(1024)) - 20, int32_t(rng.Below(768)) - 20};
        ++(type == 4 && gPicked ? found : missed);
        Log("event %u answers %d", type, tool.Slot<bool>(kOnMouseEventInternal, rng.Next(), type, &at[0]));
        LogTool(*tool.Get());
    });
    fuzz::RequireOccurred(ctx, "an object clicked", found, 300);
    fuzz::RequireOccurred(ctx, "nothing to open", missed, 200);
}

} // namespace

DIFF_TEST(InvokeEdith_Constructor, 0x685f0e)
{
    CompareSeeded(ctx, 1, 20, [&](Rng &) {
        const difftest::AllocationCounter allocations;
        {
            MadeEdith tool(ctx);
            LogTool(*tool.Get());
            Log("class %#x", tool.Slot<uint32_t>(kClassId)); // slot 15, 0x685f82
        }
        undofx::LogLeft(allocations);
    });
}
// It lets the window go.
DIFF_TEST(InvokeEdith_Destructor, 0x685f26)
{
    CompareSeeded(ctx, 1, 50, [&](Rng &rng) {
        MadeEdith tool(ctx);
        if (!rng.Chance(50)) return;
        W().window.count.Add();
        tool->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&W().window);
    });
}
// The factory, and the deleting destructor (0x685f31) with each flag.
DIFF_TEST(InvokeEdith_Create, 0x685f50)
{
    undofx::CompareCreateAndDelete<Edith>(ctx, 0x685f50, kDeletingDestructor, cTSUserToolBase::kVTable,
                                          [](Edith *tool, Rng &) { LogTool(*tool); });
}
DIFF_TEST(InvokeEdith_OnMouseEventInternal, 0x685f88) { CompareClick(ctx); }
DIFF_TEST(InvokeEdith_FindObjectAt, 0x68604f) { CompareClick(ctx); }
