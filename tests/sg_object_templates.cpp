// Differential tests of the node templates instantiated on nTSSG::cIObjectV (lane 261125h, cObject G1;
// src/sg/cObjectTemplates.h): the family-only bodies hooked at their RVAs (src/hook/tables/cObjectTemplates.cpp).
//
// The node both sides drive is a bounded template instance of the family (0x84 bytes: sgfx::ObjectNode), built in place by
// the game's own bounded-level constructor 0x256e10 after the test sets the two vbptrs a complete object's constructor
// would (the template is abstract: nothing in the image builds one whole). The original side keeps the image's vtables;
// our side gets copies of them where every slot that reaches a hooked body (directly, or through an adjustor `this`
// thunk) reaches our adapter instead, as the hooks make the game's do. Then:
//   SG_ObjectTemplates_Pilot_*     the transform pilot (tests/sg_transform_pilot.h, level 4: a bounded node of another
//                                  family) drives trees of these nodes through the cIObject face: slots, events,
//                                  persist; the object's words before the face are noted too (NoteNode). Not clone: the
//                                  bounded level's Clone (0x25a180, G5's, unhooked) builds a whole object of the derived
//                                  class, which an abstract template instance is not (the heap breaks on both sides).
//   SG_ObjectTemplates_Levels      the 15 hooked bodies no slot of the bounded tables reaches (QueryInterface, Read, Write
//                                  of the object-graph, composition and transform levels; the behaviour's own
//                                  QueryInterface, OnEvent, OnQuery, NotifyListeners, AskListeners; GetEventManager),
//                                  called at their RVAs against the adapters on the same kind of node, with `this` as
//                                  the game's thunks give it (cObjectTemplates.h); and, through the node's slots, the
//                                  ones whose callees the pilot cannot tell apart: GetFromParent 31 / 32 with a parent
//                                  fake above every root (a cSceneNode's place: the real one answers itself in both;
//                                  the fake answers each slot its own word and logs the call, so a crossed slot shows),
//                                  and MakeIterator 43 / 44 (const or not: the iterators' classes, so the pool their
//                                  blocks come from, tests/sg_tree_iterator_pools.h) walked to the end, the four pools'
//                                  pages noted after each side; the event's sender and slot 51's argument are read by
//                                  no callee (0x25d0c0 reads the type, 0xa38160 the type and body, 0xa37d80 neither).
// Not reached through the table copies: a hooked body an unhooked original body calls directly (the Clones, the
// destructors, a level's Read calling the next level's) still runs the original on our side; the game's hooks would send
// it to ours.
#include "difftest.h"
#include "sg_transform_pilot.h"
#include "sg_tree_iterator_pools.h"
#include "sgfx.h"

#include "gz/cConnectionManager.h"
#include "sg/cObjectTemplates.h"

#include <windows.h>

#include <cstring>
#include <vector>

namespace {

using namespace nGZSceneGraph;
using nTSSG::object_templates::cObjectTemplateAdapters;
using A = cObjectTemplateAdapters;
using drawfx::P;

template <class F> uint32_t Fn(F f) { return uint32_t(reinterpret_cast<uintptr_t>(reinterpret_cast<void *>(f))); }

struct Hooked {
    uint32_t rva;
    uint32_t ours;
};
// The hook table's rows (src/hook/tables/cObjectTemplates.cpp).
const Hooked kHooked[] = {
    {0x2636d0, Fn(&A::BehaviorQueryInterface)},
    {0x2641e0, Fn(&A::BehaviorRelease)},
    {0x25d0c0, Fn(&A::BehaviorOnEvent)},
    {0x25d190, Fn(&A::BehaviorOnQuery)},
    {0x265430, Fn(&A::BehaviorNotifyListeners)},
    {0x25c520, Fn(&A::BehaviorAskListeners)},
    {0x25b050, Fn(&A::BehaviorConnect)},
    {0x25b780, Fn(&A::BehaviorDisconnect)},
    {0x25d490, Fn(&A::BehaviorIsActive)},
    {0x2598a0, Fn(&A::BehaviorGetEventAttribute)},
    {0x25b090, Fn(&A::GetEventManager)},
    {0x263860, Fn(&A::GraphQueryInterface)},
    {0x25d1c0, Fn(&A::GraphOnQuery)},
    {0x258c60, Fn(&A::GraphGetReferent)},
    {0x2668d0, Fn(&A::GraphSetTagHandle)},
    {0x266910, Fn(&A::GraphSetTag)},
    {0x258210, Fn(&A::GraphAddExtension)},
    {0x264320, Fn(&A::GraphRemoveExtension)},
    {0x263b30, Fn(&A::GraphRead)},
    {0x26b790, Fn(&A::GraphWrite)},
    {0x2637d0, Fn(&A::TreeQueryInterface)},
    {0x25d130, Fn(&A::TreeOnEvent)},
    {0x265560, Fn(&A::TreeNotifyListeners)},
    {0x25c670, Fn(&A::TreeAskListeners)},
    {0x265410, Fn(&A::TreeGetSceneConst)},
    {0x2653f0, Fn(&A::TreeGetScene)},
    {0x25a000, Fn(&A::TreeGetChildren)},
    {0x259bf0, Fn(&A::TreeMakeIterator43)},
    {0x259bc0, Fn(&A::TreeMakeIterator44)},
    {0x257f70, Fn(&A::TreeAddChild)},
    {0x2642d0, Fn(&A::TreeRemoveChild)},
    {0x266a80, Fn(&A::TreeSetLink)},
    {0x267640, Fn(&A::TreeTestFlag)},
    {0x258c30, Fn(&A::TreeMakeIterator51)},
    {0x25d230, Fn(&A::TreeHasChildren)},
    {0x263af0, Fn(&A::TreeRead)},
    {0x26b750, Fn(&A::TreeWrite)},
    {0x263900, Fn(&A::TransformQueryInterface)},
    {0x26b6e0, Fn(&A::TransformSetAttribute)},
    {0x265630, Fn(&A::TransformSetLimit)},
    {0x2669b0, Fn(&A::TransformSetTransformParts)},
    {0x266970, Fn(&A::TransformSetTransform)},
    {0x266a20, Fn(&A::TransformSetTranslation)},
    {0x2659b0, Fn(&A::TransformSetRotation)},
    {0x267740, Fn(&A::TransformGetLocalTransform)},
    {0x263b70, Fn(&A::TransformRead)},
    {0x26b7d0, Fn(&A::TransformWrite)},
    {0x263760, Fn(&A::BoundedQueryInterface)},
    {0x25cd00, Fn(&A::BoundedGetWorldTransform)},
    {0x269c60, Fn(&A::BoundedOnContentChanged)},
    {0x2658f0, Fn(&A::BoundedSetBoundFlag)},
    {0x265a10, Fn(&A::BoundedSetHolder)},
    {0x25f0e0, Fn(&A::BoundedGetBoundBoxIn)},
    {0x25f110, Fn(&A::BoundedGetBoundBox)},
    {0x263ab0, Fn(&A::BoundedRead)},
    {0x26b710, Fn(&A::BoundedWrite)},
};

uint32_t RvaOf(uint32_t address) { return address - P(GameAddress<void>(0)); }
const Hooked *Find(uint32_t rva)
{
    for (const Hooked &h : kHooked)
        if (h.rva == rva) return &h;
    return nullptr;
}

// Our stand-in for a thunk to a hooked body: [`sub ecx, [ecx-4]`] `add ecx, d; jmp ours` (our encoding, built once).
uint32_t Stub(bool vtordisp, int32_t d, uint32_t ours)
{
    static uint8_t *page = static_cast<uint8_t *>(VirtualAlloc(nullptr, 0x2000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    static unsigned used = 0;
    uint8_t *at = page + used, *p = at;
    if (vtordisp) *p++ = 0x2b, *p++ = 0x49, *p++ = 0xfc;
    *p++ = 0x81, *p++ = 0xc1;
    std::memcpy(p, &d, 4), p += 4;
    *p++ = 0xe9;
    const int32_t rel = int32_t(ours - (P(p) + 4));
    std::memcpy(p, &rel, 4);
    used += 16;
    return P(at);
}

// A thunk's parts: [`sub ecx, [ecx-4]`] [`add/sub ecx, imm8/imm32`] `jmp rel32`; false if the code is not one.
bool Thunk(uint32_t entry, bool *vtordisp, int32_t *d, uint32_t *target)
{
    const auto *b = reinterpret_cast<const uint8_t *>(uintptr_t(entry));
    unsigned at = 0;
    *vtordisp = b[0] == 0x2b && b[1] == 0x49 && b[2] == 0xfc;
    if (*vtordisp) at = 3;
    *d = 0;
    if (b[at] == 0x83 && (b[at + 1] == 0xc1 || b[at + 1] == 0xe9)) {
        *d = int8_t(b[at + 2]) * (b[at + 1] == 0xc1 ? 1 : -1);
        at += 3;
    } else if (b[at] == 0x81 && (b[at + 1] == 0xc1 || b[at + 1] == 0xe9)) {
        std::memcpy(d, b + at + 2, 4);
        if (b[at + 1] == 0xe9) *d = -*d;
        at += 6;
    }
    if (!at || b[at] != 0xe9) return false;
    int32_t rel;
    std::memcpy(&rel, b + at + 1, 4);
    *target = entry + at + 5 + uint32_t(rel);
    return true;
}

// A slot's target with our hooks in effect: the adapter for a hooked body; for a thunk to a hooked body, a stub with the
// same adjustment; else the slot as it is.
uint32_t Hook(uint32_t entry, unsigned *hooked)
{
    if (const Hooked *h = Find(RvaOf(entry))) return ++*hooked, h->ours;
    bool vtordisp;
    int32_t d;
    uint32_t target;
    if (!Thunk(entry, &vtordisp, &d, &target)) return entry;
    if (const Hooked *h = Find(RvaOf(target))) return ++*hooked, Stub(vtordisp, d, h->ours);
    return entry;
}

// ---- the node ----
// A bounded template instance of the family, laid out as cBoundedNodeT<cIObjectV, cBoundedNodeImpl> alone: primary
// vfptr +0, vbptr +4, count +8, persist face +0xc, Impl +0x10, vtordisp +0x70, aggregate +0x74, vtordisp +0x78, cIObject
// +0x7c (its vbptr +0x80). The image's tables of that level (0x256e10 writes them): primary 0xdb0188 (1 slot), persist
// 0xdb0190 (7), aggregate 0xdb01b0 (20), cIObject 0xdb0204 (135).
constexpr uint32_t kObjectSize = 0x84, kFace = 0x7c;
constexpr uint32_t kCtor = 0x256e10;
const int32_t kObjectVbtable[3] = {-4, 0x70, 0x78}; // aggregate +0x74, cIObject +0x7c
const int32_t kFaceVbtable[2] = {-4, -0xc};         // from the face's vbptr (+0x80): the aggregate +0x74
struct Table {
    uint32_t offset, rva, slots;
};
constexpr Table kTables[] = {{0, 0xdb0188, 1}, {0xc, 0xdb0190, 7}, {0x74, 0xdb01b0, 20}, {0x7c, 0xdb0204, 135}};

struct OurTables {
    uint32_t slots[4][135];
    unsigned hooked = 0;
    OurTables()
    {
        for (unsigned t = 0; t < 4; ++t)
            for (unsigned i = 0; i < kTables[t].slots; ++i)
                slots[t][i] = Hook(GameAddress<uint32_t>(kTables[t].rva)[i], &hooked);
    }
};
const OurTables &Ours()
{
    static const OurTables tables;
    return tables;
}

difftest::Context *gCtx;
uint32_t gFaceTable; // this side's cIObject table
// The object's words before the face are a range of their own (the persist face QueryInterface answers lies there):
// kPrefixTag | index << 8 | offset, the index counted per side from Cfg::Setup.
constexpr uint32_t kPrefixTag = 0x66000000; // (not 0x76: the iterator pools' tag)
unsigned gBuilt;

uint8_t *Build(bool original)
{
    auto *memory = static_cast<uint8_t *>(::operator new(kObjectSize));
    std::memset(memory, 0xcd, kObjectSize);
    *reinterpret_cast<const int32_t **>(memory + 4) = kObjectVbtable;
    *reinterpret_cast<const int32_t **>(memory + 0x80) = kFaceVbtable;
    gCtx->Original<void *(__thiscall *)(void *, uint32_t)>(kCtor)(memory, 1);
    if (!original)
        for (unsigned t = 0; t < 4; ++t) *reinterpret_cast<const uint32_t **>(memory + kTables[t].offset) = Ours().slots[t];
    gFaceTable = *reinterpret_cast<uint32_t *>(memory + kFace);
    drawfx::AddRange(memory, kFace, kPrefixTag | (gBuilt++ << 8));
    return memory;
}
cICompositionTreeNode *__cdecl MakeOriginal() { return reinterpret_cast<cICompositionTreeNode *>(Build(true) + kFace); }
cICompositionTreeNode *__cdecl MakeOurs() { return reinterpret_cast<cICompositionTreeNode *>(Build(false) + kFace); }

// The object's words before the face (its vtable words, which differ by side, left out).
void NotePrefix(const char *label, cICompositionTreeNode *n)
{
    const auto *face = reinterpret_cast<const uint32_t *>(n);
    if (face[0] != gFaceTable) return; // (a clone of another kind)
    drawfx::Call c;
    c.note = label;
    const uint32_t *w = face - kFace / 4;
    for (unsigned k = 1; k < kFace / 4; ++k)
        if (k != 0xc / 4 && k != 0x74 / 4) c.words.push_back(drawfx::Norm(w[k])); // the persist and aggregate tables
    drawfx::gLog.push_back(std::move(c));
}

struct Cfg {
    using Interface = cIBoundedNode;
    static constexpr uint32_t kSize = 8; // the face's words (the rest by NoteNode)
    static constexpr int kLevel = 4;
    // Flag 6 never set: with it the transform propagation (0xa39920) calls slot 77, the first of cIObject's own slots,
    // which this level leaves pure (every game object implements it: lanes G2-G5). A narrowing to what the template
    // level alone can do, not of the bodies under test.
    static constexpr uint32_t kFixedFlags = 1u << 6;
    static constexpr uint32_t kIid = cBoundedNodeImpl::kIid;
    static constexpr uint32_t kEventCell = nTSSG::cObjectBehaviorTraits::kEventManagerCell;
    static sgfx::Factory OriginalFactory(difftest::Context &ctx)
    {
        gCtx = &ctx;
        return &MakeOriginal;
    }
    static cICompositionTreeNode *Create() { return MakeOurs(); }
    static void Setup(uint32_t) { gBuilt = 0; }
    static void NoteNode(const char *label, cICompositionTreeNode *n) { NotePrefix(label, n); }
};
using Pilot = sgtp::Pilot<Cfg>;

// ---- the bodies the bounded tables do not reach ----
// A body at its RVA on the original side, our adapter on ours (a __fastcall with edx unused is a thiscall).
template <class F> F Body(bool original, uint32_t rva)
{
    return original ? gCtx->Original<F>(rva) : reinterpret_cast<F>(uintptr_t(Find(rva)->ours));
}
// The behaviour's count word (+8: the reference count and the active bit).
uint32_t Count(const uint8_t *object) { return *reinterpret_cast<const uint32_t *>(object + 8); }
using QueryFn = bool(__thiscall *)(void *, uint32_t, void **);
using EventFn = void(__thiscall *)(void *, uint32_t, uint32_t, void *, uint32_t);
using AskFn = bool(__thiscall *)(void *, uint32_t, uint32_t, void *);
using NotifyFn = void(__thiscall *)(void *, uint32_t, uint32_t, void *);
using ManagerFn = void *(__cdecl *)();
using ReadFn = void(__thiscall *)(void *, ifaces::cIGZPersistReader *);
using WriteFn = void(__thiscall *)(void *, ifaces::cIGZPersistWriter *);

// Per level (object graph, composition, transform): QueryInterface, Read, Write, all on the persist face (+0xc).
constexpr uint32_t kLevelQuery[3] = {0x263860, 0x2637d0, 0x263900};
constexpr uint32_t kLevelRead[3] = {0x263b30, 0x263af0, 0x263b70};
constexpr uint32_t kLevelWrite[3] = {0x26b790, 0x26b750, 0x26b7d0};
// What the levels' QueryInterface are asked: every face the family answers, the persist ones, and one nobody does.
constexpr uint32_t kIids[] = {1,
                              node_detail::kIidBehavior,
                              node_detail::kIidBehaviorType,
                              sgfx::kIidGraph,
                              sgfx::kIidTree,
                              cTransformNodeImpl::kIid,
                              cBoundedNodeImpl::kIid,
                              0x5b0aaa74,
                              0xbb11a53e,
                              0x12345678};

void Levels(difftest::Context &ctx)
{
    using W = Pilot;
    Pilot::Registries registries;
    static sgfx::Fake listeners[2];
    // Above every root for op 9: where a cSceneNode sits in the game (it answers 31 and 32 with itself); here each slot
    // answers its own word, so the two are told apart by value as well as by the logged call.
    static sgfx::Fake parent;
    sgpools::Pools pools; // the slot-43 / 44 iterators' blocks (op 10)
    auto build = [&](uint32_t seed, drawfx::Cells &cells) {
        W::Build(seed, cells);
        sgfx::MakeListener(listeners[0], 500, true);
        sgfx::MakeListener(listeners[1], 501, seed % 2 != 0);
        sgfx::MakeNode(parent, 502);
        parent.Returns(31, 0x31003100u);
        parent.Returns(32, 0x32003200u);
        sgpools::Pools::Reset(seed);
    };
    sgfx::CheckSides(ctx, "levels", 48, build, [&](bool original, std::mt19937 &rng) {
        W::MakeTree(W::Maker(ctx, original), rng);
        const uint32_t events[] = {cGraphConnChanged::kEventId, 0x1234};
        for (unsigned i = 0; i < W::w.nodes.count; ++i)
            if (rng() % 2)
                W::w.nodes[i]->Connect(events[rng() % 2], reinterpret_cast<cIGZUnknown *>(&listeners[rng() % 2]),
                                       0x500 + (rng() % 2));
        for (int k = 0; k < 16; ++k) {
            cICompositionTreeNode *n = W::w.nodes[rng() % W::w.nodes.count];
            uint8_t *const object = reinterpret_cast<uint8_t *>(n) - kFace;
            const uint32_t event = events[rng() % 2];
            cGraphConnChanged body(rng() % 2, n, W::w.nodes[rng() % W::w.nodes.count],
                                   rng() % 2 ? sgfx::kIidTree : sgfx::kIidGraph);
            const unsigned op = rng() % 11;
            drawfx::Note("op", op);
            switch (op) {
            case 0: // the behaviour's QueryInterface (aggregate face, +0x10)
            case 1: { // a level's (persist face), asked every iid so each level's own answers are seen
                const unsigned level = rng() % 3;
                for (const uint32_t iid : kIids) {
                    void *out = reinterpret_cast<void *>(uintptr_t(0xbadf00d));
                    const bool asNull = rng() % 8 == 0;
                    const bool found =
                        op == 0 ? Body<QueryFn>(original, 0x2636d0)(object + 0x10, iid, asNull ? nullptr : &out)
                                : Body<QueryFn>(original, kLevelQuery[level])(object + 0xc, iid, asNull ? nullptr : &out);
                    drawfx::Note("query", {iid, level, uint32_t(found), drawfx::Norm(P(out)), Count(object)});
                }
                break;
            }
            case 2: { // OnEvent: the connection manager's change event brings the active bit (the count's top bit) in
                      // step with whether anyone listens; a connection made or dropped leaves it out of step until then
                uint32_t &count = *reinterpret_cast<uint32_t *>(object + 8);
                if (rng() % 2) count ^= 0x80000000u;
                const uint32_t type = rng() % 2 ? nGZEvent::cConnectionChangedEvent::kType : event;
                Body<EventFn>(original, 0x25d0c0)(object + 0x18, type, rng(), &body, rng());
                drawfx::Note("event", {type, count});
                break;
            }
            case 3: drawfx::Note("on query", uint8_t(Body<AskFn>(original, 0x25d190)(object + 0x18, event, rng(), &body))); break;
            case 4: Body<NotifyFn>(original, 0x265430)(object + 0x18, event, rng(), &body); break;
            case 5: drawfx::Note("asked", uint8_t(Body<AskFn>(original, 0x25c520)(object + 0x18, event, rng(), nullptr))); break;
            case 6: drawfx::Note("manager", drawfx::Norm(P(Body<ManagerFn>(original, 0x25b090)()))); break;
            case 9: { // slots 31 / 32 (0x265410 / 0x2653f0) up a chain ending in the parent fake, then the roots restored
                std::vector<cICompositionTreeNode *> roots;
                for (unsigned i = 0; i < W::w.nodes.count; ++i)
                    if (!W::w.nodes[i]->GetParent()) roots.push_back(W::w.nodes[i]);
                for (cICompositionTreeNode *r : roots)
                    r->SetLink(cICompositionTreeNode::kParentLink, reinterpret_cast<cICompositionTreeNode *>(&parent));
                drawfx::Note("from parent", {drawfx::P(n->GetSceneConst()), drawfx::P(n->GetScene())});
                for (cICompositionTreeNode *r : roots) r->SetLink(cICompositionTreeNode::kParentLink, nullptr);
                break;
            }
            case 10: { // slots 43 / 44 (0x259bf0 / 0x259bc0): the range, the walk from its cursor, then its three references
                const bool isConst = rng() % 2;
                const uint32_t order = rng() % 2;
                cCompositionTreeNodeRange range{};
                void *const result = isConst ? n->MakeIterator43(&range, order, nullptr) : n->MakeIterator44(&range, order, nullptr);
                drawfx::Note("iterators", {uint32_t(isConst), order, uint32_t(result == &range),
                                           uint32_t(range.mCurrent == range.mBegin), uint32_t(range.mBegin == range.mEnd)});
                unsigned steps = 0;
                for (cICompositionTreeNodeIterator *it = range.mCurrent; it->Get() && steps++ < 64; it->Next())
                    drawfx::Note("walk", drawfx::Norm(P(it->Get())));
                drawfx::Note("released", {range.mCurrent->Release(), range.mBegin->Release(), range.mEnd->Release()});
                break;
            }
            default: { // a level's Write
                const unsigned level = rng() % 3;
                drawfx::Note("write", level);
                Body<WriteFn>(original, kLevelWrite[level])(object + 0xc,
                                                             reinterpret_cast<ifaces::cIGZPersistWriter *>(&sgfx::gWriter.fake));
                break;
            }
            }
        }
        // One level's Read into a fresh node: that level's versions (its own down to the object graph's), then the
        // records the bounded Persist test feeds, which the lower levels leave partly unread.
        const unsigned level = rng() % 3;
        cICompositionTreeNode *fresh = W::Maker(ctx, original)();
        fresh->AddRef();
        W::w.nodes.at[W::w.nodes.count] = fresh;
        drawfx::AddRange(fresh, Cfg::kSize * 4, sgfx::kNodeTag | (W::w.nodes.count << 8));
        ++W::w.nodes.count;
        sgfx::Reader &r = sgfx::gReader;
        for (unsigned i = 0; i < level; ++i) r.Version(rng() % 16);
        r.Version(rng() % 4 ? 4 : rng() % 16); // the object-graph part's
        const uint32_t extensions = rng() % 2;
        r.Word(extensions);
        if (extensions) r.Ref(&W::w.ext[1]);
        r.Text(rng() % 2 ? "beta" : "");
        uint32_t roots = 0;
        for (unsigned i = 0; i + 1 < W::w.nodes.count; ++i)
            if (!W::w.nodes[i]->GetParent() && rng() % 2) ++roots;
        r.Word(roots);
        for (unsigned i = 0, k = 0; i + 1 < W::w.nodes.count && k < roots; ++i)
            if (!W::w.nodes[i]->GetParent()) r.Ref(W::w.nodes[i]), ++k;
        for (int i = 0; i < 7; ++i) r.Float(sgtx::RandomFloat(rng));
        r.Word(rng() % 2 ? 0x7fffffffu : uint32_t(rng()));
        drawfx::Note("read", level);
        Body<ReadFn>(original, kLevelRead[level])(reinterpret_cast<uint8_t *>(fresh) - kFace + 0xc,
                                                  reinterpret_cast<ifaces::cIGZPersistReader *>(&r.fake));
        W::w.nodes.NoteShape("after");
        W::NoteNodes("after");
        W::NoteTransformState(W::As(fresh));
        r.NoteNames();
        W::ReleaseAll();
        sgpools::Pools::Note(sgpools::DefaultFilterOf(original));
        drawfx::Note("connected", {uint8_t(W::w.manager->HasConnectionsFrom(reinterpret_cast<cIGZUnknown *>(&listeners[0]))),
                                   uint8_t(W::w.manager->HasConnectionsFrom(reinterpret_cast<cIGZUnknown *>(&listeners[1])))});
    });
    W::w.manager.Drop();
}

} // namespace

DIFF_TEST(SG_ObjectTemplates_Tables, kCtor)
{
    // The table copies the pilot runs on: 45 slots of the bounded level's four tables reach a hooked body (4 directly,
    // 41 through `this` thunks); fewer would mean a thunk form Thunk does not read, and the pilot testing less than it
    // claims.
    gCtx = &ctx;
    if (Ours().hooked != 45) ctx.Fail("%u table slots reach a hooked body, expected 45", Ours().hooked);
}
DIFF_TEST(SG_ObjectTemplates_Pilot_Factory, kCtor) { Pilot::Factory(ctx); }
DIFF_TEST(SG_ObjectTemplates_Pilot_Slots, kCtor) { Pilot::Slots(ctx); }
DIFF_TEST(SG_ObjectTemplates_Pilot_Events, kCtor) { Pilot::Events(ctx); }
DIFF_TEST(SG_ObjectTemplates_Pilot_Persist, kCtor) { Pilot::Persist(ctx); }
DIFF_TEST(SG_ObjectTemplates_Levels, 0x263860)
{
    gCtx = &ctx;
    Levels(ctx);
}
