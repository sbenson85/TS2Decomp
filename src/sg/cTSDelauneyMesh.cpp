// cTSDelauneyMesh: the lot imposter's terrain triangulation and its STL instantiations (src/sg/cTSDelauneyMesh.h;
// lanes 261129m and 261129n, scout lanes A and B in docs/subsystems/scenegraph/ntssg-lot-imposter.md).
#include "sg/cTSDelauneyMesh.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <iterator>
#include <new>

#include "sg/cIndexedMeshBuilder.h"

// ---- Vertex ----

bool cTSDelauneyMesh::Vertex::operator<(const Vertex &other) const
{
    if (x < other.x) return true;
    if (other.x < x) return false;
    return y < other.y;
}

int32_t cTSDelauneyMesh::Vertex::Quadrant() const
{
    if (x > 0.0f) return y < 0.0f ? 4 : 1;
    if (x < 0.0f) return y > 0.0f ? 2 : 3; // an unordered y counts as not above: 3
    if (y > 0.0f) return 2;
    if (y < 0.0f) return 4;
    return 0;
}

int32_t cTSDelauneyMesh::Vertex::CompareAngle(const Vertex &other) const
{
    const int32_t quadrant = Quadrant(), otherQuadrant = other.Quadrant();
    if (quadrant != otherQuadrant) return quadrant - otherQuadrant;
    const float cross = x * other.y - other.x * y;
    if (cross > 0.0f) return -1;
    if (cross < 0.0f) return 1;
    const float ax = std::fabs(x), bx = std::fabs(other.x);
    if (bx > ax) return -1;
    return ax > bx ? 1 : 0;
}

int32_t cTSDelauneyMesh::Vertex::CompareAngleAbout(const Vertex &other, const Vertex &centre) const
{
    const Vertex from = *this - centre, to = other - centre;
    return from.CompareAngle(to);
}

// ---- Triangle ----

cTSDelauneyMesh::Triangle::Triangle(int32_t a, int32_t b, int32_t c)
    : mVertex{a, b, c}, mRadiusSquared(0.0f)
{
}

cTSDelauneyMesh::Triangle *cTSDelauneyMesh::Triangle::Construct(int32_t a, int32_t b, int32_t c)
{
    return new (this) Triangle(a, b, c);
}

bool cTSDelauneyMesh::Triangle::Encloses(const Vertex &p) const
{
    const float dx = p.x - mCentreX, dy = p.y - mCentreY;
    return mRadiusSquared > dy * dy + dx * dx;
}

int32_t cTSDelauneyMesh::Triangle::LargestVertex() const
{
    return std::max(mVertex[0], std::max(mVertex[1], mVertex[2]));
}

// ---- the point set ----

std::_Tree_find_result<cTSDelauneyMesh::VertexSet::NodePtr> cTSDelauneyMesh::VertexSet::FindLowerBound(
    const Vertex &key) const
{
    return _Find_lower_bound(key);
}

std::_Tree_find_hint_result<cTSDelauneyMesh::VertexSet::NodePtr> cTSDelauneyMesh::VertexSet::FindHint(
    NodePtr hint, const Vertex &key) const
{
    return _Find_hint(hint, key);
}

// ---- the counted copies and assigns ----

cTSDelauneyMesh::Vertex *__cdecl cTSDelauneyMesh::CopyVertices(VertexSet::const_iterator first, size_t count,
                                                               Vertex *dest, std::allocator<Vertex> &allocator)
{
    return std::_Uninitialized_copy_n(first, count, dest, allocator);
}

int32_t *__cdecl cTSDelauneyMesh::CopyIndices(IndexSet::const_iterator first, size_t count, int32_t *dest,
                                              std::allocator<int32_t> &allocator)
{
    return std::_Uninitialized_copy_n(first, count, dest, allocator);
}

void cTSDelauneyMesh::VertexArray::AssignCounted(VertexSet::const_iterator first, size_t count)
{
    assign(first, std::next(first, static_cast<ptrdiff_t>(count)));
}

void cTSDelauneyMesh::IndexArray::AssignCounted(IndexSet::const_iterator first, size_t count)
{
    assign(first, std::next(first, static_cast<ptrdiff_t>(count)));
}

void cTSDelauneyMesh::TriangleList::PushBack(const Triangle &triangle)
{
    push_back(triangle);
}

// ---- the angular sort ----

bool cTSDelauneyMesh::AngleLess::operator()(int32_t a, int32_t b) const
{
    const Vertex &pb = mPoints->at(static_cast<size_t>(b));
    const Vertex &pa = mPoints->at(static_cast<size_t>(a));
    return pa.CompareAngleAbout(pb, mCentre) < 0;
}

bool cTSDelauneyMesh::AngleLessRef::operator()(const int32_t &a, const int32_t &b) const
{
    return (*mLess)(a, b);
}

void __cdecl cTSDelauneyMesh::SortUnchecked(int32_t *first, int32_t *last, ptrdiff_t ideal, AngleLessRef pred)
{
    std::_Sort_unchecked(first, last, ideal, pred);
}

std::pair<int32_t *, int32_t *> __cdecl cTSDelauneyMesh::PartitionByMedianGuess(int32_t *first, int32_t *last,
                                                                                AngleLessRef pred)
{
    return std::_Partition_by_median_guess_unchecked(first, last, pred);
}

void __cdecl cTSDelauneyMesh::GuessMedian(int32_t *first, int32_t *mid, int32_t *last, AngleLessRef pred)
{
    std::_Guess_median_unchecked(first, mid, last, pred);
}

void __cdecl cTSDelauneyMesh::PopHeapHoleByIndex(int32_t *first, ptrdiff_t hole, ptrdiff_t bottom, int32_t &&value,
                                                 AngleLessRef pred)
{
    std::_Pop_heap_hole_by_index(first, hole, bottom, std::move(value), pred);
}

void __cdecl cTSDelauneyMesh::MakeHeap(int32_t *first, int32_t *last, AngleLessRef pred)
{
    std::_Make_heap_unchecked(first, last, pred);
}

// ---- the mesh ----

namespace {

constexpr float kBoundsMargin = 10.0f;      // 0xda8658: the super triangle's clearance around the bounds
constexpr double kDegenerate = 0.0001;      // 0xdbdf40: |4 * cross| below it counts as collinear
constexpr double kHalf = 0.5;               // 0xda1870
constexpr float kOne = 1.0f;                // 0xd9c698
constexpr float kUp[3] = {0.0f, 0.0f, 1.0f}; // Emit's normal for every vertex

} // namespace

cTSDelauneyMesh::cTSDelauneyMesh()
{
    mBounds.min = {FLT_MAX, FLT_MAX, FLT_MAX};
    mBounds.max = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
    ResetUvSets();
}

cTSDelauneyMesh::~cTSDelauneyMesh() = default;

void cTSDelauneyMesh::ResetUvSets()
{
    for (int32_t set = 0; set < kUvSets; ++set) {
        mUvScale[set][0] = 1.0f;
        mUvScale[set][1] = 1.0f;
    }
    for (int32_t set = 0; set < kUvSets; ++set) {
        mUvOffset[set][0] = 0.0f;
        mUvOffset[set][1] = 0.0f;
    }
}

int32_t cTSDelauneyMesh::VertexCount() const
{
    if (mVertices.empty()) return static_cast<int32_t>(mPoints.size());
    return static_cast<int32_t>(mVertices.size());
}

void cTSDelauneyMesh::AddPoint(const Vertex &point)
{
    if (mTriangulated) {
        const auto hint = mPoints.end();
        for (const Vertex &vertex : mVertices) mPoints.insert(hint, vertex);
        mVertices.clear();
    }
    mPoints.insert(point);
    mBounds.Extend({point.x, point.y, point.z});
    mTriangulated = false;
}

void cTSDelauneyMesh::SetUv(int32_t set, const float *scale, const float *offset)
{
    if (set < 0 || set >= kUvSets) set = 0;
    mUvScale[set][0] = scale[0];
    mUvScale[set][1] = scale[1];
    mUvOffset[set][0] = offset[0];
    mUvOffset[set][1] = offset[1];
}

bool cTSDelauneyMesh::Circumcircle(Triangle *triangle) const
{
    if (triangle->mVertex[0] == -1) return false;
    const Vertex *points = mVertices.data();
    const Vertex &a = points[triangle->mVertex[0]];
    const Vertex &b = points[triangle->mVertex[1]];
    const Vertex &c = points[triangle->mVertex[2]];
    const float acY = c.y - a.y, acX = c.x - a.x;
    const float abY = b.y - a.y, abX = b.x - a.x;
    const float det = (acY * abX - acX * abY) * 4.0f;
    float centreX, centreY, dx, dy;
    if (kDegenerate > static_cast<double>(std::fabs(det))) {
        // (Nearly) collinear: the circle through the leftmost and rightmost vertices (by x; ties keep the earlier).
        const Vertex *lo = &a, *hi = &a;
        if (lo->x > b.x) lo = &b;
        if (b.x > hi->x) hi = &b;
        if (lo->x > c.x) lo = &c;
        if (c.x > hi->x) hi = &c;
        centreX = static_cast<float>(static_cast<double>(hi->x + lo->x) * kHalf);
        centreY = static_cast<float>(static_cast<double>(lo->y + hi->y) * kHalf);
        dx = lo->x - centreX;
        dy = lo->y - centreY;
    } else {
        const float inverse = 1.0f / det;
        const float ac = (c.y + a.y) * acY + (c.x + a.x) * acX;
        const float ab = (a.y + b.y) * abY + (a.x + b.x) * abX;
        const float x = ab * acY - ac * abY;
        centreX = (x + x) * inverse;
        const float y = ac * abX - ab * acX;
        centreY = (y + y) * inverse;
        dy = a.y - centreY;
        dx = a.x - centreX;
    }
    triangle->mCentreX = centreX;
    triangle->mCentreY = centreY;
    triangle->mRadiusSquared = dy * dy + dx * dx;
    return true;
}

void cTSDelauneyMesh::SuperTriangle()
{
    const int32_t first = VertexCount();
    const float loX = mBounds.min.x - kBoundsMargin, loY = mBounds.min.y - kBoundsMargin;
    const float hiX = mBounds.max.x + kBoundsMargin, hiY = mBounds.max.y + kBoundsMargin;
    mVertices.push_back({loX - 7.0f, loY - 9.0f, 0.0f});
    mVertices.push_back({(hiX + hiX) - loX + 13.0f, loY, 0.0f});
    mVertices.push_back({loX, (hiY + hiY) - loY + 17.0f, 0.0f});
    Triangle triangle(first, first + 1, first + 2);
    Circumcircle(&triangle);
    mTriangles.PushBack(triangle);
}

bool cTSDelauneyMesh::Insert(int32_t index)
{
    const Vertex point = mVertices.data()[index];
    // The hole's vertices. (The game's set is the one body it folded for every 4-byte key, ordering them unsigned;
    // indices are never negative, so the signed order here is the same.)
    IndexSet hole;
    for (auto it = mTriangles.begin(); it != mTriangles.end();) {
        if (it->Encloses(point)) {
            hole.insert(it->mVertex[0]);
            hole.insert(it->mVertex[1]);
            hole.insert(it->mVertex[2]);
            it = mTriangles.erase(it);
        } else {
            ++it;
        }
    }
    IndexArray ring;
    ring.AssignCounted(hole.begin(), hole.size());
    const AngleLess less{&mVertices, {point.x, point.y, 0.0f}};
    std::sort(ring.begin(), ring.end(), AngleLessRef{&less});
    const int32_t count = static_cast<int32_t>(ring.size());
    for (int32_t k = 0; k < count; ++k) {
        Triangle triangle(index, ring[k], k == count - 1 ? ring[0] : ring[k + 1]);
        Circumcircle(&triangle);
        mTriangles.PushBack(triangle);
    }
    return true;
}

void cTSDelauneyMesh::Triangulate()
{
    if (mTriangulated || mPoints.empty()) return;
    try {
        mVertices.clear();
        mVertices.AssignCounted(mPoints.begin(), mPoints.size());
        mPoints.clear();
        const int32_t count = VertexCount();
        SuperTriangle();
        for (uint32_t i = 0; i < static_cast<uint32_t>(count); ++i) {
            if (!Insert(static_cast<int32_t>(i))) return;
        }
        // Drop every triangle that touches the super triangle, then its vertices.
        const int32_t last = VertexCount() - 4;
        for (auto it = mTriangles.begin(); it != mTriangles.end();) {
            if (it->LargestVertex() > last) it = mTriangles.erase(it);
            else ++it;
        }
        mVertices.erase(mVertices.end() - 3, mVertices.end());
        mTriangulated = true;
    } catch (...) {
    }
}

bool cTSDelauneyMesh::Emit(nGZSceneGraph::cIIndexedMeshBuilder *builder, const char *name, uint32_t kinds,
                           uint32_t options)
{
    if (!mTriangulated) return false;
    builder->Reset(true);
    builder->SetGroupName(name);
    kinds |= 1;
    const bool flip = (options & 1) != 0;
    const bool normals = ((kinds >> 1) & 1) != 0;
    const Vertex *points = mVertices.data();
    float uv[kUvSets][2]; // each set its own buffer
    for (uint32_t i = 0, count = static_cast<uint32_t>(VertexCount()); i != count; ++i) {
        const Vertex &p = points[i];
        builder->AddPosition(&p.x);
        for (int32_t set = 0; set < kUvSets; ++set) {
            if ((kinds & (4u << set)) == 0) continue;
            // ORIGINAL-BUG: v takes the offset's first component too; the second is never read.
            uv[set][0] = mUvScale[set][0] * p.x + mUvOffset[set][0];
            uv[set][1] = mUvScale[set][1] * p.y + mUvOffset[set][0];
            if (flip) uv[set][1] = kOne - uv[set][1];
            builder->AddTexCoord(uv[set], static_cast<uint32_t>(set));
        }
        if (normals) {
            const float up[3] = {kUp[0], kUp[1], kUp[2]}; // the builder gets a stack copy, as the original's does
            builder->AddNormal(up);
        }
    }
    for (Triangle &triangle : mTriangles) {
        builder->MarkUnknown();
        builder->AddIndices(static_cast<uint8_t>(kinds), 3, reinterpret_cast<const uint32_t *>(triangle.mVertex), 0);
        builder->CommitGroup();
    }
    builder->Finish();
    return true;
}

// ---- the hooks ----

cTSDelauneyMesh *__fastcall cTSDelauneyMeshAdapters::Construct(cTSDelauneyMesh *memory, void *)
{
    return new (memory) cTSDelauneyMesh;
}

void __fastcall cTSDelauneyMeshAdapters::Destruct(cTSDelauneyMesh *self, void *) { self->cTSDelauneyMesh::~cTSDelauneyMesh(); }

// 0xb54680 (slot 0)
cTSDelauneyMesh *__fastcall cTSDelauneyMeshAdapters::DeletingDestructor(cTSDelauneyMesh *self, void *, uint32_t flags)
{
    self->cTSDelauneyMesh::~cTSDelauneyMesh();
    if (flags & 1) ::operator delete(self, cTSDelauneyMesh::kSize);
    return self;
}
