// Differential tests of nTSSG::cObject's construction and tables (lane 261126ab; src/sg/cObjectClass.*).
//
// SG_ObjectClass: the director's creator (0x25c6b0, ours cObject::Create) builds an object on each side; every word of it
// is compared (our vtables and vbtables recorded as the image's of the same face, VTFACES below; pointers by what they
// point at) and the map head's links. Then a few drawn calls through the hooked entries (QueryInterface 0x2639b0,
// GetTypeInfo 0x269c30, ReadState 0x263020 against cObjectAdapters'), and the object is destroyed one of four ways: the
// deleting destructor (0x257f30, ours the adapter or our table's slot 0) with flag 1 or 0, or the last Release through the
// aggregate or the cIObject face (each side's own tables). The deletes (block, size) are compared.
//
// SG_ObjectClass_Lifetime: the constructor (0x2571d0) with the most-derived flag 1 or 0 (0: as a derived class's
// constructor calls it, the vbptrs already set), then the members filled (the owner, shadow and held links, a short or
// heap name, segments, segment names, 0-3 cutouts) and the destructor 0x257b30 against ours. Compared: the constructed
// words, the order of the links' releases and every delete, in order (which block, the size).
//
// SG_ObjectClass_Slots: our object through the image's tables (written over ours at all seven faces) against our own
// tables; every slot listed in kOps first, then drawn ones; checks that no slot of our seven tables is in the image.
//
// The allocations come from one heap on both sides (the image's operator new 0x824632 jumps to ours), poisoned with a
// drawn byte (heappoison) so a word one side leaves unwritten shows.
//
// Not compared (the original does not define more, or nothing reads it):
//   - the object's memory after its destructor ran: nothing reads a destroyed cObject (the deleting destructor frees it;
//     a derived class's destructor calls 0x257b30 last, after its own members);
//   - the byte results' upper bits (the callers read al).
// Narrowing (notes/decisions.md, 2026-11-26 destructor rule): no link's Release throws (the game's never do).
// Not covered: SG_ObjectClass_Slots calls no slot that reaches the Bodies groups' heavier functions (model loading,
// placement, primitives): those are verified at their own RVAs by the groups' tests; here the tables' dispatch to them is
// the same symbol both ways (slotaudit, tools/slotaudit.py).
#include "code_patch.h"
#include "heap_poison.h"
#include "sgfx.h"
#include "vt_pairs.h"
#include "vtable_faces.h"

#include "sg/cObjectClass.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <string>

#define OC_TABLES(X)                                                                                                    \
    X(OcPrimary,                                                                                                        \
      "??_7cObject@nTSSG@@6B?$cAbstractBehaviorTypeST@VcIObjectV@nTSSG@@UcObjectBehaviorTraits@2@@nGZEvent@@@",        \
      0xdb0424)                                                                                                         \
    X(OcPersist, "??_7cObject@nTSSG@@6BcIGZPersistSerializableReferent@@@", 0xdb045c)                                   \
    X(OcPlaceable, "??_7cObject@nTSSG@@6BcIPlaceable@1@@", 0xdb047c)                                                    \
    X(OcSpatial, "??_7cObject@nTSSG@@6BcISpatialDataSource@1@@", 0xdb04a0)                                              \
    X(OcIllumination, "??_7cObject@nTSSG@@6BcIIlluminationDataSource@1@@", 0xdb04c8)                                    \
    X(OcAggregate, "??_7cObject@nTSSG@@6BcIEdithObjectAggregate@@@", 0xdb04e0)                                          \
    X(OcFace, "??_7cObject@nTSSG@@6BcIBoundedNode@nGZSceneGraph@@@", 0xdb0534)                                          \
    X(OcVbtable, "??_8cObject@nTSSG@@7BcIObjectV@1@@", 0xdb0750)                                                        \
    X(OcFaceVbtable, "??_8cObject@nTSSG@@7BcIObject@1@@", 0xdb075c)
VTFACES_TABLES(OC_TABLES);

namespace {

using drawfx::Fake;
using drawfx::Ret;
using drawfx::Slot;
using nTSSG::cObject;
using nTSSG::cObjectMembers;

struct At {
    unsigned slot;
    Slot s;
};
template <size_t N, size_t K> constexpr std::array<Slot, N> Plain(const At (&at)[K])
{
    std::array<Slot, N> t{};
    for (Slot &s : t) s = {0, Ret::Int, false, "", ""};
    for (const At &a : at) t[a.slot] = a.s;
    return t;
}
constexpr const char *kDeclared = drawfx::kTestTable;

#define OC_UNKNOWN_SLOTS                                                                                                \
    {0, {2, Ret::Int, true, "QueryInterface", "ua"}}, {1, {0, Ret::Int, true, "AddRef", ""}},                            \
        {2, {0, Ret::Int, true, "Release", ""}}
// A counted link: the held object's aggregate, the edith object SetEdithObject is handed.
constexpr At kLinkAt[] = {OC_UNKNOWN_SLOTS};
constexpr auto kLinkSlots = Plain<3>(kLinkAt);
constexpr drawfx::Iface kLink{"Link", 3, kLinkSlots.data(), false, kDeclared};
// cIShadow (+0x8c): slot 19 IsEnabled.
constexpr At kShadowAt[] = {OC_UNKNOWN_SLOTS, {19, {0, Ret::Int, true, "IsEnabled", ""}}};
constexpr auto kShadowSlots = Plain<20>(kShadowAt);
constexpr drawfx::Iface kShadow{"cIShadow", 20, kShadowSlots.data(), false, kDeclared};
// ifaces::cTSObject (the owner +0x88): what SetHolderId asks it.
constexpr At kOwnerAt[] = {OC_UNKNOWN_SLOTS,
                           {47, {0, Ret::Int, true, "GetObjectId", ""}},
                           {66, {0, Ret::Int, true, "Slot66", ""}},
                           {98, {0, Ret::Int, true, "ObjectKind", ""}}};
constexpr auto kOwnerSlots = Plain<99>(kOwnerAt);
constexpr drawfx::Iface kOwner{"cTSObject", 99, kOwnerSlots.data(), false, kDeclared};
// The traversal Accept is handed (slot 6 the plain visit) and the visitor it answers (slot 16).
constexpr At kTraversalAt[] = {OC_UNKNOWN_SLOTS, {6, {1, Ret::Int, true, "VisitBounded", "a"}}};
constexpr auto kTraversalSlots = Plain<7>(kTraversalAt);
constexpr drawfx::Iface kTraversal{"cICompositionTreeTraversal", 7, kTraversalSlots.data(), false, kDeclared};
constexpr At kVisitorAt[] = {OC_UNKNOWN_SLOTS, {16, {1, Ret::Int, true, "Visit", "a"}}};
constexpr auto kVisitorSlots = Plain<17>(kVisitorAt);
constexpr drawfx::Iface kVisitor{"ObjectVisitor", 17, kVisitorSlots.data(), false, kDeclared};
// cIGZIStream (ReadState): the words, and the header text (left empty).
constexpr At kStreamAt[] = {{8, {1, Ret::Int, true, "GetSint32", "a"}},
                            {9, {1, Ret::Int, true, "GetUint32", "a"}},
                            {15, {1, Ret::Int, true, "GetGZStr", "a"}}};
constexpr auto kStreamSlots = Plain<16>(kStreamAt);
constexpr drawfx::Iface kStream{"cIGZIStream", 16, kStreamSlots.data(), false, kDeclared};

constexpr uint32_t kSize = cObject::kSize;
constexpr uint32_t kObjectTag = 0x7b000000, kBlockTag = 0x7b100000, kHeldTag = 0x7b200000;
constexpr uint32_t kHeldFace = 8, kHeldAggregate = 0x18;

// The held object (+0x90): a cIObject face whose vbptr places its aggregate (the destructor releases it through that).
struct alignas(16) Held {
    uint8_t bytes[0x20];
    int32_t vbtable[3];
};

struct World {
    alignas(16) uint8_t block[kSize + 0x14]; // the lifetime test's object
    Held held;
    Fake owner, shadow, heldAggregate, edith, traversal, visitor, stream;
    uint32_t words[4]; // the stream's words
    unsigned word;
};
World gw;
difftest::Context *gCtx;
shape::DeleteRecorder *gDeletes;

void *__cdecl GameNew(size_t n) { return ::operator new(n); }

uint32_t Word(const void *p, uint32_t off)
{
    uint32_t w;
    std::memcpy(&w, static_cast<const uint8_t *>(p) + off, 4);
    return w;
}
bool InImage(const void *p)
{
    const auto at = reinterpret_cast<uintptr_t>(p);
    return at >= reinterpret_cast<uintptr_t>(GameAddress<void>(0x1000)) &&
           at < reinterpret_cast<uintptr_t>(GameAddress<void>(0x1200000));
}
uint32_t VtWord(uint32_t w) { return VTFACES_MAP(OC_TABLES, w, w); }

void ResetFakes()
{
    gw.owner.Reset<kOwner>(100);
    gw.shadow.Reset<kShadow>(101);
    gw.heldAggregate.Reset<kLink>(102);
    gw.edith.Reset<kLink>(103);
    gw.traversal.Reset<kTraversal>(104);
    gw.visitor.Reset<kVisitor>(105);
    gw.stream.Reset<kStream>(106);
}

// The object's words (in notes of eight, each led by its offset, so a report names the place): a table of ours as the
// image's, the pointer members by what they point at, the rest as they are.
void NoteObject(const char *label, const uint8_t *self)
{
    const bool heapName = Word(self, 0xb4) > 15;
    for (uint32_t row = 0; row < kSize; row += 0x20) {
        drawfx::Call c;
        c.note = label;
        c.words.push_back(row);
        for (uint32_t at = row; at < row + 0x20 && at < kSize; at += 4) {
            const uint32_t w = Word(self, at), mapped = at == 0x9c && vtpair::IsTable(w, 0xd9b470) ? 0xd9b470u : VtWord(w);
            const bool pointer = at == 0x88 || at == 0x8c || at == 0x90 || (at == 0xa0 && heapName) ||
                                 (at >= 0xbc && at <= 0xd0) || at == 0x100;
            c.words.push_back(mapped != w ? mapped : pointer ? drawfx::Ptr(w) : w);
        }
        drawfx::gLog.push_back(std::move(c));
    }
}
// The cutout map's head: its links and colour / nil bytes.
void NoteHead(const uint8_t *self)
{
    const auto *head = reinterpret_cast<const uint8_t *>(uintptr_t(Word(self, 0x100)));
    drawfx::Note("map head", {drawfx::Ptr(Word(head, 0)), drawfx::Ptr(Word(head, 4)), drawfx::Ptr(Word(head, 8)),
                              Word(head, 0xc) & 0xffff, Word(self, 0x104)});
}

// The deletes recorded: each one's block (by role: index into `known`, else 0xff) and size.
void NoteDeletes(const void *const *known, unsigned count)
{
    drawfx::Call c;
    c.note = "deletes";
    c.words.push_back(uint32_t(gDeletes->Count()));
    for (int i = 0; i < gDeletes->Count(); ++i) {
        uint32_t role = 0xff;
        for (unsigned k = 0; k < count; ++k)
            if (known[k] == gDeletes->At(i).block) role = k;
        c.words.push_back(role);
        c.words.push_back(gDeletes->At(i).size);
    }
    drawfx::gLog.push_back(std::move(c));
}

uint32_t GetWord(Fake &, const uint32_t *args)
{
    *reinterpret_cast<uint32_t *>(uintptr_t(args[0])) = gw.word < 4 ? gw.words[gw.word++] : 0u;
    return 1;
}
uint32_t GetText(Fake &, const uint32_t *) { return 1; }

using Ctor = void *(__fastcall *)(void *, void *, uint32_t);
using Dtor = void(__fastcall *)(void *, void *);
using DeletingDtor = void *(__fastcall *)(void *, void *, uint32_t);
using Query = bool(__fastcall *)(void *, void *, uint32_t, void **);
using TypeInfo = cPersistTypeInfo *(__fastcall *)(void *, void *, cPersistTypeInfo *);
using ReadStateFn = uint8_t(__fastcall *)(void *, void *, ifaces::cIGZIStream *, uint32_t);

constexpr uint32_t kIids[] = {0x1d517d52, 0x0df8ec21, 0xaae90adb, 0x7a365015, 0xfa1c39ed,
                              0xfa1c39f7, 0x12345678, 0,          0xba477a89};

// ---- SG_ObjectClass ----

void RunCreate(bool original, std::mt19937 &rng)
{
    heappoison::Scope poison(*gCtx, rng() % 2 ? 0xcd : 0x5a);
    void *const face = original ? gCtx->Original<void *(__cdecl *)()>(0x25c6b0)() : cObject::Create();
    auto *const self = static_cast<uint8_t *>(face) - cObject::kObjectFace;
    drawfx::AddRange(self, kSize, kObjectTag);
    drawfx::Note("face", drawfx::Ptr(face));
    NoteObject("created", self);
    NoteHead(self);
    void *const persist = self + 0xc;

    const unsigned calls = rng() % 6;
    for (unsigned i = 0; i < calls; ++i) {
        switch (rng() % 3) {
        case 0: {
            const uint32_t iid = kIids[rng() % std::size(kIids)];
            void *out = nullptr;
            const bool nullOut = rng() % 6 == 0;
            const auto fn = original ? gCtx->Original<Query>(0x2639b0) : &nTSSG::cObjectAdapters::QueryInterface;
            const uint32_t got = fn(persist, nullptr, iid, nullOut ? nullptr : &out);
            drawfx::Note("query", {iid, got & 0xff, drawfx::Ptr(out)});
            break;
        }
        case 1: {
            cPersistTypeInfo info{};
            const auto fn = original ? gCtx->Original<TypeInfo>(0x269c30) : &nTSSG::cObjectAdapters::GetTypeInfo;
            drawfx::Note("type info returns", fn(persist, nullptr, &info) == &info);
            sgfx::NoteTypeInfo("type info", &info);
            break;
        }
        case 2: {
            gw.word = 0;
            gw.words[0] = rng() % 2 ? 0xfa1c39f7u : uint32_t(rng());
            gw.words[1] = rng() % 2 ? uint32_t(rng() % 0xc) : 0x12 + rng() % 3;
            gw.stream.On(8, GetWord);
            gw.stream.On(9, GetWord);
            gw.stream.On(15, GetText);
            const auto fn = original ? gCtx->Original<ReadStateFn>(0x263020) : &nTSSG::cObjectAdapters::ReadState;
            drawfx::Note("read state", fn(face, nullptr, reinterpret_cast<ifaces::cIGZIStream *>(&gw.stream), uint32_t(rng())) & 0xff);
            break;
        }
        }
        NoteObject("after call", self);
    }

    // The end.
    const unsigned end = rng() % 4;
    const bool viaTable = rng() % 2;
    void *const head = reinterpret_cast<void *>(uintptr_t(Word(self, 0x100)));
    uint32_t none[2] = {};
    gDeletes->Release();
    if (end < 2) {
        const uint32_t flag = end == 0 ? 1u : 0u;
        gDeletes->Begin();
        void *got;
        if (original) got = gCtx->Original<DeletingDtor>(0x257f30)(self, nullptr, flag);
        else if (viaTable) {
            none[0] = flag;
            got = reinterpret_cast<void *>(uintptr_t(vtfaces::CallSlot(self, 0, 1, none)));
        } else got = nTSSG::cObjectAdapters::DeletingDestructor(reinterpret_cast<cObject *>(self), nullptr, flag);
        gDeletes->End();
        drawfx::Note("deleting destructor returns self", got == self);
    } else {
        void *const counted = end == 2 ? self + cObject::kAggregateFace : face;
        const uint32_t count = vtfaces::CallSlot(self + cObject::kAggregateFace, 1, 0, none);
        drawfx::Note("count", count);
        for (uint32_t left = count; left > 1; --left) vtfaces::CallSlot(counted, 2, 0, none);
        gDeletes->Begin();
        const uint32_t last = vtfaces::CallSlot(counted, 2, 0, none);
        gDeletes->End();
        drawfx::Note("last release", last);
    }
    const void *const known[] = {self, head};
    NoteDeletes(known, 2);
    gDeletes->Release();
    if (end == 1) ::operator delete(self); // destroyed, not freed
}

// ---- SG_ObjectClass_Lifetime ----

// The map's nodes in order (left, self, right), the head excluded.
void CollectNodes(const uint8_t *node, const uint8_t *head, const void **out, unsigned &n)
{
    if (node == head || n >= 8) return;
    CollectNodes(reinterpret_cast<const uint8_t *>(uintptr_t(Word(node, 0))), head, out, n);
    out[n++] = node;
    CollectNodes(reinterpret_cast<const uint8_t *>(uintptr_t(Word(node, 8))), head, out, n);
}

void MakeString(cRZString *at, const char *text)
{
    at->mVTable = cRZString::VTable();
    ::new (&at->mString) std::string(text);
    at->mRefCount = 0;
}

const char *const kNames[] = {"", "chair", "a model name past the inline buffer", "fifteen chars!!"};
const char *const kKeys[] = {"wallA", "WALLB", "a_cutout_key_longer_than_fifteen", "wallC"};

void RunLifetime(bool original, std::mt19937 &rng)
{
    World &w = gw;
    const uint8_t pattern = rng() % 2 ? 0xcd : 0x5a;
    heappoison::Scope poison(*gCtx, pattern);
    uint8_t *const self = w.block;
    std::memset(w.block, pattern, sizeof w.block);
    drawfx::AddRange(w.block, sizeof w.block, kBlockTag);
    drawfx::AddRange(&w.held, sizeof w.held, kHeldTag);
    const uint32_t flag = rng() % 3 ? 1u : 0u;
    if (!flag) { // a derived class's constructor set the vbptrs (the image's tables: ours have the same entries)
        *reinterpret_cast<void **>(self + 4) = GameAddress<void>(0xdb0750);
        *reinterpret_cast<void **>(self + 0x148) = GameAddress<void>(0xdb075c);
    }
    const Ctor ctor = original ? gCtx->Original<Ctor>(0x2571d0) : reinterpret_cast<Ctor>(&cObject_Constructor);
    drawfx::Note("constructor returns this", ctor(self, nullptr, flag) == self);
    NoteObject("constructed", self);
    NoteHead(self);

    // The members the destructor frees or releases.
    auto *const m = reinterpret_cast<cObjectMembers *>(self);
    std::memset(&w.held, 0, sizeof w.held);
    w.held.vbtable[0] = -4;
    w.held.vbtable[1] = int32_t(kHeldAggregate) - int32_t(kHeldFace + 4);
    *reinterpret_cast<const int32_t **>(w.held.bytes + kHeldFace + 4) = w.held.vbtable;
    w.heldAggregate.Embed(w.held.bytes + kHeldAggregate);
    m->mOwner = rng() % 3 ? reinterpret_cast<ifaces::cTSObject *>(&w.owner) : nullptr;
    m->mShadow = rng() % 3 ? reinterpret_cast<nTSSG::cIShadow *>(&w.shadow) : nullptr;
    m->mHeld90 = rng() % 3 ? reinterpret_cast<nTSSG::cIObject *>(w.held.bytes + kHeldFace) : nullptr;
    m->mName.mString.assign(kNames[rng() % std::size(kNames)]);
    void *const nameText = Word(self, 0xb4) > 15 ? reinterpret_cast<void *>(uintptr_t(Word(self, 0xa0))) : nullptr;
    const unsigned segments = rng() % 4;
    for (unsigned i = 0; i < segments; ++i) m->mSegments.emplace_back();
    void *const segmentBlock = m->mSegments.data();
    const unsigned names = rng() % 3, capacity = names + rng() % 2;
    cRZString *strings = nullptr;
    if (capacity) {
        strings = static_cast<cRZString *>(::operator new(capacity * sizeof(cRZString)));
        for (unsigned i = 0; i < names; ++i) MakeString(strings + i, kNames[(i + rng()) % std::size(kNames)]);
        m->mSegmentNames.mFirst = strings;
        m->mSegmentNames.mLast = strings + names;
        m->mSegmentNames.mEnd = strings + capacity;
    }
    const unsigned entries = rng() % 4;
    for (unsigned k = 0; k < entries; ++k) {
        nTSWorld::cMapString key;
        key.mString = kKeys[rng() % std::size(kKeys)];
        m->mCutouts[key].mString = rng() % 2 ? "cut" : "a cutout value past the inline buffer";
    }
    const void *known[16] = {self, reinterpret_cast<void *>(uintptr_t(Word(self, 0x100))), nameText, segmentBlock,
                             strings};
    unsigned count = 5;
    const auto *head = static_cast<const uint8_t *>(known[1]);
    CollectNodes(reinterpret_cast<const uint8_t *>(uintptr_t(Word(head, 4))), head, known, count);
    NoteObject("filled", self);

    gDeletes->Release();
    gDeletes->Begin();
    (original ? gCtx->Original<Dtor>(0x257b30) : reinterpret_cast<Dtor>(&cObject_Destructor))(self, nullptr);
    gDeletes->End();
    NoteDeletes(known, count);
    gDeletes->Release();
    drawfx::Note("refs", {uint32_t(w.owner.refs), uint32_t(w.shadow.refs), uint32_t(w.heldAggregate.refs)});
}

// ---- SG_ObjectClass_Slots ----

enum Mode { kOursImageTables, kOurs };
constexpr uint32_t kFaces[7] = {0, 0xc, 0x70, 0x74, 0x78, 0x13c, 0x144};
constexpr uint32_t kImageTables[7] = {0xdb0424, 0xdb045c, 0xdb047c, 0xdb04a0, 0xdb04c8, 0xdb04e0, 0xdb0534};
constexpr unsigned kTableSlots[7] = {13, 6, 8, 9, 3, 19, 135};

struct Op {
    uint8_t face; // index into kFaces
    uint8_t slot;
};
// Every slot the run calls (the primary's are the Bodies groups' and the destructor at the end).
constexpr Op kOps[] = {
    {1, 0}, {1, 1}, {1, 2}, {1, 3}, {1, 4},                                       // persist
    {2, 0}, {2, 1}, {2, 2}, {2, 7},                                               // placeable
    {3, 0}, {3, 1}, {3, 2}, {3, 8},                                               // spatial
    {4, 0}, {4, 1}, {4, 2},                                                       // illumination
    {5, 0}, {5, 1}, {5, 2}, {5, 3}, {5, 4}, {5, 7}, {5, 10}, {5, 13}, {5, 14}, {5, 17}, // aggregate
    {6, 0}, {6, 1}, {6, 2}, {6, 25}, {6, 30}, {6, 50}, {6, 77}, {6, 86}, {6, 87}, {6, 88}, {6, 91}, {6, 96}, {6, 97},
    {6, 107}, {6, 108}, {6, 109}, {6, 110}, {6, 112}, {6, 113}, {6, 116}, {6, 117}, {6, 120}, {6, 123}, {6, 124},
    {6, 126}, {6, 127}, {6, 128}, {6, 129}, {6, 130}, {6, 131}, {6, 132}, {6, 133}, {6, 134},
};
constexpr unsigned kOpCount = std::size(kOps);

uint8_t *MakeObject(Mode mode)
{
    auto *const self = reinterpret_cast<uint8_t *>(cObject::Create()) - cObject::kObjectFace;
    if (mode == kOursImageTables)
        for (unsigned f = 0; f < 7; ++f) *reinterpret_cast<void **>(self + kFaces[f]) = GameAddress<void>(kImageTables[f]);
    return self;
}

uint32_t Flag(std::mt19937 &rng) { return (uint32_t(rng()) & 0xffffff00u) | (rng() % 3 ? rng() % 2 : rng() & 0xff); }

// One operation; `count`: the object's count as the run has it (a Release never takes it to 0).
void RunOp(std::mt19937 &rng, uint8_t *self, const Op &op, uint32_t &count)
{
    World &w = gw;
    void *const face = self + kFaces[op.face];
    uint32_t a[4] = {};
    void *out = nullptr;
    drawfx::Note("op", {op.face, op.slot});
    switch (op.slot) {
    case 0: // QueryInterface
        a[0] = kIids[rng() % std::size(kIids)];
        a[1] = rng() % 6 ? drawfx::P(&out) : 0u;
        {
            const uint32_t got = vtfaces::CallSlot(face, 0, 2, a) & 0xff;
            drawfx::Note("query", {got, drawfx::Ptr(out)});
            if (got && a[1]) ++count;
        }
        return;
    case 1: count = vtfaces::CallSlot(face, 1, 0, a); drawfx::Note("count", count); return;
    case 2:
        if (count > 1) {
            count = vtfaces::CallSlot(face, 2, 0, a);
            drawfx::Note("count", count);
        }
        return;
    }
    if (op.face == 1 && op.slot == 4) { // GetTypeInfo (the hidden out)
        cPersistTypeInfo info{};
        a[0] = drawfx::P(&info);
        drawfx::Note("returns out", vtfaces::CallSlot(face, 4, 1, a) == a[0]);
        sgfx::NoteTypeInfo("type info", &info);
        return;
    }
    if (op.face == 5) {
        switch (op.slot) {
        case 3: { // SetEdithObject: the old owner released, the new one asked for 0x9b25d761
            w.edith.faceCount = 0;
            if (rng() % 4) w.edith.AddFace(0x9b25d761, w.owner);
            a[0] = drawfx::P(&w.edith);
            vtfaces::CallSlot(face, 3, 1, a);
            return;
        }
        case 4: // QueryEdithObject
            a[0] = kIids[rng() % std::size(kIids)];
            a[1] = drawfx::P(&out);
            w.owner.faceCount = 0;
            if (rng() % 2) w.owner.AddFace(a[0], w.visitor);
            drawfx::Note("query edith", {vtfaces::CallSlot(face, 4, 2, a) & 0xff, drawfx::Ptr(out)});
            return;
        case 7: a[0] = uint32_t(rng()); drawfx::Note("result", vtfaces::CallSlot(face, 7, 1, a) & 0xff); return;
        case 14: a[0] = uint32_t(rng()); vtfaces::CallSlot(face, 14, 1, a); return;
        default: vtfaces::CallSlot(face, op.slot, 0, a); return; // 10, 13, 17: nothing
        }
    }
    if (op.face == 1 || op.face == 3) { // persist 3 (Read), spatial 8 (false)
        a[0] = uint32_t(rng());
        drawfx::Note("result", vtfaces::CallSlot(face, op.slot, 1, a) & (op.face == 3 ? 0xffu : 0u));
        return;
    }
    if (op.face == 2) { vtfaces::CallSlot(face, 7, 0, a); return; } // placeable 7: nothing
    // cIObject.
    const bool owned = Word(self, 0x88) != 0;
    switch (op.slot) {
    case 25: a[0] = kIids[rng() % std::size(kIids)]; break;
    case 30:
    case 50:
        w.traversal.faceCount = 0;
        if (rng() % 2) w.traversal.AddFace(op.slot == 30 ? 0x9a2e59ac : 0x5a355ad5, w.visitor);
        a[0] = drawfx::P(&w.traversal);
        vtfaces::CallSlot(face, op.slot, 1, a);
        return;
    case 86: a[0] = uint32_t(rng()); a[1] = drawfx::P("an event"); drawfx::Note("result", vtfaces::CallSlot(face, 86, 2, a)); return;
    case 87: a[0] = drawfx::P("an event"); vtfaces::CallSlot(face, 87, 1, a); return;
    case 88: a[0] = uint32_t(rng()); vtfaces::CallSlot(face, 88, 1, a); return;
    case 91: // FindNamedNode (the image's vtordisp thunk 0x267066): no name answers the node itself
        a[0] = rng() % 2 ? 0u : drawfx::P("a node");
        drawfx::Note("found", drawfx::Ptr(vtfaces::CallSlot(face, 91, 1, a)));
        return;
    case 96:
        a[0] = rng() % 9;
        a[1] = Flag(rng);
        vtfaces::CallSlot(face, 96, 2, a);
        return;
    case 97: case 107: case 116: a[0] = Flag(rng); vtfaces::CallSlot(face, op.slot, 1, a); return;
    case 109:
        a[0] = rng() % 3 ? uint32_t(rng()) : (uint32_t(rng()) & 0xffff0000u) | (Word(self, 0x108) & 0xffff);
        vtfaces::CallSlot(face, 109, 1, a);
        drawfx::Note("owned", owned);
        return;
    case 128: a[0] = rng() % 9; break;
    case 126: {
        const float got = reinterpret_cast<float(__fastcall *)(void *, void *)>(vtfaces::SlotOf(face, 126))(face, nullptr);
        drawfx::NoteFloat("fade", got);
        return;
    }
    }
    const uint32_t args = op.slot == 25 || op.slot == 128 ? 1 : 0;
    const uint32_t got = vtfaces::CallSlot(face, op.slot, args, a);
    switch (op.slot) {
    case 108: drawfx::Note("result", got & 0xffff); break;
    case 120: case 124: case 129: drawfx::Note("result", drawfx::Ptr(got)); break;
    case 133: drawfx::Note("result", got); break;
    case 77: case 110: case 117: break;
    default: drawfx::Note("result", got & 0xff); break;
    }
}

void RunSlots(Mode mode, std::mt19937 &rng, bool sweep)
{
    World &w = gw;
    heappoison::Scope poison(*gCtx, rng() % 2 ? 0xcd : 0x5a);
    uint8_t *const self = MakeObject(mode);
    drawfx::AddRange(self, kSize, kObjectTag);
    uint32_t none[2] = {};
    uint32_t count = vtfaces::CallSlot(self + cObject::kAggregateFace, 1, 0, none); // the creator leaves it at 0
    // The owner answers SetHolderId's questions; the shadow is planted on some seeds.
    w.owner.Returns(47, uint32_t(rng()));
    w.owner.Returns(66, 0u);
    w.owner.Returns(98, rng() % 2 ? 2u : uint32_t(rng() % 4));
    w.shadow.Returns(19, uint32_t(rng()));
    w.visitor.Returns(16, uint32_t(rng()));
    w.traversal.Returns(6, uint32_t(rng()));
    if (rng() % 2) reinterpret_cast<cObjectMembers *>(self)->mShadow = reinterpret_cast<nTSSG::cIShadow *>(&w.shadow);
    NoteObject("created", self);

    const unsigned ops = sweep ? kOpCount + rng() % 16 : 4 + rng() % 40;
    for (unsigned i = 0; i < ops; ++i) {
        const Op &op = kOps[sweep && i < kOpCount ? i : rng() % kOpCount];
        RunOp(rng, self, op, count);
        NoteObject("after", self);
    }

    const void *const known[] = {self, reinterpret_cast<void *>(uintptr_t(Word(self, 0x100)))};
    gDeletes->Release();
    gDeletes->Begin();
    none[0] = 1;
    vtfaces::CallSlot(self, 0, 1, none);
    gDeletes->End();
    NoteDeletes(known, 2);
    gDeletes->Release();
    drawfx::Note("refs", {uint32_t(w.owner.refs), uint32_t(w.shadow.refs), uint32_t(w.edith.refs),
                          uint32_t(w.visitor.refs), uint32_t(w.traversal.refs)});
}

} // namespace

// Verifies: the creator 0x25c6b0, the deleting destructor 0x257f30, QueryInterface 0x2639b0, GetTypeInfo 0x269c30 and
// ReadState 0x263020 (each at its RVA against the entry its hook installs).
DIFF_TEST(SG_ObjectClass, 0x25c6b0)
{
    gCtx = &ctx;
    shape::CodePatch gameNew{GameAddress<void>(0x824632), shape::CodeOf(&GameNew)};
    shape::DeleteRecorder deletes;
    gDeletes = &deletes;
    sgfx::CheckSides(ctx, "cObject create", 400, [&](uint32_t, drawfx::Cells &cells) {
                         ResetFakes();
                         sgfx::gPool.Reset(cells);
                     },
                     [&](bool original, std::mt19937 &rng) {
                         RunCreate(original, rng);
                         ++ctx.cases;
                     });
}

// Verifies: the constructor 0x2571d0 and the destructor 0x257b30.
DIFF_TEST(SG_ObjectClass_Lifetime, 0x2571d0)
{
    gCtx = &ctx;
    shape::CodePatch gameNew{GameAddress<void>(0x824632), shape::CodeOf(&GameNew)};
    shape::DeleteRecorder deletes;
    gDeletes = &deletes;
    sgfx::CheckSides(ctx, "cObject lifetime", 400, [&](uint32_t, drawfx::Cells &cells) {
                         ResetFakes();
                         sgfx::gPool.Reset(cells);
                     },
                     [&](bool original, std::mt19937 &rng) {
                         RunLifetime(original, rng);
                         ++ctx.cases;
                     });
}

// Our seven tables: none of their slots is the image's, and each slot in kOps does on our object what the image's slot
// of the same face does (every one first, then drawn ones; the deleting destructor last).
DIFF_TEST(SG_ObjectClass_Slots, 0x257f30)
{
    gCtx = &ctx;
    shape::CodePatch gameNew{GameAddress<void>(0x824632), shape::CodeOf(&GameNew)};
    {
        uint8_t *const self = MakeObject(kOurs);
        for (unsigned t = 0; t < 7; ++t) {
            const auto *const table = *reinterpret_cast<void *const *const *>(self + kFaces[t]);
            for (unsigned i = 0; i < kTableSlots[t]; ++i, ++ctx.cases)
                if (InImage(table[i])) ctx.Fail("table +%#x slot %u is the image's", kFaces[t], i);
        }
        // Our vbtables have the image's entries (the lifetime test plants the image's for a derived constructor).
        const auto *ours = *reinterpret_cast<const int32_t *const *>(self + 4);
        const auto *theirs = GameAddress<const int32_t>(0xdb0750);
        for (unsigned i = 0; i < 3; ++i, ++ctx.cases)
            if (ours[i] != theirs[i]) ctx.Fail("vbtable entry %u: %d, the image's %d", i, ours[i], theirs[i]);
        const auto *oursFace = *reinterpret_cast<const int32_t *const *>(self + 0x148);
        const auto *theirsFace = GameAddress<const int32_t>(0xdb075c);
        for (unsigned i = 0; i < 2; ++i, ++ctx.cases)
            if (oursFace[i] != theirsFace[i]) ctx.Fail("face vbtable entry %u differs", i);
        uint32_t flag[1] = {1};
        vtfaces::CallSlot(self, 0, 1, flag);
    }
    shape::DeleteRecorder deletes;
    gDeletes = &deletes;
    sgfx::CheckSides(ctx, "cObject slots", 300, [&](uint32_t, drawfx::Cells &cells) {
                         ResetFakes();
                         sgfx::gPool.Reset(cells);
                     },
                     [&](bool original, std::mt19937 &rng) {
                         const bool sweep = rng() % 4 == 0;
                         RunSlots(original ? kOursImageTables : kOurs, rng, sweep);
                         ++ctx.cases;
                     });
}
