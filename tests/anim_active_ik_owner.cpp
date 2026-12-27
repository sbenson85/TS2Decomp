// Differential tests for cActiveAnimIK's update with a request (src/sg/cActiveAnimIKUpdate.cpp, lane 261123s):
// UpdateWithOwner (primary slot 10, 0xa00b60). Fixture: tests/anim_ik_strategy_fx.h (anfx sides) with this file's own
// fakes; the framework getter (0x1ae18d and our GZCOM) stood in on both sides.
//
// The object is gBuf with a vbtable whose word 2 leads to kFace (the cIActiveAnim face); its primary table's slot 11
// (SetupChain) is a stand-in logging its four arguments, the other slots loggers. The held animations' vector (+0x24,
// cActiveAnim::Held) is laid in a side block (or empty) and grows through the allocator stand-in. The fakes, each from
// the real object it stands for:
//   kFace        cActiveAnim's cIActiveAnim face: 12 Owner answers kRequest (cActiveAnim::Owner), 13 OwnerList kList.
//   kRequest     the choreography request (cChoreoRequestAnim's primary view): 34 the resource (or null), 46 whether it
//                mirrors (a byte: the draw puts other bits above it); its vbptr (+4) word 1 leads to kRequestUnk.
//   kRequestUnk  its cIGZUnknown: QueryInterface (cIChoreoRequest iid, out) writes the request (counted) or nothing.
//   kResource    the animation resource (cIAnimResourceConst): 51 TargetCount, 20 GetTarget(i) (gTargets).
//   kTarget0/1   its targets (cIAnimTarget): 29 IsValidKind (a bool: bits above the low byte drawn too), 36 ChainsCount,
//                20 ChainsAt(j) (a resource chain).
//   kResChain0/1 the resource's IK chains (cIKChain's cIIKChain face, src/sg/cIKChain.h): 35-40 the six name CRCs (drawn
//                from a few, the head's among them, so names meet), 45 GetRef.
//   kList        the animation list: 14 the count, 5 element i (gElems: kElem0 or kElem1), 6 an animation added (logged).
//   kElem0/1     the list's animations (cIActiveAnim faces): 12 Owner (a request or none); their vbptr word 1 leads to
//                kElemUnk.
//   kElemUnk     their cIGZUnknown: QueryInterface (cIActiveAnimIK iid, out) writes an IK animation, kIk0 or kIk1 in the
//                drawn order (counted on its unknown). It always writes: the image uses the answer unchecked (an animation
//                without a request of its own in the list is an IK animation) -- a narrowing of the inputs.
//   kIk0/1/New   IK animations (cActiveAnimIK's cIActiveAnimIK view): 2 SetChain logged, 8 Chain (null, a resource chain or
//                kNewChain); their vbptr (+4) word 1 leads to kIkUnk0/1/New, word 2 to kIkFace0/1/New.
//   kIkFace0/1/New  their cIActiveAnim faces: 3 SetHold logged, 14 IsActive, 16 ChannelCount; vbptr word 1 their unknown.
//   kIkUnk0/1/New   their cIGZUnknown (counted: the held references and the queries).
//   kFramework   the framework (cIGZCOM): 3 GetClassObject writes kIkNew, kNewChain or kNewTarget by class (counted).
//   kNewChain    the new chain (cIIKChain): 7 SetOwner, 20 SetRef, 14-19 the names, 11 SetName7 (the text logged by the
//                custom: the sides' buffers differ), 21 AddTarget; 35 its name CRC (when an IK animation drives it).
//   kNewTarget   the head's new target (cIIKTarget): 8 SetFlag, 12 SetName5 (the text logged by the custom).
#include "anim_ik_strategy_fx.h"
#include "rz/StaticGetters.h"
#include "sg/cActiveAnimIK.h"
#include "vtable_faces.h"

#include <algorithm>
#include <cstring>

#define AIKO_TABLES(X) X(AikoVt, "??_7cActiveAnimIK@nGZSceneDBAnim@@6BcActiveAnimSkeletal@1@@", 0xe65094)
VTFACES_TABLES(AIKO_TABLES);

namespace {

using namespace nGZSceneDBAnim;
using namespace anfx;

enum : unsigned {
    kFace = 0, kRequest = 1, kRequestUnk = 2, kResource = 3, kTarget0 = 4, kResChain0 = 6, kList = 8, kElem0 = 9,
    kElemUnk = 11, kIk0 = 12, kIkFace0 = 15, kIkUnk0 = 18, kFramework = 21, kNewChain = 22, kNewTarget = 23,
};
constexpr unsigned kIks = 3; // kIk0, kIk1, kIkNew (index 2)
static_assert(kNewTarget + 1 == svcfx::kFakes);

constexpr uint32_t kBufTag = 0x0c000000, kHeldTag = 0x0d000000;
constexpr uint32_t evPrimary = 0xe1, evSetup = 0xe2, evFramework = 0xe3, evText = 0xe4;
constexpr uint32_t kClsidActiveAnimIK = 0x3d558ff8, kClsidIKChain = 0x7d55b13e, kHeadChain = 0x833d8054;

alignas(16) uint8_t gBuf[0x100];

bool gOwnTables;
void *Ours(void *adapter, uint32_t tableRva, unsigned slot)
{
    if (!gOwnTables) return adapter;
    if (tableRva != 0xe65094) std::abort(); // a test bug
    return static_cast<void *const *>(static_cast<const void *>(&VTF_AikoVt))[slot];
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
    bool resource;
    uint32_t targetCount;
    unsigned targets[3];         // GetTarget(i): 0 or 1
    uint32_t valid[2];           // IsValidKind (low byte the answer)
    uint32_t chainCount[2];
    unsigned chainsOf[2][2];     // ChainsAt(j): resource chain 0 or 1
    uint32_t crc[2][6];          // the resource chains' CRCs, slots 35-40
    uint32_t ref[2];             // their GetRef: 0 or a fake
    uint32_t newChainCrc;
    bool requestWrite, requestAnswer;
    uint32_t mirrors;            // slot 46's word (the low byte read)
    uint32_t count;              // the list's count
    unsigned elems[5];
    bool elemOwned[2];
    uint32_t qiPicks;            // bit n: the n-th query writes kIk1, else kIk0
    int ikChain[kIks];           // -1 null, 0 / 1 a resource chain, 2 kNewChain
    int32_t channels[kIks];
    uint32_t active[kIks];
    unsigned heldCount, heldRoom;
    unsigned heldEntries[3];
    int failAt;
};

constexpr uint32_t kCrcPool[] = {0x11111111, 0x22222222, kHeadChain, 0x33333333};

uint32_t DrawCrc(std::mt19937 &rng) { return rng() % 6 == 0 ? rng() : kCrcPool[rng() % 4]; }

Scene DrawScene(std::mt19937 &rng)
{
    Scene s{};
    s.fill = rng();
    s.resource = rng() % 12 != 0;
    s.targetCount = rng() % 12 == 0 ? 0 : 1 + rng() % 3;
    for (unsigned &t : s.targets) t = rng() % 2;
    for (uint32_t &v : s.valid) v = (rng() % 5 == 0 ? 0u : 1u) | (rng() % 3 == 0 ? (rng() & 0xff00) : 0u);
    for (uint32_t &c : s.chainCount) c = rng() % 3;
    for (auto &row : s.chainsOf)
        for (unsigned &c : row) c = rng() % 2;
    for (auto &row : s.crc)
        for (uint32_t &c : row) c = DrawCrc(rng);
    for (uint32_t &r : s.ref) r = rng() % 3 == 0 ? 0u : 1u + rng() % 2;
    s.newChainCrc = DrawCrc(rng);
    // A QueryInterface that answers writes its out pointer (cIGZUnknown's contract); a failing one may still write.
    s.requestAnswer = rng() % 8 != 0, s.requestWrite = s.requestAnswer || rng() % 2 == 0;
    s.mirrors = (rng() % 2) | (rng() % 3 == 0 ? (rng() & 0xff00) : 0u);
    s.count = rng() % 5;
    for (unsigned &e : s.elems) e = rng() % 2;
    for (bool &o : s.elemOwned) o = rng() % 3 == 0;
    s.qiPicks = rng();
    for (int &c : s.ikChain) c = rng() % 5 == 0 ? -1 : int(rng() % 3);
    for (int32_t &c : s.channels) c = rng() % 5 == 0 ? int32_t(rng() % 2) - 1 : int32_t(1 + rng() % 3);
    for (uint32_t &a : s.active) a = rng() % 4;
    s.heldCount = rng() % 4, s.heldRoom = rng() % 3;
    for (unsigned &h : s.heldEntries) h = rng() % kIks;
    s.failAt = rng() % 8 == 0 ? int(1 + rng() % 3) : 0;
    return s;
}

const Scene *gScene;

// ---- what each side saw (the paths, from the original side's handlers) ----
enum Seen : unsigned {
    kSeenNoResource, kSeenNoTargets, kSeenInvalid, kSeenFound, kSeenMade, kSeenFoundMirrored, kSeenMadeMirrored,
    kSeenHead, kSeenOwned, kSeenNoChain, kSeenNoChannels, kSeenNoRequest, kSeenGrown, kSeenThrown, kSeenCount
};
uint32_t gSeen;
bool gMade;
unsigned gQueries;
void See(Seen s) { gSeen |= 1u << s; }

// ---- the handlers ----
void *gPrimary[20];
template <unsigned S> void __fastcall RecordPrimary(void *self, void *) { Ev(evPrimary), Ev(S), Ev(Norm(P(self))); }
template <size_t... S> void FillPrimary(std::index_sequence<S...>) { ((gPrimary[S] = Code(&RecordPrimary<unsigned(S)>)), ...); }
// The object's SetupChain (primary slot 11; cActiveAnimIK::SetupChain, 0xa002c0, its own test's): the four arguments.
void __fastcall StandSetupChain(void *self, void *, void *request, void *target, void *chain, void *ik)
{
    Ev(evSetup), Ev(Norm(P(self))), Ev(Norm(P(request))), Ev(Norm(P(target))), Ev(Norm(P(chain))), Ev(Norm(P(ik)));
}

void Write(uint32_t out, const void *what) { std::memcpy(reinterpret_cast<void *>(uintptr_t(out)), &what, 4); }

// The request's cIGZUnknown::QueryInterface: the request itself (counted) or nothing.
uint32_t RequestQuery(svcfx::Obj *self, uint32_t *a)
{
    if (gScene->requestWrite) ++self->refs, Write(a[1], &F(kRequest));
    else See(kSeenNoRequest);
    return gScene->requestAnswer;
}
unsigned gTargets[3];
uint32_t Target(svcfx::Obj *, uint32_t *a) { return a[0] < 3 ? P(&F(kTarget0 + gTargets[a[0]])) : 0; }
uint32_t Valid(svcfx::Obj *self, uint32_t *)
{
    const uint32_t v = gScene->valid[self - &F(kTarget0)];
    if (!(v & 0xff)) See(kSeenInvalid);
    return v;
}
uint32_t ChainAt(svcfx::Obj *self, uint32_t *a)
{
    return a[0] < 2 ? P(&F(kResChain0 + gScene->chainsOf[self - &F(kTarget0)][a[0]])) : 0;
}
unsigned gElems[5];
uint32_t Element(svcfx::Obj *, uint32_t *a) { return a[0] < 5 ? P(&F(kElem0 + gElems[a[0]])) : 0; }
uint32_t ElemOwner(svcfx::Obj *self, uint32_t *)
{
    if (!gScene->elemOwned[self - &F(kElem0)]) return 0;
    See(kSeenOwned);
    return P(&F(kRequest));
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
    const int c = gScene->ikChain[self - &F(kIk0)];
    if (c < 0) return See(kSeenNoChain), 0;
    return P(&F(c == 2 ? kNewChain : kResChain0 + unsigned(c)));
}
uint32_t Channels(svcfx::Obj *self, uint32_t *)
{
    const int32_t c = gScene->channels[self - &F(kIkFace0)];
    if (c <= 0) See(kSeenNoChannels);
    return uint32_t(c);
}
uint32_t SetHold(svcfx::Obj *, uint32_t *)
{
    const bool mirrored = (gScene->mirrors & 0xff) != 0;
    if (gMade) See(mirrored ? kSeenMadeMirrored : kSeenMade);
    else See(mirrored ? kSeenFoundMirrored : kSeenFound);
    gMade = false;
    return 0;
}
// The framework's GetClassObject (cIGZCOM slot 3): the new IK animation, chain or target, counted.
uint32_t ClassObject(svcfx::Obj *, uint32_t *a)
{
    if (a[0] == kClsidActiveAnimIK) {
        gMade = true;
        ++F(kIkUnk0 + 2).refs;
        Write(a[2], &F(kIk0 + 2));
    } else if (a[0] == kClsidIKChain) {
        ++F(kNewChain).refs;
        Write(a[2], &F(kNewChain));
    } else {
        See(kSeenHead);
        ++F(kNewTarget).refs;
        Write(a[2], &F(kNewTarget));
    }
    return 1;
}
// SetName5 / SetName7: the text (the sides build it in buffers of their own).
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
    F(kFace).Set(12, "", P(&F(kRequest)));
    F(kFace).Set(13, "", P(&F(kList)));
    F(kRequest).Set(34, "", s.resource ? P(&F(kResource)) : 0u);
    F(kRequest).Set(46, "", s.mirrors);
    fwfx::VirtualBaseFace(kRequest, kRequestUnk);
    F(kRequestUnk).Set(0, "dp", 0u, &RequestQuery);
    F(kResource).Set(51, "", s.targetCount);
    F(kResource).Set(20, "d", 0u, &Target);
    for (unsigned i = 0; i < 3; ++i) gTargets[i] = s.targets[i];
    for (unsigned t = 0; t < 2; ++t) {
        svcfx::Obj &o = F(kTarget0 + t);
        o.Set(29, "", 0u, &Valid);
        o.Set(36, "", s.chainCount[t]);
        o.Set(20, "d", 0u, &ChainAt);
    }
    for (unsigned c = 0; c < 2; ++c) {
        svcfx::Obj &o = F(kResChain0 + c);
        for (unsigned k = 0; k < 6; ++k) o.Set(35 + k, "", s.crc[c][k]);
        o.Set(45, "", s.ref[c] ? P(&F(s.ref[c] == 1 ? kResource : kTarget0)) : 0u);
    }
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
    F(kFramework).Set(3, "ddp", 0u, &ClassObject);
    svcfx::Obj &chain = F(kNewChain);
    chain.Set(7, "p");
    chain.Set(20, "p");
    for (unsigned k = 14; k <= 19; ++k) chain.Set(k, "d");
    chain.Set(11, "x", 0u, &Text); // the text logged by Text
    chain.Set(21, "p");
    chain.Set(35, "", s.newChainCrc);
    F(kNewTarget).Set(8, "d");
    F(kNewTarget).Set(12, "x", 0u, &Text); // the text logged by Text
}

void LayScene(const Scene &s)
{
    std::mt19937 fill(s.fill);
    svcfx::AddRange(gBuf, sizeof(gBuf), kBufTag);
    FillBuffer(fill, gBuf, sizeof(gBuf));
    FillPrimary(std::make_index_sequence<20>());
    gPrimary[11] = Code(&StandSetupChain);
    PutP(gBuf, gPrimary);
    static int32_t vbt[3];
    vbt[0] = -4;
    vbt[1] = int32_t(fill() & 0xfff0);
    vbt[2] = int32_t(P(&F(kFace)) - P(gBuf + 4));
    PutP(gBuf + 4, vbt);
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
    gSeen = 0, gQueries = 0, gMade = false;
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
    for (unsigned i = 0; i < svcfx::kFakes; ++i) b.push_back(uint32_t(F(i).refs));
    b.push_back(gQueries);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
}

void TestUpdateWithOwner(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *);
    const Fn fns[2] = {ctx.Original<Fn>(0xa00b60),
                       reinterpret_cast<Fn>(Ours(Code(&cActiveAnimIKAdapters::UpdateWithOwner), 0xe65094, 10))};
    Scope scope;
    shape::StandIn framework{0x1ae18d, &GZCOM, &StandFramework};
    static const char *const names[] = {"no resource", "no targets", "a target not valid", "an animation found",
                                        "an animation made", "found, mirrored", "made, mirrored", "the head's chain",
                                        "an animation with a request skipped", "an animation without a chain",
                                        "an animation without channels", "no request view", "the held vector grown",
                                        "out of memory"};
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
                if (!s.resource) See(kSeenNoResource);
                else if (!s.targetCount) See(kSeenNoTargets);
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

} // namespace

DIFF_TEST(ActiveAnimIK_UpdateWithOwner, 0xa00b60) { TestUpdateWithOwner(ctx); }

// Our side through our compiler's primary table (slot 10).
DIFF_TEST(ActiveAnimIK_OwnerSlots, 0xa00b60)
{
    struct Own {
        Own() { gOwnTables = true; }
        ~Own() { gOwnTables = false; }
    } own;
    DiffTest_ActiveAnimIK_UpdateWithOwner(ctx);
}
