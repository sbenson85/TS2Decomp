// Differential tests of nTSSG::cAnimatable's small slots (lane 261127n; src/sg/AnimatableSmallSlots.cpp) on the shared
// fixture tests/sg_animatable_fx.h. The original's body against ours patched over it, called through every thunk that
// reaches it (the class and vtordisp drawn per seed), else at its RVA with `this` the face its table is on:
//
//   SG_AnimatableSmallSlots_QueryInterface     0x2740d0  persist 0 direct, adjustors 0x274128 / 0x274130 / 0x274138
//   SG_AnimatableSmallSlots_QueryInterfaceVt   0x2740d0  through the vtordisp thunks 0x2740a7 (aggregate face) and
//                                                        0x2740b5 (cIObject face)
//   SG_AnimatableSmallSlots_GetTypeInfo        0x2751a0  persist 4, `this` the block + 0xc
//   SG_AnimatableSmallSlots_IsKindOf           0x274bc0  cIObject 25 (thunk 0x274bac)
//   SG_AnimatableSmallSlots_RefreshQueueNodes  0x274200  primary 27, `this` the block
//   SG_AnimatableSmallSlots_SendEvent          0x276060  primary 28, `this` the block
//   SG_AnimatableSmallSlots_SetLastAnimation   0x274970  cIAnimatable 7 (thunks 0x27495c, 0x287c98, 0x28f6e1)
//   SG_AnimatableSmallSlots_SetEventListener   0x274860  cIAnimatable 8 (thunks 0x27484a, 0x287afe, 0x28e6bd)
//   SG_AnimatableSmallSlots_PredictAnimation   0x2752d0  cIAnimatable 11 (thunks 0x2751de, 0x2880dc, 0x290f05)
//   SG_AnimatableSmallSlots_AnimationKeyFor    0x2751f0  cIAnimatable 12 (thunks 0x2751d6, 0x2880ce, 0x290ef7)
//
// Stood in on both sides, logging every argument: cObject's QueryInterface 0x2639b0 (answers a drawn bool, writes its
// out now and then), GetTypeInfo 0x269c30 (writes three drawn words, answers a pointer other than `out`, so the body's
// answer is told apart) and IsKindOf 0x2673d0 (a drawn bool); all three ours, verified (sg/cObjectClass.h,
// sg/cObjectSkins.h). AnimatedFaceOf 0xae1ed0 runs as it is on each side (the image's and ours, verified).
//
// Fakes beyond the fixture's: the aggregate face with AddRef / Release (QueryInterface's count, as 0x2740d0 calls slot
// 1); cIObject 86 OnEvent (kind, text) and 87 OnPostEvent (text) as 0x276060 calls them (their bodies 0x273f20 and
// 0x273e60 take those arguments, ret 8 and 4); the event listeners (cIGZUnknown, slots 1 and 2 as 0x274860 calls them).
// For slots 11 and 12: the scene graph system widened to slot 71 (the gate, drawn with junk above al), the animation
// system at +0x178 with slot 23 RecordPredictive (both keys and names noted), the cRZString at +0x158 embedded with
// slot 5 ToChar (a drawn name), the request (29 GetAnimName, 34 GetAnimation, 35 GetAnimationKey writing drawn words)
// and the animation (59 FlagBit1, junk above al).
//
// Narrowings (written down for the report): QueryInterface's persist face is never that of a null object (the cast's
// null test would answer null, then the AddRef reads through it: the original crashes too); bool answers (al) are
// compared by their low byte; SetLastAnimation's names fit the string's capacity (the image's std::string would grow
// from the game's heap, a trap in the harness), so a growing assign is not run.
#include "sg_animatable_fx.h"

#include "sg/SGNodeInterfaces.h"
#include "sg/cAnimatableFaces.h"
#include "sg/cObjectClass.h"
#include "sg/cObjectSkins.h"

#include <cstring>
#include <new>
#include <string>

namespace {

using animfx::gw;
using animfx::Thunk;
using drawfx::Fake;
using drawfx::Ret;
using A = nTSSG::animatable_faces::cAnimatableAdapters;

template <class G> const void *Code(G g) { return reinterpret_cast<const void *>(g); }

constexpr unsigned kSeeds = 160;
constexpr uint32_t kIidAnimatable = 0x5d4f2bc3, kIidObject = 0x7d4f2bb8;
constexpr uint32_t kOutFill = 0x0badf00d;

uint32_t Word(std::mt19937 &rng, std::initializer_list<uint32_t> values)
{
    return rng() % 5 ? values.begin()[rng() % values.size()] : rng();
}
uint32_t PtrOr0(uint32_t v) { return v ? drawfx::Ptr(v) : 0; }

// ---- the tables ----
// The aggregate face (cIEdithObjectAggregate): AddRef and Release, as QueryInterface 0x2740d0 calls slot 1.
inline constexpr auto kAggregateSlots = [] {
    auto r = animfx::NoneSlots<16>();
    r[0] = {2, Ret::Int, true, "QueryInterface", "ua"};
    r[1] = {0, Ret::Int, true, "AddRef", ""};
    r[2] = {0, Ret::Int, true, "Release", ""};
    return r;
}();
inline constexpr drawfx::Iface kAggregate{"cAnimatableAggregate", 16, kAggregateSlots.data(), false, drawfx::kTestTable};
// cIObject: the fixture's slots, plus 86 OnEvent (kind, text) and 87 OnPostEvent (text) as SendEvent 0x276060 calls them.
inline constexpr auto kObjectSlots = [] {
    auto r = animfx::kObjectSlots;
    r[86] = {2, Ret::Int, true, "OnEvent", "us"};
    r[87] = {1, Ret::Int, true, "OnPostEvent", "s"};
    return r;
}();
inline constexpr drawfx::Iface kObject{"cIObject", 140, kObjectSlots.data(), false, drawfx::kTestTable};

Fake gListener[2];
void *gOut[2];
uint32_t gInfo[4];
uint32_t gPair[2];

void Build(uint32_t seed, drawfx::Cells &cells, const Thunk *thunks, unsigned count, unsigned face)
{
    animfx::BuildWorld(seed, cells, thunks, count, face);
    gw.aggregate.Reset<kAggregate>(301);
    gw.aggregate.Embed(gw.block + 4 + gw.vbtable[1]);
    gw.object.Reset<kObject>(302);
    gw.object.Embed(gw.block + 4 + gw.vbtable[2]);
    gw.object.On(24, &animfx::FindExtension);
    gw.object.Returns(120, &gw.owner);
    for (unsigned i = 0; i < 2; ++i) gListener[i].Reset<animfx::kUnknown>(720 + i);
    std::memset(gw.block + 0x1a0, 0, 4); // the event listener: none yet (the constructor's)
    gOut[0] = gOut[1] = reinterpret_cast<void *>(uintptr_t(kOutFill));
    std::memset(gInfo, 0xa6, sizeof gInfo);
    gPair[0] = 0x11110000u + seed;
    gPair[1] = 0x22220000u + seed;
    drawfx::AddRange(gOut, sizeof gOut, 0x7a000000);
    drawfx::AddRange(gInfo, sizeof gInfo, 0x79000000);
    drawfx::AddRange(gPair, sizeof gPair, 0x78000000);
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

// QueryInterface's entries without a vtordisp: the persist face's own slot and the adjustors of the cIPlaceable (+0x70),
// cISpatialDataSource (+0x74) and cIIlluminationDataSource (+0x78) faces; each with the vbtable of cAnimatable,
// cLocomotable and cPerson (their QueryInterface reaches 0x2740d0 with the faces moved).
constexpr Thunk kQueryEntries[] = {
    {0x2740d0, 0}, {0x274128, 0}, {0x274130, 0}, {0x274138, 0},
    {0x2740d0, animfx::kLocomotableShift}, {0x274128, animfx::kLocomotableShift},
    {0x274130, animfx::kPersonShift}, {0x274138, animfx::kPersonShift},
};
uint32_t EntryThis(uint32_t rva)
{
    switch (rva) {
    case 0x274128: return 0x70;
    case 0x274130: return 0x74;
    case 0x274138: return 0x78;
    default: return 0xc;
    }
}
void BuildQuery(uint32_t seed, drawfx::Cells &cells) { Build(seed, cells, kQueryEntries, 8, animfx::kAnimFace); }
constexpr Thunk kQueryVtAgg[] = {{0x2740a7, 0}};
constexpr Thunk kQueryVtObj[] = {{0x2740b5, 0}};
void BuildQueryVt(uint32_t seed, drawfx::Cells &cells)
{
    if (seed % 2)
        Build(seed / 2, cells, kQueryVtAgg, 1, animfx::kAggFace);
    else
        Build(seed / 2, cells, kQueryVtObj, 1, animfx::kObjFace);
}
constexpr Thunk kKindThunks[] = {{0x274bac, 0}};
constexpr Thunk kNameThunks[] = {{0x27495c, 0}, {0x287c98, animfx::kLocomotableShift}, {0x28f6e1, animfx::kPersonShift}};
constexpr Thunk kListenerThunks[] = {{0x27484a, 0}, {0x287afe, animfx::kLocomotableShift}, {0x28e6bd, animfx::kPersonShift}};

// Calls a body at its RVA with `this` = the block + `offset` (ours patched over the body).
template <class Fn, class... Args>
auto CallAt(difftest::Context &ctx, bool original, uint32_t entryRva, uint32_t bodyRva, const void *adapter,
            uint32_t offset, Args... args)
{
    std::optional<shape::CodePatch> patch;
    if (!original) patch.emplace(bodyRva, adapter);
    return ctx.Original<Fn>(entryRva)(static_cast<void *>(gw.block + offset), args...);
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

// ---- the stand-ins for cObject's bodies (both sides) ----
uint8_t gAnswer;
bool gWriteOut;
bool __fastcall StandQuery(void *persist, void *, uint32_t iid, void **out)
{
    drawfx::Note("cObject QueryInterface", {drawfx::Ptr(persist), iid, PtrOr0(drawfx::P(out))});
    if (gWriteOut && out) *out = &gw.other;
    return gAnswer;
}
uint32_t gInfoWords[3];
cPersistTypeInfo *__fastcall StandTypeInfo(void *persist, void *, cPersistTypeInfo *out)
{
    drawfx::Note("cObject GetTypeInfo", {drawfx::Ptr(persist), drawfx::Ptr(out)});
    std::memcpy(out, gInfoWords, sizeof gInfoWords);
    return reinterpret_cast<cPersistTypeInfo *>(&gInfo[1]);
}
bool __fastcall StandKindOf(void *face, void *, uint32_t iid)
{
    drawfx::Note("cObject IsKindOf", {drawfx::Ptr(face), iid});
    return gAnswer;
}

void DrawQuery(std::mt19937 &rng, uint32_t &iid, void **&out)
{
    iid = Word(rng, {kIidAnimatable, kIidAnimatable, kIidObject, kIidObject, kIidAnimatable + 1, kIidAnimatable - 1,
                     kIidObject + 1, kIidObject - 1, nTSSG::cObject::kClassId, 0, 1});
    out = rng() % 6 ? &gOut[rng() % 2] : nullptr;
    gAnswer = uint8_t(Word(rng, {0, 1, 0x80, 0xff}));
    gWriteOut = rng() % 2;
}
void NoteQuery(uint32_t answer)
{
    drawfx::Note("answer", answer & 0xff);
    for (void *o : gOut) drawfx::Note("out", o == reinterpret_cast<void *>(uintptr_t(kOutFill)) ? kOutFill : PtrOr0(drawfx::P(o)));
}

// ---- SetLastAnimation: a std::string laid in the block at +0x15c (cRZString's mString at +0x158 + 4) ----
constexpr uint32_t kNameString = 0x15c;
std::string *NameString() { return reinterpret_cast<std::string *>(gw.block + kNameString); }
void NoteName(const void *dataBefore)
{
    const std::string &s = *NameString();
    drawfx::Note("name", {uint32_t(s.size()), uint32_t(s.capacity()), uint32_t(s.data() == dataBefore)});
    uint32_t words[8] = {};
    std::memcpy(words, s.c_str(), s.size() + 1 <= sizeof words ? s.size() + 1 : sizeof words);
    drawfx::Note("name text", {words[0], words[1], words[2], words[3], words[4], words[5], words[6], words[7]});
}

// ---- PredictAnimation 0x2752d0 and AnimationKeyFor 0x2751f0 ----
// The scene graph system (cell 0x10cc458): the fixture's slots, plus 71 the gate both bodies ask (al).
inline constexpr auto kStateSlots = [] {
    auto r = animfx::NoneSlots<72>();
    for (unsigned i = 0; i < animfx::kStateSlots.size(); ++i) r[i] = animfx::kStateSlots[i];
    r[71] = {0, Ret::Int, true, "PredictionGate", ""};
    return r;
}();
inline constexpr drawfx::Iface kStateWide{"SgSystem", 72, kStateSlots.data(), false, drawfx::kTestTable};
// The animation system at +0x178 (cISceneDBAnimSystem): 23 RecordPredictive (the last key, the new key, the last name,
// the new name), as both bodies call it.
inline constexpr auto kAnimSystemSlots = [] {
    auto r = animfx::NoneSlots<32>();
    r[23] = {4, Ret::Int, true, "RecordPredictive", "ppss"};
    return r;
}();
inline constexpr drawfx::Iface kAnimSystem{"cISceneDBAnimSystem", 32, kAnimSystemSlots.data(), false,
                                           drawfx::kTestTable};
// The cRZString at +0x158: its table's slot 5 (ToChar), as both bodies call it.
inline constexpr auto kRzStringSlots = [] {
    auto r = animfx::NoneSlots<8>();
    r[5] = {0, Ret::Int, true, "ToChar", ""};
    return r;
}();
inline constexpr drawfx::Iface kRzString{"cRZString", 8, kRzStringSlots.data(), false, drawfx::kTestTable};
// The request (cIAnimRequest) as 0x2751f0 calls it: 29 GetAnimName, 34 GetAnimation, 35 GetAnimationKey(out).
inline constexpr auto kKeyRequestSlots = [] {
    auto r = animfx::NoneSlots<40>();
    r[29] = {0, Ret::Int, true, "GetAnimName", ""};
    r[34] = {0, Ret::Int, true, "GetAnimation", ""};
    r[35] = {1, Ret::Int, true, "GetAnimationKey", "a"};
    return r;
}();
inline constexpr drawfx::Iface kKeyRequest{"cIAnimRequest", 40, kKeyRequestSlots.data(), false, drawfx::kTestTable};
// The animation (cIAnimResource): 59 FlagBit1 (al).
inline constexpr auto kResourceSlots = [] {
    auto r = animfx::NoneSlots<64>();
    r[59] = {0, Ret::Int, true, "FlagBit1", ""};
    return r;
}();
inline constexpr drawfx::Iface kResource{"cIAnimResource", 64, kResourceSlots.data(), false, drawfx::kTestTable};

constexpr Thunk kPredictThunks[] = {{0x2751de, 0}, {0x2880dc, animfx::kLocomotableShift}, {0x290f05, animfx::kPersonShift}};
constexpr Thunk kKeyThunks[] = {{0x2751d6, 0}, {0x2880ce, animfx::kLocomotableShift}, {0x290ef7, animfx::kPersonShift}};

Fake gRzString, gKeyRequest, gResource;
uint32_t gKey[2];
uint32_t gKeyWords[2]; // what GetAnimationKey writes

uint32_t WriteKey(Fake &, const uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gKeyWords, sizeof gKeyWords);
    return a[0];
}

template <const Thunk *T> void BuildPredict(uint32_t seed, drawfx::Cells &cells)
{
    Build(seed, cells, T, 3, animfx::kAnimFace);
    gw.state.Reset<kStateWide>(394);
    gw.animSystem.Reset<kAnimSystem>(395);
    const uint32_t system = drawfx::P(&gw.animSystem);
    std::memcpy(gw.block + 0x178, &system, 4);
    gRzString.Reset<kRzString>(730);
    gRzString.Embed(gw.block + 0x158);
    gKeyRequest.Reset<kKeyRequest>(731);
    gKeyRequest.On(35, &WriteKey);
    gResource.Reset<kResource>(732);
    gKey[0] = gKey[1] = 0x6b6b6b6bu;
    drawfx::AddRange(gKey, sizeof gKey, 0x77000000);
}

// The gate (bools with junk above al), the last key's first word (+0x150, 0 or not) and the last name, drawn per call.
void DrawPrediction(std::mt19937 &rng)
{
    gw.state.Returns(71, Word(rng, {0, 1, 0x100, 0xff01, 0x80}));
    const uint32_t pair[2] = {Word(rng, {0, 0, 1, 0x80000000u, 0x12345678}), rng()};
    std::memcpy(gw.block + 0x150, pair, sizeof pair);
    static const char *const kLast[] = {"a-walk", "", "idle"};
    gRzString.Returns(5, kLast[rng() % 3]);
}
void NoteKey()
{
    drawfx::Note("key", {gKey[0], gKey[1]});
}

} // namespace

DIFF_TEST(SG_AnimatableSmallSlots_PredictAnimation, 0x2752d0)
{
    using Fn = void(__thiscall *)(void *, const uint32_t *, const char *);
    Check(ctx, "PredictAnimation", &BuildPredict<kPredictThunks>, [&](bool original, std::mt19937 &rng) {
        DrawPrediction(rng);
        gKey[0] = Word(rng, {0, 0, 1, 0x80000000u, 0x9abcdef0});
        gKey[1] = rng();
        static const char *const kNext[] = {"next", "", nullptr};
        animfx::Call<Fn>(ctx, original, 0x2752d0, Code(&A::PredictAnimation), gKey, kNext[rng() % 3]);
        NoteKey();
    });
}

DIFF_TEST(SG_AnimatableSmallSlots_AnimationKeyFor, 0x2751f0)
{
    using Fn = uint32_t *(__thiscall *)(void *, uint32_t *, void *);
    Check(ctx, "AnimationKeyFor", &BuildPredict<kKeyThunks>, [&](bool original, std::mt19937 &rng) {
        DrawPrediction(rng);
        gKeyWords[0] = Word(rng, {0, 0, 1, 0x80000000u, 0x9abcdef0});
        gKeyWords[1] = rng();
        gKeyRequest.Returns(34, rng() % 4 ? &gResource : nullptr);
        gResource.Returns(59, Word(rng, {0, 1, 2, 0x100, 0xff02}));
        static const char *const kNames[] = {"anim", "", nullptr};
        gKeyRequest.Returns(29, kNames[rng() % 3]);
        uint32_t *const r = animfx::Call<Fn>(ctx, original, 0x2751f0, Code(&A::AnimationKeyFor), gKey, &gKeyRequest);
        drawfx::Note("answer", drawfx::Ptr(r));
        NoteKey();
    });
}

DIFF_TEST(SG_AnimatableSmallSlots_QueryInterface, 0x2740d0)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t, void **);
    shape::StandIn body{0x2639b0, &nTSSG::cObjectAdapters::QueryInterface, &StandQuery};
    Check(ctx, "QueryInterface", &BuildQuery, [&](bool original, std::mt19937 &rng) {
        uint32_t iid;
        void **out;
        DrawQuery(rng, iid, out);
        const uint32_t answer = CallAt<Fn>(ctx, original, gw.thunk->rva, 0x2740d0, Code(&A::QueryInterface),
                                           EntryThis(gw.thunk->rva), iid, out);
        NoteQuery(answer);
    });
}

DIFF_TEST(SG_AnimatableSmallSlots_QueryInterfaceVt, 0x2740d0)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t, void **);
    shape::StandIn body{0x2639b0, &nTSSG::cObjectAdapters::QueryInterface, &StandQuery};
    Check(ctx, "QueryInterfaceVt", &BuildQueryVt, [&](bool original, std::mt19937 &rng) {
        uint32_t iid;
        void **out;
        DrawQuery(rng, iid, out);
        NoteQuery(animfx::Call<Fn>(ctx, original, 0x2740d0, Code(&A::QueryInterface), iid, out));
    });
}

DIFF_TEST(SG_AnimatableSmallSlots_GetTypeInfo, 0x2751a0)
{
    using Fn = cPersistTypeInfo *(__thiscall *)(void *, cPersistTypeInfo *);
    shape::StandIn body{0x269c30, &nTSSG::cObjectAdapters::GetTypeInfo, &StandTypeInfo};
    Check(ctx, "GetTypeInfo", &BuildPlain, [&](bool original, std::mt19937 &rng) {
        for (uint32_t &w : gInfoWords) w = rng();
        std::memset(gInfo, 0xa6, sizeof gInfo);
        cPersistTypeInfo *const out = reinterpret_cast<cPersistTypeInfo *>(&gInfo[rng() % 2]);
        cPersistTypeInfo *const r = CallAt<Fn>(ctx, original, 0x2751a0, 0x2751a0, Code(&A::GetTypeInfo), 0xc, out);
        drawfx::Note("answer", drawfx::Ptr(r));
        drawfx::Note("info", {gInfo[0], gInfo[1], gInfo[2], gInfo[3]});
    });
}

DIFF_TEST(SG_AnimatableSmallSlots_IsKindOf, 0x274bc0)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t);
    shape::StandIn body{0x2673d0, &nTSSG::cObjectSkinBodies::IsKindOf, &StandKindOf};
    Check(ctx, "IsKindOf", &BuildThunk<kKindThunks, 1, animfx::kObjFace>, [&](bool original, std::mt19937 &rng) {
        gAnswer = uint8_t(Word(rng, {0, 1, 0x80, 0xff}));
        const uint32_t iid = Word(rng, {kIidAnimatable, kIidAnimatable + 1, kIidAnimatable - 1, 0xfa1c39ed, 0});
        drawfx::Note("answer", animfx::Call<Fn>(ctx, original, 0x274bc0, Code(&A::IsKindOf), iid) & 0xff);
    });
}

DIFF_TEST(SG_AnimatableSmallSlots_RefreshQueueNodes, 0x274200)
{
    using Fn = void(__thiscall *)(void *);
    Check(ctx, "RefreshQueueNodes", &BuildPlain, [&](bool original, std::mt19937 &rng) {
        gw.owner.Returns(92, rng() % 2 ? "name" : nullptr);
        gw.findMode = rng() % 3;
        CallAt<Fn>(ctx, original, 0x274200, 0x274200, Code(&A::RefreshQueueNodes), 0);
    });
}

DIFF_TEST(SG_AnimatableSmallSlots_SendEvent, 0x276060)
{
    using Fn = void(__thiscall *)(void *, const char *);
    Check(ctx, "SendEvent", &BuildPlain, [&](bool original, std::mt19937 &rng) {
        gw.object.Returns(86, rng());
        static const char *const kEvents[] = {"event", "", "x", nullptr};
        CallAt<Fn>(ctx, original, 0x276060, 0x276060, Code(&A::SendEvent), 0, kEvents[rng() % 4]);
    });
}

DIFF_TEST(SG_AnimatableSmallSlots_SetLastAnimation, 0x274970)
{
    using Fn = void(__thiscall *)(void *, const uint32_t *, const char *);
    Check(ctx, "SetLastAnimation", &BuildThunk<kNameThunks, 3, animfx::kAnimFace>, [&](bool original,
                                                                                         std::mt19937 &rng) {
        // The words around +0x150, drawn (an aliasing pair reads them).
        for (uint32_t at = 0x14c; at < 0x158; at += 4) {
            const uint32_t w = rng();
            std::memcpy(gw.block + at, &w, 4);
        }
        // The string as it was: empty, short (its own buffer) or long (on our heap, capacity 31).
        std::string *const s = new (NameString()) std::string;
        const unsigned kind = rng() % 3;
        if (kind == 1) s->assign("ab");
        if (kind == 2) s->assign(25, 'x');
        const void *const before = s->data();
        static const char *const kShort[] = {nullptr, "", "walk", "a-fifteen-chars", "z"};
        static const char *const kLong[] = {"twenty-five-characters-xx", "sixteen-chars-xx"};
        const char *name = kShort[rng() % std::size(kShort)];
        if (kind == 2 && rng() % 3 == 0) name = kLong[rng() % 2]; // fits the capacity (no growth: a narrowing)
        static const uint32_t kAliases[] = {0x14c, 0x150, 0x154};
        const uint32_t *pair = gPair;
        if (rng() % 3 == 0) pair = reinterpret_cast<const uint32_t *>(gw.block + kAliases[rng() % 3]);
        animfx::Call<Fn>(ctx, original, 0x274970, Code(&A::SetLastAnimation), pair, name);
        uint32_t words[3];
        std::memcpy(words, gw.block + 0x14c, sizeof words);
        drawfx::Note("pair", {words[0], words[1], words[2]});
        NoteName(before);
        s->~basic_string();
    });
}

DIFF_TEST(SG_AnimatableSmallSlots_SetEventListener, 0x274860)
{
    using Fn = void(__thiscall *)(void *, cIGZUnknown *);
    Check(ctx, "SetEventListener", &BuildThunk<kListenerThunks, 3, animfx::kAnimFace>, [&](bool original,
                                                                                             std::mt19937 &rng) {
        Fake *const kChoices[] = {nullptr, &gListener[0], &gListener[1]};
        // The old listener at +0x1a0 is kept from the previous call now and then, else drawn.
        if (rng() % 2) {
            Fake *const old = kChoices[rng() % 3];
            const uint32_t w = drawfx::P(old);
            std::memcpy(gw.block + 0x1a0, &w, 4);
        }
        cIGZUnknown *const listener = reinterpret_cast<cIGZUnknown *>(kChoices[rng() % 3]);
        animfx::Call<Fn>(ctx, original, 0x274860, Code(&A::SetEventListener), listener);
        uint32_t w;
        std::memcpy(&w, gw.block + 0x1a0, 4);
        drawfx::Note("listener", PtrOr0(w));
    });
}
