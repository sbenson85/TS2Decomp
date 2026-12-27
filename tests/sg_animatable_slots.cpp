// Differential tests of nTSSG::cAnimatable's event slots, world placement, factory and deleting destructor (lane 261127f;
// src/sg/AnimatableEventSlots.cpp, AnimatablePlacement.cpp, AnimatableLifetime.cpp) on the shared fixture
// tests/sg_animatable_fx.h. The original's body against ours patched over it:
//
//   SG_AnimatableSlots_QueueEvent          0x26cae0  cIAnimatable 1, `this` the block + 0x1bc
//   SG_AnimatableSlots_FindActionEvent     0x26fdd0  cIAnimatable 29, `this` the block + 0x1bc (unused)
//   SG_AnimatableSlots_DumpChannels        0x26faf0  cIAnimatable 30, `this` the block + 0x1bc
//   SG_AnimatableSlots_SyncPlacement       0x270570  cIObject 84, through its vtordisp thunk 0x270566
//   SG_AnimatableSlots_WorldPosition       0x270b60  primary 38, `this` the block
//   SG_AnimatableSlots_WorldHeading        0x2709e0  primary 39, `this` the block
//   SG_AnimatableSlots_Create              0x2705e0  the COM director's factory (no arguments)
//   SG_AnimatableSlots_DeletingDestructor  0x26be40  primary 0, `this` the block
//
// Stood in on both sides, logging every argument: RecordAnimationTrack 0x26cbe0 (ours, verified; its 30 words: the
// texts by content, the sim and owner as pointers, the rest as they are), DumpAnimationChannels 0xae3050 (ours), the
// cObject placement sync 0x25bed0 (ours: the face and the low byte of `apply`), the constructor 0x26b9d0 and destructor
// 0x26bc80 (the image's and ours, cAnimatable_Constructor / _Destructor, one stand-in each; their own test is
// tests/sg_animatable_class.cpp), operator new (the image's 0x824632 and ours, one stub) and the deletes
// (shape::DeleteRecorder).
//
// Fakes, each from a producer or consumer: the event listener at +0x1a0 (receiver class not established: its slot 3
// as QueueEvent calls it, a cIGZString* whose text is logged); the animation resource (cIAnimResource: 16 EventChannel,
// 36 Word0AsFloat; producer cAnimResourceConst 0xa111b0 / 0xa11190) and its event channel (cIEventChannel 6 KeyAt, 18
// FirstAfter, 19 FirstAtOrAfter, 21 FindValueText; producer cEventChannelConstProxy 0xa29340 ... 0xa29440, ret 4, 8, 8,
// 0x14); the state service's clock (SgSystem 52, an object whose virtual base word 2 answers slot 11, the timer fake);
// the skeleton and root rotation nodes (sgfx nodes, GetWorldTransform 54 writing the drawn transform).
//
// Narrowings (written down for the report): QueueEvent's animation names are at most 15 characters (the image's
// std::string would allocate from the game's heap otherwise); SyncPlacement's `apply` reaches the sync with high
// garbage on the original side, so the stand logs its low byte (the callee reads a bool); FindActionEvent's `atStart`
// likewise (the body reads its low byte); the factory's throwing paths (operator new's bad_alloc, a throwing
// constructor) cannot run in the harness; WorldHeading's float is compared as bits. The factory's constructor always
// returns the memory it was handed (a constructor returns `this`; until lane 261127v the stand-in also returned null,
// which no constructor does: our factory, a C++ new-expression, cannot see the constructor's eax).
#include "free_recorder.h"
#include "sg_animatable_fx.h"

#include "sg/AnimTrackRecords.h"
#include "sg/SGUtilities.h"
#include "sg/cAnimatable.h"
#include "sg/cAnimatableFaces.h"
#include "sg/cObjectPlacement.h"

#include <windows.h>

#include <cmath>
#include <cstring>
#include <limits>
#include <new>
#include <utility>

namespace {

using animfx::gw;
using drawfx::Fake;
using drawfx::Ret;
using A = nTSSG::animatable_faces::cAnimatableAdapters;

template <class G> const void *Code(G g) { return reinterpret_cast<const void *>(g); }

constexpr unsigned kSeeds = 160;
const uint32_t kBools[] = {0, 1, 0x100, 0x101, 0xffffff00, 0xffffff01};
constexpr uint32_t kQueueFace = 0x1bc, kObjectFace = 0x1b0;
constexpr uint32_t kCustomQueueIid = 0xfb87c2b9;

uint32_t Bits(float f)
{
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}
float FloatOf(uint32_t v)
{
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}
uint32_t Word(std::mt19937 &rng, std::initializer_list<uint32_t> values)
{
    return rng() % 5 ? values.begin()[rng() % values.size()] : rng();
}
const float kNaN = std::numeric_limits<float>::quiet_NaN(), kInf = std::numeric_limits<float>::infinity();
float AnyFloat(std::mt19937 &rng)
{
    static const float kFloats[] = {0.0f, -0.0f, 1.0f, 0.5f, 0.25f, 2.0f, -1.0f, 100.0f, 1e-30f, -1e-30f, kNaN, kInf};
    return rng() % 6 ? kFloats[rng() % std::size(kFloats)] : float(int32_t(rng() % 2001) - 1000) / 64.0f;
}

// ---- the extra fakes ----
// The listener at +0x1a0: QueueEvent's slot 3, one cIGZString (ret not checked: its class is not established).
inline constexpr auto kListenerSlots = [] {
    auto r = animfx::NoneSlots<4>();
    r[3] = {1, Ret::Int, true, "OnAnimation", "S"};
    return r;
}();
inline constexpr drawfx::Iface kListener{"AnimListener", 4, kListenerSlots.data(), false, drawfx::kTestTable};
// cIAnimResource (sg/cAnimResourceConst.h; producer cAnimResourceConst 16 0xa111b0, 36 0xa11190).
inline constexpr auto kResourceSlots = [] {
    auto r = animfx::NoneSlots<37>();
    r[16] = {0, Ret::Int, true, "EventChannel", ""};
    r[36] = {0, Ret::Float, true, "Word0AsFloat", ""};
    return r;
}();
inline constexpr drawfx::Iface kResource{"cIAnimResource", 37, kResourceSlots.data(), false, drawfx::kTestTable};
// cIEventChannel (sg/cEventChannel.h; producer cEventChannelConstProxy).
inline constexpr auto kChannelSlots = [] {
    auto r = animfx::NoneSlots<23>();
    r[6] = {1, Ret::Int, true, "KeyAt", "u"};
    r[18] = {2, Ret::Int, true, "FirstAfter", "fu"};
    r[19] = {2, Ret::Int, true, "FirstAtOrAfter", "fu"};
    r[21] = {5, Ret::Int, true, "FindValueText", "ussub"};
    return r;
}();
inline constexpr drawfx::Iface kChannel{"cIEventChannel", 23, kChannelSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kKeySlots = animfx::NoneSlots<4>();
inline constexpr drawfx::Iface kKey{"cIEventKey", 4, kKeySlots.data(), false, drawfx::kTestTable};

Fake gListener, gListener2, gResource, gChannel, gKey, gClockOwn;
animfx::VbObj gClock; // the state service's slot 52 object: virtual base word 2 the timer fake
float gOut[4];        // WorldPosition's out (and a guard word)

void Build(uint32_t seed, drawfx::Cells &cells, const animfx::Thunk *thunks, unsigned count, unsigned face)
{
    animfx::BuildWorld(seed, cells, thunks, count, face);
    gListener.Reset<kListener>(400);
    gListener2.Reset<kListener>(405);
    gResource.Reset<kResource>(401);
    gChannel.Reset<kChannel>(402);
    gKey.Reset<kKey>(403);
    gClockOwn.Reset<animfx::kOpaque>(404);
    std::memset(&gClock, 0, sizeof gClock);
    animfx::InitVb(gClock, &gClockOwn, nullptr, &gw.timer);
    drawfx::AddRange(&gClock, sizeof gClock, 0x7d000000);
    gw.state.Returns(52, &gClock);
    std::memset(gOut, 0xa5, sizeof gOut);
    drawfx::AddRange(gOut, sizeof gOut, 0x7e000000);
}
void BuildFace(uint32_t seed, drawfx::Cells &cells)
{
    static constexpr animfx::Thunk kNoThunk[] = {{0, 0}};
    Build(seed, cells, kNoThunk, 1, animfx::kAnimFace);
}
void BuildSync(uint32_t seed, drawfx::Cells &cells)
{
    static constexpr animfx::Thunk kThunks[] = {{0x270566, 0}};
    Build(seed, cells, kThunks, 1, animfx::kObjFace);
}

// Calls a body at its RVA with `this` = the block + `offset` (ours patched over it).
template <class Fn, class... Args>
auto CallAt(difftest::Context &ctx, bool original, uint32_t bodyRva, const void *adapter, uint32_t offset, Args... args)
{
    std::optional<shape::CodePatch> patch;
    if (!original) patch.emplace(bodyRva, adapter);
    return ctx.Original<Fn>(bodyRva)(static_cast<void *>(gw.block + offset), args...);
}

template <class Run> void Check(difftest::Context &ctx, const char *what, void (*build)(uint32_t, drawfx::Cells &), Run &&run)
{
    sgfx::CheckSides(ctx, what, kSeeds, build, [&](bool original, std::mt19937 &rng) {
        const unsigned calls = 1 + rng() % 3;
        for (unsigned k = 0; k < calls; ++k) {
            run(original, rng);
            animfx::NoteState();
            drawfx::Note("listener refs", {uint32_t(gListener.refs), uint32_t(gListener2.refs)});
        }
    });
}

// ---- QueueEvent ----
template <size_t> using W = uint32_t;
constexpr unsigned kRecordWords = 30;
// RecordAnimationTrack's words: 0, 1 and 9 texts, 2 the sim and 3 the owner pointers, the rest data.
template <class Seq> struct Words;
template <size_t... I> struct Words<std::index_sequence<I...>> {
    using QueueFn = void(__thiscall *)(void *, W<I>...);
    static void __cdecl Record(W<I>... a)
    {
        const uint32_t w[] = {a...};
        sgfx::NoteText("record animation", reinterpret_cast<const char *>(uintptr_t(w[0])));
        sgfx::NoteText("record tag", reinterpret_cast<const char *>(uintptr_t(w[1])));
        sgfx::NoteText("record type", reinterpret_cast<const char *>(uintptr_t(w[9])));
        drawfx::Note("record objects", {drawfx::Ptr(w[2]), drawfx::Ptr(w[3])});
        for (unsigned i = 4; i < kRecordWords; ++i)
            if (i != 9) drawfx::Note("record word", {i, w[i]});
    }
    static void Queue(QueueFn fn, void *self, const uint32_t (&w)[kRecordWords]) { fn(self, w[I]...); }
};
using Words30 = Words<std::make_index_sequence<kRecordWords>>;

const char *const kNames[] = {"", "a", "walk", "a2o-sit-start", "123456789012345"};
const char *const kTags[] = {"", "tag", "x-y"};
const char *const kTypes[] = {"", "loop", "foo"};

// ---- FindActionEvent ----
uint32_t gFirst;
int32_t gFound;
uint32_t FirstAny(Fake &, const uint32_t *) { return gFirst; }

// ---- DumpChannels ----
unsigned gCustomMode; // FindExtension of the custom queue: 0 true written, 1 false nothing, 2 false written
uint32_t FindCustom(Fake &self, const uint32_t *a)
{
    if (a[0] != kCustomQueueIid) return animfx::FindExtension(self, a);
    if (gCustomMode == 1) return 0;
    ++gw.customBase.refs;
    *reinterpret_cast<void **>(uintptr_t(a[1])) = &gw.objs.custom;
    return gCustomMode == 0;
}
void __cdecl StandDump(void *queue) { drawfx::Note("dump channels", drawfx::Ptr(queue)); }

// ---- SyncPlacement ----
void __fastcall StandSync(void *face, void *, uint32_t apply)
{
    drawfx::Note("sync placement", {drawfx::Ptr(face), apply & 0xff});
}

// ---- placement ----
float gTransform[3][7]; // 0 the skeleton, 1 the root rotation node, 2 the object's own
uint32_t Transform(unsigned which, const uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gTransform[which], sizeof gTransform[which]);
    return a[0];
}
uint32_t SkeletonTransform(Fake &, const uint32_t *a) { return Transform(0, a); }
uint32_t RootTransform(Fake &, const uint32_t *a) { return Transform(1, a); }
uint32_t ObjectTransform(Fake &, const uint32_t *a) { return Transform(2, a); }
// Quaternion parts: exact ties (the zero rotation, equal parts), the unit rotations about each axis, NaN.
float QuaternionPart(std::mt19937 &rng)
{
    static const float kParts[] = {0.0f, -0.0f, 1.0f, -1.0f, 0.5f, -0.5f, 0.70710678f, -0.70710678f, kNaN, 0.25f};
    return rng() % 4 ? kParts[rng() % std::size(kParts)] : float(int32_t(rng() % 2001) - 1000) / 1000.0f;
}
void DrawPlacement(std::mt19937 &rng)
{
    gw.findMode = rng() % 4 ? 0 : 1 + rng() % 2;
    gw.foundQueue.Returns(74, rng() % 4 ? static_cast<void *>(&gw.node[0]) : nullptr);
    gw.foundQueue.Returns(75, rng() % 4 ? static_cast<void *>(&gw.node[1]) : nullptr);
    for (auto &t : gTransform) {
        for (unsigned i = 0; i < 3; ++i) t[i] = AnyFloat(rng);
        const unsigned shape = rng() % 4;
        for (unsigned i = 3; i < 7; ++i) t[i] = QuaternionPart(rng);
        if (shape == 0) t[3] = t[4] = t[5] = t[6]; // equal parts
        if (shape == 1) t[3] = t[4] = t[5] = t[6] = 0.0f;
    }
    gw.node[0].On(54, &SkeletonTransform);
    gw.node[1].On(54, &RootTransform);
    gw.object.On(54, &ObjectTransform);
    gw.object.ReturnsFloat(121, AnyFloat(rng));
}

// ---- the factory ----
alignas(8) uint8_t gNewBlock[0x200];
int32_t gCtorVbt[4];
bool gNewArmed, gNewNull;
DWORD gNewThread;
void *__cdecl NewStub(size_t n)
{
    if (gNewArmed && GetCurrentThreadId() == gNewThread) {
        gNewArmed = false; // one allocation a call; the log's own allocations below are the test's
        drawfx::Note("new", uint32_t(n));
        return gNewNull ? nullptr : gNewBlock;
    }
    void *const p = difftest::UnwatchedMalloc(n ? n : 1);
    if (!p) throw std::bad_alloc();
    return p;
}
void *__fastcall StandConstruct(void *memory, void *, uint32_t mostDerived)
{
    drawfx::Note("construct", {drawfx::Ptr(memory), mostDerived});
    *reinterpret_cast<int32_t **>(static_cast<uint8_t *>(memory) + 4) = gCtorVbt;
    return memory;
}

// ---- the deleting destructor ----
void __fastcall StandDestruct(void *object, void *) { drawfx::Note("destruct", drawfx::Ptr(object)); }
bool KeepBlock(void *p) { return p == gw.block || p == gNewBlock; }

} // namespace

DIFF_TEST(SG_AnimatableSlots_QueueEvent, 0x26cae0)
{
    shape::StandIn record{0x26cbe0, &nTSSG::RecordAnimationTrack, &Words30::Record};
    Check(ctx, "QueueEvent", &BuildFace, [&](bool original, std::mt19937 &rng) {
        const unsigned listener = rng() % 3;
        void *const at = listener == 0 ? nullptr : listener == 1 ? static_cast<void *>(&gListener) : &gListener2;
        std::memcpy(gw.block + nTSSG::cAnimatableMembers::kEventListener, &at, 4);
        uint32_t w[kRecordWords];
        for (uint32_t &v : w) v = Word(rng, {0, 1, 0x100, 0xffffffffu, 0x80000000u});
        w[0] = drawfx::P(kNames[rng() % std::size(kNames)]);
        w[1] = drawfx::P(kTags[rng() % std::size(kTags)]);
        w[2] = rng() % 4 ? drawfx::P(&gw.owner) : 0;
        w[3] = rng() % 4 ? drawfx::P(&gw.other) : 0;
        w[5] = rng() % 2 ? 0 : Word(rng, {1, 0x100, 0xffffff00u, 0xffffffffu});
        w[9] = drawfx::P(kTypes[rng() % std::size(kTypes)]);
        std::optional<shape::CodePatch> patch;
        if (!original) patch.emplace(0x26cae0, Code(&A::QueueEvent));
        Words30::Queue(ctx.Original<Words30::QueueFn>(0x26cae0), gw.block + kQueueFace, w);
    });
}

DIFF_TEST(SG_AnimatableSlots_FindActionEvent, 0x26fdd0)
{
    using Fn = void *(__thiscall *)(void *, void *, float, float, uint32_t);
    Check(ctx, "FindActionEvent", &BuildFace, [&](bool original, std::mt19937 &rng) {
        gResource.ReturnsFloat(36, AnyFloat(rng));
        gResource.Returns(16, rng() % 6 ? static_cast<void *>(&gChannel) : nullptr);
        gFirst = Word(rng, {0, 1, 2, 5, 0x7fffffffu, 0x80000000u, 0x80000001u, 0xffffffffu});
        gChannel.On(18, &FirstAny);
        gChannel.On(19, &FirstAny);
        gChannel.Returns(21, Word(rng, {0xffffffffu, 0, 3, 0xfffffffeu}));
        gChannel.Returns(6, rng() % 4 ? static_cast<void *>(&gKey) : nullptr);
        void *const animation = rng() % 8 ? static_cast<void *>(&gResource) : nullptr;
        const float position = AnyFloat(rng), speed = AnyFloat(rng);
        void *const key = CallAt<Fn>(ctx, original, 0x26fdd0, Code(&A::FindActionEvent), kQueueFace, animation, position,
                                     speed, kBools[rng() % 6]);
        drawfx::Note("key", drawfx::Ptr(key));
    });
}

DIFF_TEST(SG_AnimatableSlots_DumpChannels, 0x26faf0)
{
    using Fn = void(__thiscall *)(void *, uint32_t);
    shape::StandIn dump{0xae3050, &nGZSceneGraph::DumpAnimationChannels, &StandDump};
    Check(ctx, "DumpChannels", &BuildFace, [&](bool original, std::mt19937 &rng) {
        gCustomMode = rng() % 3;
        gw.object.On(24, &FindCustom);
        if (rng() % 4 == 0) *GameAddress<uint32_t>(animfx::kStateCell) = 0; // asked of the framework again
        gw.timer.Returns(11, rng());
        CallAt<Fn>(ctx, original, 0x26faf0, Code(&A::DumpChannels), kQueueFace, rng());
        drawfx::Note("custom refs", uint32_t(gw.customBase.refs));
    });
}

DIFF_TEST(SG_AnimatableSlots_SyncPlacement, 0x270570)
{
    using Fn = void(__thiscall *)(void *, uint32_t);
    shape::StandIn sync{0x25bed0, &nTSSG::cObjectPlacementBodies::SyncPlacement, &StandSync};
    Check(ctx, "SyncPlacement", &BuildSync, [&](bool original, std::mt19937 &rng) {
        gw.owner.Returns(92, rng() % 2 ? "name" : nullptr);
        animfx::Call<Fn>(ctx, original, 0x270570, Code(&A::SyncPlacement), kBools[rng() % 6]);
    });
}

DIFF_TEST(SG_AnimatableSlots_WorldPosition, 0x270b60)
{
    using Fn = float *(__thiscall *)(void *, float *);
    Check(ctx, "WorldPosition", &BuildFace, [&](bool original, std::mt19937 &rng) {
        DrawPlacement(rng);
        std::memset(gOut, 0xa5, sizeof gOut);
        float *const r = CallAt<Fn>(ctx, original, 0x270b60, Code(&A::WorldPosition), 0, gOut);
        drawfx::Note("position", {drawfx::Ptr(r), Bits(gOut[0]), Bits(gOut[1]), Bits(gOut[2]), Bits(gOut[3])});
    });
}

DIFF_TEST(SG_AnimatableSlots_WorldHeading, 0x2709e0)
{
    using Fn = float(__thiscall *)(void *);
    Check(ctx, "WorldHeading", &BuildFace, [&](bool original, std::mt19937 &rng) {
        DrawPlacement(rng);
        const float heading = CallAt<Fn>(ctx, original, 0x2709e0, Code(&A::WorldHeading), 0);
        drawfx::Note("heading", Bits(heading));
    });
}

DIFF_TEST(SG_AnimatableSlots_Create, 0x2705e0)
{
    using Fn = void *(__cdecl *)();
    shape::CodePatch newImage{0x824632u, reinterpret_cast<const void *>(&NewStub)};
    shape::CodePatch newOurs{reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                             reinterpret_cast<const void *>(&NewStub)};
    shape::StandIn construct{0x26b9d0u, &cAnimatable_Constructor, &StandConstruct};
    Check(ctx, "Create", &BuildFace, [&](bool original, std::mt19937 &rng) {
        drawfx::AddRange(gNewBlock, sizeof gNewBlock, 0x7f000000);
        std::memset(gNewBlock, 0, sizeof gNewBlock);
        // Narrowing (lane 261208b): no failed allocation. 0x2705e0 answers null when operator new does; ours throws
        // instead, so the game's check is not kept.
        gNewNull = false;
        rng(); // the draw the null case used, so the later draws are unchanged
        gCtorVbt[0] = -4;
        gCtorVbt[1] = 0x1a4;
        gCtorVbt[2] = int32_t(Word(rng, {0x1ac, 0, 0x100, 0xfffffffcu}) & 0x1fc);
        gCtorVbt[3] = 0x1b8;
        std::optional<shape::CodePatch> patch;
        if (!original) patch.emplace(0x2705e0, Code(&A::Create));
        gNewThread = GetCurrentThreadId();
        gNewArmed = true;
        void *const made = ctx.Original<Fn>(0x2705e0)();
        gNewArmed = false;
        drawfx::Note("made", drawfx::Ptr(made));
    });
}

DIFF_TEST(SG_AnimatableSlots_DeletingDestructor, 0x26be40)
{
    using Fn = void *(__thiscall *)(void *, uint32_t);
    shape::StandIn destruct{0x26bc80u, &cAnimatable_Destructor, &StandDestruct};
    Check(ctx, "DeletingDestructor", &BuildFace, [&](bool original, std::mt19937 &rng) {
        shape::DeleteRecorder deletes;
        deletes.Keep(&KeepBlock);
        const uint32_t flags = kBools[rng() % 6] | (rng() % 4 == 0 ? 2u : 0u);
        std::optional<shape::CodePatch> patch;
        if (!original) patch.emplace(0x26be40, Code(&A::DeletingDestructor));
        deletes.Begin();
        void *const r = ctx.Original<Fn>(0x26be40)(static_cast<void *>(gw.block), flags);
        deletes.End();
        drawfx::Note("returned", drawfx::Ptr(r));
        drawfx::Note("deletes", uint32_t(deletes.Count()));
        for (int i = 0; i < deletes.Count(); ++i)
            drawfx::Note("delete", {drawfx::Ptr(deletes.At(i).block), deletes.At(i).size});
    });
}
