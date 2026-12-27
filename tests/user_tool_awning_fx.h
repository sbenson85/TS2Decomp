#pragma once
// What the awning, garden plot and modular stairs tools ask for besides the floors and rules of
// tests/user_tool_ground_fx.h: the window's displays, the scene, the cursor's effect, awnings that change when a record sets
// them, and an undo manager whose records are fakes of the world's.
//
// A tool is made and destroyed by its own side's code. Its records only remember: what they are told is logged, a Commit
// takes their awnings and heights back out of the world, as the real ones' does. A record nobody holds any more is used
// again, so a run may start as many as it likes.
//
// A test holds AreaServices for its whole length and calls Reset at the start of each run.
#include "user_tool_ground_fx.h"
#include "user_tool_made_fx.h"

#include "rz/StaticGetters.h"
#include "sg/SGUtilities.h"
#include "sg/cShape.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cTSObjectFootprint.h"
#include "ts/cTSUserToolGroundCursor.h"
#include "ts/cTSUserToolUndoableAwning.h"
#include "ts/cTSUserToolUndoableFloorElevation.h"
#include "world/FloorElevationRules.h"
#include "world/WorldStructureQueries.h"

#include <cstdint>
#include <cstring>
#include <vector>

namespace areafx {

using namespace groundfx;
using madefx::CompareSeeded;
using madefx::HasTable;
using nTSWorld::WorldCell;
using nTSWorld::WorldPair;

constexpr uint32_t kNone = 0xffffffff;
constexpr int kToolSlots = 64;

struct AwningChange {
    Tile tile;
    WorldPair old;
};
struct HeightChange {
    Tile corner;
    float old;
};
// What a record of the undo manager's remembers.
struct Memory {
    uint32_t classId;
    int32_t cost;
    uint32_t objects; // the steps of a flight of stairs
    std::vector<AwningChange> awnings;
    std::vector<HeightChange> heights;
};

struct Area {
    Plain com, shape, shapeNode, box, effect, choice, awningProduct;
    int parts; // the shape has
    uint32_t chosen; // the id the catalogue hands to Init
    int32_t view;    // the toolbar's walls
    WorldPair awning[kSpan][kSpan][kLevels];
    Memory memory[kRecords];
    std::vector<int> pushed; // records the undo manager holds
    // Bit (hash of the place):
    uint32_t held, pieceless, bytes, structures, zones;
    uint32_t poles;
    bool effectRuns;
};
inline Area gArea;
inline Area &A() { return gArea; }

inline WorldPair *AwningAt(const Tile &tile)
{
    if (tile.x < 1 || tile.x > kSpan - 2 || tile.y < 1 || tile.y > kSpan - 2 || tile.level < kLowest ||
        tile.level >= kLowest + kLevels) {
        return nullptr;
    }
    return &gArea.awning[tile.x][tile.y][tile.level - kLowest];
}

// ---- the records ----

inline int IndexOf(const void *record) { return int(static_cast<const FakeUndoable *>(record) - gWorld.record); }
inline void LogMemory(int index)
{
    const Memory &memory = gArea.memory[index];
    for (const AwningChange &change : memory.awnings)
        Log("  awning at %d %d %d", change.tile.x, change.tile.y, change.tile.level);
    for (const HeightChange &change : memory.heights)
        Log("  corner %d %d %d", change.corner.x, change.corner.y, change.corner.level);
    if (memory.objects) Log("  %u objects", memory.objects);
    for (const auto &child : gWorld.record[index].Object()->mPreChildren) Log("  before it %s", Name(child.Get()).c_str());
}
inline void ForgetChildren(int index)
{
    auto &children = gWorld.record[index].Object()->mPreChildren;
    children.clear();
    children.shrink_to_fit();
}
inline void Forget(int index)
{
    ForgetChildren(index);
    SetRecordObject(index, nullptr);
    gArea.memory[index].objects = 0;
    gArea.memory[index].awnings.clear();
    gArea.memory[index].heights.clear();
}
inline void TakeBack(int index)
{
    Memory &memory = gArea.memory[index];
    for (size_t i = memory.awnings.size(); i--;) *AwningAt(memory.awnings[i].tile) = memory.awnings[i].old;
    for (size_t i = memory.heights.size(); i--;) ElevationAt(memory.heights[i].corner) = memory.heights[i].old;
    Forget(index);
}
inline cITSUserToolUndoable *NewRecord(uint32_t classId)
{
    int index = 7;
    while (index < kRecords && gWorld.record[index].count.refs != gWorld.record[index].count.initial) ++index;
    if (index == kRecords) Die("undo manager", "one more record");
    FakeUndoable &made = gWorld.record[index];
    Log("new record %#x: %s", classId, Name(&made).c_str());
    made.count.Add();
    gArea.memory[index].classId = classId;
    return reinterpret_cast<cITSUserToolUndoable *>(&made);
}

struct AreaTables {
    groundfx::GroundTables ground;
    Table database = ground.database, walling = ground.walling, globals = FloorT().globals, catalog = FloorT().catalog;
    Table window = T().window, scene = T().sceneManager, toolbar = ServiceT().toolbar, record = T().record;
    Table undoManager = T().undoManager, com, shape, shapeNode, box, effect, choice, awningProduct;

    AreaTables()
    {
        window
            .On(38, [](Plain *, void *, int32_t cost, uint32_t tooDear) -> void { Log("cost %d, %u", cost, tooDear & 0xff); })
            .On(39, [](Plain *, void *) -> void { Log("cost goes"); })
            .On(41, [](Plain *, void *, int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint32_t diagonal) -> void {
                Log("size from %d %d to %d %d, %u", x1, y1, x2, y2, diagonal & 0xff);
            })
            .On(42, [](Plain *, void *) -> void { Log("size goes"); })
            .On(45, [](Plain *, void *, int32_t amount) -> void { Log("%d floats", amount); });
        scene.On(8, [](Plain *, void *, Plain *node, int32_t frame) -> void {
                 Log("scene adds %s to frame %d", Name(node).c_str(), frame);
             })
            .On(9, [](Plain *, void *, Plain *node) -> void { Log("scene removes %s", Name(node).c_str()); })
            .On(10, [](Plain *, void *, Plain *node, int32_t frame) -> void {
                Log("scene removes %s from frame %d", Name(node).c_str(), frame);
            });
        toolbar.On(28, [](Plain *, void *) -> int32_t { return A().view; })
            .On(29, [](Plain *, void *, int32_t view) -> void {
                Log("walls %d", view);
                A().view = view;
            });
        catalog.On(61, [](Plain *, void *, uint32_t key) -> void * {
            Log("awning %u of the catalogue", key);
            return &A().awningProduct;
        });
        awningProduct.On(13, [](Plain *, void *) -> uint32_t { return A().chosen; });
        choice.On(78, [](Plain *, void *) -> const uint32_t * { return &A().chosen; });

        com.On(3, [](Plain *, void *, uint32_t classId, uint32_t iid, void **out) -> uint32_t {
            Log("object of class %#x as %#x", classId, iid);
            Plain &made = classId == 0xfc6eb1f7 ? A().shape : A().shapeNode;
            made.count.Add();
            *out = &made;
            return 1;
        });
        Refs(shape)
            .On(41, [](Plain *, void *, const void *part, int32_t lod) -> uint32_t {
                Log("shape gets %s at %d", Name(part).c_str(), lod);
                ++A().parts;
                return 1;
            })
            .On(42, [](Plain *, void *, int32_t lod) -> uint32_t {
                Log("shape loses part %d", lod);
                --A().parts;
                return 1;
            })
            .On(52, [](Plain *, void *, nGZSceneGraph::cShapeLodInfo *out) -> void * {
                std::memset(static_cast<void *>(out), 0, sizeof(*out));
                out->mPartCount = uint32_t(A().parts);
                return out;
            });
        Refs(shapeNode)
            .On(94, [](Plain *, void *, const void *added) -> void { Log("node gets %s", Name(added).c_str()); })
            .On(95, [](Plain *, void *, const void *removed) -> void { Log("node loses %s", Name(removed).c_str()); });
        Refs(box);
        Refs(effect)
            .On(4, [](Plain *, void *, uint32_t how) -> void { Log("effect stops %u", how); })
            .On(5, [](Plain *, void *) -> bool { return A().effectRuns; })
            .On(7, [](Plain *, void *, uint32_t on) -> void { Log("effect suspended %u", on & 0xff); })
            .On(8, [](Plain *, void *, uint32_t on) -> void { Log("effect hidden %u", on & 0xff); });

        database
            .On(53, [](Plain *, void *, const Tile *tile, int32_t mask, bool visible) -> bool {
                return !Bit(F().floors, TileHash(tile) + uint32_t(int8_t(mask)) + (visible ? 0 : 9));
            })
            .On(57, [](Plain *, void *, const Tile *tile) -> bool {
                return Bit(A().bytes, TileHash(tile) + uint32_t(tile->segments));
            })
            .On(59, [](Plain *, void *, const Tile *tile) -> uint32_t {
                const WorldPair *const there = AwningAt(*tile);
                return there ? there->first : kNone;
            })
            .On(60, [](Plain *, void *, WorldPair *out, const Tile *tile) -> void * {
                const WorldPair *const there = AwningAt(*tile);
                *out = there ? *there : WorldPair{kNone, kNone};
                return out;
            });

        record.On(2, [](FakeUndoable *self, void *) -> uint32_t {
                  const uint32_t left = self->count.Drop();
                  if (self->count.refs == self->count.initial) Forget(IndexOf(self));
                  return left;
              })
            .On(4, [](FakeUndoable *self, void *) -> void {
                Log("%s shut down", Name(self).c_str());
                LogMemory(IndexOf(self));
                ForgetChildren(IndexOf(self));
            })
            .On(8, [](FakeUndoable *self, void *) -> uint32_t {
                Log("%s commit", Name(self).c_str());
                LogMemory(IndexOf(self));
                TakeBack(IndexOf(self));
                return 0;
            })
            .On(13, [](FakeUndoable *self, void *) -> int32_t {
                const int index = IndexOf(self);
                return A().memory[index].cost +
                       int32_t(A().memory[index].awnings.size() + self->Object()->mPreChildren.size()) * 7;
            });
        undoManager
            .On(3, [](Plain *, void *, uint32_t classId, void **out) -> void { *out = NewRecord(classId); })
            .On(4, [](Plain *, void *, FakeUndoable *pushed) -> void {
                Log("pushed %s", Name(pushed).c_str());
                LogMemory(IndexOf(pushed));
                pushed->count.Add();
                A().pushed.push_back(IndexOf(pushed));
            });
    }
};
inline AreaTables &AreaT()
{
    static AreaTables tables;
    return tables;
}

// ---- stand-ins ----

struct AreaStands {
    static void __fastcall SetAwning(FakeUndoable *self, void *, const Tile *tile, const uint32_t *id)
    {
        Log("%s sets awning %#x at %d %d %d", Name(self).c_str(), *id, tile->x, tile->y, tile->level);
        WorldPair *const there = AwningAt(*tile);
        if (!there) Die("awning", "outside");
        gArea.memory[IndexOf(self)].awnings.push_back({*tile, *there});
        *there = {*id, kNone};
    }
    static void __fastcall ListTiles(const FakeUndoable *self, void *, nTSWorld::WorldCellList *out)
    {
        for (const AwningChange &change : gArea.memory[IndexOf(self)].awnings)
            out->push_back({change.tile.x, change.tile.y, change.tile.level});
    }
    static void __fastcall MoveCorner(FakeUndoable *self, void *, const Tile *corner, float elevation, bool nearStructures,
                                      int32_t cost)
    {
        Log("%s moves %d %d %d to %08x, %d %d", Name(self).c_str(), corner->x, corner->y, corner->level, Bits(elevation),
            nearStructures, cost);
        float &at = ElevationAt(*corner);
        gArea.memory[IndexOf(self)].heights.push_back({*corner, at});
        at = elevation;
    }
    static bool __cdecl CanSetElevation(const Tile *corner, float elevation, uint32_t checks, SnapState *report)
    {
        Log("may %d %d %d be at %08x (%#x)", corner->x, corner->y, corner->level, Bits(elevation), checks);
        if (!Bit(gArea.held, TileHash(corner))) return true;
        if (report) report->Add(ObjectPlacement::SnapErrorReport(0x2b + corner->x % 2, ObjectPlacement::Vec3{1.0f, 2.0f, 0.0f}));
        return false;
    }
    // The world chooses the piece.
    static uint32_t __cdecl AwningIndex(const Tile *tile, nTSWorld::cIWorldDB *world)
    {
        if (Name(world) != "world") Die("awning index", "world");
        WorldPair *const there = AwningAt(*tile);
        if (!there || there->first == kNone) return kNone;
        if (Bit(gArea.pieceless, TileHash(tile))) return kNone;
        there->second = TileHash(tile) % 7;
        return there->second;
    }
    static bool __cdecl EdgeQuery(const Tile *tile, nTSWorld::cIWorldDB *world, worldlot::LayerVertexVector *out)
    {
        if (Name(world) != "world") Die("awning poles", "world");
        const WorldPair *const there = AwningAt(*tile);
        // Without a piece it has no poles.
        if (!there || there->first == kNone || there->second == kNone) return false;
        const uint32_t hash = TileHash(tile);
        for (uint32_t corner = 0; corner < 4; ++corner) {
            if (Bit(gArea.poles, hash * 4 + corner))
                out->push_back({float(tile->x + int32_t(corner & 1)), float(tile->y + int32_t(corner >> 1)), tile->level});
        }
        return !out->empty();
    }
    static bool __cdecl StructureOrRoof(const Tile *quadrant, ifaces::cTSObject *subject)
    {
        if (subject) Die("structure or roof", "subject");
        return Bit(gArea.structures, TileHash(quadrant) + uint32_t(quadrant->segments));
    }
    static bool __cdecl Deck1(const worldmath::TileQuadrant *tile) { return Bit(G().decks1, QuadrantHash(tile)); }
    static bool __cdecl Deck2(const worldmath::TileQuadrant *tile) { return Bit(G().decks2, QuadrantHash(tile)); }
    static bool __cdecl RoadZone(const WorldPoint *point, uint32_t flags)
    {
        if (flags != 3) Die("road zone", std::to_string(flags).c_str());
        return Bit(gArea.zones, PointHash(&point->x));
    }
    // The rectangles are the object's `rects`, from the corner nearest to it.
    static void __cdecl Footprint(::cTSObject *object, const float *position, const uint32_t *notch, FootprintCache *cache)
    {
        const auto &subject = *reinterpret_cast<const FakeObject *>(object);
        if (std::memcmp(position, FootprintPlace(subject).at, 12) != 0 || int32_t(*notch) != subject.facing)
            Die("footprint", "place");
        if (cache->mBegin || cache->mMinX != 1.0f || cache->mMaxX != -1.0f) Die("footprint", "cache");
        if (!subject.rectCount) return;
        const size_t size = size_t(subject.rectCount) * 4;
        cache->mBegin = static_cast<float *>(std::malloc(size * sizeof(float)));
        cache->mEnd = cache->mCapacity = cache->mBegin + size;
        for (int i = 0; i < subject.rectCount; ++i) {
            const float *const rect = subject.rects[i];
            std::memcpy(cache->mBegin + 4 * i, rect, 4 * sizeof(float));
            if (rect[0] >= rect[2] || rect[1] >= rect[3]) continue; // empty
            const bool first = cache->mMinX > cache->mMaxX;
            cache->mMinX = first ? rect[0] : (std::min)(cache->mMinX, rect[0]);
            cache->mMinY = first ? rect[1] : (std::min)(cache->mMinY, rect[1]);
            cache->mMaxX = first ? rect[2] : (std::max)(cache->mMaxX, rect[2]);
            cache->mMaxY = first ? rect[3] : (std::max)(cache->mMaxY, rect[3]);
        }
    }
    struct Position {
        float at[3];
    };
    static Position FootprintPlace(const FakeObject &object)
    {
        return {{float(object.fixed[0]), float(object.fixed[1]), FromBits(object.level)}};
    }

    static cIGZCOM *__cdecl Com() { return reinterpret_cast<cIGZCOM *>(&gArea.com); }
    static nGZSceneGraph::cIGeometryNode **__cdecl BoxMesh(nGZSceneGraph::cIGeometryNode **out, const float *low,
                                                          const float *high)
    {
        Log("box from %s to %s", Words(low, 3).c_str(), Words(high, 3).c_str());
        gArea.box.count.Add();
        *out = reinterpret_cast<nGZSceneGraph::cIGeometryNode *>(&gArea.box);
        return out;
    }
    static void __cdecl BindItems(const char *name, cIGZUnknown *builder, cIGZUnknown *part)
    {
        Log("%s of %s becomes %s", Name(builder).c_str(), Name(part).c_str(), name);
    }
    static void __fastcall PlaceCursor(cTSUserToolGroundCursor *, void *, const GroundCursorPos *at)
    {
        Log("cursor at %s", Words(at, 3).c_str());
    }
    static void ShowErrors(const SnapState *state, uint32_t flag)
    {
        Log("errors shown, %u", flag);
        LogReports("shown", *state);
    }
    static void __fastcall ShowErrorsImage(cTSUserToolBuyBuild *, void *, const SnapState *state, uint32_t flag)
    {
        ShowErrors(state, flag);
    }
    static void __cdecl ShowErrorsOurs(cTSUserToolBuyBuild *, const SnapState *state, uint32_t flag)
    {
        ShowErrors(state, flag);
    }
    // The base's own Init is not under test: it finds the undo manager.
    static bool __fastcall Init(cTSUserToolBuyBuild *self, void *, uint32_t a1)
    {
        Log("base init %s", Name(reinterpret_cast<const void *>(uintptr_t(a1))).c_str());
        self->mUndoManager = reinterpret_cast<cITSUserToolUndoManager *>(&W().undoManager);
        return false;
    }
    static void *OurInit()
    {
        static const cTSUserToolBuyBuild probe;
        void **table;
        std::memcpy(&table, &probe, sizeof(table));
        return shape::VirtualMemberCode(&cTSUserToolBuyBuild::Init, table);
    }
};

struct AreaServices {
    GroundServices ground;
    shape::StandIn setAwning{0x6bcea6, &cTSUserToolUndoableAwning::SetAwning, &AreaStands::SetAwning};
    shape::StandIn listTiles{0x6bce20, &cTSUserToolUndoableAwning::ListTiles, &AreaStands::ListTiles};
    shape::StandIn moveCorner{0x6b8419, &cTSUserToolUndoableFloorElevation::MoveCorner, &AreaStands::MoveCorner};
    shape::StandIn canSetElevation{0x7900f0, &floorelevation::CanSetElevation, &AreaStands::CanSetElevation};
    shape::StandIn awningIndex{0x7f2880, &worldlot::GetOrComputeAwningIndex, &AreaStands::AwningIndex};
    shape::StandIn edgeQuery{0x7f29a0, &worldlot::TileEdgeQuery, &AreaStands::EdgeQuery};
    shape::StandIn structureOrRoof{0x7e0980, &worldstructure::StructureOrRoofAt, &AreaStands::StructureOrRoof};
    shape::StandIn deck1{0x7df630, &worldlot::AnyQuadrantIsDeckFoundationKind1, &AreaStands::Deck1};
    shape::StandIn deck2{0x7df740, &worldlot::AnyQuadrantIsDeckFoundationKind2, &AreaStands::Deck2};
    shape::StandIn roadZone{0x7e1420, &worldheights::IsPointInLotRoadZone, &AreaStands::RoadZone};
    shape::StandIn footprint{0x7eaf50, &cTSObjectFootprintAdapters::BuildFootprint, &AreaStands::Footprint};
    shape::StandIn com{0x1ae18d, &GZCOM, &AreaStands::Com};
    shape::StandIn boxMesh{0xaef5b0, &nGZSceneGraph::MakeBoxMesh, &AreaStands::BoxMesh};
    shape::StandIn bindItems{0xaed340, &nGZSceneGraph::BindNamedBuilderItems, &AreaStands::BindItems};
    shape::StandIn placeCursor{0x79b957, &cTSUserToolGroundCursor::PlaceCursorEffect, &AreaStands::PlaceCursor};
    shape::CodePatch showErrorsImage{0x78e94fu, reinterpret_cast<const void *>(&AreaStands::ShowErrorsImage)};
    shape::CodePatch showErrorsOurs{reinterpret_cast<void *>(&UserToolBuyBuildHelpers::ShowSnapErrors),
                                    reinterpret_cast<const void *>(&AreaStands::ShowErrorsOurs)};
    shape::StandIn init{0x78e15f, AreaStands::OurInit(), &AreaStands::Init};

    void Reset(Rng &rng)
    {
        ground.Reset(rng);
        Area &a = gArea;
        World &w = gWorld;
        AreaTables &t = AreaT();
        w.worldDb.vt = t.database.Slots();
        w.globals.vt = t.globals.Slots();
        w.window.vt = t.window.Slots();
        w.sceneManager.vt = t.scene.Slots();
        w.undoManager.vt = t.undoManager.Slots();
        F().catalog.vt = t.catalog.Slots();
        F().walling.vt = t.walling.Slots();
        gServices.toolbar.vt = t.toolbar.Slots();
        Place(a.com, t.com, "com");
        Place(a.shape, t.shape, "shape");
        Place(a.shapeNode, t.shapeNode, "shapenode");
        Place(a.box, t.box, "box");
        Place(a.effect, t.effect, "effect");
        Place(a.choice, t.choice, "choice");
        Place(a.awningProduct, t.awningProduct, "awningproduct");
        for (int i = 0; i < kRecords; ++i) {
            SetTable(w.record[i].bytes, t.record);
            SetRecordObject(i, nullptr);
            a.memory[i].objects = 0;
            a.memory[i].awnings.clear();
            a.memory[i].heights.clear();
            a.memory[i].cost = int32_t(rng.Below(1200));
        }
        a.pushed.clear();
        a.parts = 0;
        a.chosen = 1 + rng.Below(3);
        a.view = int32_t(rng.Below(4));
        a.effectRuns = rng.Chance(50);

        const auto mask = [&rng] { return rng.Next() ^ (rng.Next() << 12); };
        const auto few = [&] { return rng.Chance(65) ? 0u : mask() & mask() & mask(); };
        a.held = few();
        a.pieceless = few();
        a.bytes = few();
        a.structures = mask();
        a.zones = few();
        a.poles = mask();
        F().floors = few();
        F().sunken = few();
        F().walls = mask() | mask();
        G().decks1 = few();
        G().decks2 = few();
        G().interior = mask() | mask() | mask();
        // Awnings of another kind now and then.
        const uint32_t awnings = 1 + rng.Below(60), others = rng.Chance(60) ? 0 : rng.Below(20);
        for (auto &column : a.awning) {
            for (auto &tile : column) {
                for (WorldPair &there : tile) {
                    there = {kNone, kNone};
                    if (rng.Chance(awnings)) there = {rng.Chance(others) ? 9u : a.chosen, rng.Chance(8) ? kNone : rng.Below(7)};
                }
            }
        }
    }
};

// The objects' rectangles about the corner, at distances on both sides of a pole's edge.
inline void PutRectangles(Rng &rng, float x, float y)
{
    static constexpr float kNear[] = {0.0f, 0.03f, 0.036f, 0.05f, 0.06f, 0.25f, 0.5f};
    for (FakeObject &object : W().object) {
        for (auto &rect : object.rects) {
            const float left = x + (rng.Chance(60) ? 1.0f : -1.0f) * rng.Pick(kNear);
            const float top = y + (rng.Chance(60) ? 1.0f : -1.0f) * rng.Pick(kNear);
            const float width = rng.Chance(15) ? 0.0f : rng.Pick(kNear), height = rng.Chance(15) ? 0.0f : rng.Pick(kNear);
            rect[0] = rng.Chance(50) ? left : left - width, rect[2] = rect[0] + width;
            rect[1] = rng.Chance(50) ? top : top - height, rect[3] = rect[1] + height;
        }
        object.attribute[0x22] = uint16_t(rng.Chance(80) ? 0 : 1);
    }
}

// ---- a tool ----

template <class ToolClass> struct MadeTool : madefx::Made<ToolClass> {
    using madefx::Made<ToolClass>::Get;

    MadeTool(difftest::Context &ctx, uint32_t constructor, uint32_t destructor)
        : madefx::Made<ToolClass>(ctx, constructor, destructor)
    {
        ToolClass *const tool = Get();
        tool->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb);
        W().worldDb.count.Add();
        tool->mUndoManager = reinterpret_cast<cITSUserToolUndoManager *>(&W().undoManager);
        GiveWindow();
        this->Replace(22, kToolSlots, [](void *, void *) -> void { Log("tooltips go"); });
        this->Replace(24, kToolSlots, [](void *, void *, const char *name, const float *at) -> void {
            Log("%s at %s", name, Words(at, 3).c_str());
        });
        this->Replace(26, kToolSlots, [](void *, void *, const float *at, const void *effect) -> void {
            Log("%s goes to %s", Name(effect).c_str(), Words(at, 3).c_str());
        });
        this->Replace(28, kToolSlots, [](void *, void *, const char *name, Plain **place) -> void {
            Log("cursor becomes %s", name);
            if (*place) (*place)->count.Drop();
            gArea.effect.count.Add();
            *place = &gArea.effect;
        });
        this->Replace(54, kToolSlots, [](void *, void *, uint32_t atCenter) -> void { Log("error tooltip %u", atCenter & 0xff); });
    }
    ~MadeTool()
    {
        for (const int index : gArea.pushed) gWorld.record[index].count.Drop();
        for (const int index : gArea.pushed) {
            if (gWorld.record[index].count.refs == gWorld.record[index].count.initial) Forget(index);
        }
        gArea.pushed.clear();
    }
    // Its Shutdown lets go of it.
    void GiveWindow()
    {
        Get()->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&W().window);
        W().window.count.Add();
    }
    // One of the tool's own functions: the original's at the RVA, or ours.
    template <class R, class... P, class... A>
    R Call(difftest::Context &ctx, uint32_t rva, R (ToolClass::*ours)(P...), A... arguments)
    {
        if (gSide) return (Get()->*ours)(arguments...);
        return ctx.Original<R(__thiscall *)(void *, P...)>(rva)(Get(), arguments...);
    }
};

// A place to drag from or to, on a quarter of a tile, now and then a hair off a corner.
inline GroundCursorPos AnyPosition(Rng &rng, int32_t level)
{
    GroundCursorPos at{rng.Quarter(4, 17), rng.Quarter(4, 17), level};
    if (rng.Chance(10)) at.x += rng.Chance(50) ? 0.0001f : -0.0001f;
    return at;
}
inline WorldCell AnyCell(Rng &rng, int32_t level) { return {int32_t(rng.Below(6)) + 3, int32_t(rng.Below(6)) + 3, level}; }

inline void LogArea()
{
    uint32_t hash = 0;
    for (const auto &column : gArea.awning) {
        for (const auto &tile : column) {
            for (const WorldPair &there : tile) hash = hash * 31 + there.first * 17 + there.second;
        }
    }
    uint32_t heights = 0;
    for (const auto &column : gFloors.elevation) {
        for (const auto &corner : column) {
            for (const float height : corner) heights = heights * 31 + Bits(height);
        }
    }
    Log("awnings %08x heights %08x", hash, heights);
}

} // namespace areafx
