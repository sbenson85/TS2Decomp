// nTSSG::cTerrainGeometryData (lane 261207i). Layout and the grid: src/sg/cTerrainGeometryData.h.
#include "sg/cTerrainGeometryData.h"
#include "sg/cTerrain.h"

#include "compgeom/TriangleSet.h"
#include "game/original.h"
#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "ifaces/PlacementService.h"
#include "ifaces/TerrainPainter.h"
#include "sg/cGeometryDataContainerClass.h" // cITriangleSetShape
#include "rz/Singleton_20ddfb.h" // ScopedRef
#include "rz/StaticGetters.h"    // GZCOM, AcquireWorldDBRef
#include "sg/cTerrainCliff.h"    // the cliff angles' cosines

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>

namespace nTSSG {

static_assert(sizeof(cTerrainGeometryData) == 0x1e8, "cTerrainGeometryData size");
static_assert(sizeof(cTerrainGeometryData::cSubset) == 0x4c, "cSubset size");
static_assert(offsetof(cTerrainGeometryData::cSubset, mName) == 0x08, "cSubset name");
static_assert(offsetof(cTerrainGeometryData::cSubset, mTriangles) == 0x28, "cSubset triangles");
static_assert(offsetof(cTerrainGeometryData::cSubset, mIndices) == 0x34, "cSubset indices");
static_assert(offsetof(cTerrainGeometryData::cSubset, mVertices) == 0x40, "cSubset vertices");
static_assert(offsetof(cTerrainGeometryData, mPositions) == 0x10, "positions");
static_assert(offsetof(cTerrainGeometryData, mSubsets) == 0x34, "subsets");
static_assert(offsetof(cTerrainGeometryData, mSubsetIndex) == 0x58, "subset index");
static_assert(offsetof(cTerrainGeometryData, mSubsetsChanged) == 0x70, "subsets changed");
static_assert(offsetof(cTerrainGeometryData, mRandom) == 0x78, "generator");
static_assert(offsetof(cTerrainGeometryData, mTriangleSubset) == 0x90, "triangle subsets");
static_assert(offsetof(cTerrainGeometryData, mLayerSubsets) == 0x9c, "layer subsets");
static_assert(offsetof(cTerrainGeometryData, mCornerTable) == 0xbc, "corner table");
static_assert(offsetof(cTerrainGeometryData, mTriangleNormals) == 0x14c, "triangle normals");
static_assert(offsetof(cTerrainGeometryData, mChangedTriangles) == 0x164, "changed triangles");
static_assert(offsetof(cTerrainGeometryData, mDirtyRect) == 0x170, "dirty rectangle");
static_assert(offsetof(cTerrainGeometryData, mSkipPaint) == 0x180, "skip-paint flag");
static_assert(offsetof(cTerrainGeometryData, mWidth) == 0x184, "width");
static_assert(offsetof(cTerrainGeometryData, mStride) == 0x190, "stride");
static_assert(offsetof(cTerrainGeometryData, mBounds) == 0x194, "bounds");
static_assert(offsetof(cTerrainGeometryData, mShape) == 0x1bc, "shape");
static_assert(offsetof(cTerrainGeometryData, mTerrain) == 0x1c8, "terrain");
static_assert(offsetof(cTerrainGeometryData, mBound) == 0x1cc, "bound");
static_assert(offsetof(cTerrainGeometryData, mNormals) == 0x1c, "normals");
static_assert(offsetof(cTerrainGeometryData, mTexCoords) == 0x28, "texture coordinates");
static_assert(offsetof(cTerrainGeometryData, mCornerX) == 0xec, "corner x");
static_assert(offsetof(cTerrainGeometryData, mCornerY) == 0x11c, "corner y");
static_assert(offsetof(cTerrainGeometryData, mTriangleFlags) == 0x158, "triangle flags");
static_assert(offsetof(cTerrainGeometryData, mRebuildCollision) == 0x16c, "rebuild collision");
static_assert(offsetof(cTerrainGeometryData, mCollisionEnabled) == 0x16d, "collision enabled");
static_assert(offsetof(cTerrainGeometryData, mCliffsDirty) == 0x16e, "cliffs dirty");
static_assert(offsetof(cTerrainGeometryData, mHeight) == 0x188, "height");
static_assert(offsetof(cTerrainGeometryData, mScale) == 0x18c, "scale");
static_assert(offsetof(cTerrainGeometryData, mVertexRect) == 0x1a4, "vertex rectangle");
static_assert(offsetof(cTerrainGeometryData, mPaintSubdivisions) == 0x1b4, "paint subdivisions");
static_assert(offsetof(cTerrainGeometryData, mPaintHalf) == 0x1b8, "paint half");
static_assert(offsetof(cTerrainGeometryData, mService) == 0x1c0, "service");
static_assert(offsetof(cTerrainGeometryData, mPainter) == 0x1c4, "painter");

namespace {

using nGZCompGeom::cITriangleSetShape;
using Vec3 = nGZCompGeom::Vec3;

// The counted assignment the original inlines: the new one counted, stored, then the old one released.
template <typename T> void Assign(T *&member, T *value)
{
    if (value == member) return;
    if (value) value->AddRef();
    T *old = member;
    member = value;
    if (old) old->Release();
}

// The member nulled first, then the old one released.
template <typename T> void Drop(T *&member)
{
    if (!member) return;
    T *old = member;
    member = nullptr;
    old->Release();
}

// The image's flat normal.
Vec3 FlatNormal() { return Vec3{ts2_rva_100cee0[0], ts2_rva_100cee0[1], ts2_rva_100cee0[2]}; }

// The image's floor (the magic-number conversion): round v - 0.5 to even by adding 1.5 * 2^23, then step up when v is
// itself the next integer.
int32_t FloorToInt(float v)
{
    const float shifted = (v - 0.5f) + 12582912.0f;
    int32_t i = static_cast<int32_t>(std::bit_cast<uint32_t>(shifted) - 0x4b400000u);
    if (static_cast<float>(i + 1) == v) ++i;
    return i;
}

// v scaled to unit length; the image sums the squares y, x, z and takes the root in double.
Vec3 Normalized(const Vec3 &v)
{
    const float squared = v.y * v.y + v.x * v.x + v.z * v.z;
    const float inverse = 1.0f / static_cast<float>(std::sqrt(static_cast<double>(squared)));
    return Vec3{v.x * inverse, v.y * inverse, v.z * inverse};
}

void Accumulate(Vec3 &sum, const Vec3 &v)
{
    sum.x += v.x;
    sum.y += v.y;
    sum.z += v.z;
}

float Lerp(float a, float b, float t) { return (b - a) * t + a; }

} // namespace

nGZCompGeom::TriangleSet *cTerrainGeometryData::TriangleSetOf(cITriangleSetShape *shape)
{
    return reinterpret_cast<nGZCompGeom::TriangleSet *>(shape->GetTriangleSet());
}

// 0x3b2000 (ret 0): everything empty, the generator seeded from the clock, collision on.
cTerrainGeometryData::cTerrainGeometryData() { mRandom.mRandom.ConstructAt(0xffffffff, 0x3b20d4); }

// 0x3b2400 (deleting 0x3b2650): Clear, which lets every reference go, then the members.
cTerrainGeometryData::~cTerrainGeometryData() { Clear(); }

// 0x3b4330 (ret 8): the effect map's face, else cRZUnknown's answers.
bool cTerrainGeometryData::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid == cITSEffectMap::kIid) {
        *out = static_cast<cITSEffectMap *>(this);
        AddRef();
        return true;
    }
    return cRZUnknown::QueryInterface(riid, out);
}

// 0x3b2680 (__cdecl).
void cTerrainGeometryData::GrowRect(Rect *rect, int32_t x, int32_t y)
{
    if (x < rect->xmin) rect->xmin = x;
    if (rect->xmax < x) rect->xmax = x;
    if (y < rect->ymin) rect->ymin = y;
    if (rect->ymax < y) rect->ymax = y;
}

// 0x3b26b0 (ret 8): a new empty subset at the end of its kind, indexed by name.
void cTerrainGeometryData::AddSubset(int32_t kind, const char *name)
{
    const uint32_t index = static_cast<uint32_t>(mSubsets[kind].size());
    mSubsetIndex[kind][std::string(name)] = index;
    cSubset *const subset = new cSubset;
    subset->AddRef();
    subset->mName.value.mString.assign(name);
    mSubsets[kind].push_back(subset);
    subset->AddRef();
    mSubsetsChanged[kind] = 1;
    subset->Release();
}

// 0x3b55f0 (ret 8).
uint16_t cTerrainGeometryData::FindOrAddSubset(int32_t kind, const char *name)
{
    const auto found = mSubsetIndex[kind].find(std::string(name));
    if (found != mSubsetIndex[kind].end()) return static_cast<uint16_t>(found->second);
    const uint16_t index = static_cast<uint16_t>(mSubsets[kind].size());
    AddSubset(kind, name);
    return index;
}

// 0x3b2a20 (ret 8): the triangle appended unless the subset has it.
void cTerrainGeometryData::AddTriangleToSubset(cSubset *subset, const TriangleCoord *coord)
{
    const uint32_t triangle = TriangleNumber(*coord);
    std::vector<uint32_t> &triangles = subset->mTriangles;
    if (std::find(triangles.begin(), triangles.end(), triangle) == triangles.end()) triangles.push_back(triangle);
}

// 0x3b4d60 (ret 8).
void cTerrainGeometryData::RemoveTriangleFromSubset(cSubset *subset, uint32_t triangle)
{
    std::vector<uint32_t> &triangles = subset->mTriangles;
    const auto found = std::find(triangles.begin(), triangles.end(), triangle);
    if (found != triangles.end()) triangles.erase(found);
}

// 0x3b2970 (ret 8).
void cTerrainGeometryData::SetBaseSubset(uint16_t subset, const TriangleCoord *coord)
{
    AddTriangleToSubset(mSubsets[kBaseKind][subset], coord);
    mTriangleSubset[TriangleNumber(*coord)] = subset;
    mSubsetsChanged[kBaseKind] = 1;
}

// 0x3b29c0 (ret 8).
void cTerrainGeometryData::AddLayerSubset(uint16_t subset, const TriangleCoord *coord)
{
    AddTriangleToSubset(mSubsets[kLayerKind][subset], coord);
    mLayerSubsets.insert({TriangleNumber(*coord), subset});
    mSubsetsChanged[kLayerKind] = 1;
}

// 0x3b4c30 (ret 8).
void cTerrainGeometryData::RemoveBaseSubset(uint16_t subset, const TriangleCoord *coord)
{
    const uint32_t triangle = TriangleNumber(*coord);
    RemoveTriangleFromSubset(mSubsets[kBaseKind][subset], triangle);
    mTriangleSubset[triangle] = kNoSubset;
    mSubsetsChanged[kBaseKind] = 1;
}

// 0x3b4c80 (ret 8): out of the subset, and the triangle's first matching layer entry dropped.
void cTerrainGeometryData::RemoveLayerSubset(uint16_t subset, const TriangleCoord *coord)
{
    const uint32_t triangle = TriangleNumber(*coord);
    RemoveTriangleFromSubset(mSubsets[kLayerKind][subset], triangle);
    mSubsetsChanged[kLayerKind] = 1;
    const auto range = mLayerSubsets.equal_range(triangle);
    for (auto it = range.first; it != range.second; ++it) {
        if (it->second == subset) {
            mLayerSubsets.erase(it);
            break;
        }
    }
}

// 0x3b31d0 (ret 4).
uint16_t cTerrainGeometryData::GetBaseSubset(const TriangleCoord *coord)
{
    return mTriangleSubset[TriangleNumber(*coord)];
}

// 0x3b3200 (ret 8).
void cTerrainGeometryData::GetLayerSubsets(const TriangleCoord *coord, std::vector<uint16_t> *out)
{
    out->clear();
    const auto range = mLayerSubsets.equal_range(TriangleNumber(*coord));
    for (auto it = range.first; it != range.second; ++it) out->push_back(static_cast<uint16_t>(it->second));
}

// 0x3b5030 (ret 8).
void cTerrainGeometryData::SetBaseSubsetByName(const TriangleCoord *coord, const char *name)
{
    const uint16_t subset = FindOrAddSubset(kBaseKind, name);
    const uint16_t current = GetBaseSubset(coord);
    if (current == subset) return;
    if (current != kNoSubset) RemoveBaseSubset(current, coord);
    SetBaseSubset(subset, coord);
}

// 0x3b53e0 (ret 8): the triangle's layer subsets made exactly the named ones.
void cTerrainGeometryData::SetLayerSubsetsByNames(const TriangleCoord *coord, const std::vector<cRZString> *names)
{
    std::vector<uint16_t> wanted;
    for (const cRZString &name : *names) wanted.push_back(FindOrAddSubset(kLayerKind, name.ToChar()));
    std::vector<uint16_t> existing;
    GetLayerSubsets(coord, &existing);
    for (uint16_t subset : wanted)
        if (std::find(existing.begin(), existing.end(), subset) == existing.end()) AddLayerSubset(subset, coord);
    for (uint16_t subset : existing)
        if (std::find(wanted.begin(), wanted.end(), subset) == wanted.end()) RemoveLayerSubset(subset, coord);
    mSubsetsChanged[kLayerKind] = 1;
}

// 0x3b4da0 (ret 4).
void cTerrainGeometryData::ClearTriangleSubsets(const TriangleCoord *coord)
{
    const uint16_t base = GetBaseSubset(coord);
    if (base != kNoSubset) RemoveBaseSubset(base, coord);
    std::vector<uint16_t> layers;
    GetLayerSubsets(coord, &layers);
    for (uint16_t subset : layers) RemoveLayerSubset(subset, coord);
}

// 0x3b3cf0 (ret 4).
void cTerrainGeometryData::ClearSubsetsChanged(int32_t kind) { mSubsetsChanged[kind] = 0; }

// 0x3b35e0 (ret 4).
void cTerrainGeometryData::MarkTriangle(const TriangleCoord *coord)
{
    mTriangleFlags[TriangleNumber(*coord)] |= kMarked;
}

// 0x3b5580 (ret 4).
void cTerrainGeometryData::UnmarkTriangle(const TriangleCoord *coord)
{
    mTriangleFlags[TriangleNumber(*coord)] &= static_cast<uint8_t>(~kMarked);
}

// 0x3b4e70: back to empty; the references let go, the shape first.
void cTerrainGeometryData::Clear()
{
    mPositions.clear();
    mNormals.clear();
    mTexCoords.clear();
    for (int32_t kind = 0; kind < kKinds; ++kind) {
        mSubsetsChanged[kind] = 0;
        for (cSubset *subset : mSubsets[kind])
            if (subset) subset->Release();
        mSubsets[kind].clear();
        mSubsetIndex[kind].clear();
    }
    mTriangleSubset.clear();
    mLayerSubsets.clear();
    mTriangleNormals.clear();
    mTriangleFlags.clear();
    mCliffsDirty = 0;
    mChangedTriangles.clear();
    mCollisionEnabled = 1;
    Drop(mShape);
    Drop(mTerrain);
    Drop(mPainter);
    Drop(mService);
}

// 0x3b3850 (ret 0xc): a flat width x height grid for `terrain`, one world unit per tile.
void cTerrainGeometryData::Setup(cIGZUnknown *terrain, uint32_t width, uint32_t height)
{
    Clear();
    ScopedRef world;
    AcquireWorldDBRef(&world);
    Assign(mService, static_cast<cIGZUnknown *>(world.mObject));
    Assign(mPainter,
           As<cIGZUnknown>(As<ifaces::PlacementService>(mService)->GetTerrainPainter()));
    mPaintSubdivisions = As<ifaces::TerrainPainter>(mPainter)->GetSubdivisions();
    mPaintHalf = mPaintSubdivisions >> 1;
    Assign(mTerrain, terrain);

    mWidth = width;
    mHeight = height;
    mBounds = Rect{0, 0, static_cast<int32_t>(width) - 1, static_cast<int32_t>(height) - 1};
    mVertexRect = Rect{0, 0, static_cast<int32_t>(width), static_cast<int32_t>(height)};
    mScale = 1.0f;
    mStride = static_cast<int32_t>(height * 2 + 2);
    FillCornerTables();

    const uint32_t vertices = (width + 1) * mStride;
    mPositions.resize(vertices);
    mNormals.resize(vertices);
    mTexCoords.resize(vertices);
    mTriangleSubset.resize(width * height * 4, kNoSubset);

    uint32_t index = 0;
    for (uint32_t x = 0; x <= width; ++x) {
        for (uint32_t y = 0; y <= height; ++y, index += 2) {
            const float fx = static_cast<float>(x) * mScale;
            const float fy = static_cast<float>(y) * mScale;
            const Vec3 corner{fx, fy, 0.0f};
            InitVertex(index, &corner);
            const Vec3 centre{fx + 0.5f, fy + 0.5f, 0.0f};
            InitVertex(index + 1, &centre);
        }
    }

    void *shape = nullptr;
    GZCOM()->GetClassObject(cITriangleSetShape::kClassId, cITriangleSetShape::kClassId, &shape);
    mShape = static_cast<cITriangleSetShape *>(shape);
    BuildCollision();

    const Vec3 up = FlatNormal();
    mTriangleNormals.resize(width * height * 4);
    uint32_t triangle = 0;
    for (uint32_t x = 0; x < width; ++x)
        for (uint32_t y = 0; y < height; ++y)
            for (uint32_t k = 0; k < 4; ++k) mTriangleNormals[triangle++] = up;
    mTriangleFlags.resize(width * height * 4, 0);
    mSkipPaint = 1;
    mCliffsDirty = 1;
    world.ReleaseObject();
}

// 0x3b37e0 (ret 8): straight up, textured by its position.
void cTerrainGeometryData::InitVertex(uint32_t index, const Vec3 *position)
{
    mPositions[index] = *position;
    mNormals[index] = FlatNormal();
    mTexCoords[index] = Vec2{position->x, position->y};
}

// 0x3b2fa0: each quarter's corners are one grid corner, the centre and the next grid corner.
void cTerrainGeometryData::FillCornerTables()
{
    const int32_t s = mStride;
    const int32_t table[12] = {0, 1, 2, 2, 1, s + 2, s + 2, 1, s, s, 1, 0};
    constexpr float xs[12] = {0.0f, 0.5f, 0.0f, 0.0f, 0.5f, 1.0f, 1.0f, 0.5f, 1.0f, 1.0f, 0.5f, 0.0f};
    constexpr float ys[12] = {0.0f, 0.5f, 1.0f, 1.0f, 0.5f, 1.0f, 1.0f, 0.5f, 0.0f, 0.0f, 0.5f, 0.0f};
    std::copy_n(table, 12, mCornerTable);
    std::copy_n(xs, 12, mCornerX);
    std::copy_n(ys, 12, mCornerY);
}

// 0x3b3d00 (ret 8).
int32_t cTerrainGeometryData::CornerIndex(const TriangleCoord *coord, int32_t corner)
{
    return mCornerTable[corner + coord->k * 3] + static_cast<int32_t>(coord->y) * 2 +
           mStride * static_cast<int32_t>(coord->x);
}

// 0x3b2cc0 (ret 8).
int32_t cTerrainGeometryData::CentreIndex(int32_t x, int32_t y) { return y * 2 + 1 + mStride * x; }

// 0x3b3610: the whole grid put into the collision mesh.
void cTerrainGeometryData::BuildCollision()
{
    nGZCompGeom::TriangleSet *const set = TriangleSetOf(mShape);
    set->Resize(static_cast<uint32_t>(mPositions.size()), mHeight * mWidth * 4);
    for (uint32_t i = 0; i < mPositions.size(); ++i) {
        const Vec3 &p = mPositions[i];
        const Vec3 vertex{p.x + 0.0f, p.y + 0.0f, p.z + 0.0f};
        set->SetVertex(static_cast<uint16_t>(i), &vertex);
    }
    int32_t triangle = 0;
    for (uint32_t x = 0; x < mWidth; ++x) {
        for (uint32_t y = 0; y < mHeight; ++y) {
            for (uint32_t k = 0; k < 4; ++k) {
                const TriangleCoord coord{x, y, k};
                set->SetTriangle(triangle++, static_cast<uint16_t>(CornerIndex(&coord, 0)),
                                 static_cast<uint16_t>(CornerIndex(&coord, 1)),
                                 static_cast<uint16_t>(CornerIndex(&coord, 2)));
            }
        }
    }
    ResetCollision();
}

// 0x3b3110: the next UpdateCollision rebuilds rather than refits.
void cTerrainGeometryData::ResetCollision()
{
    mRebuildCollision = 1;
    mChangedTriangles.clear();
}

// 0x3b5710: the mesh's tree brought up to date, and the terrain's bound taken from it.
void cTerrainGeometryData::UpdateCollision()
{
    if (mCollisionEnabled) {
        if (mRebuildCollision) {
            TriangleSetOf(mShape)->Build();
            mRebuildCollision = 0;
        } else if (!mChangedTriangles.empty()) {
            TriangleSetOf(mShape)->Refit(0);
            mChangedTriangles.clear();
        }
    }
    nGZCompGeom::BoundBox box;
    // The mesh is a bound as well (slot 39); cITriangleSetShape names only what its container calls.
    mBound = *As<nGZCompGeom::cIBound>(mShape)->GetBoundBox(&box);
}

// 0x3b53d0 (ret 4).
void cTerrainGeometryData::SetCollisionEnabled(bool enabled) { mCollisionEnabled = enabled; }

// 0x3b5360 (ret 8).
void cTerrainGeometryData::SetVertexZ(uint32_t index, float z)
{
    mPositions[index].z = z;
    const Vec3 &p = mPositions[index];
    const Vec3 vertex{p.x + 0.0f, p.y + 0.0f, p.z + 0.0f};
    TriangleSetOf(mShape)->SetVertex(static_cast<uint16_t>(index), &vertex);
}

// 0x3b2a80 (ret 8): a tile's centre sits at its corners' mean height.
void cTerrainGeometryData::UpdateCentreHeight(uint32_t x, uint32_t y)
{
    const uint32_t i0 = mStride * x + y * 2;
    const uint32_t i1 = mStride * (x + 1) + y * 2;
    const float height = (mPositions[i0].z + 0.0f + mPositions[i0 + 2].z + mPositions[i1 + 2].z + mPositions[i1].z) *
                         0.25f;
    SetVertexZ(CentreIndex(x, y), height);
}

// 0x3b2b00 (ret 4).
void cTerrainGeometryData::ComputeTriangleNormal(const TriangleCoord *coord)
{
    const Vec3 &v0 = mPositions[CornerIndex(coord, 0)];
    const Vec3 &v1 = mPositions[CornerIndex(coord, 1)];
    const Vec3 &v2 = mPositions[CornerIndex(coord, 2)];
    const Vec3 e1{v1.x - v0.x, v1.y - v0.y, v1.z - v0.z};
    const Vec3 e2{v2.x - v0.x, v2.y - v0.y, v2.z - v0.z};
    const Vec3 cross{e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z, e1.x * e2.y - e1.y * e2.x};
    mTriangleNormals[TriangleNumber(*coord)] = Normalized(cross);
}

// 0x3b4900 (ret 8): the centre's normal is its four triangles' mean direction.
void cTerrainGeometryData::ComputeCentreNormal(uint32_t x, uint32_t y)
{
    Vec3 sum{0.0f, 0.0f, 0.0f};
    for (uint32_t k = 0; k < 4; ++k) Accumulate(sum, mTriangleNormals[TriangleNumber({x, y, k})]);
    mNormals[CentreIndex(x, y)] = Normalized(sum);
}

// 0x3b4a00 (ret 8): a grid vertex's normal from the triangles around it.
// ORIGINAL-BUG: the tiles at x - 1 contribute the same quarters (k 0 and 1, or 0 and 3) as the tiles at x, though the
// quarters of those tiles that touch the vertex are the opposite ones; kept (it is how the terrain is lit).
void cTerrainGeometryData::ComputeGridNormal(uint32_t x, uint32_t y)
{
    Vec3 sum{0.0f, 0.0f, 0.0f};
    const auto add = [&](uint32_t tileX, uint32_t tileY, uint32_t k) {
        Accumulate(sum, mTriangleNormals[TriangleNumber({tileX, tileY, k})]);
    };
    if (x < mWidth) {
        if (y > 0) {
            add(x, y - 1, 0);
            add(x, y - 1, 1);
        }
        if (y < mHeight) {
            add(x, y, 0);
            add(x, y, 3);
        }
    }
    if (x > 0) {
        if (y > 0) {
            add(x - 1, y - 1, 0);
            add(x - 1, y - 1, 1);
        }
        if (y < mHeight) {
            add(x - 1, y, 0);
            add(x - 1, y, 3);
        }
    }
    mNormals[mStride * x + y * 2] = Normalized(sum);
}

// 0x3b5080 (ret 0xc): moves a grid vertex, with the centres, normals and cliff checks around it. False if it was
// already there.
bool cTerrainGeometryData::SetVertexHeight(uint32_t x, uint32_t y, float z)
{
    const uint32_t index = mStride * x + y * 2;
    if (mPositions[index].z == z) return false;
    if (!mCliffsDirty) {
        mCliffsDirty = 1;
        mDirtyRect = Rect{static_cast<int32_t>(x), static_cast<int32_t>(y), static_cast<int32_t>(x),
                          static_cast<int32_t>(y)};
    } else {
        GrowRect(&mDirtyRect, x, y);
    }
    SetVertexZ(index, z);

    const uint32_t x0 = x ? x - 1 : 0;
    const uint32_t x1 = x >= mWidth ? x - 1 : x;
    const uint32_t y0 = y ? y - 1 : 0;
    const uint32_t y1 = y >= mHeight ? y - 1 : y;
    if (x0 <= x1) {
        for (uint32_t tx = x0; tx <= x1; ++tx)
            for (uint32_t ty = y0; ty <= y1; ++ty) UpdateCentreHeight(tx, ty);
        for (uint32_t tx = x0; tx <= x1; ++tx) {
            for (uint32_t ty = y0; ty <= y1; ++ty) {
                for (uint32_t k = 0; k < 4; ++k) {
                    const TriangleCoord coord{tx, ty, k};
                    ComputeTriangleNormal(&coord);
                    const uint32_t triangle = TriangleNumber(coord);
                    if (!mRebuildCollision) mChangedTriangles.insert(triangle);
                    mTriangleFlags[triangle] |= kCliffCheck;
                }
            }
        }
        for (uint32_t tx = x0; tx <= x1; ++tx)
            for (uint32_t ty = y0; ty <= y1; ++ty) ComputeCentreNormal(tx, ty);
    }
    const uint32_t vx1 = x >= mWidth ? x : x + 1;
    const uint32_t vy1 = y >= mHeight ? y : y + 1;
    for (uint32_t vx = x0; vx <= vx1; ++vx)
        for (uint32_t vy = y0; vy <= vy1; ++vy) ComputeGridNormal(vx, vy);
    return true;
}

// 0x3b58c0 (ret 4).
float cTerrainGeometryData::GetVertexHeight(int32_t index) { return mPositions[index].z; }

// 0x3b3420 (ret 8).
void cTerrainGeometryData::GetVertex(uint32_t index, Vertex *out)
{
    *out = Vertex{mPositions[index], mNormals[index], mTexCoords[index]};
}

// 0x3b3470 (ret 8).
void cTerrainGeometryData::GetPosition(uint32_t index, Vec3 *out) { *out = mPositions[index]; }

// 0x3b3fe0, 0x3b3ff0.
uint32_t cTerrainGeometryData::GetWidth() { return mWidth; }
uint32_t cTerrainGeometryData::GetHeightInTiles() { return mHeight; }

// 0x3b3140 (ret 0x10): the tiles' extent in world units.
void cTerrainGeometryData::GetBounds(float *minX, float *minY, float *maxX, float *maxY)
{
    *minX = static_cast<float>(mBounds.xmin) * mScale;
    *minY = static_cast<float>(mBounds.ymin) * mScale;
    *maxX = static_cast<float>(mBounds.xmax + 1) * mScale;
    *maxY = static_cast<float>(mBounds.ymax + 1) * mScale;
}

// 0x3b4000 (ret 8): whether the point's tile is one of ours (compared unsigned, so negatives are outside).
bool cTerrainGeometryData::Contains(float x, float y)
{
    const uint32_t tx = static_cast<uint32_t>(FloorToInt(x / mScale));
    const uint32_t ty = static_cast<uint32_t>(FloorToInt(y / mScale));
    return static_cast<uint32_t>(mBounds.xmin) <= tx && static_cast<uint32_t>(mBounds.ymin) <= ty &&
           tx <= static_cast<uint32_t>(mBounds.xmax) && ty <= static_cast<uint32_t>(mBounds.ymax);
}

// 0x3b34a0 (ret 8): the grid corners' heights interpolated over the point's tile. No bounds check, as the original: the
// tile's four corners must exist (0 <= x < W and 0 <= y < H in tiles).
float cTerrainGeometryData::GetHeight(float x, float y)
{
    const float gridX = x / mScale;
    const float gridY = y / mScale;
    const int32_t tx = FloorToInt(gridX);
    const int32_t ty = FloorToInt(gridY);
    const float fracX = gridX - static_cast<float>(tx);
    const float fracY = gridY - static_cast<float>(ty);
    const int32_t i0 = mStride * tx + ty * 2;
    const int32_t i1 = (tx + 1) * mStride + ty * 2;
    const float nearZ = Lerp(mPositions[i0].z, mPositions[i1].z, fracX);
    const float farZ = Lerp(mPositions[i0 + 2].z, mPositions[i1 + 2].z, fracX);
    return Lerp(nearZ, farZ, fracY);
}

// 0x3b3d40 (ret 0xc): the corners' normals interpolated the same way, at unit length; the same bounds as GetHeight.
fx::Vector3 *cTerrainGeometryData::GetNormal(fx::Vector3 *normal, float x, float y)
{
    const float gridX = x / mScale;
    const float gridY = y / mScale;
    const int32_t tx = FloorToInt(gridX);
    const int32_t ty = FloorToInt(gridY);
    const float fracX = gridX - static_cast<float>(tx);
    const float fracY = gridY - static_cast<float>(ty);
    const int32_t i0 = mStride * tx + ty * 2;
    const int32_t i1 = (tx + 1) * mStride + ty * 2;
    const auto blend = [&](float Vec3::*axis) {
        const float nearN = Lerp(mNormals[i0].*axis, mNormals[i1].*axis, fracX);
        const float farN = Lerp(mNormals[i0 + 2].*axis, mNormals[i1 + 2].*axis, fracX);
        return Lerp(nearN, farN, fracY);
    };
    const Vec3 unit = Normalized(Vec3{blend(&Vec3::x), blend(&Vec3::y), blend(&Vec3::z)});
    *normal = fx::Vector3{unit.x, unit.y, unit.z};
    return normal;
}

// 0x3b33e0 (ret 0x14): the grid's arrays and steps.
void cTerrainGeometryData::GetGrid(const float **vertices, const float **normals, const float **texcoords,
                                   int32_t *columnStride, int32_t *rowStride)
{
    if (vertices) *vertices = reinterpret_cast<const float *>(mPositions.data());
    // The slot's second out is typed as a word; what it receives is the normals' address.
    if (normals) *normals = reinterpret_cast<const float *>(mNormals.data());
    if (texcoords) *texcoords = reinterpret_cast<const float *>(mTexCoords.data());
    *columnStride = mStride;
    *rowStride = 2;
}

// 0x3b3290 (ret 8): the box of the cells {x0, y0, x1, y1}. The height range starts inverted from the whole terrain's.
void cTerrainGeometryData::GetCellsBound(const int32_t *cells, nGZCompGeom::BoundBox *bound)
{
    float zmin = mBound.max.z;
    float zmax = mBound.min.z;
    for (uint32_t y = cells[1]; y <= static_cast<uint32_t>(cells[3]); ++y) {
        for (uint32_t x = cells[0]; x <= static_cast<uint32_t>(cells[2]); ++x) {
            Vec3 p;
            GetPosition(mStride * x + y * 2, &p);
            zmax = std::max(zmax, p.z);
            zmin = std::min(zmin, p.z);
        }
    }
    bound->min = Vec3{static_cast<float>(cells[0]) * mScale, static_cast<float>(cells[1]) * mScale, zmin};
    bound->max = Vec3{static_cast<float>(cells[2]) * mScale, static_cast<float>(cells[3]) * mScale, zmax};
}

// 0x3b33c0 (ret 4).
void cTerrainGeometryData::GetBound(nGZCompGeom::BoundBox *bound) { *bound = mBound; }

// 0x3b2ce0 (ret 8): for a triangle with a corner steeper than the cliff angle, the plane through the corners' cliff
// weights (0 at the minimum angle to 255 at the maximum) over their tile coordinates, as {a, b, c, d}.
bool cTerrainGeometryData::CliffPlane(const TriangleCoord *coord, float *plane)
{
    const float minCosine = CliffCosineMin();
    const float maxCosine = CliffCosineMax();
    const int32_t base = mStride * static_cast<int32_t>(coord->x) + static_cast<int32_t>(coord->y) * 2;
    float weight[3] = {};
    float xs[3] = {};
    float ys[3] = {};
    bool steep = false;
    for (uint32_t c = 0; c < 3; ++c) {
        const uint32_t entry = coord->k * 3 + c;
        const float up = std::fabs(mNormals[mCornerTable[entry] + base].z);
        if (!(up >= minCosine)) { // unordered counts as steep, as in the original
            steep = true;
            weight[c] = !(maxCosine >= up) ? (minCosine - up) * CliffAlphaScale() : 255.0f;
        }
        xs[c] = static_cast<float>(coord->x) + mCornerX[entry];
        ys[c] = static_cast<float>(coord->y) + mCornerY[entry];
    }
    if (!steep) return false;
    const float a0 = weight[0], a1 = weight[1], a2 = weight[2];
    const float x0 = xs[0], x1 = xs[1], x2 = xs[2];
    const float y0 = ys[0], y1 = ys[1], y2 = ys[2];
    plane[0] = (a1 - a2) * y0 + (a2 - a0) * y1 + (a0 - a1) * y2;
    plane[1] = (x2 - x0) * a1 + (x1 - x2) * a0 + (x0 - x1) * a2;
    plane[2] = (y2 - y0) * x1 + (y1 - y2) * x0 + (y0 - y1) * x2;
    plane[3] = ((y1 * a2 - y2 * a1) * -x0 - (y2 * a0 - y0 * a2) * x1) - (y0 * a1 - y1 * a0) * x2;
    return true;
}

// 0x3b40c0: repaints the cliffs of the triangles whose corners moved, and has the terrain redraw what changed. The
// first pass after Setup only records which are cliffs.
void cTerrainGeometryData::UpdateCliffs()
{
    if (mCliffsDirty) {
        mCliffsDirty = 0;
        // ORIGINAL-BUG: a width or height of 0 puts a high bound below its low one, and the unsigned loops below then
        // run over triangles that do not exist.
        const auto within = [](int32_t v, int32_t low, int32_t high) { return v < low ? low : high < v ? high : v; };
        const uint32_t x0 = within(mDirtyRect.xmin - 1, mBounds.xmin, mBounds.xmax);
        const uint32_t x1 = within(mDirtyRect.xmax + 1, mBounds.xmin, mBounds.xmax);
        const uint32_t y0 = within(mDirtyRect.ymin - 1, mBounds.ymin, mBounds.ymax);
        const uint32_t y1 = within(mDirtyRect.ymax + 1, mBounds.ymin, mBounds.ymax);
        bool painted = false;
        Rect repaint{};
        const auto mark = [&](int32_t x, int32_t y) {
            if (!painted) {
                painted = true;
                repaint = Rect{x, y, x, y};
            } else {
                GrowRect(&repaint, x, y);
            }
        };
        for (uint32_t y = y0; y <= y1; ++y) {
            for (uint32_t x = x0; x <= x1; ++x) {
                for (uint32_t k = 0; k < 4; ++k) {
                    TriangleCoord coord{x, y, k};
                    const uint32_t triangle = TriangleNumber(coord);
                    if (!(mTriangleFlags[triangle] & kCliffCheck)) continue;
                    mTriangleFlags[triangle] &= static_cast<uint8_t>(~kCliffCheck);
                    float plane[4] = {};
                    if (CliffPlane(&coord, plane) && As<cTerrain>(mTerrain)->IsTriangleDry({coord.x, coord.y, coord.k})) {
                        mTriangleFlags[triangle] |= kCliffPainted;
                        if (!mSkipPaint) {
                            As<ifaces::TerrainPainter>(mPainter)->SetCliffTriangle(&coord, plane);
                            mark(x, y);
                        }
                    } else if (mTriangleFlags[triangle] & kCliffPainted) {
                        mTriangleFlags[triangle] &= static_cast<uint8_t>(~kCliffPainted);
                        if (!mSkipPaint) {
                            As<ifaces::TerrainPainter>(mPainter)->ClearCliffTriangle(&coord);
                            mark(x, y);
                        }
                    }
                }
            }
        }
        if (painted) RepaintRect(&repaint);
    }
    mSkipPaint = 0;
}

// 0x3b57c0 (ret 4): the terrain redraws the tiles and their neighbours, in tiles and in paint texels.
void cTerrainGeometryData::RepaintRect(const Rect *tiles)
{
    const Rect grown{tiles->xmin - 1, tiles->ymin - 1, tiles->xmax + 1, tiles->ymax + 1};
    const Rect &whole = mVertexRect;
    if (!(whole.xmin <= grown.xmax && grown.xmin <= whole.xmax && whole.ymin <= grown.ymax &&
          grown.ymin <= whole.ymax))
        return;
    const TerrainTileRect clipped{std::max(grown.xmin, whole.xmin), std::max(grown.ymin, whole.ymin),
                                  std::min(grown.xmax, whole.xmax), std::min(grown.ymax, whole.ymax)};
    const int32_t texels = static_cast<int32_t>(As<ifaces::TerrainPainter>(mPainter)->GetSubdivisions());
    const nTSWorld::TerrainRect scaled{clipped.minX * texels, clipped.minY * texels, clipped.maxX * texels,
                                       clipped.maxY * texels};
    As<nTSSG::cITerrain>(mTerrain)->RedrawRegion(&clipped, &scaled);
}

} // namespace nTSSG
