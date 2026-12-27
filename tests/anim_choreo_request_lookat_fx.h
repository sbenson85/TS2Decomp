// Fixture of the cChoreoRequestLookAt tests (lane 261125a): tests/anim_choreo_request_lookat.cpp. Built on chorqa
// (tests/anim_choreo_request_anim_fx.h: cChoreoRequestAnim's world, its shape and its outcome) and chorq
// (tests/anim_choreo_fx.h), both read only.
//
// A request is the complete object (0x154 bytes, the side's first block): the side's constructor with flag 1, then
// cChoreoRequestAnim's drawn members (chorqa::LayAnim) and ours: the name (+0xec, a cRZString: its text inline or in a
// side block of its own), the speeds, the hold times, the look state and the flags (+0x10c .. +0x126).
//
// The fakes added to chorqa's, each from the real object it stands for:
//   kIn 15      GetGZStr(string) (the stream's: cGZPersistDBSerialRecord's GetFieldString, src/gz): the drawn text
//               through the string's own table (slot 4 FromChar(""), slot 20 Append(text, length)), or 0 and the string
//               untouched (a failed read); logged.
//   kOut 15     SetGZStr(string) (cRZOFStream's, src/gz/MaterialCommands.cpp): the string's length (slot 7) and text
//               (slot 5) logged.
//   the channel owner   nGZSceneGraph::ChannelOwnerOf (0xae42c0, src/sg/SGUtilities.h) stood in: the node logged, null
//               or kTarget3 as the cIActiveAnimLookAt face of the cActiveAnimLookAt playing it (src/sg/cActiveAnimLookAt.h):
//               slot 8 Target (value[3]: null, another object, or one of this request's faces), slot 9 Weight (value[4],
//               in st0, logged).
#pragma once
#include "anim_choreo_request_anim_fx.h"
#include "code_patch.h"
#include "sg/SGUtilities.h"
#include "sg/cChoreoRequestLookAt.h"

#include <algorithm>
#include <cstring>

#define CHORQL_TABLES(X)                                                                                                   \
    X(CrlVt, "??_7cChoreoRequestLookAt@nGZSceneDBAnim@@6BcChoreoRequest@1@@", 0xe673cc)                                    \
    X(CrlVtUnknown, "??_7cChoreoRequestLookAt@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe673dc)                                 \
    X(CrlVtFace, "??_7cChoreoRequestLookAt@nGZSceneDBAnim@@6BcIChoreoRequest@1@@", 0xe673ec)                               \
    X(CrlVtAnim, "??_7cChoreoRequestLookAt@nGZSceneDBAnim@@6BcIChoreoRequestAnim@1@@", 0xe674f0)                           \
    X(CrlVtLook, "??_7cChoreoRequestLookAt@nGZSceneDBAnim@@6BcIChoreoRequestLookAt@1@@", 0xe67520)                         \
    X(CrlVbt, "??_8cChoreoRequestLookAt@nGZSceneDBAnim@@7BcChoreoRequest@1@@", 0xe67568)                                   \
    X(CrlVbtFace, "??_8cChoreoRequestLookAt@nGZSceneDBAnim@@7BcIChoreoRequest@1@@", 0xe6757c)                              \
    X(CrlVbtAnim, "??_8cChoreoRequestLookAt@nGZSceneDBAnim@@7BcIChoreoRequestAnim@1@@", 0xe67584)                          \
    X(CrlVbtLook, "??_8cChoreoRequestLookAt@nGZSceneDBAnim@@7B@", 0xe67590)
VTFACES_TABLES(CHORQL_TABLES);

namespace chorql {

using namespace chorqa;
using L = cChoreoRequestLookAt;

constexpr uint32_t kIidLook = cIChoreoRequestLookAt::kIid;
constexpr uint32_t evName = 0xc4, evOwner = 0xc5, evNameOut = 0xc6;
constexpr uint32_t kNaN = 0x7fc00000;

inline uint32_t MappedLookAt(uint32_t w)
{
    // Map our vtables before SideWord's IsDrawn check so a randomly drawn 32-bit word colliding with a linked vtable
    // address never suppresses vtable normalization (same order as MappedLoco in anim_choreo_request_loco_fx.h).
    return SideWord(VTFACES_MAP(CHORQL_TABLES, w, VTFACES_MAP(CHORQA_TABLES, w, VTFACES_MAP(CHORQ_TABLES, w, w))));
}
// 0x154 bytes; the vbtable's words 1..4 the faces (+0x12c, +0x134, +0x140, +0x14c from +4).
inline const Shape kLookAtShape{L::kSize, 0xa22690, &AN_cChoreoRequestLookAt_Constructor, &MappedLookAt,
                                {-4, 0x128, 0x130, 0x13c, 0x148}, 5};

// The names: empty, short, the inline buffer's last fit (15) and first miss (16), longer. Never 4096 or more (the
// library's big blocks are aligned by hand).
inline const char *const kNames[] = {
    "",
    "head",
    "fifteen chars!!",
    "sixteen chars!!!",
    "a_target_name_of_forty_characters_long_x",
    "a_much_longer_target_name_that_goes_on_and_on_for_about_a_hundred_characters_to_grow_the_buffer_twice",
};
constexpr unsigned kNameCount = unsigned(std::size(kNames));

// ---- a world: cChoreoRequestAnim's and ours ----
struct LWorld {
    AWorld a;
    uint32_t f10c, f110, w114, flag118, state, w120, flags124;
    unsigned name;     // the laid name (kNames)
    bool heap;         // laid in a block of its own (always from 16 characters)
    unsigned extra;    // the block's capacity beyond the text
    unsigned readName; // the stream's name (kNames)
    bool readOk;       // the stream's GetGZStr answers 1
    unsigned owner;    // the channel owner: 0 none, 1 targets another object, 2 targets null, 3 this request's
                       // cIChoreoRequestLookAt face, 4 its cIChoreoRequest face, 5 its cIGZUnknown
    uint32_t weight;   // the owner's Weight
    uint32_t tail[12]; // the stream's words past chorq's script (LPop)
};

inline uint32_t SomeLookFloat(std::mt19937 &rng)
{
    return Pick(rng, {Fl(0.0f), Fl(-0.0f), kNaN, Fl(L::kQuarterTurns), Fl(Uni(rng, -10.0f, 10.0f)),
                      Fl(Uni(rng, 0.0f, 4.0f))});
}
inline uint32_t SomeWeight(std::mt19937 &rng)
{
    return Pick(rng, {Fl(0.5f), Fl(std::nextafter(0.5f, 0.0f)), Fl(std::nextafter(0.5f, 1.0f)), Fl(1.5f), Fl(2.5f),
                      Fl(-0.5f), Fl(-1.5f), Fl(-0.0f), Fl(0.0f), kNaN, Fl(1e9f), Fl(Uni(rng, -5.0f, 100.0f)),
                      Fl(float(rng() % 200))});
}
// A byte flag (narrowing: every write of it is a bool), the padding drawn.
inline uint32_t SomeFlags(std::mt19937 &rng) { return (rng() & ~0xffffu) | rng() % 2 | (rng() % 2) << 8; }

inline LWorld DrawLook(std::mt19937 &rng)
{
    LWorld l{};
    l.a = DrawAnim(rng);
    l.f10c = SomeLookFloat(rng), l.f110 = SomeLookFloat(rng);
    l.w114 = rng() % 2 ? rng() % 2001 : rng();
    l.flag118 = SomeBool(rng);
    l.state = rng() % 3 ? 0x26ac + rng() % 7 : rng();
    l.w120 = rng() % 2 ? rng() % 2001 : rng();
    l.flags124 = SomeFlags(rng);
    l.name = rng() % kNameCount;
    l.heap = std::strlen(kNames[l.name]) >= 16 || rng() % 4 == 0;
    l.extra = rng() % 3 ? 0 : rng() % 20;
    l.readName = rng() % kNameCount;
    l.readOk = rng() % 5;
    l.owner = rng() % 6;
    l.weight = SomeWeight(rng);
    std::mt19937 tr(l.w114 ^ l.w120 * 2654435761u); // its own draws, so the other tests' seeds keep their worlds
    for (uint32_t &t : l.tail) t = Pick(tr, {0, 1, 2, 3, tr() % 2001, tr()});
    return l;
}

// ---- the fakes ----
inline LWorld gLook;

using StrCall1 = void(__fastcall *)(void *, void *, const char *);
using StrCall2 = void *(__fastcall *)(void *, void *, const char *, uint32_t);
using StrGet = uint32_t(__fastcall *)(void *, void *);
inline void *StrSlot(void *str, unsigned slot)
{
    void **table;
    std::memcpy(&table, str, 4);
    return table[slot];
}

inline uint32_t GetName(svcfx::Obj *, uint32_t *a)
{
    void *const str = reinterpret_cast<void *>(uintptr_t(a[0]));
    Ev(evName), Ev(SideWord(a[0])), Ev(gLook.readName), Ev(gLook.readOk);
    if (!gLook.readOk) return 0;
    const char *const text = kNames[gLook.readName];
    reinterpret_cast<StrCall1>(StrSlot(str, 4))(str, nullptr, "");
    reinterpret_cast<StrCall2>(StrSlot(str, 20))(str, nullptr, text, uint32_t(std::strlen(text)));
    return 1;
}
inline uint32_t PutName(svcfx::Obj *, uint32_t *a)
{
    void *const str = reinterpret_cast<void *>(uintptr_t(a[0]));
    const uint32_t length = reinterpret_cast<StrGet>(StrSlot(str, 7))(str, nullptr);
    const char *const text = reinterpret_cast<const char *>(uintptr_t(reinterpret_cast<StrGet>(StrSlot(str, 5))(str, nullptr)));
    Ev(evNameOut), Ev(SideWord(a[0])), Ev(length);
    for (uint32_t i = 0; i < length && i < 256; ++i) Ev(uint8_t(text[i]));
    return 1;
}

inline void *__cdecl StandOwner(void *animated)
{
    Ev(evOwner), Ev(SideWord(P(animated)));
    return gLook.owner ? &F(kTarget3) : nullptr;
}
struct OwnerStand {
    shape::StandIn owner{0xae42c0, &nGZSceneGraph::ChannelOwnerOf, &StandOwner};
};

// The load stream's Gets as chorq::Pop, but past chorq's kScript words they go on with the world's tail (chorq repeats
// its last word there, and the base's Read uses most of the script, so the class's own words would all be equal).
inline uint32_t LPop(svcfx::Obj *, uint32_t *a)
{
    const unsigned i = gPos++;
    const uint32_t v = i < kScript ? gScript[i] : gLook.tail[std::min<unsigned>(i - kScript, std::size(gLook.tail) - 1)];
    Ev(evPop), Ev(v);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), &v, 4);
    return 1;
}

inline void BuildLookFakes(const LWorld &l, uint8_t *obj)
{
    for (unsigned s : {8u, 9u, 12u}) F(kIn).Set(s, "x", 0u, &LPop);
    F(kIn).Set(15, "x", 0u, &GetName);
    F(kOut).Set(15, "x", 0u, &PutName);
    F(kTarget3).Set(8, "", 0u, &Value<3>);
    F(kTarget3).table[9] = Code(&FloatOf<9, 4>);
    const uint32_t targets[] = {0, P(&F(kAlt)), 0, P(obj + L::kLookAtFace), P(obj + L::kFace), P(obj + L::kUnknown)};
    F(kTarget3).value[3] = targets[l.owner];
    F(kTarget3).value[4] = l.weight;
}

// The name laid as the library keeps it (cRZString: the table word, then std::string's buffer or pointer, size,
// capacity): inline up to 15 characters, else (or when `heap`) in a side block of its own.
inline void LayName(uint8_t *obj, const LWorld &l)
{
    uint8_t *const s = obj + 0xec + 4;
    const char *const text = kNames[l.name];
    const uint32_t length = uint32_t(std::strlen(text));
    if (!l.heap) {
        std::memcpy(s, text, length + 1);
        Put(s + 16, length), Put(s + 20, 15);
        return;
    }
    const uint32_t cap = (length < 16 ? 16 : length) + l.extra;
    char *const p = static_cast<char *>(Block(cap + 1));
    std::memcpy(p, text, length + 1);
    PutP(s, p), Put(s + 16, length), Put(s + 20, cap);
}

inline uint8_t *StartLook(const LWorld &l, Ctor ctor)
{
    gLook = l;
    uint8_t *const obj = StartAnim(l.a, ctor);
    BuildLookFakes(l, obj);
    LayName(obj, l);
    using normwords::Drawn; // the drawn words as chorqa's (its header)
    Put(obj + 0x10c, Drawn(l.f10c)), Put(obj + 0x110, Drawn(l.f110)), Put(obj + 0x114, Drawn(l.w114));
    Put(obj + 0x118, Drawn(l.flag118)), Put(obj + 0x11c, Drawn(l.state)), Put(obj + 0x120, Drawn(l.w120));
    Put(obj + 0x124, Drawn(l.flags124));
    return obj;
}

// The name's text (its length, then its bytes) as the string holds it.
inline void NameText(Blob &b, const uint8_t *obj)
{
    const uint8_t *const s = obj + 0xec + 4;
    uint32_t length, cap;
    std::memcpy(&length, s + 16, 4), std::memcpy(&cap, s + 20, 4);
    b.push_back(length), b.push_back(cap);
    if (length > 4096 || length > cap) return;
    const char *text = reinterpret_cast<const char *>(s);
    if (cap > 15) std::memcpy(&text, s, 4);
    for (uint32_t i = 0; i <= length; ++i) b.push_back(uint8_t(text[i]));
}

inline void LOutcome(Blob &b, const uint8_t *obj)
{
    AOutcome(b, obj);
    NameText(b, obj);
}

// ---- the operations ----
constexpr Args aName = Args(110); // SetName's text: one of kNames or null

inline uint8_t *LPlace(uint8_t *obj, char place)
{
    switch (place) {
    case 'm': return obj;
    case 'u': return obj + L::kUnknown;
    case 'f': return obj + L::kFace;
    case 'a': return obj + L::kAnimFace;
    case 'l': return obj + L::kLookAtFace;
    }
    std::abort();
}

inline void DrawLArgs(const Op &op, std::mt19937 &rng, uint32_t *a)
{
    switch (unsigned(op.args)) {
    case aName: {
        const unsigned i = rng() % (kNameCount + 1);
        a[0] = i == kNameCount ? 0 : P(kNames[i]), a[1] = a[2] = 0;
        return;
    }
    case aIid:
        a[0] = Pick(rng, {1, kIid, kIidAnim, kIidLook, kIidLoco, rng()}), a[1] = rng() % 6 ? P(gOut) : 0, a[2] = 0;
        return;
    }
    DrawAArgs(op, rng, a);
}

// One op over the seeds, as chorqa::RunAnim: `slots` through the object's tables (else the bodies direct); `tweak(l,
// args, rng)` narrows or steers the world; `classify(l, args, paths)` hits the paths it takes.
template <size_t N, class Tweak, class Classify>
void RunLook(difftest::Context &ctx, const char *test, const Op &op, bool slots, const char *const (&names)[N],
             Tweak &&tweak, Classify &&classify, unsigned wanted = 40, uint32_t seeds = 1500)
{
    ShapeScope shape(kLookAtShape);
    Scope scope;
    Stands stands;
    OwnerStand owner;
    Paths<N> paths{names};
    const Ctor ctors[2] = {OriginalCtor(ctx), OurCtor()};
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        std::mt19937 rng(seed);
        LWorld l = DrawLook(rng);
        uint32_t a[3];
        DrawLArgs(op, rng, a);
        tweak(l, a, rng);
        classify(l, a, paths);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            uint8_t *const obj = StartLook(l, ctors[side]);
            void *const self = LPlace(obj, op.place);
            uint32_t args[3] = {a[0], a[1], a[2]};
            for (uint32_t &x : args)
                if (x == kArgTransform) x = P(gBlocks[1]);
            if (op.args == aTransform || op.args == aTransformObj) args[0] = P(gBlocks[1]); // an inherited setter: the side's block
            for (uint32_t x : args) normwords::Drawn(x); // as chorqa::RunAnim (the drawn words: chorqa's header)
            void *const fn = slots ? vtfaces::SlotOf(self, unsigned(op.slot)) : side ? op.ours : ctx.Original<void *>(op.rva);
            Blob &b = outcome[side];
            uint32_t r = 0;
            b.push_back(uint32_t(Ended([&] { r = CallOp(fn, self, op.nargs, args, op.ret); })));
            b.push_back(Result(op.ret, r));
            LOutcome(b, obj);
            EndSide(b);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], test, seed)) return;
    }
    paths.Check(ctx, test, wanted);
}

// The factory: a new request (its words, our tables as the image's) or the allocator's failure.
inline void TestLookCreate(difftest::Context &ctx, const char *test)
{
    ShapeScope shape(kLookAtShape);
    using Fn = void *(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(0xa22bd0), &L::Create};
    Scope scope;
    for (uint32_t seed = 0; seed < 40; ++seed) {
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            gFailAt = seed % 2;
            Blob &b = outcome[side];
            void *r = nullptr;
            b.push_back(uint32_t(Ended([&] { r = fns[side](); })));
            b.push_back(Norm(P(r)));
            if (r && gBlockCount) {
                for (uint32_t i = 0; i < L::kSize; i += 4) {
                    uint32_t w;
                    std::memcpy(&w, static_cast<uint8_t *>(gBlocks[0]) + i, 4);
                    b.push_back(MappedLookAt(Unwritten(w, i, {0x15, 0x16, 0x17, 0x45, 0x46, 0x47, 0xb2, 0xb3, 0xbd, 0xbe, 0xbf, 0xc5, 0xc6, 0xc7, 0xe5, 0xe6, 0xe7, 0x119, 0x11a, 0x11b, 0x126, 0x127})));
                }
            }
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], test, seed)) return;
    }
}

} // namespace chorql
