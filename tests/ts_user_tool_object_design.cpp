// Differential tests for the design tool (src/ts/cTSUserToolObjectDesign.h, vtable 0xdeb4e4).
//
// Tools are built, called through their own tables and destroyed by their own side's code, a few steps in a row, with some
// scene object under the mouse at each step. The design dialog and the undo record are the test's own on both sides.
// Compared: the highlights, tooltips, cursors and messages, what the dialog is run with and what becomes of the record.
//
// Narrowings (docs/verification.md):
// 0x6b1356 and 0x6b167c narrowed: a scene object that is picked has an object, 0x6b1308 calls through it unchecked.
// 0x6b1756 narrowed: there is a highlighted object, 0x6b1760 calls through it unchecked; every caller has checked.
#include "user_tool_object_derived_fx.h"

#include "sg/DesignMode.h"
#include "ts/ObjectPlacementPermissions.h"
#include "ts/cTSString.h"
#include "ts/cTSUserToolObjectDesign.h"
#include "ts/cTSUserToolUndoableObjectDesign.h"
#include "ui/cTSWinSceneGraph.h"

#include <cstdint>
#include <cstring>
#include <vector>

using namespace derivedfx;

#pragma comment(linker, "/alternatename:_BuyBuildTable=??_7cTSUserToolBuyBuild@@6B@")
extern "C" void *const BuyBuildTable[];

namespace {

using DesignTool = cTSUserToolObjectDesign;

constexpr uint32_t kTrials = 2500;
constexpr int kToolSlots = 55;

const void *OwnVTable()
{
    static const DesignTool probe;
    const void *table;
    std::memcpy(&table, &probe, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {{"cTSUserToolObjectDesign", DesignTool::kVTable, &OwnVTable}};
REGISTER_VT_PAIRS(kPairs);

// ---- the undo record ----

struct Seen {
    uint64_t noDesign, tooDear, pressed, shown, pushed, dropped, floated, highlighted, inOtherRoom;
};
Seen gSeen;

struct Record final : cTSUserToolUndoableObjectDesign {
    bool takesObject, isNew;
    int32_t total;

    void Shutdown() override
    {
        Log("the record is shut down");
        ++gSeen.dropped;
    }
    void SetCost(int32_t cost) override { Log("the record costs %d", cost); }
    int32_t GetTotalCost() override { return total; }
    bool SetObject(ifaces::cTSObject *object) override
    {
        Log("the record is about %s", Name(object).c_str());
        return takesObject;
    }
    bool ApplyDesign(cITSModelMaterialEntry *design) override
    {
        Log("the record applies %s", Name(design).c_str());
        return true;
    }
    bool HasNewDesign() override
    {
        Log("is it new: %d", isNew);
        return isNew;
    }
};

// ---- the services ----

struct ToolProduct { // a cITSProduct32BitGUID as far as the way to its cITSProduct
    void **vt;
    const int32_t *bases;
    Plain product;
};
struct Shop {
    Plain catalog, floors, services, dialogs, dialog;
    ToolProduct product;
    int32_t price;
    bool noGlobals, noCatalog, noProduct, noFloors, noServices, noDialogs, noDialog, noRecord;
    bool baseInits, affords, accepted, takesObject, isNew;
    int32_t total;
    Plain *picked[2]; // the materials of the two parts; may be null
    uint32_t primary, secondary; // bit (object): it has the part
    uint32_t listed;             // bit (object): it is in one of the tool's rooms
    FakeModel *under;            // the mouse
    std::vector<Record *> pushed;
};
Shop gShop;
Shop &S() { return gShop; }

struct ShopTables {
    Table globals = T().globals, sceneSystem = T().sceneSystem, window = T().window, undoManager = T().undoManager;
    Table catalog, product, floors, services, dialogs, dialog;
    ShopTables();
};
ShopTables::ShopTables()
{
    for (Table *const table : {&services, &dialogs, &dialog}) Refs(*table);
    globals.On(16, [](Plain *, void *) -> void * { return S().noCatalog ? nullptr : &S().catalog; });
    catalog.On(77, [](Plain *, void *, uint32_t tool) -> void * {
        Log("price of tool %#x", tool);
        return S().noProduct ? nullptr : &S().product;
    });
    product.On(20, [](Plain *, void *) -> int32_t { return S().price; });
    sceneSystem.On(38, [](Plain *, void *) -> void * { return S().noFloors ? nullptr : &S().floors; });
    floors.On(10, [](Plain *, void *, uint32_t show, uint32_t local, float scale) -> void {
        Log("grid %u %u %g", show & 0xff, local & 0xff, scale);
    });
    services.On(5, [](Plain *, void *) -> void * { return S().noDialogs ? nullptr : &S().dialogs; });
    dialogs.On(14, [](Plain *, void *) -> void * { return S().noDialog ? nullptr : &S().dialog; });
    dialog
        .On(4, [](Plain *, void *, void *object, int32_t price, int32_t x, int32_t y) -> uint32_t {
            Log("the dialog shows %s for %d at %d %d", Name(object).c_str(), price, x, y);
            ++gSeen.shown;
            return fuzz::DirtyBool(S().accepted);
        })
        .On(5, [](Plain *, void *) -> void * { return S().picked[0]; })
        .On(6, [](Plain *, void *) -> void * { return S().picked[1]; });
    window.On(43, [](Plain *, void *, int32_t amount, int32_t x, int32_t y) -> void {
        Log("%d floats at %d %d", amount, x, y);
        ++gSeen.floated;
    });
    undoManager
        .On(3, [](Plain *, void *, uint32_t classId, void **out) -> void {
            Log("new record of class %#x for %s", classId, Name(*out).c_str());
            if (S().noRecord) return;
            auto *const record = new Record;
            record->takesObject = S().takesObject;
            record->isNew = S().isNew;
            record->total = S().total;
            record->mRefCount = 1;
            *out = static_cast<cITSUserToolUndoable *>(record);
        })
        .On(4, [](Plain *, void *, Record *record) -> void {
            Log("pushes and does the record");
            ++record->mRefCount;
            S().pushed.push_back(record);
            ++gSeen.pushed;
        });
}

// 0x6b12f1 asks the object's definition for its number and does nothing with it.
uint32_t __fastcall InstanceId(FakeInfo *self, void *) { return self->dataId; }
void PatchInfo(FakeInfo &info)
{
    constexpr size_t kInterfaceSlots = 74;
    static void *slots[kInterfaceSlots];
    if (!slots[0]) {
        std::memcpy(slots, *static_cast<const void *const *>(static_cast<const void *>(&info)), sizeof(slots));
        slots[45] = reinterpret_cast<void *>(&InstanceId);
    }
    void **const table = slots;
    std::memcpy(static_cast<void *>(&info), &table, sizeof(table));
}

void ResetShop(Rng &rng)
{
    static ShopTables tables;
    World &w = W();
    Shop &s = S();
    w.globals.vt = tables.globals.Slots();
    w.sceneSystem.vt = tables.sceneSystem.Slots();
    w.window.vt = tables.window.Slots();
    w.undoManager.vt = tables.undoManager.Slots();
    Place(s.catalog, tables.catalog, "catalogue");
    Place(s.floors, tables.floors, "floors");
    Place(s.services, tables.services, "services");
    Place(s.dialogs, tables.dialogs, "dialogs");
    Place(s.dialog, tables.dialog, "dialog");
    // Where the class's table of virtual bases has the product (0x6b11c1).
    static const int32_t bases[4] = {-4, 0, int32_t(offsetof(ToolProduct, product)) - 4, 0};
    s.product.vt = nullptr;
    s.product.bases = bases;
    Place(s.product.product, tables.product, "product");

    s.price = int32_t(rng.Below(300));
    s.noGlobals = rng.Chance(8);
    s.noCatalog = rng.Chance(8);
    s.noProduct = rng.Chance(8);
    s.noFloors = rng.Chance(10);
    s.noServices = rng.Chance(5);
    s.noDialogs = rng.Chance(5);
    s.noDialog = rng.Chance(5);
    s.noRecord = rng.Chance(5);
    s.baseInits = rng.Chance(85);
    s.affords = rng.Chance(80);
    s.accepted = rng.Chance(75);
    s.takesObject = rng.Chance(85);
    s.isNew = rng.Chance(75);
    s.total = rng.Chance(20) ? 0 : int32_t(rng.Below(500));
    for (Plain *&material : s.picked) material = rng.Chance(80) ? &w.material[rng.Below(4)] : nullptr;
    s.primary = Mask(rng);
    s.secondary = Mask(rng) & Mask(rng);
    s.listed = Mask(rng);
    s.under = nullptr;
    *GameAddress<int32_t>(0x10dd2f0) = int32_t(rng.Below(5));
    *GameAddress<void *>(0x10cc288) = s.noGlobals ? nullptr : &w.globals;

    for (FakeObject &object : w.object) {
        PatchInfo(*object.info);
        object.materialCount = rng.Chance(15) ? 0 : 1 + rng.Below(3);
        if (rng.Chance(35)) object.kind = 0x13;
        if (rng.Chance(40)) object.attribute[0x47] = uint16_t(rng.Below(8));
    }
}
// Something else, or nothing, or the same is under the mouse.
void Point(Rng &rng)
{
    constexpr uint32_t kFew = 4;
    if (rng.Chance(55)) S().under = rng.Chance(85) ? &W().model[rng.Below(kFew)] : nullptr;
}

// ---- stand-ins ----

struct Stand {
    static bool __fastcall Init(cTSUserToolBuyBuild *self, void *, uint32_t a1)
    {
        Log("base init %#x", a1);
        self->mUndoManager = reinterpret_cast<cITSUserToolUndoManager *>(&W().undoManager);
        return S().baseInits;
    }
    static void __fastcall ButtonUp(void *, void *, const int32_t *at) { Log("base up at %d %d", at[0], at[1]); }
    static uint32_t __fastcall Affords(void *, void *, int32_t cost)
    {
        Log("money for %d", cost);
        return fuzz::DirtyBool(S().affords);
    }
    // The meshes always have names: only those of the parts count.
    static void __cdecl PartNames(FakeObject *object, cRZString *primary, cRZString *primaryMesh, cRZString *secondary,
                                  cRZString *secondaryMesh)
    {
        *primary = Bit(S().primary, uint32_t(object->id)) ? "body" : "";
        *primaryMesh = "one";
        *secondary = Bit(S().secondary, uint32_t(object->id)) ? "legs" : "";
        *secondaryMesh = "other";
    }
    static uint32_t __cdecl InListedRoom(FakeObject *object, const float *position, const std::vector<int32_t> *rooms,
                                         void *state)
    {
        Log("rooms of %s at %s: %zu, %s", Name(object).c_str(), At(position).c_str(), rooms->size(), Name(state).c_str());
        const bool listed = Bit(S().listed, uint32_t(object->id));
        gSeen.inOtherRoom += !listed;
        return fuzz::DirtyBool(listed);
    }
    static ScopedRef *__fastcall Services(ScopedRef *self, void *)
    {
        self->mObject = nullptr;
        if (S().noServices) return self;
        S().services.count.Add();
        self->mObject = &S().services;
        return self;
    }
    static cTSString *__fastcall TableText(cTSString *self, void *, uint16_t table, uint16_t entry, uint32_t group,
                                           uint32_t type)
    {
        char text[60];
        std::snprintf(text, sizeof(text), "text %x %x of %x %x", table, entry, group, type);
        self->mString.Construct(text);
        return self;
    }
};
using TextConstructor = cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t);

struct Services {
    using Base = cTSUserToolBuyBuild;
    shape::StandIn init{0x78e15f, shape::VirtualMemberCode(&Base::Init, BuyBuildTable), &Stand::Init};
    shape::StandIn up{0x78e747, shape::VirtualMemberCode(&Base::OnEventUp, BuyBuildTable), &Stand::ButtonUp};
    HelperStandIn affords{0x78e121, &UserToolBuyBuildHelpers::CanAfford, &Stand::Affords,
                          &AsFree<&Stand::Affords>::WithoutSelf};
    shape::StandIn partNames{0x3aaec0, &DesignMode::GetPortalDesignModeNames, &Stand::PartNames};
    shape::StandIn inListedRoom{0x7eaed0, &placementrules::IsInListedRoom, &Stand::InListedRoom};
    shape::StandIn services{0x20dd4a, &ScopedRef::AcquireUIServiceManagerRef, &Stand::Services};
    shape::StandIn tableText{0x1d0e90, static_cast<TextConstructor>(&cTSString::Construct), &Stand::TableText};
    Cell style{0x10dd2f0, nullptr};
    Services()
    {
        gSeen = {};
        S().pushed.reserve(64); // so that it does not grow during a run, whose blocks are counted
    }
};

// ---- the tool ----

struct MadeTool : Made<DesignTool> {
    MadeTool(difftest::Context &ctx, Rng &rng) : Made(ctx, 0x6b0f2f, 0x6b0f75)
    {
        ResetShop(rng);
        World &w = W();
        w.window.count.Add();
        Get()->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&w.window);
        w.worldDb.count.Add();
        Get()->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&w.worldDb);
        Get()->mUndoManager = reinterpret_cast<cITSUserToolUndoManager *>(&w.undoManager);
        for (uint32_t n = rng.Below(3); n; --n) Get()->mDisabledObjectIds.push_back(int32_t(n));
        Replace(20, kToolSlots, [](void *, void *, const cIGZString *text, int32_t style) -> void {
            Log("tooltip %s, %d", text->ToChar(), style);
            gSeen.noDesign += std::strstr(text->ToChar(), "text 8d 10 ") != nullptr;
            gSeen.tooDear += std::strstr(text->ToChar(), "text 8d f ") != nullptr;
        });
        Replace(22, kToolSlots, [](void *, void *) -> void { Log("no tooltips"); });
        Replace(23, kToolSlots, [](void *, void *, uint32_t cursor) -> void { Log("cursor %#x", cursor); });
        Replace(52, kToolSlots, [](void *, void *, int32_t x, int32_t y, float *hit, float *distance) -> void * {
            Log("pick at %d %d, %d %d", x, y, hit != nullptr, distance != nullptr);
            return S().under;
        });
    }
    ~MadeTool()
    {
        for (Record *const record : S().pushed) {
            Log("a pushed record has count %u", record->mRefCount);
            record->Release();
        }
        S().pushed.clear();
    }
    void LogState()
    {
        Log("tool: price %d, pressed %s, highlighted %s", Get()->mPrice, Name(Get()->mPressed.Get()).c_str(),
            Name(Get()->mHighlighted.Get()).c_str());
    }
};

enum Step { kInit = 4, kClassId = 15, kActivate = 38, kDown = 43, kUp = 44, kMove = 45, kDeactivate = 49, kCancel = 50 };

void Run(MadeTool &tool, Rng &rng, Step step)
{
    Log("step %d", step);
    if (step != kUp || rng.Chance(25)) Point(rng); // mostly the button comes up where it went down
    const int32_t at[2] = {int32_t(rng.Below(640)), int32_t(rng.Below(480))};
    tool->mSuppressUndoCost = rng.Chance(25);
    tool->mAptSubLotToolsDisabled = rng.Chance(40);
    // The door, now and then: ids are 16-bit words.
    tool->mAptDoorObjectId = uint16_t(rng.Below(5));
    cITSWinSceneGraph *const window = tool->mSceneGraphWin;
    if (rng.Chance(15)) tool->mSceneGraphWin = nullptr;
    const size_t from = gLog.size();
    switch (step) {
    case kInit: Log("answers %d", tool.Slot<bool>(step, rng.Next())); break;
    case kClassId: Log("answers %#x", tool.Slot<uint32_t>(step)); break;
    case kDown:
        tool.Slot<void>(step, static_cast<const int32_t *>(at));
        gSeen.pressed += static_cast<bool>(tool->mPressed);
        break;
    case kUp:
    case kMove: tool.Slot<void>(step, static_cast<const int32_t *>(at)); break;
    case kActivate:
    case kDeactivate:
    case kCancel: tool.Slot<void>(step); break;
    }
    for (size_t i = from; i < gLog.size(); ++i) gSeen.highlighted += gLog[i].find("draw mode 6") != std::string::npos;
    tool->mSceneGraphWin = window;
    tool.LogState();
}
Step AnyStep(Rng &rng)
{
    static constexpr Step kSteps[] = {kInit, kActivate, kDown, kDown, kDown, kUp, kUp, kUp, kMove, kMove, kMove, kDeactivate, kCancel};
    return rng.Pick(kSteps);
}

void CompareStep(difftest::Context &ctx, Step step, uint32_t rva)
{
    if (shape::GameVTable(DesignTool::kVTable)[step] != GameAddress<void>(rva)) ctx.Fail("slot %d is another function", step);
    const Services services;
    CompareSeeded(ctx, 1500, kTrials, [&](Rng &rng) {
        const difftest::AllocationCounter allocations;
        {
            MadeTool tool(ctx, rng);
            for (uint32_t n = rng.Below(7); n; --n) Run(tool, rng, AnyStep(rng));
            if (rng.Chance(60)) {
                for (const Step click : {kDown, kUp}) Run(tool, rng, click);
            }
            Run(tool, rng, step);
            for (uint32_t n = rng.Below(3); n; --n) Run(tool, rng, AnyStep(rng));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
    fuzz::RequireOccurred(ctx, "an object had no design", gSeen.noDesign, 50);
    fuzz::RequireOccurred(ctx, "a design was too dear", gSeen.tooDear, 50);
    fuzz::RequireOccurred(ctx, "the button went down on an object", gSeen.pressed, 100);
    fuzz::RequireOccurred(ctx, "the dialog was shown", gSeen.shown, 100);
    fuzz::RequireOccurred(ctx, "a record was pushed", gSeen.pushed, 50);
    fuzz::RequireOccurred(ctx, "a record was dropped", gSeen.dropped, 50);
    fuzz::RequireOccurred(ctx, "a cost floated", gSeen.floated, 50);
    fuzz::RequireOccurred(ctx, "an object was highlighted", gSeen.highlighted, 100);
    fuzz::RequireOccurred(ctx, "an object was in another room", gSeen.inOtherRoom, 50);
}

// A member that is not in the table: `body(rng, tool)`.
template <class Body> void CompareMember(difftest::Context &ctx, size_t outcomes, Body body)
{
    const Services services;
    CompareSeeded(ctx, outcomes, kTrials, [&](Rng &rng) {
        MadeTool tool(ctx, rng);
        tool->mAptSubLotToolsDisabled = rng.Chance(85);
        tool->mAptDoorObjectId = uint16_t(rng.Below(5));
        body(rng, tool);
    });
}

} // namespace

// ==== making it ====

DIFF_TEST(ObjectDesignTool_Constructor, 0x6b0f2f)
{
    CompareSides(ctx, 1, 4, [&](Rng &rng) {
        MadeTool tool(ctx, rng);
        Log("mask %u, count %u", tool->mButtonMask, tool->mRefCount);
        tool.LogState();
    });
}
DIFF_TEST(ObjectDesignTool_Create, 0x6b1129)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x6b1129);
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const difftest::AllocationCounter allocations;
        void *const made = gSide ? static_cast<void *>(DesignTool::Create()) : create();
        auto *const tool = static_cast<DesignTool *>(made);
        Log("table %d count %u mask %u, price %d, %s %s", HasTable(made, 0, DesignTool::kVTable), tool->mRefCount,
            tool->mButtonMask, tool->mPrice, Name(tool->mPressed.Get()).c_str(), Name(tool->mHighlighted.Get()).c_str());
        Log("holds %llu", static_cast<unsigned long long>(allocations.Blocks()));
        DestructorOf(made)(made, 1);
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
// With an object held or not in either place; the world's Finish reports a count that is off.
DIFF_TEST(ObjectDesignTool_Destructor, 0x6b0f75)
{
    const Services services;
    CompareSeeded(ctx, 5, 300, [&](Rng &rng) {
        MadeTool tool(ctx, rng);
        for (void *const place : {static_cast<void *>(&tool->mPressed), static_cast<void *>(&tool->mHighlighted)}) {
            FakeModel *const model = rng.Chance(70) ? &W().model[rng.Below(3)] : nullptr;
            if (model) model->count.Add();
            std::memcpy(place, &model, sizeof(model));
        }
        tool.LogState();
    });
}
DIFF_TEST(ObjectDesignTool_DeletingDestructor, 0x6b0f96)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x6b1129);
    CompareSides(ctx, 4, 300, [&](Rng &rng) {
        const difftest::AllocationCounter allocations;
        void *const block = gSide ? static_cast<void *>(DesignTool::Create()) : create();
        const uint32_t flags = rng.Below(4); // bit 0 alone says whether the block goes
        void *const result = DestructorOf(block)(block, flags);
        Log("flags %u returns the block %d", flags, result == block);
        if (!(flags & 1)) {
            Log("base table %d", HasTable(block, 0, cTSUserToolBase::kVTable));
            ::operator delete(block, sizeof(DesignTool));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}

// ==== its slots ====

DIFF_TEST(ObjectDesignTool_Init, 0x6b1161) { CompareStep(ctx, kInit, 0x6b1161); }
DIFF_TEST(ObjectDesignTool_ClassId, 0x6b115b) { CompareStep(ctx, kClassId, 0x6b115b); }
DIFF_TEST(ObjectDesignTool_OnActivateTool, 0x6b1097) { CompareStep(ctx, kActivate, 0x6b1097); }
DIFF_TEST(ObjectDesignTool_OnEventDown, 0x6b1356) { CompareStep(ctx, kDown, 0x6b1356); }
DIFF_TEST(ObjectDesignTool_OnEventUp, 0x6b1487) { CompareStep(ctx, kUp, 0x6b1487); }
DIFF_TEST(ObjectDesignTool_OnEventMove, 0x6b167c) { CompareStep(ctx, kMove, 0x6b167c); }
DIFF_TEST(ObjectDesignTool_OnDeactivateTool, 0x6b10db) { CompareStep(ctx, kDeactivate, 0x6b10db); }
DIFF_TEST(ObjectDesignTool_Slot50, 0x6b0fb5) { CompareStep(ctx, kCancel, 0x6b0fb5); }

// ==== the objects ====

DIFF_TEST(ObjectDesignTool_HasDesign, 0x6b11d9)
{
    const auto original = ctx.Original<bool(__thiscall *)(void *, ifaces::cTSObject *)>(0x6b11d9);
    uint64_t with = 0, without = 0;
    CompareMember(ctx, 2, [&](Rng &rng, MadeTool &tool) {
        FakeObject *const object = rng.Chance(95) ? AnyObject(rng) : nullptr;
        const bool has = gSide ? DesignTool::HasDesign(object) : original(tool.Get(), object);
        Log("%d", has);
        ++(has ? with : without);
    });
    fuzz::RequireOccurred(ctx, "an object had a design", with, 100);
    fuzz::RequireOccurred(ctx, "an object had none", without, 100);
}
DIFF_TEST(ObjectDesignTool_MayDesign, 0x6b12f1)
{
    const auto original = ctx.Original<bool(__thiscall *)(void *, ifaces::cTSObject *)>(0x6b12f1);
    uint64_t may = 0, mayNot = 0;
    CompareMember(ctx, 100, [&](Rng &rng, MadeTool &tool) {
        FakeObject *const object = &W().object[rng.Below(5)];
        const bool answer = gSide ? tool->MayDesign(object) : original(tool.Get(), object);
        Log("%d", answer);
        ++(answer ? may : mayNot);
    });
    fuzz::RequireOccurred(ctx, "an object could be designed", may, 100);
    fuzz::RequireOccurred(ctx, "an object could not", mayNot, 100);
}
DIFF_TEST(ObjectDesignTool_SetHighlightDrawMode, 0x6b1756)
{
    const auto original = ctx.Original<void(__thiscall *)(void *, int32_t)>(0x6b1756);
    CompareMember(ctx, 50, [&](Rng &rng, MadeTool &tool) {
        FakeModel *const model = &W().model[rng.Below(kObjects)];
        model->count.Add();
        std::memcpy(static_cast<void *>(&tool->mHighlighted), &model, sizeof(model));
        const int32_t mode = rng.Chance(40) ? 6 : int32_t(rng.Below(12)) - 3;
        if (gSide) tool->SetHighlightDrawMode(mode);
        else original(tool.Get(), mode);
        tool.LogState();
    });
}
