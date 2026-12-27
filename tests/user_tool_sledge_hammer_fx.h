// Fixture of tests/ts_user_tool_sledge_hammer.cpp: what takes things away, stood in on both sides, and an undo manager that
// hands out the original's own records. Over tests/user_tool_roof_target_fx.h.
#pragma once
#include "user_tool_roof_target_fx.h"
#include "user_tool_undoable_fx.h"

#include "ts/ObjectPlacementPermissions.h"
#include "ts/ObjectSale.h"
#include "ts/ObjectToolQueries.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cITSProductBuildStructures.h" // DeckKind
#include "ts/cTSUserToolDeckFoundation.h"
#include "ts/cTSUserToolFloorPatternLaying.h"
#include "ts/cTSUserToolSledgeHammer.h"
#include "ts/cTSUserToolUndoableCurvedPool.h"
#include "ts/cTSUserToolUndoableDeckFoundation.h"
#include "ts/cTSUserToolUndoableModularStairs.h"
#include "ts/cTSUserToolUndoableRoof.h"
#include "world/DeckFoundationHelpers.h"
#include "world/RoofHelpers.h"
#include "world/WallPlacement.h"
#include "world/WallPlacementRules.h"
#include "world/WorldHeights.h"
#include "world/WorldLotQueries.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"
#include "world/cWorldCurvedPool.h"
#include "world/cWorldRoof.h"

#include <cstdint>
#include <vector>

namespace hammerfx {

using namespace rooffx;

using Hammer = cTSUserToolSledgeHammer;
using nTSWorld::cIPartitionManager;
using nTSWorld::cIWorldDB;
using nTSWorld::CurvedPoolRecord;

constexpr uint32_t kTrials = 3000;
constexpr int kToolSlots = 61;

// ---- what the stand-ins answer ----

struct HammerWorld {
    uint32_t refuses; // bit (how many questions there were)
    uint32_t questions;
    uint32_t bottoms;  // bit (hash of the quarter): the bottom of a pool
    uint32_t clear;    // bit (hash of the tile): nothing is in the way there
    uint32_t standing; // bit (hash of the segment): the wall may stand
    uint32_t built;    // the same: it may not because it stands there
    uint32_t noReason; // the same: no reason is given
    uint32_t wallId;   // of every wall
    int32_t linkKind;
    CurvedPoolRecord curvedPool;
    bool hasCurvedPool, knowsCurvedPool;
    int32_t minLevel, levels;
    // Of the roofs: bit (the id)
    uint32_t contains, gabled, sameHeight;
    uint64_t pushed[8], shown, refused; // over a whole test, for RequireOccurred; the first by the kind of record
};
inline HammerWorld gHammer;

inline bool Agrees() { return !Bit(gHammer.refuses, gHammer.questions++); }
inline const char *StateName(const SnapState *state) { return state ? "a state" : "no state"; }
// The answer of a stand-in that may refuse; then with a reason.
inline uint32_t Answer(SnapState *report)
{
    const bool agrees = Agrees();
    if (!agrees) {
        ++gHammer.refused;
        if (report) report->Add(ObjectPlacement::SnapErrorReport(0x50 + int32_t(gHammer.questions), {1.5f, 2.5f, 0.0f}));
    }
    return fuzz::DirtyBool(agrees, gHammer.questions);
}

// ---- the undo manager's records ----

struct RecordClass {
    uint32_t classId, factory;
    const char *name;
    const void *table; // of the records made
};
inline RecordClass gClasses[] = {
    {cTSUserToolUndoableObject::kClassId, 0x6b5c93, "object", nullptr},
    {cTSUserToolUndoableModularStairs::kClassId, 0x6bd7b4, "stairs", nullptr},
    {AwningRecord::kClassId, 0x6bcde8, "awning", nullptr},
    {cTSUserToolUndoableDeckFoundation::kClassId, 0x6bc864, "deck", nullptr},
    {cTSUserToolUndoableCurvedPool::kClassId, 0x6bf63a, "curved pool", nullptr},
    {PatternRecord::kClassId, 0x6b7bf4, "floor", nullptr},
    {WallRecord::kClassId, 0x6bb219, "wall", nullptr},
    {cTSUserToolUndoableRoof::kClassId, 0x6be237, "roof", nullptr},
};
inline std::vector<cTSUserToolUndoable *> gMadeRecords; // held, so that what became of them can be told at the end
inline int ClassIndexOf(const cTSUserToolUndoable *record)
{
    for (int i = 0; i < int(std::size(gClasses)); ++i) {
        if (gClasses[i].table == TableOf(record)) return i;
    }
    Die("record", "table");
}
inline void LogHammerRecord(cTSUserToolUndoable *record, int depth = 1)
{
    const std::string indent(size_t(depth) * 2, ' ');
    Log("%s%s record of state %u, cost %08x, kind %u", indent.c_str(), gClasses[ClassIndexOf(record)].name, record->mState,
        Bits(record->mValueToFloor), record->mActionType);
    const struct {
        const char *when;
        const decltype(record->mPreChildren) &children;
    } kGroups[] = {{"before", record->mPreChildren}, {"with", record->mMidChildren}, {"after", record->mPostChildren}};
    for (const auto &group : kGroups) {
        Log("%s%zu %s", indent.c_str(), group.children.size(), group.when);
        for (const auto &child : group.children) LogHammerRecord(static_cast<cTSUserToolUndoable *>(child.Get()), depth + 1);
    }
}
// So that the log tells the records apart that a stand-in was given.
inline void Mark(cTSUserToolUndoable *record, int32_t cost)
{
    Log("  on a %s record", gClasses[ClassIndexOf(record)].name);
    record->SetCost(cost);
}

// ---- the stand-ins ----

struct HammerStands {
    static uint32_t Sell(const char *how, ifaces::cTSObject *object, cTSUserToolUndoable *parent,
                         cITSUserToolUndoManager *manager, SnapState *state)
    {
        Log("sells %s %s with %s, %s", how, Name(object).c_str(), Name(manager).c_str(), StateName(state));
        Mark(parent, 40);
        return Answer(state);
    }
    static uint32_t __cdecl SellObject(ifaces::cTSObject *object, cTSUserToolUndoable *parent,
                                       cITSUserToolUndoManager *manager, SnapState *state)
    {
        return Sell("the object", object, parent, manager, state);
    }
    static uint32_t __cdecl SellElevator(ifaces::cTSObject *object, cTSUserToolUndoable *parent,
                                         cITSUserToolUndoManager *manager, SnapState *state)
    {
        return Sell("the elevator", object, parent, manager, state);
    }
    static uint32_t __cdecl SellLinked(ifaces::cTSObject *object, cTSUserToolUndoable *parent,
                                       cITSUserToolUndoManager *manager, SnapState *state)
    {
        return Sell("what links to", object, parent, manager, state);
    }
    static bool __cdecl LinkData(ifaces::cTSObject *, int32_t *first, int32_t *second, int32_t *kind)
    {
        *first = *second = -1;
        *kind = gHammer.linkKind;
        return gHammer.linkKind != 0;
    }
    static uint32_t __cdecl PickUpGroup(uint32_t group, cTSUserToolUndoable *record, SnapState *state)
    {
        Log("picks up group %u, %s", group, StateName(state));
        Mark(record, 30);
        return Answer(state);
    }
    static uint32_t __cdecl ResetAwning(const Tile *tile, cIWorldDB *world, cIPartitionManager *partitions,
                                        cTSUserToolUndoable *record)
    {
        Log("awnings again from %d %d %d in %s, %s", tile->x, tile->y, tile->level, Name(world).c_str(),
            Name(partitions).c_str());
        Mark(record, 20);
        return Answer(nullptr);
    }
    static uint32_t __cdecl DoAwningsFit(cTSUserToolUndoable *record, cIWorldDB *world)
    {
        Log("awnings fit in %s", Name(world).c_str());
        Mark(record, 21);
        return Answer(nullptr);
    }
    static void __fastcall SetAwning(cTSUserToolUndoable *record, void *, const Tile *tile, const uint32_t *awning)
    {
        Log("awning %d at %d %d %d", int32_t(*awning), tile->x, tile->y, tile->level);
        Mark(record, 22);
    }
    static uint32_t __cdecl IsPoolBottom(const TileQuadrant *tile) { return Bit(gHammer.bottoms, groundfx::QuadrantHash(tile)); }
    static uint32_t __cdecl RemoveDeck(uint32_t product, const nTSWorld::WorldCell *from, const nTSWorld::WorldCell *to,
                                       float elevation, cTSUserToolUndoable *record, SnapState *state)
    {
        Log("removes deck %u from %s to %s at %08x, %s", product, Words(from, 3).c_str(), Words(to, 3).c_str(), Bits(elevation),
            StateName(state));
        Mark(record, -103);
        return Answer(state);
    }
    static int32_t *__cdecl NearestLevel(int32_t *out, const int32_t *in)
    {
        float height;
        std::memcpy(&height, &in[2], sizeof(height));
        out[0] = in[0];
        out[1] = in[1];
        out[2] = int32_t(height) / 4;
        return out;
    }
    static float __cdecl DeckElevation(const LayerVertex *at, int32_t kind)
    {
        Log("height of a deck of kind %d at %s", kind, Words(at, 3).c_str());
        return float(PointHash(&at->x)) + float(kind) * 0.125f;
    }
    static uint32_t __cdecl CanRemoveStage(const TileQuadrant *tile, SnapState *state)
    {
        Log("may the stage go at %d %d %d/%u, %s", tile->x, tile->y, tile->level, tile->quadrant & 0xffu, StateName(state));
        return Answer(state);
    }
    static void __cdecl RebuildFloor(int32_t level) { Log("floor of level %d again", level); }
    static uint32_t __cdecl IsDeckTileClear(const Tile *tile, uint32_t skipPools, SnapState *state)
    {
        const bool clear = Bit(gHammer.clear, TileHash(tile));
        Log("is %d %d %d clear, %u, %s: %d", tile->x, tile->y, tile->level, skipPools & 0xff, StateName(state), clear);
        if (!clear && state) state->Add(ObjectPlacement::SnapErrorReport(0x44, {float(tile->x), float(tile->y), float(tile->level)}));
        return fuzz::DirtyBool(clear);
    }
    static uint32_t __cdecl TryLayFloor(const WorldName *pattern, const Tile *tile, cTSUserToolUndoable *record,
                                        SnapState *state, const cTSUserToolBuyBuild *)
    {
        Log("lays %s at %d %d %d/%d, %s", Text(*pattern), tile->x, tile->y, tile->level, tile->segments, StateName(state));
        Mark(record, 12);
        return Answer(state);
    }
    static uint32_t __cdecl CanPlaceWall(const WallSegment *wall, const uint32_t *wallId, SnapState *state)
    {
        const uint32_t hash = SegmentHash(wall);
        Log("may wall %u stand at %s, %s", *wallId, Words(wall, 6).c_str(), StateName(state));
        if (Bit(gHammer.standing, hash)) return fuzz::DirtyBool(true);
        if (!Bit(gHammer.noReason, hash)) {
            state->Add(ObjectPlacement::SnapErrorReport(Bit(gHammer.built, hash) ? 0x41 : 0x30, {wall->from.x, wall->from.y, 1.0f}));
            // A second one, which may be the worse.
            if (Bit(gHammer.built, hash + 5)) state->Add(ObjectPlacement::SnapErrorReport(0x20, {wall->to.x, wall->to.y, 2.0f}));
        }
        return fuzz::DirtyBool(false);
    }
    static uint32_t __cdecl AnyDeck(const TileQuadrant *tile) { return Bit(gHammer.bottoms, groundfx::QuadrantHash(tile) + 3); }
    static uint32_t __cdecl RemoveWalls(const LayerVertex *from, const LayerVertex *to, int32_t kind, LayerVertex *end,
                                        WallRecord *walls, AwningRecord *awnings, SnapState *state, uint32_t tools)
    {
        Log("removes walls from %s to %s, kind %d, tools %u, %s", Words(from, 3).c_str(), Words(to, 3).c_str(), kind, tools,
            StateName(state));
        Mark(walls, 50);
        Mark(awnings, 51);
        *end = *to;
        const uint32_t answer = Answer(state);
        if (!Bit(gHammer.refuses, gHammer.questions + 7)) {
            const difftest::NotCounted bookkeeping;
            const uint32_t id = 3;
            const WorldName none{};
            const WallSegment wall{*from, *to};
            walls->mWalls.push_back(WallRecord::Wall(&wall, &id, &none, &none));
        }
        return answer;
    }
    static void __fastcall ShowErrors(cTSUserToolBuyBuild *, void *, const SnapState *state, uint32_t flag)
    {
        ++gHammer.shown;
        Log("shows the errors, %u", flag & 0xff);
        LogReports("shown", *state);
    }
    static void __cdecl ShowErrorsOurs(cTSUserToolBuyBuild *tool, const SnapState *state, uint32_t flag)
    {
        ShowErrors(tool, nullptr, state, flag);
    }
    static void LogIds(const char *what, const std::vector<int32_t> &ids)
    {
        std::string text;
        for (const int32_t id : ids) text += " " + std::to_string(id);
        Log("  %s:%s", what, text.c_str());
    }
    static uint32_t __cdecl RemoveRoofs(const std::vector<int32_t> *level, const std::vector<int32_t> *gabled,
                                        cTSUserToolUndoable *roofs, cTSUserToolUndoable *removed, cTSUserToolUndoable *built,
                                        SnapState *state, uint32_t flag)
    {
        Log("removes roofs, %s, %u", StateName(state), flag & 0xff);
        LogIds("as high", *level);
        LogIds("gabled", *gabled);
        Mark(roofs, 60);
        Mark(removed, 61);
        Mark(built, 62);
        return Answer(state);
    }
    // The records' own slots. This one would build the walls again.
    static uint32_t __fastcall Commit(cTSUserToolUndoable *record, void *)
    {
        Log("commits a %s record", gClasses[ClassIndexOf(record)].name);
        return Answer(nullptr);
    }
    static uint32_t __fastcall RemoveRoof(cTSUserToolUndoable *record, void *, int32_t id, uint32_t announced)
    {
        Log("removes roof %d, announced %u", id, announced & 0xff);
        Mark(record, 63);
        return Answer(nullptr);
    }
    static uint32_t __fastcall RemoveCurvedPool(cTSUserToolUndoable *record, void *, int32_t id)
    {
        Log("removes curved pool %d", id);
        Mark(record, 64);
        return Answer(nullptr);
    }
};

struct HammerStandIns {
    using S = HammerStands;
    shape::StandIn sellObject{0x6b07b0, &objectsale::SellObject, &S::SellObject};
    shape::StandIn sellElevator{0x6b062a, &objectsale::SellElevator, &S::SellElevator};
    shape::StandIn sellLinked{0x6b06e7, &objectsale::SellLinkedObjects, &S::SellLinked};
    shape::StandIn linkData{0x67b9bd, &objecttool::GetLinkData, &S::LinkData};
    shape::StandIn pickUpGroup{0x797639, &placementrules::PickUpGroup, &S::PickUpGroup};
    shape::StandIn resetAwning{0x7934f7, &wallplacement::ResetAwningFrom, &S::ResetAwning};
    shape::StandIn awningsFit{0x793881, &wallplacement::DoAwningsFit, &S::DoAwningsFit};
    shape::StandIn setAwning{0x6bcea6, &AwningRecord::SetAwning, &S::SetAwning};
    shape::StandIn nearestLevel{0x7ddd30, &worldmath::WithTileValue, &S::NearestLevel};
    shape::StandIn poolBottom{0x7e0380, &worldheights::IsDeckFoundationTile, &S::IsPoolBottom};
    shape::StandIn removeDeck{0x79f674, &deckfoundation::RemoveDeck, &S::RemoveDeck};
    shape::StandIn tileClear{0x7de320, &worldstructure::IsDeckTileClear, &S::IsDeckTileClear};
    shape::StandIn layFloor{0x799219, &floorlaying::TryLayFloor, &S::TryLayFloor};
    shape::StandIn placeWall{0x79479e, &wallplacement::CanPlaceWall, &S::CanPlaceWall};
    shape::StandIn anyDeck{0x7e2340, &worldlot::AnyQuadrantIsDeckFoundation, &S::AnyDeck};
    shape::StandIn removeWalls{0x794d6c, &wallplacement::RemoveWalls, &S::RemoveWalls};
    // The image's is a member of the tool, ours is not.
    shape::CodePatch showErrors{0x78e94f, shape::CodeOf(&S::ShowErrors)};
    shape::CodePatch showErrorsOurs{shape::CodeOf(&UserToolBuyBuildHelpers::ShowSnapErrors), shape::CodeOf(&S::ShowErrorsOurs)};
    // DeckFoundation helpers (now ours on main from 261225zp), stood in on both sides.
    shape::StandIn deckElevation{0x79d2a0, &deckfoundation::DeckElevation, &S::DeckElevation};
    shape::StandIn removeStage{0x79d401, &deckfoundation::CanRemoveStage, &S::CanRemoveStage};
    shape::StandIn rebuildFloor{0x697ecc, &RebuildFloor, &S::RebuildFloor};
    shape::StandIn removeRoofs{0x7a8958, &roofplacement::RemoveRoofs, &S::RemoveRoofs};
    shape::CodePatch commit{0x78f27f, shape::CodeOf(&S::Commit)};
    shape::CodePatch removeRoof{0x6be5f4, shape::CodeOf(&S::RemoveRoof)};
    shape::CodePatch removeCurvedPool{0x6bf786, shape::CodeOf(&S::RemoveCurvedPool)};
};

struct HammerTables {
    Table undoManager = T().undoManager, partitions = EyeT().walling, database = RoofT().database, roofs = RoofT().roofs;
    Table curvedPools;

    HammerTables()
    {
        undoManager
            .On(3, [](Plain *, void *, uint32_t classId, void **out) -> void {
                for (RecordClass &kind : gClasses) {
                    if (kind.classId != classId) continue;
                    Log("new %s record for %s", kind.name, Name(*out).c_str());
                    auto *const made =
                        reinterpret_cast<cTSUserToolUndoable *(__cdecl *)()>(GameAddress<void>(kind.factory))();
                    kind.table = TableOf(made);
                    made->mWorldDB = undofx::WorldOfTests(); // as Init sets it
                    made->AddRef();
                    *out = made;
                    made->AddRef();
                    gMadeRecords.push_back(made);
                    return;
                }
                Die("record class", std::to_string(classId).c_str());
            })
            .On(4, [](Plain *, void *, cTSUserToolUndoable *record) -> void {
                Log("pushed:");
                LogHammerRecord(record);
                ++gHammer.pushed[ClassIndexOf(record)];
                record->AddRef();
                L().pushed.push_back(record);
            });
        partitions.On(50, [](Plain *, void *, const WallSegment *) -> uint32_t { return gHammer.wallId; });
        database.On(38, [](Plain *, void *) -> void * { return &G().curvedPools; })
            .On(58, [](Plain *, void *, const Tile *tile) -> uint32_t {
                return Bit(gHammer.bottoms, TileHash(tile) + uint32_t(tile->segments)) ? 3u : kNoDeck;
            })
            .On(88, [](Plain *, void *) -> int32_t { return gHammer.minLevel; })
            .On(90, [](Plain *, void *) -> int32_t { return gHammer.levels; });
        curvedPools
            .On(10, [](Plain *, void *, int32_t id) -> const void * {
                if (id != gHammer.curvedPool.mId) Die("curved pool", std::to_string(id).c_str());
                return gHammer.knowsCurvedPool ? &gHammer.curvedPool : nullptr;
            })
            .On(14, [](Plain *, void *, float x, float y, int32_t *id) -> uint32_t {
                Log("curved pool at %08x %08x", Bits(x), Bits(y));
                if (gHammer.hasCurvedPool) *id = gHammer.curvedPool.mId;
                return fuzz::DirtyBool(gHammer.hasCurvedPool);
            });
        roofs
            .On(26, [](Plain *, void *, nTSWorld::RoofIds *out, int32_t level, uint32_t nearby) -> void {
                Log("roofs on level %d, %u", level, nearby & 0xff);
                for (int32_t id = level % 2; id < kRoofs; id += 2) out->push_back(id);
            })
            .On(30, [](Plain *, void *, int32_t id, float x, float y, int32_t level, uint32_t interpolate) -> float {
                Log("height of roof %d at %08x %08x, %d %u", id, Bits(x), Bits(y), level, interpolate & 0xff);
                return Bit(gHammer.sameHeight, uint32_t(id)) ? 6.0f : 6.0f + float(id + 1) * 0.5f;
            })
            .On(32, [](Plain *, void *, int32_t id, const float *point) -> uint32_t {
                Log("roof %d has %s", id, Words(point, 3).c_str());
                return fuzz::DirtyBool(Bit(gHammer.contains, uint32_t(id)));
            })
            .On(36, [](Plain *, void *, int32_t id) -> uint32_t { return fuzz::DirtyBool(Bit(gHammer.gabled, uint32_t(id))); });
    }
};

struct HammerServices {
    EyeServices eye;
    Cell world{0x10cc298, &W().worldDb}; // GetWorldDB's
    HammerStandIns stands;
    HammerServices()
    {
        for (uint64_t &count : gHammer.pushed) count = 0;
        gHammer.shown = gHammer.refused = 0;
        gRoof.picked = gRoof.hidden = 0;
        gMadeRecords.reserve(256); // so that it does not grow during a run, whose blocks are counted
    }
    void Reset(Rng &rng)
    {
        eye.Reset(rng);
        ResetRoofs(rng);
        static HammerTables tables;
        W().undoManager.vt = tables.undoManager.Slots();
        W().worldDb.vt = tables.database.Slots();
        F().walling.vt = tables.partitions.Slots();
        gRoof.roofs.vt = tables.roofs.Slots();
        G().curvedPools.vt = tables.curvedPools.Slots();

        const auto mask = [&rng] { return rng.Next() ^ (rng.Next() << 12); };
        HammerWorld &h = gHammer;
        h.refuses = rng.Chance(40) ? 0 : mask() & mask();
        h.questions = 0;
        h.bottoms = mask();
        h.clear = rng.Chance(50) ? ~0u : mask() | mask();
        h.standing = rng.Chance(40) ? ~0u : mask();
        h.built = mask() | mask();
        h.noReason = mask() & mask();
        static constexpr uint32_t kWallIds[] = {0x10, 0x17, 0x1d, 1, 2, 0x12d};
        h.wallId = rng.Pick(kWallIds);
        h.linkKind = int32_t(rng.Below(6));
        h.curvedPool = {int32_t(rng.Below(50)), {int32_t(rng.Below(6)) + 3, int32_t(rng.Below(6)) + 3, 0}, rng.Below(4)};
        h.hasCurvedPool = rng.Chance(50);
        h.knowsCurvedPool = rng.Chance(90);
        h.minLevel = -int32_t(rng.Below(3));
        h.levels = int32_t(rng.Below(5)) + 1;
        h.contains = mask() | mask();
        h.gabled = mask();
        h.sameHeight = mask();

        // Objects of all the kinds the tool tells apart.
        static constexpr int32_t kKinds[] = {4, 4, 0xa, 0xb, 0xc, 0xd};
        for (FakeObject &object : W().object) {
            object.attribute[0x3b] = uint16_t(rng.Chance(20) ? 0x76 : 0xa7); // the tool always takes the latter
            object.kind = rng.Pick(kKinds);
        }
    }
};

struct MadeTool : MadeLotTool<Hammer> {
    MadeTool(difftest::Context &ctx, Rng &rng) : MadeLotTool(ctx, 0x6af361, 0x6af380)
    {
        // With another tool's name shown, as the eyedropper does, this one would say something at slot 20.
        Replace(20, kToolSlots, [](void *, void *, const cIGZString *text, int32_t style) -> void {
            Log("tooltip %s, %#x", text->ToChar(), style);
        });
        AnyApartment(*this, rng, 6);
    }
    ~MadeTool()
    {
        // Pushed ones are held by the undo manager, and their children by them; the others have been shut down.
        for (cTSUserToolUndoable *const record : gMadeRecords) {
            Log("%s record of state %u, held %u times", gClasses[ClassIndexOf(record)].name, record->mState, record->mRefCount);
        }
        for (cTSUserToolUndoable *const record : gMadeRecords) record->Release();
        gMadeRecords.clear();
    }
    void LogState()
    {
        Hammer *const tool = Get();
        Log("tool: roof %d at %s, has %d kind %u", tool->mRoofId, Words(&tool->mRoofPoint, 3).c_str(), tool->mHasTarget,
            tool->mKind);
        Log("tile %d %d %d/%d, object %s", tool->mTile.x, tool->mTile.y, tool->mTile.level, tool->mTile.segments,
            Name(tool->mObject.Get()).c_str());
    }
};

// ---- targets ----

inline void TakeObject(MadeTool &tool, Rng &rng)
{
    tool->mObject.Assign(reinterpret_cast<nTSSG::cIObject *>(&W().model[rng.Below(kObjects)]));
}
inline void TakeTile(MadeTool &tool, Rng &rng)
{
    tool->mTile = AnyTile(rng);
    tool->mTile.level = int32_t(rng.Below(5)) - 2;
}
inline void TakeWall(MadeTool &tool, Rng &rng)
{
    static constexpr float kEnds[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};
    const float x = float(3 + rng.Below(6)), y = float(3 + rng.Below(6));
    const auto level = int32_t(rng.Below(4)) - 1;
    const auto &end = kEnds[rng.Below(4)];
    tool->mSegment = {{x, y, level}, {x + end[0], y + end[1], level}};
    if (rng.Chance(50)) std::swap(tool->mSegment.from, tool->mSegment.to);
    tool->mKind = rng.Chance(70) ? Eyedropper::kWallPattern : Eyedropper::kWallPart;
    // The pattern of the wall's side that the mouse is over: the one the segment has, or the other side's.
    tool->mWallPattern = rng.Chance(70) ? kPatterns[SegmentHash(&tool->mSegment) % std::size(kPatterns)] : rng.Pick(kPatterns);
}
inline void TakeRoof(MadeTool &tool, Rng &rng)
{
    tool->mRoofId = int32_t(rng.Below(kRoofs));
    tool->mRoofPoint = {rng.Quarter(3, 24), rng.Quarter(3, 24), int32_t(Bits(rng.Quarter(0, 24)))};
}

} // namespace hammerfx
