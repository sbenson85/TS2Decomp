// Differential tests of nTSSG::cAnimatable's request list and blend choices (lane 261127c; src/sg/AnimatableRequestList.cpp,
// src/sg/AnimatableBlendChoice.cpp) on the shared fixture tests/sg_animatable_fx.h. The list bodies are called through
// their classes' vtordisp thunks (cAnimatable, cLocomotable, cPerson; the class and vtordisp drawn per seed), the
// original's body against ours patched over it:
//
//   SG_AnimatableRequests_Count           0x2721e0  cIAnimatable 23
//   SG_AnimatableRequests_RequestAt       0x26d530  cIAnimatable 14
//   SG_AnimatableRequests_PushBack        0x26bf00  cIAnimatable 2
//   SG_AnimatableRequests_IndexOf         0x270c40  cIAnimatable 22
//   SG_AnimatableRequests_FindByFlags     0x26d5c0  cIAnimatable 15
//   SG_AnimatableRequests_Find            0x26db00  cIAnimatable 16
//   SG_AnimatableRequests_FindByName      0x26d9a0  cIAnimatable 17
//   SG_AnimatableRequests_AnimRequestFor  0x26d550  cIAnimatable 18
//   SG_AnimatableRequests_TopRequest      0x26d850  cIAnimatable 19
//   SG_AnimatableRequests_ShiftTimes      0x26dbc0  cIObject 88 (cAnimatable's thunk only: cLocomotable has its own)
//   SG_AnimatableRequests_BlendMode       0x26db80  primary 22 (no thunk: called with `this` the block)
//   SG_AnimatableRequests_BandCode        0x26e080  primary 35 (no thunk)
//
// The bodies that read the list directly (Count, RequestAt, PushBack, IndexOf) see a vector laid at block+0x138 over the
// fixture's gw.list (first at a drawn entry, end past last); the searches reach the list through the cIAnimatable face's
// fake (slots 14 and 23 over gw.list), as the game's bodies go through the object's own slots. Noted after each call:
// the result, every fake's count and the fake list (animfx::NoteState), and for the vector bodies the vector's words (as
// entries of gw.list) and its entries; for ShiftTimes the two ticks.
//
// Test limits: PushBack is only called with room at the end (growth goes to the library's reallocating insert 0x245830
// and the game's allocator); RequestAt's index is inside the list (unchecked in both); the searches' list entries are
// not null, and TopRequest's choreography requests are not null (the original dereferences them; the game's list holds
// made requests, each with its choreography request). Byte arguments (Find's flag, FindByName's two switches, BandCode's
// flag) are passed with high garbage; bool answers of the fakes carry high garbage (the bodies read al). BandCode's
// answer is compared by its low 16 bits (a uint16, read as ax).
#include "sg_animatable_fx.h"

#include "sg/cAnimatableFaces.h"

#include <cmath>
#include <limits>

namespace {

using animfx::gw;
using animfx::Thunk;
using drawfx::Fake;
using drawfx::Ret;
using A = nTSSG::animatable_faces::cAnimatableAdapters;

template <class G> const void *Code(G g) { return reinterpret_cast<const void *>(g); }

constexpr unsigned kSeeds = 96;
constexpr uint32_t kVectorAt = 0x138, kTick1At = 0x144, kTick2At = 0x148;
constexpr uint32_t kNoTick = 0x7fffff00;

// The animation BlendMode is handed (sg/cAnimResourceConst.h; producer: cAnimResource::FindTargetByKind 0xa0f330, which
// answers a target or null).
inline constexpr auto kAnimResSlots = [] {
    auto r = animfx::NoneSlots<23>();
    r[22] = {2, Ret::Int, true, "FindTargetByKind", "uu"};
    return r;
}();
inline constexpr drawfx::Iface kAnimRes{"cIAnimResource", 23, kAnimResSlots.data(), false, drawfx::kTestTable};
Fake gAnim;

const uint32_t kBools[] = {0, 1, 0x100, 0x101, 0xffffff00};
// Ticks around kNoTick and TopRequest's starting rank 0x80000100, with ties.
const uint32_t kTicks[] = {kNoTick, kNoTick, 0x7ffffeffu, 0x7fffff01u, 0x80000100u, 0x80000101u, 0, 5, 5, 0xffffffffu};
const char *const kNames[] = {"a2o-walk", "A2O-Walk", "a2o-walk2", "idle", ""};

uint32_t Pick(std::mt19937 &rng, const uint32_t *values, unsigned n) { return values[rng() % n]; }
uint32_t MostlyFalse(std::mt19937 &rng) { return rng() % 3 ? (rng() % 2 ? 0u : 0x100u) : kBools[rng() % 5]; }
// A word against `want`: it, it with a kind bit (29-31) or the low bit changed, or random.
uint32_t Against(std::mt19937 &rng, uint32_t want)
{
    switch (rng() % 8) {
    case 0:
    case 1:
    case 2: return want;
    case 3: return want ^ 0x20000000u;
    case 4: return want ^ 0xe0000000u;
    case 5: return want ^ 1u;
    case 6: return want + 1;
    default: return rng();
    }
}

// The search list: up to `most` requests (repeats allowed, none null), each drawn against `kind`, `flags` and `name`.
int32_t gKind;
uint32_t gFlags;
const char *gName;
void DrawSearch(std::mt19937 &rng, unsigned most)
{
    gKind = int32_t(rng() % 3 ? rng() % 4 : rng());
    gFlags = rng() % 2 ? rng() % 4 : rng();
    gName = kNames[rng() % 5];
    gw.listCount = rng() % (most + 1);
    for (unsigned i = 0; i < gw.listCount; ++i)
        gw.list[i] = &gw.objs.requests[rng() % 6 ? i % animfx::kMaxRequests : rng() % animfx::kMaxRequests];
    static const float kProgress[] = {0.0f, 0.5f, 1.0f, 1.0f - 1e-6f, std::nextafter(1.0f - 1e-6f, 0.0f),
                                      std::nextafter(1.0f - 1e-6f, 2.0f), std::numeric_limits<float>::quiet_NaN(), 2.0f};
    static const float kEnds[] = {1.0f, 1.0f, 0.5f, 0.0f, std::numeric_limits<float>::quiet_NaN()};
    for (unsigned i = 0; i < animfx::kMaxRequests; ++i) {
        Fake &r = gw.request[i];
        r.Returns(28, Against(rng, gFlags));
        r.Returns(29, kNames[rng() % 5]);
        r.Returns(31, Against(rng, uint32_t(gKind)));
        r.Returns(32, Against(rng, uint32_t(gKind)));
        r.Returns(47, Pick(rng, kTicks, 10));
        Fake &c = gw.choreo[i];
        c.Returns(32, MostlyFalse(rng));
        c.Returns(60, MostlyFalse(rng));
        c.Returns(48, kBools[rng() % 5]);
        c.Returns(36, Pick(rng, kTicks, 10));
        c.ReturnsFloat(40, kProgress[rng() % 8]);
        c.ReturnsFloat(41, kEnds[rng() % 5]);
    }
}

// ---- the vector at +0x138 ----
// first at gw.list[gFirst], `count` entries (requests or null, drawn), end `room` entries past last.
unsigned gFirst;
void LayVector(std::mt19937 &rng, unsigned count, unsigned room)
{
    gFirst = rng() % 3;
    for (unsigned i = 0; i < animfx::kMaxList; ++i)
        gw.list[i] = rng() % 6 ? &gw.objs.requests[rng() % animfx::kMaxRequests] : nullptr;
    const uint32_t words[3] = {drawfx::P(&gw.list[gFirst]), drawfx::P(&gw.list[gFirst + count]),
                               drawfx::P(&gw.list[gFirst + count + room])};
    std::memcpy(gw.block + kVectorAt, words, sizeof words);
    gw.listCount = count; // the face's Count (slot 23, which IndexOf asks) answers the vector's size
}
void NoteVector()
{
    uint32_t words[3];
    std::memcpy(words, gw.block + kVectorAt, sizeof words);
    const uint32_t base = drawfx::P(&gw.list[0]);
    drawfx::Note("vector", {(words[0] - base) / 4, (words[1] - base) / 4, (words[2] - base) / 4});
    for (uint32_t at = words[0]; at < words[1]; at += 4)
        drawfx::Note("entry", drawfx::Ptr(*reinterpret_cast<const uint32_t *>(uintptr_t(at))));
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

// ---- thunks (cAnimatable, cLocomotable, cPerson) ----
constexpr Thunk kCountThunks[] = {{0x2721cf, 0}, {0x287011, animfx::kLocomotableShift}, {0x28d14c, animfx::kPersonShift}};
constexpr Thunk kAtThunks[] = {{0x26d527, 0}, {0x27f37b, animfx::kLocomotableShift}, {0x28ac7b, animfx::kPersonShift}};
constexpr Thunk kPushThunks[] = {{0x26bef0, 0}, {0x27dbe3, animfx::kLocomotableShift}, {0x28abf3, animfx::kPersonShift}};
constexpr Thunk kIndexThunks[] = {{0x270c37, 0}, {0x28590d, animfx::kLocomotableShift}, {0x28cd65, animfx::kPersonShift}};
constexpr Thunk kFlagsThunks[] = {{0x26d5b2, 0}, {0x27f397, animfx::kLocomotableShift}, {0x28ac97, animfx::kPersonShift}};
constexpr Thunk kFindThunks[] = {{0x26daed, 0}, {0x27f3cf, animfx::kLocomotableShift}, {0x28accf, animfx::kPersonShift}};
constexpr Thunk kNameThunks[] = {{0x26d993, 0}, {0x27f3c1, animfx::kLocomotableShift}, {0x28acc1, animfx::kPersonShift}};
constexpr Thunk kForThunks[] = {{0x26d540, 0}, {0x27f389, animfx::kLocomotableShift}, {0x28ac89, animfx::kPersonShift}};
constexpr Thunk kTopThunks[] = {{0x26d847, 0}, {0x27f3b3, animfx::kLocomotableShift}, {0x28acb3, animfx::kPersonShift}};
constexpr Thunk kShiftThunks[] = {{0x26dbb4, 0}};
constexpr Thunk kNoThunk[] = {{0, 0}};

// The vector bodies: up to 8 entries with room for the up to 4 pushes.
template <const Thunk *T> void BuildVector(uint32_t seed, drawfx::Cells &cells)
{
    animfx::BuildWorld(seed, cells, T, 3, animfx::kAnimFace);
    std::mt19937 rng(seed * 40503u + 21u);
    const unsigned count = rng() % 9;
    LayVector(rng, count, 4 + rng() % (animfx::kMaxList - 2 - count - 4 + 1));
}
template <const Thunk *T, unsigned K> void BuildSearch(uint32_t seed, drawfx::Cells &cells)
{
    animfx::BuildWorld(seed, cells, T, 3, animfx::kAnimFace);
    std::mt19937 rng(seed * 40503u + K);
    DrawSearch(rng, 8);
}
void BuildShift(uint32_t seed, drawfx::Cells &cells)
{
    animfx::BuildWorld(seed, cells, kShiftThunks, 1, animfx::kObjFace);
    std::mt19937 rng(seed * 40503u + 31u);
    DrawSearch(rng, 8);
    const uint32_t ticks[2] = {Pick(rng, kTicks, 10), rng() % 4 ? Pick(rng, kTicks, 10) : rng()};
    std::memcpy(gw.block + kTick1At, &ticks[0], 4);
    std::memcpy(gw.block + kTick2At, &ticks[1], 4);
}
void BuildPlain(uint32_t seed, drawfx::Cells &cells)
{
    animfx::BuildWorld(seed, cells, kNoThunk, 1, animfx::kAnimFace);
    gAnim.Reset<kAnimRes>(398);
}

void NoteTicks()
{
    uint32_t ticks[2];
    std::memcpy(&ticks[0], gw.block + kTick1At, 4);
    std::memcpy(&ticks[1], gw.block + kTick2At, 4);
    drawfx::Note("ticks", {ticks[0], ticks[1]});
}

// Calls a primary slot's body with `this` the block (ours patched over it).
template <class Fn, class... Args>
auto CallPlain(difftest::Context &ctx, bool original, uint32_t bodyRva, const void *adapter, Args... args)
{
    std::optional<shape::CodePatch> patch;
    if (!original) patch.emplace(bodyRva, adapter);
    return ctx.Original<Fn>(bodyRva)(static_cast<void *>(gw.block), args...);
}

} // namespace

DIFF_TEST(SG_AnimatableRequests_Count, 0x2721e0)
{
    using Fn = uint32_t(__thiscall *)(void *);
    Check(ctx, "Count", &BuildVector<kCountThunks>, [&](bool original, std::mt19937 &) {
        drawfx::Note("count", animfx::Call<Fn>(ctx, original, 0x2721e0, Code(&A::Count)));
        NoteVector();
    });
}

DIFF_TEST(SG_AnimatableRequests_RequestAt, 0x26d530)
{
    using Fn = void *(__thiscall *)(void *, int32_t);
    Check(ctx, "RequestAt", &BuildVector<kAtThunks>, [&](bool original, std::mt19937 &rng) {
        if (!gw.listCount) return;
        const int32_t index = int32_t(rng() % gw.listCount);
        drawfx::Note("at", drawfx::Ptr(animfx::Call<Fn>(ctx, original, 0x26d530, Code(&A::RequestAt), index)));
    });
}

DIFF_TEST(SG_AnimatableRequests_PushBack, 0x26bf00)
{
    using Fn = void(__thiscall *)(void *, void *);
    Check(ctx, "PushBack", &BuildVector<kPushThunks>, [&](bool original, std::mt19937 &rng) {
        void *const request = rng() % 6 ? &gw.objs.requests[rng() % animfx::kMaxRequests] : nullptr;
        animfx::Call<Fn>(ctx, original, 0x26bf00, Code(&A::PushBack), request);
        NoteVector();
    });
}

DIFF_TEST(SG_AnimatableRequests_IndexOf, 0x270c40)
{
    using Fn = int32_t(__thiscall *)(void *, void *);
    Check(ctx, "IndexOf", &BuildVector<kIndexThunks>, [&](bool original, std::mt19937 &rng) {
        const unsigned pick = rng() % 4;
        void *const request = pick == 0   ? nullptr
                              : pick == 1 ? static_cast<void *>(&gw.objs.fresh)
                                          : static_cast<void *>(&gw.objs.requests[rng() % animfx::kMaxRequests]);
        drawfx::Note("index", uint32_t(animfx::Call<Fn>(ctx, original, 0x270c40, Code(&A::IndexOf), request)));
    });
}

DIFF_TEST(SG_AnimatableRequests_FindByFlags, 0x26d5c0)
{
    using Fn = void *(__thiscall *)(void *, uint32_t);
    Check(ctx, "FindByFlags", &BuildSearch<kFlagsThunks, 22u>, [&](bool original, std::mt19937 &rng) {
        const uint32_t flags = Against(rng, gFlags);
        drawfx::Note("found", drawfx::Ptr(animfx::Call<Fn>(ctx, original, 0x26d5c0, Code(&A::FindByFlags), flags)));
    });
}

DIFF_TEST(SG_AnimatableRequests_Find, 0x26db00)
{
    using Fn = void *(__thiscall *)(void *, int32_t, uint32_t, uint32_t);
    Check(ctx, "Find", &BuildSearch<kFindThunks, 23u>, [&](bool original, std::mt19937 &rng) {
        static const uint32_t kFlags[] = {0, 1, 0x100, 0x101, 2, 3, 0xffffff01};
        const int32_t kind = rng() % 4 ? gKind : int32_t(rng() % 4);
        const uint32_t start[] = {0, 0, 1, 2, gw.listCount, gw.listCount + 1, 0xffffffffu};
        drawfx::Note("found", drawfx::Ptr(animfx::Call<Fn>(ctx, original, 0x26db00, Code(&A::Find), kind,
                                                           kFlags[rng() % 7], start[rng() % 7])));
    });
}

DIFF_TEST(SG_AnimatableRequests_FindByName, 0x26d9a0)
{
    using Fn = void *(__thiscall *)(void *, const char *, uint32_t, uint32_t, uint32_t, uint32_t);
    Check(ctx, "FindByName", &BuildSearch<kNameThunks, 24u>, [&](bool original, std::mt19937 &rng) {
        // Half the requests are planted onto the end compare: the call's flags and name, GetSyncTick kNoTick, the
        // choreography request neither running, done nor repeating, and a progress at or around ProgressEnd 1.0 less
        // the tolerance (on either side of it, exactly on it, and NaN).
        static const float kNearEnd[] = {1.0f - 1e-6f, std::nextafter(1.0f - 1e-6f, 0.0f),
                                         std::nextafter(1.0f - 1e-6f, 2.0f), std::nextafter(1.0f, 0.0f), 1.0f,
                                         1.0f - 2e-6f, std::numeric_limits<float>::quiet_NaN()};
        for (unsigned i = 0; i < animfx::kMaxRequests; ++i) {
            if (rng() % 8 == 0) gw.request[i].Returns(33, 0u);
            if (rng() % 2) {
                gw.request[i].Returns(28, gFlags);
                gw.request[i].Returns(29, gName);
                gw.request[i].Returns(47, kNoTick);
                gw.choreo[i].Returns(32, rng() % 2 ? 0u : 0x100u);
                gw.choreo[i].Returns(60, rng() % 2 ? 0u : 0x100u);
                gw.choreo[i].Returns(48, rng() % 2 ? 0u : 0x100u);
                gw.choreo[i].ReturnsFloat(41, 1.0f);
                gw.choreo[i].ReturnsFloat(40, kNearEnd[rng() % 7]);
            }
        }
        static const uint32_t kSwitches[] = {0, 1, 0x100, 0x101, 0xffffff00};
        const char *const name = rng() % 4 ? gName : kNames[rng() % 5];
        const uint32_t flags = Against(rng, gFlags);
        const uint32_t ignoreTopBits = kSwitches[rng() % 5];
        const uint32_t activeOnly = rng() % 3 ? 1u : kSwitches[rng() % 5];
        const uint32_t start[] = {0, 0, 1, 2, gw.listCount, 0xffffffffu};
        drawfx::Note("found", drawfx::Ptr(animfx::Call<Fn>(ctx, original, 0x26d9a0, Code(&A::FindByName), name, flags,
                                                           ignoreTopBits, activeOnly, start[rng() % 6])));
    });
}

DIFF_TEST(SG_AnimatableRequests_AnimRequestFor, 0x26d550)
{
    using Fn = void *(__thiscall *)(void *, void *);
    Check(ctx, "AnimRequestFor", &BuildSearch<kForThunks, 25u>, [&](bool original, std::mt19937 &rng) {
        for (unsigned i = 0; i < animfx::kMaxRequests; ++i)
            if (rng() % 6 == 0) gw.request[i].Returns(33, rng() % 2 ? 0u : drawfx::P(&gw.choreo[rng() % animfx::kMaxRequests]));
        void *const choreo = rng() % 5 ? static_cast<void *>(&gw.choreo[rng() % animfx::kMaxRequests]) : nullptr;
        drawfx::Note("for", drawfx::Ptr(animfx::Call<Fn>(ctx, original, 0x26d550, Code(&A::AnimRequestFor), choreo)));
    });
}

DIFF_TEST(SG_AnimatableRequests_TopRequest, 0x26d850)
{
    using Fn = void *(__thiscall *)(void *, int32_t);
    Check(ctx, "TopRequest", &BuildSearch<kTopThunks, 26u>, [&](bool original, std::mt19937 &rng) {
        const int32_t kind = rng() % 4 ? gKind : int32_t(rng() % 4);
        drawfx::Note("top", drawfx::Ptr(animfx::Call<Fn>(ctx, original, 0x26d850, Code(&A::TopRequest), kind)));
    });
}

DIFF_TEST(SG_AnimatableRequests_ShiftTimes, 0x26dbc0)
{
    using Fn = void(__thiscall *)(void *, int32_t);
    Check(ctx, "ShiftTimes", &BuildShift, [&](bool original, std::mt19937 &rng) {
        static const uint32_t kDeltas[] = {0, 1, 0xffffffffu, 0x100, 0x80000000u, 0x7fffffffu};
        const int32_t delta = int32_t(rng() % 3 ? kDeltas[rng() % 6] : rng());
        animfx::Call<Fn>(ctx, original, 0x26dbc0, Code(&A::ShiftTimes), delta);
        NoteTicks();
    });
}

DIFF_TEST(SG_AnimatableRequests_BlendMode, 0x26db80)
{
    using Fn = int32_t(__thiscall *)(void *, int32_t, void *);
    Check(ctx, "BlendMode", &BuildPlain, [&](bool original, std::mt19937 &rng) {
        static const uint32_t kTargets[] = {0, 0, 1, 0x100, 0x80000000u};
        gAnim.Returns(22, kTargets[rng() % 5]);
        const int32_t kind = int32_t(rng() % 4 ? rng() % 5 : rng());
        drawfx::Note("mode", uint32_t(CallPlain<Fn>(ctx, original, 0x26db80, Code(&A::BlendMode), kind,
                                                    static_cast<void *>(&gAnim))));
    });
}

DIFF_TEST(SG_AnimatableRequests_BandCode, 0x26e080)
{
    using Fn = uint32_t(__thiscall *)(void *, float, float, uint32_t);
    Check(ctx, "BandCode", &BuildPlain, [&](bool original, std::mt19937 &rng) {
        static const float kValues[] = {0.4f, std::nextafter(0.4f, 0.0f), 0.7f, std::nextafter(0.7f, 0.0f), 0.9f,
                                        std::nextafter(0.9f, 0.0f), 0.8f, std::nextafter(0.8f, 1.0f), 0.0f, -0.0f, 1.0f,
                                        std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(),
                                        -std::numeric_limits<float>::infinity()};
        const float first = rng() % 4 ? kValues[rng() % 14] : float(rng() % 1001) / 1000.0f;
        const float second = rng() % 4 ? kValues[rng() % 14] : float(rng() % 1001) / 1000.0f;
        static const uint32_t kFlags[] = {0, 1, 0x100, 0x101, 0xffffff00};
        const uint32_t r = CallPlain<Fn>(ctx, original, 0x26e080, Code(&A::BandCode), first, second, kFlags[rng() % 5]);
        drawfx::Note("band", r & 0xffff);
    });
}
