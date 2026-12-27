// Differential test of nGZSceneGraph::cShaderDynamicRectPreRenderStrategy (lane 261126v, scenegraph SG-MATDEF;
// src/sg/cShaderDynamicRectPreRenderStrategy.h).
//
// Each side makes its objects with its own factory (the image's 0xaa8b30, ours Create) and drives them through each
// object's own vtable, so the original side runs the image's constructors (0xaa87f0 / 0xaa8810, which build the image's
// cDynamicGeometryRect with 0xa43ec0), slot bodies and, at the last Release, the base Release 0xaa8c40 (through the stub
// 0xaa8c70), the deleting destructor 0xaa8970 and the destructors 0xaa88e0 / 0xaa88d0. The rect's graphic services are
// the cached getters' cells pre-seeded with fakes (as tests/sg_dynamic_geometry_rect.cpp): a vertex format (slot 3 the
// format bits the key packs, planted at the 7-bit field's edges), the formats manager whose EndFormat answers it, the
// declarations manager, and a material manager in GetCachedQueriedObject's cache (0x10f8fcc) for the registered
// object's Unregister (slot 27).
//
// The script: QueryInterface (iids around the two the class answers, a null out), AddRef / Release (not to zero),
// SetRegistered / IsRegistered / Reset, GetHash, IsEquivalent (with another strategy, a fake that answers the class id
// and one that does not), MapFrame on random draw items (sub keys with the clip bit set and clear, state words at the
// render-type field's edges) and MapKey on a prefilled key, with the rect's subset flag byte (+0x68) and its subset
// format (+0x40) planted. Compared: every fake call, every answer, and the mapped item's words (pointers by record:
// the rect as a heap block, the placement as the stack).
//
// Narrowing (an output the original does not determine): the mapped item's placement is the address of MapFrame's own
// local identity (ORIGINAL-BUG in the source), so it is compared as "a pointer into the stack" plus the 13 words it
// holds read at once after the call; where in the dead frame it points depends on the frame's layout. The item's
// +0x00 and +0x10, which neither side writes, are planted after construction and compared as left alone.
//
// RVAs these tests reach (status entries cite them): the factory 0xaa8b30, constructors 0xaa87f0 / 0xaa8810, destructors
// 0xaa88d0 / 0xaa88e0, deleting destructors 0xaa8970 (and the base's 0xaa8950, unreached: no base object is made),
// QueryInterface 0xaa8c00 / 0xaa8bd0, Release 0xaa8c40 / 0xaa8c70, GetHash 0xaa8ba0, IsEquivalent 0xaa8bb0, MapFrame
// 0xaa8990, MapKey 0xaa8ac0; the vtable 0xe76154.
#include "difftest.h"
#include "sgfx.h"
#include "test_helpers.h"

#include "free_recorder.h"
#include "sg/cShaderDynamicRectPreRenderStrategy.h"
#include "sg/cMaterialAttributes.h"
#include "sg/cShaderInit.h"
#include "sg/cProceduralTexture.h"
#include "sg/cRenderTargetTexture.h"
#include "sg/cTextureImage.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>

namespace {

using namespace nGZSceneGraph;
using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using drawfx::Slot;

constexpr uint32_t kVTable = 0xe76154;
constexpr uint32_t kFactory = 0xaa8b30;

#define UNKNOWN_SLOTS {2, Ret::Int, true, "QueryInterface", "ua"}, {0, Ret::Int, true, "AddRef", ""}, {0, Ret::Int, true, "Release", ""}
#define U {0, Ret::Int, false, "", ""}
#define U2 U, U
#define U4 U2, U2
#define U8 U4, U4

inline constexpr Slot kFormatSlots[] = {UNKNOWN_SLOTS, {0, Ret::Int, true, "GetId", ""}, U4, U2, U, // 3-10
                                        {1, Ret::Int, true, "GetStreamSize", "u"},                        // 11
                                        U, U, U,                                                          // 12-14
                                        {2, Ret::Int, true, "GetOffsetAny", "ub"}};                       // 15
inline constexpr drawfx::Iface kFormat{"VertexFormat", 16, kFormatSlots, false, drawfx::kTestTable};

inline constexpr Slot kFormatsSlots[] = {UNKNOWN_SLOTS, {0, Ret::Int, true, "BeginFormat", ""},
                                         {4, Ret::Int, true, "AddElement", "uuub"}, {1, Ret::Int, true, "EndFormat", "a"}};
inline constexpr drawfx::Iface kFormats{"VertexFormatsManager", 6, kFormatsSlots, false, drawfx::kTestTable};

inline constexpr Slot kDeclsSlots[] = {UNKNOWN_SLOTS, {3, Ret::Int, true, "GetDeclaration", "aaa"}};
inline constexpr drawfx::Iface kDecls{"VertexDeclarationsManager", 4, kDeclsSlots, false, drawfx::kTestTable};

inline constexpr Slot kSystemSlots[] = {UNKNOWN_SLOTS, U8, U8, U2, U, U, U, U}; // 3-24
inline constexpr drawfx::Iface kSystem{"GraphicSystem", 25, kSystemSlots, false, drawfx::kTestTable};

inline constexpr Slot kManagerSlots[] = {UNKNOWN_SLOTS, U8, U8, U8, // 3-26
                                         {1, Ret::Int, true, "Unregister", "a"}};
inline constexpr drawfx::Iface kManager{"MaterialManager", 28, kManagerSlots, false, drawfx::kTestTable};

// A counted object IsEquivalent asks (only its QueryInterface is called).
inline constexpr Slot kOtherSlots[] = {UNKNOWN_SLOTS};
inline constexpr drawfx::Iface kOther{"Other", 3, kOtherSlots, false, drawfx::kTestTable};

#undef UNKNOWN_SLOTS
#undef U8
#undef U4
#undef U2
#undef U

enum : unsigned { kStride, kPosition, kTexture, kOther_, kBits };

Fake gFormat, gFormatB, gFormats, gDecls, gSystem, gManager, gYes, gNo;

uint32_t FormatStreamSize(Fake &self, const uint32_t *) { return self.value[kStride]; }
uint32_t FormatOffset(Fake &self, const uint32_t *a)
{
    return a[0] == 0x5b830781 ? self.value[kPosition] : a[0] == 0xbb8307ab ? self.value[kTexture] : self.value[kOther_];
}
uint32_t FormatBits(Fake &self, const uint32_t *) { return self.value[kBits]; }
uint32_t EndFormat(Fake &, const uint32_t *a)
{
    ++gFormat.refs;
    *reinterpret_cast<void **>(uintptr_t(a[0])) = &gFormat;
    return 0;
}
uint32_t NoDeclaration(Fake &, const uint32_t *) { return 0; }
uint32_t Unregister(Fake &, const uint32_t *) { return 0; }

// The format bits the key packs (<< 4, then 7 bits): the field's edges and the bits past it.
uint32_t PickBits(std::mt19937 &rng)
{
    static const uint32_t bits[] = {0, 1, 0x3f, 0x40, 0x7e, 0x7f, 0x80, 0x81, 0xff, 0xfff, 0x7ffffff, 0x8000000, 0xffffffffu};
    return rng() % 4 ? bits[rng() % 13] : rng();
}

void ResetFakes(std::mt19937 &rng)
{
    gFormat.Reset<kFormat>(700);
    gFormatB.Reset<kFormat>(701);
    gFormats.Reset<kFormats>(702);
    gDecls.Reset<kDecls>(703);
    gSystem.Reset<kSystem>(704);
    gManager.Reset<kManager>(705);
    gYes.Reset<kOther>(706);
    gNo.Reset<kOther>(707);
    for (Fake *f : {&gFormat, &gFormatB}) {
        f->On(3, &FormatBits);
        f->On(11, &FormatStreamSize);
        f->On(15, &FormatOffset);
        f->value[kStride] = 4 * (rng() % 16);
        f->value[kPosition] = 0;
        f->value[kTexture] = 12;
        f->value[kOther_] = 0x1234;
        f->value[kBits] = PickBits(rng);
    }
    gFormats.On(5, &EndFormat);
    gDecls.On(3, &NoDeclaration);
    gManager.On(27, &Unregister);
    gYes.AddFace(cShaderDynamicRectPreRenderStrategy::kClassId, gYes);
    gNo.AddFace(cIShaderPreRenderStrategy::kIid, gNo);
}

void Build(uint32_t seed, drawfx::Cells &cells)
{
    std::mt19937 rng(seed * 2654435761u + 29u);
    ResetFakes(rng);
    cells.Set(0x10caa24, &gFormats); // the cached vertex formats manager
    cells.Set(0x10caa28, &gDecls);   // the cached vertex declarations manager
    cells.Set(0x10ca87c, &gSystem);  // the cached graphic system
    cells.Set(0x10f8fcc, &gManager); // GetCachedQueriedObject's material manager
}

template <class R, class... A> R Call(void *o, unsigned slot, A... a)
{
    using Fn = R(__thiscall *)(void *, A...);
    return reinterpret_cast<Fn>((*static_cast<void ***>(o))[slot])(o, a...);
}

uint32_t Word(const void *o, unsigned off)
{
    uint32_t w;
    std::memcpy(&w, static_cast<const uint8_t *>(o) + off, 4);
    return w;
}
uint8_t *Rect(void *o) { return reinterpret_cast<uint8_t *>(uintptr_t(Word(o, 0xc))); }

void NoteWords(const char *label, const void *object, unsigned count, const char *kinds)
{
    drawfx::Call c;
    c.note = label;
    drawfx::Words(c.words, object, count, kinds);
    drawfx::gLog.push_back(std::move(c));
}

// The object: the count, the registered byte, the rect (a heap block) and its count, subset format and flag byte;
// then the mapped item (0x44 bytes), the placement a stack pointer once a frame was mapped.
void NoteObject(const char *label, void *o, bool mapped, bool item = true)
{
    const uint8_t *const rect = Rect(o);
    drawfx::Note(label, {Word(o, 4), Word(o, 8) & 0xff, drawfx::Ptr(Word(o, 0xc)), Word(rect, 4),
                         drawfx::Ptr(Word(rect, 0x40)), drawfx::Ptr(Word(rect, 0x6c)), Word(rect, 0x68) & 0xffff});
    if (item) NoteWords("item", static_cast<const uint8_t *>(o) + 0x10, 0x44 / 4, mapped ? "uuuauuuuuuau" : "u");
}

void Script(difftest::Context &ctx, bool original, std::mt19937 &rng)
{
    using Factory = cIGZUnknown *(__cdecl *)();
    const Factory make = original ? ctx.Original<Factory>(kFactory) : &cShaderDynamicRectPreRenderStrategy::Create;
    void *const a = make();
    void *const b = make();
    if (original && *static_cast<void **>(a) != ctx.image.At<void>(kVTable)) {
        ctx.Fail("the factory's object has vtable %p, not %#x", *static_cast<void **>(a), kVTable);
        return;
    }
    drawfx::Note("made", {drawfx::Ptr(a), drawfx::Ptr(b)});
    // Fresh, the constructor has written the item's state words only (+0x30..+0x3b; the rest is the heap's).
    for (void *o : {a, b}) {
        NoteObject("made", o, false, false);
        NoteWords("made state", static_cast<const uint8_t *>(o) + 0x40, 3, "u");
    }
    // Then every word of the item, the state words too, planted alike on both sides (+0x00 and +0x10 stay so; the
    // state words show whether MapFrame clears them).
    for (void *o : {a, b})
        for (unsigned off = 0x10; off < 0x54; off += 4) {
            const uint32_t w = rng();
            std::memcpy(static_cast<uint8_t *>(o) + off, &w, 4);
        }
    for (void *o : {a, b}) Call<uint32_t>(o, 1);
    bool mapped[2] = {false, false};
    static const uint32_t iids[] = {0, 1, 0x9c544810, 0x2ced4fc6, 0x2ced4fc7, 0x2ced4fc5, 0x2ced4fc8, 0x6ced5005,
                                    0x12345678, 0xffffffffu};
    static const uint32_t states[] = {0, 0xffffffffu, 0x7800, 0x7ff, 0x8000, 0x87ff, 0x07ff0, 0xf, 0x10, 0x800};
    static const uint32_t subKeys[] = {0, 0xffffffffu, 0x00020000, 0xfffd0000, 0x0000ffff, 0x00010001, 0x80000000};
    alignas(16) uint8_t frame[0x44];
    const unsigned ops = 30 + rng() % 30;
    for (unsigned k = 0; k < ops; ++k) {
        const unsigned which = rng() % 4 == 0;
        void *const o = which ? b : a;
        const unsigned op = rng() % 13;
        char step[48];
        std::snprintf(step, sizeof step, "step %u, op %u", k, op);
        sgfx::MarkStep(ctx, step);
        drawfx::Note("op", {op, which});
        switch (op) {
        case 0: {
            const uint32_t iid = iids[rng() % 10];
            void *out = reinterpret_cast<void *>(uintptr_t(0x77777777));
            const bool null = rng() % 6 == 0;
            const bool r = Call<bool>(o, 0, iid, null ? nullptr : &out);
            drawfx::Note("query", {iid, uint8_t(r), out == a ? 1u : out == b ? 2u : P(out), Word(o, 4)});
            break;
        }
        case 1: drawfx::Note("add ref", Call<uint32_t>(o, 1)); break;
        case 2:
            if (Word(o, 4) >= 2) drawfx::Note("release", Call<uint32_t>(o, 2));
            break;
        case 3: Call<void>(o, 3); break;
        case 4: {
            static const uint32_t ons[] = {0, 1, 0x100, 0xff, 0xffffff00u};
            Call<void>(o, 4, ons[rng() % 5]);
            drawfx::Note("registered", {uint32_t(uint8_t(Call<bool>(o, 5))), Word(o, 8) & 0xff});
            break;
        }
        case 5: drawfx::Note("hash", Call<uint32_t>(o, 6)); break;
        case 6: {
            const unsigned pick = rng() % 4;
            void *const other = pick == 0 ? a : pick == 1 ? b : pick == 2 ? static_cast<void *>(&gYes) : &gNo;
            drawfx::Note("equivalent", {pick, uint32_t(uint8_t(Call<bool>(o, 7, other))), Word(a, 4), Word(b, 4),
                                        uint32_t(gYes.refs), uint32_t(gNo.refs)});
            break;
        }
        case 7: case 8: case 9: {
            for (uint8_t &x : frame) x = static_cast<uint8_t>(rng());
            uint32_t w = subKeys[rng() % 7] ^ (rng() % 2 ? 0 : rng() & 0xfffd);
            std::memcpy(frame + 0x14, &w, 4);
            w = rng() % 3 ? states[rng() % 10] : rng();
            std::memcpy(frame + 0x38, &w, 4);
            auto *const r = Call<ShaderFrame *>(o, 8, reinterpret_cast<ShaderFrame *>(frame),
                                                reinterpret_cast<cGeometryRenderContext *>(uintptr_t(0x33333333)));
            // The placement, read at once with no call in between (the dead frame lies below this one's).
            uint32_t placement[13];
            {
                const volatile uint32_t *const p = *reinterpret_cast<const volatile uint32_t *const *>(static_cast<uint8_t *>(o) + 0x38);
                for (unsigned i = 0; i < 13; ++i) placement[i] = p[i];
            }
            mapped[which] = true;
            drawfx::Note("mapped", {P(r) == P(o) + 0x10 ? 1u : P(r)});
            drawfx::Note("placement", {placement[0], placement[1], placement[2], placement[3], placement[4], placement[5],
                                       placement[6], placement[7], placement[8], placement[9], placement[10],
                                       placement[11], placement[12]});
            NoteObject("after map", o, true);
            NoteWords("frame", frame, 0x44 / 4, "u");
            break;
        }
        case 10: {
            ShaderKey out{{rng(), rng(), rng()}};
            ShaderKey key{{rng(), rng(), rng() % 3 ? states[rng() % 10] : rng()}};
            ShaderKey *const r = Call<ShaderKey *>(o, 9, &out, static_cast<const ShaderKey *>(&key));
            drawfx::Note("key", {r == &out ? 1u : P(r), out.w[0], out.w[1], out.w[2], key.w[0], key.w[1], key.w[2]});
            break;
        }
        case 11: {
            // The rect's subset: its flag byte (the next byte random) and, now and then, another format.
            uint8_t *const rect = Rect(o);
            static const uint8_t flags[] = {0, 1, 0x80, 0xff, 2};
            rect[0x68] = flags[rng() % 5];
            rect[0x69] = static_cast<uint8_t>(rng());
            if (rng() % 3 == 0) {
                Fake *const f = rng() % 2 ? &gFormatB : &gFormat;
                std::memcpy(rect + 0x40, &f, 4);
            }
            break;
        }
        default:
            for (Fake *f : {&gFormat, &gFormatB}) f->value[kBits] = PickBits(rng);
            NoteObject("object", o, mapped[which]);
            break;
        }
    }
    NoteObject("a", a, mapped[0]);
    NoteObject("b", b, mapped[1]);
    // The last references: unregistered if registered, then the object and its rect freed (the rect's format released).
    for (void *o : {a, b}) {
        const int32_t formatRefs = gFormat.refs;
        difftest::FreeRecorder freed;
        uint32_t r = 1;
        for (int n = 0; n < 12 && r != 0; ++n) r = Call<uint32_t>(o, 2);
        freed.Stop();
        drawfx::Note("last release", {r, uint32_t(freed.Count()), uint32_t(freed.Freed(o)), uint32_t(formatRefs - gFormat.refs)});
    }
}

} // namespace

DIFF_TEST(DynRectStrategy_Slots, 0xaa8990)
{
    sgfx::CheckSides(ctx, "dynamic rect strategy", 300, Build,
                     [&](bool original, std::mt19937 &rng) { Script(ctx, original, rng); });
}

// The image's vtable holds the bodies the status entries name (the factory's object is checked against it above).
DIFF_TEST(DynRectStrategy_VTable, 0xe76154)
{
    static const std::pair<unsigned, uint32_t> bodies[] = {{0, 0xaa8c00}, {2, 0xaa8c70}, {6, 0xaa8ba0}, {7, 0xaa8bb0},
                                                           {8, 0xaa8990}, {9, 0xaa8ac0}, {10, 0xaa8970}};
    void *const *const vt = ctx.image.At<void *>(kVTable);
    for (const auto &[slot, rva] : bodies) {
        ++ctx.cases;
        if (vt[slot] != ctx.image.At<void>(rva)) ctx.Fail("slot %u is %p, not %#x", slot, vt[slot], rva);
    }
}

// The director's class-id statics in this stretch (cdecl, no arguments, no side effects: a register load and a
// return): the dynamic rect strategy's 0xaa8b90, the shader init's 0xaa8300, the material attributes' 0xaaa420 and the
// texture classes' 0xab4eb0..0xab4ee0, against ours.
DIFF_TEST(DynRectStrategy_ClassIds, 0xaa8b90)
{
    const struct { uint32_t rva; uint32_t (__cdecl *ours)(); } ids[] = {
        {0xaa8b90, &nGZSceneGraph::cShaderDynamicRectPreRenderStrategy::GetClassId},
        {0xaa8300, &nGZSceneGraph::cShaderInit::GetClassId},
        {0xaaa420, &nGZSceneGraph::cMaterialAttributes::GetClassId},
        {0xab4eb0, &nGZSceneGraph::cTextureImage::GetCubeClassId},
        {0xab4ec0, &nGZSceneGraph::cProceduralTexture::GetClassId},
        {0xab4ed0, &nGZSceneGraph::cRenderTargetTexture::GetClassId},
        {0xab4ee0, &nGZSceneGraph::cTextureImage::GetTextureClassId}};
    for (const auto &id : ids) {
        const uint32_t original = ctx.Original<uint32_t(__cdecl *)()>(id.rva)();
        const uint32_t ours = id.ours();
        ++ctx.cases;
        if (original != ours) ctx.Fail("class id %#x: original %08x, ours %08x", id.rva, original, ours);
    }
}
