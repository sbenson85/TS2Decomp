// Differential tests of nTSSG::cAnimatable's animation name builders and its fade-in blend (lane 261127f;
// src/sg/AnimatableAnimNames.cpp, src/sg/AnimatableMakeBlend.cpp) on the shared fixture tests/sg_animatable_fx.h. Each is
// one of the object's own primary slots, called with `this` the block (no thunk), the original's body against ours
// patched over it:
//
//   SG_AnimatableNames_ParseAnimSpec        0x26e2a0  primary 23
//   SG_AnimatableNames_AnimNameParts        0x26d150  primary 25
//   SG_AnimatableNames_InteractionPrefixes  0x26d320  primary 26
//   SG_AnimatableNames_MakeBlend            0x26e100  primary 24
//
// The strings the bodies are handed are recording strings (tests/rz_recording_string.h: the game's string vtable, each
// mutating slot logged with the text after it) on both sides; their log and final texts are compared. The bodies' own
// local strings are each side's (the image's string code on the original side, our cRZString on ours).
//
// The person (AnimNameParts): the owner's QueryInterface 0x5a69d3d5 (producer: cTSPerson's, which answers its cITSPerson
// face counted) is drawn three ways: true with the person written, false with nothing written, false with the person
// written (the body uses the written pointer either way). The person fake answers the slots cTSPerson's bodies answer
// (10 GetPersonData 0x51ade0-style 16-bit attribute reads, the species 0xba and age 0x3a, with high garbage; 37, 42, 44,
// 45 the gender and age-band bools in al, with high garbage). AnimPrefixFor (0x270660, ours verified) runs as each
// side's: the image's on the original side, ours on ours.
//
// MakeBlend: TopRequest (cIAnimatable 19 on the animatable face) answers a request or null; its choreography request
// (33) is drawn null or not, the choreography request's Animation (34) null or not, the request's GetBlendOut (46) and
// IsRunning (32) with high garbage, DurationTicks (38) around the offset plus the short fade (233.33333). Stood in on
// both sides, logging every argument (floats as bits): 0xae4ef0 MakeAnimationBlend and 0xae5140 StartControllerBlend
// (both ours, verified; producers of the blend and the controller's blend-out).
//
// Narrowings (written down for the report): texts are at most 15 characters (the image's string code would allocate
// from the game's heap otherwise); byte arguments (InteractionPrefixes' objectFirst, MakeBlend's two fade flags) are
// passed with high garbage and the bodies read their low byte; the floats MakeBlend passes on are compared as bits.
#include "rz_recording_string.h"
#include "sg_animatable_fx.h"

#include "sg/SGUtilities.h"
#include "sg/cAnimatableFaces.h"

#include <cmath>
#include <cstring>
#include <limits>
#include <string>

namespace {

using animfx::gw;
using drawfx::Fake;
using drawfx::Ret;
using A = nTSSG::animatable_faces::cAnimatableAdapters;

template <class G> const void *Code(G g) { return reinterpret_cast<const void *>(g); }

constexpr unsigned kSeeds = 160;
constexpr uint32_t kIidPerson = 0x5a69d3d5;
const uint32_t kBools[] = {0, 1, 0x100, 0x101, 0xffffff00, 0xffffff01};

// The person: cITSPerson as cTSPerson's table answers it (consumers: 0x26d150 and AnimPrefixFor 0x270660).
inline constexpr auto kPersonSlots = [] {
    auto r = animfx::NoneSlots<46>();
    r[2] = {0, Ret::Int, true, "Release", ""};
    r[10] = {2, Ret::Int, true, "GetPersonData", "uu"};
    r[37] = {0, Ret::Int, true, "IsFemale", ""};
    r[42] = {0, Ret::Int, true, "IsTeen", ""};
    r[44] = {0, Ret::Int, true, "IsAdult", ""};
    r[45] = {0, Ret::Int, true, "IsElder", ""};
    return r;
}();
inline constexpr drawfx::Iface kPerson{"cITSPerson", 46, kPersonSlots.data(), false, drawfx::kTestTable};
// What MakeBlend hands MakeAnimationBlend: an animation no body here calls.
inline constexpr auto kAnimSlots = animfx::NoneSlots<4>();
inline constexpr drawfx::Iface kAnim{"cIAnimResource", 4, kAnimSlots.data(), false, drawfx::kTestTable};
Fake gPerson, gAnim;

void BuildPlain(uint32_t seed, drawfx::Cells &cells)
{
    static constexpr animfx::Thunk kNoThunk[] = {{0, 0}};
    animfx::BuildWorld(seed, cells, kNoThunk, 1, animfx::kAnimFace);
    gPerson.Reset<kPerson>(400);
    gAnim.Reset<kAnim>(401);
}

// Calls a primary slot's body with `this` the block (ours patched over it).
template <class Fn, class... Args>
auto CallPlain(difftest::Context &ctx, bool original, uint32_t bodyRva, const void *adapter, Args... args)
{
    std::optional<shape::CodePatch> patch;
    if (!original) patch.emplace(bodyRva, adapter);
    return ctx.Original<Fn>(bodyRva)(static_cast<void *>(gw.block), args...);
}

// The recording strings' log and texts into the compared log.
void NoteStrings()
{
    for (const std::string &line : recstr::gLog) sgfx::NoteText("string log", line.c_str());
    recstr::gLog.clear();
}
void NoteText(const char *label, recstr::RecString &s) { sgfx::NoteText(label, recstr::TextOf(s.s).c_str()); }

template <class Run> void Check(difftest::Context &ctx, const char *what, Run &&run)
{
    recstr::SetUpStrings(ctx);
    sgfx::CheckSides(ctx, what, kSeeds, &BuildPlain, [&](bool original, std::mt19937 &rng) {
        recstr::gLog.clear();
        const unsigned calls = 1 + rng() % 3;
        for (unsigned k = 0; k < calls; ++k) {
            run(original, rng);
            NoteStrings();
            animfx::NoteState();
            drawfx::Note("person refs", uint32_t(gPerson.refs));
        }
    });
}

const char *const kInitial[] = {"", "x", "old-text", "123456789012345"};

// ---- ParseAnimSpec ----
// Specs of at most 15 characters: each category (mixed case, spaces around), without ")", with several parentheses.
const char *const kSpecs[] = {
    "walk",          "(idle)walk",     "(IDLE) walk ",   " ( Idle ) a-x ", "(animation)a",  "(carry)b",
    "(Gesture)c",    "(reaction)d",    "(facial)e",      "(facialidle)f",  "(facial idle)g", "(Receptivity)h",
    "(unknown)i",    ")x",             "x(idle)y",       "a)b)c",          "((idle))x",      "(idle)",
    "",              "  ",             "(idle",          "idle)",          "()x",            "(facial  idle)",
    "( facial idle)", "(idlex)y",      "x)(idle)",       "(recept)ivity",  ")",              "(",
};

// ---- AnimNameParts ----
unsigned gQiMode; // 0 true with the person, 1 false and nothing written, 2 false with the person written
uint32_t gQiAnswer, gSpecies, gAge;
uint32_t OwnerQI(Fake &, const uint32_t *a)
{
    if (a[0] != kIidPerson) return 0;
    if (gQiMode != 1) {
        ++gPerson.refs;
        *reinterpret_cast<void **>(uintptr_t(a[1])) = &gPerson;
    }
    return gQiAnswer;
}
uint32_t PersonData(Fake &, const uint32_t *a)
{
    if (a[0] == 0xba) return gSpecies;
    if (a[0] == 0x3a) return gAge;
    return 0xdead0000u;
}
uint32_t Garbage(std::mt19937 &rng) { return rng() % 2 ? 0 : rng() & 0xffff0000u; }
void DrawPerson(std::mt19937 &rng)
{
    gQiMode = rng() % 3;
    gQiAnswer = gQiMode == 0 ? (rng() % 2 ? 1u : 0xffffff01u) : (rng() % 2 ? 0u : 0xffffff00u);
    gw.owner.On(0, &OwnerQI);
    static const int16_t kSpecies[] = {0, 0, 1, 2, 3, 4, -1};
    gSpecies = uint16_t(kSpecies[rng() % 7]) | Garbage(rng);
    static const int16_t kAges[] = {0, 1, 15, 16, 18, 19, 20, 50, 51, 52, 0x7fff, int16_t(0x8000), -1};
    gAge = (rng() % 4 ? uint16_t(kAges[rng() % 13]) : rng() & 0xffff) | Garbage(rng);
    gPerson.On(10, &PersonData);
    for (unsigned slot : {37u, 42u, 44u, 45u}) gPerson.Returns(slot, rng() % 2 ? kBools[rng() % 6] : rng() % 2);
}

// ---- InteractionPrefixes ----
const char *const kParts[] = {"", "", "o-", "a-", "female-", "male-", "d-", "c-", "x"};
const char *gParts[3];
uint32_t PartsInto(Fake &, const uint32_t *a)
{
    for (unsigned i = 0; i < 3; ++i) reinterpret_cast<cIGZString *>(uintptr_t(a[i]))->FromChar(gParts[i]);
    return 0;
}

// ---- MakeBlend ----
uint32_t Bits(float f)
{
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}
bool __cdecl StandMakeBlend(void **out, void *animation, float speed, int32_t loops, float start, float end, int32_t mode,
                            float blendIn, float blendOut, float a9, float a10, float a11)
{
    drawfx::Note("MakeAnimationBlend", {drawfx::Ptr(out), drawfx::Ptr(animation), Bits(speed), uint32_t(loops),
                                        Bits(start), Bits(end), uint32_t(mode), Bits(blendIn), Bits(blendOut), Bits(a9),
                                        Bits(a10), Bits(a11)});
    return true;
}
bool __cdecl StandControllerBlend(uint32_t tick, void *controller, int32_t mode, float a4, uint32_t a5, float a6)
{
    drawfx::Note("StartControllerBlend", {tick, drawfx::Ptr(controller), uint32_t(mode), Bits(a4), a5, Bits(a6)});
    return true;
}
void *gTop;
uint32_t TopRequest(Fake &, const uint32_t *) { return drawfx::P(gTop); }

uint32_t Word(std::mt19937 &rng, std::initializer_list<uint32_t> values)
{
    return rng() % 5 ? values.begin()[rng() % values.size()] : rng();
}
uint32_t AnyFloat(std::mt19937 &rng)
{
    static const float kFloats[] = {0.0f, -0.0f, 1.0f, 0.5f, 100.0f, -3.0f, std::numeric_limits<float>::quiet_NaN(),
                                    std::numeric_limits<float>::infinity()};
    return Bits(kFloats[rng() % 8]);
}

} // namespace

DIFF_TEST(SG_AnimatableNames_ParseAnimSpec, 0x26e2a0)
{
    using Fn = int32_t(__thiscall *)(void *, const char *, cIGZString *);
    Check(ctx, "ParseAnimSpec", [&](bool original, std::mt19937 &rng) {
        char spec[16];
        std::strcpy(spec, kSpecs[rng() % std::size(kSpecs)]);
        recstr::RecString name(kInitial[rng() % 4]);
        sgfx::NoteText("spec", spec);
        const int32_t kind = CallPlain<Fn>(ctx, original, 0x26e2a0, Code(&A::ParseAnimSpec), static_cast<const char *>(spec),
                                           name.I());
        drawfx::Note("kind", uint32_t(kind));
        NoteText("name", name);
    });
}

DIFF_TEST(SG_AnimatableNames_AnimNameParts, 0x26d150)
{
    using Fn = void(__thiscall *)(void *, cIGZString *, cIGZString *, cIGZString *);
    Check(ctx, "AnimNameParts", [&](bool original, std::mt19937 &rng) {
        DrawPerson(rng);
        recstr::RecString prefix(kInitial[rng() % 4]), gender(kInitial[rng() % 4]), age(kInitial[rng() % 4]);
        CallPlain<Fn>(ctx, original, 0x26d150, Code(&A::AnimNameParts), prefix.I(), gender.I(), age.I());
        NoteText("prefix", prefix);
        NoteText("gender", gender);
        NoteText("age", age);
    });
}

DIFF_TEST(SG_AnimatableNames_InteractionPrefixes, 0x26d320)
{
    using Fn = void(__thiscall *)(void *, uint32_t, cIGZString *, cIGZString *);
    Check(ctx, "InteractionPrefixes", [&](bool original, std::mt19937 &rng) {
        for (const char *&part : gParts) part = kParts[rng() % std::size(kParts)];
        gw.primary.On(25, &PartsInto);
        const uint32_t objectFirst = kBools[rng() % 6];
        recstr::RecString first(kInitial[rng() % 4]), second(kInitial[rng() % 4]);
        CallPlain<Fn>(ctx, original, 0x26d320, Code(&A::InteractionPrefixes), objectFirst, first.I(), second.I());
        NoteText("first", first);
        NoteText("second", second);
    });
}

DIFF_TEST(SG_AnimatableNames_MakeBlend, 0x26e100)
{
    using Fn = int32_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, void *, uint32_t, uint32_t, uint32_t, uint32_t,
                                     uint32_t, uint32_t, uint32_t, void **);
    shape::StandIn make{0xae4ef0, &nGZSceneGraph::MakeAnimationBlend, &StandMakeBlend};
    shape::StandIn blend{0xae5140, &nGZSceneGraph::StartControllerBlend, &StandControllerBlend};
    Check(ctx, "MakeBlend", [&](bool original, std::mt19937 &rng) {
        const unsigned i = rng() % animfx::kMaxRequests;
        gTop = rng() % 6 ? static_cast<void *>(&gw.objs.requests[i]) : nullptr;
        gw.animatable.On(19, &TopRequest);
        gw.request[i].Returns(33, rng() % 6 ? static_cast<void *>(&gw.choreo[i]) : nullptr);
        gw.request[i].Returns(46, kBools[rng() % 6]);
        gw.choreo[i].Returns(34, rng() % 6 ? static_cast<void *>(&gAnim) : nullptr);
        gw.choreo[i].Returns(32, rng() % 2 ? 0u : kBools[rng() % 6]);
        const uint32_t offset = Word(rng, {0, 100, 1u << 24, uint32_t(-1000), 0x7fffffffu, 0x80000000u});
        gw.choreo[i].Returns(38, offset + Word(rng, {232, 233, 234, 235, 0, uint32_t(-1)}));
        const uint32_t mode = rng() % 3 ? 5u : Word(rng, {0, 4, 6, 0x105});
        const uint32_t timeBase = rng();
        void **const out = reinterpret_cast<void **>(gw.block + 0x3f0);
        const int32_t r = CallPlain<Fn>(ctx, original, 0x26e100, Code(&A::MakeBlend), timeBase, offset, mode,
                                        static_cast<void *>(&gAnim), AnyFloat(rng), AnyFloat(rng), AnyFloat(rng),
                                        Word(rng, {0, 1, 2, uint32_t(-1)}), AnyFloat(rng), kBools[rng() % 6],
                                        kBools[rng() % 6], out);
        drawfx::Note("offset", uint32_t(r));
    });
}
