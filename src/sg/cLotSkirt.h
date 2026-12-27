#pragma once
// nTSSG::cLotSkirt (row LT1a; structure in docs/subsystems/scenegraph.md, "LT1a structure"): the terrain skirt drawn
// around a lot down to the neighbourhood terrain. 0x13c bytes, made by the factory 0x2fadd0 (ctor 0x2f6ab0); both are
// ours, with the destructor, QueryInterface and the face's slots (LT1a4, src/sg/cLotSkirtClass.cpp and the files named at
// each declaration). LT1a1 (lane 261112o) added the height sample and blend weights the build's stages call, the
// geometry range transform 0x2f55f0 with its two workers, and the world lot's buffer clear 0x3bc7e0.
#include "gz/cIGZMessageTarget2.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"
#include "sg/cGeometryIterators.h"
#include "sg/cLotImposterDisplay.h" // LotEntry, LotEntryMap
#include "sg/cTerrainOverlayGeometry.h" // cILotSkirt

#include <cstddef>
#include <cstdint>
#include <set>
#include <utility>
#include <vector>

class cIGZString;

namespace nGZSceneGraph {
class cIIndexedMeshBuilder;
class cICompositionTreeNode;
class cIShapeRefNode;
}

namespace nTSWorld {
class cIWorldDB;
}

namespace nTSSG {

struct LotEntry;
class cLotSkirtFace;
class cLotSkirtTarget;

using SkirtVector3 =nGZSceneGraph::cGeometryVector<3>;
using SkirtVector3Range = nGZSceneGraph::cGeometryRange<SkirtVector3>;

// A cVector<3> range passed by value, as 0x2f55f0 and its two workers take it: a copy clones the cursor (slot 3, then
// counted) and counts both ends; the callee releases end, begin, then the cursor (each when there is one).
struct SkirtRangeArg {
    SkirtVector3Range r;
    SkirtRangeArg(const SkirtRangeArg &other);
    SkirtRangeArg &operator=(const SkirtRangeArg &) = delete;
    ~SkirtRangeArg();
};
static_assert(sizeof(SkirtRangeArg) == 0xc, "SkirtRangeArg size");

// The two matrices 0x2f55f0 copies by value into its workers: rows of four (x, y, z, 1) for positions, rows of three
// for normals.
struct SkirtMatrix4 {
    float m[16];
};
struct SkirtMatrix3 {
    float m[9];
};

// 0x2f55f0 (365 B, __cdecl, plain ret; called by cLotSkirt's mesh builder 0x2f7b70 and the world lot's 0x3bbf30):
// appends the range's elements to `out` transformed by the element's usage: positions (0x5b830781) by *positions
// (0x2f5970), normals (0x3b83078b) by *normals (0x2f5760); any other usage appends nothing. The range is released
// either way.
void __cdecl AppendTransformedRange(SkirtRangeArg range, std::vector<SkirtVector3> *out, uint32_t usage,
                                    const SkirtMatrix4 *positions, const SkirtMatrix3 *normals);

// 0x2f5970 (497 B, __cdecl): each element (x, y, z, 1) through the rows of `m`, divided by the fourth row's result.
void __cdecl AppendProjectedPositions(SkirtRangeArg range, std::vector<SkirtVector3> *out, SkirtMatrix4 m);

// 0x2f5760 (523 B, __cdecl): each element through the rows of `m`, then scaled to unit length (the length's square root
// taken in double).
void __cdecl AppendTransformedNormals(SkirtRangeArg range, std::vector<SkirtVector3> *out, SkirtMatrix3 m);

// 0x2a5900 (300 B, __cdecl, plain ret; src/sg/cLotSkirtStages.cpp; callers: the road mesh 0x2fa4c0 and the occupant
// manager's AddRoadOccupant 0x2a69b0): the unit normal of the triangle (a, b, c), (b - a) x (c - a) scaled by one over
// its length (the length's square root taken in double, then back to float).
__declspec(noinline) void __cdecl TriangleNormal(float *out, const float *a, const float *b, const float *c);

// 0x2fb9b0 (198 B, __cdecl, plain ret; src/sg/cLotSkirtEdges.cpp; its one caller is 0x2f9cc0): the lot's grid origin
// by its orientation (`lot` slot 23, a byte): the lot's position (slot 10, (x, z)) moved by its size (slot 4's object,
// slot 5, (a, b)): orientation 0 none, 1 z + a, 2 x + a and z + b, 3 x + b; any other value x + a and z + a.
__declspec(noinline) void __cdecl LotGridOrigin(int32_t out[2], void *lot);

// 0x2fc280 (121 B, __cdecl, plain ret; src/sg/cLotSkirtEdges.cpp; its one caller is 0x2f9cc0): the lot grid point
// (x, z) from `origin` rotated by the orientation: 0 (ox + x, oz + z), 1 (ox + z, oz - x), 2 (ox - x, oz - z), 3
// (ox - z, oz + x); out untouched for any other value.
__declspec(noinline) void __cdecl RotateLotPoint(uint8_t orientation, int32_t x, int32_t z, int32_t originX,
                                                 int32_t originZ, int32_t out[2]);

// A heap vector's three pointers as the game's std::vector holds them.
struct SkirtVectorSpan {
    void *mBegin;
    void *mEnd;
    void *mCapacity;
};
static_assert(sizeof(SkirtVectorSpan) == 0xc, "SkirtVectorSpan size");

// A 4-byte typed pointer backed by void *, so GetClassObject(..., ptr.Out()) writes directly into the member without
// pointer-punning.
template <typename T> struct SkirtPtr {
    void *mRaw = nullptr;
    SkirtPtr() = default;
    explicit SkirtPtr(std::nullptr_t) : mRaw(nullptr) {}
    SkirtPtr(T *ptr) : mRaw(ptr) {}
    T *Get() const { return static_cast<T *>(mRaw); }
    void **Out() { return &mRaw; }
    operator T *() const { return Get(); }
    T *operator->() const { return Get(); }
    explicit operator bool() const { return mRaw != nullptr; }
    SkirtPtr &operator=(T *ptr)
    {
        mRaw = ptr;
        return *this;
    }
    SkirtPtr &operator=(std::nullptr_t)
    {
        mRaw = nullptr;
        return *this;
    }
};
static_assert(sizeof(SkirtPtr<void>) == 4, "SkirtPtr size");

// Owning wrapper over SkirtVectorSpan so cLotSkirt's tile vectors construct zeroed and destroy in reverse member order.
template <typename T> struct SkirtVector : SkirtVectorSpan {
    SkirtVector()
    {
        mBegin = nullptr;
        mEnd = nullptr;
        mCapacity = nullptr;
    }
    ~SkirtVector() { reinterpret_cast<std::vector<T> *>(static_cast<SkirtVectorSpan *>(this))->~vector(); }
    SkirtVector(const SkirtVector &) = delete;
    SkirtVector &operator=(const SkirtVector &) = delete;
};

// The world lot's geometry buffers (eight vectors and a count; its builders 0x3bb930, 0x315290, 0x3274d0, ... own them).
struct LotGeometryBuffers {
    SkirtVectorSpan mVectors[8]; // +0 .. +0x54
    uint32_t mCount;             // +0x60

    // 0x3bc7e0 (95 B, __thiscall): each vector emptied (its end set back to its begin, only when they differ; nothing is
    // freed), then the count zeroed.
    __declspec(noinline) void Clear();
};
static_assert(sizeof(LotGeometryBuffers) == 0x64, "LotGeometryBuffers size");

class cLotSkirt : public cRZUnknown, public cILotSkirt, public cIGZMessageTarget2 {
public:
    // ---- the class (src/sg/cLotSkirtClass.cpp, standalone polymorphic shape lane 261213q). Three faces: cRZUnknown
    // at +0 (game vtable 0xdb7384), cILotSkirt at +8 (0xdb73a0) and cIGZMessageTarget2 at +0xc (0xdb73e8).
    static constexpr uint32_t kSize = 0x13c;
    static constexpr uint32_t kIid = 0xec439389; // cILotSkirt
    static constexpr uint32_t kVTable = 0xdb7384;
    static constexpr uint32_t kSkirtVTable = 0xdb73a0;
    static constexpr uint32_t kTargetVTable = 0xdb73e8;
    static const void *OwnVTable();
    static const void *OwnSkirtVTable();
    static const void *OwnTargetVTable();

    // 0x2f6ab0 (458 B, __thiscall, returns this): cRZUnknown (count 0), the three vtables, ready 0 and shown 1
    // (+0x10 / +0x11), the tile vectors (+0x54 .. +0x74), the three material names (empty cRZStrings, count 0), the
    // members +0xe4 .. +0xf8, the heights (+0x10c), +0x124, the sea's +0x128 .. +0x135 and the overlay (+0x138) zeroed.
    // Everything else (the rectangles, +0xd8 .. +0xe0, the tile rectangle, the orientation and origin) is left as it was.
    __declspec(noinline) cLotSkirt();
    // 0x2f6d60 (840 B, __thiscall): the vtables reset, the face's Shutdown (0x2fbf90), the overlay and the sea's
    // builder / shapes / viewer released (not nulled), the heights freed, the world DB, occupants, skirt terrain, tile
    // source, render group and lot terrain released, the names destroyed (road, flagged, plain), the road, flagged and
    // plain tile vectors freed, the cRZUnknown base.
    __declspec(noinline) ~cLotSkirt() override;
    // Slot 3, 0x2f7120 (35 B, ret 4): Destruct, then the game's sized delete of 0x13c bytes when flags & 1; this.
    __declspec(noinline) cLotSkirt *DeletingDestructor(uint32_t flags);
    // Slot 0, 0x2fba90 (63 B, ret 8): false for a null out; kIid gives the face (+8), counted (the object's slot 1);
    // anything else the cRZUnknown QueryInterface (0x1b945c). The message target's id is not answered.
    __declspec(noinline) bool QueryInterface(uint32_t iid, void **out) override;
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }
    // cILotSkirt slots 3..16 (bodies in cLotSkirtFace.cpp / cLotSkirtSlots.cpp / cLotSkirtBuildAll.cpp).
    bool MarkReady() override;
    bool Shutdown() override;
    void Build() override;
    void TearDown() override;
    void SetShown(uint8_t shown) override;
    void GetWorldOrigin(int32_t *x, int32_t *z) override;
    void GetHeights(float **heights, int32_t *width, int32_t *depth) override;
    bool LeavesLot(const float rect[4]) override;
    bool GetRectHeightRange(const float rect[4], float *lowest, float *highest) override;
    void GetHeightRange(float *lowest, float *highest) override;
    uint8_t GetSkirtRect(int32_t out[4]) override;
    void LotToWorldTile(int32_t x, int32_t z, int32_t *worldX, int32_t *worldZ) override;
    void WorldToLot(float point[3]) override;
    void Load() override;
    // cIGZMessageTarget2 slot 3 (body in cLotSkirtFace.cpp).
    bool DoMessage(void *message) override;
    // 0x2fadd0 (88 B, __cdecl): the COM factory (registered by the cDllCOMDirector constructor 0x244e30): a 0x13c-byte
    // block from the game's new, constructed, its face (+8); null when the allocation fails.
    static __declspec(noinline) void *__cdecl Create();

private:
    cLotSkirtFace *Face() { return reinterpret_cast<cLotSkirtFace *>(static_cast<cILotSkirt *>(this)); }
    cLotSkirtTarget *Target() { return reinterpret_cast<cLotSkirtTarget *>(static_cast<cIGZMessageTarget2 *>(this)); }

public:

    // A position by value (the build's vertices: x, y, then the height).
    struct Position {
        float x, y, z;
    };

    // 0x2fb310 (302 B, __thiscall, ret 0xc): the skirt's sample at lot coordinates (x, z). Nothing when there is no lot
    // terrain (+0xe4: out untouched). The point is taken to world tiles by the cILotSkirt's slot 14 (vf8_14 0x2fc310)
    // into (wx, wz); out[0] / out[1] are wx * 10 and wz * 10 (truncated to ints, then floats). The height out[2]: on
    // the lot's edge (either scaled coordinate 0 or the lot's size) and within the lot, the neighbourhood terrain's
    // (+0xf8, slot 64, at the scaled coordinates); otherwise the heights vector's entry for (wx, wz) in the skirt's
    // rectangle, 0 outside it.
    __declspec(noinline) void Sample(int32_t x, int32_t z, float out[3]);

    // 0x2fb930 (125 B, __thiscall, ret 8): whether any sample in the 5x5 square around (x, z) (x outer, z inner) is at
    // or below the level (+0xe0); stops at the first.
    __declspec(noinline) bool AnySampleAtOrBelowLevel(int32_t x, int32_t z);

    // 0x2fae90 (142 B, __thiscall, ret 0x18): the pair of weights (both the same) for a vertex at `position`, by how far
    // its height is above 20 below the level: 0 below that, the distance over 15 within 15 of it when a sample around
    // (x, z) is at or below the level, else 1.
    __declspec(noinline) void DeepWeights(Position position, float out[2], int32_t x, int32_t z);

    // 0x2fb440 (117 B, __thiscall, ret 0x18): the same from the level itself: 0 below it, half the distance within 2
    // when a sample around (x, z) is at or below the level, else 1.
    __declspec(noinline) void ShallowWeights(Position position, float out[2], int32_t x, int32_t z);

    // 0x2fb4c0 (53 B, __thiscall, ret 0x18; src/sg/cLotSkirtEdges.cpp; its one caller is 0x2f8d60): the pair of weights
    // (both the same) for a vertex at `position` by its depth below the level (+0xe0): the depth taken to 15 when above
    // it or NaN, then to 0 when below it, times 0.04 (the float just above it). x and z are not read.
    __declspec(noinline) void DepthWeights(Position position, float out[2], int32_t x, int32_t z);

    // 0x2f7b70 (3209 B, __thiscall, ret 0x1c; src/sg/cLotSkirtMesh.cpp; its one caller is the build's 0x2f9cc0): the
    // lot's terrain geometry (entry->refs[3]'s container, its "terrain" triangle group) into `mesh`, positions through the
    // imposter node's (refs[1]) transform and normals through its inverse transpose. A position range of exactly four
    // vertices (a flat lot's quad) adds nothing: the subtree's first shape's terrain material, when it is loaded, is
    // cloned with isQuad and its light-map and terrain textures set and added (false). Otherwise each vertex goes in with
    // three texture coordinate sets (the plane offset from `origin` by 0.1, the shallow and deep weights at its lot
    // tile) and white, each normal, and the triangles' indices (offset by *positionBase / *normalBase) are appended to the
    // two lists; the bases then advance by the counts (true). False when there is no subtree or container.
    __declspec(noinline) bool BuildMesh(const LotEntry *entry, nGZSceneGraph::cIIndexedMeshBuilder *mesh,
                                        const float *origin, std::vector<uint32_t> *positionIndices,
                                        std::vector<uint32_t> *normalIndices, int32_t *positionBase,
                                        int32_t *normalBase);

    // 0x2fae40 (67 B, __thiscall, ret 8, x87 result; src/sg/cLotSkirtBuild.cpp): a vertex's edge weight at lot tile
    // (x, z): 0 on the skirt rectangle's border (+0x34), 0.5 on the blend rectangle's (+0x44), else 1.
    __declspec(noinline) float EdgeWeight(int32_t x, int32_t z);

    // 0x2fc1c0 (167 B, __thiscall, ret 0x10): a lot point (x, z) to world, by the orientation (+0x118) and the origin
    // (+0x11c / +0x120, tiles of 10). Nothing without a lot terrain (+0xe4).
    __declspec(noinline) void LotPointToWorld(float x, float z, float *outX, float *outZ);

    // 0x2fb510 (1045 B, __thiscall, no arguments): the build's heights. The skirt rectangle (+0x34) taken to world tiles
    // by vf8_14 gives the tile rectangle (+0xfc); the heights vector is refilled over it with FLT_MAX, then each tile of
    // the skirt rectangle gets the skirt terrain's (+0xf0) height less the level (the lot terrain's slot 16). Then
    // 20000 random points (a clock-seeded cRZRandom) over the world and 25 beyond its far edges, with heights where
    // the world does not cover them, go to the world's outside support (cIWorldDB slot 100, its slot 19).
    __declspec(noinline) void BuildHeights();

    // A tile of the skirt rectangle by its lower corner, and a road tile: the corner, the road face's key (its slot 7)
    // and the texture coordinates of its quad's four corners (slot 5's {position[3], uv[2]} x 4).
    struct Tile {
        int32_t x, z;
    };
    struct RoadTile {
        int32_t x, z;
        uint32_t key;
        float uv[8];
    };

    // 0x2f7190 (289 B, __thiscall, ret 8): when `occupant` answers the road face (iid 0xabd4c3f4), appends the road
    // tile at `xz` (read before the face's calls) to the road tiles (+0x6c). The face is released when the query left
    // one.
    __declspec(noinline) void AddRoadTile(const int32_t xz[2], void *occupant);

    // 0x2fab90 (392 B, __thiscall, no arguments): sorts the skirt rectangle's tiles (+0x34, max exclusive, z outer)
    // that the lot (+0x14) does not overlap: a tile with a road occupant (the occupant manager +0xf4, slot 10, type 2)
    // to the road tiles (+0x6c, by AddRoadTile, the first occupant found), else by the tile source's (+0xec) slot 59 to
    // the flagged (+0x60) or the plain tiles (+0x54). The three are emptied first; the road tiles end up ordered by key
    // (std::sort, not stable).
    __declspec(noinline) void ClassifyTiles();

    // 0x2f9730 (1418 B, __thiscall, ret 0xc; src/sg/cLotSkirtStages.cpp; the build vf8_5 calls it for the flagged tiles
    // with the name +0x98 and for the plain tiles with +0x78): the skirt rectangle's mesh. A geometry node with an
    // indexed mesh builder and a bounding volume builder (the framework's; false when the node or the mesh builder is
    // refused), the group "subset0"; one vertex per corner of the skirt rectangle (+0x34, z outer, max inclusive): its
    // sample, white with the edge weight as red, the skirt terrain's (+0xf0) normal, the plane coordinates from the
    // rectangle's corner and the shallow and deep weights; then two triangles for each tile of `tiles`. The finished
    // node goes into a new shape (bound to the materials of `name`), the shape into a new shape-reference node, the node
    // into the render group (+0xe8), and the node's face 0xa516cd10 is written to *out (its QueryInterface); true.
    __declspec(noinline) bool BuildTileMesh(const SkirtVectorSpan *tiles, cIGZString *name, void **out);

    // 0x2fbb40 (1039 B, __thiscall, no arguments; src/sg/cLotSkirtStages.cpp; the build vf8_5's first stage): the skirt's
    // material. The texture name is the lot terrain's (+0xe4) slot 28 string; when it is empty, the skirt terrain's
    // (+0xf0) slot 28 gives a list of kinds for the block at +0x24 and, when there is one, its slot 32 names the first
    // kind's texture (which goes back to the lot terrain, slot 27); when still empty, the world DB's slot 35 object
    // names it (slot 40). The plain material name (+0x78) becomes the prefix string 0xffef00 plus the texture name; a
    // new material (the framework's 0x49596978) takes it as its name, the definition "LotSkirtMaterialDefinition" and
    // the property "surfaceTexture" = the texture name, and goes to the material manager (GetCachedQueriedObject, slot
    // 23) when there is one; the flagged material name (+0x98) is the same as the plain one.
    __declspec(noinline) void SetUpMaterial();

    // 0x2fa4c0 (1738 B, __thiscall, no arguments; src/sg/cLotSkirtStages.cpp; the build vf8_5 calls it after the tile
    // meshes): the road tiles' (+0x6c) mesh. The same three framework objects as BuildTileMesh (false when the node or
    // the mesh builder is refused); four vertices per road tile (corner offsets 0xdb7488 / 0xdb7498): the sample, white
    // with the edge weight as red, the tile's texture coordinates. Then each tile's two triangles (0xdb7470), each with
    // its face normal (TriangleNormal over the samples); a new group named by the format 0xdb74a8 from the road material
    // (+0xb8) and the key whenever the key differs from the previous tile's (starting from 0). The finished node goes
    // into a new shape (false, everything released, when it is refused) that binds each group name to the material of
    // the same name, the shape into a new shape-reference node, that into the render group (+0xe8); true.
    __declspec(noinline) bool BuildRoadMesh();

    // 0x2f8800 (1366 B, __thiscall, no arguments; src/sg/cLotSkirtStrips.cpp; the build vf8_5 calls it after the depth
    // mesh 0x2f8d60): the skirt's boundary clip, a box of four upright quads round the skirt rectangle (+0x34). The same
    // three framework objects as BuildTileMesh (false when the node or the mesh builder is refused), the group "subset0";
    // the samples at the rectangle's corners (min x min z, max x min z, max x max z, min x max z) each give two positions:
    // its x and y with the lowest of the four heights (from FLT_MAX, minss order) less 200, and with 200. Four quads of
    // positions only; the node goes into a new shape bound to "lotSkirtBoundaryClip", the shape into a new
    // shape-reference node, that into the render group (+0xe8); true.
    __declspec(noinline) bool BuildBoundaryClip();

    // The flagged tiles as vf8_5 collects them (from +0x60): a std::set of (x, z), x first.
    using TileSet = std::set<std::pair<int32_t, int32_t>>;

    // 0x2f9cc0 (2041 B, __thiscall, ret 0x10; src/sg/cLotSkirtStrips.cpp; the build vf8_5 calls it with the flagged
    // material +0x98 in place of the flagged tile mesh): the lots' own terrain as the skirt's flagged mesh. The same three
    // framework objects as BuildTileMesh (false when the node or the mesh builder is refused), the group "subset0", the
    // skirt terrain's (+0xf0) slot 18 (0), the level from the lot terrain's (+0xe4) slot 16. For each lot of `lots` in key
    // order whose info (the lot's slot 4) slot 8 is not 8 and whose terrain BuildMesh 0x2f7b70 adds (from the sample at
    // the rectangle's (+0x34) first corner): the tiles of the lot's rectangle (its slot 13, max exclusive, z outer) are
    // erased from `tiles`; then the lot's height grid (the info's slot 16 block, (a + 1) x (b + 1) by its slot 5) goes into
    // the skirt's heights (+0x10c) where its tiles land in the tile rectangle: the lot's height (slot 16) plus the grid's,
    // less the level, at the tile RotateLotPoint and the cILotSkirt's slot 14 give from LotGridOrigin and the lot's
    // orientation (slot 23). Then a triangle per three of the collected indices (position, normal, colour 0, texture
    // coordinate sets 0-2 by the position index), Finish; the node goes into a new shape bound to `name`, the shape into
    // a new shape-reference node, that into the render group (+0xe8), whose face 0xa516cd10 goes to *out; true.
    __declspec(noinline) bool BuildLotsMesh(cIGZString *name, const LotEntryMap *lots, TileSet *tiles, void **out);

    // Layout (from the ctor 0x2f6ab0 and the virtuals; the full table is in the structure note). Bases occupy
    // +0..+0xf: cRZUnknown (+0..+7), cILotSkirt (+8..+0xb), cIGZMessageTarget2 (+0xc..+0xf).
    uint8_t mReady;                // +0x10 set by the face's slot 3; slot 13 answers the skirt rectangle only when set
    uint8_t mShown;                // +0x11 the face's slot 7 state (1 from the ctor)
    int32_t mLotRect[4];           // +0x14 the lot's tiles (min x, min z, max x, max z; max exclusive)
    int32_t mLotBlock[4];          // +0x24 the lot's block (from lot terrain slot 14; passed to skirt terrain slot 28)
    // Two rectangles in lot tile coordinates (min x, min z, max x, max z): the skirt's whole extent (vf8_13 copies it
    // out; the heights loop and 0x2fab90 walk it) and the blend band's (0x2fae40 weighs a vertex 0 on the first's
    // border, 0.5 on the second's).
    int32_t mSkirtRect[4];         // +0x34
    int32_t mBlendRect[4];         // +0x44
    SkirtVector<Tile> mPlainTiles;     // +0x54 std::vector<Tile>
    SkirtVector<Tile> mFlaggedTiles;   // +0x60 std::vector<Tile>, the tile source's slot 59 nonzero
    SkirtVector<RoadTile> mRoadTiles;  // +0x6c std::vector<RoadTile>
    // The three material names (0x2fbb40 sets the first two, the plain and flagged tile meshes bind to them; the road
    // mesh's names start with the third).
    cRZString mPlainMaterial;      // +0x78
    cRZString mFlaggedMaterial;    // +0x98
    cRZString mRoadMaterial;       // +0xb8
    int32_t mLotWidth;             // +0xd8 the lot's size in tiles
    int32_t mLotDepth;             // +0xdc
    float mLevel;                  // +0xe0
    void *mLotTerrain;             // +0xe4
    SkirtPtr<nGZSceneGraph::cICompositionTreeNode> mRenderGroup; // +0xe8
    void *mTileSource;             // +0xec the cached singleton's (0x20ddfb) slot 12 object (vf8_16 0x2f7330)
    void *mSkirtTerrain;           // +0xf0 the heights' source (slot 10 at tile coordinates, slot 11 at world floats)
    void *mOccupants;              // +0xf4 the neighbourhood occupant manager (cTSNHoodOccupantManager's face)
    nTSWorld::cIWorldDB *mTerrain; // +0xf8 the neighbourhood terrain
    int32_t mMinX, mMinZ;          // +0xfc / +0x100 the skirt's tile rectangle
    int32_t mMaxX, mMaxZ;          // +0x104 / +0x108
    float *mHeightsBegin;          // +0x10c std::vector<float>, row-major over the rectangle
    float *mHeightsEnd;            // +0x110
    float *mHeightsCapacity;       // +0x114
    uint32_t mOrientation;         // +0x118 the lot's rotation (0-3)
    int32_t mOffsetX, mOffsetZ;    // +0x11c / +0x120 the lot's origin in world tiles
    uint8_t mWatchingReflection;   // +0x124 BuildSea has asked the settings to tell it of "nhoodWaterReflection"
    // The sea's reflection (ConfigureOceanReflection): the viewer drawing it (made on the first enable, kept), the sea's
    // shape-reference node (its bound and its shapes) and the builder its shapes are bound with, whether the reflection
    // is on, and whether the lot has a sea at all.
    void *mSeaViewer;              // +0x128 cIViewerRefNodeRecursive (0xc152b8e)
    SkirtPtr<nGZSceneGraph::cIShapeRefNode> mSeaShapes; // +0x12c
    void *mSeaBuilder;             // +0x130
    uint8_t mSeaReflecting;        // +0x134
    uint8_t mHasSea;               // +0x135
    void *mOverlay;                // +0x138 the overlay geometry's interface (vf8_5 makes it; vf8_6 takes it down)

    // 0x2f7740 (1070 B, __thiscall, no arguments; src/sg/cLotSkirtGroups.cpp; also called by DoMessage 0x2fad20): the
    // sea's reflection set-up. On when the settings' "enableOceanReflection" (default off) and "nhoodWaterReflection"
    // (default on), the lot's sea (+0x135), the scene graph's water reflections (its slot 36's slot 9) and the lot
    // terrain's slot 4 object's slot 24 (0x80) all hold. Nothing more when that matches +0x134 or there is no render
    // group; otherwise +0x134 takes it. On: the first time, a recursive viewer (the director's 0xc152b8e) reflecting in
    // the plane through the skirt terrain's height less the lot terrain's along the global normal 0xffebc8, its skybox
    // material, its layer "VisibleInWaterReflection" and a filter drawing the nodes in that group, or flagged (flag 4)
    // and in "Props"; the sea's shapes bound to "lotSkirtSea" and the viewer added to the render group. Off: the viewer
    // (when there is one) taken out of the render group and the shapes bound to "lotSkirtSeaNoReflection".
    __declspec(noinline) void ConfigureOceanReflection();

    // 0x2f8d60 (2497 B, __thiscall, no arguments; src/sg/cLotSkirtSea.cpp; called by vf8_5): the sea around the lot. A
    // grid over the cached singleton's (0x20ddfb) slot 6 object's area (slots 52 / 53, times its slot 50 scale), one
    // vertex per 10 units (clamped to the skirt's rectangle +0x34), at the skirt terrain's height less the lot terrain's,
    // with DepthWeights' weights (texture set 1), colour (0, 0, 0, 0.5) and the scaled position (set 0); a quad of two
    // triangles where any corner tile is the skirt terrain's water (slot 37) inside the rectangle, or all four corners'
    // world points pass 0x7e1420 (+0x135 says whether any did). Into a new geometry node (+0x130), a shape bound to
    // "lotSkirtSeaNoReflection", a new shape-reference node (+0x12c) in the render group; then the settings are asked to
    // tell the skirt (+0xc) of "nhoodWaterReflection" (+0x124 set) and the reflection configured. False when the node,
    // the mesh builder or the shape is refused.
    __declspec(noinline) bool BuildSea();

    // 0x2f7680 (176 B, __thiscall, no arguments; src/sg/cLotSkirtFace.cpp): the lot's orientation and origin from the
    // current lot (GetGameStateController's slot 9; nothing without one): +0x118 the lot's slot 23 byte; the origin (+0x11c /
    // +0x120) the lot's position (slot 10, (x, z)) moved by its size (slot 4's object, slot 5, (a, b)) by the
    // orientation: 0 none, 1 z + a, 2 x + a and z + b, 3 x + b; any other value both by z (x + z, z + z).
    __declspec(noinline) void UpdateLotOrigin();
};

// The skirt's cILotSkirt face (+8): the slots hooked at their own bodies get the face as `this`.
class cLotSkirtFace {
public:
    cLotSkirt *Skirt() { return reinterpret_cast<cLotSkirt *>(reinterpret_cast<uint8_t *>(this) - 8); }

    // Slot 3, 0x2fb500 (7 B): marks the skirt ready (+0x10); true.
    __declspec(noinline) bool MarkReady();
    // Slot 7, 0x2fbf60 (42 B, ret 4): when `shown` differs from +0x11, stores it and calls the face's slot 16 then slot 5
    // (the build) when shown, its slot 6 (the tear-down) when hidden.
    __declspec(noinline) void SetShown(uint8_t shown);
    // Slot 8, 0x2fb2d0 (61 B, ret 8): the tile rectangle's minimum corner (+0xfc / +0x100) in world units (times 10,
    // truncated).
    __declspec(noinline) void GetWorldOrigin(int32_t *x, int32_t *z);
    // Slot 9, 0x2faf40 (57 B, ret 0xc): the heights (+0x10c's first word) and the tile rectangle's width and depth (max -
    // min + 1), written in that order.
    __declspec(noinline) void GetHeights(float **heights, int32_t *width, int32_t *depth);
    // Slot 10, 0x2fbaf0 (70 B, ret 4): whether the rectangle (x0, x1, z0, z1 as floats) leaves the lot: x0 or z0 below 0,
    // x1 above the lot's width (+0xd8) or z1 above its depth (+0xdc). NaNs leave nothing.
    __declspec(noinline) bool LeavesLot(const float rect[4]);
    // Slot 12, 0x2faf80 (103 B, ret 8): the lowest and highest of the heights (+0x10c), from FLT_MAX and -FLT_MAX.
    __declspec(noinline) void GetHeightRange(float *lowest, float *highest);
    // Slot 13, 0x2faf20 (23 B, ret 4): when ready (+0x10), the skirt rectangle (+0x34) into `out`; the ready byte itself.
    __declspec(noinline) uint8_t GetSkirtRect(int32_t out[4]);
    // Slot 14, 0x2fc310 (120 B, ret 0x10): a lot tile (x, z) to a world tile, by the orientation (+0x118) from the
    // origin (+0x11c / +0x120): 0 (dx, dz), 1 (-dz, dx), 2 (-dx, -dz), 3 (dz, -dx). Nothing without a lot terrain (+0xe4)
    // or for another orientation.
    __declspec(noinline) void LotToWorldTile(int32_t x, int32_t z, int32_t *worldX, int32_t *worldZ);
    // Slot 15, 0x2fc3a0 (177 B, ret 4): a world point to the lot's frame in place: (x, y) less the origin times 10,
    // rotated back by the orientation (0 (a, b), 1 (-b, a), 2 (-a, -b), 3 (b, -a), any other (a, b)), the height less the
    // lot terrain's (slot 16). Nothing without a lot terrain (+0xe4).
    __declspec(noinline) void WorldToLot(float point[3]);

    // The slots below are in src/sg/cLotSkirtSlots.cpp (lane 261112t).
    // Slot 4, 0x2fbf90 (381 B, no arguments): the shut-down. Nothing when not ready (+0x10); otherwise the lot
    // terrain, render group, sea viewer / shapes / builder, tile source, skirt terrain, occupants and world DB released
    // (each nulled first), ready and the reflection state (+0x134) cleared, and, when watching the settings (+0x124),
    // the property manager told to drop every notification to the message target (+0xc). True either way.
    __declspec(noinline) bool Shutdown();
    // Slot 6, 0x2fc470 (370 B, no arguments): the tear-down. The overlay (+0x138) taken out of the scene graph
    // system's slot 33 object (its slot 10 with the overlay's slot 13 answer and 0), its slot 4 called and the overlay
    // released; then, with a render group (+0xe8), the group taken out the same way (slot 9) and the render group and
    // sea viewer / builder / shapes released, the reflection state (+0x134) cleared.
    __declspec(noinline) void TearDown();
    // Slot 11, 0x2faff0 (723 B, ret 0xc): the lowest and highest of the heights (+0x10c) under `rect` (x0, x1, z0, z1
    // in world units, a tenth taken to tiles: x0 and z1 rounded up, x1 and z0 down) within the tile rectangle; then
    // the face's slot 10 (LeavesLot) on `rect`, returned as 0/1 (bool).
    __declspec(noinline) uint32_t GetRectHeightRange(const float rect[4], float *lowest, float *highest);
    // Slot 16, 0x2f7330 (845 B, no arguments): the lot's load when shown (+0x11). The cached singleton's tile source
    // (slot 6), skirt terrain (11) and occupants (12) and the world DB (0x20e0b2) kept (counted); the lot's size from
    // the world DB (slots 85 / 86); the road material's name from the tile source (slot 65); the lot terrain from the
    // current view (GetGameStateController's slot 9). With a lot terrain: the origin (0x2f7680), the lot's rectangle (slot
    // 12) and block (slot 14); the skirt rectangle is the lot's grown by the setting "lotSkirtSizeIncrease" (at least
    // 1), clipped to the lot terrain's extent (slots 52 / 53; all zero when outside it); the blend rectangle one tile
    // inside it; the level the skirt terrain's height less the lot terrain's.
    __declspec(noinline) void Load();

    // Slot 5, 0x2fc5f0 (1706 B, no arguments; src/sg/cLotSkirtBuildAll.cpp): the build, when shown (+0x11). The material,
    // heights and tile classes (0x2fbb40, 0x2fb510, 0x2fab90); without a render group (+0xe8) one from the director
    // framework (0x65246462, iid 0xe51c10f5) added to the system's (GetCachedStateService) slot 33 owner (its slot 7).
    // The flagged tiles (+0x60) into a set of (x, z); when the system's slot 43 object's slot 10 counts lots (and hands
    // out their map), the lots' mesh (0x2f9cc0, the flagged material +0x98) takes its tiles out of the set and what is
    // left gets a tile mesh of its own; with no lots the flagged tiles get it. Then the plain tiles' mesh (+0x54, the
    // plain material +0x78), the road mesh, the sea and the boundary clip. With a render group: its tree's layers
    // cleared, set to "Practical", "LotSkirt" and "NoHMShadow", flag 0x1a set. The plain mesh's renderables join
    // "VisibleInWaterReflection" (0x2f72c0). With the system's slot 45 (8) overlay generator: its area (slot 12: the
    // rectangle's corner times 10, 10, the width and depth in tiles), a new cOverlayNode as the overlay (+0x138, counted),
    // a new overlay geometry (0x3ae3d0) given the face (0x3af6c0); the overlay's Init, SetGeometry, SetGenerator, its
    // node added to the owner (slot 8, (node, 0)) and NodeTransformChanged. The three meshes' references released.
    __declspec(noinline) void Build();
};

// 0x2f72c0 (105 B, __cdecl, plain ret; src/sg/cLotSkirtBuildAll.cpp; its callers are the build 0x2fc5f0 and itself):
// every node of the tree under `node` (depth first, the node before its children) that draws (TestFlag(4)) joins the
// render group `name` (slot 77).
__declspec(noinline) void __cdecl AddLayerToRenderables(nGZSceneGraph::cICompositionTreeNode *node, const char *name);

// The skirt's cIGZMessageTarget2 face (+0xc).
class cLotSkirtTarget {
public:
    // Slot 3, 0x2fad20 (174 B, ret 4): a message whose face 0x65297976 is of type 0xcf74f75d (the settings' change) and
    // whose slot 13 says true re-configures the sea's reflection (0x2f7740). False only for a null message or one without
    // the face.
    __declspec(noinline) bool DoMessage(void *message);
};
static_assert(sizeof(cLotSkirt) == 0x13c, "cLotSkirt size");
static_assert(offsetof(cLotSkirt, mLevel) == 0xe0 && offsetof(cLotSkirt, mTerrain) == 0xf8 &&
                  offsetof(cLotSkirt, mHeightsBegin) == 0x10c && offsetof(cLotSkirt, mSkirtRect) == 0x34 &&
                  offsetof(cLotSkirt, mBlendRect) == 0x44 && offsetof(cLotSkirt, mSkirtTerrain) == 0xf0 &&
                  offsetof(cLotSkirt, mOrientation) == 0x118 && offsetof(cLotSkirt, mOffsetZ) == 0x120 &&
                  offsetof(cLotSkirt, mLotRect) == 0x14 && offsetof(cLotSkirt, mPlainTiles) == 0x54 &&
                  offsetof(cLotSkirt, mFlaggedTiles) == 0x60 && offsetof(cLotSkirt, mRoadTiles) == 0x6c &&
                  offsetof(cLotSkirt, mTileSource) == 0xec && offsetof(cLotSkirt, mOccupants) == 0xf4 &&
                  offsetof(cLotSkirt, mPlainMaterial) == 0x78 && offsetof(cLotSkirt, mFlaggedMaterial) == 0x98 &&
                  offsetof(cLotSkirt, mRoadMaterial) == 0xb8 && offsetof(cLotSkirt, mLotWidth) == 0xd8 &&
                  offsetof(cLotSkirt, mSeaViewer) == 0x128 && offsetof(cLotSkirt, mSeaBuilder) == 0x130 &&
                  offsetof(cLotSkirt, mSeaReflecting) == 0x134 && offsetof(cLotSkirt, mHasSea) == 0x135 &&
                  offsetof(cLotSkirt, mWatchingReflection) == 0x124 && offsetof(cLotSkirt, mOverlay) == 0x138,
              "cLotSkirt layout");
static_assert(sizeof(cLotSkirt::RoadTile) == 44, "cLotSkirt::RoadTile size");

} // namespace nTSSG
