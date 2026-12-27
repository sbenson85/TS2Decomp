// Fixture of the cActiveAnimLookAt tests (lane 261123v, row AN-LOOKAT): tests/anim_active_lookat.cpp. On top of anfx
// (tests/anim_channels_fixture.h: the sides, operator new logged, the deletes recorded) and svcfx's fakes.
//
// The object's constructor and destructors run on gBuf (or a malloc'd block for the deleting destructor) with the image's
// vbtable (most-derived) or a test vbtable (as a base: the five virtual bases at the standard places or each moved past
// the object); cActiveAnimIK's constructor 0x9ffb10 and destructor 0x9ffcf0, its QueryInterface 0xa017d0 and AddTime
// 0xa01a10, and the framework getter 0x1ae18d are stand-ins on both sides. The other bodies run on gBuf with a vbtable
// whose words 1, 2 and 5 lead to fakes (the object's unknown, its cIActiveAnim face, its cIActiveAnimLookAt face) and
// whose words 3 and 4 are the static places (the vtordisps zero) and whose word 6 is cActiveAnimLookAtDog's
// cIActiveAnimLookAtDog face at its static place (lane 261124h; cActiveAnimLookAt reads words 1-5 only); the primary
// table is a recorder (slots 10-15, 19 and 23 log the object). cActiveAnimLookAtDog's section is at the end.
//
// The fakes, each from the real object it stands for:
//   kUnk        the object's cIGZUnknown (cActiveAnim's AddRef / Release, slots 1 / 2: counted).
//   kFace       the object's cIActiveAnim face: slot 13 OwnerList answers value[5] (cActiveAnim::OwnerList, +0xc), null
//               here (cActiveAnimIK's Solve / AlignEnd stop there: the ik face's thunks into them are what is tested).
//   kLook       the object's cIActiveAnimLookAt face: slot 6 RequestCount answers value[6] (cActiveAnimLookAt::RequestCount).
//   kChannel    the event channel (cIEventChannel, src/sg/cEventChannel.h): slot 11 Clear, AddRef / Release counted.
//   kKey        the event key (cIEventKey, src/sg/cEventKey.h): slot 7 SetTime (a float), slot 8 SetValue.
//   kTarget+i   the look targets (the class is not named yet; SetTarget's callers pass them): their vbptr (the fake's id
//               word, +4) word 1 leads to their cIGZUnknown (kTargetUnk + i: counted), word 2 to their face
//               (kTargetFace + i), as SetTarget 0xa04ec0, ResetLook 0xa05ce0 and the destructor reach them.
//   kTargetFace+i  slot 28 answers value[4]: the target's scene node (kNode) or null (read so by SetTarget only).
//   kNode       the request's node (the cIChoreoQueue it was added to): slot 76 HeadLocalTransform answers value[4], a transform block (rotation at +0xc).
//   kNodeA/B    the nodes DetachNodes takes away (cICompositionTreeNode, src/sg/cCompositionTreeNode.h): slot 34
//               GetParent answers value[2] (kParent or null), Release (slot 2) counted.
//   kParent     their parent: slot 46 RemoveChild(node).
//   kIK+i       the IK animations of the list (cIActiveAnimIK faces of cActiveAnimIK, src/sg/cActiveAnimIK.h): their
//               vbptr word 1 leads to kIKUnk + i (fwfx::VirtualBaseFace), whose AddRef / Release count quietly (not
//               logged): the vector's element copies are library code (the image's STL copies where ours moves), so only
//               the counts the calls leave are compared, never the order of the calls.
//   kFramework  the framework (cIGZCOM): slot 3 GetClassObject writes the channel or the key by the class asked for.
#pragma once

#include "anim_channels_fixture.h"
#include "code_patch.h"
#include "sg/cActiveAnimLookAt.h"
#include "sg_framework_factory_fakes.h"
#include "rz/StaticGetters.h"
#include "vtable_faces.h"

#include <algorithm>
#include <cstring>
#include <limits>
#include <random>

#define LOOK_TABLES(X)                                                                                                     \
    X(LkVt, "??_7cActiveAnimLookAt@nGZSceneDBAnim@@6BcActiveAnimSkeletal@1@@", 0xe652d0)                                  \
    X(LkVtUnknown, "??_7cActiveAnimLookAt@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe65334)                                     \
    X(LkVtFace, "??_7cActiveAnimLookAt@nGZSceneDBAnim@@6BcIActiveAnim@1@@", 0xe65344)                                      \
    X(LkVtIk, "??_7cActiveAnimLookAt@nGZSceneDBAnim@@6BcIActiveAnimIK@1@@", 0xe65394)                                      \
    X(LkVtLook, "??_7cActiveAnimLookAt@nGZSceneDBAnim@@6BcIActiveAnimLookAt@1@@", 0xe653dc)                                \
    X(LkVbt, "??_8cActiveAnimLookAt@nGZSceneDBAnim@@7BcActiveAnim@1@@", 0xe6540c)                                          \
    X(LkVbtFace, "??_8cActiveAnimLookAt@nGZSceneDBAnim@@7BcIActiveAnim@1@@", 0xe65424)                                     \
    X(LkVbtSkeletal, "??_8cActiveAnimLookAt@nGZSceneDBAnim@@7BcIActiveAnimSkeletal@1@@", 0xe6542c)                         \
    X(LkVbtIk, "??_8cActiveAnimLookAt@nGZSceneDBAnim@@7B@", 0xe65438)                                                      \
    X(LkVbtLook, "??_8cActiveAnimLookAt@nGZSceneDBAnim@@7BcIActiveAnimLookAt@1@@", 0xe65448)
VTFACES_TABLES(LOOK_TABLES);

// cActiveAnimIK's members the stand-ins replace on our side (virtual members, named for the linker).
#pragma comment(linker, "/alternatename:_LKFX_IK_Destructor=??1cActiveAnimIK@nGZSceneDBAnim@@UAE@XZ")
#pragma comment(linker, "/alternatename:_LKFX_IK_QueryInterface=?QueryInterface@cActiveAnimIK@nGZSceneDBAnim@@UAE_NIPAPAX@Z")
#pragma comment(linker, "/alternatename:_LKFX_IK_AddTime=?AddTime@cActiveAnimIK@nGZSceneDBAnim@@UAEXH@Z")
extern "C" const uint8_t LKFX_IK_Destructor, LKFX_IK_QueryInterface, LKFX_IK_AddTime;

namespace lookfx {

using namespace nGZSceneDBAnim;
using namespace anfx;

enum : unsigned {
    kUnk = 0, kFace = 1, kLook = 2, kChannel = 3, kKey = 4, kTarget = 5, kTargetUnk = 7, kTargetFace = 9, kNode = 11,
    kNodeA = 12, kNodeB = 13, kParent = 14, kIK = 15, kIKUnk = 18, kFramework = 21, kSpare = 22,
};
constexpr unsigned kIKs = 3, kTargets = 2;
static_assert(kSpare + 2 == svcfx::kFakes);

constexpr uint32_t kPrimaryTable = 0xe652d0, kUnknownTable = 0xe65334, kFaceTable = 0xe65344, kIkTable = 0xe65394,
                   kLookTable = 0xe653dc;
constexpr uint32_t kBufTag = 0x0c000000, kObjTag = 0x0d000000, kOutTag = 0x0b000000, kAnglesTag = 0x0e000000,
                   kTransformTag = 0x0f000000;
// Event codes (anfx's are 0xe1-0xe5, svcfx's 0x60-0x62).
constexpr uint32_t evPrimary = 0xf1, evBaseCtor = 0xf2, evBaseDtor = 0xf3, evQuery = 0xf4, evAddTime = 0xf5,
                   evFramework = 0xf6;
constexpr int32_t kNever = cActiveAnimIK::kNever;
constexpr uint32_t kHeadChain = 0x833d8054, kNeckChain = 0x171b63b7;
constexpr uint32_t kClsidEventChannel = 0xbb426c5d, kClsidEventKey = 0x3b427765;

alignas(16) inline uint8_t gBuf[0x190];

inline void MappedWords(Blob &blob, const void *at, size_t bytes)
{
    for (size_t i = 0; i + 4 <= bytes; i += 4) {
        uint32_t w;
        std::memcpy(&w, static_cast<const uint8_t *>(at) + i, 4);
        blob.push_back(VTFACES_MAP(LOOK_TABLES, w, w));
    }
}

inline bool gOwnTables;
inline const void *OwnTable(uint32_t tableRva)
{
    switch (tableRva) {
    case kPrimaryTable: return &VTF_LkVt;
    case kUnknownTable: return &VTF_LkVtUnknown;
    case kFaceTable: return &VTF_LkVtFace;
    case kIkTable: return &VTF_LkVtIk;
    case kLookTable: return &VTF_LkVtLook;
    }
    std::abort(); // a test bug
}
inline void *OwnSlot(uint32_t tableRva, unsigned slot) { return static_cast<void *const *>(OwnTable(tableRva))[slot]; }
inline void *Ours(void *adapter, uint32_t tableRva, unsigned slot) { return gOwnTables ? OwnSlot(tableRva, slot) : adapter; }
template <class T> void *Code(T fn) { return reinterpret_cast<void *>(fn); }

inline void FillBuffer(std::mt19937 &rng, uint8_t *p, size_t bytes)
{
    for (size_t i = 0; i < bytes; i += 4) Put(p + i, rng());
}

// ---- the stand-ins (both sides) ----
inline uint32_t gQueryAnswer;
inline void *__fastcall StandBaseConstruct(void *self, void *, uint32_t flag)
{
    Ev(evBaseCtor), Ev(Norm(P(self))), Ev(flag);
    return self;
}
inline void __fastcall StandBaseDestruct(void *self, void *)
{
    // the deletes so far: the deleting destructor destructs before it deletes
    Ev(evBaseDtor), Ev(Norm(P(self))), Ev(gDeletes ? uint32_t(gDeletes->Count()) : 0xffffffffu);
}
// cActiveAnimIK's QueryInterface (this its unknown's static place): logged; answers gQueryAnswer's low bit.
inline bool __fastcall StandQuery(void *self, void *, uint32_t riid, void **ppv)
{
    Ev(evQuery), Ev(Norm(P(self))), Ev(riid), Ev(Norm(P(ppv)));
    return gQueryAnswer & 1;
}
// cActiveAnimIK's AddTime (this its cIActiveAnim face's static place): logged with the look time it sees (the object is
// gBuf: the face's place is not where the object is found from).
inline void __fastcall StandAddTime(void *face, void *, int32_t delta)
{
    uint32_t look;
    std::memcpy(&look, gBuf + 0x9c, 4);
    Ev(evAddTime), Ev(Norm(P(face))), Ev(uint32_t(delta)), Ev(look);
}
inline void *__cdecl StandFramework()
{
    Ev(evFramework);
    return &F(kFramework);
}
struct Stands {
    shape::StandIn baseConstruct{0x9ffb10, const_cast<uint8_t *>(&AN_cActiveAnimIK_Constructor), &StandBaseConstruct};
    shape::StandIn baseDestruct{0x9ffcf0, const_cast<uint8_t *>(&LKFX_IK_Destructor), &StandBaseDestruct};
    shape::StandIn query{0xa017d0, const_cast<uint8_t *>(&LKFX_IK_QueryInterface), &StandQuery};
    shape::StandIn addTime{0xa01a10, const_cast<uint8_t *>(&LKFX_IK_AddTime), &StandAddTime};
    shape::StandIn framework{0x1ae18d, &GZCOM, &StandFramework};
};

// ---- the primary table: slots 10-15, 19 and 23 log the object (the class's own virtuals, called through the object) ----
template <unsigned S> uint32_t __fastcall RecordPrimary(void *self, void *)
{
    Ev(evPrimary), Ev(S), Ev(Norm(P(self)));
    return 0x5a5a0000u | S;
}
inline void *gPrimary[24];
inline void FillPrimary()
{
    for (void *&slot : gPrimary) slot = nullptr;
    gPrimary[10] = Code(&RecordPrimary<10>);
    gPrimary[11] = Code(&RecordPrimary<11>);
    gPrimary[12] = Code(&RecordPrimary<12>);
    gPrimary[13] = Code(&RecordPrimary<13>);
    gPrimary[14] = Code(&RecordPrimary<14>);
    gPrimary[15] = Code(&RecordPrimary<15>);
    gPrimary[19] = Code(&RecordPrimary<19>);
    gPrimary[23] = Code(&RecordPrimary<23>);
}

// ---- the fakes' slots ----
inline uint32_t __fastcall QuietAddRef(svcfx::Obj *self, void *) { return uint32_t(++self->refs); }
inline uint32_t __fastcall QuietRelease(svcfx::Obj *self, void *) { return uint32_t(--self->refs); }
// The framework's GetClassObject: the event channel or the event key, counted (as the factory's new object is).
inline uint32_t ClassObject(svcfx::Obj *, uint32_t *a)
{
    const unsigned made = a[0] == kClsidEventChannel ? kChannel : a[0] == kClsidEventKey ? kKey : kSpare;
    ++F(made).refs;
    PutP(reinterpret_cast<void *>(uintptr_t(a[2])), &F(made));
    return 1;
}
inline int32_t gTargetVbt[kTargets][3];
alignas(16) inline uint8_t gTransform[0x20]; // the target node's transform (rotation at +0xc)

// ---- a scene: the object's members and the world around it, drawn once per seed and laid on each side ----
struct Scene {
    uint32_t fill;
    unsigned count, capacity;  // the IK list's
    int ik[4];                 // its elements: -1 null, else kIK + i
    int target;                // -1 null, else kTarget + i
    int32_t lookTime, state;
    bool nodeA, nodeB, parentA, parentB, channel, key;
    bool targetNode[kTargets]; // the target's face answers a node
    int32_t solveTime, alignTime;
    uint32_t transform[4];
    uint32_t requestCount;          // kLook's RequestCount answer
};

inline int32_t DrawTime(std::mt19937 &rng)
{
    return rng() % 5 == 0 ? kNever : int32_t(rng() % 7) - 3 + (rng() % 3 ? 0 : int32_t(rng()));
}

inline Scene DrawScene(std::mt19937 &rng)
{
    Scene s{};
    s.fill = rng();
    s.count = rng() % 4;
    s.capacity = s.count + (rng() % 3 ? 0 : rng() % (5 - s.count));
    if (s.capacity > 4) s.capacity = 4;
    for (int &e : s.ik) e = rng() % 8 == 0 ? -1 : int(rng() % kIKs);
    s.target = rng() % 4 == 0 ? -1 : int(rng() % kTargets);
    s.lookTime = DrawTime(rng);
    s.state = rng() % 3 ? cActiveAnimLookAt::kIdleState + int32_t(rng() % 4) - 1 : int32_t(rng());
    s.nodeA = rng() % 3 != 0, s.nodeB = rng() % 3 != 0, s.parentA = rng() % 3 != 0, s.parentB = rng() % 3 != 0;
    s.channel = rng() % 6 != 0, s.key = rng() % 6 != 0;
    for (bool &n : s.targetNode) n = rng() % 4 != 0;
    s.solveTime = DrawTime(rng), s.alignTime = DrawTime(rng);
    for (uint32_t &w : s.transform) w = rng() % 10 ? Bits(float(int32_t(rng() % 2001) - 1000) / 1000.0f) : Bits(SomeFloat(rng));
    s.requestCount = rng() % 3 ? rng() % 4 : rng();
    return s;
}

inline void *TargetPtr(int t) { return t < 0 ? nullptr : &F(kTarget + unsigned(t)); }
inline void *IKPtr(int i) { return i < 0 ? nullptr : &F(kIK + unsigned(i)); }

// The fakes of a scene (after StartSide).
inline void BuildFakes(const Scene &s)
{
    F(kFace).Set(13, "", 0u, &Answer<13>);
    F(kFace).value[5] = 0;
    F(kLook).Set(6, "", 0u, &Answer<6>);
    F(kLook).value[6] = s.requestCount;
    F(kChannel).Set(11, "", 0u);
    F(kKey).Set(7, "d", 0u);
    F(kKey).Set(8, "d", 0u);
    F(kFramework).Set(3, "ddp", 0u, &ClassObject);
    for (unsigned i = 0; i < kTargets; ++i) {
        svcfx::Obj &t = F(kTarget + i);
        gTargetVbt[i][0] = -4;
        gTargetVbt[i][1] = int32_t(P(&F(kTargetUnk + i)) - P(&t.id));
        gTargetVbt[i][2] = int32_t(P(&F(kTargetFace + i)) - P(&t.id));
        t.id = P(gTargetVbt[i]);
        F(kTargetFace + i).Set(28, "", 0u, &Answer<28>);
        F(kTargetFace + i).value[4] = s.targetNode[i] ? P(&F(kNode)) : 0;
    }
    svcfx::AddRange(gTransform, sizeof(gTransform), kTransformTag);
    std::memset(gTransform, 0x3c, sizeof(gTransform));
    std::memcpy(gTransform + 0xc, s.transform, 16);
    F(kNode).Set(76, "", 0u, &Answer<76>);
    F(kNode).value[4] = P(gTransform);
    F(kNodeA).Set(34, "", 0u, &Answer<34>);
    F(kNodeA).value[2] = s.parentA ? P(&F(kParent)) : 0;
    F(kNodeB).Set(34, "", 0u, &Answer<34>);
    F(kNodeB).value[2] = s.parentB ? P(&F(kParent)) : 0;
    F(kParent).Set(46, "p", 0u);
    for (unsigned i = 0; i < kIKs; ++i) {
        fwfx::VirtualBaseFace(kIK + i, kIKUnk + i);
        F(kIKUnk + i).table[1] = Code(&QuietAddRef);
        F(kIKUnk + i).table[2] = Code(&QuietRelease);
    }
}

// The IK list's storage: a block registered as the side's first (its delete recorded by index), the elements laid.
inline void LayList(const Scene &s, uint8_t *obj)
{
    void *storage = nullptr;
    if (s.capacity) {
        storage = SideBlock(s.capacity * 4, false);
        svcfx::AddRange(storage, s.capacity * 4, 0x01000000u * (gBlockCount + 1));
        gBlocks[gBlockCount++] = storage;
        for (unsigned i = 0; i < s.capacity; ++i) PutP(static_cast<uint8_t *>(storage) + 4 * i, i < s.count ? IKPtr(s.ik[i]) : nullptr);
    }
    PutP(obj + 0x8c, storage);
    PutP(obj + 0x90, static_cast<uint8_t *>(storage) + 4 * s.count);
    PutP(obj + 0x94, static_cast<uint8_t *>(storage) + 4 * s.capacity);
}

// The members that hold references (the destructor's and the non-life tests').
inline void LayMembers(const Scene &s, uint8_t *obj)
{
    LayList(s, obj);
    PutP(obj + 0x98, TargetPtr(s.target));
    Put(obj + 0x9c, uint32_t(s.lookTime)), Put(obj + 0xa0, uint32_t(s.state));
    PutP(obj + 0x100, s.channel ? &F(kChannel) : nullptr), PutP(obj + 0x104, s.key ? &F(kKey) : nullptr);
    PutP(obj + 0x108, s.nodeA ? &F(kNodeA) : nullptr), PutP(obj + 0x10c, s.nodeB ? &F(kNodeB) : nullptr);
}

// The object's words on gBuf (non-life tests): filled, then the members of the scene, the test vbtable and zero
// vtordisps (what our compiler's thunks read). cActiveAnimIK's references are null and its channels empty (what the ik
// face's setters reach), its cached times drawn (what Solve / AlignEnd compare first).
inline int32_t gVbt[7];
inline void LayScene(const Scene &s)
{
    std::mt19937 fill(s.fill);
    svcfx::AddRange(gBuf, sizeof(gBuf), kBufTag);
    FillBuffer(fill, gBuf, sizeof(gBuf));
    FillPrimary();
    PutP(gBuf, gPrimary);
    gVbt[0] = -4;
    gVbt[1] = int32_t(P(&F(kUnk)) - P(gBuf + 4));
    gVbt[2] = int32_t(P(&F(kFace)) - P(gBuf + 4));
    gVbt[3] = 0x120, gVbt[4] = 0x128;
    gVbt[5] = int32_t(P(&F(kLook)) - P(gBuf + 4));
    gVbt[6] = 0x13c; // cActiveAnimLookAtDog's cIActiveAnimLookAtDog face (+0x140: only its vbptr, never called)
    PutP(gBuf + 4, gVbt);
    for (uint32_t off : {0x110u, 0x118u, 0x128u, 0x134u}) Put(gBuf + off, 0u);
    for (uint32_t off = 0x14; off <= 0x1c; off += 4) Put(gBuf + off, 0u);
    for (uint32_t off = 0x3c; off <= 0x50; off += 4) Put(gBuf + off, 0u);
    Put(gBuf + 0x7c, uint32_t(s.solveTime)), Put(gBuf + 0x80, uint32_t(s.alignTime));
    LayMembers(s, gBuf);
}

inline void StartScene(const Scene &s)
{
    StartSide();
    BuildFakes(s);
    LayScene(s);
}

// What a call left: the object, the IK list's live elements (the words past its end are the library's: the image's erase
// leaves the old last pointer there, ours a moved-from null), every fake's count and the calls made.
inline void Outcome(Blob &b, const uint8_t *obj = gBuf, size_t bytes = sizeof(gBuf))
{
    Words(b, obj, bytes);
    uint32_t begin, end;
    std::memcpy(&begin, obj + 0x8c, 4), std::memcpy(&end, obj + 0x90, 4);
    b.push_back((end - begin) / 4);
    if (begin && end >= begin && end - begin <= 0x40) Words(b, reinterpret_cast<const void *>(uintptr_t(begin)), end - begin);
    for (unsigned i = 0; i < svcfx::kFakes; ++i) b.push_back(uint32_t(F(i).refs));
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
}

// A layout as a base: the five virtual bases (unknown, face, skeletal part, ik face, lookat face) at the standard places
// or each in its own 0x10 slot past the object (its vtordisp, where it has one, just before it).
inline void TestLayout(std::mt19937 &rng, int32_t *vbt)
{
    vbt[0] = -4;
    if (rng() % 2) {
        vbt[1] = 0x110, vbt[2] = 0x118, vbt[3] = 0x120, vbt[4] = 0x128, vbt[5] = 0x134;
        return;
    }
    unsigned order[5] = {0, 1, 2, 3, 4};
    std::shuffle(std::begin(order), std::end(order), rng);
    for (unsigned k = 0; k < 5; ++k) vbt[1 + k] = int32_t(0x140 + 0x10 * order[k] + 8 - 4);
}

// ---- lane 261124b: SetState 0xa05e00's world ----
// The fakes, each from the real object it stands for (cActiveAnimLookAt::SetState is the only consumer read):
//   kTarget+i   the look-at request's cIChoreoRequestLookAt face (nGZSceneDBAnim::cChoreoRequestLookAt, its table 332):
//               slot 14 LookState answers value[6] (the getter of +0x11c, 0x262980), slot 5 SetLookState (the setter
//               0x9d97d0), slot 6 SetWord120 (0xa232a0), slots 10 / 11 LookSpeed / ReturnSpeed answer a drawn float (the
//               getters 0xa0f5f0 / 0xa0f6e0, x87 returns).
//   kTargetFace+i  the request's cIChoreoRequest face (its vbptr word 2, as SecondFace reaches it): 11 SetFloat2C, 13
//               SetMode, 15 SetFadeTime, 16 SetBlend (the setters of cChoreoRequest), 35 StartTick answers value[3], 55
//               EventHandler answers value[7] (the getter 0x9d6660: the handler, uncounted), 60 IsBusy answers value[4].
//   kHandler    the request's event handler (cIEventHandler, cCustomEventHandler2 0x2b83c0 its body): slot 0 HandleEvents
//               takes nine words and pops them (ret 0x24), logged.
//   kChannel    the event channel (cIEventKeyList, src/sg/cEventKeyList.h): 13 Count answers value[5], 8 PushBack, 10
//               EraseFrom.
//   kKey        the event key (cIEventKey, src/sg/cEventKey.h): 7 SetTime, 10 SetProperty (the two strings logged as
//               characters: each side's own pointers).
constexpr unsigned kHandler = kSpare + 1;
constexpr uint32_t evFloat = 0xf7, evHandle = 0xf8, evProperty = 0xf9;
inline uint32_t gLookFloat[2][2]; // per target: LookSpeed's and ReturnSpeed's answers (bits)
template <unsigned S> float __fastcall LookFloat(svcfx::Obj *self, void *)
{
    const unsigned t = self == &F(kTarget) ? 0 : 1;
    Ev(evFloat), Ev(200 + kTarget + t), Ev(S);
    float f;
    std::memcpy(&f, &gLookFloat[t][S - 10], 4);
    return f;
}
inline void __fastcall HandleEvents(svcfx::Obj *self, void *, int32_t time, int32_t elapsed, float clipTime, float delta,
                                    float speed, int32_t zero, void *keys, uint32_t firstKey, void *request)
{
    Ev(evHandle), Ev(Norm(P(self))), Ev(uint32_t(time)), Ev(uint32_t(elapsed)), Ev(Bits(clipTime)), Ev(Bits(delta));
    Ev(Bits(speed)), Ev(uint32_t(zero)), Ev(Norm(P(keys))), Ev(firstKey), Ev(Norm(P(request)));
}
inline void LogString(const char *s)
{
    char text[16] = {};
    if (s) std::strncpy(text, s, sizeof(text) - 1);
    Ev(s ? 1u : 0u);
    for (size_t i = 0; i < sizeof(text); i += 4) {
        uint32_t w;
        std::memcpy(&w, text + i, 4);
        Ev(w);
    }
}
inline uint32_t KeyProperty(svcfx::Obj *, uint32_t *a)
{
    Ev(evProperty);
    LogString(reinterpret_cast<const char *>(uintptr_t(a[0])));
    LogString(reinterpret_cast<const char *>(uintptr_t(a[1])));
    return 0;
}
struct StateWorld {
    int32_t current;       // the request's look state
    uint32_t startTick, busy, count;
    bool handler;
    uint32_t floats[2];    // LookSpeed, ReturnSpeed
};
inline void BuildStateFakes(const StateWorld &w, int target)
{
    svcfx::Obj &look = F(kTarget + unsigned(target));
    look.Set(14, "", 0u, &Answer<14>);
    look.value[6] = uint32_t(w.current);
    look.Set(5, "d"), look.Set(6, "d");
    look.table[10] = Code(&LookFloat<10>), look.table[11] = Code(&LookFloat<11>);
    gLookFloat[target][0] = w.floats[0], gLookFloat[target][1] = w.floats[1];
    svcfx::Obj &request = F(kTargetFace + unsigned(target));
    request.Set(11, "d"), request.Set(13, "d"), request.Set(15, "d"), request.Set(16, "p");
    request.Set(35, "", 0u, &Answer<35>), request.Set(55, "", 0u, &Answer<55>), request.Set(60, "", 0u, &Answer<60>);
    request.value[3] = w.startTick, request.value[7] = w.handler ? P(&F(kHandler)) : 0, request.value[4] = w.busy;
    F(kHandler).table[0] = Code(&HandleEvents);
    F(kChannel).Set(13, "", 0u, &Answer<13>);
    F(kChannel).value[5] = w.count;
    F(kChannel).Set(8, "p"), F(kChannel).Set(10, "d");
    F(kKey).Set(10, "xx", 0u, &KeyProperty);
}

// SetState (lane 261124b; shared with cActiveAnimLookAtDog's copy 0xa08d40 since lane 261124h): a request (one of the
// targets) moved to a state, the look's own target or another. `rva` the image's body, `ours` ours (its adapter, or
// our table's look-at slot 2, the compiler's vtordisp thunk standing for the image's).
inline float DrawWeight(std::mt19937 &rng)
{
    switch (rng() % 8) {
    case 0: return 2147483392.0f; // the hold weight (0x4efffffe)
    case 1: return 0.0f;
    case 2: return rng() % 2 ? -0.0f : SomeFloat(rng);
    case 3: return std::numeric_limits<float>::quiet_NaN();
    default: return float(rng() % 4001) / 4.0f;
    }
}
inline int32_t DrawLookState(std::mt19937 &rng)
{
    return rng() % 8 ? cActiveAnimLookAt::kIdleState + int32_t(rng() % 9) - 1 : int32_t(rng());
}
inline void TestSetStateOf(difftest::Context &ctx, uint32_t rva, void *ours, const char *test)
{
    using Fn = void(__thiscall *)(void *, void *, int32_t, int32_t, int32_t, int32_t);
    const Fn fns[2] = {ctx.Original<Fn>(rva), reinterpret_cast<Fn>(ours)};
    Scope scope;
    Stands stands;
    static const char *const names[] = {
        "the same state",   "past looking, below", "left held",     "the look's target", "another target",
        "the hold weight",  "no weight",           "a weight",      "ending (weight unread)", "looking",
        "held",             "returning",           "ending",        "another state",     "word 120 cleared",
        "word 120 kept",    "a handler",           "no handler",    "a NaN fraction"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        Scene s = DrawScene(rng);
        // Narrowing (written down in the status entry): the event channel and key are there (the constructor makes them
        // through the framework; SetState calls them unchecked when the request has a handler).
        s.channel = s.key = true;
        const int target = int(rng() % kTargets);
        if (rng() % 3) s.target = target; // the look's own target most often
        StateWorld w{};
        w.current = DrawLookState(rng);
        int32_t state = DrawLookState(rng);
        if (rng() % 10 == 0) state = w.current;
        const float weight = DrawWeight(rng);
        const int32_t time = DrawTime(rng);
        w.startTick = uint32_t(rng() % 3 ? time - int32_t(rng() % 200) : int32_t(rng()));
        w.busy = rng() % 2 ? rng() : 0;
        w.count = rng() % 2 ? rng() % 5 : rng();
        w.handler = rng() % 4 != 0;
        for (uint32_t &f : w.floats) f = rng() % 6 ? Bits(float(rng() % 1001) / 100.0f) : Bits(SomeFloat(rng));
        const int32_t eventTime = DrawTime(rng), keyTime = DrawTime(rng);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartScene(s);
            BuildStateFakes(w, target);
            std::memcpy(gBuf + 0xc4, &weight, 4);
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { fns[side](gBuf + 0x138, TargetPtr(target), state, time, eventTime, keyTime); })));
            Outcome(b);
            EndSide(b);
        }
        const int32_t kLooking = cActiveAnimLookAt::kLookingState;
        if (state == w.current) {
            paths.Hit(0);
        } else if (state > kLooking && state < w.current) {
            paths.Hit(1);
        } else {
            if (w.current <= cActiveAnimLookAt::kHeldState && state > cActiveAnimLookAt::kHeldState) paths.Hit(2);
            const bool own = s.target == target;
            paths.Hit(own ? 3 : 4);
            float fraction = 1.0f;
            if (own) {
                if (weight == 2147483392.0f) paths.Hit(5), fraction = 0.0f;
                else if (weight == 0.0f) paths.Hit(6);
                else if (state >= cActiveAnimLookAt::kEndingState) paths.Hit(8);
                else {
                    paths.Hit(7);
                    const float elapsed = float(time - int32_t(w.startTick));
                    fraction = elapsed / (elapsed + weight);
                }
            }
            const int32_t k = state - kLooking;
            paths.Hit(k == 0 ? 9 : k == 1 ? 10 : k == 2 || k == 3 ? 11 : k == 4 || k == 5 ? 12 : 13);
            if (k == 4 || k == 5) fraction = 1.0f;
            if (fraction != fraction) paths.Hit(18);
            paths.Hit(fraction >= 1.0f || state >= cActiveAnimLookAt::kReturnState ? 14 : 15);
            paths.Hit(w.handler ? 16 : 17);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], test, seed)) return;
    }
    paths.Check(ctx, test, 20);
}

} // namespace lookfx

// ==== lane 261124h: cActiveAnimLookAtDog (tests/anim_active_lookat_dog.cpp) ====
// The dog's own bodies run on gBuf with LayScene's world (its vbtable's word 6 the cIActiveAnimLookAtDog face) or, for
// its life, with the dog's vbtable layout (DogLayout); cActiveAnimLookAt's constructor 0xa01b50, destructor 0xa01ed0
// and QueryInterface 0xa05ac0 (what the dog's constructor, destructor and QueryInterface call) are stand-ins on both
// sides (DogStands), logged as cActiveAnimIK's are in Stands.
#include "sg/cActiveAnimLookAtDog.h"

#define DOG_TABLES(X)                                                                                                      \
    X(DgVt, "??_7cActiveAnimLookAtDog@nGZSceneDBAnim@@6BcActiveAnimSkeletal@1@@", 0xe65598)                               \
    X(DgVtUnknown, "??_7cActiveAnimLookAtDog@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe655fc)                                  \
    X(DgVtFace, "??_7cActiveAnimLookAtDog@nGZSceneDBAnim@@6BcIActiveAnim@1@@", 0xe6560c)                                   \
    X(DgVtIk, "??_7cActiveAnimLookAtDog@nGZSceneDBAnim@@6BcIActiveAnimIK@1@@", 0xe6565c)                                   \
    X(DgVtLook, "??_7cActiveAnimLookAtDog@nGZSceneDBAnim@@6BcIActiveAnimLookAt@1@@", 0xe656a4)                             \
    X(DgVbt, "??_8cActiveAnimLookAtDog@nGZSceneDBAnim@@7BcActiveAnim@1@@", 0xe656d4)                                       \
    X(DgVbtFace, "??_8cActiveAnimLookAtDog@nGZSceneDBAnim@@7BcIActiveAnim@1@@", 0xe656f0)                                  \
    X(DgVbtSkeletal, "??_8cActiveAnimLookAtDog@nGZSceneDBAnim@@7BcIActiveAnimSkeletal@1@@", 0xe656f8)                      \
    X(DgVbtIk, "??_8cActiveAnimLookAtDog@nGZSceneDBAnim@@7BcActiveAnimLookAt@1@@", 0xe65704)                               \
    X(DgVbtLook, "??_8cActiveAnimLookAtDog@nGZSceneDBAnim@@7BcIActiveAnimLookAt@1@@", 0xe65714)                            \
    X(DgVbtDog, "??_8cActiveAnimLookAtDog@nGZSceneDBAnim@@7BcIActiveAnimLookAtDog@1@@", 0xe65728)
VTFACES_TABLES(DOG_TABLES);

// cActiveAnimLookAt's members the dog's stand-ins replace on our side (named for the linker).
#pragma comment(linker, "/alternatename:_LKFX_Look_Destructor=??1cActiveAnimLookAt@nGZSceneDBAnim@@UAE@XZ")
#pragma comment(linker, "/alternatename:_LKFX_Look_QueryInterface=?QueryInterface@cActiveAnimLookAt@nGZSceneDBAnim@@UAE_NIPAPAX@Z")
extern "C" const uint8_t LKFX_Look_Destructor, LKFX_Look_QueryInterface;

namespace lookfx {

constexpr uint32_t kDogPrimaryTable = 0xe65598, kDogUnknownTable = 0xe655fc, kDogFaceTable = 0xe6560c,
                   kDogIkTable = 0xe6565c, kDogLookTable = 0xe656a4;

// An object word as the image's: the base's tables or the dog's.
inline void DogWords(Blob &blob, const void *at, size_t bytes)
{
    for (size_t i = 0; i + 4 <= bytes; i += 4) {
        uint32_t w;
        std::memcpy(&w, static_cast<const uint8_t *>(at) + i, 4);
        blob.push_back(VTFACES_MAP(DOG_TABLES, w, VTFACES_MAP(LOOK_TABLES, w, w)));
    }
}

inline const void *DogTable(uint32_t tableRva)
{
    switch (tableRva) {
    case kDogPrimaryTable: return &VTF_DgVt;
    case kDogUnknownTable: return &VTF_DgVtUnknown;
    case kDogFaceTable: return &VTF_DgVtFace;
    case kDogIkTable: return &VTF_DgVtIk;
    case kDogLookTable: return &VTF_DgVtLook;
    }
    std::abort(); // a test bug
}
inline void *DogOurs(void *adapter, uint32_t tableRva, unsigned slot)
{
    return gOwnTables ? static_cast<void *const *>(DogTable(tableRva))[slot] : adapter;
}

struct DogStands {
    shape::StandIn baseConstruct{0xa01b50, const_cast<uint8_t *>(&AN_cActiveAnimLookAt_Constructor), &StandBaseConstruct};
    shape::StandIn baseDestruct{0xa01ed0, const_cast<uint8_t *>(&LKFX_Look_Destructor), &StandBaseDestruct};
    shape::StandIn query{0xa05ac0, const_cast<uint8_t *>(&LKFX_Look_QueryInterface), &StandQuery};
};

// The dog's layout as a base: TestLayout's five virtual bases, the cIActiveAnimLookAtDog (word 6: no vtable, nothing
// stored there) at its static place or past the object.
inline void DogLayout(std::mt19937 &rng, int32_t *vbt)
{
    TestLayout(rng, vbt);
    vbt[6] = rng() % 2 ? 0x13c : int32_t(0x190 + 0x10 * (rng() % 4));
}

} // namespace lookfx
