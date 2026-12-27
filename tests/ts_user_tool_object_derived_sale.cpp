// Differential tests for the tool that puts objects up for sale (src/ts/cTSUserToolObjectForSale.h, vtable 0xdeb784).
//
// Tools are built, called through their own tables and destroyed by their own side's code, a few steps in a row, with some
// scene object under the mouse at each step. The object's trees and the "for sale" flag they flip are scripted. Compared:
// the highlights, tooltips, cursors, messages, trees run, attributes, the family's money and the target.
//
// Narrowings (docs/verification.md):
// 0x54cda0 narrowed: prices below 2^22, up to which the rounding by an added 1.5 * 2^23 at 0x54ce12 holds.
// 0x6b371e narrowed: the object and its trees are there, 0x6b3733 and 0x6b377c call through them unchecked.
// 0x6b38f7 narrowed: the target has an object, 0x6b3939 calls through it unchecked.
// 0x6b3ba9 narrowed: the target has an object, 0x6b3bfe calls through it unchecked.
#include "user_tool_object_derived_fx.h"

#include "ts/TSNeighborhoodHelpers.h"
#include "ts/cTSString.h"
#include "ts/cTSUserToolObjectForSale.h"
#include "ui/BusinessUIHelpers.h"
#include "ui/cTSWinSceneGraph.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>

using namespace derivedfx;

#pragma comment(linker, "/alternatename:_BuyBuildTable=??_7cTSUserToolBuyBuild@@6B@")
extern "C" void *const BuyBuildTable[];

namespace {

using Tool_ = cTSUserToolObjectForSale;
using Helpers = UserToolBuyBuildHelpers;

constexpr uint32_t kTrials = 2500;
constexpr int kToolSlots = 55;
constexpr uint32_t kLevels = 7;

const void *OwnVTable()
{
    static const Tool_ probe;
    const void *table;
    std::memcpy(&table, &probe, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {{"cTSUserToolObjectForSale", Tool_::kVTable, &OwnVTable}};
REGISTER_VT_PAIRS(kPairs);

// ---- the objects' side of a sale ----

enum Tree { kIsSellable, kWholesale, kIsEmpty, kTrees };
constexpr const char *kTreeNames[kTrees] = {"CT - Is Sellable?", "CT - Custom Wholesale Price", "CT - Is Display Empty"};

class SaleDefinition final : public ifaces::cITSObjectDefinitionStub<SaleDefinition> {
public:
    TOOLFX_UNASKED
    int32_t sort, subsort;
    bool hasSort, hasSubsort;
    bool TryGetField(uint32_t field, int32_t *out) override
    {
        if (field != 0x28 && field != 0x5e) Die("definition field", std::to_string(field).c_str());
        *out = field == 0x28 ? sort : subsort;
        return field == 0x28 ? hasSort : hasSubsort;
    }
};

struct Sale {
    Plain treeSim, family, toolbar;
    SaleDefinition definition[kObjects];
    std::array<uint32_t, kTrees> treeId; // of the names above; the upper half is noise
    uint32_t answers;                    // bit (tree): it runs without an error
    int32_t tableEntry[kObjects][2];
    uint16_t flips; // the bits of the "for sale" attribute that the tree flips
    float factor[kLevels];
    bool affords, noDefinitions, noController;
    FakeModel *under; // the mouse
    int32_t style;
};
Sale gSale;
Sale &S() { return gSale; }

struct Seen {
    uint64_t putUp, takenOff, refused, unchanged, outOfStock, prices, hints, empty, levels[kLevels + 1];
};
Seen gSeen;

struct SaleTables {
    Table treeSim, family, toolbar;
    Table globals = T().globals, simulator = T().simulator, behavior = T().behavior;
    SaleTables();
};
SaleTables::SaleTables()
{
    treeSim.On(15, [](Plain *, void *, void *owner, uint32_t callee, uint32_t tree, uint32_t caller, uint32_t kind,
                      uint16_t *arguments, uint32_t count, uint32_t flags) -> uint32_t {
        for (int i = 0; i < kTrees; ++i) {
            if ((S().treeId[i] & 0xffff) != (tree & 0xffff)) continue;
            Log("runs %s of %s: %u for %u, kind %u, %s %u %u", kTreeNames[i], Name(owner).c_str(), callee & 0xffff,
                caller & 0xffff, kind, arguments ? "arguments" : "none", count, flags);
            return fuzz::DirtyBool(Bit(S().answers, i));
        }
        Die("tree", std::to_string(tree).c_str());
    });
    family.On(74, [](Plain *, void *, int32_t amount) -> int32_t { return amount - amount / 10; });
    toolbar.On(66, [](Plain *, void *) -> int32_t { return 0x30004; });
    globals.On(23, [](Plain *, void *) -> void * { return S().noController ? nullptr : &W().controller; })
        .On(24, [](Plain *, void *) -> void * { return S().noDefinitions ? nullptr : &W().definitions; });
    simulator.On(44, [](Plain *, void *, uint32_t category, int32_t amount) -> void { Log("spends %d for %u", amount, category); });
    behavior.On(31, [](Plain *, void *, cIGZString *name, bool a, bool b) -> uint32_t {
        for (int i = 0; i < kTrees; ++i) {
            if (std::strcmp(kTreeNames[i], name->ToChar()) != 0) continue;
            Log("find %s %d %d", kTreeNames[i], a, b);
            return S().treeId[i];
        }
        Die("tree", name->ToChar());
    });
}

// The object's prices in the tables, and the tree that flips the flag.
int32_t __fastcall TableEntry1(FakeObject *self, void *) { return S().tableEntry[self->id][0]; }
int32_t __fastcall TableEntry2(FakeObject *self, void *) { return S().tableEntry[self->id][1]; }
uint32_t __fastcall RunTree(FakeObject *self, void *, void *owner, uint32_t subject, const char *tree, const uint16_t *arguments,
                            uint32_t result, uint32_t flag, uint32_t keep)
{
    Log("object%d runs %s of %s %u %s %u %u %u", self->id, tree, Name(owner).c_str(), subject & 0xffff,
        Words(arguments, 2).c_str(), result, flag, keep & 0xff);
    self->attribute[0x6a] ^= S().flips;
    return fuzz::DirtyBool(true);
}
void PatchObject(FakeObject &object)
{
    constexpr size_t kInterfaceSlots = 359;
    static void *slots[kInterfaceSlots];
    if (!slots[0]) {
        std::memcpy(slots, *static_cast<const void *const *>(static_cast<const void *>(&object)), sizeof(slots));
        slots[52] = reinterpret_cast<void *>(&TableEntry1);
        slots[53] = reinterpret_cast<void *>(&TableEntry2);
        slots[241] = reinterpret_cast<void *>(&RunTree);
    }
    void **const table = slots;
    std::memcpy(static_cast<void *>(&object), &table, sizeof(table));
}

void ResetSale(Rng &rng)
{
    static SaleTables tables;
    World &w = W();
    Sale &s = S();
    Place(s.treeSim, tables.treeSim, "treesim");
    Place(s.family, tables.family, "family");
    Place(s.toolbar, tables.toolbar, "toolbar");
    w.globals.vt = tables.globals.Slots();
    w.simulator.vt = tables.simulator.Slots();
    w.behavior.vt = tables.behavior.Slots();
    w.controller.family = rng.Chance(75) ? &s.family : nullptr;
    for (uint32_t i = 0; i < kTrees; ++i) s.treeId[i] = (rng.Below(3) << 16) | (rng.Chance(80) ? 0x1001u + i : 0u);
    s.answers = rng.Below(1u << kTrees) | rng.Below(1u << kTrees);
    s.flips = uint16_t(rng.Chance(85) ? 1 : rng.Chance(50) ? 0 : 4);
    static constexpr float kFactors[] = {0.5f, 0.8f, 0.9f, 1.0f, 1.15f, 1.3f, 1.75f, 2.0f, 2.5f};
    for (float &factor : s.factor) factor = rng.Pick(kFactors);
    s.affords = rng.Chance(60);
    s.noDefinitions = rng.Chance(10);
    s.noController = rng.Chance(10);
    s.style = int32_t(rng.Below(5));
    s.under = nullptr;

    for (FakeObject &o : w.object) {
        PatchObject(o);
        o.treeSim = reinterpret_cast<FakeTreeSim *>(&s.treeSim); // the slot is all that is asked of it
        o.arguments[0] = int32_t(rng.Below(3));
        if (rng.Chance(50)) o.arguments[0] |= 0x10000; // a 16-bit word
        o.attribute[0x6a] = uint16_t((rng.Next() & 0xfffc) | (rng.Chance(50) ? 1 : 0) | (rng.Chance(12) ? 2 : 0));
        o.attribute[0x69] = uint16_t(rng.Chance(20) ? 0x8000 + rng.Below(9) : rng.Below(3000));
        if (rng.Chance(30)) o.kind = 0x13;
        if (o.attributes && rng.Chance(75)) o.attributes->margin3c &= ~1u;
        SaleDefinition &d = s.definition[o.id];
        d.sort = rng.Chance(70) ? 2 : int32_t(rng.Below(4));
        d.subsort = rng.Chance(70) ? 0x20 : int32_t(rng.Below(0x40));
        d.hasSort = rng.Chance(90);
        d.hasSubsort = rng.Chance(90);
        w.master[o.id].definition = rng.Chance(90) ? reinterpret_cast<FakeDefinition *>(&d) : nullptr;
        int32_t *const entry = s.tableEntry[o.id];
        entry[1] = int32_t(rng.Below(rng.Chance(20) ? 100000 : 900));
        entry[0] = int32_t(std::lrint(s.factor[rng.Below(kLevels)] * float(entry[1]))) + (rng.Chance(20) ? 1 : 0);
        // Its lead part may be gone.
        if (o.multiTile && rng.Chance(15)) o.tracker->lead = nullptr;
    }
}
// Something else, or nothing, or the same is under the mouse.
void Point(Rng &rng)
{
    static constexpr uint32_t kFew = 5;
    if (rng.Chance(70)) S().under = rng.Chance(85) ? &W().model[rng.Below(kFew)] : nullptr;
}

// ---- stand-ins ----

struct Stand {
    static void __fastcall ButtonUp(void *, void *, const int32_t *at) { Log("base up at %d %d", at[0], at[1]); }
    static void __fastcall ErrorTooltip(void *, void *, uint32_t atCenter) { Log("error tooltip %u", atCenter & 0xff); }
    static uint32_t __fastcall Affords(void *, void *, int32_t cost)
    {
        Log("money for %d", cost);
        return fuzz::DirtyBool(S().affords);
    }
    static int32_t __cdecl Wholesale(int32_t price) { return price - price / 3; }
    static int32_t __cdecl ForBusiness(int32_t price) { return price / 2 + 3; }
    static double __cdecl LevelFactor(uint32_t level)
    {
        if (level < 1 || level > kLevels) Die("price level", std::to_string(level).c_str());
        return S().factor[level - 1];
    }
    static cRZString *__cdecl Money(int32_t amount)
    {
        static cRZString text("long enough that no text of a test makes it grow");
        text.Sprintf("%d simoleons", amount);
        return &text;
    }
    static cTSString *__fastcall TableText(cTSString *self, void *, uint16_t table, uint16_t entry, uint32_t group,
                                           uint32_t type)
    {
        char text[60];
        std::snprintf(text, sizeof(text), "text %x %x of %x %x", table, entry, group, type);
        self->mString.Construct(text);
        if (table == 0x12d && entry >= 1 && entry <= kLevels + 1) ++gSeen.levels[entry - 1];
        return self;
    }
};
using TextConstructor = cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t);

struct Services {
    using Base = cTSUserToolBuyBuild;
    shape::StandIn up{0x78e747, shape::VirtualMemberCode(&Base::OnEventUp, BuyBuildTable), &Stand::ButtonUp};
    shape::StandIn error{0x78e766, shape::VirtualMemberCode(&Base::ShowErrorTooltip, BuyBuildTable), &Stand::ErrorTooltip};
    HelperStandIn affords{0x78e121, &Helpers::CanAfford, &Stand::Affords, &AsFree<&Stand::Affords>::WithoutSelf};
    shape::StandIn wholesale{0x54c8f0, &WholesalePrice, &Stand::Wholesale};
    shape::StandIn forBusiness{0x54ccb0, &PriceForLotBusiness, &Stand::ForBusiness};
    shape::StandIn levelFactor{0x54d1c0, &business_ui::PriceLevelFactor, &Stand::LevelFactor};
    shape::StandIn money{0x743c47, &UIMakeMoneyString, &Stand::Money};
    shape::StandIn tableText{0x1d0e90, static_cast<TextConstructor>(&cTSString::Construct), &Stand::TableText};
    Cell toolbar{0x10cc28c, &gSale.toolbar};
    Cell simulator{0x10cc2ac, &gWorld.simulator};
    Cell style{0x10dd368, nullptr};
    Services()
    {
        gSeen = {};
        Stand::Money(0); // its buffer is no test's
    }
    void Reset(Rng &rng)
    {
        ResetSale(rng);
        *GameAddress<int32_t>(0x10dd368) = S().style;
    }
};

// ---- the tool ----

struct MadeTool : Made<Tool_> {
    explicit MadeTool(difftest::Context &ctx) : Made(ctx, 0x6b338b, 0x6b33ce)
    {
        World &w = W();
        w.window.count.Add();
        Get()->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&w.window);
        w.worldDb.count.Add();
        Get()->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&w.worldDb);
        Replace(20, kToolSlots, [](void *, void *, const cIGZString *text, int32_t style) -> void {
            Log("tooltip %s, %d", text->ToChar(), style);
            gSeen.prices += std::strstr(text->ToChar(), "simoleons") != nullptr;
            gSeen.hints += std::strstr(text->ToChar(), "text 91") != nullptr;
        });
        Replace(22, kToolSlots, [](void *, void *) -> void { Log("no tooltips"); });
        Replace(23, kToolSlots, [](void *, void *, uint32_t cursor) -> void { Log("cursor %#x", cursor); });
        Replace(52, kToolSlots, [](void *, void *, int32_t x, int32_t y, float *hit, float *distance) -> void * {
            Log("pick at %d %d, %d %d", x, y, hit != nullptr, distance != nullptr);
            if (S().under && hit) hit[0] = hit[1] = hit[2] = 1.0f;
            return S().under;
        });
        Get()->mSuppressUndoCost = false;
    }
    void LogState()
    {
        Tool_ *const tool = Get();
        Log("tool: target %d %s, scene %s, down %d", tool->mHasTarget, Name(tool->mTarget.Get()).c_str(),
            Name(tool->mSceneGraphWin).c_str(), tool->mButtonDown);
    }
};

enum Step { kClassId = 15, kActivate = 38, kDown = 43, kUp = 44, kMove = 45, kDeactivate = 49, kCancel = 50 };

void Run(MadeTool &tool, Rng &rng, Step step)
{
    Log("step %d", step);
    Point(rng);
    const int32_t at[2] = {int32_t(rng.Below(640)), int32_t(rng.Below(480))};
    tool->mButtonDown = rng.Chance(40);
    tool->mSuppressUndoCost = rng.Chance(25);
    cITSWinSceneGraph *const window = tool->mSceneGraphWin;
    if (rng.Chance(15)) tool->mSceneGraphWin = nullptr;
    switch (step) {
    case kClassId: Log("answers %#x", tool.Slot<uint32_t>(step)); break;
    case kDown:
    case kUp:
    case kMove: {
        std::array<uint16_t, kObjects> before;
        for (int i = 0; i < kObjects; ++i) before[i] = W().object[i].attribute[0x6a];
        const size_t from = gLog.size();
        tool.Slot<void>(step, static_cast<const int32_t *>(at));
        for (int i = 0; i < kObjects; ++i) {
            const uint16_t after = W().object[i].attribute[0x6a];
            gSeen.putUp += !(before[i] & 1) && (after & 1);
            gSeen.takenOff += (before[i] & 1) && !(after & 1);
        }
        for (size_t i = from; i < gLog.size(); ++i) {
            gSeen.refused += gLog[i] == "error tooltip 0";
            gSeen.empty += gLog[i].rfind("tooltip text 91 21", 0) == 0;
            gSeen.outOfStock += gLog[i].rfind("tooltip text 91 20", 0) == 0;
        }
        break;
    }
    case kActivate:
    case kDeactivate:
    case kCancel: tool.Slot<void>(step); break;
    }
    tool->mSceneGraphWin = window;
    tool.LogState();
}
Step AnyStep(Rng &rng)
{
    static constexpr Step kSteps[] = {kActivate, kDown, kUp, kUp, kMove, kMove, kMove, kDeactivate, kCancel, kClassId};
    return rng.Pick(kSteps);
}

void CompareStep(difftest::Context &ctx, Step step, uint32_t rva, size_t outcomes)
{
    if (shape::GameVTable(Tool_::kVTable)[step] != GameAddress<void>(rva)) ctx.Fail("slot %d is another function", step);
    Services services;
    CompareSeeded(ctx, outcomes, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        {
            MadeTool tool(ctx);
            for (uint32_t n = rng.Below(5); n; --n) Run(tool, rng, AnyStep(rng));
            Run(tool, rng, step);
            for (uint32_t n = rng.Below(3); n; --n) Run(tool, rng, AnyStep(rng));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
    fuzz::RequireOccurred(ctx, "an object was put up", gSeen.putUp, 100);
    fuzz::RequireOccurred(ctx, "an object was taken off", gSeen.takenOff, 100);
    fuzz::RequireOccurred(ctx, "taking one off was too dear", gSeen.refused, 100);
    fuzz::RequireOccurred(ctx, "a price was shown", gSeen.prices, 100);
    fuzz::RequireOccurred(ctx, "a hint was shown", gSeen.hints, 100);
    fuzz::RequireOccurred(ctx, "a display was empty", gSeen.empty, 20);
    fuzz::RequireOccurred(ctx, "an object was out of stock", gSeen.outOfStock, 20);
}

// A member that is not in the table, on a tool with some target: `body(rng, call, tool)`.
template <class Ours, class Body> void CompareMember(difftest::Context &ctx, uint32_t rva, Ours ours, Body body)
{
    Services services;
    const auto original = Original(ctx, rva, ours);
    CompareSeeded(ctx, 100, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        for (FakeModel &model : W().model) {
            if (rng.Chance(10)) model.owner = nullptr;
        }
        MadeTool tool(ctx);
        Point(rng);
        FakeModel *const target = rng.Chance(85) ? &W().model[rng.Below(4)] : nullptr;
        if (target) target->count.Add();
        std::memcpy(static_cast<void *>(&tool->mTarget), &target, sizeof(target));
        tool->mHasTarget = rng.Chance(target ? 85 : 50);
        if (gSide) body(rng, [&](auto... args) { return std::invoke(ours, args...); }, tool);
        else body(rng, [&](auto... args) { return original(args...); }, tool);
        tool.LogState();
    });
}

// One of the questions about an object: `body(rng, call, object)`.
template <class Ours, class Body>
void CompareQuestion(difftest::Context &ctx, uint32_t rva, Ours ours, size_t outcomes, Body body)
{
    Services services;
    Compare(ctx, rva, ours, outcomes, fuzz::SeedCount(kTrials), [&](Rng &rng, auto call) {
        rng.state += fuzz::SeedOffset() * 2246822519u;
        services.Reset(rng);
        body(rng, call, &W().object[rng.Below(kObjects)]);
    });
}

} // namespace

// ==== making it ====

DIFF_TEST(ObjectForSale_Constructor, 0x6b338b)
{
    const auto construct = ctx.Original<void *(__thiscall *)(void *)>(0x6b338b);
    const auto destruct = ctx.Original<void(__thiscall *)(void *)>(0x6b33ce);
    CompareSides(ctx, 1, 4, [&](Rng &) {
        alignas(8) static uint8_t block[sizeof(Tool_) + 4];
        std::memset(block, 0xcd, sizeof(block));
        auto *const tool = reinterpret_cast<Tool_ *>(block);
        const void *const made = gSide ? ::new (block) Tool_ : construct(block);
        Log("returns the block %d, table %d, past the end %s", made == block, HasTable(block, 0, Tool_::kVTable),
            Words(tool + 1, 1).c_str());
        Log("target %d %s, mask %u, count %u", tool->mHasTarget, Name(tool->mTarget.Get()).c_str(), tool->mButtonMask,
            tool->mRefCount);
        if (gSide) tool->Tool_::~Tool_();
        else destruct(block);
    });
}
DIFF_TEST(ObjectForSale_Create, 0x6b34eb)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x6b34eb);
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const difftest::AllocationCounter allocations;
        void *const made = gSide ? static_cast<void *>(Tool_::Create()) : create();
        auto *const tool = static_cast<Tool_ *>(made);
        Log("table %d count %u target %d mask %u", HasTable(made, 0, Tool_::kVTable), tool->mRefCount, tool->mHasTarget,
            tool->mButtonMask);
        Log("holds %llu", static_cast<unsigned long long>(allocations.Blocks()));
        DestructorOf(made)(made, 1);
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}

namespace {
// A tool that holds a target or not.
void HoldTarget(Rng &rng, Tool_ *tool)
{
    FakeModel *const target = rng.Chance(75) ? &W().model[rng.Below(4)] : nullptr;
    if (target) target->count.Add();
    std::memcpy(static_cast<void *>(&tool->mTarget), &target, sizeof(target));
    tool->mHasTarget = rng.Chance(50);
}
} // namespace

DIFF_TEST(ObjectForSale_Destructor, 0x6b33ce)
{
    const auto construct = ctx.Original<void *(__thiscall *)(void *)>(0x6b338b);
    const auto destruct = ctx.Original<void(__thiscall *)(void *)>(0x6b33ce);
    CompareSeeded(ctx, 4, 200, [&](Rng &rng) {
        alignas(8) static uint8_t block[sizeof(Tool_)];
        std::memset(block, 0xcd, sizeof(block));
        auto *const tool = reinterpret_cast<Tool_ *>(block);
        if (gSide) ::new (block) Tool_;
        else construct(block);
        HoldTarget(rng, tool);
        if (gSide) tool->Tool_::~Tool_();
        else destruct(block);
        Log("base table %d", HasTable(block, 0, cTSUserToolBase::kVTable));
    });
}
DIFF_TEST(ObjectForSale_DeletingDestructor, 0x6b33e7)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x6b34eb);
    if (shape::GameVTable(Tool_::kVTable)[16] != GameAddress<void>(0x6b33e7)) ctx.Fail("slot 16 is another function");
    CompareSeeded(ctx, 8, 200, [&](Rng &rng) {
        const difftest::AllocationCounter allocations;
        void *const block = gSide ? static_cast<void *>(Tool_::Create()) : create();
        HoldTarget(rng, static_cast<Tool_ *>(block));
        // Bit 0 alone says whether the block goes.
        const uint32_t flags = rng.Below(4);
        const void *const result = DestructorOf(block)(block, flags);
        Log("flags %u returns the block %d", flags, result == block);
        if (!(flags & 1)) {
            Log("base table %d", HasTable(block, 0, cTSUserToolBase::kVTable));
            ::operator delete(block, sizeof(Tool_));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}

// ==== the slots ====

DIFF_TEST(ObjectForSale_ClassId, 0x6b351d) { CompareStep(ctx, kClassId, 0x6b351d, 500); }
DIFF_TEST(ObjectForSale_OnActivateTool, 0x6b3406) { CompareStep(ctx, kActivate, 0x6b3406, 500); }
DIFF_TEST(ObjectForSale_OnEventDown, 0x6b38c9) { CompareStep(ctx, kDown, 0x6b38c9, 500); }
DIFF_TEST(ObjectForSale_OnEventUp, 0x6b38f7) { CompareStep(ctx, kUp, 0x6b38f7, 500); }
DIFF_TEST(ObjectForSale_OnEventMove, 0x6b3ba9) { CompareStep(ctx, kMove, 0x6b3ba9, 500); }
// And slot 50, which calls it (0x6ae134, folded with the eyedropper's: tests/ts_user_tool_eyedropper.cpp).
DIFF_TEST(ObjectForSale_OnDeactivateTool, 0x6b34a7)
{
    CompareStep(ctx, kDeactivate, 0x6b34a7, 500);
    CompareStep(ctx, kCancel, 0x6ae134, 500);
}

// ==== the target ====

DIFF_TEST(ObjectForSale_UpdateTarget, 0x6b3e8d)
{
    CompareMember(ctx, 0x6b3e8d, &Tool_::UpdateTarget,
                  [](Rng &rng, auto call, MadeTool &tool) { call(tool.Get(), int32_t(rng.Below(640)), int32_t(rng.Below(480))); });
}
DIFF_TEST(ObjectForSale_Highlight, 0x6b3e23)
{
    CompareMember(ctx, 0x6b3e23, &Tool_::Highlight, [](Rng &, auto call, MadeTool &tool) { call(tool.Get()); });
}
DIFF_TEST(ObjectForSale_Unhighlight, 0x6b3414)
{
    CompareMember(ctx, 0x6b3414, &Tool_::Unhighlight, [](Rng &, auto call, MadeTool &tool) { call(tool.Get()); });
}

// ==== what an object says of its sale ====

DIFF_TEST(ObjectForSale_IsSellable, 0x6b371e)
{
    CompareQuestion(ctx, 0x6b371e, &Tool_::IsSellable, 20,
                    [](Rng &, auto call, FakeObject *object) { Log("%d", call(object)); });
}
DIFF_TEST(ObjectForSale_IsDisplay, 0x6b3690)
{
    uint64_t displays = 0;
    CompareQuestion(ctx, 0x6b3690, &Tool_::IsDisplay, 2, [&](Rng &rng, auto call, FakeObject *object) {
        const Cell globals(0x10cc288, rng.Chance(90) ? &W().globals : nullptr);
        const bool display = call(object);
        displays += display;
        Log("%d", display);
    });
    fuzz::RequireOccurred(ctx, "an object was a display", displays, 100);
}
DIFF_TEST(ObjectForSale_IsEmptyDisplay, 0x6b3808)
{
    CompareQuestion(ctx, 0x6b3808, &Tool_::IsEmptyDisplay, 20,
                    [](Rng &, auto call, FakeObject *object) { Log("%d", call(object)); });
}
DIFF_TEST(ObjectForSale_HasOwnWholesalePrice, 0x6b35cf)
{
    CompareQuestion(ctx, 0x6b35cf, &Tool_::HasOwnWholesalePrice, 20,
                    [](Rng &, auto call, FakeObject *object) { Log("%d", call(object)); });
}
DIFF_TEST(ObjectForSale_DescribePrice, 0x6b3523)
{
    CompareQuestion(ctx, 0x6b3523, &Tool_::DescribePrice, 100, [](Rng &rng, auto call, FakeObject *object) {
        cRZString text("as it was");
        Log("%d", call(rng.Chance(95) ? object : nullptr, &text));
        Log("%s", text.ToChar());
    });
}
DIFF_TEST(ObjectForSale_DescribePriceLevel, 0x54cda0)
{
    CompareQuestion(ctx, 0x54cda0, &Tool_::DescribePriceLevel, 8, [](Rng &rng, auto call, FakeObject *object) {
        const int32_t *const entry = S().tableEntry[object->id];
        const bool large = rng.Chance(10);
        const int32_t price = large ? 4194303 - int32_t(rng.Below(3)) : entry[0];
        cRZString text("as it was");
        call(price, large ? int32_t(rng.Below(3)) + 2097150 : entry[1], &text);
        Log("%s", text.ToChar());
    });
    static constexpr const char *kLabels[] = {"level 1", "level 2", "level 3", "level 4", "level 5", "level 6", "level 7", "no level"};
    for (uint32_t i = 0; i <= kLevels; ++i) fuzz::RequireOccurred(ctx, kLabels[i], gSeen.levels[i], 40);
}

// ==== the wholesale price ====

DIFF_TEST(ObjectForSale_ToWholesale, 0x6b3dc7)
{
    CompareQuestion(ctx, 0x6b3dc7, &Tool_::ToWholesale, 200, [](Rng &rng, auto call, FakeObject *object) {
        call(object, int32_t(rng.Below(rng.Chance(20) ? 200000 : 3000)), reinterpret_cast<cITSSimulator *>(&W().simulator),
             rng.Chance(60));
    });
}
DIFF_TEST(ObjectForSale_ToFullPrice, 0x6b34c9)
{
    CompareQuestion(ctx, 0x6b34c9, &Tool_::ToFullPrice, 200, [](Rng &rng, auto call, FakeObject *object) {
        call(object, int32_t(rng.Below(3000)), reinterpret_cast<cITSSimulator *>(&W().simulator));
    });
}
