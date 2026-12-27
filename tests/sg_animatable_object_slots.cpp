// Differential tests of nTSSG::cAnimatable's overrides of cObject's slots and its request list's Remove (lane 261127l;
// src/sg/AnimatableObjectSlots.cpp, src/sg/AnimatableRequestList.cpp) on the shared fixture tests/sg_animatable_fx.h.
// The original's body against ours patched over it, called through its classes' vtordisp thunks where it has them (the
// class and vtordisp drawn per seed), else at its RVA with `this` the face it is called on:
//
//   SG_AnimatableObjectSlots_Remove              0x271c80  cIAnimatable 3 (thunks 0x271c78, 0x285d44, 0x28cff3)
//   SG_AnimatableObjectSlots_SetFacing           0x272570  cIPlaceable 3, `this` the block + 0x70
//   SG_AnimatableObjectSlots_PutInContainerSlot  0x2725c0  cIPlaceable 5, `this` the block + 0x70
//   SG_AnimatableObjectSlots_MoveTo              0x272fa0  cIPlaceable 4, `this` the block + 0x70
//   SG_AnimatableObjectSlots_Activate            0x272610  aggregate 12 (thunks 0x272605, 0x2872b6)
//   SG_AnimatableObjectSlots_Detach              0x273000  aggregate 6 (thunk 0x272fed)
//   SG_AnimatableObjectSlots_RunPrimitive        0x273150  aggregate 15 (thunk 0x273144)
//   SG_AnimatableObjectSlots_OnPostEvent         0x273e60  cIObject 87 (thunks 0x273e49, 0x28764b, 0x28de9e)
//   SG_AnimatableObjectSlots_OnEvent             0x273f20  cIObject 86 (thunks 0x273f0e, 0x287675, 0x28dec8)
//   SG_AnimatableObjectSlots_EventFraction       0x273d30  primary 21, `this` the block
//
// Stood in on both sides, logging every argument: cObject's bodies these adapters hand on to (ours, verified):
// SetFacing 0x25fa20, MoveTo 0x261070, PutInContainerSlot 0x25fc20, Activate 0x25fef0, Detach 0x261480 and
// RunPrimitive 0x2616c0 (which answers a drawn word).
//
// Fakes beyond the fixture's (each slot's argument count from the disassembly of its caller): the primary's 19, 27 (no
// arguments), 29-34 (the element and the operands) and 37; the owner's 102 and 103 (no arguments); the choreography
// requests' 6 Cancel and 28 Node; the queue's 0 Stop, 1 Update (five words), 13 CancelDone, 37 PlaceSkeletonAt (seven
// floats) and 54; the manager's 7 RemoveQueue, 14 Timer and 15 IndexOfQueue; the globals (cell 0x10cc288, slot 3
// GetSimulator) and the field's slot 14 (receiver class not established); the behaviour node (3 GetOpcode, 16 GetParam);
// the animation resource (16 EventChannel, 36 its length), its event channel (6 KeyAt, 13 Count, 22 FindValueNumber)
// and a key (11, its time).
//
// Narrowings (written down for the report): Remove's request is not null, and OnEvent's queue is found when `kind` is
// set, OnPostEvent's custom queue is always written, EventFraction's animation is not null and its channel's KeyAt
// answers a key (the original dereferences each unchecked; the game's objects always have them); RunPrimitive's globals
// are always there (the game makes them at startup) and its answer, a bool in al, is compared by its low byte; the
// floats EventFraction answers are compared as bits.
#include "sg_animatable_fx.h"

#include "sg/cAnimatableFaces.h"
#include "sg/cObjectPlacement.h"
#include "sg/cObjectPrimitives.h"

#include <cmath>
#include <cstring>
#include <limits>

namespace {

using animfx::gw;
using animfx::Thunk;
using drawfx::Fake;
using drawfx::Ret;
using A = nTSSG::animatable_faces::cAnimatableAdapters;
using nTSSG::cObjectPlacementBodies;
using nTSSG::cObjectPrimitivesBodies;

template <class G> const void *Code(G g) { return reinterpret_cast<const void *>(g); }

constexpr unsigned kSeeds = 120;
const uint32_t kBools[] = {0, 1, 0x100, 0x101, 0xffffff00, 0xffffff01};
constexpr uint32_t kVectorAt = 0x138, kPlacedAt = 0x17c, kPlaceableFace = 0x70;
constexpr uint32_t kCustomQueueIid = 0xfb87c2b9;
constexpr uint32_t kGlobalsCell = 0x10cc288;

uint32_t Bits(float f)
{
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}
uint32_t Word(std::mt19937 &rng, std::initializer_list<uint32_t> values)
{
    return rng() % 5 ? values.begin()[rng() % values.size()] : rng();
}
const float kNaN = std::numeric_limits<float>::quiet_NaN(), kInf = std::numeric_limits<float>::infinity();
float AnyFloat(std::mt19937 &rng)
{
    static const float kFloats[] = {0.0f, -0.0f, 1.0f, 0.5f, 0.25f, 2.0f, -1.0f, 100.0f, 1e-30f, -1e-30f, kNaN, kInf, -kInf};
    return rng() % 6 ? kFloats[rng() % std::size(kFloats)] : float(int32_t(rng() % 2001) - 1000) / 64.0f;
}

// ---- the tables (the fixture's slots these bodies call, plus their own) ----
// cAnimatable's primary (sg/cIAnimatable.h cAnimatableOwnVirtuals): 19 RebindRequests (0x272610), 27 RefreshQueueNodes
// (0x272570 ...), 29-34 the animation primitives (0x273150: the element, the operands), 37 ClearRequests (0x273000).
inline constexpr auto kPrimarySlots = [] {
    auto r = animfx::NoneSlots<44>();
    r[19] = {0, Ret::Int, true, "RebindRequests", ""};
    r[27] = {0, Ret::Int, true, "RefreshQueueNodes", ""};
    r[29] = {2, Ret::Int, true, "StartNamedAnimation", "aa"};
    r[30] = {2, Ret::Int, true, "PlayAnimation", "aa"};
    r[31] = {2, Ret::Int, true, "StartKeyedAnimation", "aa"};
    r[32] = {2, Ret::Int, true, "StopAnimations", "aa"};
    r[33] = {2, Ret::Int, true, "StartLookAt", "aa"};
    r[34] = {2, Ret::Int, true, "Reach", "aa"};
    r[37] = {0, Ret::Int, true, "ClearRequests", ""};
    return r;
}();
inline constexpr drawfx::Iface kPrimary{"cAnimatable", 44, kPrimarySlots.data(), false, drawfx::kTestTable};
// The owner, a cTSObject: 92 GetName, 102 / 103 as 0x273150 calls them (no arguments, the answer unused).
inline constexpr auto kOwnerSlots = [] {
    auto r = animfx::NoneSlots<130>();
    r[92] = {0, Ret::Int, true, "GetName", ""};
    r[102] = {0, Ret::Int, true, "vf102", ""};
    r[103] = {0, Ret::Int, true, "vf103", ""};
    return r;
}();
inline constexpr drawfx::Iface kOwner{"cTSObject", 130, kOwnerSlots.data(), false, drawfx::kTestTable};
// cIChoreoRequest (sg/cIChoreoRequest.h): 28 Node, 6 Cancel as Remove 0x271c80 calls them.
inline constexpr auto kChoreoSlots = [] {
    auto r = animfx::NoneSlots<61>();
    r[6] = {0, Ret::Int, true, "Cancel", ""};
    r[28] = {0, Ret::Int, true, "Node", ""};
    return r;
}();
inline constexpr drawfx::Iface kChoreo{"cIChoreoRequest", 61, kChoreoSlots.data(), false, drawfx::kTestTable};
// cIChoreoQueue (sg/cIChoreoQueue.h): 0 Stop (0x273000), 1 Update, 13 CancelDone, 54 GetManager (0x273f20), 37
// PlaceSkeletonAt (0x273e60, the transform at block + 0x17c).
inline constexpr auto kQueueSlots = [] {
    auto r = animfx::NoneSlots<84>();
    r[0] = {1, Ret::Int, true, "Stop", "b"};
    r[1] = {5, Ret::Int, true, "Update", "uuuuu"};
    r[13] = {0, Ret::Int, true, "CancelDone", ""};
    r[37] = {1, Ret::Int, true, "PlaceSkeletonAt", "F7a"};
    r[54] = {0, Ret::Int, true, "GetManager", ""};
    return r;
}();
inline constexpr drawfx::Iface kQueue{"cIChoreoQueue", 84, kQueueSlots.data(), false, drawfx::kTestTable};
// cIAnimManager (sg/cIAnimManager.h): 7 RemoveQueue, 15 IndexOfQueue (0x273000), 14 Timer (0x273f20).
inline constexpr auto kManagerSlots = [] {
    auto r = animfx::NoneSlots<16>();
    r[7] = {1, Ret::Int, true, "RemoveQueue", "a"};
    r[14] = {0, Ret::Int, true, "Timer", ""};
    r[15] = {1, Ret::Int, true, "IndexOfQueue", "a"};
    return r;
}();
inline constexpr drawfx::Iface kManager{"cIAnimManager", 16, kManagerSlots.data(), false, drawfx::kTestTable};
// The game's globals (ts/cTSGlobals.h, cell 0x10cc288): 3 GetSimulator; the field's slot 14 (receiver not established:
// its answer's bit 0 read).
inline constexpr auto kGlobalsSlots = [] {
    auto r = animfx::NoneSlots<4>();
    r[3] = {0, Ret::Int, true, "GetSimulator", ""};
    return r;
}();
inline constexpr drawfx::Iface kGlobals{"cITSGlobals", 4, kGlobalsSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kFieldSlots = [] {
    auto r = animfx::NoneSlots<15>();
    r[14] = {0, Ret::Int, true, "Field20Slot14", ""};
    return r;
}();
inline constexpr drawfx::Iface kField{"Field20", 15, kFieldSlots.data(), false, drawfx::kTestTable};
// The behaviour node (simantics/cTSBehaviorNode.h): 3 GetOpcode (read as a 16-bit word), 16 GetParam.
inline constexpr auto kNodeSlots = [] {
    auto r = animfx::NoneSlots<17>();
    r[3] = {0, Ret::Int, true, "GetOpcode", ""};
    r[16] = {0, Ret::Int, true, "GetParam", ""};
    return r;
}();
inline constexpr drawfx::Iface kNode{"cTSBehaviorNode", 17, kNodeSlots.data(), false, drawfx::kTestTable};
// cIAnimResource (sg/cAnimResourceConst.h): 16 EventChannel, 36 the length.
inline constexpr auto kResourceSlots = [] {
    auto r = animfx::NoneSlots<37>();
    r[16] = {0, Ret::Int, true, "EventChannel", ""};
    r[36] = {0, Ret::Float, true, "Word0AsFloat", ""};
    return r;
}();
inline constexpr drawfx::Iface kResource{"cIAnimResource", 37, kResourceSlots.data(), false, drawfx::kTestTable};
// cIEventChannel (sg/cEventChannel.h): 6 KeyAt, 13 Count, 22 FindValueNumber (value type, key text, number, start,
// reverse).
inline constexpr auto kChannelSlots = [] {
    auto r = animfx::NoneSlots<23>();
    r[6] = {1, Ret::Int, true, "KeyAt", "u"};
    r[13] = {0, Ret::Int, true, "Count", ""};
    r[22] = {5, Ret::Int, true, "FindValueNumber", "usuub"};
    return r;
}();
inline constexpr drawfx::Iface kChannel{"cIEventChannel", 23, kChannelSlots.data(), false, drawfx::kTestTable};
// An event key: 11 its time (a float in st0; event_channel::KeyTime).
inline constexpr auto kKeySlots = [] {
    auto r = animfx::NoneSlots<12>();
    r[11] = {0, Ret::Float, true, "GetTime", ""};
    return r;
}();
inline constexpr drawfx::Iface kKey{"cIEventKey", 12, kKeySlots.data(), false, drawfx::kTestTable};

Fake gGlobals, gField, gNode, gResource, gChannel, gKey;
uint32_t gElem[4], gParams[4], gResult[2], gFacing[3];
float gPoint[4];

// The fixture's world, then this file's tables over the fakes the bodies reach (re-embedded where a face holds them).
void Build(uint32_t seed, drawfx::Cells &cells, const Thunk *thunks, unsigned count, unsigned face)
{
    animfx::BuildWorld(seed, cells, thunks, count, face);
    gw.primary.Reset<kPrimary>(300);
    gw.primary.Embed(gw.block);
    gw.owner.Reset<kOwner>(310);
    for (unsigned i = 0; i < animfx::kMaxRequests; ++i) gw.choreo[i].Reset<kChoreo>(340 + i);
    gw.foundQueue.Reset<kQueue>(360);
    gw.foundQueue.Embed(&gw.objs.found);
    gw.foundQueue.Returns(54, &gw.manager);
    gw.customQueue.Reset<kQueue>(372);
    gw.manager.Reset<kManager>(390);
    gw.manager.Returns(14, &gw.timer);
    gw.manager.Returns(15, uint32_t(-1));
    gGlobals.Reset<kGlobals>(700);
    gField.Reset<kField>(701);
    gNode.Reset<kNode>(702);
    gResource.Reset<kResource>(703);
    gChannel.Reset<kChannel>(704);
    gKey.Reset<kKey>(705);
    gGlobals.Returns(3, &gField);
    cells.Set(kGlobalsCell, &gGlobals);
    std::memset(gElem, 0xa1, sizeof gElem);
    std::memset(gParams, 0xa2, sizeof gParams);
    std::memset(gResult, 0xa3, sizeof gResult);
    std::memset(gFacing, 0xa4, sizeof gFacing);
    std::memset(gPoint, 0xa5, sizeof gPoint);
    drawfx::AddRange(gElem, sizeof gElem, 0x7d000000);
    drawfx::AddRange(gParams, sizeof gParams, 0x7e000000);
    drawfx::AddRange(gResult, sizeof gResult, 0x7f000000);
    drawfx::AddRange(gFacing, sizeof gFacing, 0x7a000000);
    drawfx::AddRange(gPoint, sizeof gPoint, 0x79000000);
}
template <const Thunk *T, unsigned N, unsigned Face> void BuildThunk(uint32_t seed, drawfx::Cells &cells)
{
    Build(seed, cells, T, N, Face);
}
void BuildPlain(uint32_t seed, drawfx::Cells &cells)
{
    static constexpr Thunk kNoThunk[] = {{0, 0}};
    Build(seed, cells, kNoThunk, 1, animfx::kAnimFace);
}

constexpr Thunk kRemoveThunks[] = {{0x271c78, 0}, {0x285d44, animfx::kLocomotableShift}, {0x28cff3, animfx::kPersonShift}};
constexpr Thunk kActivateThunks[] = {{0x272605, 0}, {0x2872b6, animfx::kLocomotableShift}};
constexpr Thunk kDetachThunks[] = {{0x272fed, 0}};
constexpr Thunk kPrimitiveThunks[] = {{0x273144, 0}};
constexpr Thunk kPostThunks[] = {{0x273e49, 0}, {0x28764b, animfx::kLocomotableShift}, {0x28de9e, animfx::kPersonShift}};
constexpr Thunk kEventThunks[] = {{0x273f0e, 0}, {0x287675, animfx::kLocomotableShift}, {0x28dec8, animfx::kPersonShift}};

// Calls a body at its RVA with `this` = the block + `offset` (ours patched over it).
template <class Fn, class... Args>
auto CallAt(difftest::Context &ctx, bool original, uint32_t bodyRva, const void *adapter, uint32_t offset, Args... args)
{
    std::optional<shape::CodePatch> patch;
    if (!original) patch.emplace(bodyRva, adapter);
    return ctx.Original<Fn>(bodyRva)(static_cast<void *>(gw.block + offset), args...);
}

template <class BuildFn, class Run> void Check(difftest::Context &ctx, const char *what, BuildFn build, Run &&run)
{
    sgfx::CheckSides(ctx, what, kSeeds, build, [&](bool original, std::mt19937 &rng) {
        const unsigned calls = 1 + rng() % 3;
        for (unsigned k = 0; k < calls; ++k) {
            run(original, rng);
            animfx::NoteState();
        }
    });
}

void DrawOwnerName(std::mt19937 &rng) { gw.owner.Returns(92, rng() % 2 ? "name" : nullptr); }

// ---- the vector at +0x138 (as tests/sg_animatable_requests.cpp lays it) ----
unsigned gFirst;
void LayVector(std::mt19937 &rng, unsigned count, unsigned room)
{
    gFirst = rng() % 3;
    for (unsigned i = 0; i < animfx::kMaxList; ++i)
        gw.list[i] = rng() % 6 ? &gw.objs.requests[rng() % animfx::kMaxRequests] : nullptr;
    const uint32_t words[3] = {drawfx::P(&gw.list[gFirst]), drawfx::P(&gw.list[gFirst + count]),
                               drawfx::P(&gw.list[gFirst + count + room])};
    std::memcpy(gw.block + kVectorAt, words, sizeof words);
    gw.listCount = count;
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
void BuildRemove(uint32_t seed, drawfx::Cells &cells)
{
    Build(seed, cells, kRemoveThunks, 3, animfx::kAnimFace);
    std::mt19937 rng(seed * 40503u + 61u);
    const unsigned count = rng() % 9;
    LayVector(rng, count, rng() % (animfx::kMaxList - 2 - count + 1));
}

// ---- the stand-ins for cObject's bodies (both sides) ----
void __fastcall StandSetFacing(void *placeable, void *, const int32_t *facing, uint32_t apply)
{
    drawfx::Note("cObject SetFacing", {drawfx::Ptr(placeable), drawfx::Ptr(facing), apply});
}
void __fastcall StandMoveTo(void *placeable, void *, const float *point, float height, uint32_t apply)
{
    drawfx::Note("cObject MoveTo", {drawfx::Ptr(placeable), drawfx::Ptr(point), Bits(height), apply});
}
void __fastcall StandPut(void *placeable, void *, ifaces::cTSObject *container, int32_t slot, uint32_t apply)
{
    drawfx::Note("cObject PutInContainerSlot", {drawfx::Ptr(placeable), drawfx::Ptr(container), uint32_t(slot), apply});
}
void __fastcall StandActivate(void *aggregate, void *, uint32_t unused)
{
    drawfx::Note("cObject Activate", {drawfx::Ptr(aggregate), unused});
}
void __fastcall StandDetach(void *aggregate, void *) { drawfx::Note("cObject Detach", drawfx::Ptr(aggregate)); }
uint8_t gPrimitiveAnswer;
uint8_t __fastcall StandRunPrimitive(void *aggregate, void *, void *elem, void *node, int32_t *result)
{
    drawfx::Note("cObject RunPrimitive",
                 {drawfx::Ptr(aggregate), drawfx::Ptr(elem), drawfx::Ptr(node), drawfx::Ptr(result)});
    return gPrimitiveAnswer;
}

// ---- Detach ----
bool gDeclineState;
uint32_t MaybeService(Fake &self, const uint32_t *a)
{
    if (gDeclineState && a[0] == animfx::kStateService) return 0;
    return animfx::GetSystemService(self, a);
}

// ---- OnEvent / OnPostEvent ----
float gTransform[7];
uint32_t ObjectTransform(Fake &, const uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gTransform, sizeof gTransform);
    return a[0];
}
void NotePlaced()
{
    uint32_t w[7];
    std::memcpy(w, gw.block + kPlacedAt, sizeof w);
    drawfx::Note("placed", {w[0], w[1], w[2], w[3], w[4], w[5], w[6]});
}
void DrawPlaced(std::mt19937 &rng)
{
    float t[7];
    for (float &f : t) f = AnyFloat(rng);
    std::memcpy(gw.block + kPlacedAt, t, sizeof t);
    for (float &f : gTransform) f = AnyFloat(rng);
}
bool gCustomCounted; // FindExtension of the custom queue: true answered, or false with it written (counted either way)
uint32_t FindCustom(Fake &self, const uint32_t *a)
{
    if (a[0] != kCustomQueueIid) return animfx::FindExtension(self, a);
    ++gw.customBase.refs;
    *reinterpret_cast<void **>(uintptr_t(a[1])) = &gw.objs.custom;
    return gCustomCounted;
}

} // namespace

DIFF_TEST(SG_AnimatableObjectSlots_Remove, 0x271c80)
{
    using Fn = void(__thiscall *)(void *, void *);
    Check(ctx, "Remove", &BuildRemove, [&](bool original, std::mt19937 &rng) {
        // A request in the vector (the first of its repeats is erased) or not in it; never null.
        uint32_t words[2];
        std::memcpy(words, gw.block + kVectorAt, sizeof words);
        void *request = &gw.objs.requests[rng() % animfx::kMaxRequests];
        if (words[1] > words[0] && rng() % 4) {
            void *const at = *reinterpret_cast<void **>(uintptr_t(words[0] + 4 * (rng() % ((words[1] - words[0]) / 4))));
            if (at) request = at;
        }
        for (unsigned i = 0; i < animfx::kMaxRequests; ++i) {
            gw.request[i].Returns(33, rng() % 4 ? static_cast<void *>(&gw.choreo[i]) : nullptr);
            gw.choreo[i].Returns(28, Word(rng, {0, 0, 1, 0x100, 0x80000000u}));
        }
        animfx::Call<Fn>(ctx, original, 0x271c80, Code(&A::Remove), request);
        NoteVector();
    });
}

DIFF_TEST(SG_AnimatableObjectSlots_SetFacing, 0x272570)
{
    using Fn = void(__thiscall *)(void *, const int32_t *, uint32_t);
    shape::StandIn body{0x25fa20, &cObjectPlacementBodies::SetFacing, &StandSetFacing};
    Check(ctx, "SetFacing", &BuildPlain, [&](bool original, std::mt19937 &rng) {
        DrawOwnerName(rng);
        const int32_t *const facing = rng() % 6 ? reinterpret_cast<const int32_t *>(gFacing) : nullptr;
        CallAt<Fn>(ctx, original, 0x272570, Code(&A::SetFacing), kPlaceableFace, facing, Word(rng, {0, 1, 0x100, 0x101}));
    });
}

DIFF_TEST(SG_AnimatableObjectSlots_PutInContainerSlot, 0x2725c0)
{
    using Fn = void(__thiscall *)(void *, void *, int32_t, uint32_t);
    shape::StandIn body{0x25fc20, &cObjectPlacementBodies::PutInContainerSlot, &StandPut};
    Check(ctx, "PutInContainerSlot", &BuildPlain, [&](bool original, std::mt19937 &rng) {
        DrawOwnerName(rng);
        void *const container = rng() % 4 ? static_cast<void *>(&gw.other) : nullptr;
        CallAt<Fn>(ctx, original, 0x2725c0, Code(&A::PutInContainerSlot), kPlaceableFace, container,
                   int32_t(Word(rng, {0, 1, 5, 0xffffffffu})), Word(rng, {0, 1, 0x100, 0x101}));
    });
}

DIFF_TEST(SG_AnimatableObjectSlots_MoveTo, 0x272fa0)
{
    using Fn = void(__thiscall *)(void *, const float *, float, uint32_t);
    shape::StandIn body{0x261070, &cObjectPlacementBodies::MoveTo, &StandMoveTo};
    Check(ctx, "MoveTo", &BuildPlain, [&](bool original, std::mt19937 &rng) {
        DrawOwnerName(rng);
        const float *const point = rng() % 6 ? gPoint : nullptr;
        CallAt<Fn>(ctx, original, 0x272fa0, Code(&A::MoveTo), kPlaceableFace, point, AnyFloat(rng),
                   Word(rng, {0, 1, 0x100, 0x101}));
    });
}

DIFF_TEST(SG_AnimatableObjectSlots_Activate, 0x272610)
{
    using Fn = void(__thiscall *)(void *, uint32_t);
    shape::StandIn body{0x25fef0, &cObjectPlacementBodies::Activate, &StandActivate};
    Check(ctx, "Activate", &BuildThunk<kActivateThunks, 2, animfx::kAggFace>, [&](bool original, std::mt19937 &rng) {
        DrawOwnerName(rng);
        animfx::Call<Fn>(ctx, original, 0x272610, Code(&A::Activate), rng());
    });
}

DIFF_TEST(SG_AnimatableObjectSlots_Detach, 0x273000)
{
    using Fn = void(__thiscall *)(void *);
    shape::StandIn body{0x261480, &cObjectPlacementBodies::Detach, &StandDetach};
    Check(ctx, "Detach", &BuildThunk<kDetachThunks, 1, animfx::kAggFace>, [&](bool original, std::mt19937 &rng) {
        gw.findMode = rng() % 4 ? 0 : 1 + rng() % 2;
        if (rng() % 3 == 0) *GameAddress<uint32_t>(animfx::kStateCell) = 0; // asked of the framework again
        gDeclineState = rng() % 4 == 0;
        gw.framework.On(5, &MaybeService);
        gw.state.Returns(51, rng() % 5 ? static_cast<void *>(&gw.manager) : nullptr);
        gw.manager.Returns(15, Word(rng, {0xffffffffu, 0xffffffffu, 0, 2, 0xfffffffeu}));
        animfx::Call<Fn>(ctx, original, 0x273000, Code(&A::Detach));
    });
}

DIFF_TEST(SG_AnimatableObjectSlots_RunPrimitive, 0x273150)
{
    using Fn = uint32_t(__thiscall *)(void *, void *, void *, int32_t *);
    shape::StandIn body{0x2616c0, &cObjectPrimitivesBodies::RunPrimitive, &StandRunPrimitive};
    Check(ctx, "RunPrimitive", &BuildThunk<kPrimitiveThunks, 1, animfx::kAggFace>, [&](bool original, std::mt19937 &rng) {
        // The opcodes around the animation ones (0x69-0x74), with high garbage now and then (read as a 16-bit word).
        uint32_t opcode = rng() % 6 ? 0x67 + rng() % 0x10 : rng();
        if (rng() % 4 == 0) opcode |= rng() << 16;
        gNode.Returns(3, opcode);
        gNode.Returns(16, gParams);
        gField.Returns(14, Word(rng, {0, 1, 0x100, 0x101, 0xfffffffeu, 0xffffffffu}));
        for (unsigned s = 29; s <= 34; ++s) gw.primary.Returns(s, Word(rng, {0, 1, 2, 0xffffffffu}));
        gPrimitiveAnswer = uint8_t(rng());
        std::memset(gResult, 0xa3, sizeof gResult);
        void *const elem = rng() % 6 ? static_cast<void *>(gElem) : nullptr;
        const uint32_t answer = animfx::Call<Fn>(ctx, original, 0x273150, Code(&A::RunPrimitive), elem,
                                                 static_cast<void *>(&gNode), reinterpret_cast<int32_t *>(gResult));
        drawfx::Note("answer", {answer & 0xff, gResult[0], gResult[1]});
    });
}

DIFF_TEST(SG_AnimatableObjectSlots_OnPostEvent, 0x273e60)
{
    using Fn = void(__thiscall *)(void *, const char *);
    Check(ctx, "OnPostEvent", &BuildThunk<kPostThunks, 3, animfx::kObjFace>, [&](bool original, std::mt19937 &rng) {
        DrawPlaced(rng);
        gCustomCounted = rng() % 2;
        gw.object.On(24, &FindCustom);
        animfx::Call<Fn>(ctx, original, 0x273e60, Code(&A::OnPostEvent), rng() % 2 ? "event" : nullptr);
        NotePlaced();
    });
}

DIFF_TEST(SG_AnimatableObjectSlots_OnEvent, 0x273f20)
{
    using Fn = int32_t(__thiscall *)(void *, uint32_t, const char *);
    Check(ctx, "OnEvent", &BuildThunk<kEventThunks, 3, animfx::kObjFace>, [&](bool original, std::mt19937 &rng) {
        DrawPlaced(rng);
        gw.object.On(54, &ObjectTransform);
        const uint32_t kind = kBools[rng() % std::size(kBools)];
        gw.findMode = (kind & 0xff) ? 0 : rng() % 3; // the queue found whenever it is used
        gw.foundQueue.Returns(54, rng() % 5 ? static_cast<void *>(&gw.manager) : nullptr);
        gw.manager.Returns(14, rng() % 5 ? static_cast<void *>(&gw.timer) : nullptr);
        gw.timer.Returns(11, Word(rng, {0, 1, 0x7fffff00u, 0xffffffffu}));
        const int32_t r = animfx::Call<Fn>(ctx, original, 0x273f20, Code(&A::OnEvent), kind, rng() % 2 ? "event" : nullptr);
        drawfx::Note("answer", uint32_t(r));
        NotePlaced();
    });
}

DIFF_TEST(SG_AnimatableObjectSlots_EventFraction, 0x273d30)
{
    using Fn = float(__thiscall *)(void *, void *, float, int32_t);
    Check(ctx, "EventFraction", &BuildPlain, [&](bool original, std::mt19937 &rng) {
        gResource.Returns(16, rng() % 6 ? static_cast<void *>(&gChannel) : nullptr);
        gResource.ReturnsFloat(36, AnyFloat(rng));
        gChannel.Returns(13, Word(rng, {0, 1, 2, 5, 0xffffffffu, 0x80000000u}));
        gChannel.Returns(22, Word(rng, {0xffffffffu, 0, 1, 3, 0xfffffffeu}));
        gChannel.Returns(6, &gKey);
        gKey.ReturnsFloat(11, AnyFloat(rng));
        const int32_t eventId = int32_t(Word(rng, {0x80000000u, 0, 1, 7, 0x7fffffffu}));
        const float f = CallAt<Fn>(ctx, original, 0x273d30, Code(&A::EventFraction), 0, static_cast<void *>(&gResource),
                                   AnyFloat(rng), eventId);
        drawfx::Note("fraction", Bits(f));
    });
}
