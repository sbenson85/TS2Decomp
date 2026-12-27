// Differential tests for the eyedropper (src/ts/cTSUserToolEyedropper.h, vtable 0xdeb2a4).
//
// Tools are built, called through their own tables and destroyed by their own side's code, a few steps in a row, with
// something else under the mouse at each step (tests/user_tool_eyedropper_fx.h). Compared: the highlights, the names shown,
// the messages posted and the target.
//
// Narrowings (docs/verification.md):
// 0x6ae55e narrowed: the kind for an object comes with a scene object; 0x6ae990 asks it for its owner unchecked.
//   PickElement (0x5bb5a6) answers so only after it found one.
#include "user_tool_eyedropper_fx.h"

#include <cstdint>
#include <cstring>

using namespace eyefx;

namespace {

using Adapters = cTSUserToolEyedropperAdapters;

constexpr uint32_t kTrials = 2500;
constexpr int kToolSlots = 61;

const void *OwnVTable()
{
    static const Eyedropper probe;
    const void *table;
    std::memcpy(&table, &probe, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {{"cTSUserToolEyedropper", Eyedropper::kVTable, &OwnVTable}};
REGISTER_VT_PAIRS(kPairs);

// For RequireOccurred, over a whole test.
struct Seen {
    uint64_t taken[8], refusedObjects, apartments, posts;
};
Seen gSeen;

struct MadeTool : MadeLotTool<Eyedropper> {
    explicit MadeTool(difftest::Context &ctx) : MadeLotTool(ctx, 0x6ae04a, 0x6ae0eb)
    {
        Replace(20, kToolSlots, [](void *, void *, const cIGZString *text, int32_t style) -> void {
            Log("tooltip %s, %#x", text->ToChar(), style);
        });
    }
    // Changes what a derived tool may: slots 57 to 60, and the class id. And the lot may be an apartment building's.
    void Derive(Rng &rng)
    {
        if (rng.Chance(30)) Replace(57, kToolSlots, [](void *, void *) -> uint32_t { return fuzz::DirtyBool(true); });
        if (rng.Chance(30)) {
            Replace(58, kToolSlots, [](void *, void *, const int32_t *point, float distance, uint32_t *kind) -> uint32_t {
                Log("other at %d %d, %08x", point[0], point[1], Bits(distance));
                if (gEye.isOther) *kind = gEye.other;
                return fuzz::DirtyBool(gEye.isOther);
            });
        }
        if (rng.Chance(20)) Replace(59, kToolSlots, [](void *, void *) -> uint32_t { return 0x99; });
        if (rng.Chance(30)) Replace(60, kToolSlots, [](void *, void *) -> uint32_t { return fuzz::DirtyBool(true); });
        if (rng.Chance(30)) {
            Replace(15, kToolSlots, [](void *, void *) -> uint32_t { return Eyedropper::kSledgehammerClassId; });
        }
        Eyedropper *const tool = Get();
        tool->mAptBaseLotToolsDisabled = rng.Chance(15);
        tool->mAptSubLotToolsDisabled = rng.Chance(15);
        tool->mAptToolsDisabled = tool->mAptBaseLotToolsDisabled || tool->mAptSubLotToolsDisabled;
        gSeen.apartments += tool->mAptToolsDisabled;
    }
    void LogState()
    {
        Eyedropper *const tool = Get();
        Log("tool: %d has %d names %d kind %u, %s, %s, wall %u awning %u", tool->mUnidentified50, tool->mHasTarget,
            tool->mNamesTarget, tool->mKind, tool->mPattern ? tool->mPattern : "(null)",
            tool->mWallPattern ? tool->mWallPattern : "(null)", tool->mWallId, tool->mAwningId);
        Log("tile %d %d %d/%d, segment %s, awning at %s", tool->mTile.x, tool->mTile.y, tool->mTile.level,
            tool->mTile.segments, Words(&tool->mSegment, 6).c_str(), Words(&tool->mAwningTile, 3).c_str());
        Log("object %s, material %d, scene %s, %d", Name(tool->mObject.Get()).c_str(), tool->mHighlightMaterial.mIndex,
            Name(tool->mSceneGraphWin).c_str(), tool->mUnidentified4C);
    }
};

enum Step { kCommand = 11, kClassId = 15, kActivate = 38, kDown = 43, kUp = 44, kMove = 45, kDeactivate = 49, kSlot50 = 50,
            kUpdate = 55, kShowName = 56, kCursor = 59 };

// One of the tool's slots, as the game calls it.
void Run(MadeTool &tool, Rng &rng, Step step)
{
    Log("step %d", step);
    EyeServices::Point(rng);
    const int32_t at[2] = {int32_t(rng.Below(640)), int32_t(rng.Below(480))};
    const uint32_t word = rng.Next();
    tool->mButtonDown = rng.Chance(40);
    if (rng.Chance(10)) tool->mNamesTarget = !tool->mNamesTarget;
    const size_t posted = W().posted.size();
    cITSWinSceneGraph *const window = tool->mSceneGraphWin;
    const bool activates = step == kActivate || step == kDeactivate || step == kSlot50;
    if (activates && rng.Chance(20)) tool->mSceneGraphWin = nullptr;
    switch (step) {
    case kCommand: tool.Slot<void>(kCommand, (word << 16) | rng.Below(6)); break;
    case kClassId:
    case kCursor: Log("answers %#x", tool.Slot<uint32_t>(step)); break;
    case kDown:
    case kMove:
    case kUp: tool.Slot<void>(step, static_cast<const int32_t *>(at)); break;
    case kUpdate: tool.Slot<void>(kUpdate, at[0], at[1]); break;
    case kActivate:
    case kDeactivate:
    case kSlot50:
    case kShowName: tool.Slot<void>(step); break;
    }
    tool->mSceneGraphWin = window;
    if (step == kUp) gSeen.posts += W().posted.size() - posted;
    if (tool->mHasTarget) ++gSeen.taken[tool->mKind & 7];
    else gSeen.refusedObjects += tool->mKind == Eyedropper::kObject;
    tool.LogState();
}
Step AnyStep(Rng &rng)
{
    static constexpr Step kSteps[] = {kCommand, kActivate,   kDown,   kUp,     kMove,    kMove,
                                      kMove,    kDeactivate, kSlot50, kUpdate, kShowName, kCursor};
    return rng.Pick(kSteps);
}
void RequireSeen(difftest::Context &ctx)
{
    static constexpr const char *kTaken[] = {"nothing was the target",
                                             "a floor was the target",
                                             "a ceiling was the target",
                                             "a wall pattern was the target",
                                             "an object was the target",
                                             "a wall part was the target",
                                             "an awning was the target"};
    for (int kind = 1; kind < 7; ++kind) fuzz::RequireOccurred(ctx, kTaken[kind], gSeen.taken[kind], 100);
    fuzz::RequireOccurred(ctx, "an object was refused", gSeen.refusedObjects, 100);
    fuzz::RequireOccurred(ctx, "the lot was an apartment building's", gSeen.apartments, 100);
}
// The step after a few others, and a few more after it.
void CompareStep(difftest::Context &ctx, Step step, size_t outcomes)
{
    EyeServices services;
    gSeen = {};
    CompareSeeded(ctx, outcomes, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        {
            MadeTool tool(ctx);
            tool.Derive(rng);
            for (uint32_t n = 1 + rng.Below(5); n; --n) Run(tool, rng, AnyStep(rng));
            Run(tool, rng, step);
            for (uint32_t n = rng.Below(3); n; --n) Run(tool, rng, AnyStep(rng));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
    RequireSeen(ctx);
}
// A member that is not in the table, or a hook's entry point, on a tool with some target: `body(rng, call, tool)`.
template <class Ours, class Body>
void CompareMember(difftest::Context &ctx, uint32_t rva, Ours ours, size_t outcomes, Body body)
{
    EyeServices services;
    gSeen = {};
    const auto original = Original(ctx, rva, ours);
    CompareSeeded(ctx, outcomes, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        MadeTool tool(ctx);
        tool.Derive(rng);
        for (uint32_t n = 1 + rng.Below(3); n; --n) Run(tool, rng, kUpdate);
        EyeServices::Point(rng);
        Log("now");
        if (gSide) body(rng, [&](auto... args) { return std::invoke(ours, args...); }, tool);
        else body(rng, [&](auto... args) { return original(args...); }, tool);
        tool.LogState();
    });
    RequireSeen(ctx);
}
// An entry point must not go back through the table: the hook is on the function the table leads to.
template <class Ours, class... A>
void CompareEntryPoint(difftest::Context &ctx, uint32_t rva, Ours ours, int slot, A... args)
{
    CompareMember(ctx, rva, ours, 100, [&](Rng &, auto call, MadeTool &tool) {
        tool.Replace(slot, kToolSlots, [](void *, void *) -> void { Die("tool", "of the entry point"); });
        call(tool.Get(), static_cast<void *>(nullptr), args...);
    });
}

ifaces::cTSObject *AnyObject(Rng &rng) { return &W().object[rng.Below(kObjects)]; }

} // namespace

DIFF_TEST(Eyedropper_Constructor, 0x6ae04a)
{
    EyeServices services;
    const auto construct = Original(ctx, 0x6ae04a, &Adapters::Construct);
    const auto destruct = Original(ctx, 0x6ae0eb, &Adapters::Destruct);
    CompareSides(ctx, 1, 4, [&](Rng &rng) {
        services.Reset(rng);
        alignas(8) static uint8_t block[sizeof(Eyedropper) + 4];
        std::memset(block, 0xcd, sizeof(block));
        auto *const tool = reinterpret_cast<Eyedropper *>(block);
        const void *const made = (gSide ? &Adapters::Construct : construct)(tool, nullptr);
        Log("returns the block %d, table %d, past the end %s", made == block, HasTable(block, 0, Eyedropper::kVTable),
            Words(tool + 1, 1).c_str());
        Log("%d %d %d kind %u patterns %s tile %d %d %d/%d", tool->mUnidentified50, tool->mHasTarget, tool->mNamesTarget,
            tool->mKind, Words(&tool->mPattern, 2).c_str(), tool->mTile.x, tool->mTile.y, tool->mTile.level,
            tool->mTile.segments);
        Log("awning to material %s", Words(&tool->mAwningTile, 7).c_str());
        Log("base %u %d %d %u, mask %u", tool->mRefCount, tool->mLastMouseX, tool->mLastMouseY, tool->mAptDoorObjectId,
            tool->mButtonMask);
        (gSide ? &Adapters::Destruct : destruct)(tool, nullptr);
    });
}
DIFF_TEST(Eyedropper_Create, 0x6aebe4)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x6aebe4);
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const difftest::AllocationCounter allocations;
        void *const made = gSide ? Eyedropper::Create() : create();
        auto *const tool = static_cast<Eyedropper *>(made);
        Log("table %d count %u kind %u", HasTable(made, 0, Eyedropper::kVTable), tool->mRefCount, tool->mKind);
        Log("holds %llu", static_cast<unsigned long long>(allocations.Blocks()));
        void **const table = *static_cast<void ***>(made);
        reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[16])(made, 1);
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
// With an object held, and a floor highlighted.
DIFF_TEST(Eyedropper_Destructor, 0x6ae0eb)
{
    EyeServices services;
    const auto construct = Original(ctx, 0x6ae04a, &Adapters::Construct);
    const auto destruct = Original(ctx, 0x6ae0eb, &Adapters::Destruct);
    uint64_t held = 0, highlighted = 0;
    CompareSeeded(ctx, 20, 500, [&](Rng &rng) {
        services.Reset(rng);
        alignas(8) static uint8_t block[sizeof(Eyedropper)];
        auto *const tool = reinterpret_cast<Eyedropper *>(block);
        (gSide ? &Adapters::Construct : construct)(tool, nullptr);
        tool->mNamesTarget = false;
        W().window.count.Add();
        tool->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&W().window);
        W().worldDb.count.Add();
        tool->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb);
        void **const table = *static_cast<void ***>(static_cast<void *>(block));
        for (int n = 0; n < 2; ++n) {
            EyeServices::Point(rng);
            reinterpret_cast<void(__thiscall *)(void *, int32_t, int32_t)>(table[kUpdate])(block, 5, 6);
        }
        held += tool->mObject.Get() != nullptr;
        highlighted += tool->mHighlightMaterial.mIndex != -1;
        Log("now");
        (gSide ? &Adapters::Destruct : destruct)(tool, nullptr);
        Log("base table %d", HasTable(block, 0, cTSUserToolBase::kVTable));
    });
    fuzz::RequireOccurred(ctx, "an object was held", held, 50);
    fuzz::RequireOccurred(ctx, "a floor was highlighted", highlighted, 20);
}
DIFF_TEST(Eyedropper_DeletingDestructor, 0x6ae112)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x6aebe4);
    EyeServices services;
    CompareSides(ctx, 4, 100, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        void *const block = gSide ? Eyedropper::Create() : create();
        if (rng.Chance(50)) static_cast<Eyedropper *>(block)->mHighlightMaterial.mIndex = 12;
        // Slot 16; bit 0 alone says whether the block goes.
        const uint32_t flags = rng.Below(4);
        void **const table = *static_cast<void ***>(block);
        void *const result = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[16])(block, flags);
        Log("flags %u returns the block %d", flags, result == block);
        if (!(flags & 1)) {
            Log("base table %d", HasTable(block, 0, cTSUserToolBase::kVTable));
            ::operator delete(block, sizeof(Eyedropper));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}

// ==== the slots ====

DIFF_TEST(Eyedropper_Command, 0x6af303) { CompareStep(ctx, kCommand, 1500); }
// And slot 59, the cursor, of 4 bytes.
DIFF_TEST(Eyedropper_ClassId, 0x6aec19) { CompareStep(ctx, kClassId, 1500); }
DIFF_TEST(Eyedropper_OnActivateTool, 0x6ae1d4) { CompareStep(ctx, kActivate, 1500); }
DIFF_TEST(Eyedropper_OnEventDown, 0x6aeec3) { CompareStep(ctx, kDown, 1500); }
DIFF_TEST(Eyedropper_OnEventUp, 0x6aeefb)
{
    CompareStep(ctx, kUp, 1500);
    fuzz::RequireOccurred(ctx, "another tool was asked for", gSeen.posts, 1000);
}
DIFF_TEST(Eyedropper_OnEventMove, 0x6af103) { CompareStep(ctx, kMove, 1500); }
DIFF_TEST(Eyedropper_OnDeactivateTool, 0x6ae3ed) { CompareStep(ctx, kDeactivate, 1500); }
DIFF_TEST(Eyedropper_Slot50, 0x6ae134) { CompareStep(ctx, kSlot50, 1500); }
DIFF_TEST(Eyedropper_UpdateTarget, 0x6af32c) { CompareStep(ctx, kUpdate, 1500); }
DIFF_TEST(Eyedropper_ShowTargetName, 0x6ae421) { CompareStep(ctx, kShowName, 1500); }
// The slots call each other through the table: a tool derived from this one may change them.
DIFF_TEST(Eyedropper_Dispatch, 0x6aeec3)
{
    EyeServices services;
    CompareSeeded(ctx, 100, 500, [&](Rng &rng) {
        services.Reset(rng);
        MadeTool tool(ctx);
        tool.Derive(rng);
        Run(tool, rng, kUpdate);
        tool.Replace(22, kToolSlots, [](void *, void *) -> void { Log("drops tooltips"); });
        tool.Replace(23, kToolSlots, [](void *, void *, uint32_t cursor) -> void { Log("cursor %u", cursor); });
        tool.Replace(kShowName, kToolSlots, [](void *, void *) -> void { Log("shows the name"); });
        Run(tool, rng, kUpdate);
        tool.Replace(kUpdate, kToolSlots, [](void *, void *, int32_t x, int32_t y) -> void { Log("updates %d %d", x, y); });
        tool.Replace(kDeactivate, kToolSlots, [](void *, void *) -> void { Log("deactivates"); });
        for (const Step step : {kActivate, kDown, kMove, kUp, kSlot50}) Run(tool, rng, step);
    });
}

// ==== what is not in the table ====

DIFF_TEST(Eyedropper_Unhighlight, 0x6ae1f9)
{
    CompareMember(ctx, 0x6ae1f9, &Eyedropper::Unhighlight, 1000, [](Rng &, auto call, MadeTool &tool) { call(tool.Get()); });
}
DIFF_TEST(Eyedropper_Highlight, 0x6af13e)
{
    CompareMember(ctx, 0x6af13e, &Eyedropper::Highlight, 1000, [](Rng &, auto call, MadeTool &tool) { call(tool.Get()); });
}
DIFF_TEST(Eyedropper_FindTarget, 0x6ae55e)
{
    CompareMember(ctx, 0x6ae55e, &Eyedropper::FindTarget, 1000, [](Rng &rng, auto call, MadeTool &tool) {
        const auto x = int32_t(rng.Below(640)), y = int32_t(rng.Below(480));
        call(tool.Get(), x, y);
    });
}
DIFF_TEST(Eyedropper_IsAlwaysTakenBy, 0x6aec23)
{
    EyeServices services;
    uint64_t taken = 0;
    Compare(ctx, 0x6aec23, &Eyedropper::IsAlwaysTakenBy, 2, 1000, [&](Rng &rng, auto call) {
        services.Reset(rng);
        const uint32_t tool = rng.Chance(60) ? Eyedropper::kSledgehammerClassId : Eyedropper::kClassId;
        const bool answer = call(AnyObject(rng), tool);
        taken += answer;
        Log("answers %d", answer);
    });
    fuzz::RequireOccurred(ctx, "an object was taken", taken, 50);
}
DIFF_TEST(Eyedropper_IsSold, 0x6aec47)
{
    EyeServices services;
    uint64_t sold = 0, unsold = 0;
    Compare(ctx, 0x6aec47, &Eyedropper::IsSold, 2, 3000, [&](Rng &rng, auto call) {
        services.Reset(rng);
        const bool answer = call(AnyObject(rng));
        ++(answer ? sold : unsold);
        Log("answers %d", answer);
    });
    fuzz::RequireOccurred(ctx, "an object was sold", sold, 300);
    fuzz::RequireOccurred(ctx, "an object was not", unsold, 300);
}
DIFF_TEST(Eyedropper_FloorMaterial, 0x6aed28)
{
    EyeServices services;
    uint64_t copies = 0;
    Compare(ctx, 0x6aed28, &Eyedropper::FloorMaterial, 20, 2000, [&](Rng &rng, auto call) {
        services.Reset(rng);
        cRZString name("before");
        nGZSceneGraph::ShapeMaterialHandle copy;
        copy.mIndex = rng.Chance(50) ? -1 : 33;
        const char *const pattern = rng.Pick(kPatterns);
        const bool highlighted = rng.Chance(60);
        const bool answer = call(pattern, highlighted, &name, &copy);
        copies += answer && highlighted;
        Log("answers %d: %s, %d", answer, name.ToChar(), copy.mIndex);
    });
    fuzz::RequireOccurred(ctx, "a copy was made", copies, 100);
}

// ==== the hooks' entry points ====

DIFF_TEST(Eyedropper_CommandEntry, 0x6af303)
{
    CompareEntryPoint(ctx, 0x6af303, &Adapters::UnidentifiedSlot11, kCommand, uint32_t(3));
}
DIFF_TEST(Eyedropper_OnActivateToolEntry, 0x6ae1d4)
{
    CompareEntryPoint(ctx, 0x6ae1d4, &Adapters::OnActivateTool, kActivate);
}
DIFF_TEST(Eyedropper_OnEventDownEntry, 0x6aeec3)
{
    static const int32_t at[2] = {31, 41};
    CompareEntryPoint(ctx, 0x6aeec3, &Adapters::OnEventDown, kDown, static_cast<const int32_t *>(at));
}
DIFF_TEST(Eyedropper_OnEventMoveEntry, 0x6af103)
{
    static const int32_t at[2] = {31, 41};
    CompareEntryPoint(ctx, 0x6af103, &Adapters::OnEventMove, kMove, static_cast<const int32_t *>(at));
}
DIFF_TEST(Eyedropper_OnDeactivateToolEntry, 0x6ae3ed)
{
    CompareEntryPoint(ctx, 0x6ae3ed, &Adapters::OnDeactivateTool, kDeactivate);
}
DIFF_TEST(Eyedropper_UpdateTargetEntry, 0x6af32c)
{
    CompareEntryPoint(ctx, 0x6af32c, &Adapters::UpdateTarget, kUpdate, int32_t(7), int32_t(8));
}
