#pragma once
// nTSWorld::cWallGraph: the walls of one partition of the lot as a planar graph. Every
// wall is a cWallSection (a quad-edge record of four cWallEdges): edges 0 and 2 run between the wall's two end vertices,
// edges 1 and 3 between the two faces (rooms) it separates. The vertices are kept sorted by position; the faces are
// vertices too (their ids are room ids, face 0 the outside), and when a room manager is attached a new wall that closes
// a ring splits a face in two and a removed one merges two. A grid of wall bits (c3DArray<WallTile>: quadrant bits 1, 2,
// 4, 8 of each tile, as the quarter tiles a wall runs along) answers the box and light-ray queries. Framework class
// 0x0a284d0b, interface id 0x2a284d16; the serializable at +4 writes and reads the graph (version 3).
//
//   +0x00 the cIWallGraph vtable (0xe047e8, 25 slots), +0x04 the cIGZSerializable vtable (0xe04850), +0x08 the count
//   +0x0c the room manager, counted (null: no faces split or merged)
//   +0x10 the vertices (sorted: level, x, y), +0x1c the sections, +0x28 the faces (by id)
//   +0x34 / +0x38 the next vertex and section ids
//   +0x3c the name (a cRZString, 0x20 bytes: its count is the word at +0x58)
//   +0x5c the wall-bit grid, counted; +0x60 / +0x64 / +0x68 its origin (level, x, y)
//
// Standalone shape (docs/standalone-shape.md): the factory 0x806a30 and the partition manager's builder (0x815e50)
// construct through 0x805650; the vtables are referenced only by the constructor and the destructor. Both are hooked, so
// every graph carries our vtables and its slots and helpers are in effect through callers. AddRef (0x145260) and the
// one-word getters of slots 9, 11, 15-18 (0x808d30, 0x808190, 0x5773e0, 0x806c60, 0x807330, 0x806c50) are bodies folded
// across unrelated classes: ours only in our vtable.
#include "gz/cIGZSerializable.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/GameAllocator.h"
#include "rz/cRZString.h"
#include "world/c3DArray.h"
#include "world/cRoomManager.h"
#include "world/cVertexLayer.h"
#include "world/cWallSection.h"
#include "world/cWallVertex.h"
#include "world/WorldStructureQueries.h"

#include <cstddef>
#include <cstdint>
#include <set>
#include <vector>

namespace nTSWorld {

using worldstructure::WallSegment;

// The order of VisibleWalls' output: the lighting manager's segment order (nTSSG::cLightingManager::SegmentLess).
struct WallSegmentLess {
    bool operator()(const WallSegment &a, const WallSegment &b) const;
};
// One of VisibleWalls' lights: a point in world units (all three floats; z the height the ray falls from).
struct LightPoint {
    float x, y, z;
};
// The order of the caller's light set (ours lexicographic). It is unobservable: VisibleWalls (0x808f30) only marks
// the tiles each light's ray crosses and writes the walls into a sorted set.
struct LightPointLess {
    bool operator()(const LightPoint &a, const LightPoint &b) const
    {
        if (a.x != b.x) return a.x < b.x;
        if (a.y != b.y) return a.y < b.y;
        return a.z < b.z;
    }
};
// The lights (only iterated) and its output, the caller's containers.
using LightSet = std::set<LightPoint, LightPointLess>;
using WallSegmentSet = std::set<WallSegment, WallSegmentLess, GZServiceAllocator<WallSegment>>;

// nTSWorld::cIWallGraph (interface id 0x2a284d16; names ours). Positions are {x, y, level} (LayerVertex layout: the
// level an int). ShiftLevels, VisibleWalls, Write and Read use the wall-bit grid unchecked, as the original does: Init
// comes first (the game's lot load does both). The tile bits of AddWall and RemoveWall and WallInRect check it.
class cIWallGraph : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x2a284d16;

    // 3 (0x806ad0): every wall, vertex and face dropped, the grid released; face 0 and the default name again.
    virtual void Reset() = 0;
    // 4 (0x807610): the room manager to keep faces with, and the name from its partition kind.
    virtual void SetRoomManager(cIRoomManager *manager) = 0;
    // 5 (0x8074d0): a new wall-bit grid over the box (x0, y0, level0)..(x1, y1, level1), every bit clear.
    virtual void Init(int32_t x0, int32_t y0, int32_t level0, int32_t x1, int32_t y1, int32_t level1) = 0;
    // 6 (0x805f20): the grid's levels moved as c3DArray::ShiftLevels (the origin level follows at the bottom).
    virtual void ShiftLevels(int32_t delta, bool top) = 0;
    // 7 (0x8066a0): a wall from segment[0..2] to segment[3..5]: its end vertices found or added, the section linked
    // round them (splitting the face it closes), its tile bit set.
    virtual void AddWall(const float *segment) = 0;
    // 8 (0x806b50): the wall between the segment's ends, if there is one, unlinked (merging the faces it separated),
    // its tile bit toggled, and deleted; vertices left without walls go too.
    virtual void RemoveWall(const float *segment) = 0;
    virtual cIWallVertex *VertexAt(uint32_t index) = 0;       // 9 (folded 0x808d30): unchecked
    virtual cIWallVertex *FindVertex(const float *pos) = 0;   // 10 (0x808bf0): within 32 ulps, else null
    virtual cIWallSection *SectionAt(uint32_t index) = 0;     // 11 (folded 0x808190): unchecked
    virtual cIWallSection *FindWall(const float *segment) = 0; // 12 (0x808130): the wall from segment's first end to its second
    // 13 (0x8063d0): every wall's two faces against the room manager's rooms on its sides; with `fix` the faces are
    // corrected and the answer false when any was wrong, else false at the first wrong one. True without a manager.
    virtual bool CheckRooms(bool fix) = 0;
    virtual void ClearFlags() = 0;                             // 14 (0x8065a0): edges 0 and 2 of every wall
    virtual uint32_t SectionCount() = 0;                       // 15 (folded 0x5773e0)
    virtual uint32_t VertexCount() = 0;                        // 16 (folded 0x806c60)
    virtual cIWallVertex *FaceAt(uint32_t index) = 0;          // 17 (folded 0x807330): unchecked
    virtual uint32_t FaceCount() = 0;                          // 18 (folded 0x806c50)
    // 19 (0x806c00): some wall on a's level crosses the segment a..b (outputs as SectionCrossesSegment).
    virtual bool AnyWallCrosses(const float *a, const float *b, float *outSegment, float *outHit, float *outNormal) = 0;
    // 20 (0x8059a0): a wall bit of the rectangle rect {x0, y0, x1, y1} (shrunk by 0.001 and clamped to the grid) on
    // `level`; outSegment the first such quarter's segment.
    virtual bool WallInRect(const float *rect, int32_t level, float *outSegment) = 0;
    // 21 (0x809e60): some wall on point's level passes within `radius` of it (outputs as SegmentHitsSection).
    virtual bool AnyWallNear(const float *point, float radius, float *outSegment, float *outHit, float *outNormal) = 0;
    // 22 (0x808f30): the walls the rays from each light towards `target` (at most 3 levels' fall) pass, on `level`,
    // added to `out`; true when any was found.
    virtual bool VisibleWalls(const LightSet *lights, const float *target, int32_t level, WallSegmentSet *out) = 0;
    // 23 (0x806780): walks every wall, vertex and face ring; the answers are not kept.
    virtual void Validate() = 0;
    virtual ~cIWallGraph() = default; // 24 (deleting destructor 0x805980)
};

class cWallGraph : public cIWallGraph, public cIGZSerializable {
public:
    static constexpr size_t kSize = 0x6c;
    static constexpr uint32_t kClassId = 0x0a284d0b;
    static constexpr uint32_t kSerializableIid = 0xe4fda3d4;
    static constexpr uint32_t kVersion = 3;

    cWallGraph();                     // 0x805650
    ~cWallGraph() noexcept override;  // 0x805750 (deleting 0x805980)
    cWallGraph(const cWallGraph &) = delete;
    cWallGraph &operator=(const cWallGraph &) = delete;

    // 0x806a30 (__cdecl): the factory: a new graph, uncounted.
    static cWallGraph *__cdecl Create();

    // ---- cIGZUnknown ----
    bool QueryInterface(uint32_t iid, void **out) override; // 0x806c70
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override; // 0x807240

    // ---- cIWallGraph ----
    void Reset() override;
    void SetRoomManager(cIRoomManager *manager) override;
    void Init(int32_t x0, int32_t y0, int32_t level0, int32_t x1, int32_t y1, int32_t level1) override;
    void ShiftLevels(int32_t delta, bool top) override;
    void AddWall(const float *segment) override;
    void RemoveWall(const float *segment) override;
    cIWallVertex *VertexAt(uint32_t index) override { return mVertices[index]; }
    cIWallVertex *FindVertex(const float *pos) override;
    cIWallVertex *FindVertex(const LayerVertex &pos);
    cIWallSection *SectionAt(uint32_t index) override { return mSections[index]; }
    cIWallSection *FindWall(const float *segment) override;
    bool CheckRooms(bool fix) override;
    void ClearFlags() override;
    uint32_t SectionCount() override { return static_cast<uint32_t>(mSections.size()); }
    uint32_t VertexCount() override { return static_cast<uint32_t>(mVertices.size()); }
    cIWallVertex *FaceAt(uint32_t index) override { return mFaces[index]; }
    uint32_t FaceCount() override { return static_cast<uint32_t>(mFaces.size()); }
    bool AnyWallCrosses(const float *a, const float *b, float *outSegment, float *outHit, float *outNormal) override;
    bool WallInRect(const float *rect, int32_t level, float *outSegment) override;
    bool AnyWallNear(const float *point, float radius, float *outSegment, float *outHit, float *outNormal) override;
    bool VisibleWalls(const LightSet *lights, const float *target, int32_t level, WallSegmentSet *out) override;
    void Validate() override;

    // ---- cIGZSerializable (+4) ----
    bool Write(ifaces::cIGZOStream *stream) override; // 0x809aa0
    bool Read(ifaces::cIGZIStream *stream) override;  // 0x806df0
    uint32_t GetGZCLSID() override { return kClassId; } // 0x806a90

    // ---- helpers (no slots; every caller is ours) ----
    void Clear();                                             // 0x807bd0: walls, vertices, faces deleted; grid released
    void SetDefaultName();                                    // 0x806ab0: face 0 added, the name "TSWorldWallGraph"
    cIWallVertex *AddFace();                                  // 0x8065f0: the first free face id, inserted in order
    cIWallVertex *FindOrAddVertex(const float *pos);          // 0x808d40
    cIWallVertex *FindOrAddVertex(const LayerVertex &pos);
    cIWallVertex *VertexById(int32_t id);                     // 0x808ee0
    cIWallVertex *FaceById(int32_t id);                       // 0x807340
    void LinkSection(cIWallSection *section, bool split);     // 0x806180
    void UnlinkSection(cIWallSection *section);               // 0x806910
    void SplitFaces(cIWallSection *section);                  // 0x807660
    void MergeFaces(cIWallSection *section);                  // 0x8078a0
    void AssignFaceSides(cIWallVertex *face);                 // 0x806250
    void MarkTile(cIWallSection *section);                    // 0x805f80: the wall's bit set
    void ToggleTile(cIWallSection *section);                  // 0x807260: the wall's bit flipped
    bool TileHasBits(const int32_t *tile, uint8_t bits);      // 0x807eb0
    // 0x805fd0 / 0x806070: the grid cell (relative to the origin) and quadrant bit of a wall or segment.
    void SectionTile(cIWallSection *section, int32_t *x, int32_t *y, int32_t *z, uint32_t *bits);
    void SegmentTile(const WallSegment &wall, int32_t *x, int32_t *y, int32_t *z, uint32_t *bits);
    // 0x807ca0: the quad-edge splice of a and b (their Onext rings exchanged, and their duals').
    static void Splice(cIWallEdge *a, cIWallEdge *b);
    // 0x807ef0: true when an even number of the other edges round e's face lie on the far side of it (see the body).
    static bool IsOutsideOrientation(cIWallEdge *e);
    // 0x807d20 (__stdcall): the segment of a tile's quarter bit (1, 2, 4, 8); (-1, -1, 0) twice for another bit.
    static WallSegment *__stdcall QuadrantSegment(WallSegment *out, const int32_t *tile, uint32_t bit);
    // 0x8084d0 / 0x8087d0 / 0x8081a0: one wall against a segment (axis-aligned and diagonal walls in the wall's own
    // frame, others in general) or a circle.
    static bool SectionCrossesSegment(cIWallSection *section, const float *a, const float *b, float *outSegment,
                                      float *outHit, float *outNormal);
    static bool SectionCrossesSegmentGeneral(cIWallSection *section, const float *a, const float *b, float *outSegment,
                                             float *outHit, float *outNormal);
    static bool SegmentHitsSection(cIWallSection *section, const float *point, float radius, float *outSegment,
                                   float *outHit, float *outNormal);

    uint32_t mRefCount = 0;                        // +0x08
    cRZAutoRefCount<cIRoomManager> mRoomManager;   // +0x0c
    std::vector<cIWallVertex *> mVertices;         // +0x10
    std::vector<cIWallSection *> mSections;        // +0x1c
    std::vector<cIWallVertex *> mFaces;            // +0x28
    int32_t mNextVertexId = 0;                     // +0x34
    int32_t mNextSectionId = 0;                    // +0x38
    cRZString mName;                               // +0x3c
    cRZAutoRefCount<WallTileGrid> mGrid;           // +0x5c
    int32_t mOriginZ = 0;                          // +0x60
    int32_t mOriginX = 0;                          // +0x64
    int32_t mOriginY = 0;                          // +0x68
};

static_assert(sizeof(cWallGraph) == cWallGraph::kSize, "cWallGraph: new 0x6c in 0x806a30");
static_assert(offsetof(cWallGraph, mRefCount) == 8 && offsetof(cWallGraph, mRoomManager) == 0xc);
static_assert(offsetof(cWallGraph, mVertices) == 0x10 && offsetof(cWallGraph, mSections) == 0x1c &&
              offsetof(cWallGraph, mFaces) == 0x28 && offsetof(cWallGraph, mNextVertexId) == 0x34);
static_assert(offsetof(cWallGraph, mName) == 0x3c && offsetof(cWallGraph, mGrid) == 0x5c &&
              offsetof(cWallGraph, mOriginZ) == 0x60 && offsetof(cWallGraph, mOriginY) == 0x68);

struct cWallGraphAdapters {
    static cWallGraph *__fastcall Construct(void *memory, void *); // 0x805650
};

} // namespace nTSWorld
