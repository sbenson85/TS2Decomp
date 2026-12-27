// Differential tests for cTSDelauneyMesh's parts and its STL instantiations (src/sg/cTSDelauneyMesh.h, lane 261129m):
// the point order, quadrant and angular compares, the triangle's constructor / circumcircle test / largest index, the
// vertex count, the point set's searches, the counted copies and assigns, the triangle list's append, and the angular
// sort's pieces. Points come from a small grid (with signed zeros, and NaN and infinities in the scalar tests) so that
// equal coordinates, points on the axes, parallel directions and equal keys are common: an introsort does not keep the
// order of equal elements, so any difference in the algorithm shows in the resulting permutation. Containers are built
// with our STL; the original's allocations (operator new 0x824632) and ours share the heap in the harness.
#include "difftest.h"
#include "sg/cTSDelauneyMesh.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <limits>
#include <random>
#include <set>
#include <utility>
#include <vector>

namespace {

using Mesh = cTSDelauneyMesh;
using Vertex = Mesh::Vertex;
using Triangle = Mesh::Triangle;
using VertexSet = Mesh::VertexSet;
using NodePtr = VertexSet::NodePtr;
using AngleLess = Mesh::AngleLess;
using AngleLessRef = Mesh::AngleLessRef;

const float kNaN = std::numeric_limits<float>::quiet_NaN();
const float kInf = std::numeric_limits<float>::infinity();

// A coordinate: mostly from a grid (both zeros), sometimes any float in a range, in scalar tests NaN or infinity.
float Coord(std::mt19937 &gen, bool special)
{
    static const float kGrid[] = {-2.0f, -1.0f, -0.5f, -0.0f, 0.0f, 0.5f, 1.0f, 2.0f, 1e-30f, -1e-30f};
    const uint32_t r = gen() % 16;
    if (special && r == 0) return kNaN;
    if (special && r == 1) return gen() % 2 ? kInf : -kInf;
    if (r < 12) return kGrid[gen() % std::size(kGrid)];
    return std::uniform_real_distribution<float>(-3.0f, 3.0f)(gen);
}

Vertex Point(std::mt19937 &gen, bool special = false)
{
    return {Coord(gen, special), Coord(gen, special), Coord(gen, special)};
}

// A grid point with no NaN (the set's order must be a strict weak order for a valid tree).
Vertex SetPoint(std::mt19937 &gen, int spread)
{
    return {static_cast<float>(static_cast<int>(gen() % spread) - spread / 2) * 0.5f,
            static_cast<float>(static_cast<int>(gen() % spread) - spread / 2) * 0.5f,
            static_cast<float>(gen() % 7)};
}

bool SameBits(const void *a, const void *b, size_t n) { return std::memcmp(a, b, n) == 0; }

VertexSet RandomSet(std::mt19937 &gen, size_t count, int spread)
{
    VertexSet set;
    for (size_t i = 0; i < count; ++i) set.insert(SetPoint(gen, spread));
    return set;
}

NodePtr NodeAt(const VertexSet &set, size_t index) // index == size: the head
{
    auto it = set.begin();
    std::advance(it, static_cast<ptrdiff_t>(index));
    return reinterpret_cast<NodePtr>(*reinterpret_cast<void *const *>(&it));
}

// The points the sort's comparator reads, and the indices to sort (each index once, or with repeats). The comparator
// points at this object's own array, so the case is never copied or moved.
struct SortCase {
    SortCase() = default;
    SortCase(const SortCase &) = delete;
    SortCase &operator=(const SortCase &) = delete;
    std::vector<Vertex> points;
    AngleLess less;
    std::vector<int32_t> indices;
};

void RandomSortCase(SortCase &c, std::mt19937 &gen, size_t count, bool repeats)
{
    const size_t pointCount = 1 + (repeats ? gen() % (count + 1) : count);
    const int spread = 2 + static_cast<int>(gen() % 6);
    for (size_t i = 0; i < pointCount; ++i) c.points.push_back(SetPoint(gen, spread));
    c.less.mPoints = &c.points;
    c.less.mCentre = gen() % 3 ? SetPoint(gen, spread) : Vertex{0.25f, -0.25f, 1.0f};
    for (size_t i = 0; i < count; ++i)
        c.indices.push_back(static_cast<int32_t>(repeats ? gen() % pointCount : i % pointCount));
    std::shuffle(c.indices.begin(), c.indices.end(), gen);
}

size_t SortCount(std::mt19937 &gen, int round, size_t big)
{
    return round < 70 ? static_cast<size_t>(round) : gen() % (round % 5 == 0 ? big : 80);
}

} // namespace

DIFF_TEST(DelauneyMesh_VertexLess, 0xb54650)
{
    auto orig = ctx.Original<bool(__thiscall *)(const Vertex *, const Vertex *)>(0xb54650);
    std::mt19937 gen(0x4650);
    for (int i = 0; i < 20000; ++i) {
        const Vertex a = Point(gen, true);
        Vertex b = Point(gen, true);
        if (gen() % 3 == 0) b.x = a.x; // equal x: the y decides
        if (gen() % 5 == 0) b.y = a.y;
        ++ctx.cases;
        if (orig(&a, &b) != (a < b)) ctx.Fail("(%g %g %g) < (%g %g %g): original %d", a.x, a.y, a.z, b.x, b.y, b.z, orig(&a, &b));
    }
}

DIFF_TEST(DelauneyMesh_Quadrant, 0xb55430)
{
    auto orig = ctx.Original<int32_t(__thiscall *)(const Vertex *)>(0xb55430);
    std::mt19937 gen(0x5430);
    for (int i = 0; i < 20000; ++i) {
        const Vertex v = Point(gen, true);
        ++ctx.cases;
        if (orig(&v) != v.Quadrant()) ctx.Fail("(%g %g): original %d ours %d", v.x, v.y, orig(&v), v.Quadrant());
    }
}

DIFF_TEST(DelauneyMesh_CompareAngle, 0xb54f80)
{
    auto orig = ctx.Original<int32_t(__thiscall *)(const Vertex *, const Vertex *)>(0xb54f80);
    std::mt19937 gen(0x4f80);
    for (int i = 0; i < 30000; ++i) {
        const Vertex a = Point(gen, i % 4 == 0);
        Vertex b = Point(gen, i % 4 == 0);
        if (gen() % 4 == 0) { // parallel directions: the cross product is zero
            const float k = gen() % 2 ? 2.0f : -0.5f;
            b = {a.x * k, a.y * k, b.z};
        }
        ++ctx.cases;
        const int32_t o = orig(&a, &b), m = a.CompareAngle(b);
        if (o != m) ctx.Fail("(%g %g) vs (%g %g): original %d ours %d", a.x, a.y, b.x, b.y, o, m);
    }
}

DIFF_TEST(DelauneyMesh_CompareAngleAbout, 0xb54ec0)
{
    auto orig = ctx.Original<int32_t(__thiscall *)(const Vertex *, const Vertex *, const Vertex *)>(0xb54ec0);
    std::mt19937 gen(0x4ec0);
    for (int i = 0; i < 30000; ++i) {
        const Vertex a = Point(gen, i % 5 == 0), c = Point(gen, i % 5 == 0);
        Vertex b = Point(gen, i % 5 == 0);
        if (gen() % 5 == 0) b = a;
        if (gen() % 7 == 0) b = c;
        ++ctx.cases;
        const int32_t o = orig(&a, &b, &c), m = a.CompareAngleAbout(b, c);
        if (o != m) ctx.Fail("(%g %g) vs (%g %g) about (%g %g): original %d ours %d", a.x, a.y, b.x, b.y, c.x, c.y, o, m);
    }
}

DIFF_TEST(DelauneyMesh_TriangleConstruct, 0xb545d0)
{
    auto orig = ctx.Original<Triangle *(__thiscall *)(void *, int32_t, int32_t, int32_t)>(0xb545d0);
    std::mt19937 gen(0x45d0);
    for (int i = 0; i < 2000; ++i) {
        alignas(4) unsigned char a[32], b[32];
        for (auto &byte : a) byte = static_cast<unsigned char>(gen());
        std::memcpy(b, a, sizeof(a));
        const int32_t v0 = static_cast<int32_t>(gen()), v1 = static_cast<int32_t>(gen() % 50), v2 = -static_cast<int32_t>(gen() % 3);
        Triangle *const ra = orig(a, v0, v1, v2);
        Triangle *const rb = reinterpret_cast<Triangle *>(b)->Construct(v0, v1, v2);
        ++ctx.cases;
        if (ra != reinterpret_cast<Triangle *>(a) || rb != reinterpret_cast<Triangle *>(b) || !SameBits(a, b, sizeof(a)))
            ctx.Fail("case %d: the triangle's bytes differ", i);
    }
}

DIFF_TEST(DelauneyMesh_TriangleEncloses, 0xb54e80)
{
    auto orig = ctx.Original<bool(__thiscall *)(const Triangle *, const Vertex *)>(0xb54e80);
    std::mt19937 gen(0x4e80);
    for (int i = 0; i < 30000; ++i) {
        Triangle t(0, 1, 2);
        t.mCentreX = Coord(gen, i % 6 == 0);
        t.mCentreY = Coord(gen, i % 6 == 0);
        Vertex p = Point(gen, i % 6 == 0);
        t.mRadiusSquared = std::uniform_real_distribution<float>(0.0f, 6.0f)(gen);
        if (i % 3 == 0) { // on the circle exactly: (3, 4) from the centre, radius squared 25
            t.mCentreX = static_cast<float>(gen() % 5);
            t.mCentreY = -static_cast<float>(gen() % 5);
            p.x = t.mCentreX + (gen() % 2 ? 3.0f : -3.0f);
            p.y = t.mCentreY + (gen() % 2 ? 4.0f : -4.0f);
            t.mRadiusSquared = 25.0f + static_cast<float>(static_cast<int>(gen() % 3) - 1);
        }
        if (i % 11 == 0) t.mRadiusSquared = Coord(gen, true);
        ++ctx.cases;
        if (orig(&t, &p) != t.Encloses(p))
            ctx.Fail("centre (%g %g) r2 %g point (%g %g): original %d", t.mCentreX, t.mCentreY, t.mRadiusSquared, p.x, p.y, orig(&t, &p));
    }
}

DIFF_TEST(DelauneyMesh_TriangleLargestVertex, 0xb55410)
{
    auto orig = ctx.Original<int32_t(__thiscall *)(const Triangle *)>(0xb55410);
    std::mt19937 gen(0x5410);
    for (int i = 0; i < 20000; ++i) {
        Triangle t(0, 0, 0);
        for (int32_t &v : t.mVertex)
            v = i % 3 == 0 ? static_cast<int32_t>(gen()) : static_cast<int32_t>(gen() % 5) - 2; // ties and negatives
        ++ctx.cases;
        if (orig(&t) != t.LargestVertex())
            ctx.Fail("%d %d %d: original %d ours %d", t.mVertex[0], t.mVertex[1], t.mVertex[2], orig(&t), t.LargestVertex());
    }
}

DIFF_TEST(DelauneyMesh_VertexCount, 0xb55480)
{
    auto orig = ctx.Original<int32_t(__thiscall *)(const Mesh *)>(0xb55480);
    std::mt19937 gen(0x5480);
    for (int i = 0; i < 400; ++i) {
        Mesh mesh;
        const size_t vertices = i % 3 == 0 ? 0 : gen() % 40, points = gen() % 40;
        for (size_t v = 0; v < vertices; ++v) mesh.mVertices.push_back(SetPoint(gen, 9));
        for (size_t p = 0; p < points; ++p) mesh.mPoints.insert(SetPoint(gen, 9));
        if (gen() % 4 == 0) mesh.mVertices.reserve(64); // the capacity does not count
        ++ctx.cases;
        if (orig(&mesh) != mesh.VertexCount())
            ctx.Fail("%zu vertices, %zu points: original %d ours %d", mesh.mVertices.size(), mesh.mPoints.size(), orig(&mesh), mesh.VertexCount());
    }
}

DIFF_TEST(DelauneyMesh_VertexSetFindLowerBound, 0xb53840)
{
    using Result = std::_Tree_find_result<NodePtr>;
    auto orig = ctx.Original<Result *(__thiscall *)(const VertexSet *, Result *, const Vertex *)>(0xb53840);
    std::mt19937 gen(0x3840);
    for (int round = 0; round < 600; ++round) {
        const int spread = 2 + round % 7;
        const VertexSet set = RandomSet(gen, round % 10 == 0 ? 0 : gen() % 30, spread);
        for (int k = 0; k < 20; ++k) {
            const Vertex key = SetPoint(gen, spread + 2);
            Result a{}, b{};
            std::memset(&a, 0xcd, sizeof(a));
            Result *const ra = orig(&set, &a, &key);
            b = set.FindLowerBound(key);
            ++ctx.cases;
            if (ra != &a || a._Location._Parent != b._Location._Parent || a._Location._Child != b._Location._Child || a._Bound != b._Bound)
                ctx.Fail("round %d key (%g %g): parent %p/%p child %d/%d bound %p/%p", round, key.x, key.y, static_cast<void *>(a._Location._Parent),
                         static_cast<void *>(b._Location._Parent), static_cast<int>(a._Location._Child), static_cast<int>(b._Location._Child),
                         static_cast<void *>(a._Bound), static_cast<void *>(b._Bound));
        }
    }
}

DIFF_TEST(DelauneyMesh_VertexSetFindHint, 0xb53620)
{
    using Result = std::_Tree_find_hint_result<NodePtr>;
    auto orig = ctx.Original<Result *(__thiscall *)(const VertexSet *, Result *, NodePtr, const Vertex *)>(0xb53620);
    std::mt19937 gen(0x3620);
    for (int round = 0; round < 800; ++round) {
        const int spread = 2 + round % 6;
        const VertexSet set = RandomSet(gen, round % 12 == 0 ? 0 : gen() % 25, spread);
        for (int k = 0; k < 20; ++k) {
            // Hints: the first node, the head (end), the last node, any node.
            const uint32_t pick = gen() % 4;
            const size_t index = pick == 0 ? 0 : pick == 1 ? set.size() : pick == 2 ? (set.empty() ? 0 : set.size() - 1) : gen() % (set.size() + 1);
            const NodePtr hint = NodeAt(set, index);
            Vertex key = SetPoint(gen, spread + 2);
            if (gen() % 3 == 0 && index < set.size()) key = hint->_Myval; // on the hint itself
            Result a, b;
            std::memset(&a, 0xcd, sizeof(a));
            Result *const ra = orig(&set, &a, hint, &key);
            b = set.FindHint(hint, key);
            ++ctx.cases;
            if (ra != &a || a._Location._Parent != b._Location._Parent || a._Location._Child != b._Location._Child || a._Duplicate != b._Duplicate)
                ctx.Fail("round %d hint %zu/%zu key (%g %g): parent %p/%p child %d/%d duplicate %d/%d", round, index, set.size(), key.x, key.y,
                         static_cast<void *>(a._Location._Parent), static_cast<void *>(b._Location._Parent), static_cast<int>(a._Location._Child),
                         static_cast<int>(b._Location._Child), a._Duplicate, b._Duplicate);
        }
    }
}

DIFF_TEST(DelauneyMesh_CopyVertices, 0xb54480)
{
    using Fn = Vertex *(__cdecl *)(VertexSet::const_iterator, size_t, Vertex *, std::allocator<Vertex> *);
    auto orig = ctx.Original<Fn>(0xb54480);
    std::mt19937 gen(0x4480);
    for (int round = 0; round < 2000; ++round) {
        const VertexSet set = RandomSet(gen, gen() % 30, 2 + round % 8);
        const size_t start = gen() % (set.size() + 1), count = gen() % (set.size() - start + 1);
        const auto first = std::next(set.begin(), static_cast<ptrdiff_t>(start));
        std::vector<Vertex> a(40), b;
        for (Vertex &v : a) v = Point(gen);
        b = a;
        std::allocator<Vertex> al;
        Vertex *const ea = orig(first, count, a.data(), &al);
        Vertex *const eb = Mesh::CopyVertices(first, count, b.data(), al);
        ++ctx.cases;
        if (ea - a.data() != eb - b.data() || !SameBits(a.data(), b.data(), a.size() * sizeof(Vertex)))
            ctx.Fail("round %d: %zu from %zu of %zu: end %td/%td or the copies differ", round, count, start, set.size(), ea - a.data(), eb - b.data());
    }
}

DIFF_TEST(DelauneyMesh_CopyIndices, 0xb51000)
{
    using Fn = int32_t *(__cdecl *)(Mesh::IndexSet::const_iterator, size_t, int32_t *, std::allocator<int32_t> *);
    auto orig = ctx.Original<Fn>(0xb51000);
    std::mt19937 gen(0x1000);
    for (int round = 0; round < 2000; ++round) {
        Mesh::IndexSet set;
        const size_t n = gen() % 30;
        for (size_t i = 0; i < n; ++i) set.insert(static_cast<int32_t>(gen() % 64) - 20);
        const size_t start = gen() % (set.size() + 1), count = gen() % (set.size() - start + 1);
        const auto first = std::next(set.begin(), static_cast<ptrdiff_t>(start));
        std::vector<int32_t> a(40), b;
        for (int32_t &v : a) v = static_cast<int32_t>(gen());
        b = a;
        std::allocator<int32_t> al;
        int32_t *const ea = orig(first, count, a.data(), &al);
        int32_t *const eb = Mesh::CopyIndices(first, count, b.data(), al);
        ++ctx.cases;
        if (ea - a.data() != eb - b.data() || a != b)
            ctx.Fail("round %d: %zu from %zu of %zu: end %td/%td or the copies differ", round, count, start, set.size(), ea - a.data(), eb - b.data());
    }
}

namespace {

// The assign's three paths (past the capacity, past the size, within the size), each with the source a part of a set.
template <class Array, class Set, class MakeArray, class MakeSet>
void AssignCases(difftest::Context &ctx, uint32_t rva, uint32_t seed, MakeArray makeArray, MakeSet makeSet)
{
    auto orig = ctx.Original<void(__thiscall *)(Array *, typename Set::const_iterator, size_t)>(rva);
    std::mt19937 gen(seed);
    for (int round = 0; round < 3000; ++round) {
        const size_t size = round % 9 == 0 ? 0 : gen() % 12, capacity = size + (gen() % 3 ? gen() % 6 : 0);
        Array a, b;
        a.reserve(capacity);
        b.reserve(capacity);
        for (size_t i = 0; i < size; ++i) {
            a.push_back(makeArray(gen));
            b.push_back(a.back());
        }
        const Set set = makeSet(gen, gen() % 24);
        const size_t start = gen() % (set.size() + 1), count = gen() % (set.size() - start + 1);
        const auto first = std::next(set.begin(), static_cast<ptrdiff_t>(start));
        const auto *const blockA = a.data(), *const blockB = b.data();
        orig(&a, first, count);
        b.AssignCounted(first, count);
        ++ctx.cases;
        // Within the capacity both keep their block; past it both free the old block before allocating, so where the
        // new one lands is the heap's choice (the original and ours free to different heaps in the harness).
        const bool sameReuse = count > capacity || (a.data() == blockA && b.data() == blockB);
        if (a.size() != b.size() || a.capacity() != b.capacity() || !sameReuse || a.size() != count ||
            !SameBits(a.data(), b.data(), a.size() * sizeof(*a.data())) || !std::equal(a.begin(), a.end(), first, [](const auto &x, const auto &y) { return SameBits(&x, &y, sizeof(x)); }))
            ctx.Fail("round %d: size %zu capacity %zu assign %zu: size %zu/%zu capacity %zu/%zu block kept %d/%d", round, size, capacity, count, a.size(),
                     b.size(), a.capacity(), b.capacity(), a.data() == blockA, b.data() == blockB);
    }
}

} // namespace

DIFF_TEST(DelauneyMesh_VertexArrayAssignCounted, 0xb53430)
{
    AssignCases<Mesh::VertexArray, VertexSet>(
        ctx, 0xb53430, 0x3430, [](std::mt19937 &gen) { return Point(gen); },
        [](std::mt19937 &gen, size_t n) { return RandomSet(gen, n, 9); });
}

DIFF_TEST(DelauneyMesh_IndexArrayAssignCounted, 0xb53290)
{
    AssignCases<Mesh::IndexArray, Mesh::IndexSet>(
        ctx, 0xb53290, 0x3290, [](std::mt19937 &gen) { return static_cast<int32_t>(gen()); },
        [](std::mt19937 &gen, size_t n) {
            Mesh::IndexSet set;
            for (size_t i = 0; i < n; ++i) set.insert(static_cast<int32_t>(gen() % 50) - 10);
            return set;
        });
}

DIFF_TEST(DelauneyMesh_TriangleListPushBack, 0xb55800)
{
    using List = Mesh::TriangleList;
    auto orig = ctx.Original<void(__thiscall *)(List *, const Triangle *)>(0xb55800);
    std::mt19937 gen(0x5800);
    auto same = [](const List &a, const List &b) {
        if (a.size() != b.size()) return false;
        for (auto i = a.begin(), j = b.begin(); i != a.end(); ++i, ++j)
            if (!SameBits(&*i, &*j, sizeof(Triangle))) return false;
        return true;
    };
    for (int round = 0; round < 500; ++round) {
        List a, b;
        const size_t n = gen() % 6;
        for (size_t step = 0; step < n + 3; ++step) {
            Triangle t(static_cast<int32_t>(gen() % 9), static_cast<int32_t>(gen() % 9), static_cast<int32_t>(gen()));
            t.mCentreX = Point(gen).x;
            t.mCentreY = Point(gen).y;
            t.mRadiusSquared = Point(gen).z;
            orig(&a, &t);
            b.PushBack(t);
            ++ctx.cases;
            if (!same(a, b) || a.back().mVertex[2] != t.mVertex[2]) ctx.Fail("round %d step %zu: the lists differ", round, step);
        }
        // Full (0x7ffffff triangles, the size word set by hand): a length error before anything changes.
        size_t *const sizeA = reinterpret_cast<size_t *>(&a) + 1, *const sizeB = reinterpret_cast<size_t *>(&b) + 1;
        if (round % 50 == 0) {
            const size_t keep = *sizeA;
            *sizeA = *sizeB = 0x7ffffff;
            const Triangle t(1, 2, 3);
            bool threwA = false, threwB = false;
            try {
                orig(&a, &t);
            } catch (...) { // the game's own exception type
                threwA = true;
            }
            try {
                b.PushBack(t);
            } catch (const std::length_error &) {
                threwB = true;
            }
            const bool unchanged = *sizeA == 0x7ffffff && *sizeB == 0x7ffffff;
            *sizeA = *sizeB = keep;
            ++ctx.cases;
            if (!threwA || !threwB || !unchanged || !same(a, b)) ctx.Fail("round %d full: threw %d/%d unchanged %d", round, threwA, threwB, unchanged);
        }
    }
}

DIFF_TEST(DelauneyMesh_AngleLessRef, 0xb53220)
{
    auto orig = ctx.Original<bool(__thiscall *)(const AngleLessRef *, const int32_t *, const int32_t *)>(0xb53220);
    std::mt19937 gen(0x3220);
    for (int round = 0; round < 600; ++round) {
        SortCase c;
        RandomSortCase(c, gen, 1 + gen() % 20, true);
        const AngleLessRef ref{&c.less};
        for (int k = 0; k < 30; ++k) {
            const int32_t n = static_cast<int32_t>(c.points.size());
            int32_t ia = static_cast<int32_t>(gen() % n), ib = static_cast<int32_t>(gen() % n);
            if (k == 29) { // out of range (past the end, or negative): vector::at throws, before anything else
                (gen() % 2 ? ia : ib) = gen() % 2 ? n + static_cast<int32_t>(gen() % 3) : -1 - static_cast<int32_t>(gen() % 3);
                bool threwA = false, threwB = false;
                try {
                    orig(&ref, &ia, &ib);
                } catch (...) { // the game's own out_of_range
                    threwA = true;
                }
                try {
                    ref(ia, ib);
                } catch (const std::out_of_range &) {
                    threwB = true;
                }
                ++ctx.cases;
                if (!threwA || !threwB) ctx.Fail("round %d: indices %d %d of %d: threw %d/%d", round, ia, ib, n, threwA, threwB);
                continue;
            }
            ++ctx.cases;
            if (orig(&ref, &ia, &ib) != ref(ia, ib)) ctx.Fail("round %d: %d before %d: original %d", round, ia, ib, orig(&ref, &ia, &ib));
        }
    }
}

DIFF_TEST(DelauneyMesh_SortUnchecked, 0xb54250)
{
    auto orig = ctx.Original<void(__cdecl *)(int32_t *, int32_t *, ptrdiff_t, AngleLessRef)>(0xb54250);
    std::mt19937 gen(0x4250);
    for (int round = 0; round < 1500; ++round) {
        SortCase c;
        RandomSortCase(c, gen, SortCount(gen, round, 300), round % 2 == 0);
        std::vector<int32_t> a = c.indices, b = c.indices;
        // ideal: the count, as std::sort passes it; small values force the heap-sort fallback.
        const ptrdiff_t ideal = round % 4 == 3 ? static_cast<ptrdiff_t>(gen() % 4) : static_cast<ptrdiff_t>(a.size());
        const AngleLessRef ref{&c.less};
        orig(a.data(), a.data() + a.size(), ideal, ref);
        Mesh::SortUnchecked(b.data(), b.data() + b.size(), ideal, ref);
        ++ctx.cases;
        if (a != b) ctx.Fail("round %d: %zu indices ideal %td: the orders differ", round, a.size(), ideal);
    }
}

DIFF_TEST(DelauneyMesh_PartitionByMedianGuess, 0xb53c60)
{
    using Pair = std::pair<int32_t *, int32_t *>;
    auto orig = ctx.Original<Pair *(__cdecl *)(Pair *, int32_t *, int32_t *, AngleLessRef)>(0xb53c60);
    std::mt19937 gen(0x3c60);
    for (int round = 0; round < 1500; ++round) {
        SortCase c;
        RandomSortCase(c, gen, 1 + SortCount(gen, round, 200), round % 2 == 0);
        std::vector<int32_t> a = c.indices, b = c.indices;
        const AngleLessRef ref{&c.less};
        Pair ra{nullptr, nullptr};
        Pair *const r = orig(&ra, a.data(), a.data() + a.size(), ref);
        const Pair rb = Mesh::PartitionByMedianGuess(b.data(), b.data() + b.size(), ref);
        ++ctx.cases;
        if (r != &ra || ra.first - a.data() != rb.first - b.data() || ra.second - a.data() != rb.second - b.data() || a != b)
            ctx.Fail("round %d: %zu indices: range %td..%td / %td..%td or the orders differ", round, a.size(), ra.first - a.data(), ra.second - a.data(),
                     rb.first - b.data(), rb.second - b.data());
    }
}

DIFF_TEST(DelauneyMesh_GuessMedian, 0xb538a0)
{
    auto orig = ctx.Original<void(__cdecl *)(int32_t *, int32_t *, int32_t *, AngleLessRef)>(0xb538a0);
    std::mt19937 gen(0x38a0);
    for (int round = 0; round < 3000; ++round) {
        SortCase c;
        RandomSortCase(c, gen, 1 + gen() % (round % 2 ? 120 : 45), round % 3 == 0);
        std::vector<int32_t> a = c.indices, b = c.indices;
        const size_t n = a.size();
        // last - first around the ninther's threshold (40); mid the middle as the partition passes it, or for a median
        // of three anywhere between (the ninther reads a step either side of mid, so off-centre it would leave the range).
        const size_t first = gen() % n, last = first + gen() % (n - first);
        const size_t mid = gen() % 3 || last - first > 40 ? first + ((last + 1 - first) >> 1) : first + gen() % (last - first + 1);
        const AngleLessRef ref{&c.less};
        orig(a.data() + first, a.data() + mid, a.data() + last, ref);
        Mesh::GuessMedian(b.data() + first, b.data() + mid, b.data() + last, ref);
        ++ctx.cases;
        if (a != b) ctx.Fail("round %d: %zu %zu %zu of %zu: the orders differ", round, first, mid, last, n);
    }
}

DIFF_TEST(DelauneyMesh_PopHeapHoleByIndex, 0xb540a0)
{
    auto orig = ctx.Original<void(__cdecl *)(int32_t *, ptrdiff_t, ptrdiff_t, int32_t *, AngleLessRef)>(0xb540a0);
    std::mt19937 gen(0x40a0);
    for (int round = 0; round < 3000; ++round) {
        SortCase c;
        RandomSortCase(c, gen, 1 + gen() % 150, round % 2 == 0);
        const AngleLessRef ref{&c.less};
        if (round % 2) std::make_heap(c.indices.begin(), c.indices.end(), ref);
        std::vector<int32_t> a = c.indices, b = c.indices;
        const ptrdiff_t bottom = 1 + static_cast<ptrdiff_t>(gen() % a.size());
        const ptrdiff_t hole = static_cast<ptrdiff_t>(gen() % bottom);
        int32_t va = static_cast<int32_t>(gen() % c.points.size()), vb = va;
        orig(a.data(), hole, bottom, &va, ref);
        Mesh::PopHeapHoleByIndex(b.data(), hole, bottom, std::move(vb), ref);
        ++ctx.cases;
        if (a != b || va != vb) ctx.Fail("round %d: hole %td bottom %td of %zu: the orders differ", round, hole, bottom, a.size());
    }
}

DIFF_TEST(DelauneyMesh_MakeHeap, 0xb53ac0)
{
    auto orig = ctx.Original<void(__cdecl *)(int32_t *, int32_t *, AngleLessRef)>(0xb53ac0);
    std::mt19937 gen(0x3ac0);
    for (int round = 0; round < 1500; ++round) {
        SortCase c;
        RandomSortCase(c, gen, SortCount(gen, round, 300), round % 2 == 0);
        std::vector<int32_t> a = c.indices, b = c.indices;
        const AngleLessRef ref{&c.less};
        orig(a.data(), a.data() + a.size(), ref);
        Mesh::MakeHeap(b.data(), b.data() + b.size(), ref);
        ++ctx.cases;
        if (a != b) ctx.Fail("round %d: %zu indices: the heaps differ", round, a.size());
    }
}
