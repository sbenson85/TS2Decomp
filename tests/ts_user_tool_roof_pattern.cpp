// Differential tests for the tool that gives the lot's roofs a pattern (src/ts/cTSUserToolRoofPattern.h, vtable 0xdeabbc) and
// its undo record (src/ts/cTSUserToolUndoableRoofPattern.h, vtables 0xdec374 +0 and 0xdec3e0 +4).
//
// Tools and records are built, called through their own tables and destroyed by their own side's code; the undo manager is a
// fake that makes records of the side that asks. The roofs remember their pattern; what is done to them, to the toolbar and
// to the materials is logged.
//
// Narrowings (docs/verification.md):
// 0x6bef68 narrowed: a record without changes in effect or taken back has none: 0x6bf02f sets the state with the first change
//   and 0x6bedb1 forgets both together. The original leaves the roofs alone in that state (0x6befca).
// 0x6ab0f8 narrowed: asking the variant for its value changes nothing, so once (0x6ab125) is as good as the original's twice
//   (0x6ab173).
#include "user_tool_made_fx.h"
#include "user_tool_record_fx.h"

#include "sg/DetailObject.h"
#include "ts/cTSUserToolRoofPattern.h"
#include "ts/cTSUserToolUndoableRoofPattern.h"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

using namespace madefx;

namespace {

using RoofTool = cTSUserToolRoofPattern;
using Record = cTSUserToolUndoableRoofPattern;

constexpr uint32_t kTrials = 2000;
constexpr int kToolSlots = 55;
constexpr uint32_t kNoPattern = 0xdeadbeef;

template <class T, size_t FaceOffset> const void *OwnVTable()
{
    static const T probe;
    const void *table;
    std::memcpy(&table, reinterpret_cast<const uint8_t *>(&probe) + FaceOffset, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {
    {"cTSUserToolRoofPattern", RoofTool::kVTable, &OwnVTable<RoofTool, 0>},
    {"cTSUserToolUndoableRoofPattern", Record::kVTable, &OwnVTable<Record, 0>},
    {"cTSUserToolUndoableRoofPattern+4", Record::kMessageVTable, &OwnVTable<Record, 4>},
};
REGISTER_VT_PAIRS(kPairs);

// ---- the lot, the catalogue, the materials and the toolbar ----

constexpr int kProducts = 4; // the catalogue ids 1 to 4
constexpr int kMaterials = 5;
const char *const kMaterialNames[kMaterials] = {"RoofTop", "RoofUnder", "RoofTrim", "RoofEdges", "RoofMaterialStrips"};

struct RoofWorld {
    Plain roofs, catalog, product[kProducts], materials, material[kMaterials], copy, displayList, strategy, toolbar, variant;
    char texture[kProducts][5][24]; // of the products' slots 8, 9, 11, 12 and 13
    bool mayUseBump[kProducts], hasBump[kProducts];
    bool noDisplayList, noStrategy, otherStrategy, noRecords;
    uint32_t pattern;      // the roofs'
    uint32_t variantValue; // what the tool is started with
    int32_t view;
    std::vector<Record *> pushed; // held by the undo manager
    uint64_t shown, missing, invalidated; // for RequireOccurred, over the whole test
};
RoofWorld gRoof;

void *(__cdecl *gOriginalCreate)();

int IndexOf(const Plain *product) { return int(product - gRoof.product); }
const char *TextureOf(const Plain *product, int which) { return gRoof.texture[IndexOf(product)][which]; }

void LogChanges(const Record *record)
{
    for (const Record::Change &change : record->mChanges) Log("  from %u to %u", change.mPreviousPattern, change.mPattern);
}

struct RoofTables {
    Table world, globals, undoManager, roofs, catalog, product, materials, material, copy, displayList, strategy, toolbar,
        variant;

    RoofTables() : world(T().worldDb), globals(T().globals), undoManager(T().undoManager)
    {
        world.On(36, [](Plain *, void *) -> void * { return &gRoof.roofs; });
        globals.On(16, [](Plain *, void *) -> void * { return &gRoof.catalog; });
        Refs(roofs)
            .On(16, [](Plain *, void *, uint32_t pattern) -> void {
                Log("roofs get pattern %u", pattern);
                gRoof.pattern = pattern;
            })
            .On(38, [](Plain *, void *) -> uint32_t { return gRoof.pattern; });
        catalog.On(67, [](Plain *, void *, uint32_t key, uint32_t orDefault) -> void * {
            Log("pattern %u of the catalogue, or default %u", key, orDefault & 0xff);
            const bool found = key >= 1 && key <= kProducts;
            ++(found ? gRoof.shown : gRoof.missing);
            return found ? &gRoof.product[key - 1] : nullptr;
        });
        product.On(8, [](Plain *self, void *) -> const char * { return TextureOf(self, 0); })
            .On(9, [](Plain *self, void *) -> const char * { return gRoof.hasBump[IndexOf(self)] ? TextureOf(self, 1) : nullptr; })
            .On(10, [](Plain *self, void *) -> uint32_t { return fuzz::DirtyBool(gRoof.mayUseBump[IndexOf(self)]); })
            .On(11, [](Plain *self, void *) -> const char * { return TextureOf(self, 2); })
            .On(12, [](Plain *self, void *) -> const char * { return TextureOf(self, 3); })
            .On(13, [](Plain *self, void *) -> const char * { return TextureOf(self, 4); });

        materials
            .On(19, [](Plain *, void *, const char *name) -> int32_t {
                for (int i = 0; i < kMaterials; ++i) {
                    if (std::strcmp(name, kMaterialNames[i]) == 0) return i + 70;
                }
                Die("material", name);
            })
            .On(23, [](Plain *, void *, Plain *material, uint32_t second) -> void {
                Log("materials get %s %u", Name(material).c_str(), second);
            })
            .On(33, [](Plain *, void *, void **out, int32_t index) -> void * {
                out[0] = const_cast<char *>(kMaterialNames[index - 70]);
                out[1] = &gRoof.material[index - 70];
                out[2] = out[3] = out[4] = &gRoof.materials;
                return out;
            });
        material.On(7, [](Plain *self, void *) -> void * {
            Log("copy of %s", Name(self).c_str());
            return &gRoof.copy;
        });
        copy.On(13, [](Plain *, void *, const char *name, const char *value) -> void { Log("  %s = %s", name, value); });

        displayList.On(42, [](Plain *, void *) -> void * { return gRoof.noStrategy ? nullptr : &gRoof.strategy; });
        Refs(strategy)
            .On(0, [](Plain *self, void *, uint32_t iid, void **out) -> uint32_t {
                if (iid != 0x2ca4c07d) Die("strategy interface", std::to_string(iid).c_str());
                if (gRoof.otherStrategy) return fuzz::DirtyBool(false);
                self->count.Add();
                *out = self;
                return fuzz::DirtyBool(true);
            })
            .On(6, [](Plain *, void *) -> void {
                ++gRoof.invalidated;
                Log("draw lists are stale");
            });

        toolbar.On(28, [](Plain *, void *) -> int32_t { return gRoof.view; })
            .On(29, [](Plain *, void *, int32_t view) -> void {
                Log("toolbar view %d", view);
                gRoof.view = view;
            });
        variant.On(78, [](Plain *, void *) -> void * { return &gRoof.variantValue; });

        undoManager
            .On(3, [](Plain *, void *, uint32_t classId, void **out) -> void {
                Log("record of class %#x for %s", classId, Name(*out).c_str());
                if (gRoof.noRecords) return;
                auto *const record = static_cast<Record *>(gSide ? Record::Create() : gOriginalCreate());
                record->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb); // as its Init does
                record->mRefCount = 1;
                *out = record;
            })
            .On(4, [](Plain *, void *, Record *record) -> void {
                Log("pushed a record with count %u", record->mRefCount);
                LogChanges(record);
                ++record->mRefCount;
                gRoof.pushed.push_back(record);
            });
    }
};

void ResetRoofs(Rng &rng)
{
    static RoofTables tables;
    W().worldDb.vt = tables.world.Slots();
    W().globals.vt = tables.globals.Slots();
    W().undoManager.vt = tables.undoManager.Slots();
    Place(gRoof.roofs, tables.roofs, "roofs");
    Place(gRoof.catalog, tables.catalog, "catalogue");
    Place(gRoof.materials, tables.materials, "materials");
    Place(gRoof.copy, tables.copy, "copy");
    Place(gRoof.displayList, tables.displayList, "displaylist");
    Place(gRoof.strategy, tables.strategy, "strategy");
    Place(gRoof.toolbar, tables.toolbar, "toolbar");
    Place(gRoof.variant, tables.variant, "variant");
    for (int i = 0; i < kMaterials; ++i) Place(gRoof.material[i], tables.material, "material", i);
    for (int i = 0; i < kProducts; ++i) {
        Place(gRoof.product[i], tables.product, "product", i);
        gRoof.mayUseBump[i] = rng.Chance(50);
        gRoof.hasBump[i] = rng.Chance(70);
        for (int which = 0; which < 5; ++which) {
            std::snprintf(gRoof.texture[i][which], sizeof(gRoof.texture[i][which]), "texture %d of %d", which, i);
        }
    }
    gRoof.noDisplayList = rng.Chance(15);
    gRoof.noStrategy = rng.Chance(15);
    gRoof.otherStrategy = rng.Chance(20);
    gRoof.noRecords = false;
    gRoof.pattern = rng.Below(kProducts + 2);
    gRoof.view = int32_t(rng.Below(5));
}
void LogRoofs() { Log("roofs have %u, the toolbar shows %d", gRoof.pattern, gRoof.view); }

void *__cdecl StandDisplayList() { return gRoof.noDisplayList ? nullptr : &gRoof.displayList; }

// The cells the code under test finds these through, for a test's length.
struct Services {
    Services()
    {
        gRoof.shown = gRoof.missing = gRoof.invalidated = 0;
        // So that it does not grow during a run, whose blocks are counted.
        gRoof.pushed.reserve(64);
    }
    recordfx::Cell world{0x10cc298, &gWorld.worldDb};
    recordfx::Cell materials{0x10f8fcc, &gRoof.materials};
    recordfx::Cell toolbar{0x10cc28c, &gRoof.toolbar};
    shape::StandIn displayList{0xaead80, &nGZSceneGraph::GetDetailObject, &StandDisplayList};
};
void CountOutcomes(difftest::Context &ctx)
{
    fuzz::RequireOccurred(ctx, "a pattern was shown", gRoof.shown, 100);
    fuzz::RequireOccurred(ctx, "the catalogue had no pattern", gRoof.missing, 50);
    fuzz::RequireOccurred(ctx, "the draw lists were made stale", gRoof.invalidated, 50);
}

// ---- the record ----

uint32_t AnyPattern(Rng &rng) { return rng.Below(kProducts + 2); }

void LogRecord(Record *record)
{
    Log("record tables %d %d", HasTable(record, 0, Record::kVTable), HasTable(record, 4, Record::kMessageVTable));
    Log("base %u %d %u %s %d %08x %u %u", record->mRefCount, record->mListenForMessages, record->cTSUserToolUndoable::mState,
        Name(record->mWorldDB).c_str(), record->mFlag, Bits(record->mValueToFloor), record->mActionType, record->mSubType);
    Log("state %u, %zu changes", record->mState, record->mChanges.size());
    LogChanges(record);
}

struct MadeRecord : Made<Record> {
    explicit MadeRecord(difftest::Context &ctx) : Made(ctx, 0x6bed05, 0x6bed32)
    {
        Get()->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb);
    }
};

// Some patterns set, then the record's slots in this order.
void CompareRecordSlots(difftest::Context &ctx, const std::vector<int> &slots)
{
    const Services services;
    CompareSeeded(ctx, 500, kTrials, [&](Rng &rng) {
        ResetRoofs(rng);
        MadeRecord record(ctx);
        for (uint32_t n = rng.Below(4); n; --n) {
            Log("set %d", record.Slot<bool>(25, AnyPattern(rng)));
        }
        LogRecord(record.Get());
        for (const int slot : slots) {
            Log("slot %d answers %u", slot, record.Slot<uint32_t>(slot));
            LogRecord(record.Get());
            LogRoofs();
        }
    });
    CountOutcomes(ctx);
}

// ---- the tool ----

struct MadeTool : Made<RoofTool> {
    MadeTool(difftest::Context &ctx, Rng &rng) : Made(ctx, 0x6ab01e, 0x6ab058)
    {
        ResetRoofs(rng);
        Get()->mUndoManager = reinterpret_cast<cITSUserToolUndoManager *>(&W().undoManager);
    }
    ~MadeTool()
    {
        for (Record *const record : gRoof.pushed) record->Release();
        gRoof.pushed.clear();
    }
    void LogState()
    {
        Log("tool: saved view %d", Get()->mSavedView);
        if (Get()->mRecord) LogRecord(Get()->mRecord.Get());
        LogRoofs();
    }
};

// The base's own Init is not under test: it finds the undo manager.
bool __fastcall StandInit(cTSUserToolBuyBuild *self, void *, uint32_t a1)
{
    Log("base init with %s", Name(reinterpret_cast<const void *>(a1)).c_str());
    self->mUndoManager = reinterpret_cast<cITSUserToolUndoManager *>(&W().undoManager);
    return false;
}
struct InitStand {
    static void *Ours()
    {
        static const cTSUserToolBuyBuild probe;
        void **table;
        std::memcpy(&table, &probe, sizeof(table));
        return shape::VirtualMemberCode(&cTSUserToolBuyBuild::Init, table);
    }
    shape::StandIn init{0x78e15f, Ours(), &StandInit};
};

enum Step { kInit = 4, kShutdown = 5, kClassId = 15, kDeactivate = 49 };

void Run(MadeTool &tool, Rng &rng, Step step)
{
    Log("step %d", step);
    const uint32_t word = rng.Next();
    switch (step) {
    case kInit:
        gRoof.noRecords = rng.Chance(10);
        gRoof.variantValue = rng.Chance(20) ? kNoPattern : AnyPattern(rng);
        Log("answers %d", tool.Slot<bool>(kInit, static_cast<void *>(&gRoof.variant)));
        break;
    case kShutdown: {
        if (word & 2) gRoof.view = 3;
        // The undo manager may hold the record too: it is shut down all the same.
        Record *const held = (word & 1) ? tool->mRecord.Get() : nullptr;
        if (held) held->AddRef();
        Log("answers %d", tool.Slot<bool>(kShutdown));
        if (held) {
            LogRecord(held);
            held->Release();
        }
        break;
    }
    case kClassId: Log("answers %#x", tool.Slot<uint32_t>(kClassId)); break;
    case kDeactivate:
        // The record in hand is a fresh one; a tool that puts something on it finds it taken back.
        if (tool->mRecord && (word & 1)) Log("set %d", tool->mRecord->SetPattern(AnyPattern(rng)));
        tool.Slot<void>(kDeactivate);
        break;
    }
    tool.LogState();
}
void CompareStep(difftest::Context &ctx, Step step)
{
    static constexpr Step kSteps[] = {kInit, kInit, kInit, kShutdown, kDeactivate};
    const Services services;
    const InitStand stand;
    gOriginalCreate = ctx.Original<void *(__cdecl *)()>(0x6bed71);
    uint64_t withRecord = 0, withoutRecord = 0;
    CompareSeeded(ctx, 500, kTrials, [&](Rng &rng) {
        const difftest::AllocationCounter allocations;
        {
            MadeTool tool(ctx, rng);
            for (uint32_t n = rng.Below(4); n; --n) Run(tool, rng, rng.Pick(kSteps));
            ++(tool->mRecord ? withRecord : withoutRecord);
            Run(tool, rng, step);
            for (uint32_t n = rng.Below(3); n; --n) Run(tool, rng, rng.Pick(kSteps));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
    CountOutcomes(ctx);
    fuzz::RequireOccurred(ctx, "the tool had a record", withRecord, 100);
    fuzz::RequireOccurred(ctx, "the tool had no record", withoutRecord, 100);
}

// Destroys a new object through its table with each flag; bit 0 alone says whether the block goes.
template <class T, class Prepare>
void CompareDeleting(difftest::Context &ctx, uint32_t create, int slot, uint32_t baseTable, Prepare prepare)
{
    const Services services;
    const auto original = ctx.Original<void *(__cdecl *)()>(create);
    CompareSides(ctx, 4, 300, [&](Rng &rng) {
        const difftest::AllocationCounter allocations;
        void *const block = gSide ? T::Create() : original();
        prepare(static_cast<T *>(block), rng);
        const uint32_t flags = rng.Below(4);
        void **const table = *static_cast<void ***>(block);
        void *const result = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[slot])(block, flags);
        Log("flags %u returns the block %d", flags, result == block);
        if (!(flags & 1)) {
            Log("base table %d", HasTable(block, 0, baseTable));
            ::operator delete(block, sizeof(T));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}

} // namespace

// ==== the record ====

DIFF_TEST(RoofPatternRecord_Constructor, 0x6bed05)
{
    CompareSides(ctx, 1, 4, [&](Rng &rng) {
        ResetRoofs(rng);
        MadeRecord record(ctx);
        LogRecord(record.Get());
    });
}
DIFF_TEST(RoofPatternRecord_Create, 0x6bed71)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x6bed71);
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const difftest::AllocationCounter allocations;
        void *const made = gSide ? Record::Create() : create();
        LogRecord(static_cast<Record *>(made));
        Log("holds %llu", static_cast<unsigned long long>(allocations.Blocks()));
        void **const table = *static_cast<void ***>(made);
        reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[18])(made, 1);
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(RoofPatternRecord_Destructor, 0x6bed32)
{
    const Services services;
    CompareSeeded(ctx, 5, 300, [&](Rng &rng) {
        ResetRoofs(rng);
        const difftest::AllocationCounter allocations;
        {
            MadeRecord record(ctx);
            for (uint32_t n = rng.Below(3); n; --n) record.Slot<bool>(25, AnyPattern(rng));
            Log("%zu changes", record->mChanges.size());
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(RoofPatternRecord_DeletingDestructor, 0x6bed52)
{
    CompareDeleting<Record>(ctx, 0x6bed71, 18, cTSUserToolUndoable::kVTable,
                            [](Record *record, Rng &rng) { record->mChanges.resize(rng.Below(3)); });
}
// Its list grows through the library code at 0x23a761.
DIFF_TEST(RoofPatternRecord_SetPattern, 0x6bf02f) { CompareRecordSlots(ctx, {}); }
// Slots 21 and 22 are one function in the game, two here.
DIFF_TEST(RoofPatternRecord_UndoAndRedo, 0x6beda9) { CompareRecordSlots(ctx, {21, 22, 21}); }
DIFF_TEST(RoofPatternRecord_CommitSelf, 0x6bedb1) { CompareRecordSlots(ctx, {23, 21, 23}); }

DIFF_TEST(RoofPatternRecord_ReverseAll, 0x6bef68)
{
    const Services services;
    const auto original = ctx.Original<void(__thiscall *)(Record *)>(0x6bef68);
    CompareSeeded(ctx, 500, kTrials, [&](Rng &rng) {
        ResetRoofs(rng);
        MadeRecord record(ctx);
        for (int round = 0; round < 3; ++round) {
            for (uint32_t n = rng.Below(3); n; --n) record.Slot<bool>(25, AnyPattern(rng));
            if (gSide) record->ReverseAll();
            else original(record.Get());
            LogRecord(record.Get());
            LogRoofs();
        }
    });
    CountOutcomes(ctx);
}
DIFF_TEST(RoofPatternRecord_ShowPattern, 0x6bee50)
{
    const Services services;
    const auto original = ctx.Original<bool(__thiscall *)(void *, uint32_t)>(0x6bee50);
    CompareSeeded(ctx, 40, kTrials, [&](Rng &rng) {
        ResetRoofs(rng);
        const uint32_t pattern = AnyPattern(rng);
        Log("answers %d", gSide ? Record::ShowPattern(pattern) : original(nullptr, pattern));
    });
    CountOutcomes(ctx);
}
DIFF_TEST(RoofPatternRecord_ReplaceTextures, 0x6bedcc)
{
    const Services services;
    const auto original =
        ctx.Original<void(__thiscall *)(void *, const char *, const char *, const char *, uint32_t)>(0x6bedcc);
    CompareSeeded(ctx, 30, kTrials, [&](Rng &rng) {
        ResetRoofs(rng);
        const char *const material = rng.Pick(kMaterialNames);
        const char *const texture = gRoof.texture[rng.Below(kProducts)][0];
        const char *const bump = rng.Chance(60) ? gRoof.texture[rng.Below(kProducts)][1] : nullptr;
        const bool enabled = rng.Chance(50);
        // The upper bytes of the word on the stack mean nothing.
        const uint32_t word = fuzz::DirtyBool(enabled);
        if (gSide) Record::ReplaceTextures(material, texture, bump, enabled);
        else original(nullptr, material, texture, bump, word);
    });
}

// ==== the tool ====

DIFF_TEST(RoofPatternTool_Constructor, 0x6ab01e)
{
    CompareSides(ctx, 1, 4, [&](Rng &rng) {
        MadeTool tool(ctx, rng);
        Log("table %d", HasTable(tool.Get(), 0, RoofTool::kVTable));
        Log("fields %s", Words(&tool->mRecord, 2).c_str());
        Log("base %u %d %d %u", tool->mRefCount, tool->mLastMouseX, tool->mLastMouseY, tool->mAptDoorObjectId);
    });
}
DIFF_TEST(RoofPatternTool_Create, 0x6ab0c0)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x6ab0c0);
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const difftest::AllocationCounter allocations;
        void *const made = gSide ? RoofTool::Create() : create();
        auto *const tool = static_cast<RoofTool *>(made);
        Log("table %d count %u fields %s", HasTable(made, 0, RoofTool::kVTable), tool->mRefCount,
            Words(&tool->mRecord, 2).c_str());
        Log("holds %llu", static_cast<unsigned long long>(allocations.Blocks()));
        void **const table = *static_cast<void ***>(made);
        reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[16])(made, 1);
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
// The destructors, with a record held here and by the undo manager.
DIFF_TEST(RoofPatternTool_Destructor, 0x6ab058)
{
    const Services services;
    const InitStand stand;
    gOriginalCreate = ctx.Original<void *(__cdecl *)()>(0x6bed71);
    CompareSeeded(ctx, 20, 300, [&](Rng &rng) {
        const difftest::AllocationCounter allocations;
        {
            MadeTool tool(ctx, rng);
            if (rng.Chance(70)) Run(tool, rng, kInit);
            if (tool->mRecord && rng.Chance(50)) {
                ++tool->mRecord->mRefCount;
                gRoof.pushed.push_back(tool->mRecord.Get());
            }
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(RoofPatternTool_DeletingDestructor, 0x6ab094)
{
    const auto createRecord = ctx.Original<void *(__cdecl *)()>(0x6bed71);
    CompareDeleting<RoofTool>(ctx, 0x6ab0c0, 16, cTSUserToolBase::kVTable, [&](RoofTool *tool, Rng &rng) {
        if (rng.Chance(60)) tool->mRecord = static_cast<Record *>(gSide ? Record::Create() : createRecord());
    });
}
DIFF_TEST(RoofPatternTool_Init, 0x6ab0f8) { CompareStep(ctx, kInit); }
DIFF_TEST(RoofPatternTool_Shutdown, 0x6ab1cb) { CompareStep(ctx, kShutdown); }
DIFF_TEST(RoofPatternTool_ClassId, 0x6ab0f2) { CompareStep(ctx, kClassId); }
DIFF_TEST(RoofPatternTool_OnDeactivateTool, 0x6ab0b3) { CompareStep(ctx, kDeactivate); }

// Init pushes the record through the table: a tool derived from this one may change it.
DIFF_TEST(RoofPatternTool_Dispatch, 0x6ab0f8)
{
    const Services services;
    const InitStand stand;
    gOriginalCreate = ctx.Original<void *(__cdecl *)()>(0x6bed71);
    CompareSeeded(ctx, 50, 500, [&](Rng &rng) {
        MadeTool tool(ctx, rng);
        tool.Replace(53, kToolSlots, [](void *, void *, Record *record) -> void { Log("pushes count %u", record->mRefCount); });
        Run(tool, rng, kInit);
    });
}
