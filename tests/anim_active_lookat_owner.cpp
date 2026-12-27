// Differential tests for cActiveAnimLookAt's update with a request (src/sg/cActiveAnimLookAt.cpp, lane 261124b):
// UpdateWithOwner (primary slot 10, 0xa05480) and the search it starts with, FindChainIK (0xa04bc0). Fixture:
// tests/anim_ik_strategy_fx.h (anfx sides) with this file's own fakes; the framework getter (0x1ae18d and our
// GZCOM) stood in on both sides.
//
// The object is gBuf with a vbtable whose word 1 is drawn (not reached) and word 2 leads to kFace (the cIActiveAnim
// face); its primary table is gPrimary: slots 16 / 17 (SetupPositionTargets / SetupOrientationTarget, their own tests')
// log their argument, 20 / 21 (ChainRootJoint / ChainEndJoint) log theirs and answer drawn CRCs, 22 (EndJointName) a
// drawn short name, 23 (StrategyClassId) a drawn class; the other slots loggers. The held animations' vector (+0x24,
// cActiveAnim::Held) is laid in a side block (or empty) and grows through the allocator stand-in. The fakes, each from
// the real object it stands for:
//   kFace        the object's cIActiveAnim face (cActiveAnim): 12 Owner (none, or a fake: only read when the list hands
//                the face itself back), 13 OwnerList kList (cActiveAnim::OwnerList).
//   kList        the animation list: 14 the count, 5 element i (gElems: kElem0, kElem1 or the object's own face), 6 an
//                animation added (logged).
//   kElem0/1     the list's animations (cIActiveAnim faces): 12 Owner (a request or none); their vbptr word 1 leads to
//                kElemUnk.
//   kElemUnk     their cIGZUnknown: QueryInterface (cIActiveAnimIK iid, out) writes an IK animation, kIk0 or kIk1 in the
//                drawn order (counted on its unknown). It always writes: the image uses the answer unchecked (an animation
//                without a request of its own in the list is an IK animation) -- a narrowing of the inputs.
//   kIk0/1/New   IK animations (cActiveAnimIK's cIActiveAnimIK view): 2 SetChain logged, 8 Chain (kChain0, kChain1 or
//                kNewChain: never null, as cActiveAnimIK's own update makes them with a chain -- the image reads it
//                unchecked; a narrowing of the inputs); their vbptr (+4) word 1 leads to kIkUnk0/1/New, word 2 to
//                kIkFace0/1/New.
//   kIkFace0/1/New  their cIActiveAnim faces: 3 SetHold logged, 14 IsActive, 16 ChannelCount; vbptr word 1 their unknown.
//   kIkUnk0/1/New   their cIGZUnknown (counted: the held references and the queries).
//   kChain0/1    the list animations' chains (cIIKChain, src/sg/cIKChain.h): 35 GetNameCrc (drawn: the head's, the
//                neck's or another).
//   kFramework   the framework (cIGZCOM): 3 GetClassObject writes kIkNew, kNewChain, kNewTarget or the strategy (kStrategy
//                or null) by class (counted).
//   kNewChain    the new chain (cIIKChain): 7 SetOwner, 14-19 the name CRCs, 11 SetName7 (the text logged by the custom:
//                the sides' buffers differ), 20 SetRef, 21 AddTarget; 35 its name CRC (when an IK animation drives it).
//   kNewTarget   the new IK target (cIIKTarget, src/sg/cIKTarget.h): 8 SetFlag, 10 SetName3 / 12 SetName5 (the text logged).
//   kStrategy    the new IK strategy (cIIKStrategy, src/sg/cIKStrategy.h): its vbptr word 1 leads to kStrategyUnk, its
//                cIGZPersistSerializable2 (counted: the reference the update releases).
// The joint name (slot 22) is drawn from short names: the image builds the neck target's name in a string of its own
// whose growth this test does not follow (cActiveAnimLookAt's real answer, "neck", is short too).
#include "anim_ik_strategy_fx.h"
#include "rz/StaticGetters.h"
#include "sg/cActiveAnimLookAt.h"
#include "vtable_faces.h"

#include <algorithm>
#include <cstring>

#define ALKO_TABLES(X) X(AlkoVt, "??_7cActiveAnimLookAt@nGZSceneDBAnim@@6BcActiveAnimSkeletal@1@@", 0xe652d0)
VTFACES_TABLES(ALKO_TABLES);

namespace {

using namespace nGZSceneDBAnim;
using namespace anfx;

enum : unsigned {
    kFace = 0, kList = 1, kElem0 = 2, kElemUnk = 4, kIk0 = 5, kIkFace0 = 8, kIkUnk0 = 11, kChain0 = 14, kFramework = 16,
    kNewChain = 17, kNewTarget = 18, kStrategy = 19, kStrategyUnk = 20,
};
constexpr unsigned kIks = 3; // kIk0, kIk1, kIkNew (index 2)
static_assert(kStrategyUnk < svcfx::kFakes);

constexpr uint32_t kPrimaryTable = 0xe652d0;
constexpr uint32_t kBufTag = 0x0c000000, kHeldTag = 0x0d000000, kRefTag = 0x0e000000;
constexpr uint32_t evPrimary = 0xe1, evSetup = 0xe2, evFramework = 0xe3, evText = 0xe4, evJoint = 0xe5;
constexpr uint32_t kClsidActiveAnimIK = 0x3d558ff8, kClsidIKChain = 0x7d55b13e, kClsidIKTarget = 0xeb2a8e03;
constexpr uint32_t kClsidStrategyLookAt = 0x09f9e87e;
constexpr uint32_t kHeadChain = 0x833d8054, kNeckChain = 0x171b63b7;

alignas(16) uint8_t gBuf[cActiveAnimLookAt::kSize];
uint32_t gRef; // FindChainIK's out reference

bool gOwnTables;
void *Ours(void *adapter, uint32_t tableRva, unsigned slot)
{
    if (!gOwnTables) return adapter;
    if (tableRva != kPrimaryTable) std::abort(); // a test bug
    return static_cast<void *const *>(static_cast<const void *>(&VTF_AlkoVt))[slot];
}
template <class T> void *Code(T fn) { return reinterpret_cast<void *>(fn); }
uint32_t Get(const void *at)
{
    uint32_t w;
    std::memcpy(&w, at, 4);
    return w;
}

void FillBuffer(std::mt19937 &rng, uint8_t *p, size_t bytes)
{
    for (size_t i = 0; i < bytes; i += 4) Put(p + i, rng());
}

// ---- a scene, drawn once per seed and laid on each side ----
struct Scene {
    uint32_t fill;
    uint32_t faceOwner;          // the object's own Owner (0 or a fake)
    uint32_t count;              // the list's count
    unsigned elems[5];           // 0 / 1 kElem0 / 1, 2 the object's own face
    bool elemOwned[2];
    uint32_t qiPicks;            // bit n: the n-th query writes kIk1, else kIk0
    unsigned ikChain[kIks];      // 0 / 1 kChain0 / 1, 2 kNewChain
    uint32_t chainCrc[3];        // kChain0, kChain1, kNewChain: GetNameCrc
    int32_t channels[kIks];
    uint32_t active[kIks];
    uint32_t root[2], end[2];    // ChainRootJoint / ChainEndJoint's answers for the head / the neck (and others)
    unsigned name;               // EndJointName: an index into kNames
    uint32_t strategyClass;
    bool strategy;               // the framework makes a strategy (else writes null)
    unsigned heldCount, heldRoom;
    unsigned heldEntries[3];
    int failAt;
    uint32_t findCrc;            // FindChainIK's chain
    unsigned refStart;           // FindChainIK's reference at the start: 0 none, 1 / 2 kIk0 / kIk1 (counted)
};

constexpr uint32_t kCrcPool[] = {kHeadChain, kNeckChain, 0x33333333};
const char *const kNames[] = {"neck", "", "spine2", "head"};

uint32_t DrawCrc(std::mt19937 &rng) { return rng() % 8 == 0 ? rng() : kCrcPool[rng() % 3]; }

Scene DrawScene(std::mt19937 &rng)
{
    Scene s{};
    s.fill = rng();
    s.faceOwner = rng() % 3 == 0 ? 1u : 0u;
    s.count = rng() % 6;
    for (unsigned &e : s.elems) e = rng() % 7 == 0 ? 2u : rng() % 2;
    for (bool &o : s.elemOwned) o = rng() % 3 == 0;
    s.qiPicks = rng();
    for (unsigned &c : s.ikChain) c = rng() % 3;
    for (uint32_t &c : s.chainCrc) c = DrawCrc(rng);
    for (int32_t &c : s.channels) c = rng() % 5 == 0 ? int32_t(rng() % 2) - 1 : int32_t(1 + rng() % 3);
    for (uint32_t &a : s.active) a = rng() % 4;
    for (uint32_t &r : s.root) r = rng() % 4 == 0 ? 0u : rng();
    for (uint32_t &e : s.end) e = rng() % 4 == 0 ? 0u : rng();
    s.name = rng() % std::size(kNames);
    s.strategyClass = rng() % 3 == 0 ? rng() | 1u : kClsidStrategyLookAt;
    s.strategy = rng() % 5 != 0;
    s.heldCount = rng() % 4, s.heldRoom = rng() % 4;
    for (unsigned &h : s.heldEntries) h = rng() % kIks;
    s.failAt = rng() % 8 == 0 ? int(1 + rng() % 3) : 0;
    s.findCrc = DrawCrc(rng);
    s.refStart = rng() % 3;
    return s;
}

const Scene *gScene;

// ---- what each side saw (the paths, from the original side's handlers) ----
enum Seen : unsigned {
    kSeenHeadFound, kSeenHeadMade, kSeenNeckFound, kSeenNeckMade, kSeenOwned, kSeenSelf, kSeenNoChannels,
    kSeenOtherName, kSeenNoStrategy, kSeenGrown, kSeenThrown, kSeenEmptyName, kSeenCount
};
uint32_t gSeen;
bool gMade;
unsigned gQueries, gHolds;
void See(Seen s) { gSeen |= 1u << s; }

// ---- the handlers ----
void *gPrimary[24];
template <unsigned S> void __fastcall RecordPrimary(void *self, void *) { Ev(evPrimary), Ev(S), Ev(Norm(P(self))); }
template <size_t... S> void FillPrimary(std::index_sequence<S...>) { ((gPrimary[S] = Code(&RecordPrimary<unsigned(S)>)), ...); }
// The object's SetupPositionTargets / SetupOrientationTarget (slots 16 / 17, 0xa050e0 / 0xa05330: their own tests'):
// the IK animation they set up.
template <unsigned S> void __fastcall StandSetup(void *self, void *, void *ik)
{
    Ev(evSetup), Ev(S), Ev(Norm(P(self))), Ev(Norm(P(ik)));
}
// ChainRootJoint / ChainEndJoint (slots 20 / 21, 0xa04aa0 / 0xa04b80): the chain asked; a CRC (the head's or the
// neck's, else 0 as the real ones answer for other chains -- here drawn for either).
template <unsigned S> uint32_t __fastcall StandJoint(void *self, void *, uint32_t chain)
{
    Ev(evJoint), Ev(S), Ev(Norm(P(self))), Ev(chain);
    const uint32_t *answers = S == 20 ? gScene->root : gScene->end;
    return answers[chain == kNeckChain];
}
// EndJointName (slot 22, 0xa05a60): a short name ("neck" for the real one).
const char *__fastcall StandEndJointName(void *self, void *)
{
    Ev(evPrimary), Ev(22u), Ev(Norm(P(self)));
    if (!*kNames[gScene->name]) See(kSeenEmptyName);
    return kNames[gScene->name];
}
// StrategyClassId (slot 23, the image's shared 0x9eb4d0): the strategy's class.
uint32_t __fastcall StandStrategyClass(void *self, void *)
{
    Ev(evPrimary), Ev(23u), Ev(Norm(P(self)));
    return gScene->strategyClass;
}

void Write(uint32_t out, const void *what) { std::memcpy(reinterpret_cast<void *>(uintptr_t(out)), &what, 4); }

unsigned gElems[5];
uint32_t Element(svcfx::Obj *, uint32_t *a)
{
    if (a[0] >= 5) return 0;
    if (gElems[a[0]] == 2) {
        if (!gScene->faceOwner) See(kSeenSelf);
        return P(&F(kFace));
    }
    return P(&F(kElem0 + gElems[a[0]]));
}
uint32_t ElemOwner(svcfx::Obj *self, uint32_t *)
{
    if (!gScene->elemOwned[self - &F(kElem0)]) return 0;
    See(kSeenOwned);
    return P(&F(kList));
}
// The list animations' QueryInterface: the next IK animation in the drawn order (counted on its unknown).
uint32_t ElemQuery(svcfx::Obj *, uint32_t *a)
{
    const unsigned ik = gScene->qiPicks >> (gQueries++ & 31) & 1;
    ++F(kIkUnk0 + ik).refs;
    Write(a[1], &F(kIk0 + ik));
    return 1;
}
uint32_t IkChain(svcfx::Obj *self, uint32_t *)
{
    const unsigned c = gScene->ikChain[self - &F(kIk0)];
    return P(&F(c == 2 ? kNewChain : kChain0 + c));
}
uint32_t ChainCrc(svcfx::Obj *self, uint32_t *)
{
    const uint32_t crc = gScene->chainCrc[self == &F(kNewChain) ? 2 : self - &F(kChain0)];
    if (crc != kHeadChain && crc != kNeckChain) See(kSeenOtherName);
    return crc;
}
uint32_t Channels(svcfx::Obj *self, uint32_t *)
{
    const int32_t c = gScene->channels[self - &F(kIkFace0)];
    if (c <= 0) See(kSeenNoChannels);
    return uint32_t(c);
}
uint32_t SetHold(svcfx::Obj *, uint32_t *)
{
    if (gHolds++ == 0) See(gMade ? kSeenHeadMade : kSeenHeadFound);
    else See(gMade ? kSeenNeckMade : kSeenNeckFound);
    gMade = false;
    return 0;
}
// The framework's GetClassObject (cIGZCOM slot 3): the new IK animation, chain, target or strategy, counted.
uint32_t ClassObject(svcfx::Obj *, uint32_t *a)
{
    if (a[0] == kClsidActiveAnimIK) {
        gMade = true;
        ++F(kIkUnk0 + 2).refs;
        Write(a[2], &F(kIk0 + 2));
    } else if (a[0] == kClsidIKChain) {
        ++F(kNewChain).refs;
        Write(a[2], &F(kNewChain));
    } else if (a[0] == kClsidIKTarget) {
        ++F(kNewTarget).refs;
        Write(a[2], &F(kNewTarget));
    } else if (gScene->strategy) {
        ++F(kStrategyUnk).refs;
        Write(a[2], &F(kStrategy));
    } else {
        See(kSeenNoStrategy);
        Write(a[2], nullptr);
    }
    return 1;
}
// SetName3 / SetName5 / SetName7: the text (the sides build it in buffers of their own).
uint32_t Text(svcfx::Obj *, uint32_t *a)
{
    Ev(evText);
    for (const char *p = reinterpret_cast<const char *>(uintptr_t(a[0])); *p; ++p) Ev(uint8_t(*p));
    return 0;
}
uint32_t Logged(svcfx::Obj *, uint32_t *) { return 0; } // a slot 2 that is not Release (cIActiveAnimIK::SetChain)

void *__cdecl StandFramework()
{
    Ev(evFramework);
    return &F(kFramework);
}

int32_t gIkVbt[kIks][3];

void BuildFakes(const Scene &s)
{
    F(kFace).Set(12, "", s.faceOwner ? P(&F(kList)) : 0u);
    F(kFace).Set(13, "", P(&F(kList)));
    F(kList).Set(14, "", s.count);
    F(kList).Set(5, "d", 0u, &Element);
    F(kList).Set(6, "pd");
    for (unsigned i = 0; i < 5; ++i) gElems[i] = s.elems[i];
    for (unsigned e = 0; e < 2; ++e) {
        F(kElem0 + e).Set(12, "", 0u, &ElemOwner);
        fwfx::VirtualBaseFace(kElem0 + e, kElemUnk);
    }
    F(kElemUnk).Set(0, "dp", 0u, &ElemQuery);
    for (unsigned i = 0; i < kIks; ++i) {
        svcfx::Obj &ik = F(kIk0 + i);
        ik.Set(2, "p", 0u, &Logged);
        ik.Set(8, "", 0u, &IkChain);
        gIkVbt[i][0] = -4;
        gIkVbt[i][1] = int32_t(P(&F(kIkUnk0 + i)) - P(&ik.id));
        gIkVbt[i][2] = int32_t(P(&F(kIkFace0 + i)) - P(&ik.id));
        ik.id = P(gIkVbt[i]);
        svcfx::Obj &face = F(kIkFace0 + i);
        face.Set(3, "d", 0u, &SetHold);
        face.Set(14, "", s.active[i]);
        face.Set(16, "", 0u, &Channels);
        fwfx::VirtualBaseFace(kIkFace0 + i, kIkUnk0 + i);
    }
    for (unsigned c = 0; c < 2; ++c) F(kChain0 + c).Set(35, "", 0u, &ChainCrc);
    F(kFramework).Set(3, "ddp", 0u, &ClassObject);
    svcfx::Obj &chain = F(kNewChain);
    chain.Set(7, "p");
    for (unsigned k = 14; k <= 19; ++k) chain.Set(k, "d");
    chain.Set(11, "x", 0u, &Text); // the text logged by Text
    chain.Set(20, "p");
    chain.Set(21, "p");
    chain.Set(35, "", 0u, &ChainCrc);
    F(kNewTarget).Set(8, "d");
    F(kNewTarget).Set(10, "x", 0u, &Text); // the text logged by Text
    F(kNewTarget).Set(12, "x", 0u, &Text);
    fwfx::VirtualBaseFace(kStrategy, kStrategyUnk);
}

void LayScene(const Scene &s)
{
    std::mt19937 fill(s.fill);
    svcfx::AddRange(gBuf, sizeof(gBuf), kBufTag);
    FillBuffer(fill, gBuf, sizeof(gBuf));
    FillPrimary(std::make_index_sequence<24>());
    gPrimary[16] = Code(&StandSetup<16>);
    gPrimary[17] = Code(&StandSetup<17>);
    gPrimary[20] = Code(&StandJoint<20>);
    gPrimary[21] = Code(&StandJoint<21>);
    gPrimary[22] = Code(&StandEndJointName);
    gPrimary[23] = Code(&StandStrategyClass);
    PutP(gBuf, gPrimary);
    static int32_t vbt[3];
    vbt[0] = -4;
    vbt[1] = int32_t(fill() & 0xfff0);
    vbt[2] = int32_t(P(&F(kFace)) - P(gBuf + 4));
    PutP(gBuf + 4, vbt);
    // FindChainIK's reference: none, or an IK animation held (counted).
    svcfx::AddRange(&gRef, 4, kRefTag);
    gRef = s.refStart ? P(&F(kIk0 + s.refStart - 1)) : 0u;
    if (s.refStart) ++F(kIkUnk0 + s.refStart - 1).refs;
    // The held animations (cActiveAnim::Held, +0x24): counted cIActiveAnim faces in a block of their own, or none.
    uint8_t *const held = gBuf + 0x24;
    const unsigned cells = s.heldCount + s.heldRoom;
    if (!cells) {
        Put(held, 0), Put(held + 4, 0), Put(held + 8, 0);
        return;
    }
    auto *const block = static_cast<uint8_t *>(SideBlock(4 * cells, false));
    svcfx::AddRange(block, 4 * cells, kHeldTag);
    for (unsigned i = 0; i < cells; ++i) Put(block + 4 * i, i < s.heldCount ? P(&F(kIkFace0 + s.heldEntries[i])) : fill());
    PutP(held, block), PutP(held + 4, block + 4 * s.heldCount), PutP(held + 8, block + 4 * cells);
}

void StartScene(const Scene &s)
{
    StartSide();
    gScene = &s;
    gSeen = 0, gQueries = 0, gHolds = 0, gMade = false;
    BuildFakes(s);
    LayScene(s);
}

void Outcome(Blob &b)
{
    Words(b, gBuf, 0x24);
    Words(b, gBuf + 0x30, sizeof(gBuf) - 0x30);
    const uint8_t *const held = gBuf + 0x24;
    const uint32_t first = Get(held), last = Get(held + 4), end = Get(held + 8);
    b.push_back(Norm(first)), b.push_back((last - first) / 4), b.push_back((end - first) / 4);
    for (uint32_t at = first; at && at < last; at += 4) b.push_back(Norm(Get(reinterpret_cast<const void *>(uintptr_t(at)))));
    b.push_back(Norm(gRef));
    for (unsigned i = 0; i < svcfx::kFakes; ++i) b.push_back(uint32_t(F(i).refs));
    b.push_back(gQueries);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
}

void TestUpdateWithOwner(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *);
    const Fn fns[2] = {ctx.Original<Fn>(0xa05480),
                       reinterpret_cast<Fn>(Ours(Code(&cActiveAnimLookAtAdapters::UpdateWithOwner), kPrimaryTable, 10))};
    Scope scope;
    shape::StandIn framework{0x1ae18d, &GZCOM, &StandFramework};
    static const char *const names[] = {"the head's animation found", "the head's animation made",
                                        "the neck's animation found", "the neck's animation made",
                                        "an animation with a request skipped", "the object's own face skipped",
                                        "an animation without channels", "a chain of another name", "no strategy",
                                        "the held vector grown", "out of memory", "an empty joint name"};
    static_assert(std::size(names) == kSeenCount);
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        const Scene s = DrawScene(rng);
        Blob outcome[2];
        uint32_t seen = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartScene(s);
            gFailAt = s.failAt;
            Blob &b = outcome[side];
            const int how = Ended([&] { fns[side](gBuf); });
            b.push_back(uint32_t(how));
            if (side == 0) {
                if (gNews) See(kSeenGrown);
                if (how == 2) See(kSeenThrown);
                seen = gSeen;
            }
            Outcome(b);
            EndSide(b);
        }
        gScene = nullptr;
        for (unsigned i = 0; i < kSeenCount; ++i)
            if (seen >> i & 1) paths.Hit(i);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "update with owner", seed)) return;
    }
    paths.Check(ctx, "update with owner", 30);
}

void TestFindChainIK(difftest::Context &ctx)
{
    using Fn = bool(__thiscall *)(void *, uint32_t, uint32_t *);
    const Fn fns[2] = {ctx.Original<Fn>(0xa04bc0), reinterpret_cast<Fn>(Code(&cActiveAnimLookAtAdapters::FindChainIK))};
    Scope scope;
    static const char *const names[] = {"found", "not found", "an animation with a request skipped",
                                        "the object's own face skipped", "an animation without channels",
                                        "a chain of another name", "an empty list", "a reference held at the start"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed ^ 0x5eed0000u);
        const Scene s = DrawScene(rng);
        Blob outcome[2];
        uint32_t seen = 0;
        bool found = false;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartScene(s);
            Blob &b = outcome[side];
            uint8_t answer = 0;
            const int how = Ended([&] { answer = fns[side](gBuf, s.findCrc, &gRef); });
            b.push_back(uint32_t(how)), b.push_back(answer);
            if (side == 0) seen = gSeen, found = answer != 0;
            Outcome(b);
            EndSide(b);
        }
        gScene = nullptr;
        paths.Hit(found ? 0 : 1);
        if (seen >> kSeenOwned & 1) paths.Hit(2);
        if (seen >> kSeenSelf & 1) paths.Hit(3);
        if (seen >> kSeenNoChannels & 1) paths.Hit(4);
        if (seen >> kSeenOtherName & 1) paths.Hit(5);
        if (!s.count) paths.Hit(6);
        if (s.refStart) paths.Hit(7);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "find chain ik", seed)) return;
    }
    paths.Check(ctx, "find chain ik", 30);
}

} // namespace

DIFF_TEST(ActiveAnimLookAt_UpdateWithOwner, 0xa05480) { TestUpdateWithOwner(ctx); }

// Our side through our compiler's primary table (slot 10).
DIFF_TEST(ActiveAnimLookAt_OwnerSlots, 0xa05480)
{
    struct Own {
        Own() { gOwnTables = true; }
        ~Own() { gOwnTables = false; }
    } own;
    DiffTest_ActiveAnimLookAt_UpdateWithOwner(ctx);
}

DIFF_TEST(ActiveAnimLookAt_FindChainIK, 0xa04bc0) { TestFindChainIK(ctx); }
