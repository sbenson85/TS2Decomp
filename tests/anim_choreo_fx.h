// Fixture of the choreography handler tests (lane 261124n, row CH-2): tests/anim_choreo_handler*.cpp. Shared with the
// choreography request lanes (AN-CHOREO-REQ, A10), which reuse its fake requests, handlers and animations. On top of
// anfx (tests/anim_channels_fixture.h: the sides, operator new logged, the deletes recorded) and svcfx's fakes.
//
// A handler object lives in the side's first block (gBlocks[0], 0x60 bytes, filled from the seed), built by that side's
// own constructor (the image's or ours: each side's tables, compared through ChoWords' map) and then given the drawn
// members (reference count, node, tick, the animation list, Update's snapshot, the locomotion set and entries), whose
// vectors' storage are side blocks registered after it. The framework getter 0x1ae18d is a stand-in on both sides.
//
// The fakes, each from the real object it stands for:
//   kAnim+i     an active animation's cIActiveAnim face (cActiveAnim, src/sg/cActiveAnim.h; what Insert, RemoveAt, Update,
//               ShiftTimes and the finds call): 0 Advance (logged; may call back into the handler once, as an animation
//               ending its request inside Advance does through cChoreoQueue), 1 AddTime, 2 SetOwner (kept in value[4]),
//               4 SetOwnerList (value[5]), 10 Update, 11 ClearChannels (its byte logged), 12 Owner (value[4]), 14 IsActive
//               (value[6]), 17 the order key (value[1]: cActiveAnim's priority). Its vbptr word 1 is kAnimUnk+i.
//   kAnimUnk+i  that animation's cIGZUnknown (cActiveAnim::QueryInterface / AddRef / Release): AddRef / Release count
//               quietly (the vectors' element copies are library code: the image's STL copies where ours moves, so only
//               the counts left are compared); QI answers by value[0]'s bits: 1 the IK view (kIk+i, cActiveAnimIK's
//               0xfd558ff3), 2 the look-at view (kLookAt, only animation 3: cActiveAnimLookAt's 0x6a6fd04d), 4 the face
//               itself for value[2]'s iid (unless that is one of the views' iids).
//   kIk+j       an animation's cIActiveAnimIK face (cActiveAnimIK, src/sg/cIKStrategy.h): 2 SetChain, 3 / 4 / 5 the
//               position / orientation / pole target setters (value[3..5]), 7 ResetTimes, 11 / 12 / 13 their getters. Its
//               vbptr leads to kAnimUnk+j (word 1) and kAnim+j (word 2), as cIActiveAnimIK's virtual bases. kIk+0..2 are
//               also what the framework makes for every class (skeletal, camera, attribute, locomotion, IK: each made
//               object's interface is read through words 1 and 2 only, cChoreoHandler::NewAnim's callers; for the three
//               interfaces without slots of their own the pointer written is the vbptr's place, +4).
//   kLookAt     animation 3's cIActiveAnimLookAt face (src/sg/cActiveAnimLookAt.h): 0 AddRequest, 1 RemoveRequestAt, 5
//               FindRequest (value[0]), 6 RequestCount (value[1]); vbptr words 1 unk, 2 anim, 3 skeletal, 4 ik (kIk+3).
//   kReq+r      a choreography request (cChoreoRequest, the queue's cIChoreoRequest; cChoreoQueue passes it to Handle):
//               its cIGZUnknown, cIChoreoRequest face and the derived views are the one fake (vbptr words point to
//               itself). 0 QI answers itself by value[0]'s bits: 1 cIChoreoRequestAnim 0xc9de69ad, 2 cIChoreoRequestLoco
//               0xdc1d0085, 4 cIChoreoRequestLookAt 0x0a6f2e8d; 1 / 2 count quietly; 27 Kind (value[1]), 18 Path
//               (cIChoreoRequestLoco, value[2]), 34 Animation (value[3]: kResource or null). The locomotion entries
//               (cChoreoHandlerLoco's list, read by cActiveAnimLoco) are requests too: slot 4 their id (value[4]).
//   kFramework  the framework (cIGZCOM): 3 GetClassObject writes kLookAt for the look-at iid, else kIk+(made % 3), counted.
//   kResource   the request's animation resource (cIAnimResource, build/generated/ifaces): 20 GetTarget(i) kTarget+i%2,
//               50 CountTargetsOfKind (value[0]), 51 TargetCount (value[1]), 52 CountValidTargets (value[2]).
//   kTarget+k   its targets (cIAnimTarget): 36 ChainsCount (value[0]), 29 IsValidKind (value[1]: bool in al); and the
//               IK targets cActiveAnimIK keeps (ReleaseInactive's): vbptr word 2 the target's node (kNode).
//   kNode       the scene node (the handler's owner; a target's node): 18 its parent (value[0]), 77 the look-at class
//               (value[1]).
//   kParent     the node's parent: 64 the node's place (value[0]), 26 removes a place.
//   kLocoSet    the node's locomotion set (cILocoSet, src/sg/cLocoSet.h): vbptr word 1 kLocoSetUnk, whose AddRef /
//               Release are logged.
#pragma once

#include "anim_channels_fixture.h"
#include "code_patch.h"
#include "rz/StaticGetters.h"
#include "sg/cChoreoHandler.h"
#include "sg/cChoreoHandlerAnim.h"
#include "sg/cChoreoHandlerIK.h"
#include "sg/cChoreoHandlerLoco.h"
#include "vtable_faces.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <random>
#include <utility>

#define CHOFX_TABLES(X)                                                                                                    \
    X(ChBaseVt, "??_7cChoreoHandler@nGZSceneDBAnim@@6B@", 0xe6868c)                                                        \
    X(ChBaseVtUnknown, "??_7cChoreoHandler@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe68698)                                    \
    X(ChBaseVtFace, "??_7cChoreoHandler@nGZSceneDBAnim@@6BcIChoreoHandler@1@@", 0xe686a8)                                  \
    X(ChAnimVt, "??_7cChoreoHandlerAnim@nGZSceneDBAnim@@6B@", 0xe6764c)                                                    \
    X(ChAnimVtUnknown, "??_7cChoreoHandlerAnim@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe67658)                                \
    X(ChAnimVtFace, "??_7cChoreoHandlerAnim@nGZSceneDBAnim@@6BcIChoreoHandler@1@@", 0xe67668)                              \
    X(ChAnimVbt, "??_8cChoreoHandlerAnim@nGZSceneDBAnim@@7BcChoreoHandler@1@@", 0xe676a8)                                  \
    X(ChAnimVbtFace, "??_8cChoreoHandlerAnim@nGZSceneDBAnim@@7BcIChoreoHandler@1@@", 0xe676b8)                             \
    X(ChAnimVbtOwn, "??_8cChoreoHandlerAnim@nGZSceneDBAnim@@7BcIChoreoHandlerAnim@1@@", 0xe676c0)                          \
    X(ChLocoVt, "??_7cChoreoHandlerLoco@nGZSceneDBAnim@@6BcChoreoHandler@1@@", 0xe6774c)                                   \
    X(ChLocoVtUnknown, "??_7cChoreoHandlerLoco@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe67758)                                \
    X(ChLocoVtFace, "??_7cChoreoHandlerLoco@nGZSceneDBAnim@@6BcIChoreoHandler@1@@", 0xe67768)                              \
    X(ChLocoVtOwn, "??_7cChoreoHandlerLoco@nGZSceneDBAnim@@6BcIChoreoHandlerLoco@1@@", 0xe677ac)                           \
    X(ChLocoVbt, "??_8cChoreoHandlerLoco@nGZSceneDBAnim@@7BcChoreoHandler@1@@", 0xe677cc)                                  \
    X(ChLocoVbtFace, "??_8cChoreoHandlerLoco@nGZSceneDBAnim@@7BcIChoreoHandler@1@@", 0xe677dc)                             \
    X(ChLocoVbtOwn, "??_8cChoreoHandlerLoco@nGZSceneDBAnim@@7BcIChoreoHandlerLoco@1@@", 0xe677e4)                          \
    X(ChIKVt, "??_7cChoreoHandlerIK@nGZSceneDBAnim@@6BcChoreoHandler@1@@", 0xe67854)                                       \
    X(ChIKVtUnknown, "??_7cChoreoHandlerIK@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe67864)                                    \
    X(ChIKVtFace, "??_7cChoreoHandlerIK@nGZSceneDBAnim@@6BcIChoreoHandler@1@@", 0xe67874)                                  \
    X(ChIKVtOwn, "??_7cChoreoHandlerIK@nGZSceneDBAnim@@6BcIChoreoHandlerIK@1@@", 0xe678b8)                                 \
    X(ChIKVbt, "??_8cChoreoHandlerIK@nGZSceneDBAnim@@7BcChoreoHandler@1@@", 0xe678bc)                                      \
    X(ChIKVbtFace, "??_8cChoreoHandlerIK@nGZSceneDBAnim@@7BcIChoreoHandler@1@@", 0xe678cc)                                 \
    X(ChIKVbtOwn, "??_8cChoreoHandlerIK@nGZSceneDBAnim@@7BcIChoreoHandlerIK@1@@", 0xe678d4)
VTFACES_TABLES(CHOFX_TABLES);

namespace chofx {

using namespace nGZSceneDBAnim;
using namespace anfx;

enum : unsigned {
    kAnim = 0, kAnimUnk = 4, kIk = 8, kLookAt = 12, kReq = 13, kFramework = 16, kResource = 17, kTarget = 18, kNode = 20,
    kParent = 21, kLocoSet = 22, kLocoSetUnk = 23,
};
constexpr unsigned kAnims = 4, kReqs = 3, kTargets = 2;
static_assert(kLocoSetUnk + 1 == svcfx::kFakes);

constexpr uint32_t kOutTag = 0x0b000000;
// Event codes (anfx's are 0xe1-0xe5, svcfx's 0x60-0x62).
constexpr uint32_t evFramework = 0xd1, evReenter = 0xd2, evClear = 0xd3, evMade = 0xd4;
constexpr uint32_t kObjBytes = 0x60;
constexpr int32_t kNoTick = cChoreoHandler::kNoTick;
constexpr uint32_t kIidBase = cIChoreoHandler::kIid;
constexpr uint32_t kIidAnimReq = 0xc9de69ad, kIidLocoReq = 0xdc1d0085, kIidLookAtReq = 0x0a6f2e8d;
constexpr uint32_t kIidIK = cChoreoHandlerIK::kIidIK, kIidLookAt = cChoreoHandlerIK::kIidLookAt;

template <class T> void *Code(T fn) { return reinterpret_cast<void *>(fn); }

// ---- the classes ----
enum : unsigned { kClsAnim = 0, kClsLoco = 1, kClsIK = 2, kClsBase = 3 };
struct Cls {
    const char *name;
    uint32_t ctor;     // the image's constructor
    const void *ours;  // ours
    int32_t unk, face, own; // the virtual bases' places in the complete object (own 0: none)
    uint32_t kind, iid;
};
inline const Cls kClasses[4] = {
    {"Anim", 0xa23380, &AN_cChoreoHandlerAnim_Constructor, 0x30, 0x38, 0, 2, cIChoreoHandlerAnim::kIid},
    {"Loco", 0xa23880, &AN_cChoreoHandlerLoco_Constructor, 0x40, 0x48, 0x54, 1, cIChoreoHandlerLoco::kIid},
    {"IK", 0xa24030, &AN_cChoreoHandlerIK_Constructor, 0x30, 0x38, 0x44, 3, cIChoreoHandlerIK::kIid},
    // the base on its own (only ever a base part): built with flag 0 on BaseLayout's vbtable, unknown +0x30, face +0x38
    {"Base", 0xa333b0, &AN_cChoreoHandler_Constructor, 0x30, 0x38, 0, 0, 0},
};

// A word that may point into a side's block (a vector's storage, the handler's own face): its block's tag and offset;
// else the word as it is (data, a fake: the same on both sides).
inline uint32_t SideWord(uint32_t w)
{
    uint32_t record;
    if (normwords::IsDrawn(w)) return w; // filler or a drawn value (registered where laid): as it is on both sides
    return w && normwords::Pointer(w, svcfx::gRanges, record) ? record : w;
}
// Registers the words of every fake's value[] as drawn (the draws laid by BuildFakes). A random 32-bit word that happens
// to equal a live heap address on one side only would otherwise be a block's record there and raw on the other.
inline void DrawnFakes()
{
    for (unsigned i = 0; i < svcfx::kFakes; ++i) normwords::DrawnBytes(svcfx::gObjs[i].value, sizeof(svcfx::gObjs[i].value));
}
// An object word as the image's: our tables mapped to the image's, the blocks' pointers by tag.
inline void ChoWords(Blob &blob, const void *at, size_t bytes)
{
    for (size_t i = 0; i + 4 <= bytes; i += 4) {
        uint32_t w;
        std::memcpy(&w, static_cast<const uint8_t *>(at) + i, 4);
        blob.push_back(SideWord(VTFACES_MAP(CHOFX_TABLES, w, w)));
    }
}

// A side block registered as the side's next (its delete recorded by index).
inline void *Block(size_t bytes)
{
    void *const p = SideBlock(bytes, false);
    svcfx::AddRange(p, bytes, 0x01000000u * (gBlockCount + 1));
    gBlocks[gBlockCount++] = p;
    return p;
}

// ---- the stand-in ----
inline void *__cdecl StandFramework()
{
    Ev(evFramework);
    return &F(kFramework);
}
struct Stands {
    shape::StandIn framework{0x1ae18d, &GZCOM, &StandFramework};
};

// ---- the fakes' slots ----
inline uint32_t __fastcall QuietAddRef(svcfx::Obj *self, void *) { return uint32_t(++self->refs); }
inline uint32_t __fastcall QuietRelease(svcfx::Obj *self, void *) { return uint32_t(--self->refs); }
template <unsigned W> uint32_t Value(svcfx::Obj *self, uint32_t *) { return self->value[W]; }
template <unsigned W> uint32_t Store(svcfx::Obj *self, uint32_t *a)
{
    self->value[W] = a[0];
    return 0;
}
inline unsigned Index(const svcfx::Obj *self) { return unsigned(self - &F(0)); }

// The one call back into the handler an Advance may make (an animation ending inside Update).
struct Reenter {
    bool armed;
    unsigned at;    // the Advance (1-based) that calls
    unsigned slot;  // the face slot: 0 Update, 6 Insert, 7 RemoveAt, 9 Handle
    unsigned nargs;
    uint32_t args[3];
};
inline Reenter gReenter;
inline uint8_t *gObj = nullptr;
inline const Cls *gCls = nullptr;
inline unsigned gMade = 0;

inline uint32_t Advance(svcfx::Obj *, uint32_t *)
{
    if (!gReenter.armed || --gReenter.at != 0) return 0;
    gReenter.armed = false;
    void *const face = gObj + gCls->face;
    Ev(evReenter), Ev(gReenter.slot);
    if (gReenter.slot == 7 && vtfaces::CallSlot(face, 14, 0, nullptr) == 0) return 0; // nothing left to remove
    const uint32_t r = vtfaces::CallSlot(face, gReenter.slot, gReenter.nargs, gReenter.args);
    if (gReenter.slot == 9) Ev(r & 0xff);
    return 0;
}
inline uint32_t ClearChannels(svcfx::Obj *, uint32_t *a)
{
    Ev(evClear), Ev(a[0] & 0xff);
    return 0;
}
// The animation's unknown: QueryInterface by value[0]'s bits.
inline uint32_t AnimQuery(svcfx::Obj *self, uint32_t *a)
{
    const unsigned i = Index(self) - kAnimUnk;
    svcfx::Obj *answer = nullptr;
    if ((self->value[0] & 1) && a[0] == kIidIK) answer = &F(kIk + i);
    else if ((self->value[0] & 2) && a[0] == kIidLookAt && i == 3) answer = &F(kLookAt);
    // (an animation's views have their own answers: its face is never what the IK or look-at iid gives)
    else if ((self->value[0] & 4) && a[0] == self->value[2] && a[0] != kIidIK && a[0] != kIidLookAt)
        answer = &F(kAnim + i);
    if (!answer) return 0;
    ++self->refs;
    PutP(reinterpret_cast<void *>(uintptr_t(a[1])), answer);
    return 1;
}
inline uint32_t RequestQuery(svcfx::Obj *self, uint32_t *a)
{
    const bool hit = ((self->value[0] & 1) && a[0] == kIidAnimReq) || ((self->value[0] & 2) && a[0] == kIidLocoReq) ||
                     ((self->value[0] & 4) && a[0] == kIidLookAtReq);
    if (!hit) return 0;
    ++self->refs;
    PutP(reinterpret_cast<void *>(uintptr_t(a[1])), self);
    return 1;
}
inline uint32_t ClassObject(svcfx::Obj *, uint32_t *a)
{
    svcfx::Obj *made;
    if (a[1] == kIidLookAt) {
        made = &F(kLookAt);
        ++F(kAnimUnk + 3).refs;
    } else {
        const unsigned j = gMade++ % 3;
        made = &F(kIk + j);
        ++F(kAnimUnk + j).refs;
    }
    Ev(evMade);
    // cIActiveAnimSkeletal, cIActiveAnimCamera and cIActiveAnimAttribute have no slots of their own: the interface's
    // place is its vbptr (src/sg/cActiveAnimAttributeBase.h); cIActiveAnimIK, cIActiveAnimLoco and the look-at have a
    // table first.
    const bool vbptrOnly = a[1] == cChoreoHandlerAnim::kIidSkeletal || a[1] == cChoreoHandlerAnim::kIidCamera ||
                           a[1] == cChoreoHandlerAnim::kIidAttribute;
    PutP(reinterpret_cast<void *>(uintptr_t(a[2])), vbptrOnly ? static_cast<void *>(&made->id) : made);
    return 1;
}
inline uint32_t GetTarget(svcfx::Obj *, uint32_t *a) { return P(&F(kTarget + a[0] % kTargets)); }

inline int32_t gVbt[svcfx::kFakes][5];
inline void Vbt(unsigned fake, std::initializer_list<int> words) // -1: the fake itself, else the fake at that index
{
    svcfx::Obj &f = F(fake);
    unsigned k = 0;
    gVbt[fake][k++] = -4;
    for (int w : words) gVbt[fake][k++] = w < 0 ? -4 : int32_t(P(&F(unsigned(w))) - P(&f.id));
    f.id = P(gVbt[fake]);
}

// ---- a world: the handler's members and what is around it, drawn once per seed and laid on each side ----
struct World {
    unsigned cls;
    uint32_t fill;
    uint32_t refCount;
    bool owner;      // the node
    int32_t tick;
    unsigned count, cap; int anim[4];  // the list: kAnim + anim[i]
    unsigned snapCount, snapCap; int snap[4];
    unsigned entryCount, entryCap; int entry[4]; // Loco: kReq + entry[i]
    bool locoSet;
    // the fakes
    uint32_t animMask[kAnims], animIid[kAnims], animKey[kAnims], animActive[kAnims];
    int animOwner[kAnims];             // -1 null, else kReq + r
    int ikTarget[kAnims][3];           // per IK view: position, orientation, pole (-1 null, else kTarget + k)
    uint32_t reqMask[kReqs], reqKind[kReqs], reqPath[kReqs], reqId[kReqs];
    bool reqResource[kReqs];
    int32_t ofKind, targetCount, valid;
    int32_t chains[kTargets];
    uint32_t validKind[kTargets];
    bool parent;
    uint32_t lookClass, place;
    int32_t findRequest;
    uint32_t requestCount;
    Reenter reenter;
};

inline int32_t SmallCount(std::mt19937 &rng) { return rng() % 8 == 0 ? -int32_t(rng() % 3) : int32_t(rng() % 4); }
inline uint32_t DrawKey(std::mt19937 &rng)
{
    switch (rng() % 8) {
    case 0: return 0x80000000u + rng() % 3; // the sign bit: an unsigned order
    case 1: return rng();
    default: return rng() % 4;
    }
}

inline World DrawWorld(std::mt19937 &rng, unsigned cls)
{
    World w{};
    w.cls = cls;
    w.fill = rng();
    const uint32_t refs[] = {0, 1, 1, 2, 3, 0x7fffffff};
    w.refCount = refs[rng() % 6];
    w.owner = rng() % 4 != 0;
    w.tick = rng() % 4 == 0 ? kNoTick : int32_t(rng() % 3 ? rng() % 200 : rng());
    w.count = rng() % 5;
    w.cap = w.count + (rng() % 3 ? 0 : rng() % 3);
    if (w.cap > 4) w.cap = 4;
    for (int &a : w.anim) a = int(rng() % kAnims);
    if (rng() % 4 == 0) {
        w.snapCount = 1 + rng() % 3;
        w.snapCap = w.snapCount + rng() % 2;
        for (int &a : w.snap) a = int(rng() % kAnims);
    }
    w.entryCount = rng() % 4;
    w.entryCap = w.entryCount + (rng() % 3 ? 0 : rng() % 2);
    for (int &e : w.entry) e = int(rng() % kReqs);
    w.locoSet = rng() % 2;
    for (unsigned i = 0; i < kAnims; ++i) {
        w.animMask[i] = rng() % 8;
        w.animIid[i] = rng() % 2 ? kIidIK : rng() % 2 ? kIidLookAt : rng();
        w.animKey[i] = DrawKey(rng);
        w.animActive[i] = rng() % 3 == 0 ? 0 : rng() % 2 ? 1 : rng() | 1;
        w.animOwner[i] = rng() % 3 == 0 ? -1 : int(rng() % kReqs);
        for (int &t : w.ikTarget[i]) t = rng() % 3 == 0 ? -1 : int(rng() % kTargets);
    }
    for (unsigned r = 0; r < kReqs; ++r) {
        w.reqMask[r] = rng() % 8;
        w.reqKind[r] = rng() % 6 == 0 ? rng() % 5 : 1 + rng() % 2;
        w.reqPath[r] = rng() % 3 ? rng() | 1 : 0;
        w.reqId[r] = rng() % 4;
        w.reqResource[r] = rng() % 4 != 0;
    }
    w.ofKind = SmallCount(rng), w.targetCount = SmallCount(rng), w.valid = SmallCount(rng);
    for (unsigned k = 0; k < kTargets; ++k) {
        w.chains[k] = SmallCount(rng);
        const uint32_t kinds[] = {0, 1, 1, 0x100};
        w.validKind[k] = kinds[rng() % 4];
    }
    w.parent = rng() % 4 != 0;
    w.lookClass = rng();
    w.place = rng() % 4;
    w.findRequest = rng() % 3 == 0 ? -1 : int32_t(rng() % 3);
    w.requestCount = rng() % 3 == 0 ? 0 : 1 + rng() % 3;
    if (rng() % 3 == 0) {
        Reenter &r = w.reenter;
        r.armed = true;
        r.at = 1 + rng() % 2;
        const unsigned slots[] = {0, 6, 7, 9};
        r.slot = slots[rng() % 4];
        const unsigned req = kReq + rng() % kReqs;
        switch (r.slot) {
        case 0: r.nargs = 1, r.args[0] = rng() % 300; break;
        case 6: r.nargs = 2, r.args[0] = P(&F(kAnim + rng() % kAnims)), r.args[1] = P(&F(req)); break;
        case 7: r.nargs = 1, r.args[0] = 0; break;
        case 9: r.nargs = 2, r.args[0] = P(&F(req)), r.args[1] = 0; break;
        }
    }
    // Narrowings (each test's status entry): a request's kind answers its view (Anim and IK take a kind-1 request's
    // cIChoreoRequestAnim, Loco a kind-2 request's cIChoreoRequestLoco unchecked); on an IK handler every animation
    // answers its IK view (ReleaseInactive and ResetUnowned use it unchecked).
    for (unsigned r = 0; r < kReqs; ++r) {
        if (w.reqKind[r] == 1) w.reqMask[r] |= 1;
        if (w.reqKind[r] == 2) w.reqMask[r] |= 2;
    }
    if (cls == kClsIK)
        for (uint32_t &m : w.animMask) m |= 1;
    return w;
}

inline svcfx::Obj *Fake(int index, unsigned base) { return index < 0 ? nullptr : &F(base + unsigned(index)); }

// A slot no fake answers: the code under test called what its producer never offers here (a fixture gap, or a bug).
template <unsigned S> uint32_t Unanswered(svcfx::Obj *self, uint32_t *)
{
    std::fprintf(stderr, "chofx: fake %u slot %u is not Set\n", Index(self), S);
    std::fflush(stderr);
    std::abort();
}
template <unsigned... S> void Unanswer(svcfx::Obj &f, std::integer_sequence<unsigned, S...>)
{
    ((f.table[S] ? void() : f.Set(S, "", 0u, &Unanswered<S>)), ...);
}

// The fakes of a world (after StartSide).
inline void BuildFakes(const World &w)
{
    struct Finish { // every slot left unset answers loudly
        ~Finish()
        {
            for (unsigned i = 0; i < svcfx::kFakes; ++i) Unanswer(F(i), std::make_integer_sequence<unsigned, svcfx::kSlots>());
        }
    } finish;
    for (unsigned i = 0; i < kAnims; ++i) {
        svcfx::Obj &a = F(kAnim + i), &u = F(kAnimUnk + i), &ik = F(kIk + i);
        Vbt(kAnim + i, {int(kAnimUnk + i)});
        a.Set(0, "d", 0u, &Advance);
        a.Set(1, "d");
        a.Set(2, "p", 0u, &Store<4>);
        a.Set(4, "p", 0u, &Store<5>);
        a.Set(10, "");
        a.Set(11, "x", 0u, &ClearChannels);
        a.Set(12, "", 0u, &Value<4>);
        a.Set(14, "", 0u, &Value<6>);
        a.Set(17, "", 0u, &Value<1>);
        a.value[1] = w.animKey[i];
        a.value[4] = P(Fake(w.animOwner[i], kReq));
        a.value[6] = w.animActive[i];
        u.table[1] = Code(&QuietAddRef), u.table[2] = Code(&QuietRelease);
        u.Set(0, "dp", 0u, &AnimQuery);
        u.value[0] = w.animMask[i], u.value[2] = w.animIid[i];
        Vbt(kIk + i, {int(kAnimUnk + i), int(kAnim + i), -1});
        ik.Set(2, "p");
        ik.Set(3, "p", 0u, &Store<3>), ik.Set(4, "p", 0u, &Store<4>), ik.Set(5, "p", 0u, &Store<5>);
        ik.Set(7, "");
        ik.Set(11, "", 0u, &Value<3>), ik.Set(12, "", 0u, &Value<4>), ik.Set(13, "", 0u, &Value<5>);
        for (unsigned t = 0; t < 3; ++t) ik.value[3 + t] = P(Fake(w.ikTarget[i][t], kTarget));
    }
    svcfx::Obj &look = F(kLookAt);
    Vbt(kLookAt, {int(kAnimUnk + 3), int(kAnim + 3), -1, int(kIk + 3)});
    look.Set(0, "p"), look.Set(1, "d"), look.Set(2, "p");
    look.Set(5, "p", 0u, &Value<0>), look.Set(6, "", 0u, &Value<1>);
    look.value[0] = uint32_t(w.findRequest), look.value[1] = w.requestCount;
    for (unsigned r = 0; r < kReqs; ++r) {
        svcfx::Obj &q = F(kReq + r);
        Vbt(kReq + r, {-1, -1});
        q.table[1] = Code(&QuietAddRef), q.table[2] = Code(&QuietRelease);
        q.Set(0, "dp", 0u, &RequestQuery);
        q.Set(4, "", 0u, &Value<4>), q.Set(18, "", 0u, &Value<2>), q.Set(27, "", 0u, &Value<1>);
        q.Set(34, "", 0u, &Value<3>);
        q.value[0] = w.reqMask[r], q.value[1] = w.reqKind[r], q.value[2] = w.reqPath[r];
        q.value[3] = w.reqResource[r] ? P(&F(kResource)) : 0, q.value[4] = w.reqId[r];
    }
    F(kFramework).Set(3, "ddp", 0u, &ClassObject);
    svcfx::Obj &res = F(kResource);
    res.Set(20, "d", 0u, &GetTarget);
    res.Set(50, "d", 0u, &Value<0>), res.Set(51, "", 0u, &Value<1>), res.Set(52, "", 0u, &Value<2>);
    res.value[0] = uint32_t(w.ofKind), res.value[1] = uint32_t(w.targetCount), res.value[2] = uint32_t(w.valid);
    for (unsigned k = 0; k < kTargets; ++k) {
        svcfx::Obj &t = F(kTarget + k);
        Vbt(kTarget + k, {-1, int(kNode)});
        t.Set(36, "", 0u, &Value<0>), t.Set(29, "", 0u, &Value<1>);
        t.value[0] = uint32_t(w.chains[k]), t.value[1] = w.validKind[k];
    }
    F(kNode).Set(18, "", 0u, &Value<0>), F(kNode).Set(77, "", 0u, &Value<1>);
    F(kNode).value[0] = w.parent ? P(&F(kParent)) : 0, F(kNode).value[1] = w.lookClass;
    F(kParent).Set(64, "p", 0u, &Value<0>), F(kParent).Set(26, "d");
    F(kParent).value[0] = w.place;
    Vbt(kLocoSet, {int(kLocoSetUnk)});
}

// A vector's storage laid (begin, end, capacity at `at`), its elements fakes.
inline void LayVector(uint8_t *at, unsigned count, unsigned cap, const int *elems, unsigned base)
{
    uint8_t *storage = nullptr;
    if (cap) {
        storage = static_cast<uint8_t *>(Block(cap * 4));
        for (unsigned i = 0; i < cap; ++i) PutP(storage + 4 * i, i < count ? &F(base + unsigned(elems[i])) : nullptr);
    }
    PutP(at, storage), PutP(at + 4, storage + 4 * count), PutP(at + 8, storage + 4 * cap);
}

// The base on its own: the vbptr's table (unknown +0x30, face +0x38) and the face's (its vbptr +0x3c to +0x30).
inline int32_t gBaseVbt[3] = {-4, 0x2c, 0x34};
inline int32_t gBaseFaceVbt[2] = {-4, -0xc};

using Ctor = void *(__fastcall *)(void *, void *, uint32_t);

// The object of a world on this side: built by `ctor` (this side's), then its members laid.
inline uint8_t *LayObject(const World &w, Ctor ctor, bool members = true)
{
    uint8_t *const obj = static_cast<uint8_t *>(Block(kObjBytes));
    std::mt19937 fill(w.fill);
    for (uint32_t i = 0; i < kObjBytes; i += 4) Put(obj + i, normwords::Drawn(fill()));
    if (w.cls == kClsBase) {
        PutP(obj + 4, gBaseVbt);
        ctor(obj, nullptr, 0);
        Put(obj + 0x2c, 0), Put(obj + 0x34, 0); // the vtordisps of the static places
        PutP(obj + 0x3c, gBaseFaceVbt);
    } else {
        ctor(obj, nullptr, 1);
    }
    gObj = obj;
    gCls = &kClasses[w.cls];
    if (!members) return obj;
    Put(obj + 0x08, normwords::Drawn(w.refCount));
    PutP(obj + 0x0c, w.owner ? &F(kNode) : nullptr);
    Put(obj + 0x10, normwords::Drawn(uint32_t(w.tick)));
    LayVector(obj + 0x14, w.count, w.cap, w.anim, kAnim);
    LayVector(obj + 0x20, w.snapCount, w.snapCap, w.snap, kAnim);
    if (w.cls == kClsLoco) {
        PutP(obj + 0x2c, w.locoSet ? &F(kLocoSet) : nullptr);
        LayVector(obj + 0x30, w.entryCount, w.entryCap, w.entry, kReq);
    }
    return obj;
}

alignas(16) inline uint32_t gOut[2];

inline uint8_t *StartWorld(const World &w, Ctor ctor, bool members = true)
{
    StartSide();
    BuildFakes(w);
    DrawnFakes();
    gMade = 0;
    gReenter = w.reenter;
    svcfx::AddRange(gOut, sizeof(gOut), kOutTag);
    gOut[0] = gOut[1] = 0x5e5e5e5e;
    return LayObject(w, ctor, members);
}

inline void Live(Blob &b, const uint8_t *at)
{
    uint32_t begin, end;
    std::memcpy(&begin, at, 4), std::memcpy(&end, at + 4, 4);
    b.push_back((end - begin) / 4);
    if (begin && end >= begin && end - begin <= 0x40) Words(b, reinterpret_cast<const void *>(uintptr_t(begin)), end - begin);
}

// What a call left: the object (our tables as the image's), the vectors' live elements (the words past an end are the
// library's), every fake's count and words, the out word and the calls made.
inline void Outcome(Blob &b, const World &w, const uint8_t *obj)
{
    ChoWords(b, obj, kObjBytes);
    Live(b, obj + 0x14);
    Live(b, obj + 0x20);
    if (w.cls == kClsLoco) Live(b, obj + 0x30);
    for (unsigned i = 0; i < svcfx::kFakes; ++i) {
        b.push_back(uint32_t(F(i).refs));
        for (uint32_t v : F(i).value) b.push_back(SideWord(v));
    }
    b.push_back(svcfx::NormOut(gOut[0]));
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
}

// ---- the operations ----
inline uint32_t CallAt(void *fn, void *self, unsigned n, const uint32_t *a)
{
    switch (n) {
    case 0: return reinterpret_cast<uint32_t(__fastcall *)(void *, void *)>(fn)(self, nullptr);
    case 1: return reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t)>(fn)(self, nullptr, a[0]);
    case 2: return reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t, uint32_t)>(fn)(self, nullptr, a[0], a[1]);
    case 3:
        return reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t, uint32_t, uint32_t)>(fn)(self, nullptr, a[0],
                                                                                                         a[1], a[2]);
    }
    std::abort(); // a test bug
}

enum OpArgs : unsigned {
    aNone, aNow, aDelta, aReq, aAnim, aInsert, aIndex, aHandle, aFindInterface, aQuery, aFlags, aLocoSet, aEntry, aEntryIndex,
    aEntryId, aTick,
};
struct Op {
    const char *name;
    uint32_t rva;     // the image's body (0: reached through the tables only)
    void *ours;       // our adapter
    char place;       // 'm' the object, 'u' its unknown, 'f' its cIChoreoHandler face, 'U'/'F' the same for a
                      // base body, 'w' its own face
    int slot;         // in that place's table (-1: none)
    unsigned nargs;
    OpArgs args;
    char ret;         // 'v' none, 'd' a word, 'b' a bool (al), 'p' a pointer
};

// The `this` an op's body takes: direct, the base layout's place (the image's thunks subtract the vtordisp); through
// the tables, the object's own place of that table.
inline uint8_t *Place(uint8_t *obj, const Cls &c, char place, bool slots)
{
    switch (place) {
    case 'm': return obj;
    // A class's own override takes its layout's place; a base body takes the base layout's (the tables' thunks take
    // the vtordisp off first), so called direct on a derived object it gets the base layout's place.
    case 'u': return obj + c.unk;
    case 'f': return obj + c.face;
    case 'U': return obj + (slots ? c.unk : cChoreoHandler::kUnknown);
    case 'F': return obj + (slots ? c.face : cChoreoHandler::kFace);
    case 'w': return obj + c.own;
    }
    std::abort();
}

inline void DrawArgs(const Op &op, World &w, std::mt19937 &rng, uint32_t *a)
{
    a[0] = a[1] = a[2] = 0;
    auto someReq = [&]() -> uint32_t { return rng() % 6 == 0 ? 0 : P(&F(kReq + rng() % kReqs)); };
    auto someAnim = [&]() -> uint32_t { return rng() % 8 == 0 ? 0 : P(&F(kAnim + rng() % kAnims)); };
    switch (op.args) {
    case aNone: break;
    case aNow: a[0] = rng() % 3 ? rng() % 300 : rng(); break;
    case aDelta: a[0] = rng() % 3 ? uint32_t(int32_t(rng() % 21) - 10) : rng(); break;
    case aTick: a[0] = rng() % 4 == 0 ? uint32_t(kNoTick) : rng(); break;
    case aReq: a[0] = someReq(); break;
    case aAnim: a[0] = someAnim(); break;
    case aInsert:
        // Narrowing: the animation is never null (Insert reads its key unchecked).
        a[0] = P(&F(kAnim + rng() % kAnims)), a[1] = someReq();
        break;
    case aIndex:
        // Narrowing: the index is one of the list's (RemoveAt and At read it unchecked).
        if (!w.count) w.count = 1, w.cap = w.cap ? w.cap : 1;
        a[0] = rng() % w.count;
        break;
    case aHandle:
        // Narrowing: the request is never null (every Handle reads it unchecked), add 0 or 1 (a bool).
        a[0] = P(&F(kReq + rng() % kReqs)), a[1] = rng() % 2;
        break;
    case aFindInterface: {
        const uint32_t iids[] = {kIidIK, kIidLookAt, w.animIid[rng() % kAnims], rng()};
        a[0] = iids[rng() % 4], a[1] = P(gOut), a[2] = rng() % 5 ? rng() % (w.count + 1) : rng() % 8;
        break;
    }
    case aQuery: {
        const uint32_t iids[] = {1, kIidBase, kClasses[w.cls].iid, rng(), cIChoreoHandlerAnim::kIid,
                                 cIChoreoHandlerLoco::kIid, cIChoreoHandlerIK::kIid};
        a[0] = iids[rng() % 7], a[1] = rng() % 6 ? P(gOut) : 0;
        break;
    }
    case aFlags: a[0] = rng() % 3 ? 1 : rng() % 2 ? 0 : 3; break;
    case aLocoSet: a[0] = rng() % 4 ? P(&F(kLocoSet)) : 0; break;
    case aEntry: a[0] = rng() % 8 ? P(&F(kReq + rng() % kReqs)) : 0; break;
    case aEntryIndex:
        // Narrowing: the index is one of the entries' (RemoveEntryAt and EntryAt read it unchecked).
        if (!w.entryCount) w.entryCount = 1, w.entryCap = w.entryCap ? w.entryCap : 1;
        a[0] = rng() % w.entryCount;
        break;
    case aEntryId: a[0] = rng() % 5 ? rng() % 5 : rng(); break;
    }
}

inline uint32_t Result(char ret, uint32_t r)
{
    switch (ret) {
    case 'v': return 0;
    case 'b': return r & 0xff;
    case 'p': return svcfx::Norm(r);
    }
    return r;
}

// One op over the seeds: `classes` a mask of the classes drawn; `slots` through the object's tables (else the bodies
// direct); `tweak(w, a, rng)` narrows the world; `classify(w, a, paths)` hits the paths the world takes.
template <size_t N, class Tweak, class Classify>
void RunOp(difftest::Context &ctx, const char *test, const Op &op, unsigned classes, bool slots,
           const char *const (&names)[N], Tweak &&tweak, Classify &&classify, unsigned wanted = 40, uint32_t seeds = 1500)
{
    Scope scope;
    Stands stands;
    Paths<N> paths{names};
    unsigned drawn[4];
    unsigned nDrawn = 0;
    for (unsigned c = 0; c < 4; ++c)
        if (classes >> c & 1) drawn[nDrawn++] = c;
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        std::mt19937 rng(seed);
        const unsigned cls = drawn[rng() % nDrawn];
        const Cls &c = kClasses[cls];
        World w = DrawWorld(rng, cls);
        uint32_t a[3];
        DrawArgs(op, w, rng, a);
        tweak(w, a, rng);
        classify(w, a, paths);
        const Ctor ctors[2] = {ctx.Original<Ctor>(c.ctor), reinterpret_cast<Ctor>(const_cast<void *>(c.ours))};
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            uint8_t *const obj = StartWorld(w, ctors[side]);
            void *const self = Place(obj, c, op.place, slots);
            Blob &b = outcome[side];
            uint32_t r = 0;
            b.push_back(uint32_t(Ended([&] {
                if (slots) r = vtfaces::CallSlot(self, unsigned(op.slot), op.nargs, a);
                else r = CallAt(side ? op.ours : ctx.Original<void *>(op.rva), self, op.nargs, a);
            })));
            b.push_back(Result(op.ret, r));
            Outcome(b, w, obj);
            EndSide(b);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], test, seed)) return;
    }
    paths.Check(ctx, test, wanted);
}

// No narrowing, no paths beyond the classes drawn.
inline void NoTweak(World &, uint32_t *, std::mt19937 &) {}

// ---- the paths every op shares: the classes ----
inline const char *const kClassPaths[] = {"Anim", "Loco", "IK", "Base"};

// A construction over the seeds: the image's or our constructor on a filled block (flag 1 for a class, 0 for the base on
// a drawn vbtable), the words it leaves.
inline void TestConstructor(difftest::Context &ctx, const char *test, unsigned cls)
{
    Scope scope;
    const Cls &c = kClasses[cls];
    const Ctor ctors[2] = {ctx.Original<Ctor>(c.ctor), reinterpret_cast<Ctor>(const_cast<void *>(c.ours))};
    static int32_t layouts[3][3] = {{-4, 0x2c, 0x34}, {-4, 0x3c, 0x44}, {-4, 0x44, 0x4c}};
    static const char *const names[] = {"standard", "moved", "moved far"};
    Paths<3> paths{names};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t fill = rng();
        const unsigned layout = rng() % 3;
        if (cls == kClsBase) paths.Hit(layout);
        else paths.Hit(0);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            uint8_t *const obj = static_cast<uint8_t *>(Block(kObjBytes));
            std::mt19937 f(fill);
            for (uint32_t i = 0; i < kObjBytes; i += 4) Put(obj + i, normwords::Drawn(f()));
            if (cls == kClsBase) PutP(obj + 4, layouts[layout]);
            Blob &b = outcome[side];
            uint32_t r = 0;
            b.push_back(uint32_t(Ended([&] { r = P(ctors[side](obj, nullptr, cls == kClsBase ? 0 : 1)); })));
            b.push_back(Norm(r));
            ChoWords(b, obj, kObjBytes);
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], test, seed)) return;
    }
    if (cls == kClsBase) paths.Check(ctx, test, 40);
}

// Create: a new handler (operator new refused at the first new or not), its cIGZUnknown.
inline void TestCreate(difftest::Context &ctx, const char *test, uint32_t rva, void *(*ours)())
{
    using Fn = void *(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(rva), ours};
    Scope scope;
    for (uint32_t seed = 0; seed < 40; ++seed) {
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            gFailAt = seed % 2;
            Blob &b = outcome[side];
            void *r = nullptr;
            b.push_back(uint32_t(Ended([&] { r = fns[side](); })));
            b.push_back(Norm(P(r)));
            if (r) ChoWords(b, gBlocks[0], kObjBytes);
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], test, seed)) return;
    }
}

inline void TestClassId(difftest::Context &ctx, const char *test, uint32_t rva, uint32_t (*ours)(), uint32_t expected)
{
    using Fn = uint32_t(__cdecl *)();
    const uint32_t original = ctx.Original<Fn>(rva)(), mine = ours();
    if (original != mine || mine != expected) ctx.Fail("%s: %#x vs ours %#x (%#x expected)", test, original, mine, expected);
}

// The paths every handler shares (the query, the destructors), for the class files.
inline void QueryOp(difftest::Context &ctx, const char *test, const Op &op, unsigned cls, bool slots)
{
    static const char *const names[] = {"null out", "iid 1", "base iid", "own iid", "other"};
    const uint32_t own = kClasses[cls].iid;
    RunOp(ctx, test, op, 1u << cls, slots, names, NoTweak, [own](const World &, const uint32_t *a, auto &p) {
        p.Hit(!a[1] ? 0 : a[0] == 1 ? 1 : a[0] == kIidBase ? 2 : a[0] == own ? 3 : 4);
    });
}
inline void DestroyOp(difftest::Context &ctx, const char *test, const Op &op, unsigned cls, bool slots)
{
    static const char *const names[] = {"empty", "animations", "snapshot"};
    RunOp(ctx, test, op, 1u << cls, slots, names, NoTweak, [](const World &w, const uint32_t *, auto &p) {
        p.Hit(w.count ? 1 : 0);
        if (w.snapCount) p.Hit(2);
    });
}
inline void KindOp(difftest::Context &ctx, unsigned cls)
{
    static const char *const names[] = {"called"};
    const Op op{"Kind", 0, nullptr, 'f', 15, 0, aNone, 'd'};
    RunOp(ctx, "kind", op, 1u << cls, true, names, NoTweak, [](const World &, const uint32_t *, auto &p) { p.Hit(0); });
}

} // namespace chofx

// tests/anim_choreo_handler.cpp: the base's slots through a class's own tables (all but QI, Handle, the destructors and
// Kind, which the class's own file runs; IK's Update too).
namespace chofx_base {
void SlotsOfBase(difftest::Context &ctx, unsigned cls);
}

// ==== The choreography requests (lane 261124s, AN-CHOREO-REQ): tests/anim_choreo_request*.cpp ====
// A request object lives in the side's first block (0xdc bytes, filled from the seed). The base on its own is only ever
// a base part, so each side lays the base layout's vbptr (+4: unknown +0xcc, face +0xd4), runs its constructor with
// flag 0, zeroes the two vtordisps and lays the face's vbptr (+0xd8); then the drawn members. A transform argument is
// the side's second block (7 floats). The framework getter 0x1ae18d is chofx's stand-in (fake 16).
//
// The fakes, each from the real object it stands for:
//   kIn         the load stream (cIGZIStream, ifaces/cIGZIStream.h: what cChoreoQueue::Read hands each request): 8
//               GetSint32, 9 GetUint32, 12 GetFloat32 each give the next word of the drawn script and succeed (narrowing:
//               a stream read never fails; the original keeps an uninitialised local then).
//   kOut        the save stream (cIGZOStream): 8 SetSint32, 9 SetUint32, 12 SetFloat32, logged.
//   kFramework  the framework (cIGZCOM): 3 GetClassObject makes kBlend2 (the blend function class 0x8b969d64), counted.
//   kBlend      the request's blend (cBlendFunction2, src/sg/cBlendFunction2.h): 0 Read, 1 Write (logged, succeed), 13
//               FadeOutStart (value[0]), 16 FadeOut (value[1]): floats in st0. Its vbptr word 1 is kBlendUnk (counts).
//   kBlend2     the blend Read makes; vbptr word 1 kBlend2Unk.
//   kLoco       the locomotion view a cChoreoRequestLoco's QueryInterface gives for 0xdc1d0085 (the object's unknown
//               table is copied with slot 0 the fake LocoQuery for face ops: a cChoreoRequestLoco answers it, the base
//               never does): 18 Path (value[0]: kPath or null), 24 Speed (value[1], float), 25 SpeedBlend (value[2]:
//               kSpeed or null); counted through vbptr word 1 (itself).
//   kPath       the walk's path (cIPath): 22 Length (value[0], float).
//   kSpeed      the walk's speed blend (cBlendFunction2): 24 Integral(from, to) (value[0], float).
//   kAnimRes    the request's animation (cIAnimResource, src/sg/cAnimResourceConst.h): 36 Word0AsFloat, its length
//               (value[0]); a counted face (vbptr word 1 itself).
//   kSource, kHandler, kAlt   counted faces (vbptr word 1 themselves): the source, the event handler, another face.
//   kObj70, kObjAlt          plain cIGZUnknowns (SetAttachment's object).
//   kNode       the scene node (cISceneNode): 59 FindHandler(iid, out, start) writes kEvHUnk's vbptr place when the
//               world finds a handler and answers that (al).
//   kEvHUnk     the found handler object (a cChoreoHandler's complete object, vbptr at +0): word 1 itself (Release), word
//               2 kEvHFace.
//   kEvHFace    its cIChoreoHandler face: 3 FindByOwner (value[0]: kAnim or null).
//   kAnim       the active animation it made (cIActiveAnim, src/sg/cActiveAnim.h): 0 Advance(now); vbptr word 1
//               kAnimUnk (counts).
#include "sg/cChoreoRequest.h"

#include <bit>
#include <cmath>

#define CHORQ_TABLES(X)                                                                                                    \
    X(CrVt, "??_7cChoreoRequest@nGZSceneDBAnim@@6B@", 0xe620bc)                                                            \
    X(CrVtUnknown, "??_7cChoreoRequest@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe620cc)                                        \
    X(CrVtFace, "??_7cChoreoRequest@nGZSceneDBAnim@@6BcIChoreoRequest@1@@", 0xe620dc)
VTFACES_TABLES(CHORQ_TABLES);

namespace chorq {

using namespace nGZSceneDBAnim;
using namespace anfx;
using chofx::Block;
using chofx::CallAt;
using chofx::Code;
using chofx::Index;
using chofx::SideWord;
using chofx::Stands;
using chofx::Unanswer;
using chofx::Value;
using chofx::Vbt;

enum : unsigned {
    kIn = 0, kOut = 1, kBlend = 2, kBlendUnk = 3, kSpeed = 4, kLoco = 5, kPath = 6, kAnimRes = 7, kSource = 8,
    kHandler = 9, kAlt = 10, kObj70 = 11, kObjAlt = 12, kNode = 13, kEvHUnk = 14, kEvHFace = 15,
    kFramework = chofx::kFramework, kAnim = 17, kAnimUnk = 18, kBlend2 = 19, kBlend2Unk = 20,
};
static_assert(kFramework == 16);
// Event codes (chofx's are 0xd1-0xd4, anfx's 0xe1-0xe5, svcfx's 0x60-0x62).
constexpr uint32_t evFloat = 0xc1, evQuery = 0xc2, evPop = 0xc3;
constexpr uint32_t kObjBytes = cChoreoRequest::kSize;
constexpr uint32_t kOutTag = 0x0c000000;
constexpr uint32_t kIidLoco = 0xdc1d0085, kIid = cIChoreoRequest::kIid;
constexpr uint32_t kNoTick = uint32_t(cIChoreoRequest::kNoTick), kNoEnd = uint32_t(cIChoreoRequest::kNoEnd);
constexpr uint32_t kNoFadeOut = 0x4efffffe;
constexpr unsigned kScript = 47;

inline float AsFloat(uint32_t w) { return std::bit_cast<float>(w); }
inline uint32_t Fl(float f) { return std::bit_cast<uint32_t>(f); }
inline float Uni(std::mt19937 &rng, float lo, float hi) { return lo + (hi - lo) * float(rng() % 10001) / 10000.0f; }

// Float getters in st0 (the slot's value word), logged.
template <unsigned S, unsigned W> float __fastcall FloatOf(svcfx::Obj *self, void *)
{
    Ev(evFloat), Ev(Index(self)), Ev(S);
    return AsFloat(self->value[W]);
}
template <unsigned S, unsigned W> float __fastcall FloatOf2(svcfx::Obj *self, void *, uint32_t a, uint32_t b)
{
    Ev(evFloat), Ev(Index(self)), Ev(S), Ev(a), Ev(b);
    return AsFloat(self->value[W]);
}

// ---- a world: the request's members and what is around it ----
struct World {
    uint32_t fill;
    uint32_t word[kObjBytes / 4]; // the members' words (+0x08 .. +0xc8)
    uint32_t fadeOut, fadeOutStart, animLength, pathLength, speed, integral;
    bool loco, path, speedBlend, find, found;
    uint32_t script[kScript];
    uint32_t transform[7];
};
inline uint32_t &M(World &w, unsigned off) { return w.word[off / 4]; }
inline uint32_t M(const World &w, unsigned off) { return w.word[off / 4]; }

inline uint32_t SomeTick(std::mt19937 &rng)
{
    const uint32_t k = rng() % 6;
    return k == 0 ? kNoTick : k == 1 ? rng() : rng() % 300;
}
inline uint32_t SomeEnd(std::mt19937 &rng)
{
    const uint32_t k = rng() % 6;
    return k < 2 ? kNoEnd : k == 2 ? rng() : rng() % 400;
}
// A bool member: 0 or 1 in its byte (narrowing: every write of it is a bool), the padding drawn.
inline uint32_t SomeBool(std::mt19937 &rng) { return (rng() & ~0xffu) | rng() % 2; }
// A progress near its end (the threshold is ProgressEnd less 1e-6, in float).
inline uint32_t SomeProgress(std::mt19937 &rng, float end)
{
    switch (rng() % 5) {
    case 0: return Fl(0.0f);
    case 1: return Fl(end);
    case 2: return Fl(std::nextafter(std::nextafter(end, -10.0f), -10.0f));
    case 3: return Fl(end - 1e-6f);
    }
    return Fl(Uni(rng, 0.0f, 2.0f));
}

inline World DrawWorld(std::mt19937 &rng)
{
    World w{};
    w.fill = rng();
    const uint32_t refs[] = {0, 1, 1, 2, 3, 0x7fffffff};
    M(w, 0x08) = refs[rng() % 6];
    M(w, 0x0c) = rng() % 4 ? P(&F(kNode)) : 0;
    M(w, 0x10) = rng() % 8 ? rng() % 4 : rng() % 2 ? 4 : uint32_t(-1);
    M(w, 0x14) = SomeBool(rng);
    M(w, 0x18) = rng() % 3 ? P(&F(kSource)) : 0;
    M(w, 0x1c) = rng() % 3 ? P(&F(kAnimRes)) : 0;
    M(w, 0x20) = rng() % 3 ? P(&F(kHandler)) : 0;
    M(w, 0x24) = SomeTick(rng);
    M(w, 0x28) = SomeEnd(rng);
    const float end = rng() % 3 ? 1.0f : Uni(rng, 0.0f, 2.0f);
    M(w, 0x30) = Fl(end);
    M(w, 0x2c) = SomeProgress(rng, end);
    M(w, 0x34) = rng() % 7;
    M(w, 0x38) = rng();
    const float weights[] = {0.0f, 0.001f, std::nextafter(0.001f, 1.0f), 1.0f};
    M(w, 0x3c) = rng() % 5 ? Fl(weights[rng() % 4]) : Fl(Uni(rng, 0.0f, 1.0f));
    M(w, 0x40) = rng() % 4 ? P(&F(kBlend)) : 0;
    M(w, 0x44) = SomeBool(rng);
    const uint32_t loops[] = {uint32_t(-1), 0, 1, 1, 2, 5, rng()};
    M(w, 0x48) = loops[rng() % 7];
    M(w, 0x4c) = rng() % 3 ? Fl(1.0f) : Fl(Uni(rng, -2.0f, 2.0f));
    M(w, 0x50) = Fl(Uni(rng, -10.0f, 10.0f));
    for (unsigned off = 0x54; off < 0x70; off += 4) M(w, off) = Fl(Uni(rng, -10.0f, 10.0f));
    M(w, 0x70) = rng() % 3 ? P(&F(kObj70)) : 0;
    for (unsigned off = 0x74; off < 0xac; off += 4) M(w, off) = Fl(Uni(rng, -10.0f, 10.0f));
    M(w, 0xac) = SomeTick(rng);
    M(w, 0xb0) = (rng() & ~0xffffu) | rng() % 2 | (rng() % 2) << 8; // started, synced
    M(w, 0xb4) = SomeEnd(rng);
    M(w, 0xb8) = rng() % 3 ? Fl(Uni(rng, -50.0f, 50.0f)) : kNoFadeOut;
    M(w, 0xbc) = SomeBool(rng);
    M(w, 0xc0) = Fl(Uni(rng, -50.0f, 50.0f));
    M(w, 0xc4) = SomeBool(rng);
    const uint32_t fades[] = {Fl(0.0f), Fl(-1.0f), kNoFadeOut, 0x7fc00000, Fl(Uni(rng, 0.5f, 50.0f)),
                              Fl(Uni(rng, 0.5f, 50.0f))};
    w.fadeOut = fades[rng() % 6];
    w.fadeOutStart = Fl(Uni(rng, -50.0f, 300.0f));
    w.animLength = rng() % 4 ? Fl(Uni(rng, 0.5f, 10.0f)) : Fl(0.0f);
    w.pathLength = rng() % 4 ? Fl(Uni(rng, 0.5f, 10.0f)) : Fl(0.0f);
    w.speed = Fl(Uni(rng, -0.2f, 0.2f));
    w.integral = Fl(Uni(rng, -100.0f, 100.0f));
    w.loco = rng() % 3, w.path = rng() % 4, w.speedBlend = rng() % 2, w.find = rng() % 3, w.found = rng() % 4;
    for (unsigned i = 0; i < kScript; ++i) {
        switch (rng() % 4) {
        case 0: w.script[i] = rng(); break;
        case 1: w.script[i] = rng() % 5; break;
        case 2: w.script[i] = rng() % 2; break;
        default: w.script[i] = Fl(Uni(rng, -100.0f, 100.0f)); break;
        }
        // narrowing: no signalling NaN (a float the stream gives goes through the x87 on its way to the member)
        const uint32_t s = w.script[i];
        if ((s & 0x7f800000) == 0x7f800000 && (s & 0x7fffff) && !(s & 0x400000)) w.script[i] |= 0x400000;
    }
    for (uint32_t &t : w.transform) t = Fl(Uni(rng, -10.0f, 10.0f));
    return w;
}

// Whether Update can reach the sync (a blend fading out, not yet synced).
inline bool CanSync(const World &w)
{
    const float out = AsFloat(w.fadeOut);
    return M(w, 0x40) && !(M(w, 0xb0) >> 8 & 0xff) && out > 0.0f && w.fadeOut != kNoFadeOut;
}
// Narrowing for the updates (Update, UpdateEvents, SetState's notify): where the sync can run, the start tick is one of
// [0, 300] (now is one of [0, 400]: the queue's ticks), so the time the wrap loops walk stays small; and with no length
// to wrap into, the animation time is 0 (ORIGINAL-BUG in Update: a time out of [0, 0] never wraps, the loop never ends).
inline void SyncSafe(World &w, std::mt19937 &rng)
{
    if (!CanSync(w)) return;
    M(w, 0x24) = rng() % 300;
    const bool noLength = M(w, 0x1c) ? !(AsFloat(w.animLength) > 0.0f)
                                     : !(w.loco && w.path && AsFloat(w.pathLength) > 0.0f);
    if (noLength) M(w, 0xc0) = 0;
}

inline World gWorld;
inline uint32_t gScript[kScript];
inline unsigned gPos = 0;

inline uint32_t Pop(svcfx::Obj *, uint32_t *a)
{
    const uint32_t v = gScript[gPos < kScript ? gPos++ : kScript - 1];
    Ev(evPop), Ev(v);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), &v, 4);
    return 1;
}
inline uint32_t MakeBlend(svcfx::Obj *, uint32_t *a)
{
    ++F(kBlend2Unk).refs;
    PutP(reinterpret_cast<void *>(uintptr_t(a[2])), &F(kBlend2));
    return 1;
}
inline uint32_t FindHandler(svcfx::Obj *, uint32_t *a)
{
    if (!gWorld.find) return 0;
    PutP(reinterpret_cast<void *>(uintptr_t(a[1])), &F(kEvHUnk).id);
    return 1;
}

// The fakes of a world (after StartSide).
inline void BuildFakes(const World &w)
{
    struct Finish {
        ~Finish()
        {
            for (unsigned i = 0; i < svcfx::kFakes; ++i) Unanswer(F(i), std::make_integer_sequence<unsigned, svcfx::kSlots>());
        }
    } finish;
    // the counted objects: AddRef and Release logged, counting
    for (unsigned c : {kBlendUnk, kBlend2Unk, kLoco, kAnimRes, kSource, kHandler, kAlt, kObj70, kObjAlt, kEvHUnk, kAnimUnk})
        F(c).Set(1, ""), F(c).Set(2, "");
    for (unsigned s : {8u, 9u, 12u}) F(kIn).Set(s, "x", 0u, &Pop), F(kOut).Set(s, "d");
    F(kFramework).Set(3, "ddp", 0u, &MakeBlend);
    Vbt(kBlend, {int(kBlendUnk)});
    F(kBlend).Set(0, "p", 1u), F(kBlend).Set(1, "p", 1u);
    F(kBlend).table[13] = Code(&FloatOf<13, 0>), F(kBlend).table[16] = Code(&FloatOf<16, 1>);
    F(kBlend).value[0] = w.fadeOutStart, F(kBlend).value[1] = w.fadeOut;
    Vbt(kBlend2, {int(kBlend2Unk)});
    F(kBlend2).Set(0, "p", 1u);
    F(kSpeed).table[24] = Code(&FloatOf2<24, 0>), F(kSpeed).value[0] = w.integral;
    Vbt(kLoco, {-1});
    F(kLoco).Set(18, "", 0u, &Value<0>), F(kLoco).Set(25, "", 0u, &Value<2>);
    F(kLoco).table[24] = Code(&FloatOf<24, 1>);
    F(kLoco).value[0] = w.path ? P(&F(kPath)) : 0, F(kLoco).value[1] = w.speed;
    F(kLoco).value[2] = w.speedBlend ? P(&F(kSpeed)) : 0;
    F(kPath).table[22] = Code(&FloatOf<22, 0>), F(kPath).value[0] = w.pathLength;
    Vbt(kAnimRes, {-1});
    F(kAnimRes).table[36] = Code(&FloatOf<36, 0>), F(kAnimRes).value[0] = w.animLength;
    Vbt(kSource, {-1}), Vbt(kHandler, {-1}), Vbt(kAlt, {-1});
    F(kNode).Set(59, "dxd", 0u, &FindHandler);
    Vbt(kEvHUnk, {-1, int(kEvHFace)});
    F(kEvHFace).Set(3, "p", 0u, &Value<0>), F(kEvHFace).value[0] = w.found ? P(&F(kAnim)) : 0;
    Vbt(kAnim, {int(kAnimUnk)});
    F(kAnim).Set(0, "d");
}

// The base layout's vbptr tables (+4: unknown +0xcc, face +0xd4; +0xd8: unknown at -0xc).
inline int32_t gVbt0[3] = {-4, 0xc8, 0xd0};
inline int32_t gFaceVbt[2] = {-4, -0xc};
using Ctor = void *(__fastcall *)(void *, void *, uint32_t);

inline uint8_t *LayObject(const World &w, Ctor ctor, bool members = true)
{
    uint8_t *const obj = static_cast<uint8_t *>(Block(kObjBytes));
    std::mt19937 fill(w.fill);
    for (uint32_t i = 0; i < kObjBytes; i += 4) Put(obj + i, normwords::Drawn(fill()));
    PutP(obj + 4, gVbt0);
    ctor(obj, nullptr, 0);
    Put(obj + 0xc8, 0), Put(obj + 0xd0, 0);
    PutP(obj + 0xd8, gFaceVbt);
    if (members)
        for (unsigned off = 0x08; off < 0xc8; off += 4) Put(obj + off, normwords::Drawn(M(w, off)));
    return obj;
}

alignas(16) inline uint32_t gOut[2];

inline uint8_t *StartWorld(const World &w, Ctor ctor, bool members = true)
{
    StartSide();
    gWorld = w;
    BuildFakes(w);
    chofx::DrawnFakes();
    std::memcpy(gScript, w.script, sizeof(gScript));
    gPos = 0;
    svcfx::AddRange(gOut, sizeof(gOut), kOutTag);
    gOut[0] = gOut[1] = 0x5e5e5e5e;
    uint8_t *const obj = LayObject(w, ctor, members);
    std::memcpy(Block(sizeof(w.transform)), w.transform, sizeof(w.transform));
    return obj;
}

// The locomotion view's query (cChoreoRequestLoco::QueryInterface's answer for 0xdc1d0085) on the object's unknown.
inline void *gUnkTable[3];
inline void *gSavedUnk = nullptr;
inline bool __fastcall LocoQuery(void *self, void *, uint32_t iid, void **out)
{
    Ev(evQuery), Ev(SideWord(P(self))), Ev(iid);
    if (iid != kIidLoco || !gWorld.loco) return false;
    ++F(kLoco).refs;
    *out = &F(kLoco);
    return true;
}
inline void SwapQuery(uint8_t *obj)
{
    std::memcpy(&gSavedUnk, obj + 0xcc, 4);
    std::memcpy(gUnkTable, gSavedUnk, sizeof(gUnkTable));
    gUnkTable[0] = Code(&LocoQuery);
    PutP(obj + 0xcc, gUnkTable);
}
inline void Unswap(uint8_t *obj)
{
    void *now;
    std::memcpy(&now, obj + 0xcc, 4);
    if (now == gUnkTable) PutP(obj + 0xcc, gSavedUnk);
}

// What a call left: the object (our tables as the image's), every fake's count and words, the out word, the calls.
inline void Outcome(Blob &b, const uint8_t *obj)
{
    for (size_t i = 0; i < kObjBytes; i += 4) {
        uint32_t w;
        std::memcpy(&w, obj + i, 4);
        b.push_back(SideWord(VTFACES_MAP(CHORQ_TABLES, w, w)));
    }
    for (unsigned i = 0; i < svcfx::kFakes; ++i) {
        b.push_back(uint32_t(F(i).refs));
        for (uint32_t v : F(i).value) b.push_back(SideWord(v));
    }
    b.push_back(svcfx::NormOut(gOut[0]));
    b.push_back(gPos);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
}

// ---- the operations ----
enum Args : unsigned {
    aNone, aNow, aDelta, aTick, aState, aNode, aSource, aAnimation, aHandler, aFloat, aBool, aTransform, aTransformObj,
    aIn, aOut, aQuery, aFlags, aWord, aLoops, aBlend,
};
struct Op {
    const char *name;
    uint32_t rva; // the image's body (0: reached through the tables only)
    void *ours;   // our adapter
    char place;   // 'm' the object (its primary table), 'u' its cIGZUnknown, 'f' its cIChoreoRequest face
    int slot;     // in that place's table
    unsigned nargs;
    Args args;
    char ret; // 'v' none, 'd' a word, 'b' a bool (al), 'p' a pointer, 'f' a float (st0)
};

inline uint8_t *Place(uint8_t *obj, char place)
{
    switch (place) {
    case 'm': return obj;
    case 'u': return obj + cChoreoRequest::kUnknown;
    case 'f': return obj + cChoreoRequest::kFace;
    }
    std::abort();
}

inline uint32_t Pick(std::mt19937 &rng, std::initializer_list<uint32_t> words) { return words.begin()[rng() % words.size()]; }

inline void DrawArgs(const Op &op, std::mt19937 &rng, uint32_t *a)
{
    a[0] = a[1] = a[2] = 0;
    switch (op.args) {
    case aNone: break;
    case aNow: a[0] = rng() % 400; break;
    case aDelta: a[0] = rng() % 3 ? uint32_t(int32_t(rng() % 41) - 20) : rng(); break;
    case aTick: a[0] = rng() % 4 == 0 ? kNoTick : rng() % 3 ? rng() % 400 : rng(); break;
    case aState:
        a[0] = rng() % 400;
        a[1] = rng() % 6 ? rng() % 4 : rng() % 2 ? 4 : uint32_t(-1);
        a[2] = SomeBool(rng);
        break;
    case aNode: a[0] = Pick(rng, {P(&F(kNode)), P(&F(kAlt)), 0}); break;
    case aSource: a[0] = Pick(rng, {P(&F(kSource)), P(&F(kAlt)), 0}); break;
    case aAnimation: a[0] = Pick(rng, {P(&F(kAnimRes)), P(&F(kAlt)), 0}); break;
    case aHandler: a[0] = Pick(rng, {P(&F(kHandler)), P(&F(kAlt)), 0}); break;
    case aFloat: a[0] = rng() % 8 ? Fl(Uni(rng, -10.0f, 10.0f)) : Pick(rng, {0, Fl(1.0f), 0x7fc00000, Fl(-0.0f)}); break;
    case aBool: a[0] = SomeBool(rng); break;
    case aTransform: break; // the side's transform block, at the call
    case aTransformObj: a[1] = Pick(rng, {P(&F(kObj70)), P(&F(kObjAlt)), 0}); break;
    case aIn: a[0] = P(&F(kIn)); break;
    case aOut: a[0] = P(&F(kOut)); break;
    case aQuery: a[0] = Pick(rng, {1, kIid, kIidLoco, rng()}), a[1] = rng() % 6 ? P(gOut) : 0; break;
    case aFlags: a[0] = Pick(rng, {0, 1, 3}); break;
    case aWord: a[0] = rng() % 2 ? rng() : rng() % 8; break;
    case aLoops: a[0] = Pick(rng, {uint32_t(-1), 0, 1, 2, 7, rng()}); break;
    case aBlend: a[0] = Pick(rng, {P(&F(kBlend)), P(&F(kBlend2)), 0}); break;
    }
}

inline uint32_t Result(char ret, uint32_t r)
{
    switch (ret) {
    case 'v': return 0;
    case 'b': return r & 0xff;
    case 'p': return svcfx::Norm(r);
    }
    return r;
}
inline uint32_t CallOp(void *fn, void *self, unsigned n, const uint32_t *a, char ret)
{
    if (ret != 'f') return CallAt(fn, self, n, a);
    if (n) std::abort(); // a test bug: no float getter takes arguments
    return Fl(reinterpret_cast<float(__fastcall *)(void *, void *)>(fn)(self, nullptr));
}

inline void NoTweak(World &, uint32_t *, std::mt19937 &) {}

// One op over the seeds: `slots` through the object's tables (else the bodies direct); `tweak(w, a, rng)` narrows the
// world; `classify(w, a, paths)` hits the paths the world takes.
template <size_t N, class Tweak, class Classify>
void RunReq(difftest::Context &ctx, const char *test, const Op &op, bool slots, const char *const (&names)[N],
            Tweak &&tweak, Classify &&classify, unsigned wanted = 40, uint32_t seeds = 1500)
{
    Scope scope;
    Stands stands;
    Paths<N> paths{names};
    const Ctor ctors[2] = {ctx.Original<Ctor>(0x9d5e80),
                           reinterpret_cast<Ctor>(const_cast<uint8_t *>(&AN_cChoreoRequest_Constructor))};
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        std::mt19937 rng(seed);
        World w = DrawWorld(rng);
        uint32_t a[3];
        DrawArgs(op, rng, a);
        tweak(w, a, rng);
        classify(w, a, paths);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            uint8_t *const obj = StartWorld(w, ctors[side]);
            if (op.place == 'f') SwapQuery(obj);
            void *const self = Place(obj, op.place);
            uint32_t args[3] = {a[0], a[1], a[2]};
            if (op.args == aTransform || op.args == aTransformObj) args[0] = P(gBlocks[1]);
            void *const fn = slots ? vtfaces::SlotOf(self, unsigned(op.slot)) : side ? op.ours : ctx.Original<void *>(op.rva);
            Blob &b = outcome[side];
            uint32_t r = 0;
            b.push_back(uint32_t(Ended([&] { r = CallOp(fn, self, op.nargs, args, op.ret); })));
            Unswap(obj);
            b.push_back(Result(op.ret, r));
            Outcome(b, obj);
            EndSide(b);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], test, seed)) return;
    }
    paths.Check(ctx, test, wanted);
}

// The constructor over the seeds (flag 0 on a laid vbptr: the base is only ever a base part, its subclasses place the
// virtual bases further on), on the base layout and a moved one: the words it leaves.
inline void TestConstructor(difftest::Context &ctx, const char *test)
{
    Scope scope;
    const Ctor ctors[2] = {ctx.Original<Ctor>(0x9d5e80),
                           reinterpret_cast<Ctor>(const_cast<uint8_t *>(&AN_cChoreoRequest_Constructor))};
    static int32_t layouts[2][3] = {{-4, 0xc8, 0xd0}, {-4, 0xe0, 0xe8}};
    static const char *const names[] = {"base layout", "moved"};
    Paths<2> paths{names};
    constexpr uint32_t kBytes = 0xf0;
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t fill = rng();
        const unsigned layout = rng() % 2;
        paths.Hit(layout);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            uint8_t *const obj = static_cast<uint8_t *>(Block(kBytes));
            std::mt19937 f(fill);
            for (uint32_t i = 0; i < kBytes; i += 4) Put(obj + i, normwords::Drawn(f()));
            PutP(obj + 4, layouts[layout]);
            Blob &b = outcome[side];
            uint32_t r = 0;
            b.push_back(uint32_t(Ended([&] { r = P(ctors[side](obj, nullptr, 0)); })));
            b.push_back(Norm(r));
            for (size_t i = 0; i < kBytes; i += 4) {
                uint32_t w;
                std::memcpy(&w, obj + i, 4);
                b.push_back(SideWord(VTFACES_MAP(CHORQ_TABLES, w, w)));
            }
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], test, seed)) return;
    }
    paths.Check(ctx, test, 40);
}

// cChoreoRequest's slots as a subclass inherits them: its cIGZUnknown's AddRef and Release and every non-pure slot of
// its cIChoreoRequest face. A subclass reaches them through its own faces, so each is a vtordisp thunk on that
// subclass (its adjustor the distance from the subclass's face to the base's); a subclass's Slots test calls the ones
// it does not override through both sides' tables (InheritedSlots below).
inline const Op kInherited[] = {
    {"AddRef", 0, nullptr, 'u', 1, 0, aNone, 'd'},
    {"Release", 0, nullptr, 'u', 2, 0, aNone, 'd'},
    {"UpdateEvents", 0, nullptr, 'f', 3, 1, aNow, 'v'},
    {"ShiftTimes", 0, nullptr, 'f', 4, 1, aDelta, 'v'},
    {"SetNode", 0, nullptr, 'f', 5, 1, aNode, 'v'},
    {"Cancel", 0, nullptr, 'f', 6, 0, aNone, 'v'},
    {"SetState", 0, nullptr, 'f', 7, 3, aState, 'v'},
    {"SetSource", 0, nullptr, 'f', 8, 1, aSource, 'v'},
    {"SetAnimation", 0, nullptr, 'f', 9, 1, aAnimation, 'v'},
    {"SetStartTick", 0, nullptr, 'f', 10, 1, aTick, 'v'},
    {"SetProgress", 0, nullptr, 'f', 11, 1, aFloat, 'v'},
    {"SetProgressEnd", 0, nullptr, 'f', 12, 1, aFloat, 'v'},
    {"SetEndMode", 0, nullptr, 'f', 13, 1, aWord, 'v'},
    {"SetWord38", 0, nullptr, 'f', 14, 1, aWord, 'v'},
    {"SetWeight", 0, nullptr, 'f', 15, 1, aFloat, 'v'},
    {"SetBlend", 0, nullptr, 'f', 16, 1, aBlend, 'v'},
    {"SetMirrored", 0, nullptr, 'f', 17, 1, aBool, 'v'},
    {"SetLoopCount", 0, nullptr, 'f', 18, 1, aLoops, 'v'},
    {"SetRate", 0, nullptr, 'f', 19, 1, aFloat, 'v'},
    {"SetFloat50", 0, nullptr, 'f', 20, 1, aFloat, 'v'},
    {"SetTransform54", 0, nullptr, 'f', 21, 2, aTransformObj, 'v'},
    {"SetTransform74", 0, nullptr, 'f', 22, 1, aTransform, 'v'},
    {"SetTransform90", 0, nullptr, 'f', 23, 1, aTransform, 'v'},
    {"SetEventHandler", 0, nullptr, 'f', 24, 1, aHandler, 'v'},
    {"SetFlagBC", 0, nullptr, 'f', 25, 1, aBool, 'v'},
    {"SetAnimTime", 0, nullptr, 'f', 26, 1, aFloat, 'v'},
    {"Node", 0, nullptr, 'f', 28, 0, aNone, 'p'},
    {"IsCancelled", 0, nullptr, 'f', 29, 0, aNone, 'b'},
    {"State", 0, nullptr, 'f', 30, 0, aNone, 'd'},
    {"StateWasSet", 0, nullptr, 'f', 31, 0, aNone, 'b'},
    {"IsRunning", 0, nullptr, 'f', 32, 0, aNone, 'b'},
    {"Source", 0, nullptr, 'f', 33, 0, aNone, 'p'},
    {"Animation", 0, nullptr, 'f', 34, 0, aNone, 'p'},
    {"StartTick", 0, nullptr, 'f', 35, 0, aNone, 'd'},
    {"CurrentTick", 0, nullptr, 'f', 39, 0, aNone, 'd'},
    {"Progress", 0, nullptr, 'f', 40, 0, aNone, 'f'},
    {"ProgressEnd", 0, nullptr, 'f', 41, 0, aNone, 'f'},
    {"EndMode", 0, nullptr, 'f', 42, 0, aNone, 'd'},
    {"Word38", 0, nullptr, 'f', 43, 0, aNone, 'd'},
    {"Weight", 0, nullptr, 'f', 44, 0, aNone, 'f'},
    {"Blend", 0, nullptr, 'f', 45, 0, aNone, 'p'},
    {"IsMirrored", 0, nullptr, 'f', 46, 0, aNone, 'b'},
    {"LoopCount", 0, nullptr, 'f', 47, 0, aNone, 'd'},
    {"Repeats", 0, nullptr, 'f', 48, 0, aNone, 'b'},
    {"Rate", 0, nullptr, 'f', 49, 0, aNone, 'f'},
    {"Float50", 0, nullptr, 'f', 50, 0, aNone, 'f'},
    {"Transform54", 0, nullptr, 'f', 51, 0, aNone, 'p'},
    {"Object70", 0, nullptr, 'f', 52, 0, aNone, 'p'},
    {"Transform74", 0, nullptr, 'f', 53, 0, aNone, 'p'},
    {"Transform90", 0, nullptr, 'f', 54, 0, aNone, 'p'},
    {"EventHandler", 0, nullptr, 'f', 55, 0, aNone, 'p'},
    {"HasStarted", 0, nullptr, 'f', 56, 0, aNone, 'b'},
    {"IsSynced", 0, nullptr, 'f', 57, 0, aNone, 'b'},
    {"SyncTick", 0, nullptr, 'f', 58, 0, aNone, 'd'},
    {"SyncedStartTime", 0, nullptr, 'f', 59, 0, aNone, 'f'},
    {"IsDone", 0, nullptr, 'f', 60, 0, aNone, 'b'},
    {"FlagBC", 0, nullptr, 'f', 61, 0, aNone, 'b'},
    {"AnimTime", 0, nullptr, 'f', 62, 0, aNone, 'f'},
    {"EndTick", 0, nullptr, 'f', 63, 0, aNone, 'd'},
};

// Runs `run(op)` for each inherited slot the subclass leaves to cChoreoRequest: `overridden` lists the face slots it
// overrides (or tests on their own), skipped here.
template <class Run>
void InheritedSlots(std::initializer_list<int> overridden, Run &&run)
{
    for (const Op &op : kInherited) {
        bool skip = false;
        if (op.place == 'f')
            for (int s : overridden) skip = skip || s == op.slot;
        if (!skip) run(op);
    }
}

} // namespace chorq
