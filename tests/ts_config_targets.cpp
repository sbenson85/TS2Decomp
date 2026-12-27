// Differential tests of cTSConfigTargets (lane 261125e; src/ts/cTSConfigTargets.h), the display settings' listener,
// against the image: the constructor 0xcd5770 builds the object in 0x34 bytes on each side (the image's or ours, through
// the hooked adapter), the members set outside the class (the scene, the watching flag at +0x10, the render strategy,
// the object at +0x30) are
// planted alike, then a seeded run of operations goes through the object's own vtables (the image's on the original
// side, ours on ours): DoMessage on the message target face with every setting the class handles and others (the message
// answering the standard message's iid or not), QueryInterface on both faces, the counts (slots 1, 2, 4, 5 and the face's
// 1, 2), Init, Shutdown, Invalidate (0xcd6b30 against our hooked adapter); the run ends with the last Release or the
// deleting destructor (slot 3, either flag) under a delete recorder. After every operation the object's words are noted;
// the fakes log every call.
// RVAs verified here: the constructor 0xcd5770, the destructors 0xcd5870 / 0xcd5980, QueryInterface 0xcd6b90, DoMessage
// 0xcd5e60, Shutdown 0xcd7430, StopWatching 0xcd7510, Invalidate 0xcd6b30, and the face's QueryInterface adjustor thunk
// 0xcd6bc1 (the image's face slot 0, called on the original side by the QueryInterface operations on the +8 face).
//
// Stood in, each logging its arguments: the device flag setter 0x18af30 (the image's body for the original side, ours,
// nGZGraphic4::SetCurrentDeviceFlag, for ours) and the post-processing shape added / removed (0xd0a2e0 / 0xd0a240 and
// ours, tested in ts_config_targets_effects.cpp).
//
// Narrowings (each beyond what the game ensures; the game always has the framework, its window service and its property
// manager while the settings change):
//   - Shutdown, and the two window power settings, only with the framework answering the service they use (the original
//     uses each unchecked: ORIGINAL-BUG in src);
//   - the mirror reflections setting only with the material parser's cache set (used unchecked);
//   - the word at +0x24 is not noted (the game's constructor leaves it unset, ours zeroes it; nothing reads it).
#include "code_patch.h"
#include "difftest.h"
#include "drawfx_core.h"
#include "sgfx.h"
#include "ts_services_fixture.h"

#include "gz/GraphicServices.h" // SetCurrentDeviceFlag, stood in
#include "gz/cIGZMessage2Standard.h"
#include "ts/cTSConfigTargets.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <random>

namespace {

using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using drawfx::Slot;
using T = cTSConfigTargets;

void *__cdecl GameNew(size_t n) { return ::operator new(n); }

template <class R, class... A> R Call(void *object, unsigned slot, A... args)
{
    using Fn = R(__thiscall *)(void *, A...);
    return reinterpret_cast<Fn>((*static_cast<void *const *const *>(object))[slot])(object, args...);
}
uint32_t Word(const void *p, uint32_t off)
{
    uint32_t w;
    std::memcpy(&w, static_cast<const uint8_t *>(p) + off, 4);
    return w;
}
void SetWord(void *p, uint32_t off, uint32_t value) { std::memcpy(static_cast<uint8_t *>(p) + off, &value, 4); }
bool InImage(const void *p)
{
    const auto at = reinterpret_cast<uintptr_t>(p);
    return at >= reinterpret_cast<uintptr_t>(GameAddress<void>(0x1000)) &&
           at < reinterpret_cast<uintptr_t>(GameAddress<void>(0x1200000));
}

template <size_t N> constexpr std::array<Slot, N> Table(std::initializer_list<std::pair<unsigned, Slot>> extra, bool unknown)
{
    std::array<Slot, N> t{};
    for (Slot &s : t) s = {0, Ret::Int, false, "", ""};
    if (unknown) {
        t[0] = {2, Ret::Int, true, "QueryInterface", "ua"};
        t[1] = {0, Ret::Int, true, "AddRef", ""};
        t[2] = {0, Ret::Int, true, "Release", ""};
    }
    for (const auto &[i, s] : extra) t[i] = s;
    return t;
}

inline constexpr auto kFrameworkSlots = Table<6>({{5, {3, Ret::Int, true, "GetSystemService", "uua"}}}, true);
inline constexpr drawfx::Iface kFramework{"cIGZFrameWork", 6, kFrameworkSlots.data(), false, drawfx::kTestTable};
// The window (nGZGraphic4::cICanvasW32Behavior): its power flags.
inline constexpr auto kWindowSlots = Table<32>({{21, {1, Ret::Int, true, "SetPowerFlags", "u"}},
                                                {31, {0, Ret::Int, true, "GetPowerFlags", ""}}},
                                               true);
inline constexpr drawfx::Iface kWindow{"cICanvasW32Behavior", 32, kWindowSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kSettingsSlots = Table<7>({{6, {1, Ret::Int, true, "RemoveAllNotifications", "a"}}}, true);
inline constexpr drawfx::Iface kSettings{"cIGZPropertyManagerString", 7, kSettingsSlots.data(), false, drawfx::kTestTable};
// The material parser: slot 0 sets a variable (0, name, value).
inline constexpr auto kParserSlots = Table<1>({{0, {3, Ret::Int, true, "SetVariable", "uss"}}}, false);
inline constexpr drawfx::Iface kParser{"cIMaterialParser", 1, kParserSlots.data(), false, drawfx::kTestTable};
// The render strategy: slot 8 the invalidation (no arguments).
inline constexpr auto kStrategySlots = Table<9>({{8, {0, Ret::Int, true, "Invalidate", ""}}}, true);
inline constexpr drawfx::Iface kStrategy{"cIRenderStrategy", 9, kStrategySlots.data(), false, drawfx::kTestTable};
inline constexpr auto kUnknownSlots = Table<3>({}, true);
inline constexpr drawfx::Iface kUnknown{"cIGZUnknown", 3, kUnknownSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kMessageSlots = Table<16>({{4, {0, Ret::Int, true, "GetType", ""}},
                                                 {15, {0, Ret::Int, true, "GetVoid2", ""}}},
                                                true);
inline constexpr drawfx::Iface kMessage{"cIGZMessage2Standard", 16, kMessageSlots.data(), false, drawfx::kTestTable};

struct World {
    Fake framework, window, settings, parser, strategy, object30, standard, plain;
    uint32_t scene[2] = {};
    uint8_t value[8] = {}; // the setting's value: its byte or word at +4
    void *self = nullptr;
};
World w;

uint32_t Answer(Fake &held, void *out)
{
    ++held.refs;
    *static_cast<void **>(out) = &held;
    return 1;
}
// value[0]: whether the window is answered, value[1]: whether the settings are.
uint32_t FrameworkGetService(Fake &self, const uint32_t *a)
{
    void *const out = reinterpret_cast<void *>(uintptr_t(a[2]));
    if (a[0] == 0xfb6372ee && a[1] == 0x5b637209 && self.value[0]) return Answer(w.window, out);
    if (a[0] == 0x0ac1887e && a[1] == 0x6bb22f38 && self.value[1]) return Answer(w.settings, out);
    return 0;
}

// The stand-ins for the image's callees (both sides reach these bodies).
uint8_t gDeviceAnswer = 0;
bool __cdecl StandDeviceFlag(uint32_t mask, uint32_t on)
{
    drawfx::Note("device flag", {mask, on & 0xff});
    return gDeviceAnswer;
}
void __fastcall StandAddPostProcessing(void *self, void *)
{
    drawfx::Note("add post-processing", {uint32_t(self == w.self), Word(self, 0xc) == P(w.scene)});
}
void __fastcall StandRemovePostProcessing(void *self, void *)
{
    drawfx::Note("remove post-processing", {uint32_t(self == w.self), Word(self, 0xc) == P(w.scene)});
}

void Build(uint32_t, drawfx::Cells &)
{
    w.framework.Reset<kFramework>(800);
    w.framework.On(5, &FrameworkGetService);
    w.window.Reset<kWindow>(801);
    w.settings.Reset<kSettings>(802);
    w.parser.Reset<kParser>(803);
    w.strategy.Reset<kStrategy>(804);
    w.object30.Reset<kUnknown>(805);
    w.standard.Reset<kMessage>(806);
    w.standard.AddFace(cIGZMessage2Standard::kIid, w.standard);
    w.plain.Reset<kMessage>(807); // answers no face: the standard message's QueryInterface fails
    w.standard.Returns(15, static_cast<const void *>(w.value));
    drawfx::AddRange(w.scene, sizeof w.scene, 0x7b000000);
    drawfx::AddRange(w.value, sizeof w.value, 0x7b100000);
}

void NoteObject()
{
    void *const self = w.self;
    drawfx::Note("words", {Word(self, 4), Word(self, 0x10) & 0xff, Word(self, 0x14), Word(self, 0x18), Word(self, 0x1c),
                           Word(self, 0x20), Word(self, 0x28)});
    drawfx::Note("held", {drawfx::Ptr(Word(self, 0xc)), drawfx::Ptr(Word(self, 0x2c)), drawfx::Ptr(Word(self, 0x30))});
}

void NoteRefs()
{
    for (Fake *f : {&w.framework, &w.window, &w.settings, &w.parser, &w.strategy, &w.object30, &w.standard, &w.plain})
        drawfx::Note("refs", {f->id, uint32_t(f->refs)});
}

constexpr uint32_t kTypes[] = {0x2e11246e, 0x0dcaeb0a, 0x0bd690a9, 0x8dd863bc, 0xed2b6003, T::kDeviceFlag1Message,
                               T::kDeviceFlag40Message, T::kPostProcessingMessage, T::kPowerFlag4Message,
                               T::kPowerFlag10Message, T::kMirrorReflectionsMessage, 0x2e11246f, 0x8dd863bd, 0};
constexpr unsigned kTypeCount = sizeof(kTypes) / sizeof(kTypes[0]);

bool gOriginal = false;
bool gFramework = false;

enum Op : unsigned { kMessageOp, kNullMessage, kQuery, kFaceQuery, kCounts, kInit, kShutdown, kInvalidate, kOpCount };

void RunOp(std::mt19937 &rng, unsigned op)
{
    void *const self = w.self;
    void *const face = static_cast<uint8_t *>(self) + 8;
    gDeviceAnswer = uint8_t(rng() % 2);
    switch (op) {
    case kMessageOp: {
        uint32_t type = rng() % 8 ? kTypes[rng() % kTypeCount] : uint32_t(rng());
        const bool needsWindow = type == T::kPowerFlag4Message || type == T::kPowerFlag10Message;
        const bool needsParser = type == T::kMirrorReflectionsMessage;
        if ((needsWindow && !(gFramework && w.framework.value[0])) ||
            (needsParser && !*GameAddress<void *>(0x10f8fd0)))
            type = 0x2e11246e; // narrowing (the header)
        for (uint8_t &b : w.value) b = uint8_t(rng() % 3 ? rng() % 2 : rng());
        if (rng() % 4 == 0) SetWord(w.value, 4, 1);
        w.standard.Returns(4, type);
        w.plain.Returns(4, type);
        w.window.Returns(31, rng() % 3 ? rng() : rng() % 32);
        Fake &message = rng() % 6 ? w.standard : w.plain;
        drawfx::Note("message", {type, uint32_t(uint8_t(Call<bool>(face, 3, static_cast<void *>(&message))))});
        break;
    }
    case kNullMessage: drawfx::Note("null message", uint32_t(uint8_t(Call<bool>(face, 3, static_cast<void *>(nullptr))))); break;
    case kQuery:
    case kFaceQuery: {
        static constexpr uint32_t kIids[] = {0x452294aa, 1, 0x12345678, 0x65297976};
        const uint32_t iid = rng() % 6 ? kIids[rng() % 4] : uint32_t(rng());
        void *out = nullptr;
        const bool got = Call<bool>(op == kQuery ? self : face, 0, iid, &out);
        drawfx::Note("query", {op, iid, uint32_t(uint8_t(got)), drawfx::Ptr(out)});
        if (got) drawfx::Note("query release", Call<uint32_t>(out, 2));
        break;
    }
    case kCounts: {
        drawfx::Note("addref", Call<uint32_t>(rng() % 2 ? self : face, 1));
        drawfx::Note("addref", Call<uint32_t>(self, 1));
        drawfx::Note("count", Call<uint32_t>(self, 5));
        if (Word(self, 4) > 2) drawfx::Note("remove ref", Call<uint32_t>(self, 4));
        if (Word(self, 4) > 1) drawfx::Note("release", Call<uint32_t>(rng() % 2 ? self : face, 2));
        break;
    }
    case kInit: drawfx::Note("init", uint32_t(uint8_t(Call<bool>(self, 6)))); break;
    case kShutdown:
        if (!gFramework || !w.framework.value[1]) break; // narrowing (the header)
        drawfx::Note("shutdown", uint32_t(uint8_t(Call<bool>(self, 7))));
        break;
    case kInvalidate:
        if (gOriginal) reinterpret_cast<void(__fastcall *)(void *, void *)>(GameAddress<void>(0xcd6b30))(self, nullptr);
        else cTSConfigTargetsAdapters::Invalidate(static_cast<T *>(self), nullptr);
        break;
    }
}

shape::DeleteRecorder *gDeletes = nullptr;

void Run(difftest::Context &ctx, bool original, std::mt19937 &rng)
{
    gOriginal = original;
    gFramework = rng() % 8 != 0;
    w.framework.value[0] = rng() % 6 != 0;
    w.framework.value[1] = rng() % 6 != 0;
    *GameAddress<void *>(0x10c9378) = gFramework ? &w.framework : nullptr;
    *GameAddress<void *>(0x10f8fd0) = rng() % 6 ? &w.parser : nullptr;

    void *const memory = ::operator new(T::kSize);
    std::memset(memory, 0xcd, T::kSize);
    void *const self = original
                           ? reinterpret_cast<void *(__fastcall *)(void *, void *)>(GameAddress<void>(0xcd5770))(memory, nullptr)
                           : static_cast<void *>(cTSConfigTargetsAdapters::Construct(memory, nullptr));
    w.self = self;
    drawfx::AddRange(self, T::kSize, 0x7a000000);
    drawfx::Note("constructor returns its object", uint32_t(self == memory));
    drawfx::Note("tables are the side's",
                 {uint32_t(original ? Word(self, 0) == P(GameAddress<void>(0xeb9c68))
                                    : !InImage(reinterpret_cast<void *>(uintptr_t(Word(self, 0))))),
                  uint32_t(original ? Word(self, 8) == P(GameAddress<void>(0xeb9c8c))
                                    : !InImage(reinterpret_cast<void *>(uintptr_t(Word(self, 8)))))});
    NoteObject();
    drawfx::Note("addref", Call<uint32_t>(self, 1));
    // The members set outside the class: the scene, the watching flag at +0x10, the render strategy and the object at
    // +0x30 (each counted once).
    if (rng() % 4) SetWord(self, 0xc, P(w.scene));
    if (rng() % 2) static_cast<uint8_t *>(self)[0x10] = 1;
    if (rng() % 4) {
        ++w.strategy.refs;
        SetWord(self, 0x2c, P(&w.strategy));
    }
    if (rng() % 3) {
        ++w.object30.refs;
        SetWord(self, 0x30, P(&w.object30));
    }

    const unsigned ops = 4 + rng() % 30;
    for (unsigned i = 0; i < ops; ++i) {
        unsigned op = rng() % (kOpCount + 6);
        if (op >= kOpCount) op = kMessageOp;
        char step[48];
        std::snprintf(step, sizeof step, "op %u (%u)", i, op);
        sgfx::MarkStep(ctx, step);
        drawfx::Note("op", op);
        RunOp(rng, op);
        NoteObject();
    }

    // The end: the last Release (either face), or the deleting destructor (slot 3) with either flag.
    const unsigned end = rng() % 4;
    shape::DeleteRecorder &deletes = *gDeletes;
    deletes.Release();
    deletes.Begin();
    if (end < 2) {
        void *const releaser = end == 0 ? self : static_cast<uint8_t *>(self) + 8;
        for (uint32_t left = Word(self, 4); left > 1; --left) Call<uint32_t>(releaser, 2);
        drawfx::Note("last release", Call<uint32_t>(releaser, 2));
    } else {
        Call<void *>(self, 3, uint32_t(end == 3));
    }
    deletes.End();
    drawfx::Note("end", {end, uint32_t(deletes.Count()), uint32_t(deletes.Deleted(self)),
                         uint32_t(deletes.Count() > 0 && deletes.Is(deletes.Count() - 1, self, T::kSize))});
    if (end == 2) ::operator delete(self); // destroyed, not freed
    deletes.Release();
    NoteRefs();
    w.self = nullptr;
}

struct Scope {
    shape::CodePatch gameNew{GameAddress<void>(0x824632), shape::CodeOf(&GameNew)};
    svcfx::AllocatorScope allocator;
    shape::DeleteRecorder deletes;
    shape::CodePatch deviceFlag{GameAddress<void>(0x18af30), shape::CodeOf(&StandDeviceFlag)};
    shape::CodePatch ourDeviceFlag{shape::CodeOf(&nGZGraphic4::SetCurrentDeviceFlag), shape::CodeOf(&StandDeviceFlag)};
    shape::StandIn addPost{0xd0a2e0, &T::AddPostProcessingShape, &StandAddPostProcessing};
    shape::StandIn removePost{0xd0a240, &T::RemovePostProcessingShape, &StandRemovePostProcessing};
    void *const framework = *GameAddress<void *>(0x10c9378);
    void *const parser = *GameAddress<void *>(0x10f8fd0);
    Scope() { gDeletes = &deletes; }
    ~Scope()
    {
        *GameAddress<void *>(0x10c9378) = framework;
        *GameAddress<void *>(0x10f8fd0) = parser;
        gDeletes = nullptr;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
};

} // namespace

DIFF_TEST(TS_ConfigTargets, 0xcd5770)
{
    Scope scope;
    sgfx::CheckSides(ctx, "config targets", 600, &Build, [&](bool original, std::mt19937 &rng) { Run(ctx, original, rng); });
}

// Every slot of ours (the 8 of the primary table and the 4 of the message target face) is our own code.
DIFF_TEST(TS_ConfigTargets_Slots, 0xcd5980)
{
    void *const self = cTSConfigTargetsAdapters::Construct(::operator new(T::kSize), nullptr);
    const auto *const table = *static_cast<void *const *const *>(self);
    for (unsigned i = 0; i < 8; ++i, ++ctx.cases)
        if (InImage(table[i])) ctx.Fail("slot %u is the image's", i);
    const auto *const face = *reinterpret_cast<void *const *const *>(static_cast<uint8_t *>(self) + 8);
    for (unsigned i = 0; i < 4; ++i, ++ctx.cases)
        if (InImage(face[i])) ctx.Fail("face slot %u is the image's", i);
    Call<void *>(self, 3, 1u);
}
