// Differential tests for the object tool itself (src/ts/cTSUserToolObject.h, vtable 0xde83fc): making and destroying it, and
// its slots (src/ts/cTSUserToolObject.size.cpp, cTSUserToolObjectMoving.size.cpp and cTSUserToolObjectRecords.size.cpp).
//
// The world: tests/user_tool_object_fx.h, with the services the slots ask for besides (Services below). A slot is called
// through the table of its side, the original's or the one our compiler makes, or on our side through the hook's entry. The
// tool's other slots log their arguments and answer from the seed; a slot that no test expects ends the run, so an entry that
// went back through the table shows. The non-virtual helpers have tests of their own (ts_user_tool_object_helpers.cpp and its
// neighbours): most are stood in on both sides and log what they are asked for; the questions about objects run for real.
//
// 0x67ad3a narrowed: the tool has the record in hand, 0x67ad46 and 0x67ad4e call through it unchecked.
// 0x67b508 narrowed: the object table is there, 0x3abe84 calls through it unchecked.
// 0x67b57e narrowed: the record in hand has an object, 0x67b646 calls through it unchecked.
// 0x67aece narrowed: a record in hand has an object, 0x67af10 calls through it unchecked.
// 0x67f661 narrowed: both records are there, each with an object, 0x67f75b and 0x67f784 call through them unchecked.
// 0x67fe65 narrowed: both records are there, 0x67feb7 and 0x67ff48 hand them to GetPosition unchecked.
// 0x680ec5 narrowed: both records are there, 0x680f36 hands the one in hand to PickUpObject unchecked.
// 0x681e95 narrowed: the record in hand is there, 0x682060 hands it to PlaceAt unchecked.
// 0x682095 narrowed: the record in hand has an object, 0x6820ae calls through it unchecked.
#include "fuzz_helpers.h"
#include "user_tool_made_fx.h"

#include "app/AppServices2.h"
#include "gz/cIGZPropertySet.h"
#include "misc/ClassesRound3.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZMessage2Standard.h"
#include "sg/SGNodeInterfaces.h"
#include "ts/ObjectPlacementPermissions.h"
#include "ts/ObjectToolQueries.h"
#include "ts/OwnedObjects.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cTSUserToolUndoableFloorElevation.h"
#include "ts/cTSUserToolUndoableFloorPattern.h"
#include "ts/cTSUserToolUndoableModularStairs.h"
#include "ts/cTSUserToolUndoableWall.h"
#include "ui/ObjectRewards.h"
#include "ui/RewardProducts.h"
#include "world/WorldStructureQueries.h"

#include <array>
#include <cstdint>
#include <cstring>

using namespace madefx;
using Report = ObjectPlacement::SnapErrorReport;
using ObjectPlacement::SnapState;

// Our tables, by their names for the linker: a tool can't be made before the test world has its allocator.
#pragma comment(linker, "/alternatename:_ObjectToolTable=??_7cTSUserToolObject@@6B@")
#pragma comment(linker, "/alternatename:_GroundBasedTable=??_7cTSUserToolGroundBased@@6B@")
extern "C" void *const ObjectToolTable[], *const GroundBasedTable[];

namespace {

using ObjectTool = cTSUserToolObject;
using Adapters = cTSUserToolObjectAdapters;
using Helpers = UserToolBuyBuildHelpers;
using Record = cTSUserToolUndoableObject;
using nTSWorld::LayerVertex;
using nTSWorld::WorldTile;
using worldmath::TileQuadrant;

constexpr uint32_t kTrials = 3000;

const void *OwnToolTable() { return ObjectToolTable; }
const vtpair::Entry kPairs[] = {{"cTSUserToolObject", ObjectTool::kVTable, &OwnToolTable}};
REGISTER_VT_PAIRS(kPairs);

// ---- what the slots ask for ----

// What answers yes or no; the first time and after that.
enum Question {
    kFloorPicked, kLevelPicked, kSceneAgain, kDeckAbove, kBaseHandled, kShutDown, kStarted, kFree, kPicksUp, kSeveral,
    kIsFireplace, kSeries, kPlacingNew, kAffords, kCreatesTool, kPlaces, kOnPost, kOnRoof, kTurns, kCommits, kFaces, kFixture,
    kLevel, kMayLeave, kMayDelete, kMayMove, kFitsSlot, kListed, kFindsSlot, kMoves, kWallEnds, kDivides, kZone, kDeckTile,
    kDeckKind, kCreates, kTakes, kDeletes, kPlacesRecord, kDeletesModel, kReports, kReward, kCareer, kSwaps, kQuestions,
};
struct Services {
    Plain toolbar, roofs, fences, floors, camera, testing, catalog, pattern, variant, stranger;
    alignas(8) uint8_t roof[sizeof(nTSWorld::tRoofObject)];
    nTSWorld::tRoofObject *Roof() { return reinterpret_cast<nTSWorld::tRoofObject *>(roof); }

    std::array<std::array<bool, 2>, kQuestions> yes;
    std::array<int, kQuestions> asked;
    int32_t panelMode, view, roofPicked;
    bool showsNames, quarterTiles, snaps, eighths, noTesting;
    bool noFences, noFloors, noScene, noCamera, noPattern, noRoof;
    uint32_t ridges, posts, fencePosts; // bit (hash of the place)
    float postHeight, viewed[7], hit[3];
    uint32_t guid;
    FakeModel *picked;
    FakeObject *atVertex, *container;
    int16_t slot;
    float footprint[4]; // from the object's place
};
Services gServices;
Services &S() { return gServices; }
bool Yes(Question question)
{
    const int time = S().asked[question]++;
    return S().yes[question][time ? 1 : 0];
}
uint32_t Answer(Question question) { return fuzz::DirtyBool(Yes(question)); }

std::string At(const void *position) { return Words(position, 3); }

FootprintCache *FootprintOf(const FakeObject *, const float *position, int32_t facing)
{
    static float rect[4];
    static FootprintCache cache;
    const float turned = float(facing % 2) * 0.5f;
    cache = {rect, rect + 4, rect + 4, position[0] - S().footprint[0] - turned, position[1] - S().footprint[1],
             position[0] + S().footprint[2], position[1] + S().footprint[3] + turned};
    return &cache;
}

// Changes to the other object of the pair, if both records have one.
void SwapShown()
{
    if (!Tool()->mUndoable || !Tool()->mLinkedUndoable) return;
    if (!gWorld.record[0].Object()->mObject || !gWorld.record[1].Object()->mObject) return;
    Tool()->mLinkedObjectActive = !Tool()->mLinkedObjectActive;
}

// ---- the tables ----

struct SlotTables {
    Table toolbar, roofs, fences, floors, camera, testing, catalog, pattern, variant, stranger;
    Table worldDb = T().worldDb, sceneSystem = T().sceneSystem, sceneManager = T().sceneManager, partitions = T().partitions,
          globals = T().globals, tool = T().tool;

    SlotTables();
    void Install()
    {
        World &w = gWorld;
        Services &s = gServices;
        Place(s.toolbar, toolbar, "toolbar");
        Place(s.roofs, roofs, "roofs");
        Place(s.fences, fences, "fences");
        Place(s.floors, floors, "floors");
        Place(s.camera, camera, "camera");
        Place(s.testing, testing, "testing");
        Place(s.catalog, catalog, "catalog");
        Place(s.pattern, pattern, "pattern");
        Place(s.variant, variant, "variant");
        Place(s.stranger, stranger, "stranger");
        w.worldDb.vt = worldDb.Slots();
        w.sceneSystem.vt = sceneSystem.Slots();
        w.sceneManager.vt = sceneManager.Slots();
        w.partitions.vt = partitions.Slots();
        w.globals.vt = globals.Slots();
    }

private:
    void FillTool();
};

SlotTables::SlotTables()
{
    for (Table *table : {&testing, &stranger}) Refs(*table);
    toolbar.On(23, [](Plain *, void *) -> int32_t { return S().panelMode; })
        .On(28, [](Plain *, void *) -> int32_t { return S().view; })
        .On(34, [](Plain *, void *) -> uint32_t { return fuzz::DirtyBool(S().showsNames); })
        .On(53, [](Plain *, void *, uint32_t on) -> void { Log("quarter tiles %u", on & 0xff); })
        .On(56, [](Plain *, void *) -> uint32_t { return fuzz::DirtyBool(S().snaps); })
        .On(58, [](Plain *, void *) -> uint32_t { return fuzz::DirtyBool(S().quarterTiles); });
    roofs
        .On(25, [](Plain *, void *, int32_t id) -> void * {
            if (id != Tool()->mPickedRoofId) Die("roof", std::to_string(id).c_str());
            return S().noRoof ? nullptr : S().Roof();
        })
        .On(30, [](Plain *, void *, int32_t id, float x, float y, int32_t level, uint32_t interpolate) -> float {
            Log("height of roof %d at %g %g %d, %u", id, x, y, level, interpolate & 0xff);
            return x * 0.5f + y * 0.25f + float(level) * 3.0f;
        })
        .On(33, [](Plain *, void *, int32_t id, float x, float y, int32_t level) -> uint8_t {
            const float at[3] = {x, y, FromBits(level)};
            return Bit(S().ridges, PointHash(at) + uint32_t(id)) ? 4 : 0;
        });
    fences.On(18, [](Plain *, void *, const LayerVertex *at) -> uint32_t {
        return fuzz::DirtyBool(Bit(S().fencePosts, PointHash(&at->x)));
    });
    floors.On(10, [](Plain *, void *, uint32_t show, uint32_t local, float scale) -> void {
        Log("floor grid %u %u %g", show & 0xff, local & 0xff, scale);
    });
    camera.On(140, [](Plain *, void *, float *out, uint32_t index) -> void * {
        Log("view %u", index);
        std::memcpy(out, S().viewed, sizeof(S().viewed));
        return out;
    });
    // The manager of properties and its set are one here.
    testing.On(3, [](Plain *self, void *) -> void * { return self; })
        .On(9, [](Plain *, void *, const GZServiceString *key, gz::AnyBoolean *out) -> bool {
            if (std::strcmp(key->c_str(), "allow45DegreeAngleOfRotation") != 0) Die("setting", key->c_str());
            out->mValue = S().eighths;
            return true;
        });
    catalog.On(43, [](Plain *, void *, uint32_t kind) -> void * {
        if (kind != 1) Die("default pattern", std::to_string(kind).c_str());
        return S().noPattern ? nullptr : &S().pattern;
    });
    pattern.On(7, [](Plain *, void *) -> void * { return &S().pattern; }); // the name's address is all that counts
    variant.On(78, [](Plain *, void *) -> uint32_t * { return &S().guid; });
    stranger.On(0, [](Plain *, void *, uint32_t iid, void **) -> uint32_t {
        Log("asked for %#x", iid);
        return fuzz::DirtyBool(false);
    });

    worldDb.On(36, [](Plain *, void *) -> void * { return &S().roofs; })
        .On(40, [](Plain *, void *, void **out) -> void * {
            *out = &W().worldDb; // a name again
            return out;
        })
        .On(71, [](Plain *, void *, const WorldTile *tile) -> uint32_t {
            return fuzz::DirtyBool(Bit(W().inWorld, TileHash(tile)));
        });
    sceneSystem.On(33, [](Plain *, void *) -> void * { return S().noScene ? nullptr : &W().sceneManager; })
        .On(35, [](Plain *, void *) -> void * { return S().noFences ? nullptr : &S().fences; })
        .On(38, [](Plain *, void *) -> void * { return S().noFloors ? nullptr : &S().floors; });
    sceneManager.On(18, [](Plain *, void *) -> void * { return S().noCamera ? nullptr : &S().camera; });
    partitions
        .On(59, [](Plain *, void *, const LayerVertex *at) -> uint32_t {
            return fuzz::DirtyBool(Bit(S().posts, PointHash(&at->x)));
        })
        .On(65, [](Plain *, void *, const LayerVertex *at) -> uint32_t { return PointHash(&at->x) + 1; });
    globals.On(16, [](Plain *, void *) -> void * { return &S().catalog; });
    FillTool();
}

// The tool's own slots, as the others call them.
void SlotTables::FillTool()
{
    tool.On(20, [](void *, void *, cIGZString *text, int32_t style) -> void { Log("tooltip %s %d", text->ToChar(), style); })
        .On(22, [](void *, void *) -> void { Log("no tooltips"); })
        .On(41, [](void *, void *, uint32_t on) -> void { Log("handles event 10: %u", on & 0xff); })
        .On(49, [](void *, void *) -> void { Log("deactivate"); })
        .On(51, [](void *, void *) -> uint32_t { return Answer(kFree); })
        .On(52, [](void *, void *, int32_t x, int32_t y, float *hit, float *distance) -> void * {
            Log("pick at %d %d, %d %d", x, y, hit != nullptr, distance != nullptr);
            if (!S().picked) return nullptr;
            if (hit) std::memcpy(hit, S().hit, sizeof(S().hit));
            return S().picked;
        })
        .On(53, [](void *, void *, void *record) -> void { Log("push %s", Name(record).c_str()); })
        .On(54, [](void *, void *, uint32_t atCenter) -> void { Log("error tooltip %u", atCenter & 0xff); })
        .On(63, [](void *, void *, int32_t cost) -> uint32_t {
            Log("affords %d", cost);
            return Answer(kAffords);
        })
        .On(64, [](void *, void *, const GroundCursorPos *position, uint32_t force) -> void {
            Log("cursor at %s, %u", At(position).c_str(), force & 0xff);
        })
        .On(65, [](void *, void *) -> uint32_t {
            Log("start listening");
            return Answer(kStarted);
        })
        .On(66, [](void *, void *) -> uint32_t {
            Log("create records");
            return Answer(kCreatesTool);
        })
        .On(68, [](void *, void *, int32_t x, int32_t y) -> uint32_t {
            Log("pick up at %d %d", x, y);
            return Answer(kTakes);
        })
        .On(69, [](void *, void *) -> uint32_t {
            Log("create object");
            return Answer(kCreatesTool);
        })
        .On(71, [](void *, void *, const GroundCursorPos *position) -> uint32_t {
            Log("place at %s", At(position).c_str());
            return Answer(kPlaces);
        })
        .On(72, [](void *, void *, void *object, const GroundCursorPos *position) -> uint32_t {
            Log("%s on a post at %s", Name(object).c_str(), At(position).c_str());
            return Answer(kOnPost);
        })
        .On(73, [](void *, void *, void *object, const GroundCursorPos *position) -> uint32_t {
            Log("%s on a roof at %s", Name(object).c_str(), At(position).c_str());
            return Answer(kOnRoof);
        })
        .On(74, [](void *, void *, const int32_t *facing) -> uint32_t {
            Log("rotate to %d", *facing);
            auto *const object = static_cast<FakeObject *>(Tool()->ActiveObject());
            const bool turns = Yes(kTurns);
            if (object && turns) object->attribute[1] = uint16_t(*facing);
            return fuzz::DirtyBool(turns);
        })
        .On(75, [](void *, void *, int32_t steps) -> uint32_t {
            Log("rotate by %d", steps);
            return Answer(kTurns);
        })
        .On(76, [](void *, void *) -> uint32_t {
            Log("commit");
            return Answer(kCommits);
        })
        .On(77, [](void *, void *) -> uint32_t {
            Log("face the camera");
            return Answer(kFaces);
        })
        .On(78, [](void *, void *) -> void { Log("record"); })
        .On(79, [](void *, void *, void *object, uint32_t on) -> void { Log("%s on roof %u", Name(object).c_str(), on & 0xff); })
        .On(80, [](void *, void *, void *model) -> uint32_t {
            Log("may pick up %s", Name(model).c_str());
            if (Yes(kReports)) Tool()->mSnapState.Add(Report(0x55, &W().object[1], 0));
            return Answer(kPicksUp);
        })
        .On(81, [](void *, void *) -> uint32_t {
            Log("may place another");
            return Answer(kSeveral);
        })
        .On(82, [](void *, void *) -> uint32_t { return fuzz::DirtyBool(Tool()->mPlacesMore); })
        .On(83, [](void *, void *, uint32_t guid) -> uint32_t {
            Log("in series %u", guid);
            return Answer(kSeries);
        })
        .On(84, [](void *, void *) -> uint32_t { return Answer(kPlacingNew); })
        .On(88, [](void *, void *, const GroundCursorPos *position) -> void { Log("icons at %s", At(position).c_str()); })
        .On(89, [](void *, void *) -> int32_t { return 321; })
        .On(90, [](void *, void *, void *record) -> void { Log("%s has its object", Name(record).c_str()); })
        .On(91, [](void *, void *, GroundCursorPos *out, const GroundCursorPos *in) -> void * {
            const GroundCursorPos snapped{std::floor(in->x * 2.0f) * 0.5f, std::floor(in->y * 2.0f) * 0.5f, in->level};
            *out = snapped;
            return out;
        })
        .On(92, [](void *, void *, void *object) -> uint32_t {
            Log("fireplace or elevator %s", Name(object).c_str());
            return Answer(kIsFireplace);
        })
        .On(93, [](void *, void *, void *object) -> void { Log("the tool for %s", Name(object).c_str()); })
        .On(94, [](void *, void *) -> void { Log("commit foundation"); })
        .On(95, [](void *, void *, void *record) -> void { Log("push the object's %s", Name(record).c_str()); });
}
SlotTables &Tables()
{
    static SlotTables tables;
    return tables;
}

// ---- stand-ins ----

struct Stand {
    // The slots of the tool's bases.
    static void __fastcall Activate(void *, void *) { Log("base activate"); }
    static void __fastcall Deactivate(void *, void *) { Log("base deactivate"); }
    static void __fastcall Button(void *, void *, uint32_t event, const int32_t *at)
    {
        Log("base event %u at %d %d", event, at[0], at[1]);
    }
    static uint32_t __fastcall Init(void *, void *, uint32_t word)
    {
        Log("base init %u", word);
        return Answer(kStarted);
    }
    static uint32_t __fastcall Slot10(void *, void *, cIGZMessage2Standard *message, uint32_t handled)
    {
        Log("base message %#x %u", message->GetType(), handled & 0xff);
        return Yes(kBaseHandled) ? 0x101 : 0;
    }
    static uint32_t __fastcall Shutdown(void *, void *)
    {
        Log("base shutdown");
        return Answer(kShutDown);
    }
    static uint32_t __fastcall PickFloor(void *, void *, int32_t x, int32_t y, float *out, uint32_t underground)
    {
        Log("base pick at %d %d, %u", x, y, underground & 0xff);
        const float at[3] = {float(x) * 0.5f, float(y) * 0.5f, FromBits(1)};
        std::memcpy(out, at, sizeof(at));
        return Answer(kFloorPicked);
    }
    static uint32_t __fastcall PickLevel(void *, void *, int32_t x, int32_t y, int32_t level, float *out)
    {
        Log("base pick at %d %d level %d", x, y, level);
        const float at[3] = {float(x) * 0.25f, float(y) * 0.5f, FromBits(level)};
        std::memcpy(out, at, sizeof(at));
        return Answer(kLevelPicked);
    }
    static void __fastcall Listen(const MessageIdSet *ids, void *, void *target, void *server)
    {
        for (const uint32_t id : *ids) Log("%s listens to %#x of %s", Name(target).c_str(), id, Name(server).c_str());
    }
    static void __fastcall StopListening(const MessageIdSet *ids, void *, void *target, void *server)
    {
        for (const uint32_t id : *ids) Log("%s stops listening to %#x of %s", Name(target).c_str(), id, Name(server).c_str());
    }

    // The tool's helpers.
    static void __fastcall UpdateGrabOffset(void *, void *) { Log("grab offset at %s", At(&Tool()->mPosition).c_str()); }
    static void __fastcall UpdateCursor(void *, void *) { Log("cursor %d of %u", Tool()->mCursorFacing, Tool()->mDefaultCursor); }
    static void __fastcall TurnToValidFacing(void *, void *)
    {
        Log("turn to a valid facing");
        if (Yes(kSwaps)) SwapShown();
    }
    static void __fastcall FaceRoad(void *, void *) { Log("face the road"); }
    static void __fastcall KeepInside(void *, void *, GroundCursorPos *position)
    {
        Log("keep inside %s", At(position).c_str());
        position->x += 3.0f;
    }
    static int32_t __fastcall PickRoof(void *, void *, int32_t x, int32_t y, WorldPoint *out)
    {
        Log("roof under %d %d, over %s", x, y, At(out).c_str());
        if (S().roofPicked >= 0) *out = {float(x) + 1.0f, float(y) + 2.0f, 4};
        return S().roofPicked;
    }
    static uint32_t __fastcall PickScene(void *, void *, int32_t x, int32_t y, WorldPoint *out)
    {
        Log("scene under %d %d, over %s", x, y, At(out).c_str());
        *out = {float(x) - 1.0f, float(y) - 2.0f, -1};
        return Answer(kSceneAgain);
    }
    static void __fastcall PickUpStairs(void *, void *, const GroundCursorPos *at) { Log("stairs from %s", At(at).c_str()); }
    static void __fastcall BuildStairs(void *, void *, const GroundCursorPos *at) { Log("stairs at %s", At(at).c_str()); }
    static void __fastcall FootprintRun(void *, void *, const GroundCursorPos *at) { Log("run at %s", At(at).c_str()); }
    static void __fastcall FootprintRoom(void *, void *, const GroundCursorPos *at) { Log("room at %s", At(at).c_str()); }
    static void __fastcall RemoveWalls(void *, void *, const GroundCursorPos *at) { Log("no walls at %s", At(at).c_str()); }
    static void __fastcall Fit(void *, void *, const GroundCursorPos *at, const int32_t *facing)
    {
        Log("fit at %s facing %d", At(at).c_str(), *facing);
    }
    static void __fastcall EndPosts(void *, void *) { Log("end posts"); }
    static void __fastcall DeleteActive(void *, void *) { Log("delete the active object"); }
    static uint32_t __fastcall DeleteObjectOf(void *, void *, void *model)
    {
        Log("delete the object of %s", Name(model).c_str());
        return Answer(kDeletesModel);
    }
    static void __fastcall EndPlacement(void *, void *, uint32_t revert)
    {
        Log("end placement %u", revert & 0xff);
        if (Yes(kSwaps)) SetRecordObject(1, nullptr); // as fresh records have none
    }
    static void __fastcall Revert(void *, void *) { Log("revert surroundings"); }
    static void __fastcall PostPickedUp(void *, void *, void *object) { Log("picked up %s", Name(object).c_str()); }
    static void __fastcall ShowInside(void *, void *, void *world, const WorldPoint *at, void *object)
    {
        Log("show %s of %s at %s", Name(object).c_str(), Name(world).c_str(), At(at).c_str());
    }
    static void __fastcall AddIcons(void *, void *) { Log("add icons"); }
    static void __fastcall ShowIcons(void *, void *, uint32_t which) { Log("show icons %u", which); }
    static void __fastcall MoveIcons(void *, void *, uint32_t index, const float *position, const float *rotation)
    {
        Log("icons %u at %s turned %s", index, Words(position, 3).c_str(), Words(rotation, 4).c_str());
    }
    static void __fastcall ClearIcons(void *, void *) { Log("clear icons"); }
    static void __fastcall UseMaterials(void *, void *, void *first, void *second)
    {
        Log("materials %s %s", Name(first).c_str(), Name(second).c_str());
    }

    // The object's record.
    static uint32_t __fastcall CreateObject(FakeUndoable *record, void *, uint32_t guid)
    {
        Log("%s creates %u", Name(record).c_str(), guid);
        return Answer(kCreates);
    }
    static uint32_t __fastcall TurnObject(FakeUndoable *record, void *, const int32_t *facing)
    {
        Log("%s turns to %d", Name(record).c_str(), *facing);
        return Answer(kTurns);
    }
    static uint32_t __fastcall TakeObject(FakeUndoable *record, void *, void *object)
    {
        Log("%s takes %s", Name(record).c_str(), Name(object).c_str());
        return Answer(kTakes);
    }
    static uint32_t __fastcall PlaceInSlot(FakeUndoable *record, void *, void *container, uint32_t slot)
    {
        Log("%s into %s %d", Name(record).c_str(), Name(container).c_str(), int16_t(slot));
        return Answer(kPlacesRecord);
    }
    static uint32_t __fastcall DeleteObject(FakeUndoable *record, void *)
    {
        Log("%s deletes", Name(record).c_str());
        return Answer(kDeletes);
    }
    static uint32_t __fastcall PlaceRecord(FakeUndoable *record, void *, const GroundCursorPos *at, float height)
    {
        Log("%s at %s height %08x", Name(record).c_str(), At(at).c_str(), Bits(height));
        return Answer(kPlacesRecord);
    }
    static void __fastcall PostSupport(FakeUndoable *record, void *, uint32_t added)
    {
        Log("%s support %u", Name(record).c_str(), added & 0xff);
    }

    // Members in the game that are free functions here.
    static void __fastcall Shortcuts(void *, void *, uint32_t on) { Log("shortcuts %u", on & 0xff); }
    static uint32_t __fastcall EnsureLevel(void *, void *, int32_t level)
    {
        Log("level %d", level);
        return Answer(kLevel);
    }
    static void __fastcall SnapErrors(void *, void *, const SnapState *state, uint32_t flag)
    {
        Log("errors of %s %u", Stands::StateName(state), flag);
    }
    static void __fastcall PostChild(void *self, void *, void *child)
    {
        Log("%s then %s", Name(self).c_str(), Name(child).c_str());
    }
    static void __fastcall PreChild(void *self, void *, void *child)
    {
        Log("%s before %s", Name(child).c_str(), Name(self).c_str());
    }
    static uint32_t __fastcall Fixture(void *, void *, void *object, uint32_t subLot, uint32_t baseLot)
    {
        Log("fixture %s %u %u", Name(object).c_str(), subLot & 0xff, baseLot & 0xff);
        return Answer(kFixture);
    }
    static uint32_t __fastcall Affords(void *, void *, int32_t cost)
    {
        Log("money for %d", cost);
        return Answer(kAffords);
    }
    static ScopedRef *__fastcall Testing(ScopedRef *ref, void *)
    {
        ref->mObject = S().noTesting ? nullptr : &S().testing;
        if (ref->mObject) S().testing.count.Add();
        return ref;
    }
    static ScopedRef &__cdecl OurTesting(ScopedRef &ref) { return *Testing(&ref, nullptr); }

    // Free functions on both sides.
    static void FileReport(SnapState *state, void *object)
    {
        if (state && Yes(kReports)) state->Add(Report(0x44, static_cast<FakeObject *>(object), 0));
    }
    static uint32_t __cdecl MayLeave(void *object, SnapState *state)
    {
        Log("may leave %s %s", Name(object).c_str(), Stands::StateName(state));
        return Answer(kMayLeave);
    }
    static uint32_t __cdecl MayDelete(void *object, SnapState *state)
    {
        Log("may delete %s %s", Name(object).c_str(), Stands::StateName(state));
        FileReport(state, object);
        return Answer(kMayDelete);
    }
    static uint32_t __cdecl FitsSlot(void *object, void *container, uint32_t slot, SnapState *state)
    {
        Log("%s fits %s %d %s", Name(object).c_str(), Name(container).c_str(), int16_t(slot), Stands::StateName(state));
        FileReport(state, object);
        return Answer(kFitsSlot);
    }
    static uint32_t __cdecl MayMove(void *object, const float *position, float size, SnapState *state)
    {
        Log("may move %s to %s %08x %s", Name(object).c_str(), At(position).c_str(), Bits(size), Stands::StateName(state));
        FileReport(state, object);
        return Answer(kMayMove);
    }
    static uint32_t __cdecl Listed(void *object, const float *position, const void *rooms, SnapState *state)
    {
        if (rooms != &Tool()->mDisabledObjectIds) Die("rooms", Name(rooms).c_str());
        Log("listed %s at %s %s", Name(object).c_str(), At(position).c_str(), Stands::StateName(state));
        FileReport(state, object);
        return Answer(kListed);
    }
    static uint32_t __cdecl FindSlot(const WorldTile *tile, int32_t lastSlot, int32_t lastContainerId, void *object,
                                     uint32_t cycle, void **container, int16_t *slot)
    {
        Log("slot on %d %d %d after %d of %d for %s, %u", tile->x, tile->y, tile->level, lastSlot, lastContainerId,
            Name(object).c_str(), cycle);
        if (!Yes(kFindsSlot)) return fuzz::DirtyBool(false);
        *container = S().container;
        *slot = S().slot;
        return fuzz::DirtyBool(true);
    }
    static void __cdecl PlacementEnded() { Log("placement ended"); }
    static uint32_t __cdecl Refresh(void *object)
    {
        Log("refresh %s", Name(object).c_str());
        return Answer(kMoves);
    }
    static float __cdecl Highest(float x, float y, int32_t level) { return x * 0.5f - y * 0.25f + float(level) * 3.0f; }
    static void __cdecl Owned(uint32_t guid, void *owner, const WorldPoint *at)
    {
        Log("an object of %#x for %s at %s", guid, Name(owner).c_str(), At(at).c_str());
    }
    static void __cdecl Mark(void *object, uint32_t on) { Log("%s marked %u", Name(object).c_str(), on & 0xff); }
    static void __stdcall ModelValid(void *model, uint32_t valid) { Log("%s valid %u", Name(model).c_str(), valid & 0xff); }
    static uint32_t __cdecl WallEnds(const float *) { return Answer(kWallEnds); }
    static void LogQuadrant(const char *what, const TileQuadrant *tile)
    {
        Log("%s %d %d %d/%d", what, tile->x, tile->y, tile->level, tile->quadrant);
    }
    static uint32_t __cdecl BelowDeck(const TileQuadrant *tile)
    {
        LogQuadrant("deck over", tile);
        return Answer(kDeckAbove);
    }
    static uint32_t __cdecl DeckTile(const TileQuadrant *tile)
    {
        LogQuadrant("deck at", tile);
        return Answer(kDeckTile);
    }
    static uint32_t __cdecl DeckKind(const TileQuadrant *tile)
    {
        LogQuadrant("raised deck at", tile);
        return Answer(kDeckKind);
    }
    static uint32_t __cdecl Structure(const TileQuadrant *tile, void *subject)
    {
        LogQuadrant("structure at", tile);
        if (subject) Die("structure", "subject");
        return fuzz::DirtyBool(Bit(W().deckTiles, uint32_t(tile->x * 3 + tile->y * 5)));
    }
    static uint32_t __cdecl Zone(const WorldPoint *point, uint32_t flags)
    {
        Log("zone %u at %s", flags, At(point).c_str());
        return Answer(kZone);
    }
    static float *__cdecl PositionOf(float *out, void *object, const float *point, const int32_t *facing)
    {
        Log("%s would be at %s facing %d", Name(object).c_str(), At(point).c_str(), *facing);
        out[0] = point[0] + 0.5f, out[1] = point[1] - 0.5f, out[2] = float(*facing);
        return out;
    }
    static void *__cdecl AtVertex(const LayerVertex *vertex)
    {
        Log("object at vertex %s", At(&vertex->x).c_str());
        return S().atVertex;
    }
    static uint32_t __cdecl Divides(const uint32_t *id)
    {
        Log("post %u", *id);
        return Answer(kDivides);
    }
    static float __cdecl PostHeight(const uint32_t *id) { return *id ? S().postHeight : -1.0f; }
    static uint32_t __cdecl Reward(void *object)
    {
        Log("reward %s", Name(object).c_str());
        return Answer(kReward);
    }
    static uint32_t __cdecl Career(void *object)
    {
        Log("career reward %s", Name(object).c_str());
        return Answer(kCareer);
    }
};

// A stand-in for a member in the game that is a static function here: it takes the object first, or not at all.
template <auto Code> struct AsFree;
template <class R, class S, class... A, R(__fastcall *Code)(S, void *, A...)> struct AsFree<Code> {
    static R __cdecl WithSelf(S self, A... arguments) { return Code(self, nullptr, arguments...); }
    static R __cdecl WithoutSelf(A... arguments) { return Code(nullptr, nullptr, arguments...); }
};
struct HelperStandIn {
    shape::CodePatch image, ours;
    template <class Ours, class Member, class Free>
    HelperStandIn(uint32_t rva, Ours replacement, Member member, Free free)
        : image(rva, shape::CodeOf(member)), ours(shape::CodeOf(replacement), shape::CodeOf(free))
    {
    }
};
template <class M> void *BaseBody(M member) { return shape::VirtualMemberCode(member, GroundBasedTable); }

struct SlotStandIns {
    using Ground = cTSUserToolGroundBased;
    using Tool = ObjectTool;
    shape::StandIn activate{0x78eb3c, BaseBody(&Ground::OnActivateTool), &Stand::Activate};
    shape::StandIn deactivate{0x78eb4b, BaseBody(&Ground::OnDeactivateTool), &Stand::Deactivate};
    shape::StandIn button{0x78eb62, BaseBody(&Ground::OnButtonEvent), &Stand::Button};
    shape::StandIn init{0x78e15f, BaseBody(&Ground::Init), &Stand::Init};
    shape::StandIn slot10{0x78e56c, BaseBody(&Ground::UnidentifiedSlot10), &Stand::Slot10};
    shape::StandIn shutdown{0x78db1c, BaseBody(&Ground::Shutdown), &Stand::Shutdown};
    shape::StandIn pickFloor{0x78d6c3, BaseBody(&Ground::PickFloorOrTerrain), &Stand::PickFloor};
    shape::StandIn pickLevel{0x78d6f0, BaseBody(&Ground::PickFloorAtLevel), &Stand::PickLevel};
    shape::StandIn listen{0x1c0458, &MessageIdSet::AddNotifications, &Stand::Listen};
    shape::StandIn stopListening{0x1c081e, &MessageIdSet::RemoveNotifications, &Stand::StopListening};

    shape::StandIn grab{0x682a4f, &Tool::UpdateGrabOffset, &Stand::UpdateGrabOffset};
    shape::StandIn cursor{0x682a15, &Tool::UpdateCursor, &Stand::UpdateCursor};
    shape::StandIn turn{0x67a351, &Tool::TurnToValidFacing, &Stand::TurnToValidFacing};
    shape::StandIn road{0x67a49d, &Tool::FaceRoad, &Stand::FaceRoad};
    shape::StandIn inside{0x67ebdf, &Tool::KeepInsideLotEdge, &Stand::KeepInside};
    shape::StandIn pickRoof{0x67e965, &Tool::PickRoofPosition, &Stand::PickRoof};
    shape::StandIn pickScene{0x67dfee, &Tool::PickScenePosition, &Stand::PickScene};
    shape::StandIn stairs{0x67e132, &Tool::PickUpStairsAndLandings, &Stand::PickUpStairs};
    shape::StandIn build{0x6804c1, &Tool::BuildStairsAndLandings, &Stand::BuildStairs};
    shape::StandIn run{0x681de2, &Tool::PlaceFootprintRun, &Stand::FootprintRun};
    shape::StandIn room{0x6822de, &Tool::PlaceFootprintRoom, &Stand::FootprintRoom};
    shape::StandIn walls{0x6801ae, &Tool::RemoveFootprintWalls, &Stand::RemoveWalls};
    shape::StandIn fit{0x682390, &Tool::FitSurroundings, &Stand::Fit};
    shape::StandIn endPosts{0x681c92, &Tool::PlaceEndPosts, &Stand::EndPosts};
    shape::StandIn deleteActive{0x67b275, &Tool::DeleteActiveObject, &Stand::DeleteActive};
    shape::StandIn deleteObjectOf{0x6812d4, &Tool::DeleteObjectOf, &Stand::DeleteObjectOf};
    shape::StandIn endPlacement{0x67a9c6, &Tool::EndPlacement, &Stand::EndPlacement};
    shape::StandIn revert{0x67a984, &Tool::RevertSurroundings, &Stand::Revert};
    shape::StandIn postPickedUp{0x67f07f, &Tool::PostObjectPickedUp, &Stand::PostPickedUp};
    shape::StandIn showInside{0x682919, &Tool::ShowModelInsideWorld, &Stand::ShowInside};
    shape::StandIn addIcons{0x67ad53, &Tool::AddPlacementIcons, &Stand::AddIcons};
    shape::StandIn showIcons{0x67ea47, &Tool::ShowPlacementIcons, &Stand::ShowIcons};
    shape::StandIn moveIcons{0x67d792, &Tool::MovePlacementIcons, &Stand::MoveIcons};
    shape::StandIn clearIcons{0x67e870, &Tool::ClearPlacementIcons, &Stand::ClearIcons};
    shape::StandIn materials{0x67ed6b, &Tool::UseMaterials, &Stand::UseMaterials};

    shape::StandIn createObject{0x6b66e3, &Record::CreateObject, &Stand::CreateObject};
    shape::StandIn turnObject{0x6b6860, &Record::TurnObject, &Stand::TurnObject};
    shape::StandIn takeObject{0x6b6878, &Record::PickUpObject, &Stand::TakeObject};
    shape::StandIn placeInSlot{0x6b68ed, &Record::PlaceInSlot, &Stand::PlaceInSlot};
    shape::StandIn deleteObject{0x6b6909, &Record::DeleteObject, &Stand::DeleteObject};
    shape::StandIn placeRecord{0x6b6981, &Record::PlaceAt, &Stand::PlaceRecord};
    shape::StandIn postSupport{0x6b6dc7, &Record::PostSupportChange, &Stand::PostSupport};

    HelperStandIn shortcuts{0x78d690, &Helpers::EnableToolShortcuts, &Stand::Shortcuts, &AsFree<&Stand::Shortcuts>::WithSelf};
    HelperStandIn ensureLevel{0x78ea2b, &Helpers::EnsureLevel, &Stand::EnsureLevel, &AsFree<&Stand::EnsureLevel>::WithSelf};
    HelperStandIn snapErrors{0x78e94f, &Helpers::ShowSnapErrors, &Stand::SnapErrors, &AsFree<&Stand::SnapErrors>::WithSelf};
    HelperStandIn postChild{0x78edc0, &Helpers::AddPostChild, &Stand::PostChild, &AsFree<&Stand::PostChild>::WithSelf};
    HelperStandIn preChild{0x78ee25, &Helpers::AddPreChild, &Stand::PreChild, &AsFree<&Stand::PreChild>::WithSelf};
    HelperStandIn fixture{0x78e3d4, &Helpers::IsApartmentFixture, &Stand::Fixture, &AsFree<&Stand::Fixture>::WithoutSelf};
    HelperStandIn affords{0x78e121, &Helpers::CanAfford, &Stand::Affords, &AsFree<&Stand::Affords>::WithoutSelf};
    HelperStandIn testing{0x1cbace, &as2::AcquireTestingService, &Stand::Testing, &Stand::OurTesting};

    shape::StandIn mayLeave{0x7981f2, &placementrules::CanLeaveObject, &Stand::MayLeave};
    shape::StandIn mayDelete{0x79825f, &placementrules::CanDeleteObject, &Stand::MayDelete};
    shape::StandIn fitsSlot{0x7983e6, &placementrules::CanPutInSlot, &Stand::FitsSlot};
    shape::StandIn mayMove{0x798558, &placementrules::CanMoveObjectTo, &Stand::MayMove};
    shape::StandIn listed{0x7eaed0, &placementrules::IsInListedRoom, &Stand::Listed};
    shape::StandIn findSlot{0x67b66f, &objecttool::FindSlotOnTile, &Stand::FindSlot};
    shape::StandIn placementEnded{0x67be06, &objecttool::PostPlacementEnded, &Stand::PlacementEnded};
    shape::StandIn refresh{0x67e9b5, &objecttool::RefreshTransform, &Stand::Refresh};
    shape::StandIn highest{0x67c89c, &objecttool::HighestCornerAround, &Stand::Highest};
    shape::StandIn owned{0x7979df, &objecttool::CreateOwnedObject, &Stand::Owned};
    shape::StandIn mark{0x67eb44, &objecttool::SetStateFlag80000OnParts, &Stand::Mark};
    shape::StandIn modelValid{0x67f341, &objecttool::SetModelValid, &Stand::ModelValid};
    shape::StandIn wallEnds{0x682aee, &objecttool::WallEndsAt, &Stand::WallEnds};
    shape::StandIn belowDeck{0x7e0430, &worldheights::IsLevelBelowDeckFoundation, &Stand::BelowDeck};
    shape::StandIn deckTile{0x7e0380, &worldheights::IsDeckFoundationTile, &Stand::DeckTile};
    shape::StandIn deckKind{0x7df850, &worldlot::AnyQuadrantIsDeckFoundationKind4, &Stand::DeckKind};
    shape::StandIn zone{0x7e1420, &worldheights::IsPointInLotRoadZone, &Stand::Zone};
    shape::StandIn positionOf{0x7e55c0, &worldheights::ObjectPositionAt, &Stand::PositionOf};
    shape::StandIn structure{0x7e1a00, &worldstructure::StructureNear, &Stand::Structure};
    shape::StandIn atVertex{0x7e3730, &worldobjects::ObjectAtVertex, &Stand::AtVertex};
    shape::StandIn divides{0x7ef430, &worldcatalog::FenceDividesRoomKind1, &Stand::Divides};
    shape::StandIn postHeight{0x7ef470, &worldcatalog::FenceRegionHeight, &Stand::PostHeight};
    shape::StandIn reward{0x777e55, static_cast<bool (*)(cITSObject *)>(&IsAspirationReward), &Stand::Reward};
    shape::StandIn career{0x777f30, static_cast<bool (*)(cITSObject *)>(&IsCareerReward), &Stand::Career};
};

// A cell of the game's for a scope.
class Cell {
public:
    Cell(uint32_t rva, const void *value) : mCell(GameAddress<const void *>(rva)), mOld(*mCell) { *mCell = value; }
    ~Cell() { *mCell = mOld; }
    Cell(const Cell &) = delete;
    Cell &operator=(const Cell &) = delete;

private:
    const void **mCell;
    const void *mOld;
};
struct ServiceCells {
    Cell toolbar{0x10cc28c, &gServices.toolbar};
    Cell world{0x10cc298, &gWorld.worldDb};
};

// ---- filling it ----

GroundCursorPos AnyPosition(Rng &rng) { return {rng.Quarter(0, 80), rng.Quarter(0, 80), int32_t(rng.Below(4)) - 1}; }
FakeObject *AnyObject(Rng &rng) { return &W().object[rng.Below(kObjects)]; }
FakeObject *Active() { return static_cast<FakeObject *>(Tool()->ActiveObject()); }

void GiveObjectRecords()
{
    if (!Tool()->mUndoable) HoldRecord(Tool()->mUndoable, 0);
    if (!Tool()->mLinkedUndoable) HoldRecord(Tool()->mLinkedUndoable, 1);
}
// Both of them with an object each, which is in hand or not.
void GiveObjects(Rng &rng)
{
    GiveObjectRecords();
    for (int i = 0; i < 2; ++i) SetRecordObject(i, AnyObject(rng));
}

void ResetServices(Rng &rng)
{
    World &w = gWorld;
    Services &s = gServices;
    Tables().Install();
    for (auto &answers : s.yes) {
        for (bool &answer : answers) answer = rng.Chance(60);
    }
    s.asked.fill(0);
    s.panelMode = rng.Chance(50) ? 11 : int32_t(rng.Below(14));
    s.view = rng.Chance(70) ? 3 : int32_t(rng.Below(5));
    s.roofPicked = rng.Chance(40) ? -1 : int32_t(rng.Below(3));
    s.showsNames = rng.Chance(50);
    s.quarterTiles = rng.Chance(60);
    s.snaps = rng.Chance(75);
    s.eighths = rng.Chance(50);
    s.noTesting = rng.Chance(10);
    s.noFences = rng.Chance(20);
    s.noFloors = rng.Chance(20);
    s.noScene = rng.Chance(10);
    s.noCamera = rng.Chance(10);
    s.noPattern = rng.Chance(30);
    s.noRoof = rng.Chance(20);
    const auto mask = [&rng] { return rng.Next() ^ (rng.Next() << 12); };
    s.ridges = mask() & mask() & mask();
    s.posts = mask() | mask() | mask();
    s.fencePosts = mask() & mask();
    s.postHeight = rng.Chance(20) ? 0.0f : rng.Quarter(-1, 16);
    std::memset(s.roof, 0xcd, sizeof(s.roof));
    s.Roof()->mLevel = rng.Below(4);
    const double turn = double(rng.Below(16)) * 0.39269908169872414 + double(rng.Below(100)) * 0.001;
    const float view[7] = {1.0f, 2.0f, 3.0f, 0.0f, 0.0f, float(std::sin(turn / 2)), float(std::cos(turn / 2))};
    std::memcpy(s.viewed, view, sizeof(view));
    for (float &at : s.hit) at = rng.Quarter(0, 80);
    s.guid = rng.Chance(80) ? kFirstMasterGuid + rng.Below(kObjects) : kUnknownGuid;
    s.picked = rng.Chance(85) ? &w.model[rng.Below(kObjects)] : nullptr;
    s.atVertex = rng.Chance(30) ? AnyObject(rng) : nullptr;
    s.container = AnyObject(rng);
    s.slot = int16_t(rng.Below(FakeObject::kSlots));
    for (float &side : s.footprint) side = rng.Quarter(0, 8);
}

void ResetObjects(Rng &rng)
{
    constexpr uint16_t kTypes[] = {0x6b, 0x7d, 0xb6, 1};
    constexpr int32_t kKinds[] = {8, 9, 0x13, 4};
    World &w = gWorld;
    for (FakeObject &o : w.object) {
        o.raised = rng.Quarter(-4, 40);
        o.ownFacing = int32_t(rng.Below(12)) - 2;
        o.quadFlags = fuzz::DirtyBool(rng.Chance(40));
        o.standsOnFlags = uint16_t(rng.Chance(75) ? 0x20a0 & ~0x5f : rng.Next());
        o.wide = rng.Chance(40);
        o.sim = rng.Chance(40);
        o.roadward = rng.Chance(30);
        o.quarterTiles = rng.Chance(60);
        o.materialCount = rng.Below(4);
        for (Plain *&material : o.materials) material = &w.material[rng.Below(4)];
        o.footprint = &FootprintOf;
        if (rng.Chance(30)) o.attribute[0x2b] |= 0x20;
        o.attribute[0x71] = rng.Chance(50) ? 0 : 1;
        if (rng.Chance(50)) o.attribute[0x3b] = rng.Pick(kTypes);
        if (o.attribute[0x3b] == 0xb6 && rng.Chance(60)) o.multiTile = true;
        o.info->definition = rng.Chance(80) ? &w.definition[rng.Below(kObjects)] : nullptr;
        if (rng.Chance(50)) o.kind = rng.Pick(kKinds);
        w.definition[o.id].inSeries = rng.Chance(50) ? 0 : int32_t(rng.Below(3));
        w.attributes[o.id].soldOnce = rng.Chance(60) ? 0 : 1 + rng.Below(4);
        o.attributes = &w.attributes[o.id];
        for (int32_t &at : w.tracker[o.id].altTile) at = int32_t(rng.Below(5)) - 1;
        FakeModel &model = w.model[o.id];
        model.parent = rng.Chance(50) ? &w.node[kLotNode] : nullptr;
        for (float &value : model.transform) value = rng.Quarter(0, 40);
    }
    for (FakeUndoable &record : w.record) {
        record.Object()->mPosition = AnyPosition(rng);
        record.Object()->mObjectGuid = rng.Below(200);
        if (rng.Chance(60)) record.Object()->mMode = rng.Chance(50) ? Record::kModeCreate : Record::kModeMove;
    }
    if (rng.Chance(30)) w.cheat = true;
}

void ResetToolState(Rng &rng)
{
    ObjectTool *const tool = Tool();
    tool->mAptSubLotToolsDisabled = rng.Chance(50);
    tool->mAptBaseLotToolsDisabled = rng.Chance(50);
    tool->mAptToolsDisabled = rng.Chance(50);
    tool->mButtonDown = rng.Chance(50);
    tool->mGrabScreenX = int32_t(rng.Below(40)) - 20;
    tool->mGrabScreenY = int32_t(rng.Below(40)) - 20;
    tool->mCameraNotch = int32_t(rng.Below(15)) - 7;
    tool->mObjectGuid = kFirstMasterGuid + rng.Below(kObjects + 1);
    tool->mLinkedObjectGuid = kFirstMasterGuid + rng.Below(kObjects + 1);
    tool->mReleasePlaces = rng.Chance(70);
    tool->mPlacementFailed = rng.Chance(50);
    tool->mPickedRoofId = rng.Chance(25) ? -1 : int32_t(rng.Below(4));
    tool->mMouseX = int32_t(rng.Below(200));
    tool->mMouseY = int32_t(rng.Below(200));
    tool->mSlotCycle = rng.Below(4);
    tool->mLastSlot = int32_t(rng.Below(4)) - 1;
    tool->mLastContainerId = rng.Chance(40) ? S().container->id : int32_t(rng.Below(4)) - 1;
    tool->mPlacesMore = rng.Chance(50);
    tool->mUnidentifiedD6 = rng.Chance(50);
    tool->mDoorOrWindowType = int16_t(rng.Chance(40) ? 0 : 8 + rng.Below(2));
    tool->mRemovesDoorsAndWindows = rng.Chance(50);
    tool->mLeftInPlace = rng.Chance(50);
    tool->mPointsAtDoorOrWindow = rng.Chance(50);
    tool->mPointsAtMovable = rng.Chance(50);
    tool->mRotateKeyDown = rng.Chance(30);
    const GroundCursorPos position = tool->mPosition;
    tool->mSnappedPosition = {std::floor(position.x * 2.0f) * 0.5f, std::floor(position.y * 2.0f) * 0.5f, position.level};
    tool->mLastDoorPosition = tool->mSnappedPosition;
    for (GroundCursorPos *const at : {&tool->mSnappedPosition, &tool->mLastDoorPosition}) {
        if (rng.Chance(20)) at->x += rng.Chance(50) ? 0.5f : 0.0000001f;
        if (rng.Chance(20)) at->y -= rng.Chance(50) ? 0.5f : 0.0000001f;
        if (rng.Chance(10)) ++at->level;
    }
}

// ---- the comparison ----

// `body(rng, call)`: `call` runs the slot, on our side through our table or by the hook's entry (null for a slot without a
// hook). `reenters`: the slot calls itself on the tool.
template <class R, class... A, class Body>
void CompareSlot(difftest::Context &ctx, int slot, uint32_t rva, R(__fastcall *entry)(ObjectTool *, void *, A...),
                 size_t outcomes, Body body, bool reenters = false)
{
    void *const original = shape::GameVTable(ObjectTool::kVTable)[slot];
    if (original != GameAddress<void>(rva)) ctx.Fail("slot %d is another function", slot);
    void *const own = ObjectToolTable[slot];
    const SlotStandIns stands;
    const ServiceCells cells;
    CompareSeeded(ctx, outcomes, kTrials, [&](Rng &rng) {
        ResetServices(rng);
        ResetObjects(rng);
        ResetToolState(rng);
        static Table table;
        table = Tables().tool;
        const bool byEntry = entry && rng.Chance(30);
        void *const code = !gSide ? original : byEntry ? reinterpret_cast<void *>(entry) : own;
        if (!byEntry || reenters) table.Slots()[slot] = code;
        else table.Slots()[slot] = reinterpret_cast<void *>(&UnsetSlot<999>);
        SetTable(gWorld.tool, table);
        body(rng, [&](A... arguments) -> R {
            return reinterpret_cast<R(__thiscall *)(void *, A...)>(code)(gWorld.tool, arguments...);
        });
        SetTable(gWorld.tool, T().tool);
    });
}
template <class R, class... A> using Entry = R(__fastcall *)(ObjectTool *, void *, A...);

} // namespace

// ==== making it ====

namespace {

// A tool that was just made: its table and containers by what they are, the other words as they are.
void LogMade(ObjectTool *tool)
{
    Log("table %d", HasTable(tool, 0, ObjectTool::kVTable));
    Log("%zu blocked events, %zu disabled ids, %zu materials, %zu icons", tool->mBlockedEvents.size(),
        tool->mDisabledObjectIds.size(), tool->mMaterials.size(), tool->mPlacementIcons.size());
    for (const uint32_t id : tool->mMessageIds) Log("hears %#x", id);
    LogReports("state", tool->mSnapState);
    const auto isContainer = [](uint32_t at) {
        const auto in = [at](size_t from, size_t size) { return at >= from && at < from + size; };
        return at == 0 || in(offsetof(ObjectTool, mBlockedEvents), sizeof(ObjectTool::mBlockedEvents)) ||
               in(offsetof(ObjectTool, mMessageIds), sizeof(ObjectTool::mMessageIds)) ||
               in(offsetof(ObjectTool, mSnapState), sizeof(ObjectTool::mSnapState));
    };
    for (uint32_t at = 0; at < sizeof(ObjectTool); at += 4) {
        if (!isContainer(at)) Log("+%#x %s", at, Words(reinterpret_cast<uint8_t *>(tool) + at, 1).c_str());
    }
}

// Has the tool hold a counted fake of each kind.
void Fill(Rng &rng, ObjectTool *tool)
{
    World &w = gWorld;
    const auto hold = [&](auto &ref, int index) { HoldRecord(ref, rng.Chance(75) ? index : -1); };
    hold(tool->mUndoable, 0);
    hold(tool->mLinkedUndoable, 1);
    hold(tool->mFloorUndoable, 2);
    hold(tool->mHeightUndoable, 3);
    hold(tool->mWallUndoable, 4);
    hold(tool->mFoundationUndoable, 5);
    hold(tool->mStairsUndoable, 6);
    if (rng.Chance(75)) Hold(tool->mModel, &w.model[2], &w.model[2].count);
    if (rng.Chance(75)) tool->mSnapState.Add(Report(0x55, &w.object[1], 0));
    for (uint32_t n = rng.Below(4); n; --n) {
        tool->mMaterials.emplace_back(reinterpret_cast<cITSModelMaterialEntry *>(&w.material[n]));
    }
    for (uint32_t n = rng.Below(4); n; --n) {
        PlacementIcons icons;
        icons.mNodes[0] = reinterpret_cast<nGZSceneGraph::cIRenderableNode *>(&w.node[n]);
        icons.mNodes[1] = reinterpret_cast<nGZSceneGraph::cIRenderableNode *>(&w.node[n + 4]);
        tool->mPlacementIcons.push_back(icons);
    }
    tool->mDisabledObjectIds.resize(rng.Below(4));
}

using DeletingDestructor = void *(__thiscall *)(void *, uint32_t);
DeletingDestructor DestructorOf(void *tool) { return reinterpret_cast<DeletingDestructor>((*static_cast<void ***>(tool))[16]); }

} // namespace

DIFF_TEST(ObjectToolClass_Constructor, 0x6799ae)
{
    const auto construct = ctx.Original<void *(__thiscall *)(void *)>(0x6799ae);
    const auto destroy = ctx.Original<void(__thiscall *)(void *)>(0x679bd1);
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const difftest::AllocationCounter allocations;
        alignas(8) static uint8_t block[sizeof(ObjectTool) + 4];
        std::memset(block, 0xcd, sizeof(block));
        auto *const tool = reinterpret_cast<ObjectTool *>(block);
        const void *const made = gSide ? Adapters::Construct(tool, nullptr) : construct(block);
        Log("returns the block %d", made == block);
        LogMade(tool);
        Log("past the end %s", Words(block + sizeof(ObjectTool), 1).c_str());
        if (gSide) Adapters::Destruct(tool, nullptr);
        else destroy(block);
        Log("base table %d", HasTable(block, 0, cTSUserToolBase::kVTable));
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(ObjectToolClass_Destructor, 0x679bd1)
{
    CompareSeeded(ctx, 100, 500, [&](Rng &rng) {
        const difftest::AllocationCounter allocations;
        {
            Made<ObjectTool> tool(ctx, 0x6799ae, 0x679bd1);
            Fill(rng, tool.Get());
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(ObjectToolClass_DeletingDestructor, 0x679d22)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x67b97c);
    CompareSeeded(ctx, 100, 500, [&](Rng &rng) {
        const difftest::AllocationCounter allocations;
        void *const block = gSide ? static_cast<void *>(ObjectTool::Create()) : create();
        auto *const tool = static_cast<ObjectTool *>(block);
        Fill(rng, tool);
        // Bit 0 alone says whether the block goes.
        const uint32_t flags = rng.Below(4);
        const void *const result = DestructorOf(block)(block, flags);
        Log("flags %u returns the block %d", flags, result == block);
        if (!(flags & 1)) {
            Log("base table %d", HasTable(block, 0, cTSUserToolBase::kVTable));
            ::operator delete(block, sizeof(ObjectTool));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(ObjectToolClass_Create, 0x67b97c)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x67b97c);
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const difftest::AllocationCounter allocations;
        void *const made = gSide ? static_cast<void *>(ObjectTool::Create()) : create();
        const auto *const tool = static_cast<const ObjectTool *>(made);
        Log("count %u, made with %llu", tool->mRefCount, static_cast<unsigned long long>(allocations.Blocks()));
        Log("table %d, camera notch %d", HasTable(made, 0, ObjectTool::kVTable), tool->mCameraNotch);
        DestructorOf(made)(made, 1);
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}

// ==== the small ones ====

DIFF_TEST(ObjectToolClass_ClassId, 0x67b9b7)
{
    CompareSlot(ctx, 15, 0x67b9b7, &Adapters::UnidentifiedSlot15, 1, [](Rng &, auto call) { Log("%#x", call()); });
}
DIFF_TEST(ObjectToolClass_CanAfford, 0x67a5b4)
{
    CompareSlot(ctx, 63, 0x67a5b4, Entry<bool, int32_t>{}, 100,
                [](Rng &rng, auto call) { Log("%d", call(int32_t(rng.Below(200)) - 100)); });
}
DIFF_TEST(ObjectToolClass_PlacesMore, 0x67ef80)
{
    CompareSlot(ctx, 82, 0x67ef80, Entry<bool>{}, 2, [](Rng &, auto call) { Log("%d", call()); });
}
DIFF_TEST(ObjectToolClass_IsPlacingNew, 0x67ef90)
{
    CompareSlot(ctx, 84, 0x67ef90, Entry<bool>{}, 2, [](Rng &, auto call) { Log("%d", call()); });
}
// The game shares the empty function with many classes.
DIFF_TEST(ObjectToolClass_OnObjectCreated, 0x300a0)
{
    CompareSlot(ctx, 90, 0x300a0, Entry<void, Record *>{}, 1, [](Rng &, auto call) { call(gWorld.record[0].Object()); });
}
DIFF_TEST(ObjectToolClass_IsRewardMode, 0x67efba)
{
    CompareSlot(ctx, 85, 0x67efba, &Adapters::IsRewardMode, 2, [](Rng &rng, auto call) {
        const Cell toolbar(0x10cc28c, rng.Chance(10) ? nullptr : &gServices.toolbar);
        Log("%d", call());
    });
}
DIFF_TEST(ObjectToolClass_GetCost, 0x67ad3a)
{
    CompareSlot(ctx, 89, 0x67ad3a, &Adapters::GetCost, 100, [](Rng &, auto call) {
        GiveObjectRecords();
        Log("%d", call());
    });
}
DIFF_TEST(ObjectToolClass_IsPlacedInSeries, 0x67ef97)
{
    CompareSlot(ctx, 83, 0x67ef97, &Adapters::IsPlacedInSeries, 2, [](Rng &, auto call) { Log("%d", call(gServices.guid)); });
}
DIFF_TEST(ObjectToolClass_CommitFoundation, 0x67a9b6)
{
    CompareSlot(ctx, 94, 0x67a9b6, &Adapters::CommitFoundationUndoable, 2, [](Rng &, auto call) { call(); });
}
DIFF_TEST(ObjectToolClass_PushObjectUndoable, 0x67f659)
{
    CompareSlot(ctx, 95, 0x67f659, &Adapters::PushObjectUndoable, 10, [](Rng &rng, auto call) {
        call(reinterpret_cast<cITSUserToolUndoable *>(&gWorld.record[rng.Below(kRecords)]));
    });
}

// ==== coming and going ====

namespace {

// The ids the tool listens to, for the length of a call: the world's tool is not one that was made.
struct Listening {
    explicit Listening(Rng &rng)
    {
        MessageIdSet *const ids = ::new (&Tool()->mMessageIds) MessageIdSet;
        for (uint32_t n = rng.Below(4); n; --n) ids->insert(rng.Below(1000));
    }
    ~Listening()
    {
        Tool()->mMessageIds.~MessageIdSet();
        std::memset(static_cast<void *>(&Tool()->mMessageIds), 0xcd, sizeof(MessageIdSet));
    }
};

} // namespace

DIFF_TEST(ObjectToolClass_Init, 0x67bf1d)
{
    CompareSlot(ctx, 4, 0x67bf1d, &Adapters::Init, 10,
                [](Rng &rng, auto call) { Log("%d", call(rng.Chance(70) ? shape::P(&gServices.variant) : 0u)); });
}
DIFF_TEST(ObjectToolClass_StartListening, 0x67c132)
{
    CompareSlot(ctx, 65, 0x67c132, &Adapters::StartListening, 50, [](Rng &rng, auto call) {
        const Listening listening(rng);
        Log("%d", call());
    });
}
DIFF_TEST(ObjectToolClass_Shutdown, 0x67f38a)
{
    CompareSlot(ctx, 5, 0x67f38a, &Adapters::Shutdown, 100, [](Rng &rng, auto call) {
        const Listening listening(rng);
        if (rng.Chance(20)) Tool()->mSceneGraphWin = nullptr;
        Log("%d", call());
    });
}
DIFF_TEST(ObjectToolClass_OnActivateTool, 0x679e41)
{
    uint64_t left = 0, hidden = 0;
    CompareSlot(ctx, 38, 0x679e41, &Adapters::OnActivateTool, 500, [&](Rng &, auto call) {
        const bool active = Tool()->HasActivePlacement();
        left += active && Tool()->mLeftInPlace;
        hidden += active && !Tool()->mLeftInPlace;
        call();
    });
    fuzz::RequireOccurred(ctx, "an object had been left in place", left, 100);
    fuzz::RequireOccurred(ctx, "an object had not", hidden, 100);
}
DIFF_TEST(ObjectToolClass_OnDeactivateTool, 0x67b193)
{
    CompareSlot(ctx, 49, 0x67b193, &Adapters::OnDeactivateTool, 500, [](Rng &, auto call) { call(); });
}
DIFF_TEST(ObjectToolClass_LeaveTool, 0x679d98)
{
    CompareSlot(ctx, 50, 0x679d98, &Adapters::UnidentifiedSlot50, 1, [](Rng &, auto call) { call(); });
}
DIFF_TEST(ObjectToolClass_CancelPlacement, 0x67e946)
{
    CompareSlot(ctx, 67, 0x67e946, &Adapters::CancelPlacement, 2, [](Rng &, auto call) { call(); });
}
DIFF_TEST(ObjectToolClass_CreateUndoables, 0x67bf51)
{
    CompareSlot(ctx, 66, 0x67bf51, &Adapters::CreateUndoables, 500, [](Rng &, auto call) { Log("%d", call()); });
}

// ==== what it is told ====

DIFF_TEST(ObjectToolClass_DoMessage, 0x67b3bf)
{
    constexpr uint32_t kTypes[] = {0x82, 0x82, 0x82, 0xcc5b52e5, 0xcc5b52e5, 0xcc7ab5ae, 0x4f73c38f, 0x83};
    uint64_t deleted = 0;
    CompareSlot(ctx, 3, 0x67b3bf, &Adapters::DoMessage, 50, [&](Rng &rng, auto call) {
        if (rng.Chance(5)) {
            Log("%d", call(rng.Chance(50) ? 0u : shape::P(&gServices.stranger)));
            return;
        }
        const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
        const uint32_t type = rng.Pick(kTypes);
        message->SetType(type);
        if (type == 0x82) {
            // The object of one of the two records, or none of theirs.
            const uint32_t which = rng.Below(3);
            ifaces::cTSObject *const object = which < 2 ? gWorld.record[which].Object()->mObject.Get() : nullptr;
            message->SetData1(object ? uint32_t(static_cast<FakeObject *>(object)->id) : 77u);
            deleted += object != nullptr;
        } else {
            if (rng.Chance(70)) message->SetVoid1(rng.Chance(80) ? &gWorld.material[0] : nullptr);
            if (rng.Chance(70)) message->SetVoid2(rng.Chance(80) ? &gWorld.material[1] : nullptr);
        }
        Log("%d", call(shape::P(static_cast<cIGZMessage2 *>(message.Get()))));
        Log("message count %u", message->AddRef());
        message->Release();
    });
    fuzz::RequireOccurred(ctx, "an object of the tool's was deleted", deleted, 100);
}
DIFF_TEST(ObjectToolClass_KeyCommand, 0x67c356)
{
    constexpr uint32_t kTypes[] = {0xacb3a629, 0xacb3a629, 0x2fe3c0ce, 0xecb3fb43, 0x8ca297e2, 0x7075d7eb,
                                   0x751487e9, 0x751487f5, 0xb1265ef3, 0x12345678};
    CompareSlot(ctx, 10, 0x67c356, &Adapters::UnidentifiedSlot10, 500, [&](Rng &rng, auto call) {
        const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
        message->SetType(rng.Pick(kTypes));
        message->SetData1(uint32_t(int32_t(rng.Below(5)) - 2));
        // The upper bytes of the flag mean nothing.
        const uint32_t handled = (rng.Next() << 8) | (rng.Chance(10) ? 1 + rng.Below(2) : 0);
        const uint32_t heard = rng.Chance(95) ? shape::P(static_cast<cIGZMessage2Standard *>(message.Get())) : 0u;
        Log("%d", bool(call(heard, handled) & 0xff)); // the answer is in al
    });
}
DIFF_TEST(ObjectToolClass_Command, 0x67f517)
{
    CompareSlot(ctx, 11, 0x67f517, &Adapters::UnidentifiedSlot11, 200, [](Rng &rng, auto call) {
        const uint32_t high = rng.Chance(50) ? rng.Below(2) << 16 : rng.Next() << 16;
        call(high | rng.Below(7));
    });
}

// ==== the mouse ====

DIFF_TEST(ObjectToolClass_PickFloorOrTerrain, 0x67bd18)
{
    CompareSlot(ctx, 31, 0x67bd18, &Adapters::PickFloorOrTerrain, 500, [](Rng &rng, auto call) {
        float at[3] = {-7.0f, -7.0f, -7.0f};
        const int32_t x = int32_t(rng.Below(100)), y = int32_t(rng.Below(100));
        Log("%d", call(x, y, at, rng.Chance(50)));
        Log("at %s", At(at).c_str());
    });
}
DIFF_TEST(ObjectToolClass_PickFloorAtLevel, 0x67bd9a)
{
    CompareSlot(ctx, 32, 0x67bd9a, &Adapters::PickFloorAtLevel, 500, [](Rng &rng, auto call) {
        float at[3] = {-7.0f, -7.0f, -7.0f};
        const int32_t x = int32_t(rng.Below(100)), y = int32_t(rng.Below(100));
        Log("%d", call(x, y, int32_t(rng.Below(4)) - 1, at));
        Log("at %s", At(at).c_str());
    });
}
DIFF_TEST(ObjectToolClass_OnButtonEvent, 0x67cc45)
{
    uint64_t dragged = 0, pointed = 0, removed = 0;
    CompareSlot(ctx, 42, 0x67cc45, &Adapters::OnButtonEvent, 1000, [&](Rng &rng, auto call) {
        ObjectTool *const tool = Tool();
        const uint32_t event = rng.Chance(90) ? 3 + rng.Below(3) : rng.Below(8);
        // Often near the 16 pixels that make a drag, or straight up or down.
        const int32_t dx = rng.Chance(20) ? 0 : int32_t(rng.Below(41)) - 20;
        const int32_t near16 = (rng.Chance(50) ? 1 : -1) * (16 + int32_t(rng.Below(2)) - std::abs(dx));
        const int32_t dy = rng.Chance(50) ? near16 : int32_t(rng.Below(41)) - 20;
        const int32_t mouse[2] = {tool->mMouseX + dx, tool->mMouseY + dy};
        if (event == 4 && S().picked && rng.Chance(10)) S().picked->owner = nullptr;
        // The one in hand is under the mouse.
        if (event == 5 && S().picked && Active() && rng.Chance(30)) S().picked->owner = Active();
        dragged += event == 3 && tool->HasActivePlacement() && tool->mButtonDown;
        pointed += event == 3 && !tool->HasActivePlacement() && !tool->mButtonDown;
        removed += event == 5 && tool->mRemovesDoorsAndWindows;
        call(event, mouse);
    });
    fuzz::RequireOccurred(ctx, "the mouse dragged", dragged, 100);
    fuzz::RequireOccurred(ctx, "the mouse pointed", pointed, 100);
    fuzz::RequireOccurred(ctx, "a click took something away", removed, 100);
}
// It runs slot 64's own function whatever the table has there: a derived tool's is not asked.
DIFF_TEST(ObjectToolClass_CursorMoves, 0x67d33b)
{
    CompareSlot(ctx, 55, 0x67d33b, &Adapters::UnidentifiedSlot55, 500, [](Rng &rng, auto call) {
        GroundCursorPos at = rng.Chance(50) ? Tool()->mPosition : AnyPosition(rng);
        call(&at);
    });
}
DIFF_TEST(ObjectToolClass_ButtonGoesDown, 0x67d1b0)
{
    CompareSlot(ctx, 56, 0x67d1b0, &Adapters::UnidentifiedSlot56, 1, [](Rng &rng, auto call) {
        GroundCursorPos at = AnyPosition(rng);
        call(&at);
    });
}
DIFF_TEST(ObjectToolClass_ButtonGoesUp, 0x67d5c4)
{
    uint64_t again = 0;
    CompareSlot(ctx, 57, 0x67d5c4, &Adapters::UnidentifiedSlot57, 1000, [&](Rng &rng, auto call) {
        GroundCursorPos at = AnyPosition(rng);
        again += Tool()->HasActivePlacement() && Tool()->mReleasePlaces && Tool()->mPlacesMore;
        call(&at);
    });
    fuzz::RequireOccurred(ctx, "one more may be placed", again, 100);
}
DIFF_TEST(ObjectToolClass_DragMoves, 0x67d1bd)
{
    CompareSlot(ctx, 58, 0x67d1bd, &Adapters::UnidentifiedSlot58, 500, [](Rng &rng, auto call) {
        GroundCursorPos at = AnyPosition(rng);
        if (rng.Chance(20)) at = Tool()->mPosition;
        if (rng.Chance(20)) at.x = Tool()->mPosition.x;
        call(&at);
    });
}
DIFF_TEST(ObjectToolClass_OnCursorMoved, 0x67d349)
{
    uint64_t still = 0;
    CompareSlot(ctx, 64, 0x67d349, &Adapters::OnCursorMoved, 500, [&](Rng &rng, auto call) {
        const GroundCursorPos at = rng.Chance(70) ? Tool()->mPosition : AnyPosition(rng);
        const bool force = rng.Chance(30);
        still += !force && Tool()->HasActivePlacement();
        call(&at, force);
    });
    fuzz::RequireOccurred(ctx, "the cursor may have stayed", still, 100);
}

// ==== what may be done ====

DIFF_TEST(ObjectToolClass_CanPickUp, 0x67bbbd)
{
    CompareSlot(ctx, 80, 0x67bbbd, &Adapters::CanPickUp, 500, [](Rng &rng, auto call) {
        FakeModel &model = W().model[rng.Below(kObjects)];
        if (rng.Chance(5)) model.owner = nullptr;
        if (rng.Chance(30)) Tool()->mSnapState.Add(Report(0x55, &W().object[1], 0)); // what an earlier one left
        Log("%d", call(reinterpret_cast<nTSSG::cIObject *>(&model)));
    });
}
DIFF_TEST(ObjectToolClass_CanPlaceAnother, 0x67b57e)
{
    CompareSlot(ctx, 81, 0x67b57e, &Adapters::CanPlaceAnother, 50, [](Rng &rng, auto call) {
        GiveObjects(rng);
        if (rng.Chance(50)) S().yes[kReward][0] = S().yes[kCareer][0] = false;
        if (rng.Chance(20)) Active()->trackerMissing = true;
        Log("%d", call());
    });
}
DIFF_TEST(ObjectToolClass_IsFireplaceOrElevator, 0x67b508)
{
    uint64_t answers[2] = {};
    CompareSlot(ctx, 92, 0x67b508, &Adapters::IsFireplaceOrElevator, 100, [&](Rng &rng, auto call) {
        gWorld.noObjectTable = false; // a lot always has one
        const bool answer = call(AnyObject(rng));
        ++answers[answer];
        Log("%d", answer);
    });
    fuzz::RequireOccurred(ctx, "one was", answers[1], 100);
    fuzz::RequireOccurred(ctx, "one was not", answers[0], 100);
}
DIFF_TEST(ObjectToolClass_ChangeToFireplaceOrElevatorTool, 0x67a8cc)
{
    CompareSlot(ctx, 93, 0x67a8cc, &Adapters::ChangeToFireplaceOrElevatorTool, 2,
                [](Rng &rng, auto call) { call(AnyObject(rng)); });
}

// ==== moving it ====

DIFF_TEST(ObjectToolClass_SnapPosition, 0x67f496)
{
    CompareSlot(ctx, 91, 0x67f496, &Adapters::SnapPosition, 500, [](Rng &rng, auto call) {
        const float between = 0.0625f * float(rng.Below(4));
        const GroundCursorPos in{rng.Quarter(0, 80) + between, rng.Quarter(0, 80), int32_t(rng.Below(4)) - 1};
        GroundCursorPos out{-7.0f, -7.0f, -7};
        Log("returns out %d", call(&out, &in) == &out);
        Log("at %s", At(&out).c_str());
    });
}
DIFF_TEST(ObjectToolClass_RotateTo, 0x681513)
{
    CompareSlot(ctx, 74, 0x681513, &Adapters::RotateTo, 500, [](Rng &rng, auto call) {
        const int32_t facing = int32_t(rng.Below(24)) - 8;
        Log("%d", call(&facing));
    });
}
DIFF_TEST(ObjectToolClass_RotateBy, 0x682893)
{
    CompareSlot(ctx, 75, 0x682893, &Adapters::RotateBy, 10,
                [](Rng &rng, auto call) { Log("%d", call(int32_t(rng.Below(24)) - 12)); });
}
DIFF_TEST(ObjectToolClass_FaceCamera, 0x680d8b)
{
    CompareSlot(ctx, 77, 0x680d8b, &Adapters::FaceCamera, 8, [](Rng &, auto call) { Log("%d", call()); });
}
DIFF_TEST(ObjectToolClass_PlaceAt, 0x6815d7)
{
    uint64_t ships = 0, refused = 0;
    CompareSlot(ctx, 71, 0x6815d7, &Adapters::PlaceAt, 2000, [&](Rng &rng, auto call) {
        if (rng.Chance(95)) GiveObjects(rng);
        ObjectTool *const tool = Tool();
        if (rng.Chance(60)) tool->mAptToolsDisabled = false;
        if (FakeObject *const object = Active()) {
            ships += object->attribute[0x3b] == 0xb6 && object->multiTile;
            refused += tool->mAptToolsDisabled;
        }
        // What comes last shows only when what is tried first does not take it.
        if (rng.Chance(60)) S().yes[kOnPost][0] = false;
        if (rng.Chance(60)) S().yes[kOnRoof][0] = false;
        // The position is the tool's own, as the other slots call it, or another.
        const GroundCursorPos other = AnyPosition(rng);
        Log("%d", call(rng.Chance(50) ? &tool->mPosition : &other));
    });
    fuzz::RequireOccurred(ctx, "a ship was placed", ships, 100);
    fuzz::RequireOccurred(ctx, "the apartments' rules counted", refused, 100);
}
DIFF_TEST(ObjectToolClass_SnapToPost, 0x681e95)
{
    uint64_t placed = 0;
    CompareSlot(ctx, 72, 0x681e95, &Adapters::SnapToPost, 200, [&](Rng &rng, auto call) {
        GiveObjectRecords();
        FakeObject *const object = AnyObject(rng);
        if (rng.Chance(85)) object->attribute[0x2a] |= 0x2000;
        if (rng.Chance(60)) S().yes[kDivides][0] = S().yes[kWallEnds][0] = false;
        if (rng.Chance(50) && S().atVertex) S().atVertex = object;
        const Cell scene(0x10cc458, rng.Chance(10) ? nullptr : &W().sceneSystem);
        const GroundCursorPos at = AnyPosition(rng);
        const bool answer = call(object, &at);
        placed += answer;
        Log("%d", answer);
    });
    fuzz::RequireOccurred(ctx, "an object stands on a post", placed, 100);
}
DIFF_TEST(ObjectToolClass_PlaceOnRoof, 0x682095)
{
    uint64_t placed = 0;
    CompareSlot(ctx, 73, 0x682095, &Adapters::PlaceOnRoof, 500, [&](Rng &rng, auto call) {
        GiveObjects(rng);
        FakeObject *const object = rng.Chance(80) ? Active() : AnyObject(rng);
        if (rng.Chance(80)) object->multiTile = false;
        const GroundCursorPos at = AnyPosition(rng);
        const bool answer = call(object, &at);
        placed += answer;
        Log("%d", answer);
    });
    fuzz::RequireOccurred(ctx, "an object stands on a roof", placed, 100);
}
DIFF_TEST(ObjectToolClass_MarkOnRoof, 0x67ee95)
{
    constexpr bool kReenters = true; // for what stands in the slots
    CompareSlot(ctx, 79, 0x67ee95, &Adapters::MarkOnRoof, 500,
                [](Rng &rng, auto call) { call(AnyObject(rng), rng.Chance(50)); }, kReenters);
}

// ==== its looks ====

DIFF_TEST(ObjectToolClass_SetPlacementValid, 0x67f31a)
{
    CompareSlot(ctx, 86, 0x67f31a, &Adapters::SetPlacementValid, 10, [](Rng &rng, auto call) { call(rng.Chance(50)); });
}
DIFF_TEST(ObjectToolClass_CreatePlacementIcons, 0x67aece)
{
    uint64_t wide = 0;
    CompareSlot(ctx, 87, 0x67aece, &Adapters::CreatePlacementIcons, 15, [&](Rng &rng, auto call) {
        if (rng.Chance(90)) GiveObjects(rng);
        for (int i = 0; i < 2; ++i) {
            if (!gWorld.record[i].Object()->mObject) SetRecordObject(i, AnyObject(rng));
        }
        wide += Active() && !Active()->multiTile && Active()->wide;
        call();
    });
    fuzz::RequireOccurred(ctx, "an object with a wide footprint", wide, 100);
}
DIFF_TEST(ObjectToolClass_UpdatePlacementIcons, 0x67d8a4)
{
    uint64_t posts = 0;
    CompareSlot(ctx, 88, 0x67d8a4, &Adapters::UpdatePlacementIcons, 1000, [&](Rng &rng, auto call) {
        if (rng.Chance(85)) GiveObjects(rng);
        if (FakeObject *const object = Active()) {
            const bool onPost = rng.Chance(15);
            object->attribute[0x2a] = uint16_t((object->attribute[0x2a] & ~0x2000) | (onPost ? 0x2000 : 0));
            posts += onPost;
        }
        GroundCursorPos at = AnyPosition(rng);
        if (rng.Chance(20)) at.x = -1.0f;
        if (rng.Chance(20)) at.y = -1.0f;
        call(&at);
    });
    fuzz::RequireOccurred(ctx, "an object for a post", posts, 100);
}

// ==== its records ====

DIFF_TEST(ObjectToolClass_CreateObjectToPlace, 0x67fb6a)
{
    CompareSlot(ctx, 69, 0x67fb6a, &Adapters::CreateObjectToPlace, 500, [](Rng &, auto call) { Log("%d", call()); });
}
DIFF_TEST(ObjectToolClass_PickUpObjectAt, 0x680ec5)
{
    uint64_t taken[2] = {};
    CompareSlot(ctx, 68, 0x680ec5, &Adapters::PickUpObjectAt, 1000, [&](Rng &rng, auto call) {
        GiveObjects(rng);
        const int32_t x = int32_t(rng.Below(200)), y = int32_t(rng.Below(200));
        const bool answer = call(x, y);
        if (answer) ++taken[Tool()->mLinkedObjectActive];
        Log("%d", answer);
    });
    fuzz::RequireOccurred(ctx, "an object was taken", taken[0], 100);
    fuzz::RequireOccurred(ctx, "a linked object was taken", taken[1], 100);
}
DIFF_TEST(ObjectToolClass_CommitPlacement, 0x68033f)
{
    uint64_t placed = 0;
    CompareSlot(ctx, 76, 0x68033f, &Adapters::CommitPlacement, 1000, [&](Rng &rng, auto call) {
        if (rng.Chance(50)) S().yes[kMayLeave][0] = S().yes[kListed][0] = true;
        const bool answer = call();
        placed += answer;
        Log("%d", answer);
    });
    fuzz::RequireOccurred(ctx, "an object was placed", placed, 100);
}
DIFF_TEST(ObjectToolClass_RecordPlacement, 0x67f661)
{
    CompareSlot(ctx, 78, 0x67f661, &Adapters::RecordPlacement, 500, [](Rng &rng, auto call) {
        GiveObjects(rng);
        call();
    });
}
DIFF_TEST(ObjectToolClass_DeleteHeldObject, 0x67fe65)
{
    uint64_t sold = 0;
    CompareSlot(ctx, 70, 0x67fe65, &Adapters::DeleteHeldObject, 1000, [&](Rng &rng, auto call) {
        GiveObjectRecords();
        if (rng.Chance(90)) GiveObjects(rng);
        const bool answer = call();
        sold += answer;
        Log("%d", answer);
    });
    fuzz::RequireOccurred(ctx, "an object was sold", sold, 100);
}
