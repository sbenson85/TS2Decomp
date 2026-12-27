// Differential tests of four small classes the scene graph COM directors make (lane 261226h): on the node, extension,
// string pool, reader and writer fakes of tests/sgfx.h. (The five shader parts: tests/sg_com_director_shaders.cpp.) Each
// side's object comes from its own factory and is driven through its own vtables.
//
//   FindAttributeNodes_Slots  random calls on the traversal over a random tree of nodes whose GetEventAttribute (14, a
//                             hidden record) answers a count per attribute id. RVAs: the factory 0xa96050, constructors
//                             0xa95f80 / 0xa95f70, destructors 0xa95fd0 / 0xa95fc0 / 0xa96020, QueryInterface 0xa96080
//                             (0xa95d60), Release 0xa960c0, Visit 0xa960e0, Clear 0x176f00 (thunk 0xa96040).
//   QueryAnyStrategy_Slots    0xac69f0: random calls over nodes that answer the two intersection questions. RVAs:
//                             0xac6940, 0xac6960, 0xac6970, 0xac6990, 0xac69c0, 0xac6a20, 0xac6a50, 0xac6a60.
//   ObjectShadowFilter_Slots  0x2c0ff0: random calls over chains of nodes, some of them object nodes (cIObject, whose
//                             count is a virtual base's) with owners of random ids. RVAs: 0x2c02e0, 0x2c0a00, 0x2c0be0,
//                             0x2c10c0, 0x2c1170, 0x2c11b0.
//   TagExtension_Slots        0xa964b0: random calls through the extension's three faces, the pool's counts compared.
//                             RVAs: 0xa962d0, 0xa961c0, 0xa96390, 0xa963f0, 0xa96420, 0xa964a0, 0xa96550, 0xa965a0,
//                             0xa96700, 0xa967b0, 0xa967f0, 0xa968a0, and the vtordisp thunks of the vtables 0xe74c18 /
//                             0xe74c88 (0xa96410, 0xa9648e, 0xa96536, 0xa96541, 0xa966e6, 0xa966f1, 0xa967a1, 0xa967d0).
//
// Narrowed:
// 0xa960e0: the answer of a visit to a node without children is not compared: the original leaves the loop at 0xa96176
//   with eax still holding GetChildren's hidden record, a stack address (nothing sets eax before 0xa961ae). No caller
//   reads it: a traversal's result is its list.
#include "difftest.h"
#include "free_recorder.h"
#include "fuzz_helpers.h"
#include "sgfx.h"
#include "test_helpers.h"
#include "vt_pairs.h"

#include "rz/cRZString.h"
#include "sg/cFindAttributeNodesTraversal.h"
#include "sg/cObject.h"
#include "sg/cObjectShadowQueryFilter.h"
#include "sg/cQueryAnyStrategy.h"
#include "sg/cTagExtension.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <random>

namespace {

using namespace nGZSceneGraph;
using drawfx::Fake;
using drawfx::Note;
using drawfx::P;

constexpr uint32_t kObjectTag = 0x7a000000;
using FactoryFn = cIGZUnknown *(__cdecl *)();

template <class T> T *As(Fake &f) { return reinterpret_cast<T *>(&f); }

// Our compiler tables, paired with the game's: read off an object of ours that lives as long as the run.
template <class T, size_t kFace = 0> const void *OurTable()
{
    alignas(8) static uint8_t block[sizeof(T)];
    static const T *const probe = new (block) T;
    static_cast<void>(probe);
    const void *table;
    std::memcpy(&table, block + kFace, sizeof table);
    return table;
}
const vtpair::Entry kClassPairs[] = {
    {"cFindAttributeNodesTraversal", 0xe74b0c, &OurTable<cFindAttributeNodesTraversal>},
    {"cQueryAnyStrategy", 0xe782e4, &OurTable<cQueryAnyStrategy>},
    {"cObjectShadowQueryFilter", 0xdb569c, &OurTable<nTSSG::cObjectShadowQueryFilter>},
    {"cTagExtension", 0xe74bf0, &OurTable<cTagExtension>},
    {"cTagExtension_referent", 0xe74bf8, &OurTable<cTagExtension, 0xc>},
    {"cTagExtension_extension", 0xe74c18, &OurTable<cTagExtension, 0x24>},
    {"cTagExtension_tag", 0xe74c88, &OurTable<cTagExtension, 0x2c>},
};
REGISTER_VT_PAIRS(kClassPairs);

// The first word of an object just made is that side's own table.
void NoteTable(difftest::Context &ctx, bool original, const void *object, uint32_t gameRva)
{
    const uint32_t word = *static_cast<const uint32_t *>(object);
    if (!vtpair::IsTableOf(word, original ? vtpair::Side::Original : vtpair::Side::Ours, gameRva))
        ctx.Fail("%s: the object's table is %08x, not 0x%x's", original ? "original" : "ours", word, gameRva);
}

// The run's generator, moved on by the seed offset (TS2_SEED_OFFSET).
std::mt19937 Seeded(uint32_t seed, uint32_t salt) { return std::mt19937((seed + fuzz::SeedOffset()) * 2654435761u + salt); }
void Reseed(std::mt19937 &rng) { rng = std::mt19937(rng() + fuzz::SeedOffset() * 7919u); }

void Step(difftest::Context &ctx, int k, unsigned op)
{
    Note("op", op);
    char step[32];
    std::snprintf(step, sizeof step, "step %d, op %u", k, op);
    sgfx::MarkStep(ctx, step);
}

// QueryInterface over the iids, each answer noted and given back.
template <size_t N> void Query(cIGZUnknown *object, const uint32_t (&iids)[N], std::mt19937 &rng)
{
    const uint32_t iid = iids[rng() % N];
    void *out = nullptr;
    const bool r = object->QueryInterface(iid, rng() % 8 ? &out : nullptr);
    Note("query", {iid, uint32_t(r), drawfx::Norm(P(out))});
    if (out) Note("query release", object->Release());
}

// The last references dropped; the block must be freed once.
void DropAll(cIGZUnknown *object)
{
    difftest::FreeRecorder freed;
    const uint32_t left = object->Release();
    freed.Stop();
    Note("last release", {left, uint32_t(freed.Freed(object))});
}

// ---- cFindAttributeNodesTraversal ----
enum : unsigned { kFlags, kNext, kFirstChild, kEnd, kCountA, kCountB, kKind };
constexpr uint32_t kAttributeA = 0x1d05597b, kAttributeB = 0x7b54c99c;
constexpr unsigned kMaxNodes = 10;
unsigned gFoundNodes; // what the traversals listed, both sides
Fake gNodes[kMaxNodes];
unsigned gCount;

uint32_t NodeTestFlag(Fake &f, const uint32_t *a) { return 0xab00u | ((f.value[kFlags] >> (a[0] & 31)) & 1); }
uint32_t NodeNext(Fake &f, const uint32_t *) { return f.value[kNext]; }
uint32_t NodeChildren(Fake &f, const uint32_t *a)
{
    auto *const out = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    out[0] = out[1] = f.value[kFirstChild];
    out[2] = f.value[kEnd];
    return a[0];
}
uint32_t NodeAttribute(Fake &f, const uint32_t *a)
{
    auto *const out = reinterpret_cast<nGZEvent::cEventAttribute *>(uintptr_t(a[0]));
    const uint32_t count = a[1] == kAttributeA ? f.value[kCountA] : a[1] == kAttributeB ? f.value[kCountB] : 0;
    *out = {a[1], "", count, 7, 9, 4}; // every other word is not 0: only the count decides
    return a[0];
}
uint32_t NodeAccept(Fake &f, const uint32_t *a)
{
    auto *const t = reinterpret_cast<cICompositionTreeTraversal *>(uintptr_t(a[0]));
    auto *const node = As<cICompositionTreeNode>(f);
    switch (f.value[kKind]) {
    case 0: return t->Visit(node);
    case 1: return t->VisitTransform(node);
    case 2: return t->VisitResource(node);
    case 3: return t->VisitPartition(node);
    case 4: return t->VisitScene(node);
    default: return t->VisitExplicitBound(node);
    }
}

void BuildTree(uint32_t seed, drawfx::Cells &)
{
    std::mt19937 rng = Seeded(seed, 11);
    gCount = 1 + rng() % kMaxNodes;
    int lastChild[kMaxNodes];
    for (unsigned i = 0; i < gCount; ++i) {
        lastChild[i] = -1;
        Fake &n = gNodes[i];
        sgfx::MakeNode(n, 100 + i);
        n.On(14, &NodeAttribute);
        n.On(30, &NodeAccept);
        n.On(38, &NodeNext);
        n.On(42, &NodeChildren);
        n.On(48, &NodeTestFlag);
        static const uint32_t counts[] = {0, 0, 1, 2, 0x80000000, 0xffffffff};
        n.value[kFlags] = rng() & rng();
        n.value[kCountA] = counts[rng() % 6];
        n.value[kCountB] = counts[rng() % 6];
        n.value[kKind] = rng() % 6;
        n.value[kNext] = n.value[kFirstChild] = n.value[kEnd] = 0;
        if (i == 0) continue;
        const unsigned parent = rng() % i;
        if (lastChild[parent] >= 0)
            gNodes[lastChild[parent]].value[kNext] = P(&n);
        else
            gNodes[parent].value[kFirstChild] = P(&n);
        lastChild[parent] = int(i);
    }
    // A range's end: now and then a later sibling, else null.
    for (unsigned i = 0; i < gCount; ++i) {
        uint32_t at = gNodes[i].value[kFirstChild];
        if (!at || rng() % 3) continue;
        for (unsigned skip = rng() % 3; skip && reinterpret_cast<Fake *>(uintptr_t(at))->value[kNext]; --skip)
            at = reinterpret_cast<Fake *>(uintptr_t(at))->value[kNext];
        gNodes[i].value[kEnd] = at;
    }
}

void DumpList(cIFindAttributeNodesTraversal *t)
{
    Note("list", {t->Count(), t->GetAttributeId()});
    gFoundNodes += t->Count();
    for (uint32_t i = 0; i < t->Count(); ++i) Note("at", drawfx::Norm(P(t->At(i))));
    for (unsigned i = 0; i < gCount; ++i) Note("node refs", uint32_t(gNodes[i].refs));
}

// A visit's answer: the end of the node's child range, compared only when the range is not empty (0xa96176).
void NoteVisit(const char *what, const cICompositionTreeNode *node, uint32_t answer)
{
    const Fake &f = *reinterpret_cast<const Fake *>(node);
    Note(what, f.value[kFirstChild] == f.value[kEnd] ? 0xe : drawfx::Norm(answer));
}

void OperateTraversal(cIFindAttributeNodesTraversal *t, unsigned op, std::mt19937 &rng)
{
    static const int32_t filters[] = {-1, -1, 0, 1, 2, 3, 7, 31, int32_t(0x80000000)};
    static const uint32_t ids[] = {kAttributeA, kAttributeB, kAttributeA, 0, 5};
    static const uint32_t iids[] = {cIFindAttributeNodesTraversal::kIid, 1, 0xc51851eb, 0x9d054f52, 0, 0x5ca10ca0};
    auto *const node = As<cICompositionTreeNode>(gNodes[rng() % gCount]);
    switch (op) {
    case 0: t->SetFilter(filters[rng() % 9]); break;
    case 1:
    case 2: t->SetAttributeId(ids[rng() % 5]); break;
    case 3: NoteVisit("traverse", node, t->Traverse(node)); break;
    case 4: NoteVisit("visit", node, t->Visit(node)); break;
    case 5: NoteVisit("visit transform", node, t->VisitTransform(node)); break;
    case 6: NoteVisit("slot 6", node, t->VisitBounded(node)); break;
    case 7: NoteVisit("slot 8", node, t->VisitShapeRef(node)); break;
    case 8: NoteVisit("slot 11", node, t->VisitViewerRef(node)); break;
    case 9: NoteVisit("light ref", node, t->VisitLightRef(node)); break;
    case 10:
        if (rng() % 2) t->Clear();
        DumpList(t);
        break;
    case 11: Query(t, iids, rng); break;
    default: Note("counts", {t->AddRef(), t->Release()}); break;
    }
}

// ---- cQueryAnyStrategy ----
void BuildBounded(uint32_t seed, drawfx::Cells &)
{
    std::mt19937 rng = Seeded(seed, 23);
    gCount = 4;
    for (unsigned i = 0; i < gCount; ++i) {
        sgfx::MakeFlagNode<sgfx::kBoundedNode>(gNodes[i], 100 + i);
        // The answers are in al; the rest of the word is rubbish the caller must not read.
        gNodes[i].Returns(73, 0x7700u | (rng() % 3 == 0));
        gNodes[i].Returns(74, 0x7700u | (rng() % 3 == 0));
    }
}

unsigned gTaken; // the true answers, both sides
void OperateStrategy(cIQueryAnyStrategy *s, unsigned op, std::mt19937 &rng)
{
    static const uint32_t iids[] = {1, cIQueryAnyStrategy::kIid, 0xea5f7522, 0x2a5fe3e7, 0, 0xca674e91};
    auto *const node = As<cIBoundedNode>(gNodes[rng() % gCount]);
    switch (op) {
    case 0:
        Note("shape", s->VisitShape(node, reinterpret_cast<nGZCompGeom::cIBound *>(uintptr_t(0x31)),
                                    reinterpret_cast<const AffineTransform3 *>(uintptr_t(0x32))));
        break;
    case 1: Note("line", s->VisitLinear(node, As<nGZCompGeom::cILinear3>(gNodes[3]))); break;
    case 2: s->Reset(); break;
    case 3: {
        const bool found = s->TakeFound();
        gTaken += found;
        Note("take", found);
        break;
    }
    case 4: Query(s, iids, rng); break;
    default: Note("counts", {s->AddRef(), s->Release()}); break;
    }
    Note("found", s->IsFound());
}

// ---- cObjectShadowQueryFilter ----
// A cIObject face as a compiler lays it out: its vtable, a vbptr whose table's second word is the way to the aggregate
// base, where it is released.
struct Aggregate {
    void **vt;
    uint32_t id;
    int32_t refs;
};
struct ObjectFace {
    void **vt;
    const int32_t *vbptr;
    int32_t vbtable[2];
    void *owner;
    Aggregate aggregate;
};
struct Owner {
    void **vt;
    uint32_t id;
    uint32_t objectId;
};
constexpr unsigned kObjectWord = 4; // a node's object face (its referent word, unused here)
void *gFaceTable[135], *gAggregateTable[20], *gOwnerTable[64];
ObjectFace gObjects[6];
Owner gOwners[3];

void __fastcall Unexpected(void *, void *) { Note("unexpected slot", 0u); }
uint32_t __fastcall AggregateRelease(Aggregate *self, void *)
{
    Note("object release", self->id);
    return uint32_t(--self->refs);
}
void *__fastcall FaceGetOwner(ObjectFace *self, void *)
{
    Note("get owner", self->aggregate.id);
    return self->owner;
}
uint32_t __fastcall OwnerGetObjectId(Owner *self, void *)
{
    Note("object id", self->id);
    return self->objectId; // the id is the low word
}
// The node's QueryInterface: the object face, counted, when the node has one.
uint32_t NodeQuery(Fake &f, const uint32_t *a)
{
    if (a[0] != nTSSG::cIObject::kIid || !f.value[kObjectWord]) return 0xcc00;
    auto *const face = reinterpret_cast<ObjectFace *>(uintptr_t(f.value[kObjectWord]));
    ++face->aggregate.refs;
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[1])), &face, sizeof face);
    return 0xcc01;
}

void BuildChain(uint32_t seed, drawfx::Cells &)
{
    std::mt19937 rng = Seeded(seed, 37);
    for (auto *table : {&gFaceTable[0], &gAggregateTable[0], &gOwnerTable[0]}) {
        const size_t count = table == gFaceTable ? 135 : table == gAggregateTable ? 20 : 64;
        for (size_t i = 0; i < count; ++i) table[i] = reinterpret_cast<void *>(&Unexpected);
    }
    gFaceTable[120] = reinterpret_cast<void *>(&FaceGetOwner);
    gAggregateTable[2] = reinterpret_cast<void *>(&AggregateRelease);
    gOwnerTable[47] = reinterpret_cast<void *>(&OwnerGetObjectId);
    static const uint32_t ids[] = {5, 6, 0xffff, 0x8005, 0x10005, 0x20006, 0};
    for (unsigned i = 0; i < 3; ++i) gOwners[i] = {gOwnerTable, 300 + i, ids[rng() % 7]};
    gCount = 1 + rng() % 6;
    for (unsigned i = 0; i < gCount; ++i) {
        Fake &n = gNodes[i];
        sgfx::MakeFlagNode<sgfx::kBoundedNode>(n, 100 + i);
        n.On(0, &NodeQuery);
        n.value[sgfx::kFlagsWord] = rng() % 6 ? rng() & ~0x100u : rng() | 0x100u; // flag 8: hidden from the shadow viewer
        sgfx::SetWord(n, sgfx::kParentWord, i + 1 < gCount ? &gNodes[i + 1] : nullptr);
        ObjectFace &o = gObjects[i];
        o.vt = gFaceTable;
        o.vbptr = o.vbtable;
        o.vbtable[0] = -4;
        o.vbtable[1] = int32_t(P(&o.aggregate) - P(&o.vbptr));
        o.owner = rng() % 4 ? &gOwners[rng() % 3] : nullptr;
        o.aggregate = {gAggregateTable, 200 + i, 1};
        n.value[kObjectWord] = rng() % 2 ? P(&o) : 0;
    }
    drawfx::AddRange(gObjects, sizeof gObjects, 0x79000000);
}

unsigned gAnswers[2]; // refused, accepted, both sides
void OperateFilter(nTSSG::cIObjectShadowQueryFilter *f, unsigned op, std::mt19937 &rng)
{
    static const uint32_t iids[] = {1, nTSSG::cIObjectShadowQueryFilter::kIid, 0x8a67504e, 0x8a886a94, 0, 0xfa1c39ed};
    static const int32_t ids[] = {5, 6, -1, 0xffff, int32_t(0xffff8005), 0x8005, 0x10005, 0};
    switch (op) {
    case 0:
    case 1:
    case 2:
    case 3: {
        const bool accepted = f->Accept(As<cIBoundedNode>(gNodes[rng() % gCount]), nullptr);
        ++gAnswers[accepted];
        Note("accept", accepted);
        break;
    }
    case 4:
    case 5: f->SetObjectId(ids[rng() % 8]); break;
    case 6: Query(f, iids, rng); break;
    default: Note("counts", {f->AddRef(), f->Release()}); break;
    }
}

// ---- cTagExtension ----
const char *const kTexts[] = {"root", "Root", "a longer tag, past the small string", "", "root", "blend"};
Fake gOwner, gOther;

void BuildExtensionWorld(uint32_t seed, drawfx::Cells &cells)
{
    std::mt19937 rng = Seeded(seed, 53);
    sgfx::gPool.Reset(cells);
    sgfx::gReader.Reset();
    sgfx::gWriter.Reset();
    for (int i = 0; i < 8; ++i) sgfx::gReader.Version(1 + rng() % 3).Text(kTexts[rng() % 6]);
    sgfx::MakeNode(gOwner, 100);
    sgfx::MakeExtension(gOther, 200);
}

struct Extension {
    cIExtension *base;
    cITagExtension *tag;
    cIGZPersistSerializableReferent *referent;
};

Extension FacesOf(cIExtension *base)
{
    Note("count", base->AddRef());
    void *face = nullptr;
    const bool r = base->QueryInterface(cITagExtension::kIid, &face);
    Note("tag face", {uint32_t(r), P(face) - P(base)}); // a clone's address is the heap's
    return {base, static_cast<cITagExtension *>(face), base->GetPersistReferent()};
}

void DumpTag(cITagExtension *tag)
{
    sgfx::NoteText("text", tag->GetTagText());
    Note("hash", tag->GetTagHash());
}

void DropExtension(const Extension &e)
{
    Note("face release", e.base->Release());
    difftest::FreeRecorder freed;
    const uint32_t left = e.base->Release();
    freed.Stop();
    Note("last release", {left, uint32_t(freed.Count())});
}

void OperateExtension(const Extension &e, unsigned op, std::mt19937 &rng)
{
    static const uint32_t iids[] = {cITagExtension::kIid, cIExtension::kIid, 0x5b0aaa74, 0xbb11a53e, 0x3b253dc7, 1, 0x12345678};
    switch (op) {
    case 0:
    case 1: {
        const unsigned which = rng() % 7;
        e.tag->SetTagText(which < 6 ? kTexts[which] : nullptr);
        break;
    }
    case 2: { // QueryInterface through either face, given back through the base (the tag face's slots are its own)
        const uint32_t iid = iids[rng() % 7];
        void *out = nullptr;
        void **const to = rng() % 8 ? &out : nullptr;
        const bool r = rng() % 2 ? e.base->QueryInterface(iid, to) : e.referent->QueryInterface(iid, to);
        Note("query", {iid, uint32_t(r), drawfx::Norm(P(out))});
        if (out) Note("query release", e.base->Release());
        break;
    }
    case 3: Note("kind of", e.base->IsKindOf(iids[rng() % 7])); break;
    case 4:
        sgfx::NoteText("type name", e.base->GetTypeName());
        Note("persistent", e.base->IsPersistent());
        break;
    case 5: {
        const Extension copy = FacesOf(e.base->Clone());
        DumpTag(copy.tag);
        if (rng() % 2) copy.tag->SetTagText(kTexts[rng() % 6]);
        DumpTag(e.tag);
        DropExtension(copy);
        break;
    }
    case 6: {
        cPersistTypeInfo info = e.referent->GetTypeInfo();
        sgfx::NoteTypeInfo("type info", &info);
        if (info.mName) Note("name release", info.mName->Release());
        break;
    }
    case 7:
    case 8:
    case 9:
    case 10: { // the record's name is let go: no block is left over
        difftest::AllocationCounter counter;
        if (op < 9)
            e.referent->Read(reinterpret_cast<ifaces::cIGZPersistReader *>(&sgfx::gReader.fake));
        else
            e.referent->Write(reinterpret_cast<ifaces::cIGZPersistWriter *>(&sgfx::gWriter.fake));
        counter.Stop();
        Note("blocks left", uint32_t(counter.Blocks()));
        break;
    }
    default: {
        cIObjectGraphNode *const owner = rng() % 3 ? As<cIObjectGraphNode>(gOwner) : nullptr;
        e.base->SetOwner(owner);
        Note("owner", drawfx::Norm(P(e.base->GetOwner())));
        break;
    }
    }
    DumpTag(e.tag);
}

} // namespace

DIFF_TEST(FindAttributeNodes_Slots, 0xa96050)
{
    gFoundNodes = 0;
    sgfx::CheckSides(ctx, "slots", fuzz::SeedCount(200), BuildTree, [&](bool original, std::mt19937 &rng) {
        Reseed(rng);
        cIGZUnknown *const made = original ? ctx.Original<FactoryFn>(0xa96050)() : cFindAttributeNodesTraversal::Create();
        auto *const t = static_cast<cIFindAttributeNodesTraversal *>(made);
        NoteTable(ctx, original, t, 0xe74b0c);
        drawfx::AddRange(t, 0x1c, kObjectTag);
        Note("first count", t->AddRef());
        DumpList(t);
        auto *const root = As<cICompositionTreeNode>(gNodes[0]);
        NoteVisit("unfiltered", root, t->Visit(root)); // the id and filter it starts with
        for (int k = 0; k < 40; ++k) {
            const unsigned op = rng() % 13;
            Step(ctx, k, op);
            OperateTraversal(t, op, rng);
            if (k % 8 == 7) DumpList(t);
            if (t->Count() > 400) t->Clear();
        }
        DumpList(t);
        DropAll(t);
        for (unsigned i = 0; i < gCount; ++i) Note("node refs", uint32_t(gNodes[i].refs));
    });
    fuzz::RequireOccurred(ctx, "a node was listed", gFoundNodes, 100);
}

DIFF_TEST(QueryAnyStrategy_Slots, 0xac69f0)
{
    gTaken = 0;
    sgfx::CheckSides(ctx, "slots", fuzz::SeedCount(100), BuildBounded, [&](bool original, std::mt19937 &rng) {
        Reseed(rng);
        cIGZUnknown *const made = original ? ctx.Original<FactoryFn>(0xac69f0)() : cQueryAnyStrategy::Create();
        auto *const s = static_cast<cIQueryAnyStrategy *>(made);
        NoteTable(ctx, original, s, 0xe782e4);
        drawfx::AddRange(s, 0xc, kObjectTag);
        Note("first", {s->AddRef(), uint32_t(s->IsFound())});
        for (int k = 0; k < 40; ++k) {
            const unsigned op = rng() % 6;
            Step(ctx, k, op);
            OperateStrategy(s, op, rng);
        }
        DropAll(s);
    });
    fuzz::RequireOccurred(ctx, "a find was taken", gTaken, 50);
}

DIFF_TEST(ObjectShadowFilter_Slots, 0x2c0ff0)
{
    gAnswers[0] = gAnswers[1] = 0;
    sgfx::CheckSides(ctx, "slots", fuzz::SeedCount(400), BuildChain, [&](bool original, std::mt19937 &rng) {
        Reseed(rng);
        cIGZUnknown *const made = original ? ctx.Original<FactoryFn>(0x2c0ff0)() : nTSSG::cObjectShadowQueryFilter::Create();
        auto *const f = static_cast<nTSSG::cIObjectShadowQueryFilter *>(made);
        NoteTable(ctx, original, f, 0xdb569c);
        drawfx::AddRange(f, 0xc, kObjectTag);
        Note("first count", f->AddRef());
        Note("accept at first", f->Accept(As<cIBoundedNode>(gNodes[0]), nullptr)); // the id it starts with
        for (int k = 0; k < 24; ++k) {
            const unsigned op = rng() % 8;
            Step(ctx, k, op);
            OperateFilter(f, op, rng);
        }
        for (unsigned i = 0; i < gCount; ++i) Note("object refs", uint32_t(gObjects[i].aggregate.refs));
        DropAll(f);
    });
    fuzz::RequireOccurred(ctx, "a node was refused", gAnswers[0], 50);
    fuzz::RequireOccurred(ctx, "a node was accepted", gAnswers[1], 50);
}

DIFF_TEST(TagExtension_Slots, 0xa964b0)
{
    const sgfx::RegistryScope registry(sgfx::kNodeRegistry);
    sgfx::CheckSides(ctx, "slots", fuzz::SeedCount(150), BuildExtensionWorld, [&](bool original, std::mt19937 &rng) {
        Reseed(rng);
        cIGZUnknown *const made = original ? ctx.Original<FactoryFn>(0xa964b0)() : cTagExtension::Create();
        cIExtension *const base = static_cast<cIExtension *>(made);
        drawfx::AddRange(reinterpret_cast<uint8_t *>(base) - 0x24, 0x34, kObjectTag);
        const Extension e = FacesOf(base);
        NoteTable(ctx, original, reinterpret_cast<const uint8_t *>(base) - 0x24, 0xe74bf0);
        NoteTable(ctx, original, e.referent, 0xe74bf8);
        NoteTable(ctx, original, e.base, 0xe74c18);
        NoteTable(ctx, original, e.tag, 0xe74c88);
        DumpTag(e.tag);
        for (int k = 0; k < 30; ++k) {
            const unsigned op = rng() % 12;
            Step(ctx, k, op);
            OperateExtension(e, op, rng);
            if (k % 8 == 7) sgfx::gPool.NoteCounts();
        }
        DropExtension(e);
        sgfx::gPool.NoteCounts();
        sgfx::gReader.NoteNames();
    });
}
