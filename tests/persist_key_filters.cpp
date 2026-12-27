// Differential tests for the persist key filters (gz/cGZPersistResourceKeyFilter.h, gz/cGZPersistResourceKeyFilterByType.h,
// ts/cTSPersistResourceKeyFilterIgnoreDuplicates.h).
//
// Both sides run on objects of our classes with the same fields: the image's body is called on one (thiscall, its own
// set), ours on the other through slot 3. Key words come from small ranges so equal keys, keys equal but for one word,
// and keys that differ only in word 2 against word 3 (the compare chain's order) are frequent. For the duplicate filter,
// every call's result is compared, then the seen-key sets: their size and, node by node in order, the key, the colour
// and the in-order positions of the parent and both children (so the insertion and its rebalancing match, not just
// the contents). The image's operator new (0x824632, the node allocation) is stood in for by ours, so both sides'
// nodes come from one heap and our destructor frees them alike.
//
// The counted base (cGZPersistResourceKeyFilter) runs on an object of ours with the image's table for the original, so
// its calls through the table stay on its own side.
#include "code_patch.h"
#include "difftest.h"
#include "gz/cGZPersistResourceKeyFilter.h"
#include "gz/cGZPersistResourceKeyFilterByType.h"
#include "ts/cTSPersistKeyFilters.h"
#include "ts/cTSPersistResourceKeyFilterIgnoreDuplicates.h"
#include "vt_pairs.h"

#include <cstdint>
#include <cstring>
#include <map>
#include <new>
#include <random>
#include <vector>

namespace {

using IsKeyIncludedFn = bool(__thiscall *)(void *, const uint32_t *);

void *__cdecl NewStandIn(size_t n) { return ::operator new(n); }

// The MSVC _Tree_node of a set of 16-byte keys (0x20 bytes) and the set object (head, size).
struct KeyNode {
    KeyNode *left;
    KeyNode *parent;
    KeyNode *right;
    uint8_t color;
    uint8_t isNil;
    uint8_t pad[2];
    uint32_t key[4];
};
static_assert(sizeof(KeyNode) == 0x20, "set<key> node");
struct KeySet {
    KeyNode *head;
    uint32_t size;
};

// One node's description: its key, colour, and the in-order indices of its parent and children (-1 for the head).
struct NodeShape {
    uint32_t key[4];
    uint32_t color;
    int parent, left, right;
};

void InOrder(KeyNode *node, KeyNode *head, std::vector<KeyNode *> &out, int depth = 0)
{
    if (node == head || node->isNil || depth > 64) return;
    InOrder(node->left, head, out, depth + 1);
    out.push_back(node);
    InOrder(node->right, head, out, depth + 1);
}

std::vector<NodeShape> Shape(const cTSPersistResourceKeyFilterIgnoreDuplicates &filter)
{
    const auto *set = reinterpret_cast<const KeySet *>(reinterpret_cast<const uint8_t *>(&filter) + 8);
    std::vector<KeyNode *> nodes;
    InOrder(set->head->parent, set->head, nodes);
    std::map<KeyNode *, int> index;
    for (size_t i = 0; i < nodes.size(); ++i) index[nodes[i]] = static_cast<int>(i);
    auto at = [&](KeyNode *n) { return n == set->head ? -1 : (index.count(n) ? index[n] : -2); };
    std::vector<NodeShape> shape;
    for (KeyNode *n : nodes) {
        NodeShape s;
        std::memcpy(s.key, n->key, sizeof(s.key));
        s.color = n->color;
        s.parent = at(n->parent);
        s.left = at(n->left);
        s.right = at(n->right);
        shape.push_back(s);
    }
    // The head's own links: root, leftmost and rightmost.
    shape.push_back({{set->size, 0, 0, 0}, set->head->color, at(set->head->parent), at(set->head->left), at(set->head->right)});
    return shape;
}

void RandomKey(std::mt19937 &rng, uint32_t key[4])
{
    for (int w = 0; w < 4; ++w) key[w] = rng() % 3;
}

} // namespace

DIFF_TEST(PersistKeyFilters_ByTypeIsKeyIncluded, 0x1e1fc0)
{
    auto orig = ctx.Original<IsKeyIncludedFn>(0x1e1fc0);
    std::mt19937 rng(0x1e1fc0);
    for (int i = 0; i < 4000; ++i) {
        const uint32_t type = i % 4 == 0 ? rng() : rng() % 3;
        cGZPersistResourceKeyFilterByType a(type), b(type);
        uint32_t key[4];
        RandomKey(rng, key);
        if (i % 5 == 0) key[0] = rng();
        if (i % 7 == 0) key[0] = type ^ 0x80000000u; // differs in the top bit only
        const bool ro = orig(&a, key);
        const bool rn = b.IsKeyIncluded(key);
        ++ctx.cases;
        if (ro != rn) ctx.Fail("type %08x, key %08x %08x %08x %08x: %d, original %d", type, key[0], key[1], key[2], key[3], rn, ro);
        if (a.mRefCount != b.mRefCount || a.mType != b.mType) ctx.Fail("the filter's fields changed");
    }
}

DIFF_TEST(PersistKeyFilters_IgnoreDuplicatesIsKeyIncluded, 0x1e1ff0)
{
    auto orig = ctx.Original<IsKeyIncludedFn>(0x1e1ff0);
    shape::CodePatch newImage(ctx.image.At(0x824632), reinterpret_cast<const void *>(&NewStandIn));
    std::mt19937 rng(0x1e1ff0);
    for (int seed = 0; seed < 600; ++seed) {
        cTSPersistResourceKeyFilterIgnoreDuplicates a, b;
        a.mType = b.mType = rng() % 3;
        a.mGroup = b.mGroup = rng() % 3;
        a.mMatchType = b.mMatchType = (seed & 1) != 0;
        a.mMatchGroup = b.mMatchGroup = (seed & 2) != 0;
        const int calls = 1 + static_cast<int>(rng() % 60);
        for (int i = 0; i < calls; ++i) {
            uint32_t key[4];
            RandomKey(rng, key);
            if (rng() % 3 == 0) key[0] = a.mType; // more keys that match
            if (rng() % 3 == 0) key[1] = a.mGroup;
            const bool ro = orig(&a, key);
            const bool rn = b.IsKeyIncluded(key);
            ++ctx.cases;
            if (ro != rn) {
                ctx.Fail("seed %d call %d (flags %d %d, type %u group %u), key %u %u %u %u: %d, original %d", seed, i,
                         b.mMatchType, b.mMatchGroup, b.mType, b.mGroup, key[0], key[1], key[2], key[3], rn, ro);
                break;
            }
        }
        const auto so = Shape(a), sn = Shape(b);
        if (so.size() != sn.size() || std::memcmp(so.data(), sn.data(), so.size() * sizeof(NodeShape)) != 0) {
            ctx.Fail("seed %d: the seen-key sets differ (%zu nodes, original %zu)", seed, sn.size() - 1, so.size() - 1);
        }
        if (a.mRefCount != b.mRefCount || a.mType != b.mType || a.mGroup != b.mGroup || a.mMatchType != b.mMatchType ||
            a.mMatchGroup != b.mMatchGroup) {
            ctx.Fail("seed %d: the filter's fields changed", seed);
        }
    }
}

DIFF_TEST(PersistKeyFilters_IgnoreDuplicatesConstruct, 0x1d8b10)
{
    using CtorFn = cTSPersistResourceKeyFilterIgnoreDuplicates *(__thiscall *)(void *);
    auto orig = ctx.Original<CtorFn>(0x1d8b10);
    shape::CodePatch newImage(ctx.image.At(0x824632), reinterpret_cast<const void *>(&NewStandIn));
    std::mt19937 rng(0x1d8b10);
    for (int seed = 0; seed < 64; ++seed) {
        alignas(cTSPersistResourceKeyFilterIgnoreDuplicates) uint8_t bufA[sizeof(cTSPersistResourceKeyFilterIgnoreDuplicates)];
        alignas(cTSPersistResourceKeyFilterIgnoreDuplicates) uint8_t bufB[sizeof(cTSPersistResourceKeyFilterIgnoreDuplicates)];
        for (size_t i = 0; i < sizeof(bufA); ++i) bufA[i] = bufB[i] = static_cast<uint8_t>(rng());
        auto *a = orig(bufA);
        auto *b = ::new (bufB) cTSPersistResourceKeyFilterIgnoreDuplicates();
        ++ctx.cases;
        if (static_cast<void *>(a) != static_cast<void *>(bufA) || static_cast<void *>(b) != static_cast<void *>(bufB))
            ctx.Fail("seed %d: ctor did not return this", seed);
        const auto so = Shape(*a), sn = Shape(*b);
        if (so.size() != sn.size() || std::memcmp(so.data(), sn.data(), so.size() * sizeof(NodeShape)) != 0)
            ctx.Fail("seed %d: initial seen-key set differs", seed);
        // Only compare ctor-initialized fields; mType and mGroup are intentionally left uninitialized by both ctors.
        if (a->mRefCount != b->mRefCount || a->mMatchType != b->mMatchType || a->mMatchGroup != b->mMatchGroup) {
            ctx.Fail("seed %d: initial fields differ (ref=%u/%u matchType=%d/%d matchGroup=%d/%d)", seed, a->mRefCount,
                     b->mRefCount, a->mMatchType, b->mMatchType, a->mMatchGroup, b->mMatchGroup);
        }
        // Destroy both via our destructor (both sentinel nodes came from ::operator new via NewStandIn).
        a->~cTSPersistResourceKeyFilterIgnoreDuplicates();
        b->~cTSPersistResourceKeyFilterIgnoreDuplicates();
    }
}

namespace {

const void *TableOf(const void *object) { return *static_cast<const void *const *>(object); }
void SetTable(void *object, const void *table) { *static_cast<const void **>(object) = table; }

} // namespace

DIFF_TEST(PersistKeyFilters_QueryInterface, 0x99b760)
{
    auto original = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0x99b760);
    for (const uint32_t riid : {0u, 1u, 2u, 0x8865cd88u, 0x8865cd89u, 0x8865cd8au, 0xffffffffu}) {
        for (const uint32_t count : {0u, 1u, 7u, 0xffffffffu}) {
            cGZPersistResourceKeyFilter a, b;
            a.mRefCount = b.mRefCount = count;
            void *const untouched = &ctx;
            void *outA = untouched, *outB = untouched;
            const void *const ourTable = TableOf(&a);
            SetTable(&a, ctx.image.At<void>(cGZPersistResourceKeyFilter::kVTable));
            const bool ra = original(&a, riid, &outA);
            SetTable(&a, ourTable);
            const bool rb = cGZPersistResourceKeyFilterAdapters::QueryInterface(&b, nullptr, riid, &outB);
            ++ctx.cases;
            if (ra != rb || a.mRefCount != b.mRefCount || (outA == &a) != (outB == &b) || (outA == untouched) != (outB == untouched))
                ctx.Fail("riid %08x count %u: %d count %u, original %d count %u", riid, count, rb, b.mRefCount, ra, a.mRefCount);
        }
    }
}

DIFF_TEST(PersistKeyFilters_Destruct, 0x1d2170)
{
    auto original = ctx.Original<void(__thiscall *)(void *)>(0x1d2170);
    // A derived filter, as both bodies get: the base's table is in the object afterwards, the count as it was.
    for (const uint32_t count : {0u, 1u, 0xffffffffu}) {
        uint32_t a[2], b[2];
        ts::SimKeyFilter *const theirs = ::new (a) ts::SimKeyFilter();
        ts::SimKeyFilter *const ours = ::new (b) ts::SimKeyFilter();
        theirs->mRefCount = ours->mRefCount = count;
        original(theirs);
        cGZPersistResourceKeyFilterAdapters::Destruct(ours);
        ++ctx.cases;
        if (!vtpair::Same(a[0], b[0]) || a[1] != b[1]) ctx.Fail("%08x %08x, original %08x %08x", b[0], b[1], a[0], a[1]);
    }
}

DIFF_TEST(PersistKeyFilters_DeletingDestruct, 0x1d23e0)
{
    auto original = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x1d23e0);
    shape::DeleteRecorder deletes;
    for (const uint32_t flags : {0u, 1u, 2u, 3u, 0xfffffffeu}) {
        auto *const theirs = new ts::LongTermObjectKeyFilter();
        auto *const ours = new ts::LongTermObjectKeyFilter();
        theirs->mRefCount = ours->mRefCount = 3;
        const bool frees = (flags & 1) != 0;

        deletes.Begin();
        void *const theirResult = original(theirs, flags);
        deletes.End();
        if (theirResult != theirs || deletes.Is(0, theirs, 8) != frees) ctx.Fail("flags %x: the original's delete", flags);
        uint32_t a[2];
        std::memcpy(a, theirs, sizeof(a));
        deletes.Release();

        deletes.Begin();
        void *const ourResult = cGZPersistResourceKeyFilterAdapters::DeletingDestruct(ours, nullptr, flags);
        deletes.End();
        if (ourResult != ours || deletes.Is(0, ours, 8) != frees) ctx.Fail("flags %x: our delete", flags);
        uint32_t b[2];
        std::memcpy(b, ours, sizeof(b));
        deletes.Release();

        ++ctx.cases;
        if (!vtpair::Same(a[0], b[0]) || a[1] != b[1]) ctx.Fail("flags %x: %08x %08x, original %08x %08x", flags, b[0], b[1], a[0], a[1]);
        if (!frees) {
            ::operator delete(theirs, sizeof(a));
            ::operator delete(ours, sizeof(b));
        }
    }
}

// Release (0x723ae0) and the accept-all IsKeyIncluded (0x148260) are bodies shared with unrelated classes: ours through
// our own table.
DIFF_TEST(PersistKeyFilters_Release, 0x723ae0)
{
    auto original = ctx.Original<uint32_t(__thiscall *)(void *)>(0x723ae0);
    shape::DeleteRecorder deletes;
    for (const uint32_t count : {0u, 1u, 2u, 3u, 0x80000000u, 0xffffffffu}) {
        auto *const theirs = new cGZPersistResourceKeyFilter();
        cIGZPersistResourceKeyFilter *const ours = new cGZPersistResourceKeyFilter();
        theirs->mRefCount = count;
        static_cast<cGZPersistResourceKeyFilter *>(ours)->mRefCount = count;
        const uint32_t key[4] = {count, 1, 2, 3};
        if (!ours->IsKeyIncluded(key)) ctx.Fail("a key is not accepted");
        SetTable(theirs, ctx.image.At<void>(cGZPersistResourceKeyFilter::kVTable));

        deletes.Begin();
        const uint32_t ra = original(theirs);
        deletes.End();
        const bool freedA = deletes.Is(0, theirs, 8);
        const uint32_t countA = theirs->mRefCount;
        deletes.Release();

        deletes.Begin();
        const uint32_t rb = ours->Release();
        deletes.End();
        const bool freedB = deletes.Is(0, ours, 8);
        const uint32_t countB = static_cast<cGZPersistResourceKeyFilter *>(ours)->mRefCount;
        deletes.Release();

        ++ctx.cases;
        if (ra != rb || freedA != freedB || countA != countB)
            ctx.Fail("count %u: %u freed %d left %u, original %u freed %d left %u", count, rb, freedB, countB, ra, freedA, countA);
        if (!freedA) ::operator delete(theirs, sizeof(*theirs));
        if (!freedB) ::operator delete(ours, sizeof(cGZPersistResourceKeyFilter));
    }
}
