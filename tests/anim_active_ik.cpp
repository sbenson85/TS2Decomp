// Differential tests for cActiveAnimIK (src/sg/cActiveAnimIK.cpp, lane 261123n, row AN-IK). Fixture:
// tests/anim_ik_strategy_fx.h (anfx sides: operator new and the deletes recorded) with this file's own fakes.
//
// The object's constructor and destructors run on gBuf (or a malloc'd block for the deleting destructor) with the image's
// vbtable (most-derived) or a test vbtable (as a base: the virtual bases at the standard places or moved past the
// object); the base's constructor and destructor (cActiveAnimSkeletal 0x9f7ab0 / 0x9f7cb0), its QueryInterface 0x9f8580
// and cActiveAnim's ClearChannels 0xa28ef0 are stand-ins on both sides. The other bodies run on gBuf with a vbtable whose
// words 1 and 2 lead to fakes (the object's unknown and its cIActiveAnim face: what cActiveAnim answers through them,
// Owner and OwnerList, comes from the fakes) and whose words 3 and 4 are the static places; the primary table is a
// recorder (slots 10-15 log the object). Our side calls the hook rows' adapters; ActiveAnimIK_Slots runs the tests again
// through our compiler's own tables, and calls the slots the image folds with other classes' (the getters,
// SetSolvedJoints, Advance, UpdateOrder) against the image's table slots.
//
// The fakes, each from the real object it stands for:
//   kUnk       the object's cIGZUnknown (cActiveAnim's AddRef / Release, slots 1 / 2: counted).
//   kFace      the object's cIActiveAnim face: slot 12 Owner answers value[4] (cActiveAnim::Owner, +0x10), slot 13
//              OwnerList value[5] (cActiveAnim::OwnerList, +0xc).
//   kChainA/B  cIKChain's cIIKChain face (src/sg/cIKChain.h): AddRef / Release counted, slot 45 GetRef answers value[5],
//              the strategy (cIKChain::GetRef: the strategy member, uncounted).
//   kStrategy  the chain's strategy (cIIKStrategy, src/sg/cIKStrategy.h: cIKStrategy7DOF / cIKStrategyLookAt): slot 0
//              Solve(ik, target, pole) answers value[0], slot 1 AlignEnd(ik, rotation) value[1]; bools in al (the high
//              bits garbage: the callers read al).
//   kList      the owner list: slot 10 answers value[2], the skeleton (as tests/anim_ik_strategy_fx.h's kList).
//   kSkeleton  its vbptr word 1 leads to kExtension (fwfx::VirtualBaseFace; the strategies' SkeletonExtension).
//   kExtension cExtension::GetOwner (slot 18, 0x9e8850) answers value[2] (uncounted).
//   kRoot/kEnd the chain's joint nodes (cICompositionTreeNode): AddRef / Release counted.
//   kTarget..  the targets (an animation target proxy, class not known yet; SetupChain makes them): their vbptr (the
//              fake's id word, +4) word 1 leads to their cIGZUnknown (kTargetUnk + i: counted), word 2 to their face
//              (kTargetFace + i). Slot 0 (time, out) writes value[0..2] as the point at the time and answers value[7];
//              slot 1 (time, out) writes value[0..3] as the rotation and answers value[7] (read so by Solve 0xa00060 and
//              AlignEnd 0x9fff10, the only callers this lane has; the bool's high bits garbage).
//   kTargetFace+i  slot 28 the weight (a float in st0: value[0]'s bits), slot 29 the value for the channels (value[5]).
//   kChannelObj+i  the channels' +8 objects (cChannelUber's): slots 16 / 17 take the targets' values.
#include "anim_ik_strategy_fx.h"
#include "sg/cActiveAnimIK.h"
#include "sg/cIKChain.h"
#include "vtable_faces.h"

#include <cmath>
#include <cstring>
#include <initializer_list>

#define AIK_TABLES(X)                                                                                                      \
    X(AikVt, "??_7cActiveAnimIK@nGZSceneDBAnim@@6BcActiveAnimSkeletal@1@@", 0xe65094)                                     \
    X(AikVtUnknown, "??_7cActiveAnimIK@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe650d8)                                        \
    X(AikVtFace, "??_7cActiveAnimIK@nGZSceneDBAnim@@6BcIActiveAnim@1@@", 0xe650e8)                                         \
    X(AikVtIk, "??_7cActiveAnimIK@nGZSceneDBAnim@@6BcIActiveAnimIK@1@@", 0xe65138)                                         \
    X(AikVbt, "??_8cActiveAnimIK@nGZSceneDBAnim@@7BcActiveAnim@1@@", 0xe6517c)                                             \
    X(AikVbtFace, "??_8cActiveAnimIK@nGZSceneDBAnim@@7BcIActiveAnim@1@@", 0xe65190)                                        \
    X(AikVbtSkeletal, "??_8cActiveAnimIK@nGZSceneDBAnim@@7BcIActiveAnimSkeletal@1@@", 0xe65198)                            \
    X(AikVbtIk, "??_8cActiveAnimIK@nGZSceneDBAnim@@7B@", 0xe651a4)
VTFACES_TABLES(AIK_TABLES);

// The base's members the stand-ins replace on our side (cActiveAnimSkeletal's destructor and QueryInterface,
// cActiveAnim's ClearChannels: virtual members, named for the linker).
#pragma comment(linker, "/alternatename:_AIKFX_Skeletal_Destructor=??1cActiveAnimSkeletal@nGZSceneDBAnim@@UAE@XZ")
#pragma comment(linker, "/alternatename:_AIKFX_Skeletal_QueryInterface=?QueryInterface@cActiveAnimSkeletal@nGZSceneDBAnim@@UAE_NIPAPAX@Z")
#pragma comment(linker, "/alternatename:_AIKFX_ClearChannels=?ClearChannels@cActiveAnim@nGZSceneDBAnim@@UAEXE@Z")
extern "C" const uint8_t AIKFX_Skeletal_Destructor, AIKFX_Skeletal_QueryInterface, AIKFX_ClearChannels;

namespace {

using namespace nGZSceneDBAnim;
using namespace anfx;

enum : unsigned {
    kUnk = 0, kFace = 1, kChainA = 2, kChainB = 3, kStrategy = 4, kList = 5, kSkeleton = 6, kExtension = 7, kRoot = 8,
    kEnd = 9, kTarget = 10, kTargetUnk = 13, kTargetFace = 16, kChannelObj = 19, kSpare = 23,
};
constexpr unsigned kChannels = 4;
static_assert(kSpare + 1 == svcfx::kFakes);

constexpr uint32_t kPrimaryTable = 0xe65094, kUnknownTable = 0xe650d8, kFaceTable = 0xe650e8, kIkTable = 0xe65138;
constexpr uint32_t kBufTag = 0x0c000000, kObjTag = 0x0d000000, kRefsTag = 0x0e000000, kUberTag = 0x0f000000;
constexpr uint32_t kOutTag = 0x0b000000;
constexpr uint32_t evPrimary = 0xe1, evBaseCtor = 0xe2, evBaseDtor = 0xe3, evQuery = 0xe4, evClear = 0xe5, evWeight = 0xe6;
constexpr int32_t kNever = cActiveAnimIK::kNever;

alignas(16) uint8_t gBuf[0x100];

void MappedWords(Blob &blob, const void *at, size_t bytes)
{
    for (size_t i = 0; i + 4 <= bytes; i += 4) {
        uint32_t w;
        std::memcpy(&w, static_cast<const uint8_t *>(at) + i, 4);
        blob.push_back(VTFACES_MAP(AIK_TABLES, w, w));
    }
}

bool gOwnTables;
const void *OwnTable(uint32_t tableRva)
{
    switch (tableRva) {
    case kPrimaryTable: return &VTF_AikVt;
    case kUnknownTable: return &VTF_AikVtUnknown;
    case kFaceTable: return &VTF_AikVtFace;
    case kIkTable: return &VTF_AikVtIk;
    }
    std::abort(); // a test bug
}
void *OwnSlot(uint32_t tableRva, unsigned slot) { return static_cast<void *const *>(OwnTable(tableRva))[slot]; }
void *Ours(void *adapter, uint32_t tableRva, unsigned slot) { return gOwnTables ? OwnSlot(tableRva, slot) : adapter; }
template <class T> void *Code(T fn) { return reinterpret_cast<void *>(fn); }

void FillBuffer(std::mt19937 &rng, uint8_t *p, size_t bytes)
{
    for (size_t i = 0; i < bytes; i += 4) Put(p + i, rng());
}

// ---- the stand-ins (both sides) ----
uint32_t gQueryAnswer;
void *__fastcall StandBaseConstruct(void *self, void *, uint32_t flag)
{
    Ev(evBaseCtor), Ev(Norm(P(self))), Ev(flag);
    return self;
}
void __fastcall StandBaseDestruct(void *self, void *)
{
    // the deletes so far: the deleting destructor destructs before it deletes
    Ev(evBaseDtor), Ev(Norm(P(self))), Ev(gDeletes ? uint32_t(gDeletes->Count()) : 0xffffffffu);
}
// cActiveAnimSkeletal's QueryInterface (this its unknown): logged; answers gQueryAnswer's low bit.
bool __fastcall StandQuery(void *self, void *, uint32_t riid, void **ppv)
{
    Ev(evQuery), Ev(Norm(P(self))), Ev(riid), Ev(Norm(P(ppv)));
    return gQueryAnswer & 1;
}
// cActiveAnim's ClearChannels (this the cIActiveAnim face): logged with the solved joints as it sees them.
void __fastcall StandClear(void *face, void *, uint32_t release)
{
    // The object is gBuf (the face's place depends on the scene's vbtable, so it is not found from the face).
    uint32_t solved;
    std::memcpy(&solved, gBuf + 0x88, 4);
    Ev(evClear), Ev(Norm(P(face))), Ev(release & 0xff), Ev(solved);
}
struct Stands {
    shape::StandIn baseConstruct{0x9f7ab0, const_cast<uint8_t *>(&AN_cActiveAnimSkeletal_Constructor), &StandBaseConstruct};
    shape::StandIn baseDestruct{0x9f7cb0, const_cast<uint8_t *>(&AIKFX_Skeletal_Destructor), &StandBaseDestruct};
    shape::StandIn query{0x9f8580, const_cast<uint8_t *>(&AIKFX_Skeletal_QueryInterface), &StandQuery};
    shape::StandIn clear{0xa28ef0, const_cast<uint8_t *>(&AIKFX_ClearChannels), &StandClear};
};

// ---- the primary table: slots 10-15 log the object (the class's own virtuals, called through the object) ----
template <unsigned S> void __fastcall RecordPrimary(void *self, void *) { Ev(evPrimary), Ev(S), Ev(Norm(P(self))); }
void *gPrimary[16];
void FillPrimary()
{
    for (void *&slot : gPrimary) slot = nullptr;
    gPrimary[10] = Code(&RecordPrimary<10>);
    gPrimary[12] = Code(&RecordPrimary<12>);
    gPrimary[13] = Code(&RecordPrimary<13>);
    gPrimary[14] = Code(&RecordPrimary<14>);
    gPrimary[15] = Code(&RecordPrimary<15>);
}

// ---- the fakes' slots ----
uint32_t TargetPoint(svcfx::Obj *self, uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[1])), self->value, 12);
    return self->value[7];
}
uint32_t TargetRotation(svcfx::Obj *self, uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[1])), self->value, 16);
    return self->value[7];
}
float __fastcall Weight(svcfx::Obj *self, void *)
{
    Ev(evWeight), Ev(self->id);
    return Float(self->value[0]);
}
int32_t gTargetVbt[3][3];

// ---- a scene: the object's members and the world around it, drawn once per seed and laid on each side ----
struct Scene {
    uint32_t fill;
    int chain;                      // -1 null, 0 kChainA, 1 kChainB
    int target[3];                  // position, orientation, pole: -1 null, else the target fake's index
    bool root, end;
    int32_t solveTime, alignTime;
    int32_t count, solvedJoints;
    uint8_t flags[kChannels];
    uint32_t owner;                 // the face's Owner
    bool noList, noSkeleton, noOwner, noStrategy;
    uint32_t targetAnswer[3], weight[3], targetValue[3], point[3][4];
    uint32_t solveAnswer, alignAnswer;
};

int32_t DrawTime(std::mt19937 &rng) { return rng() % 5 == 0 ? kNever : int32_t(rng() % 7) - 3 + (rng() % 3 ? 0 : int32_t(rng())); }
uint32_t SomeBool(std::mt19937 &rng) { return (rng() & 0xffffff00u) | (rng() % 3 ? 1u + rng() % 0xff : 0u); }
uint32_t SomeWeight(std::mt19937 &rng)
{
    const uint32_t pick = rng() % 6;
    if (pick == 0) return Bits(SomeFloat(rng));
    if (pick == 1) return 0x7fc00000u | (rng() & 0x803fffffu); // a quiet NaN, either sign
    if (pick == 2) return rng() % 2 ? 0x80000000u : 0u;        // zero, either sign
    return rng() % 5 == 0 ? Bits(-float(rng() % 100) / 10.0f) : Bits(float(1 + rng() % 100) / 10.0f);
}

Scene DrawScene(std::mt19937 &rng)
{
    Scene s{};
    s.fill = rng();
    s.chain = rng() % 6 == 0 ? -1 : int(rng() % 2);
    for (int &t : s.target) t = rng() % 6 == 0 ? -1 : int(rng() % 3);
    s.root = rng() % 8 != 0, s.end = rng() % 8 != 0;
    s.solveTime = DrawTime(rng), s.alignTime = DrawTime(rng);
    s.count = int32_t(rng() % (kChannels + 1));
    s.solvedJoints = int32_t(rng() % (s.count + 1)); // what the strategies' SetupJoints sets: at most the channels
    for (uint8_t &f : s.flags) f = rng() % 2 ? uint8_t(rng()) : 0;
    s.owner = rng() % 2 ? rng() | 1 : 0;
    s.noList = rng() % 10 == 0, s.noSkeleton = rng() % 10 == 0, s.noOwner = rng() % 10 == 0;
    s.noStrategy = rng() % 10 == 0;
    for (int i = 0; i < 3; ++i) {
        s.targetAnswer[i] = rng() % 6 ? (rng() & 0xffffff00u) | (1u + rng() % 0xff) : rng() & 0xffffff00u;
        s.weight[i] = rng() % 5 ? Bits(float(1 + rng() % 100) / 10.0f) : SomeWeight(rng);
        s.targetValue[i] = rng();
        for (uint32_t &p : s.point[i]) p = rng() % 12 ? Bits(float(int32_t(rng() % 2001) - 1000) / 100.0f) : Bits(SomeFloat(rng));
    }
    s.solveAnswer = SomeBool(rng), s.alignAnswer = SomeBool(rng);
    return s;
}

void *TargetPtr(int t) { return t < 0 ? nullptr : &F(kTarget + unsigned(t)); }
void *ChainPtr(int c) { return c < 0 ? nullptr : &F(c ? kChainB : kChainA); }

// The channels: gRefs (the vector's Refs, cChannelUber pointers) to gUber blocks (+8 the object, +0xc the flag).
void *gRefs[kChannels];
alignas(16) uint8_t gUber[kChannels][0x10];

// The fakes of a scene (after StartSide).
void BuildFakes(const Scene &s)
{
    F(kFace).Set(12, "", 0u, &Answer<12>);
    F(kFace).Set(13, "", 0u, &Answer<13>);
    F(kFace).value[4] = s.owner;
    F(kFace).value[5] = s.noList ? 0 : P(&F(kList));
    for (unsigned c : {kChainA, kChainB}) {
        F(c).Set(45, "", 0u, &Answer<45>);
        F(c).value[5] = s.noStrategy ? 0 : P(&F(kStrategy));
    }
    F(kStrategy).Set(0, "ppp", 0u, &Answer<0>);
    F(kStrategy).Set(1, "pp", 0u, &Answer<1>);
    F(kStrategy).value[0] = s.solveAnswer, F(kStrategy).value[1] = s.alignAnswer;
    F(kList).Set(10, "", 0u, &Answer<10>);
    F(kList).value[2] = s.noSkeleton ? 0 : P(&F(kSkeleton));
    fwfx::VirtualBaseFace(kSkeleton, kExtension);
    F(kExtension).Set(18, "", 0u, &Answer<18>);
    F(kExtension).value[2] = s.noOwner ? 0 : P(&F(kSpare));
    for (unsigned i = 0; i < 3; ++i) {
        svcfx::Obj &t = F(kTarget + i);
        t.Set(0, "dp", 0u, &TargetPoint);
        t.Set(1, "dp", 0u, &TargetRotation);
        std::memcpy(t.value, s.point[i], 16);
        t.value[7] = s.targetAnswer[i];
        gTargetVbt[i][0] = -4;
        gTargetVbt[i][1] = int32_t(P(&F(kTargetUnk + i)) - P(&t.id));
        gTargetVbt[i][2] = int32_t(P(&F(kTargetFace + i)) - P(&t.id));
        t.id = P(gTargetVbt[i]);
        svcfx::Obj &face = F(kTargetFace + i);
        face.Set(28, "", 0u);
        face.table[28] = Code(&Weight);
        face.Set(29, "", 0u, &Answer<29>);
        face.value[0] = s.weight[i];
        face.value[5] = s.targetValue[i];
    }
    for (unsigned i = 0; i < kChannels; ++i) {
        F(kChannelObj + i).Set(16, "d", 0u);
        F(kChannelObj + i).Set(17, "d", 0u);
    }
}

// The object's words on gBuf (non-life tests): filled, then the members of the scene, the test vbtable and zero
// vtordisps (what our compiler's slots read).
int32_t gVbt[5];
void LayScene(const Scene &s)
{
    std::mt19937 fill(s.fill);
    svcfx::AddRange(gBuf, sizeof(gBuf), kBufTag);
    FillBuffer(fill, gBuf, sizeof(gBuf));
    FillPrimary();
    PutP(gBuf, gPrimary);
    gVbt[0] = -4;
    gVbt[1] = int32_t(P(&F(kUnk)) - P(gBuf + 4));
    gVbt[2] = int32_t(P(&F(kFace)) - P(gBuf + 4));
    gVbt[3] = 0x9c, gVbt[4] = 0xa4;
    PutP(gBuf + 4, gVbt);
    Put(gBuf + 0x8c, 0u), Put(gBuf + 0x94, 0u), Put(gBuf + 0xa4, 0u);
    svcfx::AddRange(gRefs, sizeof(gRefs), kRefsTag);
    svcfx::AddRange(gUber, sizeof(gUber), kUberTag);
    std::memset(gUber, 0, sizeof(gUber));
    FillBuffer(fill, &gUber[0][0], sizeof(gUber));
    for (unsigned i = 0; i < kChannels; ++i) {
        gRefs[i] = gUber[i];
        PutP(gUber[i] + 8, &F(kChannelObj + i));
        gUber[i][0xc] = s.flags[i];
    }
    PutP(gBuf + 0x14, gRefs), PutP(gBuf + 0x18, gRefs + s.count), PutP(gBuf + 0x1c, gRefs + kChannels);
    PutP(gBuf + 0x3c, ChainPtr(s.chain));
    for (int i = 0; i < 3; ++i) PutP(gBuf + 0x40 + 4 * i, TargetPtr(s.target[i]));
    PutP(gBuf + 0x4c, s.root ? &F(kRoot) : nullptr), PutP(gBuf + 0x50, s.end ? &F(kEnd) : nullptr);
    Put(gBuf + 0x7c, uint32_t(s.solveTime)), Put(gBuf + 0x80, uint32_t(s.alignTime));
    Put(gBuf + 0x88, uint32_t(s.solvedJoints));
}

void StartScene(const Scene &s)
{
    StartSide();
    BuildFakes(s);
    LayScene(s);
}

// What a call left: the object, the channel blocks, every fake's count and the calls made.
void Outcome(Blob &b)
{
    Words(b, gBuf, sizeof(gBuf));
    Words(b, gUber, sizeof(gUber));
    for (unsigned i = 0; i < svcfx::kFakes; ++i) b.push_back(uint32_t(F(i).refs));
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
}

// ---- the object's life ----
// A layout as a base: the four virtual bases (unknown, face, skeletal part, ik face) at the standard places or each in
// its own 0x10 slot past the object (its vtordisp, where it has one, just before it).
void TestLayout(std::mt19937 &rng, int32_t *vbt)
{
    vbt[0] = -4;
    if (rng() % 2) {
        vbt[1] = 0x8c, vbt[2] = 0x94, vbt[3] = 0x9c, vbt[4] = 0xa4;
        return;
    }
    unsigned order[4] = {0, 1, 2, 3};
    std::shuffle(std::begin(order), std::end(order), rng);
    for (unsigned k = 0; k < 4; ++k) vbt[1 + k] = int32_t(0xb0 + 0x10 * order[k] + 8 - 4);
}

void TestConstruct(difftest::Context &ctx)
{
    using Fn = void *(__thiscall *)(void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x9ffb10), reinterpret_cast<Fn>(const_cast<uint8_t *>(&AN_cActiveAnimIK_Constructor))};
    Scope scope;
    Stands stands;
    static const char *const names[] = {"most-derived", "base"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t flag = rng() % 2 ? 1 + rng() % 0x7fffffff : 0;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 1);
            StartSide();
            svcfx::AddRange(gBuf, sizeof(gBuf), kBufTag);
            FillBuffer(fill, gBuf, sizeof(gBuf));
            TestLayout(fill, gVbt);
            if (!flag) PutP(gBuf + 4, gVbt);
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gBuf, flag); })));
            b.push_back(P(result) - P(gBuf));
            MappedWords(b, gBuf, sizeof(gBuf));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
        }
        paths.Hit(flag ? 0 : 1);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "construct", seed)) return;
    }
    paths.Check(ctx, "construct");
}

// The destructor's releases: each counted member's Release (the chain's, the joints', the targets' unknowns') may once
// store a reference into a member again (gStoreOff, an object of the member's kind), as a release that runs code can.
uint8_t *gObj;
uint32_t gStoreOff, gStoreWhat;
bool gStored;
uint32_t StoringRelease(svcfx::Obj *self, uint32_t *)
{
    --self->refs;
    if (gStoreOff && !gStored) {
        gStored = true;
        Put(gObj + gStoreOff, gStoreWhat);
    }
    return uint32_t(self->refs);
}

void TestDestruct(difftest::Context &ctx, bool deleting)
{
    using Fn = void *(__thiscall *)(void *, uint32_t);
    void *const ours = deleting ? Ours(Code(&cActiveAnimIKAdapters::DeletingDestructor), kPrimaryTable, 0)
                                : Code(&cActiveAnimIKAdapters::Destruct);
    const Fn fns[2] = {ctx.Original<Fn>(deleting ? 0x9ffea0 : 0x9ffcf0), reinterpret_cast<Fn>(ours)};
    Scope scope;
    Stands stands;
    static const char *const names[] = {"deleted", "kept", "stored again", "all members", "none"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t flags = deleting ? rng() % 3 ? rng() % 4 : rng() : 0;
        const Scene s = DrawScene(rng);
        const bool none = rng() % 8 == 0;
        uint32_t storeOff = 0;
        unsigned storeWhat = 0;
        if (rng() % 2) {
            const unsigned member = rng() % 6;
            storeOff = 0x3c + 4 * member;
            storeWhat = member == 0 ? (rng() % 2 ? kChainA : kChainB)
                        : member < 4 ? kTarget + rng() % 3
                        : member == 4 ? kRoot : kEnd;
        }
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 5 + 3);
            StartSide();
            BuildFakes(s);
            static constexpr unsigned kCounted[] = {kChainA, kChainB, kRoot, kEnd, kTargetUnk, kTargetUnk + 1, kTargetUnk + 2};
            for (unsigned f : kCounted)
                F(f).Set(2, "", 0u, &StoringRelease);
            uint8_t *const obj = deleting ? static_cast<uint8_t *>(std::malloc(sizeof(gBuf))) : gBuf;
            svcfx::AddRange(obj, sizeof(gBuf), deleting ? kObjTag : kBufTag);
            FillBuffer(fill, obj, sizeof(gBuf));
            TestLayout(fill, gVbt);
            PutP(obj + 4, gVbt);
            PutP(obj + 0x3c, none ? nullptr : ChainPtr(s.chain));
            for (int i = 0; i < 3; ++i) PutP(obj + 0x40 + 4 * i, none ? nullptr : TargetPtr(s.target[i]));
            PutP(obj + 0x4c, s.root && !none ? &F(kRoot) : nullptr), PutP(obj + 0x50, s.end && !none ? &F(kEnd) : nullptr);
            gObj = obj, gStoreOff = storeOff, gStoreWhat = storeOff ? P(&F(storeWhat)) : 0, gStored = false;
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] {
                if (deleting) result = fns[side](obj, flags);
                else reinterpret_cast<void(__thiscall *)(void *)>(fns[side])(obj);
            })));
            b.push_back(P(result) - P(obj));
            MappedWords(b, obj, sizeof(gBuf));
            b.push_back(gStored);
            for (unsigned i = 0; i < svcfx::kFakes; ++i) b.push_back(uint32_t(F(i).refs));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            const bool freed = deleting && gDeletes->Deleted(obj);
            EndSide(b);
            if (deleting && !freed) FreeBlock(obj);
            gObj = nullptr;
            if (side == 0 && gStored) paths.Hit(2);
        }
        paths.Hit(deleting && flags & 1 ? 0 : 1);
        if (!deleting) paths.Hit(0);
        if (none) paths.Hit(4);
        else if (s.chain >= 0 && s.target[0] >= 0 && s.target[1] >= 0 && s.target[2] >= 0 && s.root && s.end) paths.Hit(3);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], deleting ? "deleting" : "destruct", seed)) return;
    }
    paths.Check(ctx, deleting ? "deleting" : "destruct", 30);
}

// ---- QueryInterface (the unknown, object + 0x90) ----
void TestQueryInterface(difftest::Context &ctx)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t, void **);
    const Fn fns[2] = {ctx.Original<Fn>(0xa017d0),
                       reinterpret_cast<Fn>(Ours(Code(&cActiveAnimIKAdapters::QueryInterface), kUnknownTable, 0))};
    Scope scope;
    Stands stands;
    static const char *const names[] = {"no out", "the ik iid", "another iid", "the base answers true"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        const Scene s = DrawScene(rng);
        const bool noOut = rng() % 6 == 0;
        const bool ik = rng() % 2;
        const uint32_t riid = ik ? cActiveAnimIK::kIid : rng() % 4 == 0 ? cActiveAnimSkeletal::kIid : rng();
        const uint32_t answer = rng();
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartScene(s);
            gQueryAnswer = answer;
            static void *out;
            svcfx::AddRange(&out, sizeof(out), kOutTag);
            out = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gBuf + 0x90, riid, noOut ? nullptr : &out); })));
            b.push_back(result & 0xff);
            b.push_back(svcfx::NormOut(P(out)));
            Outcome(b);
            EndSide(b);
        }
        paths.Hit(noOut ? 0 : ik ? 1 : 2);
        if (!noOut && !ik && answer & 1) paths.Hit(3);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "query interface", seed)) return;
    }
    paths.Check(ctx, "query interface", 30);
}

// ---- the cIActiveAnim face (object + 0x98): AddTime, Update, ClearChannels ----
void TestAddTime(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *, int32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0xa01a10), reinterpret_cast<Fn>(Ours(Code(&cActiveAnimIKAdapters::AddTime), kFaceTable, 1))};
    Scope scope;
    Stands stands;
    static const char *const names[] = {"solve never", "solve moved", "align never", "align moved"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed);
        const Scene s = DrawScene(rng);
        const int32_t delta = rng() % 4 ? int32_t(rng() % 200) - 100 : int32_t(rng());
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartScene(s);
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { fns[side](gBuf + 0x98, delta); })));
            Outcome(b);
            EndSide(b);
        }
        paths.Hit(s.solveTime == kNever ? 0 : 1);
        paths.Hit(s.alignTime == kNever ? 2 : 3);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "add time", seed)) return;
    }
    paths.Check(ctx, "add time", 30);
}

void TestUpdate(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *);
    const Fn fns[2] = {ctx.Original<Fn>(0xa00290), reinterpret_cast<Fn>(Ours(Code(&cActiveAnimIKAdapters::Update), kFaceTable, 10))};
    Scope scope;
    Stands stands;
    static const char *const names[] = {"with owner", "without"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        const Scene s = DrawScene(rng);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartScene(s);
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { fns[side](gBuf + 0x98); })));
            Outcome(b);
            EndSide(b);
        }
        paths.Hit(s.owner ? 0 : 1);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "update", seed)) return;
    }
    paths.Check(ctx, "update", 30);
}

void TestClearChannels(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0xa019f0),
                       reinterpret_cast<Fn>(Ours(Code(&cActiveAnimIKAdapters::ClearChannels), kFaceTable, 11))};
    Scope scope;
    Stands stands;
    static const char *const names[] = {"release", "keep"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        const Scene s = DrawScene(rng);
        // The byte argument with garbage above it (the callers push a byte).
        const uint32_t release = (rng() & 0xffffff00u) | (rng() % 2 ? 1u + rng() % 0xff : 0u);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartScene(s);
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { fns[side](gBuf + 0x98, release); })));
            // The base's ClearChannels must be reached (the stand-in logs the solved joints it sees).
            if (std::find(svcfx::gEv.begin(), svcfx::gEv.end(), evClear) == svcfx::gEv.end()) {
                ctx.Fail("clear channels seed %u: %s side did not reach the base's ClearChannels", seed, side ? "ours" : "original");
                return;
            }
            Outcome(b);
            EndSide(b);
        }
        paths.Hit(release & 0xff ? 0 : 1);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "clear channels", seed)) return;
    }
    paths.Check(ctx, "clear channels", 30);
}

// ---- the cIActiveAnimIK face (object + 0xa8) ----
// Which of Solve's / AlignEnd's steps a scene stops at.
enum Step : unsigned { kCached, kNoList, kNoSkeleton, kNoOwner, kNoChain, kNoStrategy, kMissing, kAnswer, kWeight, kAsked };
Step Path(const Scene &s, int32_t time, bool solve)
{
    if (time == (solve ? s.solveTime : s.alignTime)) return kCached;
    if (s.noList) return kNoList;
    if (s.noSkeleton) return kNoSkeleton;
    if (s.noOwner) return kNoOwner;
    if (s.chain < 0) return kNoChain;
    if (s.noStrategy) return kNoStrategy;
    if (solve) {
        if (s.target[0] < 0 || s.target[2] < 0 || !s.root || !s.end) return kMissing;
        if (!(s.targetAnswer[s.target[0]] & 0xff) || !(s.targetAnswer[s.target[2]] & 0xff)) return kAnswer;
        if (Float(s.weight[s.target[0]]) <= 0.0f || Float(s.weight[s.target[2]]) <= 0.0f) return kWeight;
        return kAsked;
    }
    if (s.target[1] < 0 || !s.root || !s.end) return kMissing;
    if (!(s.targetAnswer[s.target[1]] & 0xff)) return kAnswer;
    if (Float(s.weight[s.target[1]]) <= 0.0f) return kWeight;
    return kAsked;
}

void TestSolveAlign(difftest::Context &ctx, bool solve)
{
    using Fn = uint32_t(__thiscall *)(void *, int32_t);
    const Fn fns[2] = {ctx.Original<Fn>(solve ? 0xa00060 : 0x9fff10),
                       reinterpret_cast<Fn>(Ours(solve ? Code(&cActiveAnimIKAdapters::Solve) : Code(&cActiveAnimIKAdapters::AlignEnd),
                                                 kIkTable, solve ? 0 : 1))};
    Scope scope;
    Stands stands;
    static const char *const names[] = {"cached", "no list", "no skeleton", "no owner", "no chain", "no strategy",
                                        "a member missing", "a target's answer false", "a weight not above zero",
                                        "the strategy asked", "asked with a NaN weight"};
    Paths<std::size(names)> paths{names};
    const char *const test = solve ? "solve" : "align end";
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 rng(seed + (solve ? 0 : 50000));
        Scene s = DrawScene(rng);
        // Mostly a scene that reaches far: the early exits are each drawn above.
        if (rng() % 2) {
            s.noList = s.noSkeleton = s.noOwner = s.noStrategy = false;
            if (s.chain < 0) s.chain = 0;
            s.root = s.end = true;
            for (int &t : s.target)
                if (t < 0 && rng() % 4) t = int(rng() % 3);
        }
        const int32_t time = rng() % 6 == 0 ? (solve ? s.solveTime : s.alignTime) : DrawTime(rng);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartScene(s);
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gBuf + 0xa8, time); })));
            b.push_back(result & 0xff);
            Outcome(b);
            EndSide(b);
        }
        const Step step = Path(s, time, solve);
        paths.Hit(step);
        if (step == kAsked) {
            bool nan = false;
            for (int k : solve ? std::initializer_list<int>{0, 2} : std::initializer_list<int>{1})
                nan |= std::isnan(Float(s.weight[s.target[k]]));
            if (nan) paths.Hit(10);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], test, seed)) return;
    }
    paths.Check(ctx, test, 30);
}

// The setters: SetChain (2) and the targets' (3-5, each then its Apply* through the primary table).
void TestSetter(difftest::Context &ctx, unsigned slot)
{
    static constexpr uint32_t kRvas[] = {0, 0, 0xa01880, 0xa01930, 0xa018d0, 0xa01990};
    static void *const kAdapters[] = {nullptr,
                                      nullptr,
                                      Code(&cActiveAnimIKAdapters::SetChain),
                                      Code(&cActiveAnimIKAdapters::SetPositionTarget),
                                      Code(&cActiveAnimIKAdapters::SetOrientationTarget),
                                      Code(&cActiveAnimIKAdapters::SetPoleTarget)};
    using Fn = void(__thiscall *)(void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(kRvas[slot]), reinterpret_cast<Fn>(Ours(kAdapters[slot], kIkTable, slot))};
    Scope scope;
    Stands stands;
    static const char *const names[] = {"the same", "null", "another", "from null"};
    Paths<std::size(names)> paths{names};
    static const char *const tests[] = {"", "", "set chain", "set position target", "set orientation target", "set pole target"};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed + slot * 1000);
        const Scene s = DrawScene(rng);
        const int old = slot == 2 ? s.chain : s.target[slot - 3];
        const unsigned pick = rng() % 3;
        int set = pick == 0 ? old : pick == 1 ? -1 : int(rng() % (slot == 2 ? 2 : 3));
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartScene(s);
            void *const arg = slot == 2 ? ChainPtr(set) : TargetPtr(set);
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { fns[side](gBuf + 0xa8, arg); })));
            Outcome(b);
            EndSide(b);
        }
        paths.Hit(set == old ? 0 : set < 0 ? 1 : old < 0 ? 3 : 2);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], tests[slot], seed)) return;
    }
    paths.Check(ctx, tests[slot], 20);
}

void TestResetTimes(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *);
    const Fn fns[2] = {ctx.Original<Fn>(0xa01850), reinterpret_cast<Fn>(Ours(Code(&cActiveAnimIKAdapters::ResetTimes), kIkTable, 7))};
    Scope scope;
    Stands stands;
    for (uint32_t seed = 0; seed < 100; ++seed) {
        std::mt19937 rng(seed);
        const Scene s = DrawScene(rng);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartScene(s);
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { fns[side](gBuf + 0xa8); })));
            Outcome(b);
            EndSide(b);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "reset times", seed)) return;
    }
}

// The primary slots 13-15 (this the object): the targets' values to the channels.
void TestApply(difftest::Context &ctx, unsigned slot)
{
    static void *const kAdapters[] = {Code(&cActiveAnimIKAdapters::ApplyPositionTarget),
                                      Code(&cActiveAnimIKAdapters::ApplyOrientationTarget),
                                      Code(&cActiveAnimIKAdapters::ApplyPoleTarget)};
    static constexpr uint32_t kRvas[] = {0xa01ab0, 0xa01a60, 0xa01b00};
    using Fn = void(__thiscall *)(void *);
    const Fn fns[2] = {ctx.Original<Fn>(kRvas[slot - 13]), reinterpret_cast<Fn>(Ours(kAdapters[slot - 13], kPrimaryTable, slot))};
    Scope scope;
    Stands stands;
    static const char *const names[] = {"no target", "a target", "no channels", "channels"};
    Paths<std::size(names)> paths{names};
    static const char *const tests[] = {"apply position target", "apply orientation target", "apply pole target"};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed + slot * 1000);
        const Scene s = DrawScene(rng);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartScene(s);
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { fns[side](gBuf); })));
            Outcome(b);
            EndSide(b);
        }
        const unsigned t = slot == 13 ? 0 : slot == 14 ? 1 : 2;
        paths.Hit(s.target[t] < 0 ? 0 : 1);
        const int32_t reached = slot == 14 ? s.count - s.solvedJoints : s.solvedJoints;
        paths.Hit(reached ? 3 : 2);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], tests[slot - 13], seed)) return;
    }
    paths.Check(ctx, tests[slot - 13], 30);
}

// ---- the slots the image folds with other classes' (ActiveAnimIK_Slots): the image's table slot against ours, `this`
// the face, on the same object ----
uint32_t CallTable(uint32_t tableRva, bool own, void *face, unsigned slot, unsigned args, const uint32_t *a)
{
    PutP(face, own ? OwnTable(tableRva) : GameAddress<void>(tableRva));
    return vtfaces::CallSlot(face, slot, args, a);
}
void TestFolded(difftest::Context &ctx, uint32_t tableRva, unsigned slot, unsigned args, bool compareResult, const char *test)
{
    Scope scope;
    Stands stands;
    for (uint32_t seed = 0; seed < 100; ++seed) {
        std::mt19937 rng(seed + slot * 100 + tableRva);
        const Scene s = DrawScene(rng);
        // ChannelAt (face slot 5) does not check its index; the game's stays in the list, ours within the vector's room.
        const bool channelAt = tableRva == kFaceTable && slot == 5;
        const uint32_t a[1] = {channelAt ? rng() % kChannels : rng() % 2 ? rng() % 8 : rng()};
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartScene(s);
            uint8_t *const face = gBuf + (tableRva == kIkTable ? 0xa8 : 0x98);
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = CallTable(tableRva, side == 1, face, slot, args, a); })));
            PutP(face, nullptr); // the table word itself: each side's own
            // Advance's eax is the caller's (the image's shared `ret 4`): not compared.
            b.push_back(compareResult ? result : 0);
            Outcome(b);
            EndSide(b);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], test, seed)) return;
    }
}

} // namespace

// The image's vtordisp thunks in front of the bodies (QueryInterface 0xa017c8, AddTime 0xa019ff, Update 0xa00281,
// ClearChannels 0xa019e0, Solve 0xa0004b, AlignEnd 0x9fff05, SetChain 0xa01875, SetPositionTarget 0xa01920,
// SetOrientationTarget 0xa018c5, SetPoleTarget 0xa01980, ResetTimes 0xa01843) are their own db functions, not hooked:
// the bodies are hooked, and our compiler makes its own thunks, which ActiveAnimIK_Slots calls through our tables.
DIFF_TEST(ActiveAnimIK_Construct, 0x9ffb10) { TestConstruct(ctx); }
DIFF_TEST(ActiveAnimIK_Destruct, 0x9ffcf0) { TestDestruct(ctx, false); }
DIFF_TEST(ActiveAnimIK_DeletingDestructor, 0x9ffea0) { TestDestruct(ctx, true); }
DIFF_TEST(ActiveAnimIK_QueryInterface, 0xa017d0) { TestQueryInterface(ctx); }
DIFF_TEST(ActiveAnimIK_AddTime, 0xa01a10) { TestAddTime(ctx); }
DIFF_TEST(ActiveAnimIK_Update, 0xa00290) { TestUpdate(ctx); }
DIFF_TEST(ActiveAnimIK_ClearChannels, 0xa019f0) { TestClearChannels(ctx); }
DIFF_TEST(ActiveAnimIK_Solve, 0xa00060) { TestSolveAlign(ctx, true); }
DIFF_TEST(ActiveAnimIK_AlignEnd, 0x9fff10) { TestSolveAlign(ctx, false); }
DIFF_TEST(ActiveAnimIK_SetChain, 0xa01880) { TestSetter(ctx, 2); }
DIFF_TEST(ActiveAnimIK_SetPositionTarget, 0xa01930) { TestSetter(ctx, 3); }
DIFF_TEST(ActiveAnimIK_SetOrientationTarget, 0xa018d0) { TestSetter(ctx, 4); }
DIFF_TEST(ActiveAnimIK_SetPoleTarget, 0xa01990) { TestSetter(ctx, 5); }
DIFF_TEST(ActiveAnimIK_ResetTimes, 0xa01850) { TestResetTimes(ctx); }
DIFF_TEST(ActiveAnimIK_ApplyPositionTarget, 0xa01ab0) { TestApply(ctx, 13); }
DIFF_TEST(ActiveAnimIK_ApplyOrientationTarget, 0xa01a60) { TestApply(ctx, 14); }
DIFF_TEST(ActiveAnimIK_ApplyPoleTarget, 0xa01b00) { TestApply(ctx, 15); }

// Our side through our compiler's own tables: every test above but the constructor and the plain destructor (the
// deleting destructor through primary slot 0); then the slots the image folds with other classes' against the image's
// table slots: the ik face's SetSolvedJoints (6) and getters (8-16), the cIActiveAnim face's Advance (0), ChannelAt (5,
// the image's vtordisp thunk 0xa01a54 into cActiveAnim's 0x2b73d0), OwnerList (13, thunk 0x9ffeef into the 4-byte
// 0x9d9280), ChannelCount (16, thunk 0xa017bd into 0x2b7530) and UpdateOrder.
DIFF_TEST(ActiveAnimIK_Slots, 0x9ffb10)
{
    struct Own {
        Own() { gOwnTables = true; }
        ~Own() { gOwnTables = false; }
    } own;
    DiffTest_ActiveAnimIK_DeletingDestructor(ctx);
    DiffTest_ActiveAnimIK_QueryInterface(ctx);
    DiffTest_ActiveAnimIK_AddTime(ctx);
    DiffTest_ActiveAnimIK_Update(ctx);
    DiffTest_ActiveAnimIK_ClearChannels(ctx);
    DiffTest_ActiveAnimIK_Solve(ctx);
    DiffTest_ActiveAnimIK_AlignEnd(ctx);
    DiffTest_ActiveAnimIK_SetChain(ctx);
    DiffTest_ActiveAnimIK_SetPositionTarget(ctx);
    DiffTest_ActiveAnimIK_SetOrientationTarget(ctx);
    DiffTest_ActiveAnimIK_SetPoleTarget(ctx);
    DiffTest_ActiveAnimIK_ResetTimes(ctx);
    DiffTest_ActiveAnimIK_ApplyPositionTarget(ctx);
    DiffTest_ActiveAnimIK_ApplyOrientationTarget(ctx);
    DiffTest_ActiveAnimIK_ApplyPoleTarget(ctx);
    TestFolded(ctx, kIkTable, 6, 1, true, "set solved joints");
    static const char *const getters[] = {"chain", "root joint", "end joint", "position target", "orientation target",
                                          "pole target", "solved joints", "solve time", "align time"};
    for (unsigned slot = 8; slot <= 16; ++slot) TestFolded(ctx, kIkTable, slot, 0, true, getters[slot - 8]);
    TestFolded(ctx, kFaceTable, 0, 1, false, "advance");
    TestFolded(ctx, kFaceTable, 5, 1, true, "channel at");
    TestFolded(ctx, kFaceTable, 13, 0, true, "owner list");
    TestFolded(ctx, kFaceTable, 16, 0, true, "channel count");
    TestFolded(ctx, kFaceTable, 17, 0, true, "slot 17");
}

// 0xa001f0: cActiveAnimIK::Create COM factory (heap-allocated cActiveAnimIK, returning its cIGZUnknown face).
DIFF_TEST(ActiveAnimIK_Create, 0xa001f0)
{
    struct BaseFakes {
        static void *__fastcall Ctor(void *self, void *, uint32_t)
        {
            std::memset(static_cast<uint8_t *>(self) + 8, 0, 0x34); // zero cActiveAnimSkeletal base fields (incl. mRefCount)
            return self;
        }
        static void __fastcall Dtor(void *, void *) {}
    };
    shape::StandIn baseConstruct{0x9f7ab0, const_cast<uint8_t *>(&AN_cActiveAnimSkeletal_Constructor), &BaseFakes::Ctor};
    shape::StandIn baseDestruct{0x9f7cb0, const_cast<uint8_t *>(&AIKFX_Skeletal_Destructor), &BaseFakes::Dtor};
    using CreateFn = cIGZUnknown *(__cdecl *)();
    int64_t origBlocks = 0;
    int64_t oursBlocks = 0;
    int32_t origSolve = 0, origAlign = 0, origJoints = -1;
    int32_t oursSolve = 0, oursAlign = 0, oursJoints = -1;
    void *origChain = nullptr, *oursChain = nullptr;
    {
        difftest::AllocationCounter counter;
        cIGZUnknown *const orig = ctx.Original<CreateFn>(0xa001f0)();
        if (!orig) return ctx.Fail("original Create returned null");
        void *face = nullptr;
        if (!orig->QueryInterface(cActiveAnimIK::kIid, &face) || !face) return ctx.Fail("original QI failed");
        auto *const ik = static_cast<cIActiveAnimIK *>(face);
        origChain = ik->Chain();
        origJoints = ik->SolvedJoints();
        origSolve = ik->SolveTime();
        origAlign = ik->AlignTime();
        ik->Release();
        origBlocks = counter.Blocks();
    }
    {
        difftest::AllocationCounter counter;
        cIGZUnknown *const ours = cActiveAnimIK::Create();
        if (!ours) return ctx.Fail("ours Create returned null");
        void *face = nullptr;
        if (!ours->QueryInterface(cActiveAnimIK::kIid, &face) || !face) return ctx.Fail("ours QI failed");
        auto *const ik = static_cast<cIActiveAnimIK *>(face);
        oursChain = ik->Chain();
        oursJoints = ik->SolvedJoints();
        oursSolve = ik->SolveTime();
        oursAlign = ik->AlignTime();
        ik->Release();
        oursBlocks = counter.Blocks();
    }
    if (origChain != oursChain || origJoints != oursJoints || origSolve != oursSolve || origAlign != oursAlign ||
        origBlocks != 0 || oursBlocks != 0) {
        ctx.Fail("Create mismatch: chain=%p/%p joints=%d/%d solve=%d/%d align=%d/%d blocks=%lld/%lld", origChain,
                 oursChain, origJoints, oursJoints, origSolve, oursSolve, origAlign, oursAlign, origBlocks, oursBlocks);
    }
    ++ctx.cases;
}
