#pragma once
// The summaries of a loaded world and of the scene built from it, shared by standalone/lot_geometry.cpp (its printed
// lines) and the tests that run the original beside ours (tests/lot_geometry_acceptance.cpp: the world and the floors;
// tests/lot_geometry_managers_acceptance.cpp: the world and every surface), so the lines compare directly.
//
// The world: through the cIWorldDB face, per level (eight at most) and tile (256 a side at most): each quadrant's floor
// pattern names of both layers (FNV-1a of the text), rotations and floor test; then the tile's visibility, elevation,
// byte tile, deck foundation, awning and object count. Every word goes to `mix` in that order; the summary carries the
// walked size, the level count, the floored quadrants and an FNV-1a hash of the words.
#include "sg/TerrainMeshParts.h" // terrainmesh::HeldRange
#include "sg/cBaseGeometryNode.h"
#include "sg/cCurvedPoolGeometryNode.h"
#include "sg/cFenceGeometryNode.h"
#include "sg/cFloorGeometryNode.h"
#include "sg/cGeometryDataContainerClass.h"
#include "sg/cMergedGeometryNode.h"
#include "sg/cPoolGeometryNode.h"
#include "sg/cRoofManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cTSSGSystem.h"
#include "sg/cTerrain.h"
#include "sg/cTerrainGeometryNode.h"
#include "sg/cWallGeometryNode.h"
#include "world/cWorldDB.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <set>
#include <vector>

namespace lotgeom {

// A pattern name by its text (FNV-1a), null as 0.
inline uint32_t NameWord(const char *name)
{
    if (!name) return 0;
    uint32_t hash = 2166136261u;
    for (const char *c = name; *c; ++c) hash = (hash ^ uint8_t(*c)) * 16777619u;
    return hash | 1;
}

inline uint32_t FloatBits(float f)
{
    uint32_t b;
    std::memcpy(&b, &f, 4);
    return b;
}

struct WorldSummary {
    uint32_t width = 0, height = 0, levels = 0, floors = 0, hash = 2166136261u;
    bool operator==(const WorldSummary &) const = default;
};

template <typename Mix> WorldSummary WalkWorld(nTSWorld::cIWorldDB *world, Mix &&mix)
{
    using nTSWorld::WorldTile;
    WorldSummary s;
    auto word = [&](uint32_t w) {
        mix(w);
        s.hash = (s.hash ^ w) * 16777619u;
    };
    const int32_t minX = world->GetMinX(), minY = world->GetMinY();
    const int32_t minLevel = world->GetMinLevel(), maxLevel = world->GetMaxLevel();
    const int32_t width = (std::min)(world->GetWidth(), 256), height = (std::min)(world->GetHeight(), 256);
    for (int32_t level = minLevel; level < maxLevel && level < minLevel + 8; ++level)
        for (int32_t x = minX; x < minX + width; ++x)
            for (int32_t y = minY; y < minY + height; ++y) {
                for (int8_t q = 0; q < 4; ++q) {
                    const WorldTile tile{x, y, level, int8_t(1 << q), {}};
                    word(NameWord(world->GetFloorPatternName(&tile).text));
                    word(NameWord(world->GetFloorPatternNameB(&tile).text));
                    word(world->GetFloorRotation(&tile));
                    word(world->GetFloorRotationB(&tile));
                    const bool has = world->HasFloor(&tile, int8_t(1 << q), false);
                    s.floors += has;
                    word(has);
                }
                const WorldTile tile{x, y, level, 0xf, {}};
                uint8_t visible = 0x5e;
                word(world->GetFloorVisibility(&tile, &visible));
                word(visible);
                word(FloatBits(world->GetElevation(&tile)));
                word(world->GetByteTile(&tile));
                word(world->GetDeckFoundation(&tile));
                word(world->GetAwning(&tile));
                word(uint32_t(world->CountObjects(&tile)));
            }
    s.width = uint32_t(width);
    s.height = uint32_t(height);
    s.levels = uint32_t(maxLevel - minLevel);
    return s;
}

// Triangles: how many, and a sum of each one's hash (its three corners' position, normal and first texture
// coordinates, by their bits), so the order of the subsets and how the triangles are shared among them do not matter.
struct TriangleSummary {
    uint32_t triangles = 0, hash = 0;
};
class TriangleHash {
public:
    void Corner(const float *position, const float *normal, const float *uv)
    {
        for (int i = 0; i < 3; ++i) Mix(position[i]);
        for (int i = 0; normal && i < 3; ++i) Mix(normal[i]);
        for (int i = 0; uv && i < 2; ++i) Mix(uv[i]);
    }
    void AddTo(TriangleSummary &summary) const
    {
        ++summary.triangles;
        summary.hash += hash_;
    }

private:
    void Mix(float f) { hash_ = (hash_ ^ FloatBits(f)) * 16777619u; }
    uint32_t hash_ = 2166136261u;
};

// ---- the floors ----
// The floor triangles drawn. The light map's coordinates are left out: they are the light map manager's answer, not the
// lot's. Ceilings are left out too: the floor manager shows them only with the includeCeilings setting on, which
// lot_geometry leaves unset.
using FloorSummary = TriangleSummary;

// A material with nothing to draw, which the game's floors put where the lot has no floor.
inline constexpr const char *kEmptyFloorMaterial = "tileshaderempty";

inline void AddFloor(const nTSSG::cFloorGeometryNode &node, FloorSummary &summary)
{
    if (node.mRaised) return; // a ceiling
    for (const auto &[name, subset] : node.mSubsetMap) {
        if (std::strstr(name.c_str(), kEmptyFloorMaterial)) continue;
        for (const auto &[triangle, first] : subset.mFirstVertex) {
            TriangleHash hash;
            for (uint32_t corner = 0; corner < 3; ++corner) {
                const nTSSG::FloorVertex &v = subset.mVertices[first + corner];
                hash.Corner(v.pos, v.normal, v.uv0);
            }
            hash.AddTo(summary);
        }
    }
}

// ---- the other surfaces ----
// Each reads the node's own lists, which its device buffers are filled from.

inline void AddTerrain(const nTSSG::cTerrainGeometryNode &node, TriangleSummary &summary)
{
    const nTSSG::cTerrainGeometryData &data = *node.mData;
    for (const nTSSG::cTerrainGeometryData::cSubset *subset : data.mSubsets[node.mKind])
        for (size_t i = 0; i + 3 <= subset->mIndices.size(); i += 3) {
            TriangleHash hash;
            for (size_t corner = 0; corner < 3; ++corner) {
                const uint32_t vertex = subset->mVertices[subset->mIndices[i + corner]];
                hash.Corner(&data.mPositions[vertex].x, &data.mNormals[vertex].x, &data.mTexCoords[vertex].x);
            }
            hash.AddTo(summary);
        }
}

// The wall covering's coordinates (uv0) count; the light map's and the third set do not.
inline void AddWalls(const nTSSG::cWallGeometryNode &node, TriangleSummary &summary)
{
    const auto addPieces = [&summary](const auto &batch) {
        for (const auto &[place, piece] : batch.mPieces)
            for (size_t i = 0; i + 3 <= piece.mPtr->mIndices.size(); i += 3) {
                TriangleHash hash;
                for (size_t corner = 0; corner < 3; ++corner) {
                    const nTSSG::WallVertex &v = piece.mPtr->mVertices[piece.mPtr->mIndices[i + corner]];
                    hash.Corner(v.pos, v.normal, v.uv0);
                }
                hash.AddTo(summary);
            }
    };
    for (const auto &[name, batch] : node.mSides) addPieces(batch);
    for (const auto &[name, batch] : node.mTops) addPieces(batch);
    addPieces(node.mVertexBatch);
}

// One model's triangles as the lot's geometry keeps them; a stream the model has not is left out of the hash.
inline void AddModel(const nTSSG::LotGeometryVectors &vertices, const std::vector<uint16_t> &indices,
                     TriangleSummary &summary)
{
    for (size_t i = 0; i + 3 <= indices.size(); i += 3) {
        TriangleHash hash;
        for (size_t corner = 0; corner < 3; ++corner) {
            const uint16_t v = indices[i + corner];
            const auto stream = [v](const auto &values) {
                return v < values.size() ? reinterpret_cast<const float *>(&values[v]) : nullptr;
            };
            if (const float *position = stream(vertices.mPositions))
                hash.Corner(position, stream(vertices.mNormals), stream(vertices.mTexCoords[0]));
        }
        hash.AddTo(summary);
    }
}

inline void AddFences(const nTSSG::cFenceGeometryNode &node, TriangleSummary &summary)
{
    const auto addGroups = [&summary](const auto &groups) {
        for (const auto &[name, group] : groups)
            for (const auto &[place, piece] : group.mPieces)
                if (!piece.mPtr->mHidden) AddModel(piece.mPtr->mBuffers, piece.mPtr->mIndices, summary);
    };
    addGroups(node.mSegmentGroups);
    addGroups(node.mPostGroups);
}

// A roof's geometry: a container of linked streams and triangle groups.
inline void AddContainer(nGZSceneGraph::cIGeometryNode &node, TriangleSummary &summary)
{
    static constexpr float kIdentity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    nGZSceneGraph::cIGeometryDataContainer *container = nullptr;
    if (!node.GetContainer(&container)) return;
    std::vector<nTSSG::LotGeometryVectors> streams;
    nTSSG::FillLotGeometryBuffers(container, kIdentity, &streams);
    for (uint32_t i = 0; i < container->CountGroups(); ++i) {
        nGZSceneGraph::cGeometryGroupInfo info;
        container->GetGroupInfo(&info, i);
        std::vector<uint16_t> indices;
        nTSSG::terrainmesh::HeldRange<uint16_t> range;
        container->GetGroupVertexIndices(&range.r, i);
        nTSSG::AppendIndexRange(&range.r, &indices);
        if (info.mLinkIndex < streams.size()) AddModel(streams[info.mLinkIndex], indices, summary);
    }
    container->Release();
}

// Several models drawn as one (the glass of the roofs).
inline void AddMerged(const nTSSG::cMergedGeometryNode &node, TriangleSummary &summary)
{
    for (const auto &[name, group] : node.mGroups)
        for (const auto &[source, piece] : group.mSources) AddModel(piece.mPtr->mBuffers, piece.mPtr->mIndices, summary);
}

// A straight pool's water surface: once built, the node keeps only that part (the ripples redraw it), so the pool's
// walls and bottom are in the draw elements alone.
inline void AddPool(const nTSSG::cPoolGeometryNode &node, TriangleSummary &summary)
{
    for (const auto &part : node.mParts) AddModel(part.mPtr->mBuffers, part.mPtr->mIndices, summary);
}

// The curved pool corners: each one's wall, top and mask.
inline void AddCurvedPool(const nTSSG::cCurvedPoolGeometryNode &node, TriangleSummary &summary)
{
    for (const auto &[name, part] : node.mParts) AddModel(part.mBuffers, part.mIndices, summary);
}

// ---- the scene ----

enum Surface { kTerrain, kFloors, kWalls, kFences, kRoofs, kRoofGlass, kPools, kCurvedPools, kOther, kSurfaces };
inline constexpr const char *kSurfaceNames[kSurfaces] = {"terrain",    "floors", "walls",        "fences", "roofs",
                                                         "roof glass", "pools",  "curved pools", "other"};

// One kind's geometry nodes: what they hand the renderer (the draw elements: how many, their vertices and triangles, and
// a sum of each one's hash of name, counts and box; the box around the nodes' boxes) and the triangles they were
// filled from. The two counts of triangles differ where a kind draws more than its summary takes (the floors' empty
// material and ceilings). The kind "other" has no triangles of its own here, only elements.
struct SurfaceSummary {
    uint32_t nodes = 0, subsets = 0, vertices = 0, drawn = 0, drawHash = 0;
    TriangleSummary mesh;
    float low[3] = {}, high[3] = {};

    void AddElements(nGZSceneGraph::cGeometryNode &node)
    {
        ++nodes;
        for (uint32_t i = 0; i < node.mElements.size(); ++i) {
            const nGZSceneGraph::cGeometryNodeElement &element = node.mElements[i];
            ++subsets;
            vertices += element.mVertexCount;
            drawn += element.mPrimitiveCount;
            uint32_t hash = NameWord(static_cast<nGZSceneGraph::cIGeometryNode &>(node).GetElementName(i));
            const auto mix = [&hash](uint32_t w) { hash = (hash ^ w) * 16777619u; };
            mix(element.mVertexCount);
            mix(element.mPrimitiveCount);
            for (const float f : {element.mBox.min.x, element.mBox.min.y, element.mBox.min.z, element.mBox.max.x,
                                  element.mBox.max.y, element.mBox.max.z})
                mix(FloatBits(f));
            drawHash += hash;
        }
        const auto box = node.RenderBounds<nGZCompGeom::BoundBox>();
        if (!(box.min.x <= box.max.x)) return; // empty
        const float from[3] = {box.min.x, box.min.y, box.min.z}, to[3] = {box.max.x, box.max.y, box.max.z};
        for (int i = 0; i < 3; ++i) {
            low[i] = bounded_ ? (std::min)(low[i], from[i]) : from[i];
            high[i] = bounded_ ? (std::max)(high[i], to[i]) : to[i];
        }
        bounded_ = true;
    }
    bool operator==(const SurfaceSummary &o) const
    {
        return nodes == o.nodes && subsets == o.subsets && vertices == o.vertices && drawn == o.drawn &&
               drawHash == o.drawHash && mesh.triangles == o.mesh.triangles && mesh.hash == o.mesh.hash &&
               std::memcmp(low, o.low, sizeof low) == 0 && std::memcmp(high, o.high, sizeof high) == 0;
    }

private:
    bool bounded_ = false;
};

struct SceneSummary {
    uint32_t nodes = 0, depth = 0, shapes = 0, geometry = 0;
    uint32_t placement = 0; // a sum of each node's hash: depth, place in the world and, with a bound of its own, its box
    SurfaceSummary surfaces[kSurfaces];
};

// The scene in tree order (first child, then the siblings): every node, the depth reached, the shapes its shape nodes
// hold, and the geometry nodes those shapes draw, each once and by the kind of surface it is. A node the game's managers
// made is told by its interface; the terrain's two by the terrain, which keeps them; the roofs' (but for their glass) by
// the roof manager's level nodes they hang under. The lot's water (the terrain's third layer), floor edges, rugs, awnings
// and the rest are "other".
class SceneWalk {
public:
    SceneWalk(nTSSG::cTSSGSystem &system, nTSWorld::cIWorldDB &world)
        : terrain_(*static_cast<nTSSG::cTerrain *>(static_cast<nTSSG::cITerrain *>(system.GetTerrain())))
    {
        auto *const roofs = static_cast<nTSSG::cIRoofManager *>(system.GetRoofManager());
        for (int32_t level = world.GetMinLevel(); level < world.GetMaxLevel(); ++level)
            roofLevels_.insert(static_cast<nGZSceneGraph::cICompositionTreeNode *>(roofs->GetLevelNode(level)));
    }
    SceneSummary Summarise(nGZSceneGraph::cICompositionTreeNode *scene)
    {
        Walk(scene, 0, false);
        summary_.geometry = uint32_t(seen_.size());
        return summary_;
    }

private:
    void Walk(nGZSceneGraph::cICompositionTreeNode *node, uint32_t depth, bool underRoof)
    {
        for (; node; node = node->GetNextSibling()) {
            ++summary_.nodes;
            summary_.depth = (std::max)(summary_.depth, depth);
            summary_.placement += PlacementHash(*node, depth);
            const bool roof = underRoof || roofLevels_.count(node) != 0;
            nGZSceneGraph::cIShapeRefNode *holder = nullptr;
            if (node->QueryInterface(nGZSceneGraph::cIShapeRefNode::kIid, reinterpret_cast<void **>(&holder)) && holder) {
                const nGZSceneGraph::cShapeRange shapes = holder->GetShapes();
                for (nGZSceneGraph::cIShape **shape = shapes.mFirst; shape != shapes.mEnd; ++shape) {
                    ++summary_.shapes;
                    if (cIGZUnknown *const part = (*shape)->FirstPartObject()) AddPart(*part, roof);
                }
                holder->Release();
            }
            Walk(node->GetFirstChild(), depth + 1, roof);
        }
    }
    // The box of a node given its bound (the fences' segments, which draw nothing themselves) carries the fence model's
    // extent and the node's shear; the place has neither.
    static uint32_t PlacementHash(nGZSceneGraph::cICompositionTreeNode &node, uint32_t depth)
    {
        uint32_t hash = 2166136261u;
        const auto mix = [&hash](uint32_t w) { hash = (hash ^ w) * 16777619u; };
        mix(depth);
        const nGZSceneGraph::cRigidTransform place = node.GetWorldTransform();
        for (const float f : place.mValues) mix(FloatBits(f));
        nGZSceneGraph::cIExplicitBoundNode *bounded = nullptr;
        if (node.QueryInterface(nGZSceneGraph::cIExplicitBoundNode::kIid, reinterpret_cast<void **>(&bounded)) && bounded) {
            const auto box = bounded->GetBoundBox();
            uint32_t words[sizeof box / sizeof(uint32_t)];
            std::memcpy(words, &box, sizeof box);
            for (const uint32_t w : words) mix(w);
            bounded->Release();
        }
        return hash;
    }
    void AddPart(cIGZUnknown &part, bool roof)
    {
        nGZSceneGraph::cIGeometryNode *geometry = nullptr;
        if (!part.QueryInterface(nGZSceneGraph::cIGeometryNode::kIid, reinterpret_cast<void **>(&geometry))) return;
        if (seen_.insert(geometry).second) AddGeometry(*geometry, roof);
        geometry->Release();
    }
    void AddGeometry(nGZSceneGraph::cIGeometryNode &geometry, bool roof)
    {
        Surface kind = roof ? kRoofs : kOther;
        TriangleSummary mesh;
        if (Is<nTSSG::cIFloorGeometryNode>(geometry)) {
            kind = kFloors;
            AddFloor(static_cast<nTSSG::cFloorGeometryNode &>(geometry), mesh);
        } else if (Is<nTSSG::cIWallGeometryNode>(geometry)) {
            kind = kWalls;
            AddWalls(static_cast<nTSSG::cWallGeometryNode &>(geometry), mesh);
        } else if (Is<nTSSG::cIFenceGeometryNode>(geometry)) {
            kind = kFences;
            AddFences(static_cast<nTSSG::cFenceGeometryNode &>(geometry), mesh);
        } else if (&geometry == terrain_.mLayerNodes[nTSSG::cTerrain::kBaseLayer].Get() ||
                   &geometry == terrain_.mLayerNodes[nTSSG::cTerrain::kPaintLayer].Get()) {
            kind = kTerrain;
            AddTerrain(static_cast<nTSSG::cTerrainGeometryNode &>(geometry), mesh);
        } else if (Is<nTSSG::cIMergedGeometryNode>(geometry)) {
            kind = kRoofGlass;
            AddMerged(static_cast<nTSSG::cMergedGeometryNode &>(geometry), mesh);
        } else if (Is<nTSSG::cIPoolGeometryNode>(geometry)) {
            kind = kPools;
            AddPool(static_cast<nTSSG::cPoolGeometryNode &>(geometry), mesh);
        } else if (Is<nTSSG::cICurvedPoolGeometryNode>(geometry)) {
            kind = kCurvedPools;
            AddCurvedPool(static_cast<nTSSG::cCurvedPoolGeometryNode &>(static_cast<nGZSceneGraph::cGeometryNode &>(geometry)), mesh);
        } else if (roof) {
            AddContainer(geometry, mesh);
        }
        SurfaceSummary &surface = summary_.surfaces[kind];
        surface.AddElements(static_cast<nGZSceneGraph::cGeometryNode &>(geometry));
        surface.mesh.triangles += mesh.triangles;
        surface.mesh.hash += mesh.hash;
    }
    template <class Interface> static bool Is(cIGZUnknown &object)
    {
        Interface *face = nullptr;
        if (!object.QueryInterface(Interface::kIid, reinterpret_cast<void **>(&face)) || !face) return false;
        face->Release();
        return true;
    }

    nTSSG::cTerrain &terrain_;
    std::set<nGZSceneGraph::cICompositionTreeNode *> roofLevels_;
    std::set<nGZSceneGraph::cIGeometryNode *> seen_;
    SceneSummary summary_;
};

inline void PrintScene(const char *indent, const SceneSummary &scene)
{
    std::printf("%slot geometry scene: nodes %u depth %u shapes %u geometry nodes %u placement %08x\n", indent, scene.nodes,
                scene.depth, scene.shapes, scene.geometry, scene.placement);
    for (int i = 0; i < kSurfaces; ++i) {
        const SurfaceSummary &s = scene.surfaces[i];
        std::printf("%slot geometry %s: nodes %u subsets %u vertices %u drawn %u hash %08x", indent, kSurfaceNames[i],
                    s.nodes, s.subsets, s.vertices, s.drawn, s.drawHash);
        if (i != kOther) std::printf("; triangles %u hash %08x", s.mesh.triangles, s.mesh.hash);
        std::printf("; box %g %g %g to %g %g %g\n", s.low[0], s.low[1], s.low[2], s.high[0], s.high[1], s.high[2]);
    }
}

} // namespace lotgeom
