// The build mode's cheats (BuildModeCheats.h). Built for size, as the original is.
#include "ui/BuildModeCheats.h"

#include "app/cTSWinCheatConsole.h" // AcquireCheatSystem
#include "game/vtable.h"            // As
#include "gz/CommandParser.h"       // cError
#include "gz/cArguments.h"
#include "gz/cIBaseParser.h"
#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/cTSObject.h"
#include "rz/StaticGetters.h" // GetWallPartitions
#include "sg/cAwningManager.h"
#include "simantics/cEdithObjectModule.h"
#include "ts/ObjectParts.h" // kTrackerIid
#include "ts/ObjectPlacementPermissions.h"
#include "ts/UndoRecords.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cITSCheatSystem.h"
#include "ts/cTSSimSystem.h"
#include "ts/cTSUserToolUndoableAwning.h"
#include "ts/cTSUserToolUndoableObject.h"
#include "ts/cTSUserToolUndoableWall.h"
#include "ui/cTSMainToolbarInternal.h"
#include "world/WallPlacement.h"
#include "world/WorldCatalog.h"
#include "world/WorldIterators.h"
#include "world/WorldMessageData.h"
#include "world/WorldService.h"
#include "world/cPartitionManager.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <set>
#include <vector>

using worldstructure::WallSegment;

namespace {

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

[[noreturn]] void ThrowNotBuilding()
{
    // DEVIATION(prose): 0x77423f, 0x77427e, 0x7742bd, 0x774364, 0x7743a3 the game's own sentence is another one.
    throw nGZCommandParser::cError("this cheat works in Build Mode only\n");
}

void RequireBuildMode()
{
    if (Toolbar()->PanelMode() != cITSMainToolbar::kBuildMode) ThrowNotBuilding();
}

} // namespace

// ---- moveObjects ----------------------------------------------------------------------------------------------------

void cMoveObjectsCheat::Execute(nGZCommandParser::cIArguments *args)
{
    constexpr uint32_t kLotMode = 0x0bea28c2;
    auto *const state = toolbar::GameState();
    if (!state || state->GetModeId() != kLotMode) return;
    const char *const *const arg = args->PositionalExactly(1);
    const bool on = static_cast<nGZCommandParser::cIBaseParser *>(GetParser())->EvalBool(*arg);
    if (auto *const simulation = static_cast<cITSSimSystem *>(GetCachedSingletonC())) simulation->SetFlag41(on);
    if (auto *const toolbar = Toolbar()) toolbar->SetTilesUnlocked(on);
}

const char *cMoveObjectsCheat::GetName() { return "moveObjects"; }

// DEVIATION(prose): 0x774216 the game's own text is another one.
const char *cMoveObjectsCheat::GetDescription()
{
    return "[on|off] lets every object of the lot be moved and deleted, also those that are fixed or in use";
}

// ---- deleteAllWalls, deleteAllFences, deleteAllHalfwalls ------------------------------------------------------------

namespace {

// What taking a wall down leaves for the undo.
struct RemovedWall {
    cRZAutoRefCount<cTSUserToolUndoableWall> walls;
    cRZAutoRefCount<cTSUserToolUndoableAwning> awnings;
};

// Takes the wall, the fence or the half wall down. False when it has to stay.
bool RemoveSegment(const WallSegment &segment, cITSUserToolUndoManager *undo, RemovedWall *removed)
{
    constexpr uint32_t kTools = 1; // of the tools a wall part of the catalog may be deleted with
    undorecords::Renew(removed->walls, undo);
    undorecords::Renew(removed->awnings, undo);
    nTSWorld::LayerVertex end;
    return wallplacement::RemoveWalls(&segment.from, &segment.to, wallplacement::RemovedKind::Walls, &end,
                                      removed->walls.Get(), removed->awnings.Get(), nullptr, kTools);
}

// Goes over the lot's walls, fences and half walls, each asked for by its catalog id: `takeDown(segment, undo, group)`
// tells whether it added one to the group, which becomes one step of the undo.
template <class Picks, class TakeDown> void DeleteSegments(Picks picks, TakeDown takeDown)
{
    auto *const partitions = static_cast<nTSWorld::cIPartitionManager *>(GetWallPartitions());
    const uint32_t count = partitions->SegmentCount();
    cITSUserToolUndoManager *const undo = Toolbar()->GetUndoManager();
    cRZAutoRefCount<cTSUserToolUndoableWall> group;
    undorecords::Renew(group, undo);

    // All of them first: the partitions' own list changes with every one that goes.
    std::vector<WallSegment> segments;
    for (uint32_t i = 0; i < count; ++i) segments.push_back(partitions->GetSegment(i));

    bool any = false;
    for (const WallSegment &segment : segments) {
        if (picks(partitions->GetWallId(&segment)) && takeDown(segment, undo, group.Get())) any = true;
    }
    if (any)
        undo->PushAndDo(group.Get());
    else
        group->Shutdown();
}

// Takes down a fence or a half wall. Awnings are not theirs: that record is not kept.
bool TakeDownFence(const WallSegment &segment, cITSUserToolUndoManager *undo, cTSUserToolUndoableWall *group)
{
    RemovedWall removed;
    const bool gone = RemoveSegment(segment, undo, &removed);
    if (gone)
        UserToolBuyBuildHelpers::AddPreChild(group, removed.walls.Get());
    else
        removed.walls->Shutdown();
    removed.awnings->Shutdown();
    return gone;
}

} // namespace

void __cdecl buildmodecheats::DeleteAllWalls()
{
    constexpr uint32_t kPlainWall = 1; // the catalog's id
    DeleteSegments([](uint32_t id) { return id == kPlainWall; },
                   [](const WallSegment &segment, cITSUserToolUndoManager *undo, cTSUserToolUndoableWall *group) {
                       RemovedWall removed;
                       if (!RemoveSegment(segment, undo, &removed)) {
                           removed.awnings->Shutdown();
                           removed.walls->Shutdown();
                           return false;
                       }
                       if (removed.awnings)
                           UserToolBuyBuildHelpers::AddMidChild(removed.walls.Get(), removed.awnings.Get());
                       UserToolBuyBuildHelpers::AddPreChild(group, removed.walls.Get());
                       return true;
                   });
}

void __cdecl buildmodecheats::DeleteAllFences()
{
    DeleteSegments([](uint32_t id) { return worldcatalog::IsKind1Or3(&id) && !worldcatalog::IsKind3(&id); }, TakeDownFence);
}

void __cdecl buildmodecheats::DeleteAllHalfwalls()
{
    DeleteSegments([](uint32_t id) { return worldcatalog::IsKind3(&id); }, TakeDownFence);
}

void cDeleteAllWallsCheat::Execute(nGZCommandParser::cIArguments *)
{
    RequireBuildMode();
    buildmodecheats::DeleteAllWalls();
}

const char *cDeleteAllWallsCheat::GetName() { return "deleteAllWalls"; }

// DEVIATION(prose): 0x774205 the game's own text is another one.
const char *cDeleteAllWallsCheat::GetDescription() { return "takes down every wall of the lot"; }

void cDeleteAllFencesCheat::Execute(nGZCommandParser::cIArguments *)
{
    RequireBuildMode();
    buildmodecheats::DeleteAllFences();
}

const char *cDeleteAllFencesCheat::GetName() { return "deleteAllFences"; }

// DEVIATION(prose): 0x7741f3 the game's own text is another one.
const char *cDeleteAllFencesCheat::GetDescription() { return "takes down every fence of the lot"; }

void cDeleteAllHalfwallsCheat::Execute(nGZCommandParser::cIArguments *)
{
    RequireBuildMode();
    buildmodecheats::DeleteAllHalfwalls();
}

const char *cDeleteAllHalfwallsCheat::GetName() { return "deleteAllHalfwalls"; }

// DEVIATION(prose): 0x7741f9 the game's own text is another one.
const char *cDeleteAllHalfwallsCheat::GetDescription() { return "takes down every half wall of the lot"; }

// ---- deleteAllAwnings -----------------------------------------------------------------------------------------------

namespace {

// Takes the awnings off a level's tiles; the tiles that had one.
nTSWorld::WorldCellList TakeAwningsOff(nTSWorld::cIWorldDB *world, int32_t level)
{
    constexpr uint32_t kNoAwning = 0xffffffff;
    nTSWorld::WorldCellList tiles;
    worlditer::TileBoxIterator it;
    for (it.ConstructLevel(level, world); !it.Done(); it.Next()) {
        nTSWorld::WorldCell cell;
        it.Get(&cell);
        const nTSWorld::WorldTile tile{cell.x, cell.y, cell.level, 0, {}};
        if (world->GetAwning(&tile) == kNoAwning) continue;
        const nTSWorld::AwningTile none{kNoAwning, kNoAwning};
        world->SetAwningPair(&none, &tile);
        tiles.push_back(cell);
    }
    return tiles;
}

// Tells the game that awnings changed there: with the tiles, and again as a change of the world.
void AnnounceAwnings(const nTSWorld::WorldCellList &tiles)
{
    constexpr uint32_t kAwningsUpdated = 0xf057c9ab;
    constexpr uint32_t kWorldChanged = 0xeb425393;
    constexpr uint32_t kAwningsChange = 8;
    cIGZMessageServer2 *const server = toolbar::MessageServer();
    if (!server) return;
    const auto message = toolbar::NewMessage(kAwningsUpdated);
    const cRZAutoRefCount<nTSWorld::cAwningUpdateData> data(new nTSWorld::cAwningUpdateData(&tiles));
    message->SetIGZUnknown(data.Get());
    server->MessageSend(message.Get());
    message->SetType(kWorldChanged);
    message->SetData1(kAwningsChange);
    server->MessageSend(message.Get());
}

} // namespace

void __cdecl buildmodecheats::DeleteAllAwnings()
{
    nTSWorld::cIWorldDB *const world = worldsvc::GetWorldDB();
    const int32_t count = world->GetLevelCount();
    const int32_t first = world->GetMinLevel();
    for (int32_t level = first; level < first + count; ++level) {
        const nTSWorld::WorldCellList tiles = TakeAwningsOff(world, level);
        if (tiles.empty()) continue;
        static_cast<nTSSG::cIAwningManager *>(toolbar::SceneSystem()->GetAwningManager())->UpdateLevel(level, &tiles);
        AnnounceAwnings(tiles);
    }
}

void cDeleteAllAwningsCheat::Execute(nGZCommandParser::cIArguments *)
{
    RequireBuildMode();
    buildmodecheats::DeleteAllAwnings();
}

const char *cDeleteAllAwningsCheat::GetName() { return "deleteAllAwnings"; }

// DEVIATION(prose): 0x7741ed the game's own text is another one.
const char *cDeleteAllAwningsCheat::GetDescription() { return "takes every awning off the lot"; }

// ---- deleteAllObjects -----------------------------------------------------------------------------------------------

namespace {

// The lot's objects of the kind that may be moved, each once. The lead part stands for an object that covers several tiles.
std::set<ifaces::cTSObject *> MovableObjects(buildmodecheats::DeletedKind kind)
{
    std::set<ifaces::cTSObject *> found;
    for (ifaces::cTSObject *const object : *As<cIEdithObjectModule>(TSGlobals()->GetObjectTable())->GetObjectList()) {
        if (!object || object->ObjectKind() != static_cast<int32_t>(kind)) continue;
        ifaces::cTSObject *whole = object;
        objectparts::PartRef part;
        if (object->QueryInterface(objectparts::kTrackerIid, part.AsPPVoid())) {
            if (ifaces::ObjectTrackerHost *const lead = part->GetLeadHost()) whole = lead->GetMainObject();
        }
        if (placementrules::CanMoveObject(whole, nullptr)) found.insert(whole);
    }
    return found;
}

} // namespace

void __cdecl buildmodecheats::DeleteAllObjects(DeletedKind kind)
{
    cITSUserToolUndoManager *const undo = Toolbar()->GetUndoManager();
    cRZAutoRefCount<cTSUserToolUndoableObject> group;
    undorecords::Renew(group, undo);
    bool any = false;
    for (ifaces::cTSObject *const object : MovableObjects(kind)) {
        cRZAutoRefCount<cTSUserToolUndoableObject> record;
        undorecords::Renew(record, undo);
        if (!record->PickUpObject(object)) {
            record->Shutdown();
        } else if (record->DeleteObject()) {
            UserToolBuyBuildHelpers::AddPreChild(group.Get(), record.Get());
            any = true;
        }
    }
    if (any) undo->PushAndDo(group.Get());
}

void cDeleteAllObjectsCheat::Execute(nGZCommandParser::cIArguments *args)
{
    using buildmodecheats::DeletedKind;
    cITSMainToolbar *const toolbar = Toolbar();
    if (toolbar->PanelMode() != cITSMainToolbar::kBuildMode && toolbar->PanelMode() != cITSMainToolbar::kBuyMode)
        ThrowNotBuilding();
    const char *const kind = *args->PositionalExactly(1);
    if (_stricmp(kind, "doors") == 0)
        buildmodecheats::DeleteAllObjects(DeletedKind::Doors);
    else if (_stricmp(kind, "windows") == 0)
        buildmodecheats::DeleteAllObjects(DeletedKind::Windows);
    else if (_stricmp(kind, "stairs") == 0)
        buildmodecheats::DeleteAllObjects(DeletedKind::Stairs);
}

const char *cDeleteAllObjectsCheat::GetName() { return "deleteAllObjects"; }
const char *cDeleteAllObjectsCheat::GetDescription() { return "[arg] doors/windows/stairs"; }

// ---- individualRoofSlopeAngle ---------------------------------------------------------------------------------------

void cIndividualRoofSlopeFactorCheat::Execute(nGZCommandParser::cIArguments *args)
{
    constexpr float kMinDegrees = 15.0f, kMaxDegrees = 75.0f, kRadiansPerDegree = 0.017453292f;
    const char *const *const arg = args->PositionalExactly(1);
    const float degrees = static_cast<nGZCommandParser::cIBaseParser *>(GetParser())->EvalFloat(*arg);
    const float clamped = std::clamp(degrees, kMinDegrees, kMaxDegrees);
    const float slope = static_cast<float>(std::tan(static_cast<double>(clamped * kRadiansPerDegree)));
    Toolbar()->SetUnidentifiedB0(slope * 0.5f);
}

const char *cIndividualRoofSlopeFactorCheat::GetName() { return "individualRoofSlopeAngle"; }

// DEVIATION(prose): 0x774210 the game's own text is another one.
const char *cIndividualRoofSlopeFactorCheat::GetDescription() { return "[15 - 75] how steep single roofs are, in degrees (45 at first)"; }

// ---- all of them ----------------------------------------------------------------------------------------------------

namespace {

void AddCheat(cCheatCommand *cheat)
{
    ScopedRef system{nullptr};
    appdebugger::AcquireCheatSystem(&system);
    if (system.mObject)
        static_cast<cITSCheatSystem *>(system.mObject)->AddCommand(cheat);
    else
        delete cheat; // the original leaks it: there always is a cheat system by then
    system.ReleaseObject();
}

} // namespace

void __cdecl buildmodecheats::RegisterCheats()
{
    AddCheat(new cMoveObjectsCheat);
    AddCheat(new cDeleteAllWallsCheat);
    AddCheat(new cDeleteAllFencesCheat);
    AddCheat(new cDeleteAllHalfwallsCheat);
    AddCheat(new cDeleteAllAwningsCheat);
    AddCheat(new cDeleteAllObjectsCheat);
    AddCheat(new cIndividualRoofSlopeFactorCheat);
}
