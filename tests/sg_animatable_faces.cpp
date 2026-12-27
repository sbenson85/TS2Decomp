// Differential tests of nTSSG::cAnimatable's side-face bodies (lane 261126y, cluster AN-AFACE; src/sg/cAnimatableFaces.h)
// on the shared fixture tests/sg_animatable_fx.h. Each body is called through its classes' vtordisp thunks (cAnimatable,
// cLocomotable, cPerson; the class and vtordisp drawn per seed), the original's body against ours patched over it:
//
//   SG_AnimatableFaces_BestRequest         0x26d630  cIAnimatable 20
//   SG_AnimatableFaces_Betty               0x2718e0  cIAnimatable 21
//   SG_AnimatableFaces_ResetOptions        0x270ca0  cIObject 77
//   SG_AnimatableFaces_LoadModel           0x26dca0  cIObject 78
//   SG_AnimatableFaces_ResetRootTransform  0x274250  cIObject 85
//   SG_AnimatableFaces_ObjectRemoved       0x272210  cIEdithObjectAggregate 7
//
// cObject's bodies the cIObject ones start with (ResetOptions 0x25d680, LoadModel 0x258e10, ResetRootTransform 0x264860)
// are stood in on both sides (their `this` noted), as is the COM director getter 0x1ae18d. Noted after each call: the
// result, every fake's count, the request list, mAnimSystem and the scene graph system's cell.
//
// Test limits (the original dereferences these; the game never hands them null): BestRequest's requests and their
// choreography requests are not null; the owner's name is not null; the custom queue and ResetRootTransform's request
// are always made; FindExtension's queue has a manager; HasPendingRequestForBetty's list holds each request once (with a
// repeat Find matches the original loops forever); ObjectRemoved's list holds no null request. Bool results and `reload` are compared by their low byte (the
// callers read al and pass a byte).
#include "sg_animatable_fx.h"

#include "sg/cAnimatableFaces.h"
#include "sg/cObjectModel.h"
#include "sg/cObjectPlacement.h"
#include "sg/cObjectSlots.h"

#include <bit>
#include <limits>

namespace {

using animfx::gw;
using animfx::Thunk;
using drawfx::Fake;
using A = nTSSG::animatable_faces::cAnimatableAdapters;

template <class G> const void *Code(G g) { return reinterpret_cast<const void *>(g); }

constexpr unsigned kSeeds = 96;

// ---- stand-ins (cObject's bodies the cIObject bodies call first) ----
void __fastcall StandResetOptions(void *face, void *) { drawfx::Note("cObject ResetOptions", drawfx::Ptr(face)); }
void __fastcall StandResetRootTransform(void *face, void *)
{
    drawfx::Note("cObject ResetRootTransform", drawfx::Ptr(face));
}
uint8_t gLoaded;
uint8_t __fastcall StandLoadModel(void *face, void *, const char *name, uint8_t reload)
{
    drawfx::Note("cObject LoadModel", {drawfx::Ptr(face), reload});
    sgfx::NoteText("name", name);
    return gLoaded;
}

// A request on the list: its kind (GetRequestKind), priority (GetSyncTick), Find's kind and flags (GetAnimType, GetFlags) and
// choreography request's answers.
void DrawRequest(unsigned i, std::mt19937 &rng, int32_t kind)
{
    static const uint32_t kBools[] = {0, 1, 0x100, 0x101, 0xffffff00};
    static const uint32_t kRanks[] = {0, 1, 2, 2, 0x80000000, 0xffffffff};
    static const float kWeights[] = {0.0f, -0.0f, 0.5f, 0.5f, 1.0f, -1.0f, std::numeric_limits<float>::quiet_NaN(),
                                     std::numeric_limits<float>::infinity()};
    Fake &r = gw.request[i];
    const unsigned k = rng() % 4;
    r.Returns(31, uint32_t(k < 2 ? kind : k == 2 ? kind + 1 : int32_t(rng())));
    const unsigned p = rng() % 4;
    r.Returns(47, p < 2 ? 0x7fffff00u : p == 2 ? 0x7fffff01u : rng() % 2 ? 0u : 0x7fffffffu);
    // Find's answers (the fake Find, animfx::ListFind): GetAnimType the kind or near it, GetFlags with bit 0 either way.
    const unsigned q = rng() % 4;
    r.Returns(32, uint32_t(q < 2 ? kind : q == 2 ? kind + 1 : int32_t(rng())));
    r.Returns(28, rng() % 3 ? rng() % 4 : rng());
    Fake &c = gw.choreo[i];
    c.Returns(60, kBools[rng() % 5]);
    c.Returns(32, kBools[rng() % 5]);
    c.Returns(43, kRanks[rng() % 6]);
    c.ReturnsFloat(44, kWeights[rng() % 8]);
}
// The list: up to `most` entries of the requests (repeats allowed), each drawn.
void DrawList(std::mt19937 &rng, unsigned most, int32_t kind)
{
    gw.listCount = rng() % (most + 1);
    for (unsigned i = 0; i < gw.listCount; ++i) {
        const unsigned r = rng() % 8 ? i % animfx::kMaxRequests : rng() % animfx::kMaxRequests;
        gw.list[i] = &gw.objs.requests[r];
    }
    for (unsigned i = 0; i < animfx::kMaxRequests; ++i) DrawRequest(i, rng, kind);
}

template <class BuildFn, class Run>
void Check(difftest::Context &ctx, const char *what, BuildFn build, Run &&run)
{
    sgfx::CheckSides(ctx, what, kSeeds, build, [&](bool original, std::mt19937 &rng) {
        const unsigned calls = 1 + rng() % 4;
        for (unsigned k = 0; k < calls; ++k) {
            run(original, rng);
            animfx::NoteState();
        }
    });
}

// ---- BestRequest ----
constexpr Thunk kBestThunks[] = {{0x26d61f, 0}, {0x27f3a5, animfx::kLocomotableShift}, {0x28aca5, animfx::kPersonShift}};
int32_t gKind;
void BuildBest(uint32_t seed, drawfx::Cells &cells)
{
    animfx::BuildWorld(seed, cells, kBestThunks, 3, animfx::kAnimFace);
    std::mt19937 rng(seed * 40503u + 11u);
    gKind = rng() % 4 ? int32_t(rng() % 4) : int32_t(rng());
    DrawList(rng, 7, gKind);
}

// ---- HasPendingRequestForBetty ----
constexpr Thunk kBettyThunks[] = {{0x2718d0, 0}, {0x285d0c, animfx::kLocomotableShift}, {0x28cf0d, animfx::kPersonShift}};
const char *const kNames[] = {"betty", "Betty", "xbetty", "Mrs BETTY", "bettyx", "abett", "", "Bob bettY", "y", "betty "};
void BuildBetty(uint32_t seed, drawfx::Cells &cells)
{
    animfx::BuildWorld(seed, cells, kBettyThunks, 3, animfx::kAnimFace);
    std::mt19937 rng(seed * 40503u + 12u);
    gw.owner.Returns(92, kNames[rng() % 4 ? 2 + rng() % 2 + (rng() % 2) * 5 : rng() % 10]);
    DrawList(rng, 8, rng() % 3 ? 4 : 3);
    // Each request once: with a repeat that Find matches, IndexOf answers the first copy and Find lands on the second
    // again, so the original loops forever (the list never holds a request twice in the game: PushBack of new ones).
    for (unsigned i = 0; i < gw.listCount; ++i) gw.list[i] = &gw.objs.requests[i];
    for (unsigned i = 0; i < animfx::kMaxRequests; ++i)
        if (rng() % 6 == 0) gw.request[i].Returns(33, 0u);
}

// ---- ResetOptions ----
constexpr Thunk kResetOptionsThunks[] = {{0x270c92, 0}};
void BuildResetOptions(uint32_t seed, drawfx::Cells &cells)
{
    animfx::BuildWorld(seed, cells, kResetOptionsThunks, 1, animfx::kObjFace);
    std::mt19937 rng(seed * 40503u + 13u);
    for (unsigned c = animfx::kHandler0; c <= animfx::kEventsClass; ++c) gw.classGiven[c] = rng() % 6 != 0;
    gw.serviceMode = rng() % 3 == 0;
    switch (rng() % 4) {
    case 0: cells.Set(animfx::kStateCell, 0u); break; // acquired from the framework
    case 1: cells.Set(animfx::kFrameworkCell, 0u); break; // no framework: the animation system not asked for
    default: break;
    }
}

// ---- LoadModel ----
constexpr Thunk kLoadModelThunks[] = {{0x26dc98, 0}, {0x27f48f, animfx::kLocomotableShift}};
const char *const kModels[] = {"model", "", nullptr};
void BuildLoadModel(uint32_t seed, drawfx::Cells &cells)
{
    animfx::BuildWorld(seed, cells, kLoadModelThunks, 2, animfx::kObjFace);
    std::mt19937 rng(seed * 40503u + 14u);
    gw.findMode = rng() % 4 == 0 ? 1 + rng() % 2 : 0;
    if (rng() % 4 == 0) gw.manager.Returns(14, 0u);
    static const uint32_t kBools[] = {0, 1, 0x100, 0x101};
    gw.foundQueue.Returns(83, kBools[rng() % 4]);
    gw.timer.Returns(11, rng());
    gLoaded = uint8_t(rng() % 3 ? rng() % 2 : rng());
    DrawList(rng, 6, 0);
    for (unsigned i = 0; i < gw.listCount; ++i)
        if (rng() % 7 == 0) gw.list[i] = nullptr;
    for (unsigned i = 0; i < animfx::kMaxRequests; ++i)
        if (rng() % 6 == 0) gw.request[i].Returns(33, 0u);
}

// ---- ResetRootTransform ----
constexpr Thunk kRootThunks[] = {{0x274242, 0}, {0x2877f5, animfx::kLocomotableShift}, {0x28e566, animfx::kPersonShift}};
void BuildRoot(uint32_t seed, drawfx::Cells &cells)
{
    animfx::BuildWorld(seed, cells, kRootThunks, 3, animfx::kObjFace);
    std::mt19937 rng(seed * 40503u + 15u);
    gw.findMode = rng() % 5 == 0 ? 1 + rng() % 2 : 0;
    gw.makeNull = rng() % 6 == 0;
    gw.makeFlag = rng() % 2 ? int32_t(rng()) : int32_t(rng() % 3);
    gw.owner.Returns(71, rng() % 4 ? &gw.other : nullptr);
    static const uint32_t kIds[] = {0x10000, 0, 5, 0x8001, 0xffff, 0x12345};
    gw.other.Returns(47, kIds[rng() % 6]);
    gw.object.Returns(34, rng() % 4 ? &gw.parent : nullptr);
    gw.parent.Returns(27, rng());
    gw.pool.Returns(11, rng() % 4 ? rng() : 0u);
    DrawList(rng, 3, 5);
}

// ---- ObjectRemoved ----
// Reached only through cAnimatable's thunk (cLocomotable's own slot 7, 0x287050, calls the body directly).
constexpr Thunk kRemovedThunks[] = {{0x272206, 0}};
ifaces::cTSObject *gRemoved;
// A 32-bit word against the 16-bit id: the id sign-extended (what matches), zero-extended (differs from it when the id's
// sign bit is set), off by one, or random.
uint32_t AgainstId(std::mt19937 &rng, uint16_t id)
{
    switch (rng() % 6) {
    case 0:
    case 1: return uint32_t(int32_t(int16_t(id)));
    case 2: return id;
    case 3: return uint32_t(int32_t(int16_t(id)) + 1);
    case 4: return uint32_t(int32_t(int16_t(id)) - 1);
    default: return rng();
    }
}
// A 16-bit answer (in ax, the rest of eax garbage) against the id.
uint32_t ShortAgainstId(std::mt19937 &rng, uint16_t id)
{
    const uint32_t high = rng() % 2 ? rng() << 16 : 0;
    switch (rng() % 4) {
    case 0:
    case 1: return high | id;
    case 2: return high | uint16_t(id + 1);
    default: return rng();
    }
}
void BuildRemoved(uint32_t seed, drawfx::Cells &cells)
{
    animfx::BuildWorld(seed, cells, kRemovedThunks, 1, animfx::kAggFace);
    std::mt19937 rng(seed * 40503u + 16u);
    gw.object.Returns(120, rng() % 8 ? &gw.owner : nullptr);
    gw.owner.Returns(92, "owner");
    gw.findMode = rng() % 4 == 0 ? 1 + rng() % 2 : 0;
    const unsigned pick = rng() % 6;
    gRemoved = reinterpret_cast<ifaces::cTSObject *>(pick == 0 ? nullptr : pick == 1 ? &gw.owner : &gw.other);
    static const uint16_t kIds[] = {0, 1, 5, 0x7fff, 0x8000, 0x8001, 0xffff};
    const uint16_t id = kIds[rng() % 7];
    gw.other.Returns(47, (rng() % 2 ? rng() << 16 : 0) | id);
    static Fake *const kParents[] = {&gw.parent, &gw.node[0], nullptr};
    gw.object.Returns(32, kParents[rng() % 3]);

    gw.listCount = rng() % 7;
    for (unsigned i = 0; i < gw.listCount; ++i)
        gw.list[i] = &gw.objs.requests[rng() % 6 ? i % animfx::kMaxRequests : rng() % animfx::kMaxRequests];
    static const uint32_t kShort62[] = {0, 0x10000, 1, 0xffff, 0xffff0000};
    static const float kFloats[] = {0.0f, -0.0f, 1.0f, -1.0f, 0.5f, 2.25f, -3.75f, 100.0f, 0.70710677f};
    for (unsigned i = 0; i < animfx::kMaxRequests; ++i) {
        Fake &r = gw.request[i];
        r.Returns(36, ShortAgainstId(rng, id));
        r.Returns(38, kShort62[rng() % 5]);
        r.Returns(48, AgainstId(rng, id));
        r.Returns(53, AgainstId(rng, id));
        r.Returns(56, AgainstId(rng, id));
        r.Returns(55, AgainstId(rng, id));
        r.value[animfx::kPairSecond] = rng();
        if (rng() % 6 == 0) r.Returns(33, 0u);
        const unsigned n = rng() % 4;
        gw.choreo[i].Returns(52, n < 2 ? &gw.node[n] : nullptr);
        for (float &f : gw.placement[i]) f = rng() % 3 ? kFloats[rng() % 9] : float(int32_t(rng() % 2001) - 1000) / 64.0f;
    }
}

} // namespace

DIFF_TEST(SG_AnimatableFaces_ObjectRemoved, 0x272210)
{
    using Fn = uint32_t(__thiscall *)(void *, void *);
    Check(ctx, "ObjectRemoved", &BuildRemoved, [&](bool original, std::mt19937 &) {
        const uint32_t r = animfx::Call<Fn>(ctx, original, 0x272210, Code(&A::ObjectRemoved), gRemoved);
        drawfx::Note("removed", uint8_t(r));
    });
}

DIFF_TEST(SG_AnimatableFaces_BestRequest, 0x26d630)
{
    using Fn = void *(__thiscall *)(void *, int32_t);
    Check(ctx, "BestRequest", &BuildBest, [&](bool original, std::mt19937 &rng) {
        const int32_t kind = rng() % 4 ? gKind : int32_t(rng() % 4);
        drawfx::Note("best", drawfx::Ptr(animfx::Call<Fn>(ctx, original, 0x26d630, Code(&A::BestRequest), kind)));
    });
}

DIFF_TEST(SG_AnimatableFaces_Betty, 0x2718e0)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t);
    Check(ctx, "HasPendingRequestForBetty", &BuildBetty, [&](bool original, std::mt19937 &rng) {
        const uint32_t r = animfx::Call<Fn>(ctx, original, 0x2718e0, Code(&A::HasPendingRequestForBetty), rng());
        drawfx::Note("pending", uint8_t(r));
    });
}

DIFF_TEST(SG_AnimatableFaces_ResetOptions, 0x270ca0)
{
    using Fn = void(__thiscall *)(void *);
    shape::StandIn slots{0x25d680, &nTSSG::cObjectSlotBodies::ResetOptions, &StandResetOptions};
    shape::StandIn framework{0x1ae18d, &GZCOM, &animfx::StandFramework};
    Check(ctx, "ResetOptions", &BuildResetOptions, [&](bool original, std::mt19937 &) {
        animfx::Call<Fn>(ctx, original, 0x270ca0, Code(&A::ResetOptions));
    });
}

DIFF_TEST(SG_AnimatableFaces_LoadModel, 0x26dca0)
{
    using Fn = uint32_t(__thiscall *)(void *, const char *, uint32_t);
    shape::StandIn model{0x258e10, &nTSSG::cObjectModelBodies::LoadModel, &StandLoadModel};
    Check(ctx, "LoadModel", &BuildLoadModel, [&](bool original, std::mt19937 &rng) {
        static const uint32_t kReloads[] = {0, 1, 0x100, 2, 0xffffff01};
        const char *const name = kModels[rng() % 3];
        const uint32_t reload = kReloads[rng() % 5];
        const uint32_t r = animfx::Call<Fn>(ctx, original, 0x26dca0, Code(&A::LoadModel), name, reload);
        drawfx::Note("loaded", uint8_t(r));
    });
}

DIFF_TEST(SG_AnimatableFaces_ResetRootTransform, 0x274250)
{
    using Fn = void(__thiscall *)(void *);
    shape::StandIn placement{0x264860, &nTSSG::cObjectPlacementBodies::ResetRootTransform, &StandResetRootTransform};
    shape::StandIn framework{0x1ae18d, &GZCOM, &animfx::StandFramework};
    Check(ctx, "ResetRootTransform", &BuildRoot, [&](bool original, std::mt19937 &) {
        animfx::Call<Fn>(ctx, original, 0x274250, Code(&A::ResetRootTransform));
    });
}
