// Differential tests of cTSConfigMaterialSettings (lane 261127h; src/sg/cTSConfigMaterialSettings.h), the material
// settings' listener, against the image: the constructor 0xb39920 builds the object in 0xc bytes on each side (the
// image's, or ours called by its hook name), then a seeded run of operations goes through the object's own vtables (the
// image's on the original side, ours on ours) and its members (the image's bodies against our hooked members):
// DoMessage on the message target face with every setting type and others (the message having its data or not, the
// value's byte any byte), a null message, QueryInterface on both faces, the counts (slots 1, 2 and the face's 1, 2), Init,
// ReparseShaders and each of the thirteen setters called directly (the argument's low byte 0 or 1, the upper bytes
// random); the run ends with the last Release (either face) or the deleting destructor (slot 3, either flag) under a
// delete recorder. After every operation the object's count word is noted; the fakes log every call: the property
// manager's AddNotification (whether the target is the object's message face, the type, the key's text, the default's
// type and value), the property set's SetProperty (the key's text, the value's type and value), the material parser's
// two slots (the group, the names and values by text) and the message's.
// RVAs verified here: the constructor 0xb39920, the destructors 0xb39950 / 0xb39970, DoMessage 0xb39990, Init 0xb39d50,
// ReparseShaders 0xb3a2d0 and the setters 0xb3a380 .. 0xb3a700.
//
// Narrowings (each beyond what the game ensures or can reach):
//   - Init only with the framework answering the property manager (the original uses it unchecked: ORIGINAL-BUG in src;
//     the game has its property manager from start-up on);
//   - DoMessage only with messages answering the standard message's iid (the original uses the query's result
//     unchecked: ORIGINAL-BUG in src; the property manager sends only standard messages);
//   - the material parser's cache (0x10f8fd0) always set (the empty cache's lookup is GetMaterialParserCached's, ours and
//     verified on its own; the game's scene graph has its parser before any setting changes);
//   - the setters called directly with 0 or 1 in the argument's low byte only: their only caller, DoMessage (ours now),
//     passes a bool. Any byte reaches them through DoMessage's runs, on both sides.
#include "code_patch.h"
#include "difftest.h"
#include "drawfx_core.h"
#include "sgfx.h"
#include "ts_services_fixture.h"

#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPropertySet.h" // GZServiceString
#include "hook/hooks.h"         // MemberAddress
#include "sg/cTSConfigMaterialSettings.h"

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
using T = cTSConfigMaterialSettings;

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
// The property manager: slot 4 AddNotification(target, type, key, default).
inline constexpr auto kManagerSlots = Table<7>({{4, {4, Ret::Int, true, "AddNotification", "auaa"}}}, true);
inline constexpr drawfx::Iface kManager{"cIGZPropertyManagerString", 7, kManagerSlots.data(), false, drawfx::kTestTable};
// The property set: slot 3 SetProperty(key, value).
inline constexpr auto kSetSlots = Table<4>({{3, {2, Ret::Int, true, "SetProperty", "aa"}}}, true);
inline constexpr drawfx::Iface kSet{"cIGZPropertySetString", 4, kSetSlots.data(), false, drawfx::kTestTable};
// The material parser: slot 0 sets a variable (group, name, value), slot 1 removes one (group, name).
inline constexpr auto kParserSlots = Table<2>({{0, {3, Ret::Int, true, "SetVariable", "uss"}},
                                               {1, {2, Ret::Int, true, "RemoveVariable", "us"}}},
                                              false);
inline constexpr drawfx::Iface kParser{"cIMaterialParser", 2, kParserSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kMessageSlots = Table<16>({{4, {0, Ret::Int, true, "GetType", ""}},
                                                 {13, {0, Ret::Int, true, "HasData2", ""}},
                                                 {15, {0, Ret::Int, true, "GetVoid2", ""}}},
                                                true);
inline constexpr drawfx::Iface kMessage{"cIGZMessage2Standard", 16, kMessageSlots.data(), false, drawfx::kTestTable};

struct World {
    Fake framework, manager, set, parser, standard;
    uint8_t value[8] = {}; // the setting's value: its byte at +4
    void *self = nullptr;
};
World w;

uint32_t Answer(Fake &held, void *out)
{
    ++held.refs;
    *static_cast<void **>(out) = &held;
    return 1;
}
// value[0]: whether the property manager is answered, value[1]: whether the property set is.
uint32_t FrameworkGetService(Fake &self, const uint32_t *a)
{
    void *const out = reinterpret_cast<void *>(uintptr_t(a[2]));
    if (a[0] == 0x0ac1887e && a[1] == 0x6bb22f38 && self.value[0]) return Answer(w.manager, out);
    if (a[0] == 0x0ac1887e && a[1] == 0x4bb0d269 && self.value[1]) return Answer(w.set, out);
    return 0;
}

// A GZServiceString's text (the MSVC string: the buffer inline up to 15 characters, else its pointer; the capacity at
// +0x14), and an any's type (its slot 4) and value (an AnyBoolean's byte at +4: the three bytes past it are never set).
void NoteKey(const char *label, uint32_t key)
{
    const auto *const s = reinterpret_cast<const uint8_t *>(uintptr_t(key));
    if (!s) {
        sgfx::NoteText(label, nullptr);
        return;
    }
    const uint32_t cap = Word(s, 0x14);
    drawfx::Note("key length", Word(s, 0x10));
    sgfx::NoteText(label, cap > 15 ? *reinterpret_cast<const char *const *>(s) : reinterpret_cast<const char *>(s));
}
void NoteAny(uint32_t at)
{
    auto *const any = reinterpret_cast<uint8_t *>(uintptr_t(at));
    using TypeFn = uint32_t(__thiscall *)(void *);
    const uint32_t type = (*reinterpret_cast<TypeFn **>(any))[4](any), raw = Word(any, 4);
    drawfx::Note("any type, value", {type, type == 0xcba908e1u ? raw & 0xffu : raw});
}

uint32_t AddNotification(Fake &self, const uint32_t *a)
{
    drawfx::Note("watch", {uint32_t(a[0] == P(w.self) + 8), a[1]});
    NoteKey("watch key", a[2]);
    NoteAny(a[3]);
    return self.value[0];
}
uint32_t SetProperty(Fake &self, const uint32_t *a)
{
    NoteKey("set key", a[0]);
    NoteAny(a[1]);
    return self.value[0];
}

void Build(uint32_t, drawfx::Cells &)
{
    w.framework.Reset<kFramework>(810);
    w.framework.On(5, &FrameworkGetService);
    w.manager.Reset<kManager>(811);
    w.manager.On(4, &AddNotification);
    w.set.Reset<kSet>(812);
    w.set.On(3, &SetProperty);
    w.parser.Reset<kParser>(813);
    w.standard.Reset<kMessage>(814);
    w.standard.AddFace(cIGZMessage2Standard::kIid, w.standard);
    drawfx::AddRange(w.value, sizeof w.value, 0x7b100000);
}

void NoteRefs()
{
    for (Fake *f : {&w.framework, &w.manager, &w.set, &w.parser, &w.standard}) drawfx::Note("refs", {f->id, uint32_t(f->refs)});
}

constexpr uint32_t kTypes[] = {T::kSpecHighlights,    T::kUseShaders,       T::kUsePS30,
                               T::kRaiseLightSnowFF,  T::kReduceBoneWeights, T::kMorph,
                               T::kVS2LoopsFunctional, T::kSimpleTerrain,   T::kFlagSkinnedObjects,
                               T::kGPUCompositing,    T::kImageDataSizeReductionOnLoad, T::kBumpMapping,
                               T::kCausticsEnabled,   T::kUseLODs,          0x6dc9d64c,
                               0x127a97fe,            0x4dc83189,           0};
constexpr unsigned kTypeCount = sizeof(kTypes) / sizeof(kTypes[0]);

// The setters: the image's and ours (thiscall, one stack word).
using SetterFn = void(__fastcall *)(void *, void *, uint32_t);
struct Setter {
    uint32_t rva;
    void *ours;
};
const Setter kSetters[] = {
    {0xb3a380, MemberAddress<&T::SetReduceBoneWeights>()}, {0xb3a3d0, MemberAddress<&T::SetBumpMapping>()},
    {0xb3a410, MemberAddress<&T::SetCausticsEnabled>()},   {0xb3a450, MemberAddress<&T::SetFlagSkinnedObjects>()},
    {0xb3a490, MemberAddress<&T::SetGPUCompositing>()},    {0xb3a4e0, MemberAddress<&T::SetMorph>()},
    {0xb3a530, MemberAddress<&T::SetRaiseLightSnowFF>()},  {0xb3a580, MemberAddress<&T::SetSimpleTerrain>()},
    {0xb3a5c0, MemberAddress<&T::SetSpecHighlights>()},    {0xb3a610, MemberAddress<&T::SetUseLODs>()},
    {0xb3a660, MemberAddress<&T::SetUsePS30>()},           {0xb3a6b0, MemberAddress<&T::SetUseShaders>()},
    {0xb3a700, MemberAddress<&T::SetVS2LoopsFunctional>()},
};
constexpr unsigned kSetterCount = sizeof(kSetters) / sizeof(kSetters[0]);

bool gOriginal = false;
bool gFramework = false;

enum Op : unsigned { kMessageOp, kNullMessage, kQuery, kFaceQuery, kCounts, kInit, kReparse, kSetterOp, kOpCount };

void RunOp(std::mt19937 &rng, unsigned op)
{
    void *const self = w.self;
    void *const face = static_cast<uint8_t *>(self) + 8;
    w.manager.value[0] = rng() % 2;
    w.set.value[0] = rng() % 2;
    switch (op) {
    case kMessageOp: {
        const uint32_t type = rng() % 8 ? kTypes[rng() % kTypeCount] : uint32_t(rng());
        for (uint8_t &b : w.value) b = uint8_t(rng() % 3 ? rng() % 2 : rng());
        w.standard.Returns(4, type);
        // HasData2: its low byte only is the answer (the upper bytes random).
        w.standard.Returns(13, (rng() & 0xffffff00u) | (rng() % 4 ? 1u : 0u));
        w.standard.Returns(15, rng() % 5 ? static_cast<const void *>(w.value) : nullptr);
        drawfx::Note("message", {type, uint32_t(uint8_t(Call<bool>(face, 3, static_cast<void *>(&w.standard))))});
        break;
    }
    case kNullMessage: drawfx::Note("null message", uint32_t(uint8_t(Call<bool>(face, 3, static_cast<void *>(nullptr))))); break;
    case kQuery:
    case kFaceQuery: {
        static constexpr uint32_t kIids[] = {0x452294aa, 1, 0x12345678, 0x65297976};
        const uint32_t iid = rng() % 6 ? kIids[rng() % 4] : uint32_t(rng());
        void *out = nullptr;
        const bool got = Call<bool>(op == kQuery ? self : face, 0, iid, &out);
        drawfx::Note("query", {op, iid, uint32_t(uint8_t(got)), drawfx::Ptr(P(out))});
        if (got) drawfx::Note("query release", Call<uint32_t>(out, 2));
        break;
    }
    case kCounts: {
        drawfx::Note("addref", Call<uint32_t>(rng() % 2 ? self : face, 1));
        drawfx::Note("addref", Call<uint32_t>(self, 1));
        if (Word(self, 4) > 1) drawfx::Note("release", Call<uint32_t>(rng() % 2 ? self : face, 2));
        break;
    }
    case kInit: {
        if (!gFramework || !w.framework.value[0]) break; // narrowing (the header)
        const bool done = gOriginal ? reinterpret_cast<bool(__fastcall *)(void *, void *)>(GameAddress<void>(0xb39d50))(self, nullptr)
                                    : static_cast<T *>(self)->Init();
        drawfx::Note("init", uint32_t(uint8_t(done)));
        break;
    }
    case kReparse:
        if (gOriginal) reinterpret_cast<void(__fastcall *)(void *, void *)>(GameAddress<void>(0xb3a2d0))(self, nullptr);
        else static_cast<T *>(self)->ReparseShaders();
        break;
    case kSetterOp: {
        const Setter &setter = kSetters[rng() % kSetterCount];
        const uint32_t arg = (rng() & 0xffffff00u) | (rng() % 2); // narrowing (the header)
        drawfx::Note("setter", {setter.rva, arg & 0xff});
        reinterpret_cast<SetterFn>(gOriginal ? GameAddress<void>(setter.rva) : setter.ours)(self, nullptr, arg);
        break;
    }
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
    *GameAddress<void *>(0x10f8fd0) = &w.parser; // narrowing (the header)

    void *const memory = ::operator new(T::kSize);
    std::memset(memory, 0xcd, T::kSize);
    void *const self = original
                           ? reinterpret_cast<void *(__fastcall *)(void *, void *)>(GameAddress<void>(0xb39920))(memory, nullptr)
                           : static_cast<void *>(cTSConfigMaterialSettingsConstructor()(memory));
    w.self = self;
    drawfx::AddRange(self, T::kSize, 0x7a000000);
    drawfx::Note("constructor returns its object", uint32_t(self == memory));
    drawfx::Note("tables are the side's",
                 {uint32_t(original ? Word(self, 0) == P(GameAddress<void>(0xe839ac))
                                    : !InImage(reinterpret_cast<void *>(uintptr_t(Word(self, 0))))),
                  uint32_t(original ? Word(self, 8) == P(GameAddress<void>(0xe839c8))
                                    : !InImage(reinterpret_cast<void *>(uintptr_t(Word(self, 8)))))});
    drawfx::Note("count", Word(self, 4));
    drawfx::Note("addref", Call<uint32_t>(self, 1));

    const unsigned ops = 4 + rng() % 30;
    for (unsigned i = 0; i < ops; ++i) {
        unsigned op = rng() % (kOpCount + 6);
        if (op >= kOpCount) op = op % 2 ? kMessageOp : kSetterOp;
        char step[48];
        std::snprintf(step, sizeof step, "op %u (%u)", i, op);
        sgfx::MarkStep(ctx, step);
        drawfx::Note("op", op);
        RunOp(rng, op);
        drawfx::Note("count", Word(self, 4));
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
    if (end == 2) {
        // Destroyed, not freed: the destructor's vtables (cRZUnknown's at the end, as both sides' base destructor
        // leaves them; the face's is not reset by either).
        ::operator delete(self);
    }
    deletes.Release();
    NoteRefs();
    w.self = nullptr;
}

struct Scope {
    shape::CodePatch gameNew{GameAddress<void>(0x824632), shape::CodeOf(&GameNew)};
    svcfx::AllocatorScope allocator;
    shape::DeleteRecorder deletes;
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

DIFF_TEST(SG_ConfigMaterialSettings, 0xb39920)
{
    Scope scope;
    sgfx::CheckSides(ctx, "config material settings", 600, &Build,
                     [&](bool original, std::mt19937 &rng) { Run(ctx, original, rng); });
}

// Every slot of ours (the 4 of the primary table and the 4 of the message target face) is our own code.
DIFF_TEST(SG_ConfigMaterialSettings_Slots, 0xb39970)
{
    void *const self = cTSConfigMaterialSettingsConstructor()(::operator new(T::kSize));
    const auto *const table = *static_cast<void *const *const *>(self);
    for (unsigned i = 0; i < 4; ++i, ++ctx.cases)
        if (InImage(table[i])) ctx.Fail("slot %u is the image's", i);
    const auto *const face = *reinterpret_cast<void *const *const *>(static_cast<uint8_t *>(self) + 8);
    for (unsigned i = 0; i < 4; ++i, ++ctx.cases)
        if (InImage(face[i])) ctx.Fail("face slot %u is the image's", i);
    Call<void *>(self, 3, 1u);
}
