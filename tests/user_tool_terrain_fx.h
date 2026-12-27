#pragma once
// The terrain for the tools that sculpt and paint it, and for their undo records, over the floors of
// tests/user_tool_floor_fx.h: heights and water that change when they are set, paint in up to three layers a vertex, the
// scene's side of the terrain, and a brush's mask.
//
// Getters answer from the state or from a hash of their arguments; only what changes something is logged. A test holds
// TerrainServices for its whole length and calls Reset at the start of each run.
#include "user_tool_floor_fx.h"
#include "user_tool_made_fx.h"

#include "ts/cTSSimulator.h"
#include "ts/cTSUserToolTerrainBrush.h"
#include "ts/cTSUserToolUndoableFloorElevation.h"
#include "ts/cTSUserToolUndoableTerrainPaint.h"
#include "ts/cTSUserToolUndoableTerrainSculpt.h"
#include "vtable_faces.h"
#include "world/WorldMessageData.h"

// The vtable pair of a face that VTFACES_TABLES names (tests/vtable_faces.h): most of these classes' constructors need the
// world, so no object is made for it.
#define TERRAINFX_PAIR(n, sym, rva) {#n, rva, []() -> const void * { return &VTF_##n; }},

namespace terrainfx {

using namespace floorfx;
using madefx::CompareSeeded;
using madefx::HasTable;

constexpr int kMaxVerticesPerTile = 4;
constexpr int kPaintSpan = kSpan * kMaxVerticesPerTile;
constexpr int kMaskSide = 16;

struct VertexLayers {
    int count;
    uint8_t layer[3], weight[3];
};

// A brush's mask.
struct Mask : Plain {
    uint32_t width, height;
    uint8_t pixels[kMaskSide * kMaskSide];
    bool locks;
    int locked;
};

struct Terrain {
    Plain scene;
    Mask mask;
    int32_t verticesPerTile;
    float water[kSpan][kSpan];
    VertexLayers paint[kPaintSpan][kPaintSpan];
    uint32_t floored; // bit (hash of the tile): it has a floor
    uint32_t sunk;    // bit (hash of the point): the terrain is under what a Sim walks on there
    uint32_t level;   // the same: as high
    uint32_t elevationReads;
};
inline Terrain gTerrain;
inline Terrain &G() { return gTerrain; }

inline bool InSpan(int32_t x, int32_t y) { return x >= 0 && x < kSpan && y >= 0 && y < kSpan; }
inline float &WaterAt(int32_t x, int32_t y)
{
    if (!InSpan(x, y)) Die("water", (std::to_string(x) + " " + std::to_string(y)).c_str());
    return gTerrain.water[x][y];
}
inline VertexLayers &PaintAt(int32_t x, int32_t y)
{
    if (x < 0 || x >= kPaintSpan || y < 0 || y >= kPaintSpan) {
        Die("paint", (std::to_string(x) + " " + std::to_string(y)).c_str());
    }
    return gTerrain.paint[x][y];
}

struct TerrainTables {
    Table database = FloorT().database, scene = FloorT().scene, simulator = T().simulator, messageServer = T().messageServer;
    Table terrain = FloorT().terrain, floorManager = FloorT().floorManager, sceneTerrain, mask;

    TerrainTables()
    {
        database
            .On(50, [](Plain *, void *, const Tile *tile, uint32_t quarters, uint32_t visible) -> uint32_t {
                if (uint8_t(quarters) != 0xf || !uint8_t(visible)) Die("floor", Words(&quarters, 2).c_str());
                return fuzz::DirtyBool(Bit(G().floored, TileHash(tile)));
            })
            .On(64, [](Plain *, void *, int32_t x, int32_t y) -> float {
                ++G().elevationReads;
                return InSpan(x, y) ? F().elevation[x][y][-kLowest] : float((x * 7 + y * 3) & 15) * 0.5f;
            })
            .On(85, [](Plain *, void *) -> int32_t { return W().maxX - F().minX + 1; })
            .On(86, [](Plain *, void *) -> int32_t { return W().maxY - F().minY + 1; });
        scene.On(39, [](Plain *, void *) -> void * { return &G().scene; });
        simulator.On(44, [](Plain *, void *, uint32_t kind, int32_t delta) -> void {
            Log("funds of kind %u change by %d", kind, delta);
            W().funds -= delta;
        });
        const auto logged = [](const char *how, cIGZMessage2Standard *message) {
            if (message->GetType() != 0x4ba817c2) {
                LogMessage(how, message);
                return;
            }
            const auto *const change = static_cast<nTSWorld::cTerrainRectElevationChange *>(message->GetIGZUnknown());
            Log("%s that the terrain changed at %s, table %d", how, Words(&change->mCorners, 4).c_str(),
                HasTable(change, 0, nTSWorld::cTerrainRectElevationChange::kOriginalVTable));
            message->AddRef();
            W().posted.push_back(message);
        };
        static const auto sLogged = logged;
        messageServer
            .On(3, [](Plain *, void *, cIGZMessage2Standard *message) -> bool { return sLogged("send", message), true; })
            .On(4, [](Plain *, void *, cIGZMessage2Standard *message, bool urgent) -> bool {
                return sLogged(urgent ? "post urgently" : "post", message), true;
            });

        Refs(sceneTerrain).On(13, [](Plain *, void *, const int32_t *tiles, const int32_t *vertices) -> void {
            Log("redraw tiles %d %d %d %d, vertices %d %d %d %d", tiles[0], tiles[1], tiles[2], tiles[3], vertices[0],
                vertices[1], vertices[2], vertices[3]);
        });
        Refs(floorManager).On(10, [](Plain *, void *, uint32_t show, uint32_t local, float scale) -> void {
            Log("grid %u %u %08x", show & 0xff, local & 0xff, Bits(scale));
        });

        Refs(terrain)
            .On(10, [](Plain *, void *, int32_t x, int32_t y, float height) -> void {
                Log("water at %d %d goes to %08x", x, y, Bits(height));
                WaterAt(x, y) = height;
            })
            .On(11, [](Plain *, void *, float x, float y) -> float {
                const WorldPoint at{x, y, 0};
                const auto ground = float(Stands::GroundHeightAt(&at));
                if (Bit(G().level, PointHash(&at.x))) return ground;
                return Bit(G().sunk, PointHash(&at.x)) ? ground - 0.25f : ground + 0.25f;
            })
            .On(12, [](Plain *, void *, int32_t x, int32_t y) -> float { return WaterAt(x, y); })
            .On(17, [](Plain *, void *, const nTSWorld::TerrainList<nTSWorld::TerrainPoint> &points, bool flatten,
                       nTSWorld::TerrainList<nTSWorld::TerrainHeightChange> &changes) -> void {
                Log("water settles round %zu points, %d", points.size(), flatten);
                for (const auto &point : points) {
                    Log("  %d %d", point.x, point.y);
                    for (int i = 0; i < 9; ++i) {
                        const int32_t x = point.x + i % 3 - 1, y = point.y + i / 3 - 1;
                        if (!InSpan(x, y) || !Bit(F().settles, uint32_t(x * 5 + y * 3))) continue;
                        const float before = WaterAt(x, y);
                        WaterAt(x, y) = before - 0.5f;
                        changes.push_back({x, y, before, before - 0.5f});
                    }
                }
            })
            .On(18, [](Plain *, void *, cIGZString *name) -> uint32_t {
                Log("layer of %s", name->ToChar());
                return fuzz::DirtyByte(uint8_t(name->ToChar()[0] % 5));
            })
            .On(22, [](Plain *, void *) -> int32_t { return G().verticesPerTile; })
            .On(23, [](Plain *, void *, uint32_t layer, int32_t x, int32_t y, uint32_t add, uint32_t reduceOthers) -> void {
                Log("paint %u at %d %d with %u, %u", layer & 0xff, x, y, add & 0xff, reduceOthers & 0xff);
                VertexLayers &at = PaintAt(x, y);
                int i = 0;
                while (i < at.count && at.layer[i] != uint8_t(layer)) ++i;
                if (i == 3) return;
                if (i == at.count) at.layer[at.count++] = uint8_t(layer), at.weight[i] = 0;
                at.weight[i] = uint8_t(at.weight[i] + uint8_t(add) / 2);
            })
            .On(24, [](Plain *, void *, uint32_t layer, int32_t x, int32_t y, uint32_t weight) -> void {
                Log("paint %u at %d %d is %u", layer & 0xff, x, y, weight & 0xff);
                VertexLayers &at = PaintAt(x, y);
                if (at.count == 3) Die("paint", "a fourth layer");
                at.layer[at.count] = uint8_t(layer), at.weight[at.count++] = uint8_t(weight);
            })
            .On(25, [](Plain *, void *, int32_t x, int32_t y, uint32_t amount) -> void {
                Log("less paint at %d %d by %u", x, y, amount & 0xff);
                for (uint8_t &weight : PaintAt(x, y).weight) weight = uint8_t(weight - (std::min)(weight, uint8_t(amount)));
            })
            .On(26, [](Plain *, void *, int32_t x, int32_t y) -> void {
                Log("no paint at %d %d", x, y);
                PaintAt(x, y).count = 0;
            })
            .On(30, [](Plain *, void *, uint32_t layer, int32_t x, int32_t y) -> uint32_t {
                const VertexLayers &at = PaintAt(x, y);
                for (int i = 0; i < at.count; ++i) {
                    if (at.layer[i] == uint8_t(layer)) return fuzz::DirtyByte(at.weight[i], layer);
                }
                return fuzz::DirtyByte(0);
            })
            .On(32, [](Plain *, void *, int32_t x, int32_t y, nTSWorld::TerrainList<uint8_t> &layers) -> void {
                const VertexLayers &at = PaintAt(x, y);
                layers.assign(at.layer, at.layer + at.count);
            })
            .On(38, [](Plain *, void *, int32_t x, int32_t y, float *outX, float *outY) -> void {
                *outX = float(x) / float(G().verticesPerTile);
                *outY = float(y) / float(G().verticesPerTile);
            });

        Refs(mask)
            .On(6, [](Mask *self, void *, uint32_t how) -> uint32_t {
                if (how != 0x8040) Die("mask lock", std::to_string(how).c_str());
                if (self->locks) ++self->locked;
                return fuzz::DirtyBool(self->locks);
            })
            .On(7, [](Mask *self, void *, uint32_t how) -> uint32_t {
                if (how != 0x8010) Die("mask unlock", std::to_string(how).c_str());
                --self->locked;
                return 1;
            })
            .On(9, [](Mask *self, void *) -> uint32_t { return self->width; })
            .On(10, [](Mask *self, void *) -> uint32_t { return self->height; })
            .On(34, [](Mask *self, void *) -> void * {
                if (self->locked != 1) Die("mask", "pixels unlocked");
                return self->pixels;
            });
    }
};

inline cIGZBuffer *AsBuffer(Mask &mask) { return reinterpret_cast<cIGZBuffer *>(&mask); }

inline void ResetMask(Rng &rng, Table &table)
{
    Mask &m = gTerrain.mask;
    Place(m, table, "mask");
    m.width = 1 + rng.Below(kMaskSide);
    m.height = rng.Chance(70) ? m.width : 1 + rng.Below(kMaskSide);
    m.locks = !rng.Chance(4);
    m.locked = 0;
    const bool full = rng.Chance(30);
    for (uint8_t &pixel : m.pixels) pixel = full ? 0xff : rng.Chance(25) ? 0 : uint8_t(rng.Next());
}

struct TerrainServices {
    FloorServices floors;
    Cell world{0x10cc298, &gWorld.worldDb}; // where rz/StaticGetters.h finds it

    void Reset(Rng &rng)
    {
        floors.Reset(rng);
        static TerrainTables tables;
        World &w = gWorld;
        w.worldDb.vt = tables.database.Slots();
        w.sceneSystem.vt = tables.scene.Slots();
        w.simulator.vt = tables.simulator.Slots();
        w.messageServer.vt = tables.messageServer.Slots();
        Place(F().terrain, tables.terrain, "terrain");
        Place(F().floorManager, tables.floorManager, "floormanager");
        Terrain &t = gTerrain;
        Place(t.scene, tables.sceneTerrain, "sceneterrain");
        ResetMask(rng, tables.mask);

        F().noTerrain = false;
        F().levelHeight = rng.Chance(50) ? 3.0f : 0.1875f;
        // Most corners may be moved.
        F().corners |= rng.Next() | (rng.Next() << 12);
        t.verticesPerTile = 1 << rng.Below(3);
        t.elevationReads = 0;
        for (auto &column : t.water) {
            for (float &height : column) height = rng.Quarter(-8, 32);
        }
        for (auto &column : t.paint) {
            for (VertexLayers &at : column) {
                at.count = int(rng.Below(4));
                const uint8_t first = uint8_t(rng.Below(5));
                for (int i = 0; i < 3; ++i) {
                    at.layer[i] = uint8_t((first + i) % 5);
                    at.weight[i] = rng.Chance(40) ? 0 : uint8_t(rng.Next());
                }
                // An unused layer ends the list.
                if (at.count && rng.Chance(15)) at.layer[rng.Below(uint32_t(at.count))] = 0xff;
            }
        }
        const auto mask = [&rng] { return rng.Next() ^ (rng.Next() << 12); };
        t.floored = mask() & mask() & mask();
        t.sunk = mask() | mask() | mask();
        t.level = mask() & mask();
        if (rng.Chance(40)) w.funds = int32_t(rng.Below(60));
    }
};

// What the calls left in the world.
inline uint32_t Hash(const void *at, size_t bytes)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < bytes; ++i) hash = (hash ^ static_cast<const uint8_t *>(at)[i]) * 16777619u;
    return hash;
}
inline void LogTerrain()
{
    uint32_t paint = 0;
    for (const auto &column : gTerrain.paint) {
        for (const VertexLayers &at : column) {
            for (int i = 0; i < at.count; ++i) paint = paint * 31 + at.layer[i] * 257u + at.weight[i];
            paint = paint * 31 + uint32_t(at.count);
        }
    }
    Log("heights %08x water %08x paint %08x funds %d, %u elevations read", Hash(F().elevation, sizeof(F().elevation)),
        Hash(gTerrain.water, sizeof(gTerrain.water)), paint, W().funds, gTerrain.elevationReads);
}

inline void LogChanges(const char *what, const cTSUserToolUndoableFloorElevation::Changes &changes)
{
    for (const auto &[key, change] : changes) {
        Log("%s %d %d %d (%d %d %d) from %08x to %08x", what, key.x, key.y, key.level, change.mCorner.x, change.mCorner.y,
            change.mCorner.level, Bits(change.mBefore), Bits(change.mAfter));
    }
}
inline void LogRecordBase(const cTSUserToolUndoable *record)
{
    Log("base %u %d %u %s %d %08x %u %u", record->mRefCount, record->mListenForMessages, record->mState,
        Name(record->mWorldDB).c_str(), record->mFlag, Bits(record->mValueToFloor), record->mActionType, record->mSubType);
}
inline void LogElevation(const cTSUserToolUndoableFloorElevation *record)
{
    LogRecordBase(record);
    LogChanges("floor", record->mElevations);
    LogChanges("water", record->mWaterHeights);
    Log("ground changed %d", record->mGroundChanged);
}
inline void LogSculpt(cTSUserToolUndoableTerrainSculpt *record)
{
    LogElevation(record);
    for (const auto &[key, vertex] : record->mVertices) {
        Log("vertex %#x: %d %d height %08x %08x water %08x %08x flags %u", key, vertex.mX, vertex.mY,
            Bits(vertex.mHeightBefore), Bits(vertex.mHeightAfter), Bits(vertex.mWaterBefore), Bits(vertex.mWaterAfter),
            vertex.mFlags);
    }
    for (const nTSWorld::TerrainPoint &point : record->mMoved) Log("moved %d %d", point.x, point.y);
    Log("world %s terrain %s scene %s floors %s simulator %s", Name(record->mWorld.Get()).c_str(),
        Name(record->mTerrain.Get()).c_str(), Name(record->mSceneTerrain.Get()).c_str(),
        Name(record->mFloorManager.Get()).c_str(), Name(record->mSimulator.Get()).c_str());
    Log("corners %s cost %08x a unit, %08x moved, %d", Words(&record->mInnerCorners, 4).c_str(), Bits(record->mCostPerUnit),
        Bits(record->mHeightMoved), record->mCost);
}
inline void LogVertexPaint(const char *what, uint32_t key, const cTSUserToolUndoableTerrainPaint::VertexPaint &paint)
{
    Log("%s %#x: %d layers", what, key, paint.mCount);
    for (int32_t i = 0; i < paint.mCount; ++i) Log("  %u: %u", paint.mLayers[i].mLayer, paint.mLayers[i].mWeight);
}
inline void LogPaint(cTSUserToolUndoableTerrainPaint *record)
{
    LogRecordBase(record);
    for (const auto &[key, paint] : record->mVertices) LogVertexPaint("vertex", key, paint);
    Log("terrain %s scene %s simulator %s", Name(record->mTerrain.Get()).c_str(), Name(record->mSceneTerrain.Get()).c_str(),
        Name(record->mSimulator.Get()).c_str());
    Log("tiles %s, %u vertices each, cost %08x, %08x painted, %d", Words(&record->mTiles, 4).c_str(),
        record->mVerticesPerTile, Bits(record->mCostPerVertex), Bits(record->mPainted), record->mCost);
}

// One of ours or the original's at the RVA, called on an object of the side's own.
template <class Ours, class Self, class... A>
decltype(auto) CallSide(difftest::Context &ctx, uint32_t rva, Ours ours, Self *self, A... args)
{
    if (gSide) return std::invoke(ours, self, args...);
    return Original(ctx, rva, ours)(self, args...);
}

} // namespace terrainfx
