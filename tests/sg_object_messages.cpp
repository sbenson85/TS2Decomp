// Differential test of nTSSG::cObject's AfterPrimitive 0x2601d0 (the aggregate's slot 16, run by the simulator once a
// primitive has run; lane 261126k; src/sg/cObjectMessages.cpp). Both sides run on a world built afresh from the same
// seed; each receiver is a fake of its own with a table of the slots the body calls, every slot at its image arity:
//   the behaviour node ifaces::cTSBehaviorNode 3 / 16, the stack element ifaces::cTSTreeStackElem 12, the globals
//   ifaces::cITSGlobals 26 and the object table 29;
//   ifaces::cTSObject (the owner, the stack objects, the tracker hosts' main objects, their children, the scene object's
//   owner) 0 / 1 / 2 / 9 / 13 / 47 / 66 / 69 / 71 / 89 / 98 / 174 / 175 / 221, the tree owner 11;
//   the tracker cIEdithMTObject 2 / 6, its hosts 1 / 2 / 7 / 11;
//   the object's cIObject face 24 / 86 / 87 / 120, the held and scene objects (cIObject) 78 / 86 / 87 / 120, released
//   through their virtual base's slot 2;
//   the state service (nTSSG::cTSSGSystem) 66 and its loader 5;
//   the component face 9, its virtual bases [1] (released), [2] the node 24 and [4] the log 2 / 4;
//   the animation queues nGZSceneDBAnim::cIChoreoQueue 39 (released through their base); the person ifaces::cITSPerson
//   1 / 2 / 10; the message server 3.
// Any other slot traps. The model-changed message is the real cRZMessage2Standard on each side (its blocks from a
// stand-in for RZMemory::Malloc 0x1be3b0 / Free 0x1be3a1, both sides); the string-table text comes through tsfake's
// resource manager, each ask logged. Answers the image reads in a byte or a word carry garbage in the rest of eax.
//
// Compared per case: the thrown short; the object's +0x90 / +0x94 / +0x98; the event log (every fake call with its
// arguments, pointers as fake ids, texts by content, the message's fields when it is sent); every counted fake's final
// reference count.
//
// Narrowings (the original crashes or hangs on each, so the game never relies on it): a tracker host never answers itself
// as the next host (the walk never ends), and a host always has a main object (asked unchecked); the tree owner is
// always present (unchecked); the scene object always has an owner when a model loaded (unchecked); the state service
// is always present (unchecked); the message block is always allocated (the null message is called); the component's
// node always hands an animation queue (the null queue is called).
#include "code_patch.h"
#include "difftest.h"
#include "drawfx_core.h"
#include "ts_string_fake.h"

#include "rz/RZMemory.h"
#include "sg/cObjectMessages.h"
#include "ts/cTSString.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

namespace {

struct TrapHit {};

std::vector<uint32_t> gLog;
void L(uint32_t tag, std::initializer_list<uint32_t> words)
{
    gLog.push_back(0xe0000000u | tag << 8 | uint32_t(words.size()));
    for (uint32_t w : words) gLog.push_back(w);
}

struct Fake {
    void **vt;
    uint32_t id;
    int32_t refs;
};
// A face with a vbptr at +4 whose table's second entry leads to its counted base (released through it).
struct Based {
    void **vt;
    const int32_t *vbptr;
    Fake base;
};
// The component face: virtual bases [1] the counted base, [2] the node, [4] the log.
struct Component {
    void **vt;
    const int32_t *vbptr;
    Fake base, node, log;
};
const int32_t kBasedVbtable[2] = {-4, 4};
const int32_t kComponentVbtable[5] = {-4, 4, 16, 0x7fff0000, 28};

// A cTSObject fake: its answers with it.
constexpr unsigned kMaxChildren = 4;
struct Obj {
    void **vt;
    uint32_t id;
    int32_t refs;
    uint32_t attr0, attr38, attr3b, kind, objectId, ret71;
    uint32_t trackerAnswer, personAnswer, sceneAnswer, componentAnswer;
    bool trackerOut, personOut, componentOut;
    Based *sceneOut;
    int32_t count;
    Obj *children[kMaxChildren];
};
struct Host {
    void **vt;
    uint32_t id;
    int32_t refs;
    Obj *main;
    Host *next;
};

template <unsigned N> struct Table {
    void *slots[N];
};

void __fastcall Trap(void *self, void *);
template <unsigned N> void FillTraps(Table<N> &t)
{
    for (auto &s : t.slots) s = reinterpret_cast<void *>(&Trap);
}

constexpr unsigned kTargets = 2, kMains = 2, kChildren = 4, kHeld = 2, kScenes = 2, kQueues = 2, kHosts = 2;
const char *const kTexts[] = {"model", "", "a b", "abcdefghijklmno", "x"};

struct World {
    // the object under test: +0 primary vfptr, +4 vbptr, +0x90 the held scene object, +0x94 / +0x98 the copies,
    // +0x13c the aggregate face, +0x144 the cIObject face
    alignas(8) uint8_t object[0x150];
    int32_t vbtable[3];
    Fake node, elem, globals, objectTable, treeOwner, tracker, state, loader, person, server;
    Obj owner, targets[kTargets], mains[kMains], children[kChildren], sceneOwner;
    Host hosts[kHosts];
    Based held[kHeld], scenes[kScenes], queues[kQueues];
    Component component;
    uint8_t param[0x14];
    uint32_t opcode, stackId, group;
    bool ownerMissing, loaderMissing;
    Obj *found;
    Host *firstHost;
    uint32_t loadAnswer, loaderAnswer, findAnswer, logOn, personData, faceQueueAnswer, serverAnswer;
    Based *faceQueue;
    bool textFound;
    unsigned text;
};
World gW;

uint32_t TextId(const char *text)
{
    if (!text) return 0xdeadu;
    for (unsigned i = 0; i < std::size(kTexts); ++i)
        if (std::strcmp(text, kTexts[i]) == 0) return 0x700 + i;
    return 0xeeeeu;
}

// The message blocks (RZMemory on both sides): numbered in allocation order.
void *gBlocks[8];
uint32_t gBlockCount;

uint32_t Id(const void *p)
{
    if (!p) return 0;
    if (p == gW.object) return 1;
    if (p == gW.object + 0x144) return 2;
    if (p == gW.object + 0x13c) return 3;
    if (p == gW.param) return 4;
    if (p == &gW.elem) return gW.elem.id;
    for (const Fake *f : {&gW.node, &gW.globals, &gW.objectTable, &gW.treeOwner, &gW.tracker, &gW.state, &gW.loader,
                          &gW.person, &gW.server})
        if (p == f) return f->id;
    if (p == &gW.owner) return gW.owner.id;
    if (p == &gW.sceneOwner) return gW.sceneOwner.id;
    for (const Obj &o : gW.targets) if (p == &o) return o.id;
    for (const Obj &o : gW.mains) if (p == &o) return o.id;
    for (const Obj &o : gW.children) if (p == &o) return o.id;
    for (const Host &h : gW.hosts) if (p == &h) return h.id;
    for (const Based &b : gW.held) if (p == &b) return b.base.id + 0x100;
    for (const Based &b : gW.scenes) if (p == &b) return b.base.id + 0x100;
    for (const Based &b : gW.queues) if (p == &b) return b.base.id + 0x100;
    if (p == &gW.component) return gW.component.base.id + 0x100;
    if (p == &gW.component.node) return gW.component.node.id;
    if (p == &gW.component.log) return gW.component.log.id;
    for (uint32_t i = 0; i < gBlockCount && i < std::size(gBlocks); ++i)
        if (p == gBlocks[i]) return 0x4200 + i;
    return 0xdead;
}

void __fastcall Trap(void *self, void *)
{
    L(0xbad, {Id(self)});
    throw TrapHit{};
}

// ---- RZMemory (both sides): the message's block ----
void *__cdecl RzMalloc(uint32_t bytes)
{
    void *const p = ::operator new(bytes ? bytes : 1);
    std::memset(p, 0xa5, bytes);
    if (gBlockCount < std::size(gBlocks)) gBlocks[gBlockCount] = p;
    ++gBlockCount;
    L(0x3b0, {bytes});
    return p;
}
void __cdecl RzFree(void *p)
{
    L(0x3a1, {Id(p)});
    ::operator delete(p);
}

// ---- counted (cIGZUnknown: AddRef 1, Release 2) ----
uint32_t __fastcall AddRef(Fake *self, void *) { L(1, {Id(self)}); return uint32_t(++self->refs); }
uint32_t __fastcall Release(Fake *self, void *) { L(2, {Id(self)}); return uint32_t(--self->refs); }

// ---- the behaviour node: 3 GetOpcode, 16 GetParam; the stack element: 12 ----
uint32_t __fastcall GetOpcode(Fake *self, void *) { L(0x103, {self->id}); return gW.opcode; }
const uint8_t *__fastcall GetParam(Fake *self, void *) { L(0x110, {self->id}); return gW.param; }
uint32_t __fastcall StackObjectId(Fake *self, void *) { L(0x20c, {self->id}); return gW.stackId; }

// ---- the globals: 26 the object table; the table's 29 FindObject ----
void *__fastcall GlobalsObjects(Fake *self, void *) { L(0x31a, {self->id}); return &gW.objectTable; }
void *__fastcall FindObject(Fake *self, void *, int32_t id)
{
    L(0x41d, {self->id, uint32_t(id)});
    return gW.found;
}

// ---- cTSObject ----
uint32_t __fastcall ObjectQuery(Obj *self, void *, uint32_t iid, void **out)
{
    L(0x1000, {self->id, iid, Id(*out)});
    if (iid == 0x5a6216f6u) { // the tracker
        if (self->trackerOut) {
            ++gW.tracker.refs;
            *out = &gW.tracker;
        }
        return self->trackerAnswer;
    }
    if (iid == 0x5a69d3d5u) { // the person
        if (self->personOut) {
            ++gW.person.refs;
            *out = &gW.person;
        }
        return self->personAnswer;
    }
    return 0;
}
uint32_t __fastcall ObjectFace(Obj *self, void *, uint32_t cls, uint32_t iid, void **ref)
{
    L(0x1009, {self->id, cls, iid, Id(*ref)});
    if (iid == 0x1a34f3f4u) {
        if (self->componentOut) {
            ++gW.component.base.refs;
            *ref = &gW.component;
        }
        return self->componentAnswer;
    }
    if (Based *const out = self->sceneOut) {
        ++out->base.refs;
        *ref = out;
    }
    return self->sceneAnswer;
}
uint32_t __fastcall GetAttribute(Obj *self, void *, uint32_t index)
{
    L(0x100d, {self->id, index});
    return index == 0 ? self->attr0 : index == 0x38 ? self->attr38 : index == 0x3b ? self->attr3b : 0x5a5a0000u;
}
uint32_t __fastcall ObjectId(Obj *self, void *) { L(0x102f, {self->id}); return self->objectId; }
int32_t __fastcall ChildCount(Obj *self, void *) { L(0x1042, {self->id}); return self->count; }
Obj *__fastcall ChildAt(Obj *self, void *, int32_t i)
{
    L(0x1045, {self->id, uint32_t(i)});
    return i >= 0 && i < int32_t(kMaxChildren) ? self->children[i] : nullptr;
}
uint32_t __fastcall ObjectSlot71(Obj *self, void *) { L(0x1047, {self->id}); return self->ret71; }
void *__fastcall GetTreeOwner(Obj *self, void *) { L(0x1059, {self->id}); return &gW.treeOwner; }
uint32_t __fastcall ObjectKind(Obj *self, void *) { L(0x1062, {self->id}); return self->kind; }
void __fastcall PlaceChild(Obj *self, void *, void *container, int32_t index, uint32_t a)
{
    L(0x10ae, {self->id, Id(container), uint32_t(index), a});
}
void __fastcall TakeOutChild(Obj *self, void *, uint32_t a, uint32_t b) { L(0x10af, {self->id, a, b}); }
void __fastcall ObjectSlot221(Obj *self, void *) { L(0x10dd, {self->id}); }

// ---- the tree owner: 11 the group ----
uint32_t __fastcall TreeGroup(Fake *self, void *) { L(0x50b, {self->id}); return gW.group; }

// ---- the tracker: 6 GetHost; its hosts: 7 the next host, 11 GetMainObject ----
void *__fastcall GetHost(Fake *self, void *) { L(0x606, {self->id}); return gW.firstHost; }
void *__fastcall NextHost(Host *self, void *) { L(0x707, {self->id}); return self->next; }
void *__fastcall MainObject(Host *self, void *) { L(0x70b, {self->id}); return self->main; }

// ---- the state service: 66 the loader; the loader's 5 (scene object, name, 0) ----
void *__fastcall StateLoader(Fake *self, void *) { L(0x842, {self->id}); return gW.loaderMissing ? nullptr : &gW.loader; }
uint32_t __fastcall LoaderLoad(Fake *self, void *, void *scene, cTSString *name, uint32_t a)
{
    L(0x905, {self->id, Id(scene), TextId(name->mString.ToChar()), a});
    return gW.loaderAnswer;
}

// ---- cIObject (the object's face, the held and scene objects) ----
uint32_t __fastcall FindExtension(void *self, void *, uint32_t iid, void **out, void *a)
{
    L(0x2018, {Id(self), iid, Id(*out), Id(a)});
    if (self == &gW.component.node) {
        ++gW.queues[0].base.refs;
        *out = &gW.queues[0];
        return gW.findAnswer;
    }
    if (gW.faceQueue) {
        ++gW.faceQueue->base.refs;
        *out = gW.faceQueue;
    }
    return gW.faceQueueAnswer;
}
uint32_t __fastcall LoadModel(void *self, void *, const char *name, uint32_t reload)
{
    L(0x204e, {Id(self), TextId(name), reload});
    return gW.loadAnswer;
}
uint32_t __fastcall OnEvent(void *self, void *, uint32_t kind, const char *text)
{
    L(0x2056, {Id(self), kind, TextId(text), uint32_t(text && std::strcmp(text, "OnTryElement") == 0)});
    return 0x5a5a5a01u;
}
uint32_t __fastcall OnPostEvent(void *self, void *, const char *text)
{
    L(0x2057, {Id(self), uint32_t(text && std::strcmp(text, "OnPostTryElement") == 0)});
    return 0x5a5a5a02u;
}
void *__fastcall GetOwner(void *self, void *)
{
    L(0x2078, {Id(self)});
    if (self == gW.object + 0x144) return gW.ownerMissing ? nullptr : &gW.owner;
    return &gW.sceneOwner;
}

// ---- the component: 9; its log 4 (on?) and 2 (level, text, 0) ----
void __fastcall ComponentRefresh(void *self, void *) { L(0xa09, {Id(self)}); }
uint32_t __fastcall LogOn(Fake *self, void *) { L(0xc04, {self->id}); return gW.logOn; }
void __fastcall LogWrite(Fake *self, void *, uint32_t level, const char *text, uint32_t a)
{
    L(0xc02, {self->id, level, uint32_t(text && std::strcmp(text, "Expression primitive: disable Sim") == 0), a});
}

// ---- the animation queue: 39 SetEnabled ----
void __fastcall SetEnabled(void *self, void *, uint32_t on) { L(0xd27, {Id(self), on & 0xff}); }

// ---- the person: 10 GetPersonData(field, flag) ----
uint32_t __fastcall PersonData(Fake *self, void *, uint32_t field, uint32_t flag)
{
    L(0xe0a, {self->id, field, flag});
    return gW.personData;
}

// ---- the message server: 3 MessageSend ----
uint32_t __fastcall ServerSend(Fake *self, void *, const uint8_t *message)
{
    uint32_t words[10];
    std::memcpy(words, message + 4, sizeof words);
    L(0xf03, {self->id, Id(message), words[0], words[1] & 0xff, words[2], words[3], words[4], words[5], words[6],
              words[7], words[8], words[9]});
    return gW.serverAnswer;
}

bool TextAnswer(const tsfake::Ask &ask, std::string &text)
{
    L(0x4000, {ask.type, ask.group, ask.instance, ask.keyWord3, uint32_t(ask.loadFlags), ask.interfaceId});
    if (gW.textFound) text = kTexts[gW.text];
    return gW.textFound;
}

// ---- tables ----
Table<3> gCountedVT;
Table<17> gNodeVT;
Table<13> gElemVT;
Table<27> gGlobalsVT;
Table<30> gObjectTableVT;
Table<222> gObjectVT;
Table<12> gTreeOwnerVT;
Table<7> gTrackerVT;
Table<12> gHostVT;
Table<67> gStateVT;
Table<6> gLoaderVT;
Table<121> gFaceVT;
Table<121> gSceneVT;
Table<10> gComponentVT;
Table<25> gCompNodeVT;
Table<5> gLogVT;
Table<40> gQueueVT;
Table<11> gPersonVT;
Table<4> gServerVT;

template <class F> void *V(F f) { return reinterpret_cast<void *>(f); }

void BuildTables()
{
    FillTraps(gCountedVT); FillTraps(gNodeVT); FillTraps(gElemVT); FillTraps(gGlobalsVT); FillTraps(gObjectTableVT);
    FillTraps(gObjectVT); FillTraps(gTreeOwnerVT); FillTraps(gTrackerVT); FillTraps(gHostVT); FillTraps(gStateVT);
    FillTraps(gLoaderVT); FillTraps(gFaceVT); FillTraps(gSceneVT); FillTraps(gComponentVT); FillTraps(gCompNodeVT);
    FillTraps(gLogVT); FillTraps(gQueueVT); FillTraps(gPersonVT); FillTraps(gServerVT);
    gCountedVT.slots[1] = V(&AddRef);
    gCountedVT.slots[2] = V(&Release);
    gNodeVT.slots[3] = V(&GetOpcode);
    gNodeVT.slots[16] = V(&GetParam);
    gElemVT.slots[12] = V(&StackObjectId);
    gGlobalsVT.slots[26] = V(&GlobalsObjects);
    gObjectTableVT.slots[29] = V(&FindObject);
    gObjectVT.slots[0] = V(&ObjectQuery);
    gObjectVT.slots[1] = V(&AddRef);
    gObjectVT.slots[2] = V(&Release);
    gObjectVT.slots[9] = V(&ObjectFace);
    gObjectVT.slots[13] = V(&GetAttribute);
    gObjectVT.slots[47] = V(&ObjectId);
    gObjectVT.slots[66] = V(&ChildCount);
    gObjectVT.slots[69] = V(&ChildAt);
    gObjectVT.slots[71] = V(&ObjectSlot71);
    gObjectVT.slots[89] = V(&GetTreeOwner);
    gObjectVT.slots[98] = V(&ObjectKind);
    gObjectVT.slots[174] = V(&PlaceChild);
    gObjectVT.slots[175] = V(&TakeOutChild);
    gObjectVT.slots[221] = V(&ObjectSlot221);
    gTreeOwnerVT.slots[11] = V(&TreeGroup);
    gTrackerVT.slots[2] = V(&Release);
    gTrackerVT.slots[6] = V(&GetHost);
    gHostVT.slots[1] = V(&AddRef);
    gHostVT.slots[2] = V(&Release);
    gHostVT.slots[7] = V(&NextHost);
    gHostVT.slots[11] = V(&MainObject);
    gStateVT.slots[66] = V(&StateLoader);
    gLoaderVT.slots[5] = V(&LoaderLoad);
    gFaceVT.slots[24] = V(&FindExtension);
    gFaceVT.slots[86] = V(&OnEvent);
    gFaceVT.slots[87] = V(&OnPostEvent);
    gFaceVT.slots[120] = V(&GetOwner);
    gSceneVT.slots[78] = V(&LoadModel);
    gSceneVT.slots[86] = V(&OnEvent);
    gSceneVT.slots[87] = V(&OnPostEvent);
    gSceneVT.slots[120] = V(&GetOwner);
    gComponentVT.slots[9] = V(&ComponentRefresh);
    gCompNodeVT.slots[24] = V(&FindExtension);
    gLogVT.slots[2] = V(&LogWrite);
    gLogVT.slots[4] = V(&LogOn);
    gQueueVT.slots[39] = V(&SetEnabled);
    gPersonVT.slots[1] = V(&AddRef);
    gPersonVT.slots[2] = V(&Release);
    gPersonVT.slots[10] = V(&PersonData);
    gServerVT.slots[3] = V(&ServerSend);
}

void Init(Fake &f, void *vt, uint32_t id)
{
    f.vt = static_cast<void **>(vt);
    f.id = id;
    f.refs = 1;
}
void Init(Based &b, void *vt, uint32_t id)
{
    b.vt = static_cast<void **>(vt);
    b.vbptr = kBasedVbtable;
    Init(b.base, gCountedVT.slots, id);
}

template <class T, size_t N> const T &Pick(std::mt19937 &rng, const T (&from)[N]) { return from[rng() % N]; }
bool Chance(std::mt19937 &rng, unsigned percent) { return rng() % 100 < percent; }
uint32_t Word(std::mt19937 &rng, uint16_t value) { return (rng() & 0xffff0000u) | value; }
uint32_t Byte(std::mt19937 &rng, uint8_t value) { return (rng() & 0xffffff00u) | value; }
// a byte answer: false, or true with garbage in the rest of eax (and the odd true that isn't 1)
uint32_t Answer(std::mt19937 &rng, unsigned truePercent)
{
    static const uint8_t kTrue[] = {1, 1, 1, 2, 0x80};
    return Byte(rng, Chance(rng, truePercent) ? Pick(rng, kTrue) : 0);
}

void PutPointer(uint32_t offset, const void *p) { std::memcpy(gW.object + offset, &p, 4); }

void InitObj(Obj &o, uint32_t id, std::mt19937 &rng)
{
    o.vt = gObjectVT.slots;
    o.id = id;
    o.refs = 1;
    static const uint16_t kWords[] = {0, 1, 5, 0x9c, 0x9c, 0x7fff, 0x8000, 0xffff, 0xfffe, 0x1234, 0x109c};
    o.attr0 = Word(rng, Chance(rng, 60) ? Pick(rng, kWords) : uint16_t(rng()));
    o.attr38 = Word(rng, Pick(rng, kWords));
    o.attr3b = Word(rng, Pick(rng, kWords));
    static const uint32_t kKinds[] = {2, 2, 2, 0, 1, 3, 0x102, 0xffffff02u};
    o.kind = Pick(rng, kKinds);
    o.objectId = Word(rng, Pick(rng, kWords));
    static const uint32_t k71[] = {0, 0, 1, 0x100, 0xffffffffu};
    o.ret71 = Pick(rng, k71);
    o.trackerAnswer = Answer(rng, 45);
    o.trackerOut = (o.trackerAnswer & 0xff) || Chance(rng, 20);
    o.personAnswer = Answer(rng, 75);
    o.personOut = (o.personAnswer & 0xff) || Chance(rng, 20);
    o.sceneAnswer = Answer(rng, 85);
    o.sceneOut = (o.sceneAnswer & 0xff) || Chance(rng, 30) ? &gW.scenes[rng() % kScenes] : nullptr;
    o.componentAnswer = Answer(rng, 75);
    o.componentOut = (o.componentAnswer & 0xff) || Chance(rng, 20);
    static const int32_t kCounts[] = {0, 1, 2, 3, 4, 3, -1};
    o.count = Pick(rng, kCounts);
    for (auto &c : o.children) c = Chance(rng, 70) ? &gW.children[rng() % kChildren] : nullptr;
}

// The world for one case: every draw from the case's own generator, the same on both sides.
void Build(uint32_t seed)
{
    std::mt19937 rng(seed);
    World &w = gW;
    std::memset(w.object, 0xcd, sizeof(w.object));
    w.vbtable[0] = -4;
    w.vbtable[1] = 0x138;
    w.vbtable[2] = 0x140;
    PutPointer(4, w.vbtable);
    PutPointer(0x144, gFaceVT.slots);

    Init(w.node, gNodeVT.slots, 10);
    Init(w.elem, gElemVT.slots, 11);
    Init(w.globals, gGlobalsVT.slots, 12);
    Init(w.objectTable, gObjectTableVT.slots, 13);
    Init(w.treeOwner, gTreeOwnerVT.slots, 15);
    Init(w.tracker, gTrackerVT.slots, 16);
    Init(w.state, gStateVT.slots, 17);
    Init(w.loader, gLoaderVT.slots, 18);
    Init(w.person, gPersonVT.slots, 19);
    Init(w.server, gServerVT.slots, 20);
    for (unsigned k = 0; k < kHeld; ++k) Init(w.held[k], gSceneVT.slots, 30 + k);
    for (unsigned k = 0; k < kScenes; ++k) Init(w.scenes[k], gSceneVT.slots, 32 + k);
    for (unsigned k = 0; k < kQueues; ++k) Init(w.queues[k], gQueueVT.slots, 34 + k);
    w.component.vt = gComponentVT.slots;
    w.component.vbptr = kComponentVbtable;
    Init(w.component.base, gCountedVT.slots, 40);
    Init(w.component.node, gCompNodeVT.slots, 41);
    Init(w.component.log, gLogVT.slots, 42);

    InitObj(w.owner, 50, rng);
    for (unsigned k = 0; k < kTargets; ++k) InitObj(w.targets[k], 51 + k, rng);
    for (unsigned k = 0; k < kMains; ++k) InitObj(w.mains[k], 55 + k, rng);
    for (unsigned k = 0; k < kChildren; ++k) InitObj(w.children[k], 60 + k, rng);
    InitObj(w.sceneOwner, 70, rng);
    for (unsigned k = 0; k < kHosts; ++k) {
        w.hosts[k].vt = gHostVT.slots;
        w.hosts[k].id = 80 + k;
        w.hosts[k].refs = 1;
        w.hosts[k].main = &w.mains[rng() % kMains];
    }
    // the host chain: none, one, or two (never a host after itself: the original walks that one for ever)
    w.hosts[0].next = Chance(rng, 50) ? &w.hosts[1] : nullptr;
    w.hosts[1].next = nullptr;
    w.firstHost = Chance(rng, 85) ? &w.hosts[rng() % kHosts] : nullptr;

    // the opcode: mostly the ones the body acts on, else their neighbours and the word's edges
    static const uint16_t kActed[] = {2, 2, 2, 2, 2, 2, 0x2e, 0x71, 0x71};
    static const uint16_t kOthers[] = {0, 1, 3, 0x2d, 0x2f, 0x70, 0x72, 0x102, 0x12e, 0x171, 0x8002, 0xffff};
    w.opcode = Word(rng, Chance(rng, 85) ? Pick(rng, kActed) : Pick(rng, kOthers));

    // the operand: the data owner byte (+0xa), the field word (+4), the SnapInto flags (+0xf)
    for (auto &b : w.param) b = uint8_t(rng());
    static const uint8_t kOwners[] = {3, 4, 3, 4, 3, 4, 0x12, 0x13, 0x12, 0x13, 0, 2, 5, 0x11, 0x14, 0x83, 0x92};
    w.param[0xa] = Pick(rng, kOwners);
    static const uint16_t kFields[] = {0, 0, 0, 0x38, 0x38, 0x38, 0x51, 0x51, 0x51,
                                       1, 0x100, 0x3800, 0x138, 0x5100, 0x151, 0x8000, 0x37, 0x50};
    if (Chance(rng, 90)) {
        const uint16_t field = Pick(rng, kFields);
        std::memcpy(w.param + 4, &field, 2);
    }

    w.stackId = Word(rng, uint16_t(Chance(rng, 50) ? rng() % 3 : rng()));
    w.group = rng();
    w.ownerMissing = Chance(rng, 6);
    w.found = Chance(rng, 90) ? &w.targets[rng() % kTargets] : nullptr;
    w.loaderMissing = Chance(rng, 25);
    w.loadAnswer = Answer(rng, 60);
    w.loaderAnswer = Answer(rng, 60);
    w.findAnswer = rng();
    w.logOn = Answer(rng, 50);
    w.personData = Word(rng, uint16_t(rng()));
    w.faceQueueAnswer = Answer(rng, 60);
    w.faceQueue = Chance(rng, 60) ? &w.queues[1] : nullptr;
    w.serverAnswer = rng();
    w.textFound = Chance(rng, 85);
    w.text = rng() % std::size(kTexts);

    // the held scene object (+0x90, counted) and the copies (+0x94 attribute 0, +0x98 person data 0x51)
    Based *const held = Chance(rng, 70) ? &w.held[rng() % kHeld] : nullptr;
    if (held) ++held->base.refs;
    PutPointer(0x90, held);
    Obj *const likely = gW.param[0xa] == 4 && w.found ? w.found : &w.owner;
    const int32_t copies[2] = {Chance(rng, 40) ? int32_t(int16_t(likely->attr0)) : int32_t(rng()),
                               int32_t(Chance(rng, 30) ? w.personData ^ (rng() & ~7u) : rng())};
    std::memcpy(w.object + 0x94, copies, 8);

    // the option mask (option 7 the seasons; never 0, which would make GetOptionMask read the options)
    *GameAddress<uint32_t>(0x10faf94) = (rng() & ~0x80u) | 1u | (Chance(rng, 50) ? 0x80u : 0u);
    gBlockCount = 0;
}

struct Outcome {
    int32_t thrown = -1;
    bool trapped = false;
    uint32_t held = 0, copies[2] = {};
    std::vector<uint32_t> log;
    std::vector<int32_t> refs;
};

using Fn = void(__thiscall *)(void *, void *, void *);

Outcome Run(uint32_t seed, Fn original)
{
    Build(seed);
    gLog.clear();
    Outcome o;
    void *const aggregate = gW.object + 0x13c;
    try {
        if (original) original(aggregate, &gW.elem, &gW.node);
        else nTSSG::cObjectMessagesBodies::AfterPrimitive(aggregate, nullptr, &gW.elem, &gW.node);
    } catch (short code) {
        o.thrown = code;
    } catch (TrapHit &) {
        o.trapped = true;
    }
    void *held;
    std::memcpy(&held, gW.object + 0x90, 4);
    o.held = Id(held);
    std::memcpy(o.copies, gW.object + 0x94, 8);
    o.log = gLog;
    for (const Fake *f : {&gW.tracker, &gW.person, &gW.held[0].base, &gW.held[1].base, &gW.scenes[0].base,
                          &gW.scenes[1].base, &gW.queues[0].base, &gW.queues[1].base, &gW.component.base})
        o.refs.push_back(f->refs);
    for (const Host &h : gW.hosts) o.refs.push_back(h.refs);
    for (const Obj &c : gW.children) o.refs.push_back(c.refs);
    for (const Obj &c : gW.mains) o.refs.push_back(c.refs);
    for (const Obj &c : gW.targets) o.refs.push_back(c.refs);
    o.refs.push_back(gW.owner.refs);
    return o;
}

bool Logged(const Outcome &o, uint32_t tag)
{
    for (size_t i = 0; i < o.log.size(); i += 1 + (o.log[i] & 0xff))
        if ((o.log[i] >> 8 & 0xfffff) == tag) return true;
    return false;
}

} // namespace

// Verifies (lane 261126k): nTSSG::cObject's AfterPrimitive 0x2601d0.
DIFF_TEST(SG_ObjectAfterPrimitive, 0x2601d0)
{
    BuildTables();
    drawfx::Cells cells;
    cells.Set(0x10cc288, &gW.globals); // TSGlobals: the simulator's globals
    cells.Set(0x10cc458, &gW.state);   // GetCachedStateService
    cells.Set(0x10f519c, &gW.server);  // GetCachedMessageServer
    cells.Set(0x10faf94, 1u);          // the option mask (each case writes its own)
    tsfake::ManagerFixture strings(ctx);
    strings.InstallManagerOnly();
    tsfake::gAnswerer = TextAnswer;
    shape::StandIn malloc{0x1be3b0u, &RZMemory::Malloc, &RzMalloc};
    shape::StandIn free{0x1be3a1u, &RZMemory::Free, &RzFree};
    gLog.reserve(4096);

    const Fn original = ctx.Original<Fn>(0x2601d0);
    // every path, reached by ours at least once
    struct Path {
        const char *what;
        uint32_t tag;
        unsigned count;
    } paths[] = {
        {"OnTryElement", 0x2056, 0},   {"OnPostTryElement", 0x2057, 0}, {"text ask", 0x4000, 0},
        {"child taken out", 0x10af, 0}, {"child put back", 0x10ae, 0},  {"tracker host", 0x70b, 0},
        {"loader", 0x905, 0},           {"LoadModel", 0x204e, 0},        {"owner slot 221", 0x10dd, 0},
        {"message sent", 0xf03, 0},     {"log written", 0xc02, 0},       {"queue enabled", 0xd27, 0},
        {"component refreshed", 0xa09, 0}, {"stack object", 0x41d, 0},
    };
    unsigned thrown17 = 0, thrown48 = 0;
    unsigned failures = 0;
    for (uint32_t seed = 0; seed < 6000 && failures < 5; ++seed) {
        const Outcome a = Run(seed, original);
        const Outcome b = Run(seed, nullptr);
        ++ctx.cases;
        if (b.thrown == 0x17) ++thrown17;
        if (b.thrown == 0x48) ++thrown48;
        for (Path &p : paths)
            if (Logged(b, p.tag)) ++p.count;
        if (a.trapped || b.trapped) {
            ctx.Fail("seed %u: an unexpected slot was called (original %d, ours %d)", seed, int(a.trapped), int(b.trapped));
            ++failures;
            continue;
        }
        if (a.thrown != b.thrown) {
            ctx.Fail("seed %u: thrown %d, ours %d", seed, a.thrown, b.thrown);
            ++failures;
        } else if (a.log != b.log) {
            size_t at = 0;
            while (at < a.log.size() && at < b.log.size() && a.log[at] == b.log[at]) ++at;
            ctx.Fail("seed %u: event log differs at word %u (%08x, ours %08x)", seed, unsigned(at),
                     at < a.log.size() ? a.log[at] : 0u, at < b.log.size() ? b.log[at] : 0u);
            ++failures;
        } else if (a.held != b.held || a.copies[0] != b.copies[0] || a.copies[1] != b.copies[1]) {
            ctx.Fail("seed %u: members +0x90 %x / %08x / %08x, ours %x / %08x / %08x", seed, a.held, a.copies[0],
                     a.copies[1], b.held, b.copies[0], b.copies[1]);
            ++failures;
        } else if (a.refs != b.refs) {
            ctx.Fail("seed %u: reference counts differ", seed);
            ++failures;
        }
    }
    for (const Path &p : paths)
        if (!p.count) ctx.Fail("path never reached: %s", p.what);
    if (!thrown17) ctx.Fail("path never reached: the 0x17 throw");
    if (!thrown48) ctx.Fail("path never reached: the 0x48 throw");
}
