// Differential tests of nGZSceneDBAnim::cAnimManager (lane 261124q, row SDB-2; src/sg/cAnimManager.h).
//
// Each side's manager comes from its own factory: the game's 0xa25970 (new 0x78, the constructor 0xa25380) and ours
// Create; each is driven through its own vtables (the game side through the vtordisp thunks of 0xe67b3c / 0xe67bac).
//
//   SG_AnimManager_Slots   random calls through the manager's three faces: the cIAnimManager face (every slot: SetTimer
//                          over two timer fakes and null, Update with queues whose Update deactivates, removes or
//                          activates queues while the manager walks its lists, OnTimerWrap, the queue and active
//                          getters, AddQueue / RemoveQueue / Activate / Deactivate / Flush, GetSceneNode, Timer, the
//                          index and count slots, Detach), cIExtension (QueryInterface over the iids, IsKindOf, the type
//                          name, GetDescription, Clone, owner, next, the event slots with listeners on our connection
//                          manager and the registry's statics in place, GetEventIds walked) and the referent face (its
//                          type-info record, Read, Write, GetOwnerInfo). Every 8 calls and at the end the manager is
//                          dumped through its own getters, with the timers' listener lists and every queue's count,
//                          owner and stored manager. The last reference then dropped (the destructor 0xa254a0 runs
//                          Detach's body: the queues told, the timer left).
//
// Fakes (each read from the code that implements or calls it in the image):
//   timers  a cIAnimTimer face (its vtable an embedded fake, a vbptr at +4 to a cIGZUnknown fake holding the count, as
//           MSVC lays out `public virtual cIGZUnknown`): AddListener (5) appends, RemoveListenerAt (6) erases in range,
//           GetTicks (11) answers the ticks word, FindListener (14) the first index or -1, as cAnimTimer's 0xa10650 /
//           0xa10670 / 0x262980 / 0xa106f0 (src/sg/cAnimTimer.cpp); every other slot unsettled.
//   queues  a cIChoreoQueue face (slots 0-3: Stop, Update, OnTimerWrap, SetManager; vbptr at +4 to a cIExtension fake,
//           sgfx::MakeExtension, owner word a queue node or 0), the face and order of tests/sg_utilities_choreo.cpp's
//           queues; SetManager stores its argument (cChoreoQueue's 0x9d4d40 keeps it uncounted). Update runs the queue's
//           script for that call (chosen by the test before each Update): nothing, Deactivate(self, list),
//           RemoveQueue(self), Activate(self, 1 - list) or Activate(the next queue, 0), as cChoreoQueue's Update
//           0x9d2a00 calls back into its manager.
//   nodes   sgfx::MakeNode; RemoveExtension (23) as cObjectGraphNodeImpl::RemoveExtension (0xa4b0d0, ours
//           src/sg/cObjectGraphNodeImpl.cpp): the extension counted up, its owner cleared, counted down. The fake holds
//           no reference on its extensions, so the unlink (the node's own reference dropped) is left out. The manager's
//           node also answers cISceneNode (0x516c708) with a scene fake, counted.
//
// Narrowings (stricter than the game): AddQueue is never given null (0xa255f0 would call SetManager through it); queue
// and active indices are always in range (0xa258e4 / 0xa258fd have no check); no queue script activates on list 1 while
// Update walks list 1 (0xa25820 takes that list's end first, so a push there reads past a moved buffer on both sides).
//
// RVAs these tests reach (status entries cite them): the factory 0xa25970, the constructor 0xa25380, the destructor
// 0xa254a0 and its deleting destructor 0xa255c0, QueryInterface 0xa25dd0, GetTypeInfo 0xa26130, Write 0xa261e0,
// IsKindOf 0xa260b0, the type name 0xa25946, and the cIAnimManager bodies: SetTimer 0xa25f20, Detach 0xa25fe0, Update
// 0xa25820, OnTimerWrap 0xa260d0, GetQueue 0xa258e4, AddQueue 0xa255f0, RemoveQueue 0xa257c2, GetActive 0xa258fd,
// Activate 0xa256b7, Deactivate 0xa25760, Flush 0xa25b20, GetSceneNode 0xa25e40, IndexOfQueue 0xa25a20, QueueCount
// 0xa25ac6, IndexOfActive 0xa25a55, ActiveCount 0xa25ada; and every vtordisp thunk of 0xe67b3c / 0xe67bac the game side
// calls through: 0xa25dc2 0xa25755 0xa25e27 0xa259f6 0xa25a01 0xa25f05 0xa25956 0xa25e1c 0xa25925 0xa25930 0xa25a0c
// 0xa25abb 0xa258ce 0xa258d9 0xa258c3 0xa25ab0 0xa25fb5 0xa25fc0 0xa2609d 0xa25aa5 0xa2593b 0xa25f10 0xa25fcb 0xa25810
// 0xa260d0 0xa255e0 0xa257c2 0xa256b7 0xa25760 0xa25b09 0xa25e32 0xa25a17 0xa25a55.
#include "code_patch.h"
#include "difftest.h"
#include "gz_registry_fx.h"
#include "sgfx.h"

#include "rz/cRZString.h"
#include "sg/cAnimManager.h"
#include "word_ptr.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>

namespace {

using namespace nGZSceneGraph;
using nGZSceneDBAnim::cAnimManager;
using nGZSceneDBAnim::cIAnimManager;
using nGZSceneDBAnim::cIAnimTimer;
using nGZSceneDBAnim::cIChoreoQueue;
using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using drawfx::Slot;

constexpr uint32_t kFactory = 0xa25970;
constexpr uint32_t kObjectTag = 0x7b000000;
constexpr int kExtensionOffset = 0x68; // cIExtension in the game's object (0x78 bytes)
using FactoryFn = cIGZUnknown *(__cdecl *)();

difftest::Context *gCtx;
cIAnimManager *gMgr; // the side's manager face, for the queues' scripts

// ---- a cIGZString as GetDescription uses it (FromChar, slot 4), as tests/sg_bone_data_extension.cpp ----
inline constexpr Slot kTextSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ui"}, {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},          {2, Ret::Int, false, "", ""},
    {1, Ret::Int, true, "FromChar", "s"},        {0, Ret::Int, false, "", ""},
    {0, Ret::Int, false, "", ""},                {0, Ret::Int, false, "", ""},
    {0, Ret::Int, false, "", ""},                {3, Ret::Int, false, "", ""},
    {2, Ret::Int, false, "", ""},                {2, Ret::Int, false, "", ""},
    {2, Ret::Int, false, "", ""},                {3, Ret::Int, false, "", ""},
    {2, Ret::Int, false, "", ""},                {2, Ret::Int, false, "", ""},
    {1, Ret::Int, false, "", ""},
};
inline constexpr drawfx::Iface kText{"Text", 17, kTextSlots};
uint32_t TextFromChar(Fake &self, const uint32_t *a)
{
    sgfx::NoteText("from char", reinterpret_cast<const char *>(uintptr_t(a[0])));
    return P(&self);
}

// ---- the timer's face (src/sg/cIAnimTimer.h), the slots the manager calls settled ----
inline constexpr Slot kTimerSlots[] = {
    {0, Ret::Int, false, "Start", ""},           {0, Ret::Int, false, "Stop", ""},
    {1, Ret::Int, false, "Reset", "u"},          {1, Ret::Int, false, "SetRate", "f"},
    {0, Ret::Int, false, "Update", ""},          {1, Ret::Int, true, "AddListener", "a"},
    {1, Ret::Int, true, "RemoveListenerAt", "u"}, {1, Ret::Int, false, "AddCallback", "a"},
    {1, Ret::Int, false, "RemoveCallbackAt", "u"}, {0, Ret::Int, false, "IsRunning", ""},
    {0, Ret::Float, false, "GetRate", ""},       {0, Ret::Int, true, "GetTicks", ""},
    {0, Ret::Int, false, "GetTime", ""},         {1, Ret::Int, false, "GetListener", "u"},
    {1, Ret::Int, true, "FindListener", "a"},    {0, Ret::Int, false, "ListenerCount", ""},
    {1, Ret::Int, false, "GetCallback", "u"},    {1, Ret::Int, false, "FindCallback", "a"},
    {0, Ret::Int, false, "CallbackCount", ""},
};
inline constexpr drawfx::Iface kTimer{"AnimTimer", 19, kTimerSlots, false, drawfx::kTestTable};

// ---- the queue's face (src/sg/cIAnimManager.h: the four slots the manager calls) ----
inline constexpr Slot kQueueSlots[] = {
    {1, Ret::Int, true, "Stop", "u"},
    {5, Ret::Int, true, "Update", "uuuuu"},
    {1, Ret::Int, true, "OnTimerWrap", "u"},
    {1, Ret::Int, true, "SetManager", "a"},
};
inline constexpr drawfx::Iface kQueue{"ChoreoQueue", 4, kQueueSlots, false, drawfx::kTestTable};

constexpr unsigned kTimers = 2, kQueues = 6, kMaxListeners = 8;

struct Timer {
    sgfx::TagFace face; // vtable (faceFake's thunks), vbptr to `base`
    Fake faceFake;      // ids 50, 51
    Fake base;          // ids 60, 61: the virtual cIGZUnknown, counted
    uint32_t listeners[kMaxListeners];
    unsigned count;
};
struct Queue {
    sgfx::TagFace face; // vtable (faceFake's thunks), vbptr to `base`
    Fake faceFake;      // ids 1200-1205; value[0] the manager SetManager stored
    Fake base;          // ids 200-205: the virtual cIExtension (sgfx::MakeExtension)
    uint8_t script;     // what its next Update does
};

struct World {
    Fake text;     // id 330
    Fake owner;    // id 100: the manager's node; its referent face is `ownerRef`, cISceneNode `scene`
    Fake ownerRef; // id 310: GetOwnerInfo (6) answers 0x600 + seed
    Fake scene;    // id 110
    Fake queueNode[2]; // ids 120, 121: the queues' owners
    Fake next[3];      // ids 320-322
    Fake listener[2];  // ids 500, 501
    Timer timer[kTimers];
    Queue queue[kQueues];
    sgfx::Manager manager;
    uint32_t seed = 0;
};
World w;

cIChoreoQueue *FaceOf(Queue &q) { return reinterpret_cast<cIChoreoQueue *>(&q.face); }
cIAnimTimer *FaceOf(Timer &t) { return reinterpret_cast<cIAnimTimer *>(&t.face); }

// The plain behaviour type's event registry (0x1485f0: GetEventAttribute 0xa3b990 asks it), as tests/sg_extension.cpp.
constexpr sgfx::RegistryStatics kExtensionRegistry{0x10c94f4, 0x10c94fc, 0x10c9510, 0x10c9518};
constexpr uint32_t kConnectionChanged = 0x5b51e806; // cConnectionChangedEvent: OnEvent syncs the active bit
const uint32_t kEvents[] = {sgfx::kRegistryIds[0], sgfx::kRegistryIds[1], sgfx::kRegistryIds[2], 0x5678};

// The record GetEventAttribute copies for an unknown event (0x106a48c) is all zeros in the unstarted image: a pattern
// shows a wrong record address (as tests/sg_data_list_extension.cpp).
struct MissingRecordScope {
    static constexpr uint32_t kAt = 0x106a48c;
    uint32_t saved[6];
    nGZEvent::cEventAttribute savedOurs = nGZEvent::behavior_mt::gMissingRecord;
    MissingRecordScope()
    {
        std::memcpy(saved, GameAddress<void>(kAt), sizeof saved);
        for (uint32_t i = 0; i < 6; ++i) {
            GameAddress<uint32_t>(kAt)[i] = 0x5ec0de00 + i;
            reinterpret_cast<uint32_t *>(&nGZEvent::behavior_mt::gMissingRecord)[i] = 0x5ec0de00 + i;
        }
    }
    ~MissingRecordScope()
    {
        std::memcpy(GameAddress<void>(kAt), saved, sizeof saved);
        nGZEvent::behavior_mt::gMissingRecord = savedOurs;
    }
};

// ---- handlers ----
Timer &TimerOf(Fake &faceFake) { return w.timer[faceFake.id - 50]; }
uint32_t TimerAddListener(Fake &self, const uint32_t *a)
{
    Timer &t = TimerOf(self);
    if (t.count < kMaxListeners) t.listeners[t.count++] = a[0];
    else drawfx::Note("timer listeners full", self.id);
    return 0;
}
uint32_t TimerRemoveListenerAt(Fake &self, const uint32_t *a)
{
    Timer &t = TimerOf(self);
    if (a[0] < t.count) {
        for (unsigned i = a[0]; i + 1 < t.count; ++i) t.listeners[i] = t.listeners[i + 1];
        --t.count;
    }
    return 0;
}
uint32_t TimerTicks(Fake &self, const uint32_t *) { return self.value[0]; }
uint32_t TimerFindListener(Fake &self, const uint32_t *a)
{
    Timer &t = TimerOf(self);
    for (unsigned i = 0; i < t.count; ++i)
        if (t.listeners[i] == a[0]) return i;
    return 0xffffffffu;
}

uint32_t QueueUpdate(Fake &self, const uint32_t *a)
{
    const unsigned index = self.id - 1200;
    Queue &q = w.queue[index];
    const int32_t list = int32_t(a[1]);
    switch (q.script) {
    case 1: gMgr->Deactivate(FaceOf(q), list); break;
    case 2: gMgr->RemoveQueue(FaceOf(q)); break;
    case 3: gMgr->Activate(FaceOf(q), 1 - list); break; // list 1 only from list 0's walk (a narrowing: above)
    case 4: gMgr->Activate(FaceOf(w.queue[(index + 1) % kQueues]), 0); break;
    default: break;
    }
    return 0;
}
uint32_t QueueNothing(Fake &, const uint32_t *) { return 0; } // (slot 2 is not Release: a handler stops the count)
uint32_t QueueSetManager(Fake &self, const uint32_t *a) { return self.value[0] = a[0], 0; }

// RemoveExtension(extension), as cObjectGraphNodeImpl::RemoveExtension: AddRef, SetOwner(null), Release through the
// extension's own vtable (the unlink left out: the fake node holds no reference).
uint32_t NodeRemoveExtension(Fake &, const uint32_t *a)
{
    void *const ext = reinterpret_cast<void *>(uintptr_t(a[0]));
    void **const vt = *static_cast<void ***>(ext);
    using CountFn = uint32_t(__thiscall *)(void *);
    using SetOwnerFn = void *(__thiscall *)(void *, void *);
    reinterpret_cast<CountFn>(vt[1])(ext);
    reinterpret_cast<SetOwnerFn>(vt[21])(ext, nullptr);
    reinterpret_cast<CountFn>(vt[2])(ext);
    return 0;
}

void BuildWorld(uint32_t seed, drawfx::Cells &cells)
{
    w.seed = seed;
    w.text.Reset<kText>(330);
    w.text.On(4, &TextFromChar);
    sgfx::gReader.Reset();
    sgfx::gWriter.Reset();
    sgfx::MakeNode(w.owner, 100);
    w.owner.On(23, &NodeRemoveExtension);
    w.ownerRef.Reset<sgfx::kReferent>(310);
    w.ownerRef.Returns(6, 0x600u + seed);
    sgfx::SetWord(w.owner, sgfx::kReferentWord, &w.ownerRef);
    w.scene.Reset<sgfx::kUnknown>(110);
    w.owner.AddFace(cISceneNode::kIid, w.scene);
    for (unsigned i = 0; i < 2; ++i) {
        sgfx::MakeNode(w.queueNode[i], 120 + i);
        w.queueNode[i].On(23, &NodeRemoveExtension);
    }
    for (unsigned i = 0; i < 3; ++i) sgfx::MakeExtension(w.next[i], 320 + i);
    sgfx::MakeListener(w.listener[0], 500, true);
    sgfx::MakeListener(w.listener[1], 501, seed % 2 != 0);
    for (unsigned i = 0; i < kTimers; ++i) {
        Timer &t = w.timer[i];
        t.base.Reset<sgfx::kUnknown>(60 + i);
        t.faceFake.Reset<kTimer>(50 + i);
        t.face.vbptr = t.face.vbtable;
        t.face.vbtable[0] = -4;
        t.face.vbtable[1] = int32_t(P(&t.base) - P(&t.face.vbptr));
        t.faceFake.Embed(&t.face);
        t.faceFake.On(5, &TimerAddListener);
        t.faceFake.On(6, &TimerRemoveListenerAt);
        t.faceFake.On(11, &TimerTicks);
        t.faceFake.On(14, &TimerFindListener);
        t.faceFake.value[0] = seed * 37u + i * 1000u;
        t.count = 0;
        std::memset(t.listeners, 0, sizeof t.listeners);
        drawfx::AddRange(&t.face, sizeof(t.face), 0x7d000000 | ((50 + i) << 8));
    }
    for (unsigned i = 0; i < kQueues; ++i) {
        Queue &q = w.queue[i];
        sgfx::MakeExtension(q.base, 200 + i);
        q.base.value[sgfx::kExtOwnerWord] = (seed + i) % 3 ? P(&w.queueNode[(seed + i) % 2]) : 0;
        q.faceFake.Reset<kQueue>(1200 + i);
        q.face.vbptr = q.face.vbtable;
        q.face.vbtable[0] = -4;
        q.face.vbtable[1] = int32_t(P(&q.base) - P(&q.face.vbptr));
        q.faceFake.Embed(&q.face);
        q.faceFake.On(1, &QueueUpdate);
        q.faceFake.On(2, &QueueNothing);
        q.faceFake.On(3, &QueueSetManager);
        q.script = 0;
        drawfx::AddRange(&q.face, sizeof(q.face), 0x7d000000 | ((1200 + i) << 8));
    }
    w.manager.Drop(); // the other side's
    w.manager.Use(cells, cExtensionBehaviorTraits::kEventManagerCell);
}

void NoteWorld()
{
    for (const Fake &e : w.next) drawfx::Note("next refs", {e.id, uint32_t(e.refs)});
    for (const Fake &l : w.listener) drawfx::Note("listener refs", {l.id, uint32_t(l.refs)});
    drawfx::Note("owner refs", {uint32_t(w.owner.refs), uint32_t(w.scene.refs)});
    for (const Queue &q : w.queue) drawfx::Note("queue at end", {q.base.id, uint32_t(q.base.refs), drawfx::Norm(q.faceFake.value[0])});
    for (const Timer &t : w.timer) drawfx::Note("timer at end", {t.base.id, uint32_t(t.base.refs), t.count});
    sgfx::gReader.NoteNames();
}

// ---- the manager ----
struct Manager {
    cIExtension *base = nullptr;
    cIAnimManager *mgr = nullptr;
    cIGZPersistSerializableReferent *referent = nullptr;
};

Manager Make(bool original)
{
    Manager m;
    cIGZUnknown *const made = original ? gCtx->Original<FactoryFn>(kFactory)() : cAnimManager::Create();
    m.base = static_cast<cIExtension *>(made);
    drawfx::AddRange(reinterpret_cast<uint8_t *>(m.base) - kExtensionOffset, 0x78, kObjectTag);
    drawfx::Note("first count", m.base->AddRef());
    void *face = nullptr;
    drawfx::Note("query manager face", {uint8_t(m.base->QueryInterface(cIAnimManager::kIid, &face)), drawfx::Norm(P(face))});
    m.mgr = static_cast<cIAnimManager *>(face);
    m.referent = m.base->GetPersistReferent();
    drawfx::Note("referent", drawfx::Norm(P(m.referent)));
    // A null out answers false before the iid is looked at (0xa25dd0), through every face.
    drawfx::Note("query null out", {uint8_t(m.base->QueryInterface(cIAnimManager::kIid, nullptr)),
                                    uint8_t(m.mgr->QueryInterface(cIAnimManager::kIid, nullptr)),
                                    uint8_t(m.referent->QueryInterface(cIAnimManager::kIid, nullptr))});
    gMgr = m.mgr;
    return m;
}

// The owner cleared first (the destructor's Detach would otherwise take the dying manager off the node, counting it up
// and down from 0), then every reference the test holds dropped, each answer noted (the last destroys the manager).
void Drop(const Manager &m)
{
    if (m.base->GetOwner()) m.base->SetOwner(nullptr);
    if (m.base->GetNext()) m.base->SetNext(nullptr);
    drawfx::Note("face release", m.mgr->Release());
    drawfx::Note("last release", m.base->Release());
    gMgr = nullptr;
}

void Dump(cIAnimManager *m)
{
    const int32_t queues = m->QueueCount();
    drawfx::Note("queues", uint32_t(queues));
    for (int32_t i = 0; i < queues; ++i)
        drawfx::Note("queue", {drawfx::Norm(P(m->GetQueue(i))), drawfx::Norm(P(m->GetQueueConst(i)))});
    for (int32_t list = 0; list < 2; ++list) {
        const int32_t count = m->ActiveCount(list);
        drawfx::Note("active count", {uint32_t(list), uint32_t(count)});
        for (int32_t i = 0; i < count; ++i)
            drawfx::Note("active", {drawfx::Norm(P(m->GetActive(i, list))), drawfx::Norm(P(m->GetActiveConst(i, list)))});
    }
    drawfx::Note("timer", drawfx::Norm(P(m->Timer())));
    for (const Timer &t : w.timer) {
        drawfx::Note("timer refs", {t.base.id, uint32_t(t.base.refs), t.count});
        for (unsigned i = 0; i < t.count; ++i) drawfx::Note("timer listener", drawfx::Norm(t.listeners[i]));
    }
    for (const Queue &q : w.queue)
        drawfx::Note("queue state", {q.base.id, uint32_t(q.base.refs), drawfx::Norm(q.faceFake.value[0]),
                                     drawfx::Norm(q.base.value[sgfx::kExtOwnerWord])});
}

// ---- the operations ----
const uint32_t kIids[] = {cIAnimManager::kIid, cIExtension::kIid, 0x5b0aaa74, 0xbb11a53e, 0x3b253dc7, 0xfb859324, 1,
                          cIChoreoQueue::kIid};

cIChoreoQueue *AnyQueue(std::mt19937 &rng) { return FaceOf(w.queue[rng() % kQueues]); }

void NoteIdRange(nGZEvent::cAttributeIDRange ids)
{
    unsigned steps = 0;
    while (steps < 20 && !ids.mCurrent->IsEqual(ids.mEnd)) {
        drawfx::Note("event id", ids.mCurrent->Get());
        ids.mCurrent->Next();
        ++steps;
    }
    drawfx::Note("event ids", steps);
    nGZEvent::ReleaseIteratorRange(reinterpret_cast<cIGZUnknown *const *>(&ids));
}

void Operate(const Manager &e, unsigned op, std::mt19937 &rng)
{
    cIAnimManager *const m = e.mgr;
    switch (op) {
    case 0: {
        const unsigned k = rng() % 3;
        m->SetTimer(k < kTimers ? FaceOf(w.timer[k]) : nullptr);
        break;
    }
    case 1:
    case 2:
    case 3:
    case 43: {
        for (Queue &q : w.queue) q.script = uint8_t(rng() % 3 ? 0 : 1 + rng() % 4);
        // C++ bools (narrowed from whole words: the original forwards its two argument words to the queues, which
        // test only their low bytes, and every caller passes a bool; the queue fakes do not read them).
        const bool a1 = rng() % 2 != 0, a2 = rng() % 2 != 0;
        m->Update(a1, a2);
        break;
    }
    case 4: m->OnTimerWrap(int32_t(rng() % 201) - 100); break;
    case 5: {
        const int32_t count = m->QueueCount();
        if (count) {
            const int32_t i = int32_t(rng() % uint32_t(count));
            drawfx::Note("get queue", {uint32_t(i), drawfx::Norm(P(m->GetQueue(i))), drawfx::Norm(P(m->GetQueueConst(i)))});
        }
        break;
    }
    case 6:
    case 7: m->AddQueue(AnyQueue(rng)); break;
    case 8:
    case 9: m->RemoveQueue(AnyQueue(rng)); break;
    case 10: {
        const int32_t list = int32_t(rng() % 2);
        const int32_t count = m->ActiveCount(list);
        if (count) {
            const int32_t i = int32_t(rng() % uint32_t(count));
            drawfx::Note("get active", {uint32_t(list), uint32_t(i), drawfx::Norm(P(m->GetActive(i, list))),
                                        drawfx::Norm(P(m->GetActiveConst(i, list)))});
        }
        break;
    }
    case 11:
    case 12: m->Activate(AnyQueue(rng), int32_t(rng() % 2)); break;
    case 13:
    case 14: m->Deactivate(AnyQueue(rng), int32_t(rng() % 2)); break;
    case 15:
    case 16: m->Flush(); break;
    case 17:
        drawfx::Note("scene node", {drawfx::Norm(P(m->GetSceneNode())), uint32_t(w.scene.refs), uint32_t(w.owner.refs)});
        break;
    case 18: drawfx::Note("timer", drawfx::Norm(P(m->Timer()))); break;
    case 19: {
        cIChoreoQueue *const q = AnyQueue(rng);
        drawfx::Note("index of queue", {uint32_t(m->IndexOfQueue(q)), uint32_t(m->QueueCount())});
        break;
    }
    case 20: {
        cIChoreoQueue *const q = AnyQueue(rng);
        const int32_t list = int32_t(rng() % 2);
        drawfx::Note("index of active", {uint32_t(m->IndexOfActive(q, list)), uint32_t(m->ActiveCount(list))});
        break;
    }
    case 21:
        if (rng() % 2) { // rarer than the others: it empties the manager
            m->Detach();
            drawfx::Note("detached owner", drawfx::Norm(P(e.base->GetOwner())));
        }
        break;
    case 22: { // the world: a timer's ticks, or a queue's owner
        if (rng() % 2) {
            w.timer[rng() % kTimers].faceFake.value[0] = rng() % 100000;
        } else {
            Queue &q = w.queue[rng() % kQueues];
            const unsigned k = rng() % 3;
            q.base.value[sgfx::kExtOwnerWord] = k < 2 ? P(&w.queueNode[k]) : 0;
        }
        break;
    }
    case 23: { // QueryInterface through either face
        const uint32_t iid = kIids[rng() % 8];
        void *out = nullptr;
        const bool r = rng() % 2 ? e.base->QueryInterface(iid, rng() % 8 ? &out : nullptr)
                                 : e.referent->QueryInterface(iid, rng() % 8 ? &out : nullptr);
        drawfx::Note("query", {iid, uint8_t(r), drawfx::Norm(P(out))});
        if (out && iid == cIAnimManager::kIid) // its own slots 0-2 are not IUnknown's: released through its virtual base
            static_cast<cIAnimManager *>(out)->Release();
        else if (out && iid != 0xfb859324)
            static_cast<cIGZUnknown *>(out)->Release();
        break;
    }
    case 24: {
        const uint32_t iid = rng() % 9 ? kIids[rng() % 8] : 0x12345678;
        drawfx::Note("kind of", {iid, uint8_t(e.base->IsKindOf(iid))});
        break;
    }
    case 25:
        sgfx::NoteText("type name", e.base->GetTypeName());
        drawfx::Note("persistent", uint8_t(e.base->IsPersistent()));
        break;
    case 26: e.base->GetDescription(reinterpret_cast<cIGZString *>(&w.text)); break;
    case 27: drawfx::Note("clone", drawfx::Norm(P(e.base->Clone()))); break;
    case 28: {
        cPersistTypeInfo info = e.referent->GetTypeInfo();
        sgfx::NoteTypeInfo("type info", &info);
        if (info.mName) info.mName->Release();
        break;
    }
    case 29: e.referent->Write(reinterpret_cast<ifaces::cIGZPersistWriter *>(&sgfx::gWriter.fake)); break;
    case 30: { // Read: the class's record and cExtension's (the reader's queue refilled, so it stays within its 32)
        sgfx::gReader.versionCount = sgfx::gReader.versionAt = 0;
        sgfx::gReader.Version(rng() % 4).Version(3);
        e.referent->Read(reinterpret_cast<ifaces::cIGZPersistReader *>(&sgfx::gReader.fake));
        drawfx::Note("read to", sgfx::gReader.versionAt);
        break;
    }
    case 31: {
        cIObjectGraphNode *owner = rng() % 3 ? reinterpret_cast<cIObjectGraphNode *>(&w.owner) : nullptr;
        drawfx::Note("set owner", drawfx::Norm(P(e.base->SetOwner(owner))));
        drawfx::Note("owner", {drawfx::Norm(P(e.base->GetOwner())), drawfx::Norm(P(e.base->GetOwnerConst())),
                               drawfx::Norm(e.referent->GetOwnerInfo())});
        break;
    }
    case 32: {
        const unsigned k = rng() % 4;
        cIExtension *const next = k < 3 ? reinterpret_cast<cIExtension *>(&w.next[k]) : nullptr;
        const bool changes = next != e.base->GetNext();
        const uint32_t r = e.base->SetNext(next);
        drawfx::Note("set next", {uint32_t(changes), changes ? r : 0});
        drawfx::Note("next", {drawfx::Norm(P(e.base->GetNext())), drawfx::Norm(P(e.base->GetNextConst()))});
        break;
    }
    case 33: {
        cIGZUnknown *const listener = reinterpret_cast<cIGZUnknown *>(&w.listener[rng() % 2]);
        if (rng() % 2)
            e.base->Connect(kEvents[rng() % 4], listener, 0x500 + rng() % 2);
        else
            e.base->Disconnect(kEvents[rng() % 4], listener, 0x500 + rng() % 2);
        break;
    }
    case 34:
        if (rng() % 2)
            e.base->NotifyListeners(kEvents[rng() % 4], rng(), nullptr);
        else
            drawfx::Note("asked", uint8_t(e.base->AskListeners(kEvents[rng() % 4], rng(), nullptr)));
        break;
    case 35:
        e.base->OnEvent(rng() % 2 ? kConnectionChanged : 0x1234, rng(), nullptr, AsPtr(rng()));
        drawfx::Note("active", {e.base->IsActive(), e.base->GetEventCount()});
        break;
    case 36: {
        const nGZEvent::cEventAttribute a = e.base->GetEventAttribute(kEvents[rng() % 4]);
        drawfx::Note("event attribute", {a.mId, drawfx::Norm(P(a.mName)), a.mCount, a.mTypeId, a.mKind, a.mDataSize});
        break;
    }
    case 37: NoteIdRange(e.base->GetEventIds()); break;
    case 38: drawfx::Note("on query", uint8_t(e.base->OnQuery(kEvents[rng() % 4], rng(), nullptr))); break;
    case 39:
        e.base->SetAttribute(rng(), rng(), AsPtr(rng()));
        e.base->GetAttribute(AsPtr(rng()), rng(), rng());
        break;
    case 40: {
        const uint32_t up = e.base->AddRef();
        drawfx::Note("counts", {up, e.base->Release()});
        break;
    }
    case 41: drawfx::Note("referent", drawfx::Norm(P(e.base->GetPersistReferent()))); break;
    default: { // 42
        const uint32_t up = e.referent->AddRef();
        drawfx::Note("referent counts", {up, e.referent->Release()});
        break;
    }
    }
}

} // namespace

// Random calls through the three faces of each side's manager.
DIFF_TEST(SG_AnimManager_Slots, 0xa25970)
{
    gCtx = &ctx;
    sgfx::RegistryScope registry(kExtensionRegistry);
    shape::StandIn registryStand{0x1485f0, &nGZEvent::cAbstractBehaviorType::RegistryFor, &pdfx::StandRegistry<pdfx::kBaseRegistryMap>};
    MissingRecordScope missing;
    sgfx::CheckSides(ctx, "slots", 64, BuildWorld, [&](bool original, std::mt19937 &rng) {
        const Manager e = Make(original);
        Dump(e.mgr);
        // Most seeds start owned, with a timer and a few queues, some active.
        if (rng() % 4) e.base->SetOwner(reinterpret_cast<cIObjectGraphNode *>(&w.owner));
        if (rng() % 4) e.mgr->SetTimer(FaceOf(w.timer[rng() % kTimers]));
        for (unsigned k = 2 + rng() % 3; k; --k) {
            cIChoreoQueue *const q = AnyQueue(rng);
            e.mgr->AddQueue(q);
            if (rng() % 2) e.mgr->Activate(q, int32_t(rng() % 2));
        }
        for (int k = 0; k < 48; ++k) {
            const unsigned op = rng() % 44;
            drawfx::Note("op", op);
            char step[32];
            std::snprintf(step, sizeof(step), "step %d, op %u", k, op);
            sgfx::MarkStep(ctx, step);
            Operate(e, op, rng);
            if (k % 8 == 7) Dump(e.mgr);
        }
        Dump(e.mgr);
        Drop(e);
        NoteWorld();
    });
    w.manager.Drop();
}
