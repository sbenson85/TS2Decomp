// Differential tests for the tool that builds walls (src/ts/cTSUserToolWall.h, vtable 0xde9cb8).
//
// Tools are built, called through their own tables and destroyed by their own side's code, a few steps in a row, among the
// walls of tests/wall_placement_fx.h. The rules for walls run for real over that world. The undo manager is a fake that
// makes the original's records and logs those pushed (tests/user_tool_lay_fx.h).
//
// Narrowings (docs/verification.md):
// 0x691b64 narrowed (and the slots that preview: 0x6921e6, 0x69232c, 0x6926ae): the three records are there or none is;
//   0x691df0 calls through the ground's unchecked. Init makes them together and Shutdown lets go of them together.
#include "user_tool_lay_fx.h"
#include "wall_placement_fx.h"

#include "ts/cTSUserToolWall.h"

#include <cstdint>
#include <cstring>

using namespace wallfx;
using layfx::Arguments;
using layfx::gArguments;
using madefx::CompareSeeded;
using madefx::HasTable;

namespace {

using WallTool = cTSUserToolWall;
using fx::Vector3;

constexpr uint32_t kTrials = 2500;
constexpr int kToolSlots = 63;

const void *OwnVTable()
{
    static const WallTool probe;
    const void *table;
    std::memcpy(&table, &probe, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {{"cTSUserToolWall", WallTool::kVTable, &OwnVTable}};
REGISTER_VT_PAIRS(kPairs);

// ---- the world ----

struct ToolWorld {
    Plain effect, fences;     // the cursor's effect; the graph of walls with a pattern
    uint32_t variant[kParts]; // of each wall part
    uint32_t dividing;        // bit: the part's fence divides rooms
    uint64_t built, demolished, refused, tooExpensive, sectionSounds, removedSounds;
};
ToolWorld gToolWorld;

constexpr uint32_t kDemolishSound = 0x5a5b01, kRemovedSound = 0x5a5b02, kBuildSound = 0x5a5b03, kDoneSound = 0x5a5b04,
                   kSectionSound = 0x5a5b05;

struct ToolTables {
    Table database = WallT().database, catalog = WallT().catalog, walling = WallT().walling, effect, fences;
    Table sound = T().sound;

    ToolTables()
    {
        WallT()
            .part.On(23, [](Product *self, void *) -> uint32_t { return uint32_t(self - gWalls.part); })
            .On(41, [](Product *self, void *) -> uint32_t { return gToolWorld.variant[self - gWalls.part]; });
        WallT().fence.On(11, [](Product::Face *self, void *) -> bool {
            return Bit(gToolWorld.dividing, uint32_t(self->of - gWalls.part));
        });
        catalog.On(18, [](Plain *, void *, uint32_t id) -> void * { return PartOf(id) == &gWalls.part[id % kParts] ? PartOf(id) : nullptr; });
        walling.On(40, [](Plain *, void *, int32_t kind) -> void * {
            if (kind == 7) return &gToolWorld.fences;
            if (kind != 8) Die("wall graph", std::to_string(kind).c_str());
            return gWalls.noDeckGraph ? nullptr : &F().graph;
        });
        fences.On(10, [](Plain *, void *, const float *at) -> void * {
            const uint32_t hash = PointHash(at);
            return hash % 4 ? &W().vertex[hash % kVertices] : nullptr;
        });
        Refs(effect)
            .On(4, [](Plain *, void *, uint32_t how) -> void { Log("cursor stops %u", how); })
            .On(5, [](Plain *, void *) -> uint32_t { return 0; })
            .On(7, [](Plain *, void *, uint32_t on) -> void { Log("cursor suspended %u", on & 0xff); })
            .On(8, [](Plain *, void *, uint32_t on) -> void { Log("cursor hidden %u", on & 0xff); });
        sound.On(11, [](Plain *, void *, uint32_t channel, uint32_t key, uint32_t a, uint32_t b, uint32_t c) -> void {
            gToolWorld.sectionSounds += key == kSectionSound;
            gToolWorld.removedSounds += key == kRemovedSound;
            Log("sound %u %#x %u %u %u", channel, key, a, b, c);
        });
    }
};

const void *Key(uint32_t key) { return reinterpret_cast<const void *>(uintptr_t(key)); }

struct ToolServices {
    WallServices walls;
    layfx::BaseInitStand init;
    Cell demolish{0x10de638, Key(kDemolishSound)}, removed{0x10de63c, Key(kRemovedSound)}, build{0x10de640, Key(kBuildSound)},
        done{0x10de644, Key(kDoneSound)}, section{0x10de648, Key(kSectionSound)};
    ToolServices() { layfx::L().pushed.reserve(64); }

    void Reset(Rng &rng)
    {
        walls.Reset(rng);
        static ToolTables tables;
        W().worldDb.vt = tables.database.Slots();
        W().sound.vt = tables.sound.Slots();
        W().window.vt = layfx::LotT().window.Slots();
        W().undoManager.vt = layfx::UndoManagerTable().Slots();
        F().catalog.vt = tables.catalog.Slots();
        F().walling.vt = tables.walling.Slots();
        Place(gToolWorld.effect, tables.effect, "cursor");
        Place(gToolWorld.fences, tables.fences, "fencegraph");
        for (uint32_t &variant : gToolWorld.variant) variant = rng.Below(9) % 5;
        gToolWorld.dividing = rng.Next();
        for (int i = 0; i < kVertices; ++i) {
            for (int c = 0; c < 2; ++c) W().vertex[i].position[c] = float(4 + rng.Below(4));
        }
        W().funds = rng.Chance(25) ? int32_t(rng.Below(300)) : 100000;
        if (rng.Chance(70)) W().inWorld = ~0u;
        layfx::ResetArguments(rng);
    }
};

// ---- the tool ----

struct MadeTool : layfx::MadeLotTool<WallTool> {
    explicit MadeTool(difftest::Context &ctx, bool withEffect = false) : MadeLotTool(ctx, 0x691995, 0x691a53)
    {
        Replace(19, kToolSlots,
                [](void *, void *, const void *text, const float *at, uint32_t duration, int32_t style, const char *title,
                   uint32_t icon) -> void {
                    Log("tooltip %s at %s: %#x %d %s %u", Name(text).c_str(), Words(at, 3).c_str(), duration, style,
                        Name(title).c_str(), icon);
                });
        Replace(24, kToolSlots, [](void *, void *, const char *name, const Vector3 *at) -> void {
            Log("effect %s at %s", name, Words(at, 3).c_str());
        });
        Replace(26, kToolSlots, [](void *, void *, const Vector3 *at, cITSVisualEffect *effect) -> void {
            Log("%s at %s", Name(effect).c_str(), Words(at, 3).c_str());
        });
        Replace(28, kToolSlots, [](void *self, void *, const char *name, cITSVisualEffect **slot) -> void {
            Log("cursor becomes %s in its own place %d", name, slot == &static_cast<WallTool *>(self)->mCursorEffect);
        });
        Replace(54, kToolSlots, [](void *, void *, bool atCenter) -> void {
            ++gToolWorld.tooExpensive;
            Log("error tooltip %d", atCenter);
        });
        if (withEffect) {
            gToolWorld.effect.count.Add();
            Get()->mCursorEffect = reinterpret_cast<cITSVisualEffect *>(&gToolWorld.effect);
        }
    }
    void LogState()
    {
        WallTool *const tool = Get();
        Log("tool: wall %u mode %d build %d last %d, can build %d, too expensive %d, octagon %d facing %d", tool->mWallId,
            tool->mMode, tool->mBuildMode, tool->mLastMode, tool->mCanBuild, tool->mTooExpensive, tool->mOctagonSize,
            tool->mOctagonFacing);
        Log("effects %s %s %s %s", tool->mCreateEffect.ToChar(), tool->mDemolishEffect.ToChar(),
            tool->mCreateActiveEffect.ToChar(), tool->mDemolishActiveEffect.ToChar());
        Log("base %d %d %d %d", tool->mCursorOnLot, tool->mHasValidPos, tool->mLockFloorLevel, tool->mUnidentified4C);
        if (!tool->mWalls) return;
        Log("records held %u %u %u times", tool->mWalls->mRefCount, tool->mGround->mRefCount, tool->mAwnings->mRefCount);
        layfx::LogWalls(tool->mWalls.Get());
        layfx::LogElevationRecord(tool->mGround.Get());
        layfx::LogAwnings(tool->mAwnings.Get());
    }
    // The start and the last place, which the constructor leaves as they were.
    void LogPlaces() { Log("from %s, last %s", Words(&Get()->mStart, 3).c_str(), Words(&Get()->mLast, 3).c_str()); }
};

enum Step { kInit = 4, kShutdown = 5, kMessage = 10, kCommand = 11, kClassId = 15, kDeactivate = 49, kSlot50 = 50, kMove = 55,
            kPress = 56, kRelease = 57, kDrag = 58 };

GroundCursorPos AnyPlace(Rng &rng, const WallTool &tool)
{
    if (rng.Chance(15)) return {tool.mLast.x + 0.25f, tool.mLast.y + 0.25f, tool.mLast.level}; // the same corner
    // Mostly on the start's level: the picker keeps to it.
    const int32_t level = rng.Chance(85) ? tool.mStart.level : int32_t(rng.Below(3)) - 1;
    return {rng.Quarter(4, 16), rng.Quarter(4, 16), level};
}

// The last preview moved a corner of the ground too.
void RaiseGround(WallTool &tool, Rng &rng)
{
    const layfx::Tile corner{4 + int32_t(rng.Below(4)), 4 + int32_t(rng.Below(4)), 0, 0};
    tool.mGround->ChangeElevation(&corner, rng.Quarter(0, 8), int32_t(rng.Below(3)) * 10);
}
// The records are told before they are let go of: another that holds one sees it.
void ShutDown(MadeTool &tool)
{
    const cRZAutoRefCount<cTSUserToolUndoable> records[] = {
        cRZAutoRefCount<cTSUserToolUndoable>(tool->mWalls.Get()), cRZAutoRefCount<cTSUserToolUndoable>(tool->mGround.Get()),
        cRZAutoRefCount<cTSUserToolUndoable>(tool->mAwnings.Get())};
    Log("answers %d", tool.Slot<bool>(kShutdown));
    for (const auto &record : records) {
        if (record) Log("a record in state %u, held %u times", record->mState, record->mRefCount);
    }
}

// One of the tool's slots, as the game calls it.
void Run(MadeTool &tool, Rng &rng, Step step)
{
    Log("step %d", step);
    const uint32_t word = rng.Next();
    GroundCursorPos position = AnyPlace(rng, *tool.Get());
    layfx::ResetArguments(rng);
    if (tool->mGround && rng.Chance(25)) RaiseGround(*tool.Get(), rng);
    switch (step) {
    case kInit:
        gArguments.number = rng.Below(uint32_t(kParts) + 1);
        Log("answers %d", tool.Slot<bool>(kInit, &gArguments.variant));
        break;
    case kShutdown: ShutDown(tool); break;
    case kMessage: {
        static constexpr uint32_t kTypes[] = {0x314798ac, 0x714798ee, 0x51462721, 0x9146274c, 0x9146274c,
                                              0xacb3a629, 0xacb3a629, 0x8ca297e2, 0x12345678};
        gArguments.type = rng.Pick(kTypes);
        const bool none = rng.Chance(5), handled = rng.Chance(10);
        const uint32_t second = (word & ~0xffu) | (handled ? 1u + word % 255 : 0u);
        tool->mButtonDown = rng.Chance(50);
        Log("message %#x %d %d answers %u", gArguments.type, none, handled,
            tool.Slot<uint32_t>(kMessage, none ? nullptr : &gArguments.message, second) & 0xff);
        break;
    }
    case kCommand:
        tool->mButtonDown = rng.Chance(30);
        tool.Slot<void>(kCommand, (word << 16) | rng.Below(8));
        break;
    case kClassId: Log("answers %#x", tool.Slot<uint32_t>(kClassId)); break;
    case kDeactivate:
        tool->mCursorOnLot = uint8_t(word & 1);
        tool.Slot<void>(kDeactivate);
        break;
    case kSlot50: tool.Slot<void>(kSlot50); break;
    case kRelease:
        tool->mUnidentified4C = rng.Chance(10);
        if (tool->mWalls) {
            if (!tool->mCanBuild) ++gToolWorld.refused;
            else ++(tool->mLastMode == WallTool::kDemolish ? gToolWorld.demolished : gToolWorld.built);
        }
        tool.Slot<void>(kRelease, &position);
        break;
    case kDrag:
        tool->mUnidentified4C = rng.Chance(10);
        tool.Slot<void>(kDrag, &position);
        break;
    case kMove:
    case kPress: tool.Slot<void>(step, &position); break;
    }
    tool.LogState();
    tool.LogPlaces();
}
Step AnyStep(Rng &rng)
{
    static constexpr Step kSteps[] = {kInit, kShutdown, kMessage, kMessage, kCommand, kCommand, kDeactivate, kSlot50,
                                      kMove, kPress,    kPress,   kDrag,    kDrag,    kDrag,    kRelease,    kRelease};
    return rng.Pick(kSteps);
}
// Has it as it is once it was started and the mouse has been somewhere.
void Start(MadeTool &tool, Rng &rng)
{
    tool->mStart = AnyVertex(rng);
    tool->mLast = rng.Chance(50) ? LayerVertex{} : AnyVertex(rng);
    if (rng.Chance(90)) Run(tool, rng, kInit);
}
// The step after a few others, and a few more after it.
void CompareStep(difftest::Context &ctx, Step step, size_t outcomes)
{
    ToolServices services;
    ToolWorld &world = gToolWorld;
    world.built = world.demolished = world.refused = world.tooExpensive = world.sectionSounds = world.removedSounds = 0;
    uint64_t withRecords = 0, withoutRecords = 0;
    CompareSeeded(ctx, outcomes, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        const Kinds kinds;
        const difftest::AllocationCounter allocations;
        {
            MadeTool tool(ctx, rng.Chance(50));
            Start(tool, rng);
            for (uint32_t n = rng.Below(5); n; --n) Run(tool, rng, AnyStep(rng));
            if (rng.Chance(30)) { // as a player does
                if (rng.Chance(50)) tool->mMode = WallTool::kDemolish;
                for (const Step before : {kPress, kDrag, kDrag, kRelease}) Run(tool, rng, before);
            }
            ++(tool->mWalls ? withRecords : withoutRecords);
            Run(tool, rng, step);
            for (uint32_t n = rng.Below(3); n; --n) Run(tool, rng, AnyStep(rng));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
    fuzz::RequireOccurred(ctx, "the tool had records", withRecords, 100);
    fuzz::RequireOccurred(ctx, "the tool had none", withoutRecords, 100);
    fuzz::RequireOccurred(ctx, "a wall was built", world.built, 50);
    fuzz::RequireOccurred(ctx, "a wall was demolished", world.demolished, 20);
    fuzz::RequireOccurred(ctx, "a wall was refused", world.refused, 50);
    fuzz::RequireOccurred(ctx, "a wall was too expensive", world.tooExpensive, 5);
    fuzz::RequireOccurred(ctx, "a section was built", world.sectionSounds, 100);
    fuzz::RequireOccurred(ctx, "a section to take down was found", world.removedSounds, 20);
}

} // namespace

DIFF_TEST(WallTool_Constructor, 0x691995)
{
    ToolServices services;
    CompareSides(ctx, 1, 4, [&](Rng &rng) {
        services.Reset(rng);
        MadeTool tool(ctx);
        Log("records %s", Words(&tool->mWalls, 3).c_str());
        tool.LogState();
        tool.LogPlaces();
        Log("base %u %d %d %u %s", tool->mRefCount, tool->mLastMouseX, tool->mLastMouseY, tool->mAptDoorObjectId,
            Name(tool->mCursorEffect).c_str());
    });
}
DIFF_TEST(WallTool_Create, 0x691f0a)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x691f0a);
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const difftest::AllocationCounter allocations;
        void *const made = gSide ? WallTool::Create() : create();
        auto *const tool = static_cast<WallTool *>(made);
        Log("table %d count %u records %s mode %d octagon %d", HasTable(made, 0, WallTool::kVTable), tool->mRefCount,
            Words(&tool->mWalls, 3).c_str(), tool->mMode, tool->mOctagonSize);
        Log("holds %llu", static_cast<unsigned long long>(allocations.Blocks()));
        void **const table = *static_cast<void ***>(made);
        reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[16])(made, 1);
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
// The destructors, with records that others may hold too.
DIFF_TEST(WallTool_Destructor, 0x691a53)
{
    ToolServices services;
    CompareSeeded(ctx, 20, 300, [&](Rng &rng) {
        services.Reset(rng);
        const Kinds kinds;
        const difftest::AllocationCounter allocations;
        {
            MadeTool tool(ctx, rng.Chance(50));
            if (rng.Chance(70)) Run(tool, rng, kInit);
            if (tool->mWalls && rng.Chance(50)) {
                tool->mWalls->AddRef();
                layfx::L().pushed.push_back(tool->mWalls.Get());
            }
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(WallTool_DeletingDestructor, 0x691b00)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x691f0a);
    ToolServices services;
    CompareSeeded(ctx, 4, 300, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        void *const block = gSide ? WallTool::Create() : create();
        if (rng.Chance(60)) {
            static_cast<WallTool *>(block)->mGround = static_cast<GroundRecord *>(layfx::NewRecord(GroundRecord::kClassId));
            static_cast<WallTool *>(block)->mCreateEffect.FromChar("a name too long for the string's own few characters");
        }
        // Slot 16; bit 0 alone says whether the block goes.
        const uint32_t flags = rng.Below(4);
        void **const table = *static_cast<void ***>(block);
        void *const result = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[16])(block, flags);
        Log("flags %u returns the block %d", flags, result == block);
        if (!(flags & 1)) {
            Log("base table %d", HasTable(block, 0, cTSUserToolBase::kVTable));
            ::operator delete(block, sizeof(WallTool));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(WallTool_Init, 0x691f45) { CompareStep(ctx, kInit, 1500); }
DIFF_TEST(WallTool_Shutdown, 0x692aae) { CompareStep(ctx, kShutdown, 1500); }
DIFF_TEST(WallTool_Message, 0x692097) { CompareStep(ctx, kMessage, 1500); }
DIFF_TEST(WallTool_Command, 0x692b00) { CompareStep(ctx, kCommand, 1500); }
DIFF_TEST(WallTool_ClassId, 0x691f3f) { CompareStep(ctx, kClassId, 1500); }
DIFF_TEST(WallTool_OnDeactivateTool, 0x691e3c) { CompareStep(ctx, kDeactivate, 1500); }
DIFF_TEST(WallTool_Slot50, 0x691b22) { CompareStep(ctx, kSlot50, 1500); }
DIFF_TEST(WallTool_Move, 0x6925e0) { CompareStep(ctx, kMove, 1500); }
DIFF_TEST(WallTool_Press, 0x6921e6) { CompareStep(ctx, kPress, 1500); }
DIFF_TEST(WallTool_Release, 0x6926ae) { CompareStep(ctx, kRelease, 1500); }
DIFF_TEST(WallTool_Drag, 0x69232c) { CompareStep(ctx, kDrag, 1500); }

DIFF_TEST(WallTool_Preview, 0x691b64)
{
    ToolServices services;
    const auto original = Original(ctx, 0x691b64, &WallTool::Preview);
    CompareSeeded(ctx, 1500, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        const Kinds kinds;
        MadeTool tool(ctx);
        Start(tool, rng);
        if (!tool->mWalls) Run(tool, rng, kInit); // see the narrowings
        tool->mMode = WallTool::Mode(rng.Below(5));
        tool->mLastMode = WallTool::Mode(rng.Below(5));
        tool->mOctagonSize = 3 + int32_t(rng.Below(4));
        tool->mOctagonFacing = 2 * int32_t(rng.Below(4));
        const LayerVertex position{rng.Quarter(4, 16), rng.Quarter(4, 16), tool->mStart.level};
        const bool lastMode = rng.Chance(30);
        if (gSide) tool->Preview(&position, lastMode);
        else original(tool.Get(), &position, lastMode);
        tool.LogState();
    });
}
DIFF_TEST(WallTool_ChooseEffects, 0x69298e)
{
    ToolServices services;
    const auto original = Original(ctx, 0x69298e, &WallTool::ChooseEffects);
    CompareSeeded(ctx, 4, 500, [&](Rng &rng) {
        services.Reset(rng);
        const Kinds kinds;
        MadeTool tool(ctx);
        for (int n = 0; n < 2; ++n) {
            const uint32_t wallId = AnyWallId(rng);
            if (gSide) tool->ChooseEffects(wallId);
            else original(tool.Get(), wallId);
            tool.LogState();
        }
    });
}
DIFF_TEST(WallTool_ShapeOf, 0x692967)
{
    // A member that does not use its this.
    const auto original = ctx.Original<wallplacement::WallShape(__thiscall *)(void *, WallTool::Mode)>(0x692967);
    for (int mode = -1; mode < 8; ++mode) {
        ++ctx.cases;
        const auto each = WallTool::Mode(mode);
        if (original(nullptr, each) != WallTool::ShapeOf(each)) ctx.Fail("mode %d", mode);
    }
}
DIFF_TEST(WallTool_HasFenceAt, 0x691e77)
{
    ToolServices services;
    const auto original = Original(ctx, 0x691e77, &WallTool::HasFenceAt);
    uint64_t yes = 0, no = 0;
    CompareSeeded(ctx, 2, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        const Kinds kinds;
        const LayerVertex vertex = AnyVertex(rng);
        const bool answer = (gSide ? &WallTool::HasFenceAt : original)(&vertex);
        ++(answer ? yes : no);
        Log("answers %d", answer);
    });
    fuzz::RequireOccurred(ctx, "there was a fence", yes, 100);
    fuzz::RequireOccurred(ctx, "there was none", no, 100);
}
// The slots call each other through the table: a tool derived from this one may change them.
DIFF_TEST(WallTool_Dispatch, 0x692097)
{
    ToolServices services;
    CompareSeeded(ctx, 100, 500, [&](Rng &rng) {
        services.Reset(rng);
        const Kinds kinds;
        MadeTool tool(ctx, rng.Chance(50));
        tool.Replace(62, kToolSlots, [](void *, void *, uint32_t on) -> void { Log("locks the level %u", on & 0xff); });
        Start(tool, rng);
        tool.Replace(kPress, kToolSlots, [](void *, void *, const GroundCursorPos *at) -> void {
            Log("presses at %s", Words(at, 3).c_str());
        });
        tool.Replace(22, kToolSlots, [](void *, void *) -> void { Log("drops tooltips"); });
        tool.Replace(23, kToolSlots, [](void *, void *, uint32_t cursor) -> void { Log("cursor %u", cursor); });
        tool.Replace(53, kToolSlots, [](void *, void *, WallRecord *record) -> void { Log("pushes count %u", record->mRefCount); });
        tool.Replace(kSlot50, kToolSlots, [](void *, void *) -> void { Log("slot 50"); });
        for (const Step step : {kMessage, kMessage, kDrag, kRelease, kCommand, kMessage, kDeactivate}) Run(tool, rng, step);
    });
}
