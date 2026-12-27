// Differential test of nTSSG::cAnimatable::PreloadAnimation 0x26ded0 (cIAnimatable 13; lane 261127q,
// src/sg/AnimatablePreload.cpp) on the shared fixture tests/sg_animatable_fx.h: the original's body against ours patched
// over it, called through the vtordisp thunks of cAnimatable 0x26dec0, cLocomotable 0x27f4b9 and cPerson 0x28afaf (the
// class and vtordisp drawn per seed).
//
// Fakes beyond the fixture's, each from the interface's real producer or consumer:
//   - the scene graph system (cell 0x10cc458) widened to slot 72, the preload gate (cTSSGSystem; al, drawn with junk
//     above it). The cell is null now and then, so the system is asked for through the framework (GetSystemService) as
//     GetCachedStateService and the original's inline copy do.
//   - the animation system at +0x178 (cISceneDBAnimSystem, sg/cSceneDBAnimSystem.h): 38 FindPredictive(key) answering a
//     drawn history (0 to 8 keys, then an entry whose instance is 0 but whose resource word is not, then junk), 17
//     FindResource(key, name, out) answering a drawn bool (junk above al) and writing a counted animation to `out` or
//     leaving it.
//   - the animations: objects with a vbptr whose word 1 is a counted cIGZUnknown (cIAnimResource's virtual base; the body
//     releases through it).
//   - the persist system (cached getter 0xb390c0, cell 0x10faf6c; ifaces/cITSPersistSystem.h): 6 QueueResourceLoad(key
//     by content, four words). The cell is null now and then, so the getter asks the framework for it.
//
// Narrowings (written down for the report): FindPredictive never answers null (the only implementation, cSceneDBAnimSystem
// 0x9dae00 and ours, answers its empty history for an unknown key; the original reads through it unchecked); the persist
// system is always there (with none, both sides call through null); bools (al) are compared by their low byte.
#include "sg_animatable_fx.h"

#include "sg/cAnimatableFaces.h"

#include <cstring>

namespace {

using animfx::gw;
using animfx::Thunk;
using animfx::VbObj;
using drawfx::Fake;
using drawfx::Ret;
using A = nTSSG::animatable_faces::cAnimatableAdapters;

constexpr unsigned kSeeds = 400;
constexpr uint32_t kPersistCell = 0x10faf6c, kPersistService = 0x056b906e, kPersistIid = 0x9af5e924;

uint32_t Word(std::mt19937 &rng, std::initializer_list<uint32_t> values)
{
    return rng() % 5 ? values.begin()[rng() % values.size()] : rng();
}

// The scene graph system: the fixture's slots, plus 72 the preload gate.
inline constexpr auto kStateSlots = [] {
    auto r = animfx::NoneSlots<73>();
    for (unsigned i = 0; i < animfx::kStateSlots.size(); ++i) r[i] = animfx::kStateSlots[i];
    r[72] = {0, Ret::Int, true, "PreloadGate", ""};
    return r;
}();
inline constexpr drawfx::Iface kStateWide{"SgSystem", 73, kStateSlots.data(), false, drawfx::kTestTable};
// The animation system: 17 FindResource (the key by content, the name, the out word), 38 FindPredictive (the key by
// content).
inline constexpr auto kAnimSystemSlots = [] {
    auto r = animfx::NoneSlots<40>();
    r[17] = {3, Ret::Int, true, "FindResource", "psa"};
    r[38] = {1, Ret::Int, true, "FindPredictive", "p"};
    return r;
}();
inline constexpr drawfx::Iface kAnimSystem{"cISceneDBAnimSystem", 40, kAnimSystemSlots.data(), false,
                                           drawfx::kTestTable};
// The persist system: 6 QueueResourceLoad (the key's four words, then four words).
inline constexpr auto kPersistSlots = [] {
    auto r = animfx::NoneSlots<8>();
    r[1] = {0, Ret::Int, true, "AddRef", ""};
    r[2] = {0, Ret::Int, true, "Release", ""};
    r[6] = {5, Ret::Int, true, "QueueResourceLoad", "F4uuuu"};
    return r;
}();
inline constexpr drawfx::Iface kPersist{"cITSPersistSystem", 8, kPersistSlots.data(), false, drawfx::kTestTable};

constexpr Thunk kThunks[] = {{0x26dec0, 0}, {0x27f4b9, animfx::kLocomotableShift}, {0x28afaf, animfx::kPersonShift}};

constexpr unsigned kAnims = 2, kLookups = 8;
Fake gPersist, gAnim[kAnims], gAnimBase[kAnims];
VbObj gAnimObj[kAnims];
uint32_t gHistory[16];
uint32_t gKey[2];
// Per lookup, drawn before the call: FindResource's answer and what it writes (0 nothing, 1 + k animation k).
uint32_t gFound[kLookups];
unsigned gWrite[kLookups];
unsigned gLookup;

uint32_t FindPredictive(Fake &, const uint32_t *a)
{
    drawfx::Note("predictive key", drawfx::Ptr(a[0]));
    return drawfx::P(gHistory);
}
uint32_t FindResource(Fake &, const uint32_t *a)
{
    const unsigned i = gLookup < kLookups ? gLookup : kLookups - 1;
    ++gLookup;
    void **const out = reinterpret_cast<void **>(uintptr_t(a[2]));
    drawfx::Note("found in", drawfx::Ptr(*out)); // emptied before each lookup
    if (gWrite[i]) {
        const unsigned k = gWrite[i] - 1;
        ++gAnimBase[k].refs;
        *out = &gAnimObj[k];
    }
    return gFound[i];
}
// The framework: the persist system besides the fixture's services.
uint32_t GetSystemService(Fake &self, const uint32_t *a)
{
    if (a[0] == kPersistService && a[1] == kPersistIid) {
        ++gPersist.refs;
        *reinterpret_cast<void **>(uintptr_t(a[2])) = &gPersist;
        return 1;
    }
    return animfx::GetSystemService(self, a);
}

void Build(uint32_t seed, drawfx::Cells &cells)
{
    animfx::BuildWorld(seed, cells, kThunks, 3, animfx::kAnimFace);
    gw.state.Reset<kStateWide>(394);
    gw.state.Returns(51, &gw.manager);
    gw.animSystem.Reset<kAnimSystem>(395);
    gw.animSystem.On(17, &FindResource);
    gw.animSystem.On(38, &FindPredictive);
    const uint32_t system = drawfx::P(&gw.animSystem);
    std::memcpy(gw.block + 0x178, &system, 4);
    gw.framework.On(5, &GetSystemService);
    gPersist.Reset<kPersist>(740);
    for (unsigned k = 0; k < kAnims; ++k) {
        gAnim[k].Reset<animfx::kOpaque>(741 + k);
        gAnimBase[k].Reset<animfx::kUnknown>(743 + k);
    }
    std::memset(gAnimObj, 0, sizeof gAnimObj);
    for (unsigned k = 0; k < kAnims; ++k) animfx::InitVb(gAnimObj[k], &gAnim[k], &gAnimBase[k], nullptr);
    drawfx::AddRange(gAnimObj, sizeof gAnimObj, 0x76000000);
    std::memset(gHistory, 0, sizeof gHistory);
    drawfx::AddRange(gHistory, sizeof gHistory, 0x75000000);
    gKey[0] = gKey[1] = 0x6b6b6b6bu;
    drawfx::AddRange(gKey, sizeof gKey, 0x77000000);
    cells.Set(kPersistCell, &gPersist);
}

// The history: `length` keys (instances 1, the sign bit or drawn; resource words drawn, 0 among them), then an entry
// whose instance is 0 (its resource word drawn, not 0 as often), then junk the body must not reach.
void DrawHistory(std::mt19937 &rng)
{
    const unsigned length = rng() % 3 ? rng() % 9 : 8;
    for (unsigned i = 0; i < 8; ++i) {
        uint32_t *const e = &gHistory[2 * i];
        if (i < length) {
            e[0] = Word(rng, {1, 0x80000000u, 0xffffffffu, 0x12345678});
            e[1] = Word(rng, {0, 1, 0x80000000u});
        } else if (i == length) {
            e[0] = 0;
            e[1] = Word(rng, {0, 1, 0x9abcdef0});
        } else {
            e[0] = rng() | 1;
            e[1] = rng();
        }
    }
    for (unsigned i = 0; i < kLookups; ++i) {
        gFound[i] = Word(rng, {0, 1, 0x100, 0xff01, 0x80});
        gWrite[i] = rng() % 3;
    }
}

} // namespace

DIFF_TEST(sg_animatable_preload, 0x26ded0)
{
    using Fn = void(__thiscall *)(void *, const uint32_t *);
    sgfx::CheckSides(ctx, "PreloadAnimation", kSeeds, &Build, [&](bool original, std::mt19937 &rng) {
        const unsigned calls = 1 + rng() % 3;
        for (unsigned c = 0; c < calls; ++c) {
            gw.state.Returns(72, Word(rng, {0, 1, 0x100, 0xff01, 0x80, 1, 1}));
            if (rng() % 4 == 0) *GameAddress<void *>(animfx::kStateCell) = nullptr;
            if (rng() % 4 == 0) *GameAddress<void *>(kPersistCell) = nullptr;
            DrawHistory(rng);
            gKey[0] = rng();
            gKey[1] = rng();
            gLookup = 0;
            animfx::Call<Fn>(ctx, original, 0x26ded0, reinterpret_cast<const void *>(&A::PreloadAnimation), gKey);
            drawfx::Note("lookups", gLookup);
            drawfx::Note("persist cell", drawfx::Ptr(*GameAddress<uint32_t>(kPersistCell)));
            animfx::NoteState();
        }
    });
}
