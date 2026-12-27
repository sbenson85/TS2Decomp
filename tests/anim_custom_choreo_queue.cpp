// Differential tests of nTSSG::cCustomChoreoQueue (lane 261125f; src/sg/cCustomChoreoQueue.h).
//
// Each side's queue comes from its own factory: the game's 0x2bbaa0 (new 0x16c, the constructor 0x2bb520, which runs
// cChoreoQueue's 0x9d1970) and ours Create. The world, the fakes and cChoreoQueue's random operations are
// tests/anim_choreo_queue_fx.h's (the queue class under test set by gClass); this file adds the key list on top.
//
//   SG_CustomChoreoQueue_Slots  random calls through the queue's faces: half of them cChoreoQueue's operations (every
//                          cIChoreoQueue, cIExtension and referent slot, as SG_ChoreoQueue_Slots), half the class's own:
//                          PushKey (a key or null), PushKeys (a list fake's drawn count 0, 1, 2, 3, -1, 0x80000000 and
//                          keys, null among them), PopKey (the out pre-filled; on an empty list and not), ClearKeys,
//                          KeyCount, and QueryInterface 0xfb87c2b9 through each face (and a null out). Each own call
//                          goes through the face's vtable, or (drawn) to the body directly: the image's RVA on the game
//                          side, our hook entry's adapter on ours, on the same face (the adapters test: a wrong face
//                          adjustment or dispatch shows). Every 8 calls and at the end the queue is dumped (cChoreoQueue's
//                          dump, then KeyCount through the face and each key with its count). The queue is then destroyed
//                          by one of three routes, drawn: the last Release (the deleting destructor through the vtable),
//                          the deleting destructor's body 0x2bb6d0 / its adapter with flag 1, or the destructor's body
//                          0x2bb640 / its adapter and then the block freed by the test.
//
// Key fakes (quiet: their AddRef / Release are not logged, so the vector's reallocation order, library code on our side,
// is not compared; their counts are, at each dump and at the end): a cIEventKey face (src/sg/cEventKey.h) as cEventKey's
// AddRef / Release (counted; QueryInterface is not called). The odd ones start counted once (the world's reference), the
// even ones at 0 (a key only the queue holds, as a fresh key handed over and released by its maker): a count that reaches
// 0 is noted, so a PopKey that lets go of the front before counting it for the caller shows. The key list: a cIEventKeyList face (src/sg/cEventKeyList.h) as cEventKeyList's GetAt (0x9e1b70: the
// key at the index, uncounted) and Count (0x9e1c82), the only slots PushKeys (0x2bb9b0) calls.
//
// Narrowing (a demand the game's callers meet, also in docs/subsystems/animation.md, A10): PopKey is not called while
// the key at the front is null. The image's 0x2bb820 counts the front unchecked; the one producer, the event dispatch
// 0x2b7af0, pushes the keys of an event key list (never null). PushKey and PushKeys of a null are still tested (the
// vector holds it; ClearKeys and the destructor release around it).
//
// RVAs these tests reach (status entries cite them): the factory 0x2bbaa0, the class id 0x2bbb20, the constructor
// 0x2bb520, the destructor 0x2bb640, the deleting destructor 0x2bb6d0, QueryInterface 0x2bbd00, PushKey 0x2bb920,
// PushKeys 0x2bb9b0, PopKey 0x2bb820, ClearKeys 0x2bbd90, KeyCount 0x2bbcb0 (folded, unhooked), the face's vtordisp
// thunks 0x2bb913 0x2bb9a0 0x2bb815 0x2bbd7e 0x2bbca3, and cChoreoQueue's (tests/anim_choreo_queue.cpp's list).
// The image's vtordisp thunks of the class's tables, which the original side's calls through the faces run (each
// slot's thunk; status entries <slot>_vtordisp): 0x2bb6f3 0x2bb6fe 0x2bb709 0x2bb714 0x2bb71f 0x2bb72a 0x2bb735
// 0x2bb743 0x2bb74e 0x2bb759 0x2bb764 0x2bb76f 0x2bb77d 0x2bb78b 0x2bb799 0x2bb7a4 0x2bb7af 0x2bb7ba 0x2bb7c5 0x2bb7d0
// 0x2bb7db 0x2bb7e6 0x2bb7f1 0x2bb7fc 0x2bb807 0x2bb905 0x2bba5f 0x2bba6a 0x2bba78 0x2bba91 0x2bbb26 0x2bbb31 0x2bbb3c
// 0x2bbb4a 0x2bbb66 0x2bbb71 0x2bbb7c 0x2bbb87 0x2bbb92 0x2bbb9d 0x2bbba8 0x2bbbb3 0x2bbbbe 0x2bbbc9 0x2bbbd7 0x2bbbe2
// 0x2bbbed 0x2bbbf8 0x2bbc03 0x2bbc0e 0x2bbc19 0x2bbc24 0x2bbc2f 0x2bbc3a 0x2bbc48 0x2bbc53 0x2bbc6c 0x2bbc77 0x2bbc82
// 0x2bbc8d 0x2bbc98 0x2bbcba 0x2bbcc5 0x2bbcd0 0x2bbcdb 0x2bbce6 0x2bbcf1 0x2bbd4c 0x2bbd5a 0x2bbd68 0x2bbd73 0x2bbd98
// 0x2bbda3 0x2bbdae 0x2bbdb9 0x2bbdc4 0x2bbdcf 0x2bbdda 0x2bbde5 0x2bbdf0 0x2bbdfb 0x2bbe06 0x2bbe14 0x2bbe1f 0x2bbe2a
// 0x2bbe35 0x2bbe40 0x2bbe4e 0x2bbe59 0x2bbe64 0x2bbe72 0x2bbe7d 0x2bbe88 0x2bbe93 0x2bbe9e 0x2bbea9 0x2bbeb4
// 0x2bbebf.
#include "anim_choreo_queue_fx.h"

#include "sg/cCustomChoreoQueue.h"
#include "sg/cEventKey.h"
#include "sg/cEventKeyList.h"

#include <cstddef>

namespace {

using nGZSceneDBAnim::cIEventKey;
using nGZSceneDBAnim::cIEventKeyList;
using nTSSG::cCustomChoreoQueue;
using nTSSG::cCustomChoreoQueueAdapters;
using nTSSG::cICustomChoreoQueue;

uint32_t __fastcall OurClassId(void *, void *) { return cCustomChoreoQueue::ClassId(); }

const QueueClass kCustomClass{0x2bbaa0, 0x2bbb20, &cCustomChoreoQueue::Create, &OurClassId,
                              cCustomChoreoQueue::kExtension, cCustomChoreoQueue::kSize};

// ---- the keys ----
struct Key {
    void **vt;
    uint32_t id;
    int32_t refs;
};
constexpr unsigned kKeys = 6;
Key gKeys[kKeys];

bool __fastcall KeyQuery(Key *self, void *, uint32_t iid, void **)
{
    drawfx::Note("key queried (not expected)", {self->id, iid});
    return false;
}
uint32_t __fastcall KeyAddRef(Key *self, void *) { return uint32_t(++self->refs); }
uint32_t __fastcall KeyRelease(Key *self, void *)
{
    if (--self->refs == 0) drawfx::Note("key count reached 0", self->id);
    return uint32_t(self->refs);
}
void *gKeyTable[3] = {reinterpret_cast<void *>(&KeyQuery), reinterpret_cast<void *>(&KeyAddRef),
                      reinterpret_cast<void *>(&KeyRelease)};

cIEventKey *AnyKey(std::mt19937 &rng)
{
    return rng() % 8 ? reinterpret_cast<cIEventKey *>(&gKeys[rng() % kKeys]) : nullptr;
}

// ---- the key list (cIEventKeyList: GetAt 7, Count 13) ----
inline constexpr Slot kKeyListSlots[] = {
    {2, Ret::Int, false, "QueryInterface", ""}, {0, Ret::Int, false, "AddRef", ""},
    {0, Ret::Int, false, "Release", ""},        {1, Ret::Int, false, "Read", ""},
    {1, Ret::Int, false, "Write", ""},          {0, Ret::Int, false, "GetTypeInfo", ""},
    {1, Ret::Int, false, "KeyAt", ""},          {1, Ret::Int, true, "GetAt", "u"},
    {1, Ret::Int, false, "PushBack", ""},       {1, Ret::Int, false, "RemoveAt", ""},
    {1, Ret::Int, false, "EraseFrom", ""},      {0, Ret::Int, false, "Clear", ""},
    {2, Ret::Int, false, "Find", ""},           {0, Ret::Int, true, "Count", ""},
};
inline constexpr drawfx::Iface kKeyList{"KeyList", 14, kKeyListSlots};
Fake gList; // id 520: value[0..3] the keys at 0..3 (drawn per call), value[4] the count
uint32_t KeyListGetAt(Fake &self, const uint32_t *a) { return a[0] < 4 ? self.value[a[0]] : 0; }
uint32_t KeyListCount(Fake &self, const uint32_t *) { return self.value[4]; }
const uint32_t kListCounts[] = {0, 1, 2, 3, 0xffffffffu, 0x80000000u};

void BuildCustomWorld(uint32_t seed, drawfx::Cells &cells)
{
    BuildWorld(seed, cells);
    for (unsigned i = 0; i < kKeys; ++i) {
        gKeys[i] = {gKeyTable, 1800 + i, int32_t(i & 1)}; // even: no reference but the queue's (see the header)
        drawfx::AddRange(&gKeys[i], sizeof(Key), 0x7d000000 | ((1800 + i) << 8));
    }
    gList.Reset<kKeyList>(520);
    gList.On(7, &KeyListGetAt);
    gList.On(13, &KeyListCount);
}

// ---- the queue ----
struct Custom {
    Queue m;
    cICustomChoreoQueue *c = nullptr; // the cICustomChoreoQueue face (+0x164)
};

cCustomChoreoQueue *Object(const Custom &e) { return reinterpret_cast<cCustomChoreoQueue *>(e.m.object); }

Custom MakeCustom(bool original)
{
    Custom e;
    e.m = Make(original);
    void *face = nullptr;
    drawfx::Note("query custom face",
                 {uint8_t(e.m.base->QueryInterface(cICustomChoreoQueue::kIid, &face)), drawfx::Norm(P(face))});
    e.c = static_cast<cICustomChoreoQueue *>(face);
    return e;
}

void DumpKeys(const Custom &e)
{
    drawfx::Note("key count", uint32_t(e.c->KeyCount()));
    const auto &keys = Object(e)->mKeys;
    drawfx::Note("keys held", uint32_t(keys.size()));
    for (const auto &k : keys) drawfx::Note("key at", drawfx::Norm(P(k.Get())));
    for (const Key &k : gKeys) drawfx::Note("key refs", {k.id, uint32_t(k.refs)});
}

void DumpCustom(const Custom &e)
{
    Dump(e.m);
    DumpKeys(e);
}

// The bodies called directly: the image's on the game side, our hook entries' adapters on ours.
using PushKeyFn = void(__fastcall *)(void *, void *, cIEventKey *);
using PushKeysFn = void(__fastcall *)(void *, void *, cIEventKeyList *);
using PopKeyFn = bool(__fastcall *)(void *, void *, cIEventKey **);
using ClearKeysFn = void(__fastcall *)(void *, void *);
using QueryFn = bool(__fastcall *)(void *, void *, uint32_t, void **);
using DeletingFn = void *(__fastcall *)(void *, void *, uint32_t);
using DestructFn = void(__fastcall *)(void *, void *);

template <class Fn> Fn Body(bool original, uint32_t rva, Fn ours) { return original ? gCtx->Original<Fn>(rva) : ours; }

void OwnOp(const Custom &e, bool original, unsigned op, std::mt19937 &rng)
{
    const bool direct = rng() % 3 == 0;
    drawfx::Note("route", uint32_t(direct));
    cICustomChoreoQueue *const c = e.c;
    switch (op) {
    case 0: {
        cIEventKey *const key = AnyKey(rng);
        if (direct)
            Body<PushKeyFn>(original, 0x2bb920, &cCustomChoreoQueueAdapters::PushKey)(c, nullptr, key);
        else
            c->PushKey(key);
        break;
    }
    case 1: {
        for (unsigned i = 0; i < 4; ++i) gList.value[i] = P(AnyKey(rng));
        gList.value[4] = kListCounts[rng() % 6];
        cIEventKeyList *const list = reinterpret_cast<cIEventKeyList *>(&gList);
        if (direct)
            Body<PushKeysFn>(original, 0x2bb9b0, &cCustomChoreoQueueAdapters::PushKeys)(c, nullptr, list);
        else
            c->PushKeys(list);
        break;
    }
    case 2:
    case 3: {
        const auto &keys = Object(e)->mKeys;
        if (!keys.empty() && !keys.front().Get()) { // the narrowing (above): never popped
            drawfx::Note("front null, not popped", 0);
            break;
        }
        cIEventKey *out = reinterpret_cast<cIEventKey *>(uintptr_t(0x5e5e0003));
        const bool r = direct ? Body<PopKeyFn>(original, 0x2bb820, &cCustomChoreoQueueAdapters::PopKey)(c, nullptr, &out)
                              : c->PopKey(&out);
        drawfx::Note("pop", {uint8_t(r), drawfx::Norm(P(out))});
        DumpKeys(e);
        if (r && out) out->Release();
        break;
    }
    case 4:
        if (rng() % 3 == 0) {
            if (direct)
                Body<ClearKeysFn>(original, 0x2bbd90, &cCustomChoreoQueueAdapters::ClearKeys)(c, nullptr);
            else
                c->ClearKeys();
        }
        break;
    case 5: drawfx::Note("key count", uint32_t(c->KeyCount())); break;
    default: { // QueryInterface of the class's iid (and others) through each face
        const uint32_t iid = rng() % 4 ? cICustomChoreoQueue::kIid : kIids[rng() % 8];
        void *out = nullptr;
        void **const where = rng() % 8 ? &out : nullptr;
        bool r = false;
        const unsigned face = rng() % 4;
        if (direct)
            r = Body<QueryFn>(original, 0x2bbd00, &cCustomChoreoQueueAdapters::QueryInterface)(e.m.referent, nullptr, iid,
                                                                                               where);
        else if (face == 0)
            r = e.m.base->QueryInterface(iid, where);
        else if (face == 1)
            r = e.m.referent->QueryInterface(iid, where);
        else if (face == 2)
            r = e.m.q->QueryInterface(iid, where);
        else
            r = c->QueryInterface(iid, where);
        drawfx::Note("query", {iid, face, uint8_t(r), drawfx::Norm(P(out))});
        if (!out) break;
        if (iid == cICustomChoreoQueue::kIid) // its own slots 0-2 are not IUnknown's: released through its virtual base
            static_cast<cICustomChoreoQueue *>(out)->Release();
        else if (iid == cIChoreoQueue::kIid)
            static_cast<cIChoreoQueue *>(out)->Release();
        else if (iid != 0xfb859324)
            static_cast<cIGZUnknown *>(out)->Release();
        break;
    }
    }
}

// The owner and next cleared, the test's extra references dropped, then the queue destroyed by the drawn route.
void DropCustom(const Custom &e, bool original, std::mt19937 &rng)
{
    if (e.m.base->GetNext()) e.m.base->SetNext(nullptr);
    drawfx::Note("custom face release", e.c->Release());
    drawfx::Note("face release", e.m.q->Release());
    const unsigned route = rng() % 3;
    drawfx::Note("destroy route", route);
    void *const object = e.m.object;
    if (route == 0) {
        drawfx::Note("last release", e.m.base->Release());
    } else if (route == 1) {
        // Any flags (bit 0 frees; bit 1, the array form's, means nothing here): whether the block was freed is noted.
        const uint32_t flags = rng() % 4;
        drawfx::Note("delete flags", flags);
        bool freed = false;
        {
            shape::DeleteRecorder deletes; // frees what it recorded when it ends (process heap blocks, both sides)
            deletes.Begin();
            void *const r = Body<DeletingFn>(original, 0x2bb6d0,
                                             reinterpret_cast<DeletingFn>(&cCustomChoreoQueueAdapters::DeletingDestructor))(
                object, nullptr, flags);
            deletes.End();
            drawfx::Note("deleted", drawfx::Norm(P(r)));
            freed = deletes.Deleted(object);
            drawfx::Note("block freed", uint32_t(freed));
        }
        if (!freed) ::operator delete(object);
    } else {
        Body<DestructFn>(original, 0x2bb640, reinterpret_cast<DestructFn>(&cCustomChoreoQueueAdapters::Destruct))(object,
                                                                                                             nullptr);
        ::operator delete(object); // both sides' blocks are the process heap's (the fixture's note)
    }
    gQueue = nullptr;
}

} // namespace

// Random calls through the faces of each side's queue (cChoreoQueue's operations and the key list's).
DIFF_TEST(SG_CustomChoreoQueue_Slots, 0x2bbaa0)
{
    gCtx = &ctx;
    gClass = &kCustomClass;
    sgfx::RegistryScope registry(kExtensionRegistry);
    shape::StandIn registryStand{0x1485f0, &nGZEvent::cAbstractBehaviorType::RegistryFor, &pdfx::StandRegistry<pdfx::kBaseRegistryMap>};
    shape::StandIn findStand{0xae7490, &nGZSceneGraph::FindNodeByName, &StandFindNodeByName};
    shape::StandIn showStand{0xae2e70, &nGZSceneGraph::ShowPlayingAnimations, &StandShowPlaying};
    shape::StandIn removeStand{0xaf4120, &nGZSceneGraph::RemoveBillboardTextOutput, &StandRemoveBillboard};
    shape::StandIn makeStand{0xaf3860, &nGZSceneGraph::MakeBillboardTextOutput, &StandMakeBillboard};
    shape::StandIn frameworkStand{0x1ae18d, &GZCOM, &StandFramework};
    shape::StandIn crcStand{0xae6870, &nGZSceneGraph::NameCrc, &StandNameCrc};
    shape::StandIn dataListStand{0xaeb5b0, &nGZSceneGraph::FindDataList, &StandFindDataList};
    MissingRecordScope missing;
    sgfx::CheckSides(ctx, "custom slots", 128, BuildCustomWorld, [&](bool original, std::mt19937 &rng) {
        const Custom e = MakeCustom(original);
        DumpCustom(e);
        e.m.base->SetOwner(reinterpret_cast<cIObjectGraphNode *>(&w.owner));
        if (rng() % 4) e.m.q->CollectIKTargets(rng() % 2 != 0);
        if (rng() % 4) e.m.q->SetManager(reinterpret_cast<cIAnimManager *>(&w.manager));
        for (int k = 0; k < 96; ++k) {
            const bool own = rng() % 2 != 0;
            const unsigned op = own ? rng() % 7 : rng() % 76;
            drawfx::Note(own ? "own op" : "op", op);
            char step[40];
            std::snprintf(step, sizeof(step), "step %d, %s %u", k, own ? "own op" : "op", op);
            sgfx::MarkStep(ctx, step);
            if (own)
                OwnOp(e, original, op, rng);
            else
                Operate(e.m, op, rng);
            if (k % 8 == 7) DumpCustom(e);
        }
        DumpCustom(e);
        DropCustom(e, original, rng);
        for (const Key &k : gKeys) drawfx::Note("key refs at the end", {k.id, uint32_t(k.refs)});
        NoteWorld();
    });
    w.manager2.Drop();
    gClass = &kChoreoQueueClass;
}
