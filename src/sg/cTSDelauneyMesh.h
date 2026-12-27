#pragma once
#include <cstddef>
#include <cstdint>
#include <list>
#include <memory>
#include <set>
#include <utility>
#include <vector>

#include "compgeom/CompGeom.h" // nGZCompGeom::BoundBox

namespace nGZSceneGraph {
class cIIndexedMeshBuilder;
}

// cTSDelauneyMesh (0x7c bytes, vtable 0xe86084, one virtual slot: the deleting destructor 0xb54680): a 2D Delaunay
// triangulation of the lot imposter's terrain points (cLotImposterManager::BuildTerrainMesh, its only user, builds
// one on the stack). Points go into a set ordered by x then y (AddPoint 0xb546a0); Triangulate 0xb54d10 copies the set
// into the vertex array and inserts the points one at a time into a triangle list (Bowyer-Watson: the triangles whose
// circumcircle holds the new point are removed and the hole's vertices, sorted by angle around the point, fanned from
// it); Emit 0xb55570 writes the vertices, up to four planar uv sets (SetUv 0xb55530) and the triangles to an indexed
// mesh builder.
//
// The class's parts and the STL instantiations the game compiled for it are lane 261129m's (scout lane A); the
// constructor, destructor and the triangulation itself lane 261129n's (lane B). The STL pieces (the angular sort, the
// set searches, the counted assigns, the list append) are game functions built from MSVC's templates with the
// whole-program optimiser; each is written here through the toolchain's same templates (as
// src/std/NameValueTableSort.cpp does), which the differential tests compare against the original.
class cTSDelauneyMesh {
public:
    static constexpr uint32_t kSize = 0x7c;
    static constexpr int32_t kUvSets = 4;

    // 0xb544f0 (__thiscall): empty; the bounds inverted (FLT_MAX / -FLT_MAX) and the uv sets reset.
    cTSDelauneyMesh();
    // Slot 0 (deleting 0xb54680), 0xb545f0: the members in reverse.
    virtual ~cTSDelauneyMesh();

    // A point (nGZNumerics' 3-vector shape; only x and y take part in the triangulation).
    struct Vertex {
        float x, y, z;

        // 0xb54650 (__thiscall, ret 4): the point set's order, x first, then y (z never compared). Plain float
        // compares: equal (or unordered) x falls through to y.
        bool operator<(const Vertex &other) const;
        Vertex operator-(const Vertex &other) const { return {x - other.x, y - other.y, z - other.z}; }
        // 0xb55430 (__thiscall): the quadrant of (x, y), 1 to 4 counter-clockwise from +x; the positive x axis is in 1,
        // the positive y axis in 2, the negative x axis in 3, the negative y axis in 4, the origin 0.
        int32_t Quadrant() const;
        // 0xb54f80 (__thiscall, ret 4): the angular order of two directions: the quadrant difference, then within a
        // quadrant -1 when `other` is counter-clockwise of this one (the cross product's sign), and for parallel
        // directions the nearer to the y axis (smaller |x|) first: -1, 0 or 1.
        int32_t CompareAngle(const Vertex &other) const;
        // 0xb54ec0 (__thiscall, ret 8): CompareAngle of this point and `other` as seen from `centre`.
        int32_t CompareAngleAbout(const Vertex &other, const Vertex &centre) const;
    };
    static_assert(sizeof(Vertex) == 12);

    // A triangle of the list: three vertex indices, then its circumcircle (centre x, y and squared radius; computed by
    // Circumcircle 0xb55000).
    struct Triangle {
        int32_t mVertex[3];
        float mCentreX, mCentreY;
        float mRadiusSquared;

        // 0xb545d0 (__thiscall, ret 0xc): the indices set and the radius zeroed; the centre is left as it was.
        Triangle(int32_t a, int32_t b, int32_t c);
        // The constructor in place (what the hook installs at 0xb545d0); returns this.
        Triangle *Construct(int32_t a, int32_t b, int32_t c);
        // 0xb54e80 (__thiscall, ret 4): `p` lies strictly inside the circumcircle (by x and y).
        bool Encloses(const Vertex &p) const;
        // 0xb55410 (__thiscall): the largest of the three indices (signed).
        int32_t LargestVertex() const;
    };
    static_assert(sizeof(Triangle) == 24);

    // The points before triangulation (std::set<Vertex>, ordered by Vertex::operator<).
    class VertexSet : public std::set<Vertex> {
    public:
        using NodePtr = std::_Tree_node<Vertex, void *> *;
        // 0xb53840 (__thiscall, ret 8, the result through a hidden pointer): _Tree::_Find_lower_bound, where `key`
        // would go and the first element not less than it.
        std::_Tree_find_result<NodePtr> FindLowerBound(const Vertex &key) const;
        // 0xb53620 (__thiscall, ret 0xc, the result through a hidden pointer): _Tree::_Find_hint, where `key` would go
        // next to the node `hint` (unique keys: the bool says it is already there).
        std::_Tree_find_hint_result<NodePtr> FindHint(NodePtr hint, const Vertex &key) const;
    };

    // The vertex array (std::vector<Vertex>).
    class VertexArray : public std::vector<Vertex> {
    public:
        // 0xb53430 (__thiscall, ret 8): vector::_Assign_counted_range from `count` points of the set from `first`.
        void AssignCounted(VertexSet::const_iterator first, size_t count);
    };

    // Vertex indices: the hole's vertices while a point goes in (std::set<int32_t>, then a std::vector<int32_t>).
    using IndexSet = std::set<int32_t>;
    class IndexArray : public std::vector<int32_t> {
    public:
        // 0xb53290 (__thiscall, ret 8): vector::_Assign_counted_range from `count` indices of the set from `first`.
        void AssignCounted(IndexSet::const_iterator first, size_t count);
    };

    // The triangles (std::list<Triangle>).
    class TriangleList : public std::list<Triangle> {
    public:
        // 0xb55800 (__thiscall, ret 4): list::push_back (length_error at 0x7ffffff triangles).
        void PushBack(const Triangle &triangle);
    };

    // The angular order of vertex indices around a centre (Bowyer-Watson's hole, sorted to be fanned): index a before
    // index b when points[a] comes before points[b] by CompareAngleAbout. 16 bytes, so std::sort passes it by address.
    struct AngleLess {
        const std::vector<Vertex> *mPoints;
        Vertex mCentre;
        bool operator()(int32_t a, int32_t b) const;
    };
    // std::_Ref_fn<AngleLess>: what the sort's pieces take (by value).
    struct AngleLessRef {
        const AngleLess *mLess;
        // 0xb53220 (__thiscall, ret 8): the comparator with both indices checked through vector::at (b first).
        bool operator()(const int32_t &a, const int32_t &b) const;
    };
    static_assert(sizeof(AngleLessRef) == 4);

    // The std::sort of the indices with AngleLess (0xb54870 calls it): the MSVC 14.40 introsort's out-of-line pieces,
    // all __cdecl. (The insertion sort, _Med3, _Push_heap_by_index and _Sort_heap are inlined into them.)
    // 0xb54250: _Sort_unchecked(first, last, ideal, pred).
    static void __cdecl SortUnchecked(int32_t *first, int32_t *last, ptrdiff_t ideal, AngleLessRef pred);
    // 0xb53c60: _Partition_by_median_guess_unchecked (the pair through a hidden pointer).
    static std::pair<int32_t *, int32_t *> __cdecl PartitionByMedianGuess(int32_t *first, int32_t *last,
                                                                           AngleLessRef pred);
    // 0xb538a0: _Guess_median_unchecked(first, mid, last, pred) (last is the last element, not past it).
    static void __cdecl GuessMedian(int32_t *first, int32_t *mid, int32_t *last, AngleLessRef pred);
    // 0xb540a0: _Pop_heap_hole_by_index(first, hole, bottom, value, pred).
    static void __cdecl PopHeapHoleByIndex(int32_t *first, ptrdiff_t hole, ptrdiff_t bottom, int32_t &&value,
                                           AngleLessRef pred);
    // 0xb53ac0: _Make_heap_unchecked(first, last, pred).
    static void __cdecl MakeHeap(int32_t *first, int32_t *last, AngleLessRef pred);

    // The counted copies the assigns use (std::_Uninitialized_copy_n from a set range; the allocator unused). __cdecl,
    // returning the end of what was written.
    // 0xb54480: points.
    static Vertex *__cdecl CopyVertices(VertexSet::const_iterator first, size_t count, Vertex *dest,
                                        std::allocator<Vertex> &allocator);
    // 0xb51000: copies the first word of each node's value, which serves this class's set<int32_t> and the heights of
    // cTSSliceImposterCreator's set of {height, tolerance} (its 0xb50a70).
    static int32_t *__cdecl CopyIndices(IndexSet::const_iterator first, size_t count, int32_t *dest,
                                        std::allocator<int32_t> &allocator);

    // 0xb55480 (__thiscall): the number of vertices: the array's when it has any, otherwise the point set's.
    int32_t VertexCount() const;

    // 0xb546a0 (__thiscall, ret 4): adds a point (a duplicate x, y is dropped) and grows the bounds. After a
    // triangulation the vertex array goes back into the point set first, so the next Triangulate starts over with
    // every point.
    void AddPoint(const Vertex &point);
    // 0xb54d10 (__thiscall): triangulates the points (once; nothing without points). Any throw inside is swallowed,
    // leaving the mesh untriangulated.
    void Triangulate();
    // 0xb55530 (__thiscall, ret 0xc): uv set `set`'s scale and offset pairs (a set outside 0-3 means set 0).
    void SetUv(int32_t set, const float *scale, const float *offset);
    // 0xb55570 (__thiscall, ret 0x10): writes the triangulation to `builder` as one group named `name` (false, writing
    // nothing, before a triangulation). `kinds` is the builder's index kinds (1 positions, always added; 2 normals,
    // each (0, 0, 1); 4 << k uv set k, the point's x and y scaled and offset); options bit 0 flips v (1 - v).
    bool Emit(nGZSceneGraph::cIIndexedMeshBuilder *builder, const char *name, uint32_t kinds, uint32_t options);

    // 0xb55000 (__thiscall, ret 4): `triangle`'s circumcircle from its vertices' x and y (false, unchanged, for a
    // triangle whose first index is -1). Nearly collinear vertices (|4 * cross| under 0.0001) get the circle on the
    // segment between the leftmost and rightmost vertex instead.
    bool Circumcircle(Triangle *triangle) const;
    // 0xb55250 (__thiscall): appends the three super-triangle vertices around the bounds (10 units out) and its
    // triangle.
    void SuperTriangle();
    // 0xb54870 (__thiscall, ret 4): Bowyer-Watson's step for vertex `index`: the triangles whose circumcircle holds
    // it removed, the hole's vertices fanned from it in angular order. Always true.
    bool Insert(int32_t index);
    // 0xb554b0 (__thiscall): every uv set's scale (1, 1) and offset (0, 0).
    void ResetUvSets();

    VertexArray mVertices;          // +0x04 (filled by Triangulate)
    VertexSet mPoints;              // +0x10
    TriangleList mTriangles;        // +0x18
    bool mTriangulated = false;     // +0x20 (the folded getter 0x46a260 reads it)
    nGZCompGeom::BoundBox mBounds;  // +0x24 (grown by AddPoint)
    float mUvScale[kUvSets][2];     // +0x3c Emit's uv sets 0-3: u = x * scale[0] + offset[0], v = y * scale[1] + ...
    float mUvOffset[kUvSets][2];    // +0x5c ... offset[0] too (Emit never reads offset[1]: an original bug)
};
struct cTSDelauneyMeshLayout {
    static_assert(offsetof(cTSDelauneyMesh, mVertices) == 0x4);
    static_assert(offsetof(cTSDelauneyMesh, mPoints) == 0x10);
    static_assert(offsetof(cTSDelauneyMesh, mTriangles) == 0x18);
    static_assert(offsetof(cTSDelauneyMesh, mTriangulated) == 0x20);
    static_assert(offsetof(cTSDelauneyMesh, mBounds) == 0x24);
    static_assert(offsetof(cTSDelauneyMesh, mUvScale) == 0x3c);
    static_assert(offsetof(cTSDelauneyMesh, mUvOffset) == 0x5c);
    static_assert(sizeof(cTSDelauneyMesh) == cTSDelauneyMesh::kSize, "layout: the size 0xb54680 frees");
};

// The hooks: the constructor and destructor (thiscall, no arguments) and the deleting destructor (slot 0).
struct cTSDelauneyMeshAdapters {
    static cTSDelauneyMesh *__fastcall Construct(cTSDelauneyMesh *memory, void *);
    static void __fastcall Destruct(cTSDelauneyMesh *self, void *);
    static cTSDelauneyMesh *__fastcall DeletingDestructor(cTSDelauneyMesh *self, void *, uint32_t flags);
};
