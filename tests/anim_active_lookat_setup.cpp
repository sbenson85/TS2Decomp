// Differential tests for cActiveAnimLookAt's target set-up (src/sg/cActiveAnimLookAt.cpp, lane 261123v):
// SetupPositionTargets (primary slot 16, 0xa050e0) and SetupOrientationTarget (slot 17, 0xa05330). Fixture:
// tests/anim_active_lookat_fx.h (the tables, Ours, the stand-ins: the framework getter 0x1ae18d and ours) with this file's
// own fakes, modelled on tests/anim_active_ik_setup.cpp (cActiveAnimIK's set-up reaches the same producers).
//
// The object is gBuf with a vbtable whose word 2 leads to kFace (its cIActiveAnim face). The fakes, each from the real
// object it stands for:
//   kFace        cActiveAnim's cIActiveAnim face: slot 8 InsertChannelFront(channel) logged (cActiveAnim::InsertChannelFront).
//   kChain       the IK chain (cIKChain's cIIKChain face, src/sg/cIKChain.h): 47 GetTargetCount, 23 GetTargetAt (kLink0/1),
//                32 GetName7 (a name, an empty one or null).
//   kLink0/1     its IK targets (cIKTarget's cIIKTarget face, src/sg/cIKTarget.h): 20 GetName5 (the same draw).
//   kIk          the IK animation (cActiveAnimIK's cIActiveAnimIK view, src/sg/cActiveAnimIK.h): 8 Chain kChain; 11-13 the
//                position, orientation and pole targets (an outlet block or null); 3-5 their setters, logged, store what
//                they are given as the next answer of 11-13 (as cActiveAnimIK's do).
//   kOutFace0/1  the outlets' cIChannelUberOutlet faces (src/sg/AnimChannels.h): 11 AddChannel(channel, layer, mode) logged;
//                vbptr word 1 their unknown. The outlets are gOutlet blocks (cChannelUberOutletQ / XYZ: vt, vbptr) whose
//                vbtable word 1 leads to kOutUnk0/1 and word 2 to kOutFace0/1.
//   kOutUnk0/1   their cIGZUnknown (counted).
//   kFramework   the framework (cIGZCOM): 3 GetClassObject writes an outlet (by the draw, counted) or a new uber channel
//                (the next pool block, refCount_ 1, as cChannelUber's factory hands it out).
// The uber channels (cChannelUberQ 0x164 bytes, cChannelUberXYZ 0xd4) are pool blocks filled from the seed, their counted
// references null (cChannelUber::Construct's state); their vtable gUberVt (slots 1 and 2 count refCount_ and log).
#include "anim_active_lookat_fx.h"
#include "sg/AnimChannels.h"

#include <cstring>

namespace {

using lookfx::gBuf;
using lookfx::Code;
using namespace nGZSceneDBAnim;
using namespace anfx;

enum : unsigned { kFace = 1, kChain = 2, kLink0 = 3, kIk = 5, kOutFace0 = 6, kOutUnk0 = 8, kFramework = lookfx::kFramework };
constexpr uint32_t kOutletTag = 0x0d000000, kQTag = 0x0e000000, kXTag = 0x0f000000;
constexpr uint32_t evUber = 0xe4;
constexpr uint32_t kClsidOutletQ = 0x2bb6bfb3, kClsidOutletXYZ = 0x4bb92ff3, kClsidUberQ = 0x0bb543a3,
                   kClsidUberXYZ = 0x6bb93007;
constexpr unsigned kQs = 2, kXs = 5;

alignas(16) uint8_t gQ[kQs][cChannelUberQ::kSize];
alignas(16) uint8_t gX[kXs][cChannelUberXYZ::kSize];
struct OutletBlock {
    uint32_t vt;
    const int32_t *vbptr;
};
alignas(16) OutletBlock gOutlet[2];
int32_t gOutletVbt[2][3];
int32_t gVbt[3];

const char kName[] = "look_target";
const char *const kNames[] = {nullptr, "", kName};

struct Scene {
    uint32_t fill;
    int32_t count;         // the chain's targets
    unsigned name7, name5; // 0 null, 1 empty, 2 a name (index into kNames)
    int target[3];         // the IK's position, orientation, pole targets: -1 null, else the outlet
    uint32_t madePicks;    // which outlet the framework hands out at each make
};
const Scene *gScene;
unsigned gMade, gQUsed, gXUsed;

Scene DrawScene(std::mt19937 &rng)
{
    Scene s{};
    s.fill = rng();
    s.count = rng() % 8 == 0 ? int32_t(rng() % 2 ? 0 : -1 - int32_t(rng() % 3)) : int32_t(1 + rng() % 2); // (a chain's targets: kLink0/1)
    s.name7 = rng() % 5 == 0 ? rng() % 2 : 2;
    s.name5 = rng() % 5 == 0 ? rng() % 2 : 2;
    for (int &t : s.target) t = rng() % 2 ? -1 : int(rng() % 2);
    s.madePicks = rng();
    return s;
}

// The new uber channels' vtable: slots 1 and 2 count refCount_ and log; the others are not called.
uint32_t __fastcall UberUncalled(void *self, void *) { return Ev(evUber), Ev(0xbad), Ev(Norm(P(self))), 0; }
uint32_t __fastcall UberAddRef(cChannelUber *self, void *) { return Ev(evUber), Ev(1), Ev(Norm(P(self))), ++self->refCount_; }
uint32_t __fastcall UberRelease(cChannelUber *self, void *) { return Ev(evUber), Ev(2), Ev(Norm(P(self))), --self->refCount_; }
void *gUberVt[9];

void Write(uint32_t out, const void *what) { std::memcpy(reinterpret_cast<void *>(uintptr_t(out)), &what, 4); }

uint32_t ClassObject(svcfx::Obj *, uint32_t *a)
{
    if (a[0] == kClsidOutletQ || a[0] == kClsidOutletXYZ) {
        const unsigned o = gScene->madePicks >> (gMade++ & 31) & 1;
        ++F(kOutUnk0 + o).refs;
        Write(a[2], &gOutlet[o]);
    } else if (a[0] == kClsidUberQ || a[0] == kClsidUberXYZ) {
        uint8_t *block;
        if (a[0] == kClsidUberQ) {
            if (gQUsed == kQs) std::abort(); // a test bug: the pool is too small
            block = gQ[gQUsed++];
        } else {
            if (gXUsed == kXs) std::abort();
            block = gX[gXUsed++];
        }
        reinterpret_cast<cChannelUber *>(block)->refCount_ = 1;
        Write(a[2], block);
    } else {
        std::abort(); // a class the set-up does not ask for
    }
    return 1;
}

uint32_t LinkAt(svcfx::Obj *, uint32_t *a) { return a[0] < 2 ? P(&F(kLink0 + a[0])) : 0; }
// cActiveAnimIK's target setters (slots 3-5) store the target their getter (slot 8 + their slot) answers next.
uint32_t StoreTarget(svcfx::Obj *self, uint32_t *a, unsigned getter)
{
    self->value[getter & 7] = a[0];
    return 0;
}
uint32_t StorePosition(svcfx::Obj *self, uint32_t *a) { return StoreTarget(self, a, 11); }
uint32_t StoreOrientation(svcfx::Obj *self, uint32_t *a) { return StoreTarget(self, a, 12); }
uint32_t StorePole(svcfx::Obj *self, uint32_t *a) { return StoreTarget(self, a, 13); }

void BuildFakes(const Scene &s)
{
    F(kFace).Set(8, "p");
    svcfx::Obj &chain = F(kChain);
    chain.Set(47, "", uint32_t(s.count));
    chain.Set(23, "d", 0u, &LinkAt);
    chain.Set(32, "", P(kNames[s.name7]));
    for (unsigned l = 0; l < 2; ++l) F(kLink0 + l).Set(20, "", P(kNames[s.name5]));
    svcfx::Obj &ik = F(kIk);
    ik.Set(8, "", P(&F(kChain)));
    ik.Set(3, "p", 0u, &StorePosition), ik.Set(4, "p", 0u, &StoreOrientation), ik.Set(5, "p", 0u, &StorePole);
    ik.Set(11, "", 0u, &Answer<11>), ik.Set(12, "", 0u, &Answer<12>), ik.Set(13, "", 0u, &Answer<13>);
    for (unsigned k = 0; k < 3; ++k) ik.value[(11 + k) & 7] = s.target[k] < 0 ? 0 : P(&gOutlet[s.target[k]]);
    for (unsigned o = 0; o < 2; ++o) {
        F(kOutFace0 + o).Set(11, "pdd");
        fwfx::VirtualBaseFace(kOutFace0 + o, kOutUnk0 + o);
    }
    F(kFramework).Set(3, "ddp", 0u, &ClassObject);
}

void LayScene(const Scene &s)
{
    std::mt19937 fill(s.fill);
    svcfx::AddRange(gBuf, sizeof(gBuf), lookfx::kBufTag);
    lookfx::FillBuffer(fill, gBuf, sizeof(gBuf));
    lookfx::FillPrimary();
    PutP(gBuf, lookfx::gPrimary);
    gVbt[0] = -4;
    gVbt[1] = int32_t(fill() & 0xfff0);
    gVbt[2] = int32_t(P(&F(kFace)) - P(gBuf + 4));
    PutP(gBuf + 4, gVbt);
    svcfx::AddRange(gOutlet, sizeof(gOutlet), kOutletTag);
    for (unsigned o = 0; o < 2; ++o) {
        gOutlet[o].vt = fill();
        gOutletVbt[o][0] = -4;
        gOutletVbt[o][1] = int32_t(P(&F(kOutUnk0 + o)) - P(&gOutlet[o].vbptr));
        gOutletVbt[o][2] = int32_t(P(&F(kOutFace0 + o)) - P(&gOutlet[o].vbptr));
        gOutlet[o].vbptr = gOutletVbt[o];
    }
    gUberVt[0] = Code(&UberUncalled), gUberVt[1] = Code(&UberAddRef), gUberVt[2] = Code(&UberRelease);
    for (unsigned k = 3; k < 9; ++k) gUberVt[k] = Code(&UberUncalled);
    auto layUber = [&](uint8_t *block, size_t bytes, uint32_t tag) {
        svcfx::AddRange(block, bytes, tag);
        lookfx::FillBuffer(fill, block, bytes);
        auto *const u = reinterpret_cast<cChannelUber *>(block);
        const void *vt = gUberVt;
        std::memcpy(u, &vt, sizeof(vt));
        u->ref20_ = u->ref2c_ = u->ref48_ = u->ref4c_ = u->ref64_ = u->ref68_ = nullptr;
    };
    for (unsigned i = 0; i < kQs; ++i) layUber(gQ[i], sizeof(gQ[i]), kQTag | i << 16);
    for (unsigned i = 0; i < kXs; ++i) layUber(gX[i], sizeof(gX[i]), kXTag | i << 16);
}

void StartScene(const Scene &s)
{
    StartSide();
    gScene = &s;
    gMade = 0, gQUsed = 0, gXUsed = 0;
    BuildFakes(s);
    LayScene(s);
}

// A pool block's words: the counted references by fake identity, the rest as they are (the vtable the same static on
// both sides).
void UberWords(Blob &b, const uint8_t *block, size_t bytes)
{
    for (size_t at = 0; at < bytes; at += 4) {
        uint32_t w;
        std::memcpy(&w, block + at, 4);
        const bool pointer = at == 0x20 || at == 0x2c || at == 0x48 || at == 0x4c || at == 0x64 || at == 0x68;
        if (pointer) svcfx::FakeOrData(b, w);
        else b.push_back(w);
    }
}

void Outcome(Blob &b)
{
    Words(b, gBuf, sizeof(gBuf));
    for (unsigned i = 0; i < kQs; ++i) UberWords(b, gQ[i], sizeof(gQ[i]));
    for (unsigned i = 0; i < kXs; ++i) UberWords(b, gX[i], sizeof(gX[i]));
    for (unsigned i = 0; i < svcfx::kFakes; ++i) b.push_back(uint32_t(F(i).refs));
    for (unsigned k = 3; k <= 5; ++k) b.push_back(Norm(F(kIk).value[k]));
    b.push_back(gMade), b.push_back(gQUsed), b.push_back(gXUsed);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
}

constexpr const char *const kPositionPaths[] = {"no targets", "an outlet there", "an outlet made", "a null name",
                                                 "an empty name", "two targets or more"};
constexpr const char *const kOrientationPaths[] = {"an outlet there", "an outlet made"};
template <bool orientation> constexpr auto &PathNames()
{
    if constexpr (orientation) return kOrientationPaths;
    else return kPositionPaths;
}

template <bool orientation> void TestSetup(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *, void *);
    void *const adapter = orientation ? Code(&cActiveAnimLookAtAdapters::SetupOrientationTarget)
                                      : Code(&cActiveAnimLookAtAdapters::SetupPositionTargets);
    const Fn fns[2] = {ctx.Original<Fn>(orientation ? 0xa05330 : 0xa050e0),
                       reinterpret_cast<Fn>(lookfx::Ours(adapter, lookfx::kPrimaryTable, orientation ? 17 : 16))};
    Scope scope;
    lookfx::Stands stands;
    const auto &names = PathNames<orientation>();
    Paths<std::size(PathNames<orientation>())> paths{names};
    const char *const test = orientation ? "setup orientation target" : "setup position targets";
    for (uint32_t seed = 0; seed < 500; ++seed) {
        std::mt19937 rng(seed + (orientation ? 7000 : 0));
        const Scene s = DrawScene(rng);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartScene(s);
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { fns[side](gBuf, &F(kIk)); })));
            Outcome(b);
            EndSide(b);
        }
        gScene = nullptr;
        if constexpr (orientation) {
            paths.Hit(s.target[1] < 0 ? 1 : 0);
        } else {
            if (s.count <= 0) paths.Hit(0);
            else {
                if (s.count >= 2) paths.Hit(5);
                if (s.name5 == 0 || s.name7 == 0) paths.Hit(3);
                if (s.name5 == 1 || s.name7 == 1) paths.Hit(4);
                if (s.name5 == 2 && s.target[0] >= 0) paths.Hit(1);
                if (s.name5 == 2 && s.target[0] < 0) paths.Hit(2);
            }
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], test, seed)) return;
    }
    paths.Check(ctx, test, 30);
}

} // namespace

DIFF_TEST(ActiveAnimLookAt_SetupPositionTargets, 0xa050e0) { TestSetup<false>(ctx); }
DIFF_TEST(ActiveAnimLookAt_SetupOrientationTarget, 0xa05330) { TestSetup<true>(ctx); }

// Our side through our compiler's primary table (slots 16 and 17).
DIFF_TEST(ActiveAnimLookAt_SetupSlots, 0xa050e0)
{
    struct Own {
        Own() { lookfx::gOwnTables = true; }
        ~Own() { lookfx::gOwnTables = false; }
    } own;
    DiffTest_ActiveAnimLookAt_SetupPositionTargets(ctx);
    DiffTest_ActiveAnimLookAt_SetupOrientationTarget(ctx);
}
