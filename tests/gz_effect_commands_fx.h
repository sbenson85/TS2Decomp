#pragma once
// The fixture of the effect command tests (tests/gz_camera_effect_commands.cpp, gz_water_screen_effect_commands.cpp,
// gz_model_sequence_light_commands.cpp, gz_decal_commands.cpp): the blocks of src/gz/EffectCommands.h in the world of the
// particle command tests. The descriptions are real on both sides (the image's own constructors, copies and destructors
// against our members), compared field by field. The parser's group functions log.
#include "free_recorder.h"
#include "gz_particle_commands.h"
#include "vt_pairs.h"

#include "gz/EffectCommands.h"
#include "ts/cTSCompDescription.h"

#include <algorithm>
#include <initializer_list>

namespace effx {

using namespace ptest;

inline const float kFloats[] = {0.5f, -2.0f, 0.0f, 3.0e38f, 1.0f, -0.0f, 7.25f, 1e-7f, 0.25f, 255.0f, 2.5e-3f, 1.0e-30f, 4.0f, -3.5f};
inline const char *const kChildWords[] = {"a", "bb", "ccc", "dddd", "nope", "", "a much longer name than fifteen", "x y"};

// ---- descriptions ------------------------------------------------------------------------------------------------------

inline float DrawFloat(std::mt19937 &gen) { return kFloats[gen() % std::size(kFloats)]; }

// Contents drawn from `gen`: the two sides draw from generators of the same seed.
inline void Fill(cTSEffectCurve &curve, std::mt19937 &gen)
{
    curve.mKind = gen() % 2 ? cTSEffectCurve::kList : cTSEffectCurve::kWave;
    curve.mValues.assign(gen() % 4, DrawFloat(gen));
}
inline void Fill(std::vector<fxdesc::Color> &colors, std::mt19937 &gen)
{
    colors.clear();
    colors.reserve(gen() % 5);
    for (uint32_t k = gen() % 4; k > 0; --k) colors.emplace_back(k * 2.0f, DrawFloat(gen), -0.0f);
}
inline void Fill(cTSCameraDescription &d, std::mt19937 &gen)
{
    d.mId = gen();
    d.mFlags = gen();
    for (float *f : {&d.mLife, &d.mFade, &d.mShakeAspect, &d.mAttachRadius}) *f = DrawFloat(gen);
    d.mTable = gen();
    for (cTSEffectCurve *c : {&d.mAmplitude, &d.mFrequency, &d.mHeading, &d.mPitch, &d.mRoll, &d.mOrbit, &d.mFov, &d.mNearClip, &d.mFarClip})
        Fill(*c, gen);
    d.mZoom = static_cast<uint8_t>(gen());
    d.mRotate = static_cast<uint8_t>(gen());
    d.mSelect = kTexts[gen() % std::size(kTexts)];
}
inline void Fill(cTSWaterDescription &d, std::mt19937 &gen)
{
    for (auto &w : reinterpret_cast<uint32_t(&)[sizeof(d) / 4]>(d)) w = gen();
}
inline void Fill(cTSScreenDescription &d, std::mt19937 &gen)
{
    d.mId = gen();
    d.mMode = gen();
    d.mFlags = gen();
    Fill(d.mColors, gen);
    Fill(d.mStrength, gen);
    d.mLength = DrawFloat(gen);
    d.mDelay = DrawFloat(gen);
    d.mTexture = kTexts[gen() % std::size(kTexts)];
}
inline void Fill(cTSModelDescription &d, std::mt19937 &gen)
{
    d.mId = gen();
    d.mUnidentified04 = gen();
    d.mName = kTexts[gen() % std::size(kTexts)];
    for (float *f : {&d.mSize, &d.mColor.x, &d.mColor.y, &d.mColor.z, &d.mAlpha}) *f = DrawFloat(gen);
}
inline void Fill(cTSSequenceDescription &d, std::mt19937 &gen)
{
    d.mId = gen();
    d.mFlags = gen();
    d.mEntries.clear();
    d.mEntries.reserve(gen() % 4);
    for (uint32_t k = gen() % 4; k > 0; --k) {
        cTSSequenceEntry entry;
        entry.mPosition.x = DrawFloat(gen);
        entry.mPosition.y = DrawFloat(gen);
        entry.mName = kTexts[gen() % std::size(kTexts)];
        d.mEntries.push_back(entry);
    }
}
inline void Fill(cTSLightDescription &d, std::mt19937 &gen)
{
    d.mId = gen();
    d.mFlags = gen();
    d.mUnidentified08 = gen();
    Fill(d.mColors, gen);
    Fill(d.mUnidentified18, gen);
    Fill(d.mUnidentified28, gen);
    d.mUnidentified38 = DrawFloat(gen);
}
inline void Fill(cTSDecalDescription &d, std::mt19937 &gen)
{
    d.mId = gen();
    d.mFlags = gen();
    d.mTexture = kTexts[gen() % std::size(kTexts)];
    d.mDraw = static_cast<uint8_t>(gen());
    d.mLifeMode = static_cast<uint8_t>(gen());
    for (cTSEffectCurve *c : {&d.mRotate, &d.mSize, &d.mAlpha, &d.mAspect}) {
        Fill(*c, gen);
        if (c->mKind == cTSEffectCurve::kWave) c->mValues.resize(4, DrawFloat(gen)); // a wave has its four values (0xbdcb80)
    }
    Fill(d.mColors, gen);
    for (float *f : {&d.mLife, &d.mAlphaVary, &d.mSizeVary, &d.mRotateVary, &d.mRepeat, &d.mOffset.x, &d.mOffset.y}) *f = DrawFloat(gen);
}

inline void Capture(const cTSEffectCurve &curve)
{
    ExtraWord(curve.mKind);
    ExtraWord(static_cast<uint32_t>(curve.mValues.size()));
    for (float f : curve.mValues) ExtraWord(Bits(f));
}
inline void Capture(const std::vector<fxdesc::Color> &colors)
{
    ExtraWord(static_cast<uint32_t>(colors.size()));
    ExtraWord(static_cast<uint32_t>(colors.capacity()));
    for (const fxdesc::Color &c : colors)
        for (float f : {c.r, c.g, c.b}) ExtraWord(Bits(f));
}
inline void Capture(const cTSCameraDescription &d)
{
    for (uint32_t w : {d.mId, d.mFlags, Bits(d.mLife), Bits(d.mFade), Bits(d.mShakeAspect), d.mTable, uint32_t(d.mZoom),
                       uint32_t(d.mRotate), Bits(d.mAttachRadius)})
        ExtraWord(w);
    for (const cTSEffectCurve *c : {&d.mAmplitude, &d.mFrequency, &d.mHeading, &d.mPitch, &d.mRoll, &d.mOrbit, &d.mFov, &d.mNearClip,
                                    &d.mFarClip})
        Capture(*c);
    ExtraText(d.mSelect.c_str());
}
inline void Capture(const cTSWaterDescription &d) { ExtraBytes(&d, sizeof(d)); }
inline void Capture(const cTSScreenDescription &d)
{
    for (uint32_t w : {d.mId, d.mMode, d.mFlags, Bits(d.mLength), Bits(d.mDelay)}) ExtraWord(w);
    Capture(d.mColors);
    Capture(d.mStrength);
    ExtraText(d.mTexture.c_str());
}
inline void Capture(const cTSModelDescription &d)
{
    for (uint32_t w : {d.mId, d.mUnidentified04, Bits(d.mSize), Bits(d.mColor.x), Bits(d.mColor.y), Bits(d.mColor.z), Bits(d.mAlpha)})
        ExtraWord(w);
    ExtraText(d.mName.c_str());
}
inline void Capture(const cTSSequenceDescription &d)
{
    ExtraWord(d.mId);
    ExtraWord(d.mFlags);
    ExtraWord(static_cast<uint32_t>(d.mEntries.size()));
    ExtraWord(static_cast<uint32_t>(d.mEntries.capacity()));
    for (const cTSSequenceEntry &e : d.mEntries) {
        ExtraWord(Bits(e.mPosition.x));
        ExtraWord(Bits(e.mPosition.y));
        ExtraText(e.mName.c_str());
    }
}
inline void Capture(const cTSLightDescription &d)
{
    for (uint32_t w : {d.mId, d.mFlags, d.mUnidentified08, Bits(d.mUnidentified38)}) ExtraWord(w);
    Capture(d.mColors);
    Capture(d.mUnidentified18);
    Capture(d.mUnidentified28);
}
inline void Capture(const cTSDecalDescription &d)
{
    for (uint32_t w : {d.mId, d.mFlags, uint32_t(d.mDraw), uint32_t(d.mLifeMode), Bits(d.mLife), Bits(d.mAlphaVary), Bits(d.mSizeVary),
                       Bits(d.mRotateVary), Bits(d.mRepeat), Bits(d.mOffset.x), Bits(d.mOffset.y)})
        ExtraWord(w);
    ExtraText(d.mTexture.c_str());
    ExtraWord(static_cast<uint32_t>(d.mTexture.capacity()));
    for (const cTSEffectCurve *c : {&d.mRotate, &d.mSize, &d.mAlpha, &d.mAspect}) Capture(*c);
    Capture(d.mColors);
}

// ---- stand-ins ---------------------------------------------------------------------------------------------------------

// The description under test is in the world's state block. Its flags, its second word, at a call the command makes: a
// mistake in the script throws out of these calls, so it matters which flags are set by then.
constexpr size_t kDescriptionAt = 0x100;
inline void LogFlags()
{
    uint32_t flags;
    std::memcpy(&flags, gStateBase + kDescriptionAt + 4, sizeof flags);
    ExtraWord(flags);
}
inline void __cdecl Curve(void *curve, void *args, void *face, uint32_t least)
{
    RotateCurve(curve, args, face, least);
    LogFlags();
}
// A slot of the arguments or of the parser's face that takes one argument.
template <int kSlot> uint32_t __fastcall WatchedSlot(void *self, void *, uint32_t a)
{
    const uint32_t result = Record(self, kSlot, a, 0, 0, 0);
    LogFlags();
    return result;
}

// The parser's group handling (args, name, kind, false) and its anonymous-description handling (args, component, whether to
// ignore the length).
inline void __fastcall Group(void *self, void *, void *args, const char *name, uint32_t kind, bool ignoreLength)
{
    Log(84, Where(self), reinterpret_cast<uint32_t>(args), reinterpret_cast<uint32_t>(name), kind);
    ExtraWord(ignoreLength);
}
template <class Component> void __fastcall GroupObject(void *self, void *, void *args, Component *component, bool ignoreLength)
{
    Log(85, Where(self), reinterpret_cast<uint32_t>(args), component != nullptr, ignoreLength);
    if (!component) return;
    const auto *w = reinterpret_cast<const uint32_t *>(component);
    ExtraWord(vtpair::ToGame(w[0]));
    ExtraWord(vtpair::ToGame(w[1]));
    ExtraWord(w[2]); // the count (1: the command's own reference)
    Capture(component->mDescription);
}
// `Component`: what the group command under test makes without a name.
template <class Component> struct EffectStandsOf {
    shape::StandIn curve{0xbd1a50u, &ParseEffectCurve, &Curve};
    shape::StandIn group{0xbcd940u, shape::MemberCode(&cTSEffectsParser::AddGroupEffect), &Group};
    shape::StandIn groupObject{0xbcd810u, shape::MemberCode(&cTSEffectsParser::AddGroupObject), &GroupObject<Component>};
};
using EffectStands = EffectStandsOf<cTSCameraComponentDescription>;

// The effect collection's slot 7 (name, component): the component's words and description, then it is freed.
template <class Component> uint32_t __fastcall AddDescription(void *self, void *, const char *name, Component *component)
{
    Record(self, 7, 0, component != nullptr);
    ExtraText(name);
    if (component) {
        const auto *w = reinterpret_cast<const uint32_t *>(component);
        ExtraWord(vtpair::ToGame(w[0]));
        ExtraWord(vtpair::ToGame(w[1]));
        ExtraWord(w[2]);
        ExtraWord(static_cast<uint32_t>(HeapSize(GetProcessHeap(), 0, component)));
        Capture(component->mDescription);
        using D = typename Component::Description;
        component->mDescription.~D();
        ::operator delete(component);
    }
    return 0;
}

// A block's slot 10 (AddCommand): the command's words but its description (left unset by the original) and its name;
// then it is freed.
inline uint32_t __fastcall AddCommand(void *self, void *, void *command)
{
    // The block's parser and its commands' state at the call, which the real AddCommand gives the command.
    const auto *const block = static_cast<const uint32_t *>(self);
    gLog.push_back({-1, 10, Where(self), {command != nullptr, block[1], block[3], 0}});
    if (!command) return 0;
    const uint32_t *w = static_cast<const uint32_t *>(command);
    const uint32_t size = static_cast<uint32_t>(HeapSize(GetProcessHeap(), 0, command));
    ExtraWord(size);
    ExtraWord(vtpair::ToGame(w[0]));
    ExtraWord(w[1]);
    ExtraWord(w[2]);
    auto *name = reinterpret_cast<std::string *>(static_cast<uint8_t *>(command) + 0x10);
    ExtraText(name->c_str());
    name->~basic_string();
    // Scrubbed: the next side's command may be given the same block, and must not find this one's words in it.
    std::memset(command, 0xee, size);
    ::operator delete(command);
    return 0;
}

// The registration's parser slot 4: the block's words that are not heap pointers, its names and its description; then
// it is freed.
template <class Description> uint32_t __fastcall RegisterBlock(void *self, void *, void *block)
{
    gLog.push_back({-1, 4, Where(self), {block != nullptr, 0, 0, 0}});
    if (!block) return 0;
    auto *base = static_cast<cp::cBlockCommandBase *>(block);
    auto *description = reinterpret_cast<Description *>(static_cast<uint8_t *>(block) + 0x48);
    auto *name = reinterpret_cast<std::string *>(description + 1);
    const uint32_t size = static_cast<uint32_t>(HeapSize(GetProcessHeap(), 0, block));
    const uint32_t *w = static_cast<const uint32_t *>(block);
    ExtraWord(size);
    ExtraWord(vtpair::ToGame(w[0]));
    ExtraWord(w[3]);
    ExtraWord(base->mCommands.size);
    ExtraWord(base->mCommands.bucketCount);
    ExtraText(reinterpret_cast<const char *>(w[0x44 / 4]));
    Capture(*description);
    ExtraText(name->c_str());
    name->~basic_string();
    description->~Description();
    base->Destruct();
    std::memset(block, 0xee, size);
    ::operator delete(block);
    return 0;
}

// ---- cases ---------------------------------------------------------------------------------------------------------------

// The pointer at `at` in an object's bytes.
inline void SetPointer(void *at, const void *value) { std::memcpy(at, &value, sizeof value); }
inline const void *PointerAt(const void *at)
{
    const void *value;
    std::memcpy(&value, at, sizeof value);
    return value;
}

// Our table of a class, from an object of it (vtpair).
template <class C> const void *CommandTable()
{
    static const C command("");
    return PointerAt(&command);
}
template <class C> const void *BlockTable()
{
    static const C block;
    return PointerAt(&block);
}
template <class C> constexpr vtpair::Entry CommandPair(const char *name) { return {name, C::kVTable, &CommandTable<C>}; }
template <class C> constexpr vtpair::Entry BlockPair(const char *name) { return {name, C::kVTable, &BlockTable<C>}; }
// Our tables of a component (its two faces).
template <class Component, size_t kFace> const void *ComponentTable()
{
    static Component component;
    return PointerAt(reinterpret_cast<const uint8_t *>(&component) + 4 * kFace);
}

using ArgumentsFn = void (*)(World &, std::mt19937 &);

// The face's slot 39 (an RGB colour): the next of gVectors, `out` or elsewhere.
inline float *__fastcall FaceEvalColorRGB(void *self, void *, float *out, const char *text)
{
    Record(self, 39, Arg(out), reinterpret_cast<uint32_t>(text));
    const float *v = gVectors[gVectorNext++ % 4];
    for (int k = 0; k < 3; ++k) out[k] = v[k];
    return gReturnElsewhere ? gElsewhere : out;
}

// One case's arguments: one of `counts` for the number of positional words, some of the switches and some of the switches
// with an argument, and the face's answers.
inline void DrawArguments(World &w, std::mt19937 &gen, std::initializer_list<uint32_t> counts,
                          std::initializer_list<const char *> switches, std::initializer_list<const char *> switchArguments)
{
    for (auto &s : w.argv) s = kChildWords[gen() % std::size(kChildWords)];
    gPositionalCount = static_cast<int32_t>(counts.begin()[gen() % counts.size()]);
    const uint32_t density = 1 + gen() % 4; // 4: all of them
    gSwitches.clear();
    for (const char *s : switches)
        if (gen() % 4 < density) gSwitches.push_back({s, gen() % 3 == 0 ? 0x100u : 1u});
    static const char *switchValues[8];
    gSwitchArgs.clear();
    size_t next = 0;
    for (const char *s : switchArguments) {
        const char *&value = switchValues[next++ % std::size(switchValues)];
        value = kChildWords[gen() % std::size(kChildWords)];
        if (gen() % 4 < density) gSwitchArgs.push_back({s, &value});
    }
    for (float &f : gFloats) f = DrawFloat(gen);
    for (auto &v : gVectors)
        for (float &f : v) f = DrawFloat(gen);
    for (float &f : gElsewhere) f = DrawFloat(gen);
    for (float &f : gRanged) f = DrawFloat(gen);
    gReturnElsewhere = gen() % 3 == 0;
    w.faceVt.slots[31] = reinterpret_cast<void *>(&FaceEvalFloat);
    w.faceVt.slots[34] = reinterpret_cast<void *>(&FaceEvalVector2);
    w.faceVt.slots[39] = reinterpret_cast<void *>(&FaceEvalColorRGB);
    w.argsVt.slots[1] = reinterpret_cast<void *>(&ArgsTakeSwitch);
    w.argsVt.slots[3] = reinterpret_cast<void *>(&ArgsTakeSwitchArgs);
}

// A command inside a block, on a real description filled at random in the world's state block.
template <class C, class Description> void ChildCases(difftest::Context &ctx, uint32_t rva, int cases, ArgumentsFn arguments)
{
    auto orig = ctx.Original<ExecuteFn>(rva);
    EffectStands stands;
    shape::StandIn ranged{0xaf6f80u, &cp::EvalFloatInRange, &RangedFloat};
    std::mt19937 gen(rva);
    for (int i = 0; i < cases; ++i) {
        World w(gen);
        gObjectBase = w.cmd;
        gStateBase = w.state;
        SetPointer(w.cmd + 4, w.face);
        SetPointer(w.cmd + 0xc, w.state + kDescriptionAt);
        std::memset(w.state + kDescriptionAt, 0, sizeof(Description));
        arguments(w, gen);
        const uint32_t seed = gen(); // of the description's contents
        w.before = [&] {
            gFloatNext = gVectorNext = gRangedNext = 0;
            std::mt19937 contents(seed);
            Fill(*new (w.state + kDescriptionAt) Description, contents);
        };
        w.after = [&] {
            auto *const description = reinterpret_cast<Description *>(w.state + kDescriptionAt);
            Capture(*description);
            description->~Description();
            std::memset(w.state + kDescriptionAt, 0, sizeof(Description));
        };
        char what[64];
        std::snprintf(what, sizeof(what), "%08x case %d", rva, i);
        Run(
            ctx, what, w.Regions(), [&] { orig(w.cmd, w.args); },
            [&] { reinterpret_cast<C *>(w.cmd)->C::Execute(reinterpret_cast<cp::cIArguments *>(w.args)); }, [&] { w.After(); },
            [&] { w.Before(); });
    }
}

// A command inside an effect's group.
template <class C, class Component = cTSCameraComponentDescription>
void GroupCases(difftest::Context &ctx, uint32_t rva, int cases, ArgumentsFn arguments)
{
    auto orig = ctx.Original<ExecuteFn>(rva);
    EffectStandsOf<Component> stands;
    std::mt19937 gen(rva);
    for (int i = 0; i < cases; ++i) {
        World w(gen);
        gObjectBase = w.cmd;
        gStateBase = w.state;
        SetPointer(w.cmd + 4, w.face);
        SetPointer(w.cmd + 0xc, w.state);
        arguments(w, gen);
        w.before = [&] { gFloatNext = gVectorNext = 0; };
        char what[64];
        std::snprintf(what, sizeof(what), "group %08x case %d", rva, i);
        Run(
            ctx, what, w.Regions(), [&] { orig(w.cmd, w.args); },
            [&] { reinterpret_cast<C *>(w.cmd)->C::Execute(reinterpret_cast<cp::cIArguments *>(w.args)); }, [&] { w.After(); },
            [&] { w.Before(); });
    }
}

// A group command that makes a description of its own lets go of it: the blocks each side leaves allocated, with the
// switches given (`arguments`) and with none, where `modelEffect` throws.
template <class C, class Component> void GroupLeakCases(difftest::Context &ctx, uint32_t rva, ArgumentsFn arguments)
{
    auto orig = ctx.Original<ExecuteFn>(rva);
    EffectStandsOf<Component> stands;
    std::mt19937 gen(rva);
    for (int i = 0; i < 20; ++i) {
        World w(gen);
        gObjectBase = w.cmd;
        gStateBase = w.state;
        SetPointer(w.cmd + 4, w.face);
        SetPointer(w.cmd + 0xc, w.state);
        arguments(w, gen);
        gPositionalCount = 0;
        if (i % 2) gSwitchArgs.clear();
        gLog.reserve(256);
        gExtra.reserve(4096);
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            gExtra.clear();
            const difftest::AllocationCounter counter;
            RunGuarded([&] {
                if (side) reinterpret_cast<C *>(w.cmd)->C::Execute(reinterpret_cast<cp::cIArguments *>(w.args));
                else orig(w.cmd, w.args);
            });
            if (counter.Allocations() == 0) ctx.Fail("group %08x case %d side %d: made no description", rva, i, side);
            if (counter.Blocks() != 0) ctx.Fail("group %08x case %d side %d: %lld blocks left", rva, i, side, counter.Blocks());
        }
    }
}

inline void GroupRegisterCases(difftest::Context &ctx, uint32_t rva, void(__cdecl *ours)(cp::cIBlockCommand *))
{
    auto orig = ctx.Original<void(__cdecl *)(void *)>(rva);
    FakeVTable blockVt{-3};
    blockVt.slots[10] = reinterpret_cast<void *>(&AddCommand);
    std::mt19937 gen(rva);
    for (int i = 0; i < 4; ++i) {
        World w(gen);
        RandomObject(w, 0x44);
        SetPointer(gObject, blockVt.slots);
        char what[64];
        std::snprintf(what, sizeof(what), "group commands %08x case %d", rva, i);
        Run(
            ctx, what, With(w, gObject, 0x44), [&] { orig(gObject); },
            [&] { ours(reinterpret_cast<cp::cIBlockCommand *>(gObject)); }, [&] { w.After(); }, [&] { w.Before(); });
    }
}

template <class Description> void RegisterCases(difftest::Context &ctx, uint32_t rva, void(__cdecl *ours)(cp::cIBaseParser *))
{
    auto orig = ctx.Original<void(__cdecl *)(void *)>(rva);
    FakeVTable parserVt{-4};
    parserVt.slots[4] = reinterpret_cast<void *>(&RegisterBlock<Description>);
    std::mt19937 gen(rva);
    for (int i = 0; i < 4; ++i) {
        World w(gen);
        RandomObject(w, 0x10);
        SetPointer(gObject, parserVt.slots);
        char what[64];
        std::snprintf(what, sizeof(what), "blocks %08x case %d", rva, i);
        Run(
            ctx, what, With(w, gObject, 0x10), [&] { orig(gObject); }, [&] { ours(reinterpret_cast<cp::cIBaseParser *>(gObject)); },
            [&] { w.After(); }, [&] { w.Before(); });
    }
}

template <class C> void SetContextCases(difftest::Context &ctx, uint32_t rva)
{
    auto orig = ctx.Original<SetContextFn>(rva);
    FakeVTable blockVt{-3};
    blockVt.slots[10] = reinterpret_cast<void *>(&AddCommand);
    std::mt19937 gen(rva);
    for (int i = 0; i < 20; ++i) {
        World w(gen);
        RandomObject(w, sizeof(C));
        SetPointer(gObject, blockVt.slots);
        w.parserVt.ret[43] = w.RandomResult();
        void *state = gen() % 4 == 0 ? nullptr : w.state + 4;
        char what[64];
        std::snprintf(what, sizeof(what), "SetContext %08x case %d", rva, i);
        Run(
            ctx, what, With(w, gObject, sizeof(C)), [&] { orig(gObject, w.parser, state); },
            [&] { reinterpret_cast<C *>(gObject)->C::SetContext(reinterpret_cast<cp::cIBaseParser *>(w.parser), state); },
            [&] { w.After(); }, [&] { w.Before(); });
    }
}

// A block's world: the object, its face at +4 another one than the state's, its parser state the world's state block
// (with or without the effect collection at +0x1b0), a real description and a real name.
template <class Component> struct BlockWorld {
    using Description = typename Component::Description;
    static constexpr size_t kDescription = 0x48, kName = kDescription + sizeof(Description), kSize = kName + sizeof(std::string);

    World &w;
    FakeVTable collectionVt{40}, foundVt{41};
    uint32_t collection[4] = {};
    // The description a `: base` finds: its Release logs.
    struct Found {
        const void *vtable;
        uint32_t refCount[2];
        Description description;
    } found{};
    const char *name;
    uint32_t seed;

    explicit BlockWorld(World &world) : w(world)
    {
        RandomObject(w, kSize);
        SetPointer(gObject + 0x40, w.state);
        SetPointer(gObject + 0x200, w.faceVt.slots);
        SetPointer(gObject + 4, gObject + 0x200);
        collectionVt.slots[8] = reinterpret_cast<void *>(&ManagerFind);
        collectionVt.slots[7] = reinterpret_cast<void *>(&AddDescription<Component>);
        foundVt.Set<8>(0);
        static_assert(offsetof(Found, description) == 0xc);
        found.vtable = foundVt.slots;
        Fill(found.description, w.gen);
        collection[0] = reinterpret_cast<uint32_t>(collectionVt.slots);
        w.Put(0x1b0, w.gen() % 4 == 0 ? 0 : reinterpret_cast<uint32_t>(collection));
        name = kBlockWords[w.gen() % std::size(kBlockWords)];
        seed = w.gen();
        std::memset(gObject + kDescription, 0, kSize - kDescription);
        w.before = [this] {
            std::mt19937 contents(seed);
            Fill(*new (gObject + kDescription) Description, contents);
            new (gObject + kName) std::string(name);
        };
        w.after = [this] {
            auto *description = reinterpret_cast<Description *>(gObject + kDescription);
            auto *text = reinterpret_cast<std::string *>(gObject + kName);
            Capture(*description);
            ExtraText(text->c_str());
            description->~Description();
            text->~basic_string();
            std::memset(gObject + kDescription, 0, kSize - kDescription);
        };
    }
};

// `switches`: the block's own, some of them given.
template <class C, class Component>
void ExecuteCases(difftest::Context &ctx, uint32_t rva, std::initializer_list<const char *> switches = {})
{
    auto orig = ctx.Original<ExecuteFn>(rva);
    std::mt19937 gen(rva);
    const int32_t counts[] = {1, 2, 3, 3, 3, 0, static_cast<int32_t>(0x80000003u)};
    const char *const separators[] = {":", ":", ":", ";", "::", ""};
    for (int i = 0; i < 200; ++i) {
        World w(gen);
        BlockWorld<Component> e(w);
        gPositionalCount = counts[gen() % std::size(counts)];
        for (auto &s : w.argv) s = kBlockWords[gen() % std::size(kBlockWords)];
        w.argv[1] = separators[gen() % std::size(separators)];
        gSwitches.clear();
        for (const char *s : switches)
            if (gen() % 2) gSwitches.push_back({s, gen() % 3 == 0 ? 0x100u : 1u});
        w.argsVt.slots[1] = reinterpret_cast<void *>(&ArgsTakeSwitch);
        gFindResult = gen() % 4 == 0 ? 0 : (gen() % 3 == 0 ? 0x100 : 1);
        gFound = (gFindResult & 0xff) || gen() % 2 ? &e.found : nullptr;
        char what[64];
        std::snprintf(what, sizeof(what), "Execute %08x case %d", rva, i);
        Run(
            ctx, what, With(w, gObject, sizeof(C)), [&] { orig(gObject, w.args); },
            [&] { reinterpret_cast<C *>(gObject)->C::Execute(reinterpret_cast<cp::cIArguments *>(w.args)); }, [&] { w.After(); },
            [&] { w.Before(); });
    }
}

template <class C, class Component> void EndBlockCases(difftest::Context &ctx, uint32_t rva)
{
    auto orig = ctx.Original<VoidFn>(rva);
    std::mt19937 gen(rva);
    for (int i = 0; i < 80; ++i) {
        World w(gen);
        BlockWorld<Component> e(w);
        char what[64];
        std::snprintf(what, sizeof(what), "EndBlock %08x case %d", rva, i);
        Run(
            ctx, what, With(w, gObject, sizeof(C)), [&] { orig(gObject); }, [&] { reinterpret_cast<C *>(gObject)->C::EndBlock(); },
            [&] { w.After(); }, [&] { w.Before(); });
    }
}

// The deleting destructor (the original's against slot 12 of our table) on a filled block: what it frees.
template <class C> void DestructorCases(difftest::Context &ctx, uint32_t rva)
{
    std::mt19937 gen(rva);
    for (int i = 0; i < 40; ++i) {
        const uint32_t seed = gen(), flags = gen() % 2 ? 1u : 0xfffffffeu;
        const char *const name = kTexts[gen() % std::size(kTexts)];
        size_t sizes[2][64], counts[2];
        bool same[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 contents(seed);
            C *const block = new C;
            Fill(block->mDescription, contents);
            block->mName = name;
            const auto destructor = side ? reinterpret_cast<DtorFn>(PointerAt(static_cast<const uint8_t *>(PointerAt(block)) + 4 * 12)) : ctx.Original<DtorFn>(rva);
            difftest::FreeRecorder frees;
            same[side] = destructor(block, flags) == block;
            frees.Stop();
            counts[side] = frees.SortedSizes(sizes[side], 64);
            if (frees.Freed(block) != ((flags & 1) != 0)) ctx.Fail("destructor %08x case %d side %d: the block freed", rva, i, side);
            if (!(flags & 1)) ::operator delete(block);
        }
        if (!same[0] || !same[1]) ctx.Fail("destructor %08x case %d: the result", rva, i);
        if (counts[0] != counts[1] || !std::equal(sizes[0], sizes[0] + counts[0], sizes[1]))
            ctx.Fail("destructor %08x case %d: %u blocks freed, ours %u", rva, i, static_cast<uint32_t>(counts[0]),
                     static_cast<uint32_t>(counts[1]));
    }
}

// The deleting destructor of the commands, 0xbcd710 (folded: every cTSEffectsCommandT's), against slot 9 of our table: the
// name's memory freed, and the command's own by flags & 1.
template <class C> void CommandDestructorCases(difftest::Context &ctx)
{
    for (const char *const name : {"", "fifteen letters", "a name too long to stay inside the string"})
        for (const uint32_t flags : {0u, 1u, 2u, 3u}) {
            size_t sizes[2][8], counts[2];
            for (int side = 0; side < 2; ++side) {
                C *const command = new C(name);
                const auto destructor =
                    side ? reinterpret_cast<DtorFn>(const_cast<void *>(PointerAt(static_cast<const uint8_t *>(PointerAt(command)) + 4 * 9)))
                         : ctx.Original<DtorFn>(0xbcd710);
                difftest::FreeRecorder frees;
                const bool same = destructor(command, flags) == command;
                frees.Stop();
                counts[side] = frees.SortedSizes(sizes[side], 8);
                if (!same) ctx.Fail("command destructor '%s' %x side %d: the result", name, flags, side);
                if (frees.Freed(command) != ((flags & 1) != 0)) ctx.Fail("command destructor '%s' %x side %d: the command freed", name, flags, side);
                if (!(flags & 1)) ::operator delete(command);
            }
            if (counts[0] != counts[1] || !std::equal(sizes[0], sizes[0] + counts[0], sizes[1]))
                ctx.Fail("command destructor '%s' %x: %zu blocks freed, ours %zu", name, flags, counts[0], counts[1]);
        }
}

} // namespace effx
