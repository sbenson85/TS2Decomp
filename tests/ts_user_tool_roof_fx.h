#pragma once
// The lot that the roof tools' tests run on (src/ts/cTSUserToolRoof.h, src/ts/cTSUserToolAutoRoof.h), over the object tool's
// world (tests/user_tool_object_fx.h). Both sides see the same one, filled from the seed.
//
// Questions about the lot are answered from their arguments, so a wrong question gets a wrong answer; they are not logged:
// how often a side asks is its own business. What changes something is logged. A preview's mesh is logged as one number for
// each kind of its contents. In some runs nothing is refused.
//
// fakes: cIWorldDB, cIWorldRoof, cIPartitionManager, cITSCatalog, cITSProductRoof, cITSProductPartition, cITSMainToolbar,
// fakes: cISceneManager, cIGZCOM, cIShape, cIShapeRefNode, cITransformNode, cIGeometryNode, cIIndexedMeshBuilder
#include "user_tool_made_fx.h"
#include "user_tool_record_fx.h"

#include "gz/cIGZFrameWork.h"
#include "rz/Singleton_20ddfb.h" // RZFramework
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "sg/SGUtilities.h"
#include "sg/cShape.h"
#include "ts/PatternPrices.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cTSUserToolAutoRoof.h"
#include "ts/cTSUserToolRoof.h"
#include "ts/cTSUserToolUndoableFloorPattern.h"
#include "world/FloorLayingRules.h"
#include "world/RoofGeometryHelpers.h"
#include "world/RoofHelpers.h"
#include "world/WallPlacementRules.h"
#include "world/WorldHeights.h"
#include "world/cWorldRoof.h"

#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace rooftoolfx {

using namespace madefx;

using RoofTool = cTSUserToolRoof;
using Kind = RoofTool::Kind;
using RoofType = RoofTool::RoofType;
using Mode = RoofTool::Mode;
using nTSWorld::LayerVertex;
using nTSWorld::tRoofObject;
using nTSWorld::WorldTile;
using ObjectPlacement::SnapState;
using worldstructure::WallSegment;

constexpr int32_t kFirstRoofId = 40;
constexpr int kRoofs = 8;
constexpr int kRoofRecords = 40;
constexpr float kLevelHeight = 3.0f;

// A fake whose virtual base keeps the count.
struct FakePart {
    void **vt;
    const int32_t *bases;
    Plain part;
};

struct Site {
    uint32_t salt;
    int refusals; // how many of 100 questions get the unwelcome answer
    int covered;  // of 100 points have a roof over them
    int walled;   // of 100 places for a wall have one
    bool isLevel; // the ground is
    bool hasNoLot; // the services do not have it
    tRoofObject roof[kRoofs];
    Plain roofs, partitions, catalog, product, toolbar, com, shape, rootNode, shapeNode, geometry, variant, message,
        framework;
    FakePart mesh, tangents, wallProduct;
    FakeUndoable record[kRoofRecords];
    int nextRecord;
    uint32_t meshHash[5];
    uint32_t parts; // the shape's
    int32_t width, height, levelCount;
    float wallHeight, pitch, slope, resaleShare;
    uint32_t wallPrice;
    int32_t toolbarLevel, view, lastFrame;
    float toolbarPitch;
    bool isCursorHidden, skipsTangents;
    uint32_t productId, messageType;
    GroundCursorPos cursor; // where the mouse is
};
inline Site gSite;
inline std::map<std::string, uint64_t> gSeen; // what took place on the original's side, for RequireSeen

inline void Saw(const char *what)
{
    const difftest::NotCounted pause;
    if (!gSide) ++gSeen[what];
}
inline void RequireSeen(difftest::Context &ctx, std::initializer_list<const char *> outcomes, uint64_t atLeast = 20)
{
    for (const char *const outcome : outcomes) fuzz::RequireOccurred(ctx, outcome, gSeen[outcome], atLeast);
}

inline uint32_t Mix(std::initializer_list<uint32_t> words)
{
    uint32_t hash = gSite.salt;
    for (const uint32_t word : words) {
        hash = (hash ^ word) * 0x9e3779b1u;
        hash ^= hash >> 15;
    }
    return hash;
}
// Something unwelcome; the first word is the question's own.
inline bool Refused(std::initializer_list<uint32_t> words) { return Mix(words) % 100 < uint32_t(gSite.refusals); }
// A float as its bits; the zeros are the same one.
inline uint32_t Word(float value) { return value == 0.0f ? 0 : Bits(value); }
inline uint32_t PointWord(const void *point)
{
    float at[3];
    std::memcpy(at, point, sizeof(at));
    return Mix({Word(at[0]), Word(at[1]), Bits(at[2])});
}
inline uint32_t WallWord(const WallSegment *wall) { return Mix({PointWord(&wall->from), PointWord(&wall->to)}); }
inline uint32_t TileWord(const WorldTile *tile)
{
    return Mix({uint32_t(tile->x), uint32_t(tile->y), uint32_t(tile->level), uint8_t(tile->segments)});
}
inline std::string Floats(const float *at, int count)
{
    std::string text;
    char number[32];
    for (int i = 0; i < count; ++i) {
        std::snprintf(number, sizeof(number), "%s%.9g", i ? " " : "", at[i] == 0.0f ? 0.0 : double(at[i]));
        text += number;
    }
    return text;
}
// Two coordinates and a level.
inline std::string Position(const void *at)
{
    float xy[2];
    int32_t level;
    std::memcpy(xy, at, sizeof(xy));
    std::memcpy(&level, static_cast<const uint8_t *>(at) + 8, sizeof(level));
    return Floats(xy, 2) + " / " + std::to_string(level);
}
inline std::string Ids(const std::vector<int32_t> &ids)
{
    std::string text;
    for (const int32_t id : ids) text += " " + std::to_string(id);
    return text;
}

inline bool HasWall(const WallSegment *wall) { return Mix({1, WallWord(wall)}) % 100 < uint32_t(gSite.walled); }
// The first two are as good as equal, the others are not.
inline float HeightOf(uint32_t hash)
{
    static const float kHeights[] = {2.0f, FromBits(int32_t(Bits(2.0f)) + 2), 2.5f, 3.5f};
    return kHeights[hash % 4];
}
inline tRoofObject *RoofById(int32_t id)
{
    if (id < kFirstRoofId || id >= kFirstRoofId + kRoofs) Die("roof", std::to_string(id).c_str());
    return &gSite.roof[id - kFirstRoofId];
}
template <class Matches> void ListRoofs(nTSWorld::RoofIds *out, Matches matches)
{
    for (const tRoofObject &roof : gSite.roof) {
        if (matches(roof)) out->push_back(int32_t(roof.mRoofId));
    }
}

inline void LogChildren(cTSUserToolUndoable *record)
{
    for (auto *const list : {&record->mPreChildren, &record->mPostChildren, &record->mMidChildren}) {
        for (const auto &child : *list) {
            Log("  %s has %s %s", Name(record).c_str(),
                list == &record->mPreChildren ? "first" : list == &record->mPostChildren ? "last" : "in it",
                Name(child.Get()).c_str());
        }
        list->clear();
        list->shrink_to_fit();
    }
}

inline void AddToMesh(int kind, std::initializer_list<uint32_t> words)
{
    uint32_t &hash = gSite.meshHash[kind];
    for (const uint32_t word : words) hash = (hash ^ word) * 0x01000193u + 1;
}
inline uint32_t MeshWord(float value) { return value != value ? 0x7fc00000u : Word(value); }

struct SiteTables {
    Table world, globals, roofs, partitions, catalog, product, toolbar, com, shape, rootNode, shapeNode, geometry, mesh, part,
        tangents, wallProduct, priced, sceneManager, window, simSystem, undoManager, record, variant, message, framework, settings;

    SiteTables()
        : world(T().worldDb), globals(T().globals), sceneManager(T().sceneManager), window(T().window),
          simSystem(T().simSystem), record(T().record), settings(T().settings)
    {
        LotTables();
        ToolTables();
        PreviewTables();
        RecordTables();
    }

private:
    void LotTables()
    {
        world
            .On(7, [](Plain *, void *, int32_t low, int32_t high) -> void {
                Log("levels %d %d", low, high);
                Saw("the lot got a level");
                W().maxLevel = high;
            })
            .On(36, [](Plain *, void *) -> void * { return &gSite.roofs; })
            .On(39, [](Plain *, void *) -> void * { return &gSite.partitions; })
            .On(62, [](Plain *, void *, const WorldTile *corner) -> float { return float(corner->level) * kLevelHeight; })
            .On(75, [](Plain *, void *) -> float { return 0.0f; })
            .On(76, [](Plain *, void *) -> float { return 0.0f; })
            .On(77, [](Plain *, void *) -> float { return float(gSite.width); })
            .On(78, [](Plain *, void *) -> float { return float(gSite.height); })
            .On(79, [](Plain *, void *) -> float { return float(gSite.width); })
            .On(80, [](Plain *, void *) -> float { return float(gSite.height); })
            .On(85, [](Plain *, void *) -> int32_t { return gSite.width; })
            .On(86, [](Plain *, void *) -> int32_t { return gSite.height; })
            .On(90, [](Plain *, void *) -> int32_t { return gSite.levelCount; })
            .On(95, [](Plain *, void *) -> float { return gSite.wallHeight; });

        roofs
            .On(11, [](Plain *, void *) -> void { Log("the roofs are refreshed"); })
            .On(18, [](Plain *, void *, int32_t id, float pitch) -> void {
                Log("roof %d gets pitch %g", id, pitch);
                Saw("a roof got a pitch");
            })
            .On(22, [](Plain *, void *, const nTSWorld::WorldPoint *point, uint32_t gableEndsOnly) -> float {
                const uint32_t hash = Mix({2, PointWord(point), gableEndsOnly & 0xff});
                // Often the height of a roof with or without eaves that starts on the level.
                static constexpr float kLifts[] = {0.0f, -0.42f, 0.42f};
                return float(point->level) * kLevelHeight + kLifts[hash % 3] +
                       (hash / 3 % 2 ? 0.0f : float(hash / 6 % 8) * 0.25f);
            })
            .On(25, [](Plain *, void *, int32_t id) -> void * { return RoofById(id); })
            .On(26, [](Plain *, void *, nTSWorld::RoofIds *out, int32_t level, uint32_t nearby) -> void {
                ListRoofs(out, [&](const tRoofObject &roof) {
                    return Mix({3, roof.mRoofId, uint32_t(level), nearby & 0xff}) % 2 != 0;
                });
            })
            .On(27, [](Plain *, void *, nTSWorld::RoofIds *out, int32_t level, int32_t type) -> void {
                ListRoofs(out, [&](const tRoofObject &roof) {
                    return Mix({4, roof.mRoofId, uint32_t(level), uint32_t(type)}) % 4 == 0;
                });
            })
            .On(28, [](Plain *, void *, nTSWorld::RoofIds *out) -> void {
                ListRoofs(out, [&](const tRoofObject &roof) { return Mix({5, roof.mRoofId}) % 100 >= uint32_t(gSite.refusals); });
            })
            .On(30, [](Plain *, void *, int32_t id, float x, float y, int32_t level, uint32_t interpolate) -> float {
                return HeightOf(Mix({6, uint32_t(id), Word(x), Word(y), uint32_t(level), interpolate & 0xff}));
            })
            .On(31, [](Plain *, void *, const nTSWorld::WorldPoint *point, uint32_t includeEaves) -> uint32_t {
                const uint32_t hash = Mix({7, PointWord(point), includeEaves & 0xff});
                return fuzz::DirtyBool(hash % 100 < uint32_t(gSite.covered));
            })
            .On(32, [](Plain *, void *, int32_t id, const float *point) -> uint32_t {
                return fuzz::DirtyBool(Mix({8, uint32_t(id), Word(point[0]), Word(point[1])}) % 4 != 0);
            })
            .On(36, [](Plain *, void *, int32_t id) -> uint32_t { return fuzz::DirtyBool(Mix({9, uint32_t(id)}) % 2 != 0); })
            .On(40, [](Plain *, void *, float clearance, const nTSWorld::WorldPoint *point, uint32_t nearCorners) -> uint32_t {
                return fuzz::DirtyBool(Mix({10, Word(clearance), PointWord(point), nearCorners & 0xff}) % 2 != 0);
            })
            .On(42, [](Plain *, void *) -> float { return gSite.pitch; });

        partitions
            .On(42, [](Plain *, void *, const LayerVertex *vertex) -> uint32_t {
                return fuzz::DirtyBool(Mix({11, PointWord(vertex)}) % 200 < uint32_t(gSite.refusals));
            })
            .On(44, [](Plain *, void *, const WallSegment *wall) -> uint32_t { return fuzz::DirtyBool(HasWall(wall)); })
            .On(50, [](Plain *, void *, const WallSegment *wall) -> uint32_t {
                return HasWall(wall) ? 1 + Mix({12, WallWord(wall)}) % 4 : 0;
            })
            .On(86, [](Plain *, void *, int32_t kind) -> void { Log("the walls changed: %d", kind); });

        globals.On(16, [](Plain *, void *) -> void * { return &gSite.catalog; });
        catalog
            .On(23, [](Plain *, void *, uint32_t key) -> void * {
                if (key != 3) Die("wall in the catalogue", std::to_string(key).c_str());
                return &gSite.wallProduct;
            })
            .On(64, [](Plain *, void *, uint32_t id) -> void * {
                if (id != gSite.productId) Die("roof in the catalogue", std::to_string(id).c_str());
                return &gSite.product;
            })
            .On(79, [](Plain *, void *) -> float { return gSite.resaleShare; });
        product.On(5, [](Plain *, void *) -> const char * { return "a dormer's effect"; })
            .On(6, [](Plain *, void *) -> const char * { return "a floor's pattern"; })
            .On(7, [](Plain *, void *) -> float { return gSite.slope; });
        priced.On(20, [](Plain *, void *) -> uint32_t { return gSite.wallPrice; });
    }

    void ToolTables()
    {
        toolbar.On(26, [](Plain *, void *) -> int32_t { return gSite.toolbarLevel; })
            .On(27, [](Plain *, void *, int32_t level) -> void {
                Log("toolbar level %d", level);
                Saw("the toolbar went up");
                gSite.toolbarLevel = level;
            })
            .On(28, [](Plain *, void *) -> int32_t { return gSite.view; })
            .On(29, [](Plain *, void *, int32_t view) -> void {
                Log("toolbar view %d", view);
                gSite.view = view;
            })
            .On(60, [](Plain *, void *, float *pitch) -> uint32_t {
                if (gSite.toolbarPitch != 0.0f) *pitch = gSite.toolbarPitch;
                return fuzz::DirtyBool(gSite.toolbarPitch != 0.0f);
            });
        window
            .On(34, [](Plain *, void *, int32_t x, int32_t y, float *point, float *distance) -> int32_t {
                if (distance) Die("pick roof", "distance");
                const uint32_t hash = Mix({13, uint32_t(x), uint32_t(y)});
                if (hash % 4 == 0) return -1;
                const float at[] = {float(x) * 0.25f, float(y) * 0.25f, float(hash / 4 % 9) * 0.5f};
                std::memcpy(point, at, sizeof(at));
                return kFirstRoofId + int32_t(hash / 64 % kRoofs);
            })
            .On(38, [](Plain *, void *, int32_t cost, uint32_t flags) -> void {
                Log("cost %d flags %u", cost, flags & 0xff);
                Saw(flags & 0xff ? "too dear" : "affordable");
            })
            .On(39, [](Plain *, void *) -> void { Log("cost hidden"); })
            .On(41, [](Plain *, void *, int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint32_t diagonal) -> void {
                Log("dimensions %d %d %d %d %u", x1, y1, x2, y2, diagonal & 0xff);
            })
            .On(42, [](Plain *, void *) -> void { Log("dimensions hidden"); });
        simSystem.On(32, [](Plain *, void *, uint32_t skill, void **out) -> uint32_t {
            Log("string %u", skill);
            if (!W().lookupAnswer) return fuzz::DirtyBool(false);
            W().message.count.Add();
            *out = &W().message;
            return fuzz::DirtyBool(true);
        });
        settings.On(9, [](Plain *, void *, const GZServiceString *key, gz::AnyBoolean *out) -> uint32_t {
            // The curves of the pagodas' roofs stay as they are.
            if (std::strstr(key->c_str(), "agoda")) return 0;
            if (std::strcmp(key->c_str(), "skipTangentsInVertexData") != 0) Die("setting", key->c_str());
            out->mValue = gSite.skipsTangents;
            return 1;
        });
        framework.On(5, [](Plain *, void *, uint32_t service, uint32_t, void **out) -> uint32_t {
            Plain *const found = service == 0x0ac1887e   ? &W().settings
                                 : service == 0x4a037ee3 && !gSite.hasNoLot ? &W().worldDb
                                                         : nullptr;
            if (found) found->count.Add(), *out = found;
            return fuzz::DirtyBool(found != nullptr);
        });
        variant.On(78, [](Plain *, void *) -> void * { return &gSite.productId; });
        message.On(4, [](Plain *, void *) -> uint32_t { return gSite.messageType; })
            .On(9, [](Plain *, void *) -> uint32_t { return Mix({14}); });
    }

    void PreviewTables()
    {
        com.On(3, [](Plain *, void *, uint32_t classId, uint32_t iid, void **out) -> uint32_t {
            Log("new %#x %#x", classId, iid);
            Site &s = gSite;
            switch (classId) {
            case 0x65246462: s.rootNode.count.Add(), *out = &s.rootNode; break;
            case 0x65245517: s.shapeNode.count.Add(), *out = &s.shapeNode; break;
            case 0xfc6eb1f7: s.shape.count.Add(), *out = &s.shape; break;
            case 0x7ba3838c: s.geometry.count.Add(), *out = &s.geometry; break;
            case 0x9bffc10d: s.mesh.part.count.Add(), *out = &s.mesh; break;
            case 0x5d054225: s.tangents.part.count.Add(), *out = &s.tangents; break;
            default: Die("com", std::to_string(classId).c_str());
            }
            return 1;
        });
        Refs(shape)
            .On(34, [](Plain *, void *, const char *material, const char *subset) -> uint32_t {
                Log("shape has %s on %s", material, subset);
                return 1;
            })
            .On(41, [](Plain *, void *, Plain *added, int32_t lod) -> uint32_t {
                Log("shape gets %s at %d", Name(added).c_str(), lod);
                return ++gSite.parts;
            })
            .On(42, [](Plain *, void *, int32_t lod) -> uint32_t {
                Log("shape loses its part at %d", lod);
                Saw("the shape was emptied");
                return --gSite.parts;
            })
            .On(52, [](Plain *, void *, nGZSceneGraph::cShapeLodInfo *out) -> void * {
                std::memset(out, 0xee, sizeof(*out));
                out->mPartCount = gSite.parts;
                return out;
            });
        Refs(rootNode)
            .On(34, [](Plain *self, void *) -> void * { return self->parent; })
            .On(64, [](Plain *, void *, const float *at) -> void { Log("root at %s", Floats(at, 3).c_str()); });
        Refs(shapeNode)
            .On(77, [](Plain *, void *, const char *layer) -> void { Log("shape node layer %s", layer); })
            .On(94, [](Plain *, void *, Plain *added) -> void { Log("shape node gets %s", Name(added).c_str()); });
        sceneManager
            .On(8, [](Plain *, void *, Plain *node, int32_t frame) -> void {
                Log("scene shows %s in %d", Name(node).c_str(), frame);
                Saw("the preview was shown");
                node->parent = &W().node[kSceneNode];
            })
            .On(10, [](Plain *, void *, Plain *node, int32_t frame) -> void {
                Log("scene loses %s in %d", Name(node).c_str(), frame);
                Saw("the preview was hidden");
                node->parent = nullptr;
            })
            .On(11, [](Plain *, void *, Plain *parent, Plain *node) -> void {
                Log("%s gets %s", Name(parent).c_str(), Name(node).c_str());
            })
            .On(20, [](Plain *, void *) -> int32_t { return gSite.lastFrame; });
        Refs(geometry).On(32, [](Plain *, void *, void *added) -> void { Log("geometry gets %s", Name(added).c_str()); });
        Refs(part);
        tangents.On(0, [](FakePart *, void *, const char *name) -> void { Log("tangents for %s", name); });

        enum { kPositions, kNormals, kTextures, kFaces, kGroups };
        mesh.On(0, [](FakePart *, void *, uint32_t keep) -> void {
                Log("mesh reset %u", keep & 0xff);
                for (uint32_t &hash : gSite.meshHash) hash = 0;
            })
            .On(1, [](FakePart *, void *) -> void {
                Log("mesh done: %s", Words(gSite.meshHash, 5).c_str());
                Saw("a shape was drawn");
            })
            .On(3, [](FakePart *, void *, uint32_t count, const float *at) -> void {
                for (uint32_t i = 0; i < count * 3; ++i) AddToMesh(kPositions, {MeshWord(at[i])});
            })
            .On(9, [](FakePart *, void *, const float *at) -> void {
                AddToMesh(kPositions, {MeshWord(at[0]), MeshWord(at[1]), MeshWord(at[2])});
            })
            .On(10, [](FakePart *, void *, const float *to) -> void {
                AddToMesh(kNormals, {MeshWord(to[0]), MeshWord(to[1]), MeshWord(to[2])});
            })
            .On(11, [](FakePart *, void *, const float *uv, uint32_t set) -> void {
                AddToMesh(kTextures, {MeshWord(uv[0]), MeshWord(uv[1]), set});
            })
            .On(27, [](FakePart *, void *, const char *name) -> void { Log("group %s", name); })
            .On(28, [](FakePart *, void *) -> void { AddToMesh(kGroups, {1}); })
            .On(29, [](FakePart *, void *) -> void { AddToMesh(kGroups, {2, gSite.meshHash[kFaces]}); })
            .On(30, [](FakePart *, void *, uint32_t count, const uint32_t *indices, int32_t offset) -> void {
                for (uint32_t i = 0; i < count; ++i) AddToMesh(kFaces, {indices[i], uint32_t(offset)});
            })
            .On(35, [](FakePart *, void *, uint32_t index) -> void { AddToMesh(kFaces, {1, index}); })
            .On(36, [](FakePart *, void *, uint32_t index) -> void { AddToMesh(kFaces, {2, index}); })
            .On(37, [](FakePart *, void *, uint32_t index, uint32_t set) -> void { AddToMesh(kFaces, {3, index, set}); });
    }

    void RecordTables()
    {
        undoManager.On(3, [](Plain *, void *, uint32_t classId, void **out) -> void {
            if (gSite.nextRecord == kRoofRecords) Die("undo manager", "record");
            FakeUndoable *const made = &gSite.record[gSite.nextRecord++];
            Log("new record %#x: %s", classId, Name(made).c_str());
            made->count.Add();
            *out = made;
        });
        record
            .On(13, [](FakeUndoable *self, void *) -> int32_t {
                return int32_t(Mix({15, uint32_t(self - gSite.record)}) % 3000);
            })
            .On(26, [](FakeUndoable *self, void *, int32_t id, uint32_t announced) -> uint32_t {
                Log("%s takes away roof %d, announced %u", Name(self).c_str(), id, announced & 0xff);
                Saw("a roof without walls was removed");
                return fuzz::DirtyBool(true);
            });
    }
};
inline SiteTables &SiteT()
{
    static SiteTables tables;
    return tables;
}

// ---- what the tools call that is not under test ----

using Cursor = cTSUserToolGroundCursor;
// For the table of the tool's base, which is not one that is made by itself.
struct BaseProbe final : Cursor {
    uint32_t UnidentifiedSlot15() override { return 0; }
};
template <class Member> void *BaseCode(Member member)
{
    static const BaseProbe probe;
    void **table;
    std::memcpy(&table, static_cast<const void *>(&probe), sizeof(table));
    return shape::VirtualMemberCode(member, table);
}
template <class R, class... A> R CallSlot(void *object, int slot, A... arguments)
{
    void **const table = *static_cast<void ***>(object);
    return reinterpret_cast<R(__thiscall *)(void *, A...)>(table[slot])(object, arguments...);
}

struct SiteStands {
    static cIGZFrameWork *__cdecl FrameWork() { return reinterpret_cast<cIGZFrameWork *>(&gSite.framework); }
    static void __cdecl BindItems(const char *name, cIGZUnknown *builder, cIGZUnknown *part)
    {
        Log("%s for %s in %s", name, Name(builder).c_str(), Name(part).c_str());
    }
    static cIGZCOM *__cdecl Com() { return reinterpret_cast<cIGZCOM *>(&gSite.com); }

    // The base's.
    static bool __fastcall Init(cTSUserToolBuyBuild *self, void *, uint32_t a1)
    {
        Log("base init with %s", Name(reinterpret_cast<const void *>(a1)).c_str());
        self->mUndoManager = reinterpret_cast<cITSUserToolUndoManager *>(&W().undoManager);
        return false;
    }
    static bool __fastcall Shutdown(void *, void *)
    {
        Log("base shut down");
        return false;
    }
    static void __fastcall Deactivate(void *, void *) { Log("base deactivated"); }
    static uint32_t __fastcall Message(void *, void *, uint32_t message, uint32_t handled)
    {
        Log("base hears of %s %u", Name(reinterpret_cast<const void *>(message)).c_str(), handled);
        return 0x55;
    }
    // The mouse's events become the slots of the cursor on the ground.
    static void __fastcall Down(cTSUserToolBuyBuild *self, void *, const int32_t *pos)
    {
        Log("base: down at %d %d", pos[0], pos[1]);
        self->mButtonDown = true;
        CallSlot<void>(self, 56, &gSite.cursor);
    }
    static void __fastcall Up(cTSUserToolBuyBuild *self, void *, const int32_t *pos)
    {
        Log("base: up at %d %d", pos[0], pos[1]);
        self->mButtonDown = false;
        CallSlot<void>(self, 57, &gSite.cursor);
    }
    static void __fastcall Move(cTSUserToolBuyBuild *self, void *, const int32_t *pos)
    {
        Log("base: move to %d %d", pos[0], pos[1]);
        CallSlot<void>(self, self->mButtonDown ? 58 : 55, &gSite.cursor);
    }

    static void __fastcall ReplaceEffect(void *, void *, const char *name) { Log("cursor effect %s", name); }
    static void __fastcall PlaceEffect(void *, void *, const GroundCursorPos *at) { Log("cursor at %s", Position(at).c_str()); }
    static void __fastcall SetEffectPosition(void *, void *, const float *at) { Log("effect at %s", Floats(at, 3).c_str()); }
    static void __fastcall SetEffectRotation(void *, void *, const float *to) { Log("effect turned %s", Floats(to, 4).c_str()); }
    static void __fastcall HideEffect(void *, void *) { Log("effect hidden"); }
    static uint32_t __fastcall IsEffectHidden(void *, void *) { return fuzz::DirtyBool(gSite.isCursorHidden); }

    static void __cdecl ShowErrors(cTSUserToolBuyBuild *, const SnapState *state, uint32_t flag)
    {
        LogReports("shown", *state);
        // Of those with the same code the last one counts.
        for (const auto &[code, report] : state->ReportsByCode()) Log("  %#x at %s", code, Words(&report.Position(), 3).c_str());
        Log("  %u", flag);
        Saw("a fault was shown");
    }
    static void __fastcall ShowErrorsOriginal(cTSUserToolBuyBuild *self, void *, const SnapState *state, uint32_t flag)
    {
        ShowErrors(self, state, flag);
    }

    // The world's.
    static double __cdecl GroundHeightAt(const nTSWorld::WorldPoint *point)
    {
        return gSite.isLevel ? double(float(point->level) * kLevelHeight) : double(Mix({20, PointWord(point)}) % 5) * 0.25;
    }
    static uint32_t __cdecl IsFree(const nTSWorld::WorldPoint *point)
    {
        return fuzz::DirtyBool(!Refused({21, PointWord(point)}));
    }
    static uint32_t __cdecl IsBelowDeck(const worldmath::TileQuadrant *tile)
    {
        return fuzz::DirtyBool(
            Refused({22, uint32_t(tile->x), uint32_t(tile->y), uint32_t(tile->level), uint32_t(tile->quadrant)}));
    }
    static uint32_t __cdecl CanPlaceWall(const WallSegment *wall, const uint32_t *wallId, SnapState *state)
    {
        const uint32_t hash = Mix({23, WallWord(wall), *wallId});
        if (hash % 300 >= uint32_t(gSite.refusals)) return fuzz::DirtyBool(true);
        if (state && hash / 300 % 4 != 0) {
            state->Add(ObjectPlacement::SnapErrorReport(0x30 + int32_t(hash / 1200 % 3), {wall->to.x, wall->to.y, 0.0f}));
        }
        Saw("a wall was refused");
        return fuzz::DirtyBool(false);
    }
    static uint32_t __cdecl CanLayFloor(const WorldTile *tile, const void *report, const void *tool, uint32_t onFloor)
    {
        return fuzz::DirtyBool(!Refused({24, TileWord(tile), report != nullptr, tool != nullptr, onFloor & 0xff}));
    }
    static void __fastcall LayFloor(void *self, void *, const WorldTile *tile, const nTSWorld::WorldName *pattern)
    {
        Log("%s: floor %d %d %d quarters %x %s", Name(self).c_str(), tile->x, tile->y, tile->level, uint8_t(tile->segments),
            pattern->text ? pattern->text : "null");
        Saw("a floor was laid");
    }
    static int32_t __cdecl FloorPrice(const nTSWorld::WorldName *pattern, uint32_t resale)
    {
        Log("price of floor %s %u", pattern->text ? pattern->text : "null", resale & 0xff);
        return int32_t(Mix({25}) % 20);
    }
    static int32_t __cdecl RoofPrice(int32_t type) { return int32_t(Mix({26, uint32_t(type)}) % 60); }

    // What puts roofs up and takes them down.
    static void __cdecl AddRoof(const nTSWorld::tRoofCorner *a, const nTSWorld::tRoofCorner *b, int32_t type, int32_t *outId,
                                void *record, uint32_t announced, float pitch, uint32_t kind)
    {
        Log("%s adds roof %s to %s, type %d, id %d, announced %u, pitch %g, kind %u", Name(record).c_str(), Position(a).c_str(),
            Position(b).c_str(), type, *outId, announced & 0xff, pitch, kind);
        Saw("a roof was built");
        *outId = kFirstRoofId + int32_t(Mix({27}) % kRoofs);
        if (Mix({28}) % 8 != 0) RoofById(*outId)->mType = type;
    }
    static void __cdecl PlaceGableWalls(int32_t id, float minX, float maxX, float minY, float maxY, int32_t level, void *removed,
                                        void *built)
    {
        const float box[] = {minX, maxX, minY, maxY};
        Log("gable walls of %d: %s, level %d, %s %s", id, Floats(box, 4).c_str(), level, Name(removed).c_str(),
            Name(built).c_str());
        Saw("gable walls were placed");
    }
    static void __cdecl PlaceDiagonalGableWalls(int32_t id, void *removed, void *built)
    {
        Log("diagonal gable walls of %d: %s %s", id, Name(removed).c_str(), Name(built).c_str());
        Saw("diagonal gable walls were placed");
    }
    static void __cdecl PlaceDiagonalHalfRoofWalls(int32_t id, void *removed, void *built)
    {
        Log("diagonal high end of %d: %s %s", id, Name(removed).c_str(), Name(built).c_str());
        Saw("a diagonal high end was closed");
    }
    static void __cdecl PlaceStraightWalls(int32_t id, int32_t direction, int32_t count, const LayerVertex *start,
                                           uint32_t isRoofWall, void *removed, void *built)
    {
        Log("walls of %d: %d from %s to %d, a roof's %u, %s %s", id, count, Position(start).c_str(), direction,
            isRoofWall & 0xff, Name(removed).c_str(), Name(built).c_str());
        Saw("walls were placed");
    }
    // The record of roofs, or of floors, is not empty now: its list has two pointers.
    static void FillRecord(void *record)
    {
        static_assert(offsetof(cTSUserToolUndoableRoof, mRoofs) == offsetof(cTSUserToolUndoableFloorPattern, mChanges));
        void *const list[] = {&gSite, &gSite.roof[1]};
        std::memcpy(static_cast<uint8_t *>(record) + offsetof(cTSUserToolUndoableRoof, mRoofs), list, sizeof(list));
    }
    static uint32_t __cdecl RemoveRoofs(const std::vector<int32_t> *roofs, const std::vector<int32_t> *others, void *record,
                                        void *removed, void *built, SnapState *report, uint32_t announced)
    {
        Log("remove roofs%s, by others%s, %s %s %s, announced %u", Ids(*roofs).c_str(), Ids(*others).c_str(),
            Name(record).c_str(), Name(removed).c_str(), Name(built).c_str(), announced & 0xff);
        LogReports("  fresh", *report);
        const uint32_t hash =
            Mix({29, uint32_t(roofs->size()), uint32_t(others->size()), roofs->empty() ? 0u : uint32_t(roofs->front())});
        const bool removes = !roofs->empty() && hash % 4 != 0;
        if (removes) {
            Saw("roofs were removed");
            if (hash / 4 % 8 != 0) FillRecord(record);
        } else if (hash / 4 % 3 != 0) {
            report->Add(ObjectPlacement::SnapErrorReport(0x35, {1.0f, 2.0f, 3.0f}));
        }
        return fuzz::DirtyBool(removes);
    }
    static uint32_t __cdecl PlaceAutoRoof(int32_t level, int32_t kind, void *roofs, void *removed, void *built, void *floors)
    {
        Log("auto roof %d on level %d: %s %s %s %s", kind, level, Name(roofs).c_str(), Name(removed).c_str(),
            Name(built).c_str(), Name(floors).c_str());
        const uint32_t hash = Mix({30, uint32_t(level)});
        if (hash % 3 == 0) FillRecord(roofs);
        if (hash / 3 % 3 == 0) FillRecord(floors);
        return hash;
    }
};

// A patch of the original's code only, where ours is a function with a different calling convention.
struct SiteServices {
    SiteServices() { gSeen.clear(); }

    recordfx::Cell world{0x10cc298, &gWorld.worldDb};
    recordfx::Cell toolbar{0x10cc28c, &gSite.toolbar};
    // The sounds' keys; the game's static initialisers do not run here.
    recordfx::Cell soundDown{0x10de610, reinterpret_cast<void *>(uintptr_t(0x51))};
    recordfx::Cell soundUp{0x10de614, reinterpret_cast<void *>(uintptr_t(0x52))};
    recordfx::Cell tooltipStyle{0x10dd12c, reinterpret_cast<void *>(uintptr_t(0x53))};
    shape::StandIn framework{0x14323f, &RZFramework, &SiteStands::FrameWork};
    shape::StandIn bindItems{0xaed340, &nGZSceneGraph::BindNamedBuilderItems, &SiteStands::BindItems};
    shape::StandIn com{0x1ae18d, &GZCOM, &SiteStands::Com};
    shape::StandIn init{0x78e15f, BaseCode(&cTSUserToolBuyBuild::Init), &SiteStands::Init};
    shape::StandIn shutdown{0x79ba72, BaseCode(&Cursor::Shutdown), &SiteStands::Shutdown};
    shape::StandIn deactivate{0x78eb4b, BaseCode(&cTSUserToolGroundBased::OnDeactivateTool), &SiteStands::Deactivate};
    shape::StandIn message{0x78e56c, BaseCode(&cTSUserToolBuyBuild::UnidentifiedSlot10), &SiteStands::Message};
    shape::StandIn down{0x78ec25, BaseCode(&cTSUserToolGroundBased::OnEventDown), &SiteStands::Down};
    shape::StandIn up{0x78ec49, BaseCode(&cTSUserToolGroundBased::OnEventUp), &SiteStands::Up};
    shape::StandIn move{0x78ec75, BaseCode(&cTSUserToolGroundBased::OnEventMove), &SiteStands::Move};
    shape::StandIn replaceEffect{0x79ba03, &Cursor::ReplaceCursorEffect, &SiteStands::ReplaceEffect};
    shape::StandIn placeEffect{0x79b957, &Cursor::PlaceCursorEffect, &SiteStands::PlaceEffect};
    shape::StandIn effectPosition{0x79b948, &Cursor::SetCursorEffectPosition, &SiteStands::SetEffectPosition};
    shape::StandIn effectRotation{0x79b939, &Cursor::SetCursorEffectRotation, &SiteStands::SetEffectRotation};
    shape::StandIn hideEffect{0x79b90d, &Cursor::HideCursorEffect, &SiteStands::HideEffect};
    shape::StandIn isEffectHidden{0x79b92a, &Cursor::IsCursorEffectHidden, &SiteStands::IsEffectHidden};
    shape::CodePatch showErrors{GameAddress<void>(0x78e94f), &SiteStands::ShowErrorsOriginal};
    shape::CodePatch showErrorsOurs{&UserToolBuyBuildHelpers::ShowSnapErrors, &SiteStands::ShowErrors};
    shape::StandIn isFree{0x7a7d60, &roofplacement::AreTilesAroundFree, &SiteStands::IsFree};
    shape::StandIn isBelowDeck{0x7e0430, &worldheights::IsLevelBelowDeckFoundation, &SiteStands::IsBelowDeck};
    shape::StandIn canPlaceWall{0x79479e, &wallplacement::CanPlaceWall, &SiteStands::CanPlaceWall};
    shape::StandIn canLayFloor{0x798a22, &floorrules::CanLayFloor, &SiteStands::CanLayFloor};
    shape::StandIn layFloor{0x6b7d2c, &cTSUserToolUndoableFloorPattern::LayFloor, &SiteStands::LayFloor};
    shape::StandIn floorPrice{0x7986fb, &patternprices::FloorPrice, &SiteStands::FloorPrice};
    shape::StandIn roofPrice{0x6be303, &cTSUserToolUndoableRoof::PriceOf, &SiteStands::RoofPrice};
    shape::StandIn addRoof{0x7a9c73, &roofplacement::AddRoof, &SiteStands::AddRoof};
    shape::StandIn gableWalls{0x7a844e, &roofplacement::PlaceGableWalls, &SiteStands::PlaceGableWalls};
    shape::StandIn diagonalGableWalls{0x7a7e6c, &roofplacement::PlaceDiagonalGableWalls,
                                      &SiteStands::PlaceDiagonalGableWalls};
    shape::StandIn diagonalHighEnd{0x7a8067, &roofplacement::PlaceDiagonalHalfRoofWalls,
                                   &SiteStands::PlaceDiagonalHalfRoofWalls};
    shape::StandIn straightWalls{0x7a6f55, &roofplacement::PlaceStraightWalls, &SiteStands::PlaceStraightWalls};
    shape::StandIn removeRoofs{0x7a8958, &roofplacement::RemoveRoofs, &SiteStands::RemoveRoofs};
    shape::StandIn placeAutoRoof{0x7a6c69, &roofgeometry::PlaceAutoRoof, &SiteStands::PlaceAutoRoof};
};

// ---- the draws ----

inline void ResetSite(Rng &rng)
{
    constexpr auto kToPart = int32_t(offsetof(FakePart, part)) - 4;
    static const int32_t kBases[] = {-4, kToPart, kToPart, kToPart};
    Site &s = gSite;
    SiteTables &t = SiteT();
    W().worldDb.vt = t.world.Slots();
    W().globals.vt = t.globals.Slots();
    W().sceneManager.vt = t.sceneManager.Slots();
    W().window.vt = t.window.Slots();
    W().simSystem.vt = t.simSystem.Slots();
    W().settings.vt = t.settings.Slots();
    W().undoManager.vt = t.undoManager.Slots();
    Place(s.roofs, t.roofs, "roofs");
    Place(s.partitions, t.partitions, "partitions");
    Place(s.catalog, t.catalog, "catalogue");
    Place(s.product, t.product, "product");
    Place(s.toolbar, t.toolbar, "toolbar");
    Place(s.com, t.com, "com");
    Place(s.shape, t.shape, "shape");
    Place(s.rootNode, t.rootNode, "root");
    Place(s.shapeNode, t.shapeNode, "shapenode");
    Place(s.geometry, t.geometry, "geometry");
    Place(s.variant, t.variant, "variant");
    Place(s.message, t.message, "keymessage");
    const auto placePart = [&](FakePart &fake, Table &face, Table &base, const char *name) {
        Place(fake.part, base, name);
        fake.vt = face.Slots();
        fake.bases = kBases;
    };
    placePart(s.mesh, t.mesh, t.part, "mesh");
    placePart(s.tangents, t.tangents, t.part, "tangents");
    placePart(s.wallProduct, t.wallProduct, t.priced, "wallproduct");

    Place(s.framework, t.framework, "framework");

    s.hasNoLot = false;
    s.salt = rng.Next();
    s.refusals = rng.Chance(50) ? 0 : 1 + int(rng.Below(rng.Chance(50) ? 8 : 60));
    s.covered = rng.Chance(40) ? 0 : int(rng.Below(101));
    s.walled = int(rng.Below(3)) * 40;
    s.isLevel = rng.Chance(75);
    for (int i = 0; i < kRoofs; ++i) {
        tRoofObject &roof = s.roof[i];
        std::memset(static_cast<void *>(&roof), 0, sizeof(roof));
        roof.mRoofId = uint32_t(kFirstRoofId + i);
        roof.mX0 = float(rng.Below(20)), roof.mY0 = float(rng.Below(20));
        roof.mX1 = roof.mX0 + float(1 + rng.Below(8)), roof.mY1 = roof.mY0 + float(1 + rng.Below(8));
        roof.mLevel = roof.mLevel1 = rng.Below(4);
        roof.mType = 1 + int32_t(rng.Below(22));
        roof.mHasEaves = uint8_t(rng.Below(2));
        roof.mRidgeAlongX = uint8_t(rng.Below(2));
        roof.mNoEavesX = uint8_t(rng.Below(2));
        roof.mNoEavesY = uint8_t(rng.Below(2));
        roof.mPitch = 0.5f;
        roof.mUnidentified2c = rng.Below(0x30);
        roof.mEavesX = roof.mEavesY = 0.5f;
    }
    for (int i = 0; i < kRoofRecords; ++i) {
        FakeUndoable &record = s.record[i];
        std::memset(record.bytes, 0, sizeof(record.bytes));
        SetTable(record.bytes, t.record);
        Register(&record, &record.count, "roofrecord", i);
    }
    s.nextRecord = 0;
    s.parts = 0;
    s.width = 12 + int32_t(rng.Below(20));
    s.height = 12 + int32_t(rng.Below(20));
    s.wallHeight = rng.Chance(50) ? 3.0f : 2.7f;
    s.pitch = rng.Quarter(0, 8) + 0.25f;
    s.slope = rng.Quarter(0, 8) + 0.25f;
    s.resaleShare = rng.Quarter(0, 5);
    s.wallPrice = rng.Below(90);
    s.toolbarLevel = int32_t(rng.Below(5)) - 1;
    s.view = int32_t(rng.Below(4));
    s.lastFrame = int32_t(rng.Below(6));
    s.toolbarPitch = rng.Chance(25) ? 0.0f : rng.Quarter(0, 8) + 0.25f;
    s.isCursorHidden = rng.Chance(20);
    s.skipsTangents = rng.Chance(50);
    s.productId = 0;
    s.messageType = 0;
    s.cursor = {};
    W().minLevel = -int32_t(rng.Below(3));
    W().maxLevel = 1 + int32_t(rng.Below(4));
    s.levelCount = W().maxLevel - W().minLevel + 1;
    W().tileObjects = int32_t(rng.Below(4));
    if (rng.Chance(70)) W().minGrade = 3 + int32_t(rng.Below(3));
    if (rng.Chance(60)) W().funds = 50000;
    for (FakeObject &object : W().object) {
        object.attribute[0x22] = rng.Chance(30) ? 0 : uint16_t(1 + rng.Below(0xffff));
    }
}

// Runs `body(rng, tool)` for a tool of each side's, and logs what is left on the records.
template <class Tool, class Body>
void CompareTool(difftest::Context &ctx, size_t outcomes, uint32_t trials, Body body)
{
    const SiteServices services;
    CompareSeeded(ctx, outcomes, trials, [&](Rng &rng) {
        // The world's own stand-in for this one is only there while the sides are compared.
        const shape::StandIn groundHeight{0x7e4680, &worldheights::GroundHeightAt, &SiteStands::GroundHeightAt};
        ResetSite(rng);
        {
            Tool tool(ctx, rng);
            body(rng, tool);
        }
        for (FakeUndoable &record : gSite.record) LogChildren(record.Object());
    });
}

// ---- the roof tool ----

constexpr int kToolSlots = 63;

struct MadeRoofTool : Made<RoofTool> {
    MadeRoofTool(difftest::Context &ctx, Rng &rng) : Made(ctx, 0x6a0e40, 0x6a0f29)
    {
        gNames[Get()] = "the tool";
        W().worldDb.count.Add();
        W().window.count.Add();
        Get()->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb);
        Get()->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&W().window);
        Get()->mUndoManager = reinterpret_cast<cITSUserToolUndoManager *>(&W().undoManager);
        Get()->mUnidentified4C = rng.Chance(6);
        Get()->mSuppressUndoCost = rng.Chance(10);
        Replace(22, kToolSlots, [](void *, void *) -> void { Log("tooltips gone"); });
        Replace(23, kToolSlots, [](void *, void *, uint32_t cursor) -> void { Log("mouse cursor %u", cursor); });
        Replace(24, kToolSlots, [](void *, void *, const char *name, const float *at) -> void {
            Log("effect %s at %s", name, Floats(at, 3).c_str());
        });
        Replace(53, kToolSlots, [](void *, void *, cTSUserToolUndoable *record) -> void {
            Log("pushes %s", Name(record).c_str());
            LogChildren(record);
            Saw("a record was pushed");
        });
        Replace(54, kToolSlots, [](void *, void *, uint32_t atCenter) -> void { Log("error tooltip %u", atCenter & 0xff); });
    }

    // As Init leaves it, for a kind.
    void InitAs(Kind kind)
    {
        gSite.productId = uint32_t(kind);
        Slot<bool>(4, static_cast<void *>(&gSite.variant));
    }
    // As the start of a drag leaves it: with a shape.
    void HoldShape()
    {
        gSite.shape.count.Add();
        const void *const shape = &gSite.shape;
        std::memcpy(static_cast<void *>(&Get()->mPreviewShape), &shape, sizeof(shape));
        gSite.parts = Mix({40}) % 2;
    }
    // Dragged out between two corners, as the slots leave it: a diagonal roof's have a diamond between them, but for some.
    void DrawArea(Rng &rng)
    {
        RoofTool &tool = *Get();
        int32_t width = 1 + int32_t(rng.Below(10)), depth = rng.Chance(40) ? width : 1 + int32_t(rng.Below(10));
        if (RoofTool::IsDiagonal(tool.mDrawnKind)) {
            if (rng.Chance(92) && (width + depth) % 2) ++width;
            if (rng.Chance(92) && width == depth) width += 2;
        } else if (rng.Chance(4)) {
            width = 0;
        } else if (rng.Chance(2)) {
            width = 50;
        }
        const int32_t x = int32_t(rng.Below(8)), y = int32_t(rng.Below(8));
        const int32_t level = rng.Chance(95) ? int32_t(rng.Below(4)) : -1;
        tool.mStart = {float(x), float(y), level};
        tool.mEnd = {float(x + width), float(y + depth), rng.Chance(95) ? level : level + 1};
        if (rng.Chance(50)) std::swap(tool.mStart.x, tool.mEnd.x);
        if (rng.Chance(50)) std::swap(tool.mStart.y, tool.mEnd.y);
        if (rng.Chance(3)) tool.mEnd = LayerVertex{};
        tool.mCorner = tool.mEnd;
    }
    // Ready for a member that works on a drag of the kind.
    void Prepare(Rng &rng, Kind kind)
    {
        InitAs(kind);
        RoofTool &tool = *Get();
        tool.mDrawnKind = tool.mNextKind = rng.Chance(30) ? RoofTool::DiagonalKindOf(kind) : kind;
        DrawArea(rng);
        HoldShape();
        tool.mIsDragging = rng.Chance(50);
        if (rng.Chance(5)) tool.mBuiltWalls = nullptr;
        if (rng.Chance(5)) tool.mRemovedWalls = nullptr;
        gLog.clear();
    }

    void LogState()
    {
        const RoofTool &tool = *Get();
        Log("tool: turned %d view %d cost %d roofs %s corner %s", tool.mWasTurned, tool.mPreviousView, tool.mCost,
            Name(tool.mRoofs).c_str(), Position(&tool.mCorner).c_str());
        Log("  records %s %s %s", Name(tool.mRoofRecord.Get()).c_str(), Name(tool.mRemovedWalls.Get()).c_str(),
            Name(tool.mBuiltWalls.Get()).c_str());
        Log("  kinds %d %d %d modes %u %u drag %s to %s", int(tool.mKind), int(tool.mDrawnKind), int(tool.mNextKind),
            uint32_t(tool.mMode), uint32_t(tool.mDragMode), Position(&tool.mStart).c_str(), Position(&tool.mEnd).c_str());
        Log("  direction %d turned at %d %d floor %s pitch %g dragging %d", tool.mDirection, tool.mTurnedAt[0],
            tool.mTurnedAt[1], tool.mFloorPattern.text ? tool.mFloorPattern.text : "null", tool.mPitch, tool.mIsDragging);
        Log("  preview %s %s %s", Name(tool.mPreviewRoot.Get()).c_str(), Name(tool.mPreviewNode.Get()).c_str(),
            Name(tool.mPreviewShape.Get()).c_str());
    }
};

inline Kind AnyKind(Rng &rng) { return Kind(rng.Below(0x21)); }
// Of those that are dragged out.
inline Kind AnyDraggedKind(Rng &rng)
{
    const uint32_t kind = rng.Below(0x1b);
    return Kind(kind < 6 ? kind : kind + 6);
}

} // namespace rooftoolfx
