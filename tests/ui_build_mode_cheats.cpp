// The build mode's cheats (src/ui/BuildModeCheats.h): the slots of the seven commands, what they do (0x774018, 0x773aa7,
// 0x773c89, 0x7738ac, 0x773e56) and their registration (0x7744da); and two slots of the cheats' base class that no other test
// has: 0x1d0a53 (the help) and 0x1d0a33 (the deleting destructor).
//
// Method: a command is made with the game's vtable for the original's side and is ours for the other. Everything they reach
// is a recording fake (drawfx): the toolbar, the undo manager and its records, the walls, the world, the awnings, the lot's
// objects with their multi-tile trackers, the arguments and the parser. The Execute tests run the whole of it, the helpers'
// own tests start further in. Real on both sides: the walk over a level's tiles, the message and the awning update it
// carries (what the server gets is read when it gets it). Stood in for on both sides, each with a test of its own:
// wallplacement::RemoveWalls (0x794d6c), worldcatalog::IsKind1Or3 and IsKind3 (0x7ef760, 0x7ef7b0),
// placementrules::CanMoveObject (0x7980b2), the object record's PickUpObject and DeleteObject (0x6b6878, 0x6b6909), the
// records' AddPreChild and AddMidChild (0x78ee25, 0x78ed5b) and the getter of the cheat system (0x1d0979).
//
// Compared: every call with its arguments, all references at the end, and what is thrown (the class and what it can be caught
// as).
//
// Not compared: the vertex RemoveWalls tells its end in (0x7740fb, 0x773b86, 0x773d68 pass one for all walls, ours a fresh
// one for each): RemoveWalls writes it before anything else (0x794d6c) and nobody reads it afterwards.
//
// Narrowings: 0x7741ed, 0x7741f3, 0x7741f9, 0x774205, 0x774210 and 0x774216 (the descriptions; each only loads its text):
// that there is one and that the help is it, not its words; and the text of the error that 0x77423f, 0x77427e, 0x7742bd,
// 0x774364 and 0x7743a3 throw. Ours are other sentences (DEVIATION(prose)). 0x7741ff is syntax alone and is compared.
// 0x7744da without a cheat system: the original leaks its commands, ours deletes them; no command is given to anyone.
#define NOMINMAX
#include "code_patch.h"
#include "command_parser.h" // RunGuarded
#include "difftest.h"
#include "fake_iface.h"
#include "fuzz_helpers.h"
#include "ts_services_fixture.h" // AllocatorScope
#include "vt_pairs.h"

#include "app/cTSWinCheatConsole.h"
#include "gz/cIGZMessage2Standard.h"
#include "ts/ObjectPlacementPermissions.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cTSUserToolUndoableObject.h"
#include "ui/BuildModeCheats.h"
#include "ui/cTSMainToolbar.h"
#include "world/WallPlacement.h"
#include "world/WorldCatalog.h"
#include "world/WorldMessageData.h"

#include <cstring>
#include <limits>
#include <random>
#include <string>

#define CHEATS(X)                                                                                                      \
    X(cMoveObjectsCheat, 0xdfb4b8)                                                                                     \
    X(cDeleteAllWallsCheat, 0xdfb540)                                                                                  \
    X(cDeleteAllFencesCheat, 0xdfb5ac)                                                                                 \
    X(cDeleteAllHalfwallsCheat, 0xdfb604)                                                                              \
    X(cDeleteAllAwningsCheat, 0xdfb678)                                                                                \
    X(cDeleteAllObjectsCheat, 0xdfb6d4)                                                                                \
    X(cIndividualRoofSlopeFactorCheat, 0xdfb750)

#define DECLARE(Class, Rva) extern "C" const OwnedVTable ts2_##Class##_vftable;
CHEATS(DECLARE)
#undef DECLARE
#pragma comment(linker, "/alternatename:_ts2_cMoveObjectsCheat_vftable=??_7cMoveObjectsCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cDeleteAllWallsCheat_vftable=??_7cDeleteAllWallsCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cDeleteAllFencesCheat_vftable=??_7cDeleteAllFencesCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cDeleteAllHalfwallsCheat_vftable=??_7cDeleteAllHalfwallsCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cDeleteAllAwningsCheat_vftable=??_7cDeleteAllAwningsCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cDeleteAllObjectsCheat_vftable=??_7cDeleteAllObjectsCheat@@6B@")
#pragma comment(linker,                                                                                                \
                "/alternatename:_ts2_cIndividualRoofSlopeFactorCheat_vftable=??_7cIndividualRoofSlopeFactorCheat@@6B@")

namespace {

using drawfx::Fake;
using drawfx::Note;
using drawfx::Ptr;
using drawfx::Ret;
using worldstructure::WallSegment;

const vtpair::Entry kVtPairs[] = {
#define PAIR(Class, Rva) {#Class, Rva, []() -> const void * { return &ts2_##Class##_vftable; }},
    CHEATS(PAIR)
#undef PAIR
};
REGISTER_VT_PAIRS(kVtPairs);

template <class Cheat> struct GameTable;
#define TABLE(Class, Rva)                                                                                              \
    template <> struct GameTable<Class> {                                                                              \
        static constexpr uint32_t kRva = Rva;                                                                          \
    };
CHEATS(TABLE)
#undef TABLE

FAKE_IFACE(kArguments, 12, {11, "PositionalExactly", "u"});
FAKE_IFACE(kParser, 32, {30, "EvalBool", "s", Ret::Byte}, {31, "EvalFloat", "s", Ret::Float});
FAKE_IFACE(kGameState, 6, {5, "GetModeId", ""});
FAKE_IFACE(kSimulation, 43, {42, "SetFlag41", "b"});
FAKE_IFACE(kToolbar, 60, {23, "PanelMode", ""}, {47, "GetUndoManager", ""}, {51, "SetTilesUnlocked", "b"},
           {59, "SetUnidentifiedB0", "f"});
FAKE_IFACE(kUndo, 5, {3, "CreateUndoable", "ua"}, {4, "PushAndDo", "a"});
FAKE_IFACE(kRecord, 25, {4, "Shutdown", ""});
FAKE_IFACE(kPartitions, 57, {50, "GetWallId", "W6"}, {55, "SegmentCount", ""}, {56, "GetSegment", "au"});
FAKE_IFACE(kWorldDB, 91, {31, "SetAwningPair", "W2W3"}, {59, "GetAwning", "W3"}, {81, "GetMinX", ""}, {82, "GetMinY", ""},
           {83, "GetMaxX", ""}, {84, "GetMaxY", ""}, {88, "GetMinLevel", ""}, {90, "GetLevelCount", ""});
FAKE_IFACE(kScene, 66, {65, "GetAwningManager", ""});
FAKE_IFACE(kAwnings, 10, {9, "UpdateLevel", "ua"});
FAKE_IFACE(kServer, 4, {3, "MessageSend", "a", Ret::Byte});
FAKE_IFACE(kGlobals, 27, {23, "GetGameStateController", ""}, {26, "GetObjectTable", ""});
FAKE_IFACE(kObjectTable, 32, {31, "GetObjectList", ""});
FAKE_IFACE(kObject, 99, {98, "ObjectKind", ""});
FAKE_IFACE(kTracker, 12, {6, "GetLeadHost", ""}, {11, "GetMainObject", ""});
FAKE_IFACE(kCheatSystem, 5, {4, "AddCommand", "a"});

constexpr uint32_t kFrameworkCell = 0x10c9378, kToolbarCell = 0x10cc28c, kSimulationCell = 0x10cc290,
                   kGameStateCell = 0x10cc2a8, kGlobalsCell = 0x10cc288, kSceneCell = 0x10cc458, kWorldCell = 0x10cc45c,
                   kPartitionsCell = 0x10cc2b0, kServerCell = 0x10f519c;
constexpr uint32_t kLotMode = 0x0bea28c2, kTrackerIid = 0x5a6216f6, kAwningRecord = 0x303ab8df;
constexpr unsigned kMaxSegments = 14, kMaxObjects = 10, kMaxLevels = 3, kSide = 3;

// Of the lot's objects: a node of the game's std::list.
struct Node {
    Node *next, *previous;
    Fake *object;
};

struct World {
    Fake arguments, parser, gameState, simulation, toolbar, undo, partitions, world, scene, awnings, server, globals, table,
        cheatSystem;
    Fake records[2 * kMaxSegments + 1], objects[kMaxObjects], trackers[kMaxObjects];
    std::string word;
    const char *words[1];
    uint32_t recordsMade, removals, inHand;
    WallSegment segments[kMaxSegments];
    uint32_t segmentCount, wallIds[kMaxSegments], idsAsked;
    bool canRemove[kMaxSegments], missingAwnings[kMaxSegments];
    int32_t minX, minY, minLevel;
    uint32_t awningAt[kMaxLevels][kSide][kSide];
    bool movable[kMaxObjects], pickedUp[kMaxObjects], deleted[kMaxObjects];
    Node head, nodes[2 * kMaxObjects];
    struct {
        Node *head;
        uint32_t size;
    } list;
    bool hasCheatSystem;
};
World gW;

uint32_t IndexOf(const void *object)
{
    for (uint32_t i = 0; i < kMaxObjects; ++i)
        if (object == &gW.objects[i]) return i;
    return 0;
}

// ---- what is stood in for on both sides ----

void *__cdecl GameNew(size_t size) { return ::operator new(size); }
void __cdecl GameDelete(void *block, size_t) { ::operator delete(block); }
int __cdecl GameStricmp(const char *a, const char *b) { return _stricmp(a, b); } // the image's runtime is not initialised here

bool __cdecl StandRemoveWalls(const nTSWorld::LayerVertex *from, const nTSWorld::LayerVertex *to,
                              wallplacement::RemovedKind kind, nTSWorld::LayerVertex *end, cTSUserToolUndoableWall *walls,
                              cTSUserToolUndoableAwning *awnings, ObjectPlacement::SnapState *report, uint32_t tools)
{
    uint32_t w[6];
    std::memcpy(w, from, 12);
    std::memcpy(w + 3, to, 12);
    Note("RemoveWalls", {w[0], w[1], w[2], w[3], w[4], w[5], uint32_t(kind), uint32_t(end != nullptr), Ptr(walls),
                         Ptr(awnings), Ptr(report), tools});
    end->x = 7.0f, end->y = 8.0f;
    const uint32_t n = gW.removals++;
    // The partitions' list changes with every wall that goes.
    for (WallSegment &segment : gW.segments) segment.from.x += 1000.0f;
    return gW.canRemove[n % kMaxSegments] || !awnings;
}
bool __cdecl StandIsKind1Or3(const uint32_t *id)
{
    Note("IsKind1Or3", *id);
    return *id % 4 == 1 || *id % 4 == 3;
}
bool __cdecl StandIsKind3(const uint32_t *id)
{
    Note("IsKind3", *id);
    return *id % 4 == 3;
}
bool __cdecl StandCanMoveObject(ifaces::cTSObject *object, ObjectPlacement::SnapState *state)
{
    Note("CanMoveObject", {Ptr(object), Ptr(state)});
    return gW.movable[IndexOf(object)];
}
bool __fastcall StandPickUpObject(void *record, void *, ifaces::cTSObject *object)
{
    Note("PickUpObject", {Ptr(record), Ptr(object)});
    return gW.pickedUp[gW.inHand = IndexOf(object)];
}
bool __fastcall StandDeleteObject(void *record, void *)
{
    Note("DeleteObject", Ptr(record));
    return gW.deleted[gW.inHand];
}
// The records' lists count what they take.
void AddChild(const char *list, void *record, void *child)
{
    Note(list, {Ptr(record), Ptr(child)});
    ++static_cast<Fake *>(child)->refs;
}
void __fastcall GameAddPreChild(void *record, void *, void *child) { AddChild("AddPreChild", record, child); }
void __fastcall GameAddMidChild(void *record, void *, void *child) { AddChild("AddMidChild", record, child); }
void __cdecl OurAddPreChild(void *record, void *child) { AddChild("AddPreChild", record, child); }
void __cdecl OurAddMidChild(void *record, void *child) { AddChild("AddMidChild", record, child); }
// 0x1d0979: a reference the caller lets go.
ScopedRef *__cdecl OurCheatSystem(ScopedRef *out)
{
    Note("AcquireCheatSystem", 0u);
    out->mObject = nullptr;
    if (gW.hasCheatSystem) {
        ++gW.cheatSystem.refs;
        out->mObject = &gW.cheatSystem;
    }
    return out;
}
ScopedRef *__fastcall GameCheatSystem(ScopedRef *out, void *) { return OurCheatSystem(out); }

struct Stands {
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameStricmp{0x845799u, shape::CodeOf(&GameStricmp)};
    shape::StandIn removeWalls{0x794d6c, &wallplacement::RemoveWalls, &StandRemoveWalls};
    shape::StandIn kind1Or3{0x7ef760, &worldcatalog::IsKind1Or3, &StandIsKind1Or3};
    shape::StandIn kind3{0x7ef7b0, &worldcatalog::IsKind3, &StandIsKind3};
    shape::StandIn canMove{0x7980b2, &placementrules::CanMoveObject, &StandCanMoveObject};
    shape::StandIn pickUp{0x6b6878, &cTSUserToolUndoableObject::PickUpObject, &StandPickUpObject};
    shape::StandIn deleteObject{0x6b6909, &cTSUserToolUndoableObject::DeleteObject, &StandDeleteObject};
    shape::CodePatch gamePre{0x78ee25u, shape::CodeOf(&GameAddPreChild)};
    shape::CodePatch gameMid{0x78ed5bu, shape::CodeOf(&GameAddMidChild)};
    shape::CodePatch ourPre{shape::CodeOf(&UserToolBuyBuildHelpers::AddPreChild), shape::CodeOf(&OurAddPreChild)};
    shape::CodePatch ourMid{shape::CodeOf(&UserToolBuyBuildHelpers::AddMidChild), shape::CodeOf(&OurAddMidChild)};
    shape::CodePatch gameSystem{0x1d0979u, shape::CodeOf(&GameCheatSystem)};
    shape::CodePatch ourSystem{shape::CodeOf(&appdebugger::AcquireCheatSystem), shape::CodeOf(&OurCheatSystem)};
};

// ---- the world of a seed ----

void NoteTiles(const char *label, const nTSWorld::WorldCellList &tiles)
{
    Note(label, uint32_t(tiles.size()));
    for (const nTSWorld::WorldCell &tile : tiles) Note("tile", {uint32_t(tile.x), uint32_t(tile.y), uint32_t(tile.level)});
}

// The awning of the tile `argument` points at; null outside the lot.
uint32_t *AwningAt(uint32_t argument)
{
    int32_t at[3];
    std::memcpy(at, reinterpret_cast<const void *>(uintptr_t(argument)), sizeof at);
    const uint32_t level = uint32_t(at[2] - gW.minLevel), y = uint32_t(at[1] - gW.minY), x = uint32_t(at[0] - gW.minX);
    return level < kMaxLevels && y < kSide && x < kSide ? &gW.awningAt[level][y][x] : nullptr;
}

void Build(drawfx::Cells &cells, uint32_t seed)
{
    std::mt19937 rng(seed * 7919 + 11);
    const auto chance = [&](unsigned percent) { return rng() % 100 < percent; };

    static const char *const kWords[] = {"doors", "WINDOWS", "stairs", "Doors", "windows", "Stairs", "door", "", "on", "off"};
    static const float kDegrees[] = {-10.0f, 0.0f, 14.99f, 15.0f, 45.0f, 60.0f, 75.0f, 75.01f, 90.0f, 1e9f,
                                     std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity()};
    gW.word = kWords[rng() % (chance(80) ? 6 : 10)];
    gW.words[0] = gW.word.c_str();
    gW.arguments.Reset<kArguments>(1);
    gW.arguments.Returns(11, gW.words);
    gW.parser.Reset<kParser>(2);
    gW.parser.Returns(30, rng() % 2);
    gW.parser.ReturnsFloat(31, chance(40) ? kDegrees[rng() % 12] : 10.0f + float(rng() % 8000) / 100.0f);

    static const uint32_t kModes[] = {0xabea28c7, 0, 0x2c1805b0};
    gW.gameState.Reset<kGameState>(3);
    gW.gameState.Returns(5, chance(80) ? kLotMode : kModes[rng() % 3]);
    gW.simulation.Reset<kSimulation>(4);
    gW.toolbar.Reset<kToolbar>(5);
    gW.toolbar.Returns(23, chance(70) ? 4u : rng() % 8);
    gW.toolbar.Returns(47, &gW.undo);

    gW.recordsMade = gW.removals = gW.inHand = gW.idsAsked = 0;
    for (uint32_t i = 0; i < std::size(gW.records); ++i) gW.records[i].Reset<kRecord>(100 + i);
    for (bool &missing : gW.missingAwnings) missing = chance(10);
    gW.undo.Reset<kUndo>(6);

    gW.segmentCount = chance(10) ? 0 : 1 + rng() % (kMaxSegments - 1);
    for (WallSegment &segment : gW.segments) {
        segment.from.x = float(rng() % 60), segment.from.y = float(rng() % 60);
        segment.from.level = int32_t(rng() % 5) - 1;
        segment.to = segment.from;
        segment.to.x += float(rng() % 2), segment.to.y += 1.0f;
    }
    const unsigned walls = rng() % 101;
    for (uint32_t &id : gW.wallIds) id = chance(walls) ? 1 : rng() % 16;
    const unsigned removable = chance(20) ? 0 : 80;
    for (bool &can : gW.canRemove) can = chance(removable);
    gW.partitions.Reset<kPartitions>(7);
    gW.partitions.Returns(55, gW.segmentCount);
    gW.partitions.On(56, [](Fake &, const uint32_t *a) {
        std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), &gW.segments[a[1] % kMaxSegments], sizeof(WallSegment));
        return a[0];
    });
    gW.partitions.On(50, [](Fake &, const uint32_t *) { return gW.wallIds[gW.idsAsked++ % kMaxSegments]; });

    gW.minX = int32_t(rng() % 9) - 4, gW.minY = int32_t(rng() % 9) - 4, gW.minLevel = int32_t(rng() % 3) - 1;
    for (auto &level : gW.awningAt) {
        const unsigned share = chance(40) ? 0 : 40;
        for (auto &row : level)
            for (uint32_t &awning : row) awning = chance(share) ? rng() % 5 : 0xffffffffu;
    }
    gW.world.Reset<kWorldDB>(8);
    gW.world.Returns(81, uint32_t(gW.minX));
    gW.world.Returns(82, uint32_t(gW.minY));
    gW.world.Returns(83, uint32_t(gW.minX) + rng() % kSide);
    gW.world.Returns(84, uint32_t(gW.minY) + rng() % kSide);
    gW.world.Returns(88, uint32_t(gW.minLevel));
    gW.world.Returns(90, chance(5) ? uint32_t(-1) : rng() % (kMaxLevels + 1));
    gW.world.On(59, [](Fake &, const uint32_t *a) {
        const uint32_t *const awning = AwningAt(a[0]);
        return awning ? *awning : 0u;
    });
    gW.world.On(31, [](Fake &, const uint32_t *a) {
        if (uint32_t *const awning = AwningAt(a[1])) std::memcpy(awning, reinterpret_cast<const void *>(uintptr_t(a[0])), 4);
        return 0u;
    });
    gW.scene.Reset<kScene>(9);
    gW.scene.Returns(65, &gW.awnings);
    gW.awnings.Reset<kAwnings>(10);
    gW.awnings.On(9, [](Fake &, const uint32_t *a) {
        NoteTiles("the level's tiles", *reinterpret_cast<const nTSWorld::WorldCellList *>(uintptr_t(a[1])));
        return 0u;
    });
    gW.server.Reset<kServer>(11);
    gW.server.On(3, [](Fake &, const uint32_t *a) {
        auto *const sent = reinterpret_cast<cIGZMessage2Standard *>(uintptr_t(a[0]));
        auto *const data = reinterpret_cast<nTSWorld::cAwningUpdateData *>(sent->GetIGZUnknown());
        Note("sent", {sent->GetType(), uint32_t(sent->HasData1()), sent->HasData1() ? sent->GetData1() : 0u, sent->AddRef(),
                      vtpair::WordAt(data), data->mRefCount});
        sent->Release();
        NoteTiles("the message's tiles", data->mTiles);
        return 1u;
    });

    gW.globals.Reset<kGlobals>(12);
    gW.globals.AllowDefault(23, "no game state: the cheat does nothing");
    gW.globals.Returns(26, &gW.table);
    gW.table.Reset<kObjectTable>(13);
    gW.table.Returns(31, &gW.list);
    for (uint32_t i = 0; i < kMaxObjects; ++i) {
        gW.objects[i].Reset<kObject>(20 + i);
        gW.trackers[i].Reset<kTracker>(40 + i);
    }
    for (uint32_t i = 0; i < kMaxObjects; ++i) {
        gW.objects[i].Returns(98, chance(70) ? 8 + rng() % 3 : rng() % 12);
        gW.trackers[i].Returns(11, &gW.objects[i]);
        // Of a multi-tile object: the lead is its own part, another's, or not there.
        gW.trackers[i].Returns(6, chance(85) ? &gW.trackers[rng() % kMaxObjects] : nullptr);
        if (chance(40)) gW.objects[i].AddFace(kTrackerIid, gW.trackers[i]);
        gW.movable[i] = chance(80);
        gW.pickedUp[i] = chance(80);
        gW.deleted[i] = chance(80);
    }
    Node *last = &gW.head;
    gW.list.head = &gW.head;
    gW.list.size = chance(10) ? 0 : 1 + rng() % (2 * kMaxObjects);
    for (uint32_t i = 0; i < gW.list.size; ++i) {
        gW.nodes[i] = {nullptr, last, chance(10) ? nullptr : &gW.objects[rng() % kMaxObjects]};
        last->next = &gW.nodes[i];
        last = &gW.nodes[i];
    }
    last->next = &gW.head;
    gW.head.previous = last;
    gW.head.object = reinterpret_cast<Fake *>(uintptr_t(0xdddddddd)); // a list's head has no value

    gW.cheatSystem.Reset<kCheatSystem>(14);
    gW.hasCheatSystem = true;

    cells.Set(kFrameworkCell, 0u); // a service that is not there is not looked for
    cells.Set(kToolbarCell, &gW.toolbar);
    cells.Set(kSimulationCell, chance(90) ? &gW.simulation : nullptr);
    cells.Set(kGameStateCell, chance(90) ? &gW.gameState : nullptr);
    cells.Set(kGlobalsCell, &gW.globals);
    cells.Set(kSceneCell, &gW.scene);
    cells.Set(kWorldCell, &gW.world);
    cells.Set(kPartitionsCell, &gW.partitions);
    cells.Set(kServerCell, chance(90) ? &gW.server : nullptr);
}

// The undo manager's records, in order. With MayMiss there may be none for a wall's awnings: only the walls' cheat asks.
template <bool MayMiss> uint32_t MakeRecord(Fake &, const uint32_t *a)
{
    const uint32_t n = gW.recordsMade++;
    if (n >= std::size(gW.records)) return 0;
    if (MayMiss && a[0] == kAwningRecord && gW.missingAwnings[n / 2 % kMaxSegments]) return 0;
    ++gW.records[n].refs;
    GiveOut(a[1], gW.records[n]);
    return 0;
}

// What was thrown but for its text: the game's vtable word and the types it can be caught as.
std::string WithoutText(const std::string &detail)
{
    const size_t types = detail.rfind("' types ");
    return types == std::string::npos ? detail : detail.substr(0, 15) + detail.substr(types);
}

// What only one of the cheats is ready for.
struct MayLack {
    bool awningRecords = false, toolbar = false;
};

// Runs `original` and `ours` in the worlds of `cases` seeds. `wanted`: the note or the slot's name that has to occur.
template <class Original, class Ours>
void Compare(difftest::Context &ctx, const char *name, uint32_t cases, MayLack lacks, const char *wanted, bool wantsThrow,
             Original original, Ours ours)
{
    const Stands stands;
    uint64_t happened = 0, threw = 0;
    const auto side = [&](uint32_t seed, bool isOurs, cptest::Outcome &outcome) {
        drawfx::Cells cells;
        return drawfx::Side(
            [&] {
                Build(cells, seed);
                gW.undo.On(3, lacks.awningRecords ? &MakeRecord<true> : &MakeRecord<false>);
                if (lacks.toolbar && seed % 8 == 0) cells.Set(kToolbarCell, 0u);
            },
            [&] {
                outcome = isOurs ? cptest::RunGuarded(ours) : cptest::RunGuarded(original);
                for (const Fake *f : drawfx::gFakes) Note("refs", {f->id, uint32_t(f->refs)});
            });
    };
    for (const uint32_t seed : fuzz::Seeds(cases)) {
        cptest::Outcome outcomes[2];
        const auto theirs = side(seed, false, outcomes[0]);
        const auto replaced = side(seed, true, outcomes[1]);
        ++ctx.cases;
        for (const drawfx::Call &call : theirs.first)
            happened += std::strcmp(call.iface ? call.iface->slots[call.slot].name : call.note, wanted) == 0;
        threw += outcomes[0].threw;
        if (!theirs.second.empty()) ctx.Fail("%s seed %u: original side: %s", name, seed, theirs.second[0].c_str());
        if (outcomes[0].threw != outcomes[1].threw || WithoutText(outcomes[0].detail) != WithoutText(outcomes[1].detail))
            return ctx.Fail("%s seed %u: thrown: original %s, ours %s", name, seed, outcomes[0].detail.c_str(),
                            outcomes[1].detail.c_str());
        if (!drawfx::Same(ctx, theirs.first, replaced.first, name, seed, replaced.second)) return;
    }
    fuzz::RequireOccurred(ctx, wanted, happened);
    if (wantsThrow) fuzz::RequireOccurred(ctx, "an error thrown", threw);
}

// A command's slot 4.
template <class Cheat>
void Execute(difftest::Context &ctx, uint32_t rva, uint32_t cases, const char *wanted, bool wantsThrow, MayLack lacks = {})
{
    auto *const arguments = reinterpret_cast<nGZCommandParser::cIArguments *>(&gW.arguments);
    auto *const parser = reinterpret_cast<nGZCommandParser::cIBaseParser *>(&gW.parser);
    Compare(
        ctx, "Execute", cases, lacks, wanted, wantsThrow,
        [&] {
            Cheat cheat;
            cheat.SetContext(parser, nullptr);
            const uint32_t table = drawfx::P(GameAddress<void>(GameTable<Cheat>::kRva));
            std::memcpy(static_cast<void *>(&cheat), &table, sizeof table);
            ctx.Original<void(__thiscall *)(void *, void *)>(rva)(&cheat, arguments);
        },
        [&] {
            Cheat cheat;
            cheat.SetContext(parser, nullptr);
            nGZCommandParser::cICommand *const command = &cheat;
            command->Execute(arguments);
        });
}

void Helper(difftest::Context &ctx, uint32_t rva, void(__cdecl *ours)(), const char *wanted, MayLack lacks = {})
{
    const auto original = ctx.Original<void(__cdecl *)()>(rva);
    Compare(ctx, "helper", 1200, lacks, wanted, false, [&] { original(); }, [&] { ours(); });
}

} // namespace

// ---- the commands ----

DIFF_TEST(BuildModeCheats_MoveObjects, 0x774441)
{
    Execute<cMoveObjectsCheat>(ctx, 0x774441, 400, "SetTilesUnlocked", false, {.toolbar = true});
}
DIFF_TEST(BuildModeCheats_Walls, 0x774380)
{
    Execute<cDeleteAllWallsCheat>(ctx, 0x774380, 300, "PushAndDo", true, {.awningRecords = true});
}
DIFF_TEST(BuildModeCheats_Fences, 0x77425b) { Execute<cDeleteAllFencesCheat>(ctx, 0x77425b, 300, "PushAndDo", true); }
DIFF_TEST(BuildModeCheats_Halfwalls, 0x77429a) { Execute<cDeleteAllHalfwallsCheat>(ctx, 0x77429a, 300, "PushAndDo", true); }
DIFF_TEST(BuildModeCheats_Awnings, 0x77421c) { Execute<cDeleteAllAwningsCheat>(ctx, 0x77421c, 300, "MessageSend", true); }
DIFF_TEST(BuildModeCheats_Objects, 0x7742d9) { Execute<cDeleteAllObjectsCheat>(ctx, 0x7742d9, 1200, "PushAndDo", true); }
DIFF_TEST(BuildModeCheats_RoofSlope, 0x7743bf)
{
    Execute<cIndividualRoofSlopeFactorCheat>(ctx, 0x7743bf, 1500, "SetUnidentifiedB0", false);
}

// ---- what they do ----

DIFF_TEST(BuildModeCheats_DeleteAllWalls, 0x774018)
{
    Helper(ctx, 0x774018, &buildmodecheats::DeleteAllWalls, "AddMidChild", {.awningRecords = true});
}
DIFF_TEST(BuildModeCheats_DeleteAllFences, 0x773aa7)
{
    Helper(ctx, 0x773aa7, &buildmodecheats::DeleteAllFences, "AddPreChild");
}
DIFF_TEST(BuildModeCheats_DeleteAllHalfwalls, 0x773c89)
{
    Helper(ctx, 0x773c89, &buildmodecheats::DeleteAllHalfwalls, "AddPreChild");
}
DIFF_TEST(BuildModeCheats_DeleteAllAwnings, 0x7738ac)
{
    Helper(ctx, 0x7738ac, &buildmodecheats::DeleteAllAwnings, "MessageSend");
}
DIFF_TEST(BuildModeCheats_DeleteAllObjects, 0x773e56)
{
    using buildmodecheats::DeletedKind;
    const auto original = ctx.Original<void(__cdecl *)(int32_t)>(0x773e56);
    for (const DeletedKind kind : {DeletedKind::Doors, DeletedKind::Windows, DeletedKind::Stairs})
        Compare(
            ctx, "DeleteAllObjects", 500, {}, "AddPreChild", false, [&] { original(int32_t(kind)); },
            [&] { buildmodecheats::DeleteAllObjects(kind); });
}

// ---- the texts and the base class's slots ----

namespace {

// The names, and the descriptions with the help that gives them. `sameText`: the description is not prose.
template <class Cheat>
void Texts(difftest::Context &ctx, uint32_t nameRva, uint32_t descriptionRva, bool sameText = false)
{
    using Text = const char *(__thiscall *)(void *);
    using Help = const char *(__thiscall *)(void *, uint32_t);
    Cheat *const cheat = new Cheat;
    cheat->AddRef();
    nGZCommandParser::cICommand *const command = cheat;
    ++ctx.cases;
    const char *const name = ctx.Original<Text>(nameRva)(cheat);
    if (std::strcmp(name, command->GetName()) != 0) ctx.Fail("name: original %s, ours %s", name, command->GetName());
    const char *const original = ctx.Original<Text>(descriptionRva)(cheat);
    const char *const ours = cheat->GetDescription();
    if (!original || !original[0] || !ours || !ours[0]) ctx.Fail("%s: a side has no description", name);
    else if (sameText && std::strcmp(original, ours) != 0) ctx.Fail("%s: original %s, ours %s", name, original, ours);
    // The base's help asks for the description through the vtable: the original's body on our command answers ours.
    for (const uint32_t level : {0u, 1u, 7u}) {
        if (ctx.Original<Help>(0x1d0a53)(cheat, level) != ours) ctx.Fail("%s: the original's help is another text", name);
        if (command->GetHelp(level) != ours) ctx.Fail("%s: the help is not the description", name);
    }
    if (command->Release() != 0) ctx.Fail("%s: the last reference did not delete the command", name);
}

} // namespace

DIFF_TEST(BuildModeCheats_Texts, 0x7744d4)
{
    Texts<cMoveObjectsCheat>(ctx, 0x7744d4, 0x774216);
    Texts<cDeleteAllWallsCheat>(ctx, 0x7744c8, 0x774205);
    Texts<cDeleteAllFencesCheat>(ctx, 0x7744b6, 0x7741f3);
    Texts<cDeleteAllHalfwallsCheat>(ctx, 0x7744bc, 0x7741f9);
    Texts<cDeleteAllAwningsCheat>(ctx, 0x7744b0, 0x7741ed);
    Texts<cDeleteAllObjectsCheat>(ctx, 0x7744c2, 0x7741ff, true);
    Texts<cIndividualRoofSlopeFactorCheat>(ctx, 0x7744ce, 0x774210);
}

DIFF_TEST(CheatCommand_DeletingDestructor, 0x1d0a33)
{
    using Destroy = void *(__thiscall *)(void *, uint32_t);
    shape::DeleteRecorder deletes;
    for (const uint32_t flags : {0u, 1u, 0xffffff00u}) {
        for (const bool ours : {false, true}) {
            auto *const cheat = new cMoveObjectsCheat;
            cheat->AddRef();
            const Destroy destroy = ours ? reinterpret_cast<Destroy>(shape::VTableAt(cheat, 0)[9]) : ctx.Original<Destroy>(0x1d0a33);
            ++ctx.cases;
            deletes.Begin();
            void *const returned = destroy(cheat, flags);
            deletes.End();
            const char *const side = ours ? "ours" : "original";
            const int expected = flags & 1;
            if (returned != cheat) ctx.Fail("%s, flags %x: not the command", side, flags);
            if (deletes.Count() != expected) ctx.Fail("%s, flags %x: %d deletes", side, flags, deletes.Count());
            if (expected && !deletes.Is(0, cheat, 0xc)) ctx.Fail("%s: another delete", side);
            deletes.Release();
            if (!expected) ::operator delete(static_cast<void *>(cheat));
        }
    }
}

// ---- the registration ----

DIFF_TEST(BuildModeCheats_Register, 0x7744da)
{
    const Stands stands;
    const auto side = [&](bool hasSystem, bool ours) {
        drawfx::Cells cells;
        return drawfx::Side(
            [&] {
                Build(cells, 1);
                gW.hasCheatSystem = hasSystem;
                gW.cheatSystem.On(4, [](Fake &, const uint32_t *a) {
                    auto *const command = reinterpret_cast<nGZCommandParser::cICommand *>(uintptr_t(a[0]));
                    uint32_t words[3];
                    std::memcpy(words, command, sizeof words);
                    Note("command", {words[0], words[1], words[2]}); // the class (a vtable pair), the parser, the count
                    command->AddRef();
                    command->Release(); // nobody keeps it here
                    return 0u;
                });
            },
            [&] {
                if (ours) buildmodecheats::RegisterCheats();
                else ctx.Original<void(__cdecl *)()>(0x7744da)();
                Note("refs", uint32_t(gW.cheatSystem.refs));
            });
    };
    uint32_t added = 0;
    for (const bool hasSystem : {true, false}) {
        const auto original = side(hasSystem, false);
        const auto replaced = side(hasSystem, true);
        ++ctx.cases;
        for (const drawfx::Call &call : original.first) added += std::strcmp(call.note, "command") == 0;
        if (!original.second.empty()) ctx.Fail("original side: %s", original.second[0].c_str());
        if (!drawfx::Same(ctx, original.first, replaced.first, "Register", hasSystem, replaced.second)) return;
    }
    if (added != 7) ctx.Fail("the original added %u commands", added);
}
