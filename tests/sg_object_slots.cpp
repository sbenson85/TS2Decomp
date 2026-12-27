// Differential tests of nTSSG::cObject's own bodies (lane 261125l, cObject G3; src/sg/cObjectSlots.h): primary slots 1
// and 2 and the small cIObject slots, each called at its RVA and against our body, on an object both sides build alike.
//
// The object is a buffer laid out as cObject (sg/cObject.h, cObjectMembers): primary vfptr +0, vbptr +4, data +0x7c on,
// `this` of the cIObject bodies at +0x144 (where cObject's vtordisp thunks bring it in every class). The vbptr's table
// places the real cIObject face, which the bodies' virtual calls reach: at +0x144 (a cObject alone) or, on odd seeds,
// at +0x170 (as in a derived class whose virtual base moved), with a decoy fake of the same interface at +0x144 then, so a
// body that called through `this` instead of the vbptr logs the decoy's id. Every face is a drawfx fake embedded in the
// buffer; the owner (+0x88, ifaces::cTSObject), the holders its slot 69 hands out, the objects they answer (children laid
// out the same way, their aggregates at +0x13c) and the linked object (+0x8c) are fakes too. Each case notes the result
// and every word of the object after the call. The face's slots 89 and 120 note the index, the word and the dirty byte
// as they see them, so the order of a body's stores against those calls is compared too.
//
// The fakes' slots are the callers' and callees' as the image shows them: the face's 53 / 54 (the hidden out pointer,
// answered as cBoundedNodeT's GetLocalTransform 0x267740 / GetWorldTransform 0x25cd00 do: the out pointer back in eax),
// 64 / 65 (SetTranslation / SetRotation, the floats noted), 89, 108, 109, 120; the owner's 13 GetAttribute, 47
// GetObjectId, 66 / 69 (count, holder i), 98 ObjectKind (ifaces/cTSObject.h; cTSObject is the producer); a holder's slot
// 9 (class id, iid, out; the cObject creator's id 0xfa1c39f7); the shadow's (+0x8c, cIShadow) slot 19 IsEnabled. Results that are a byte or a
// word come back with other bits set above them (the callers read al / ax: 0x25dab0's `test ax, ax`, 0x266848's
// `test al, al`), so a body that reads the whole register differs.
//
// Narrowings (the original does not define more):
//   SetOption / TestOption (0x266ae0 / 0x26b160) take indices below 9 only: past 8 both throw std::out_of_range through
//   the library (0x232e30 in the image, the toolchain's _Xout_of_range in ours), which is not compared.
//   GetWorldHeading (0x25cc50) gets finite rotations only (no NaN / infinity parity: docs, float mode edge cases).
// Not covered here: a hooked body an unhooked original calls directly (the derived classes' vtordisp thunks jump to the
// hooked RVAs, so they reach ours in game; a direct `call` from an unreplaced original body does too, as the hook sits at
// the RVA).
#include "difftest.h"
#include "sgfx.h"

#include "sg/cObjectSlots.h"

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <random>

namespace {

using drawfx::Fake;
using drawfx::Ret;
using drawfx::Slot;
using nTSSG::cObjectSlotBodies;
using B = cObjectSlotBodies;

struct At {
    unsigned slot;
    Slot s;
};
template <size_t N, size_t K> constexpr std::array<Slot, N> Plain(const At (&at)[K])
{
    std::array<Slot, N> t{};
    for (Slot &s : t) s = {0, Ret::Int, false, "", ""};
    for (const At &a : at) t[a.slot] = a.s;
    return t;
}
constexpr const char *kDeclared = drawfx::kTestTable;

// cIObject (135 slots): only the ones the bodies under test call are settled; any other call fails the test.
constexpr At kFaceAt[] = {
    {53, {1, Ret::Int, true, "GetLocalTransform", "a"}},
    {54, {1, Ret::Int, true, "GetWorldTransform", "a"}},
    {64, {1, Ret::Int, true, "SetTranslation", "F3"}},
    {65, {1, Ret::Int, true, "SetRotation", "F4"}},
    {89, {0, Ret::Int, true, "Slot89", ""}},
    {108, {0, Ret::Int, true, "GetHolderId", ""}},
    {109, {1, Ret::Int, true, "SetHolderId", "u"}},
    {120, {0, Ret::Int, true, "GetOwner", ""}},
};
constexpr auto kFaceSlots = Plain<135>(kFaceAt);
constexpr drawfx::Iface kFace{"cIObject", 135, kFaceSlots.data(), false, kDeclared};
// The primary table (13 slots): 9 takes four words (0x266b30 pushes a, b, 0, 0).
constexpr At kPrimaryAt[] = {{9, {4, Ret::Int, true, "PrimarySlot9", "uuuu"}}};
constexpr auto kPrimarySlots = Plain<13>(kPrimaryAt);
constexpr drawfx::Iface kPrimary{"cObjectPrimary", 13, kPrimarySlots.data(), false, kDeclared};
// cIEdithObjectAggregate: Release (slot 2) is all a child's release reaches.
constexpr At kAggregateSlotsAt[] = {{2, {0, Ret::Int, true, "Release", ""}}};
constexpr auto kAggregateSlots = Plain<3>(kAggregateSlotsAt);
constexpr drawfx::Iface kAggregate{"Aggregate", 3, kAggregateSlots.data(), false, kDeclared};
// ifaces::cTSObject (the owner).
constexpr At kOwnerAt[] = {
    {13, {1, Ret::Int, true, "GetAttribute", "u"}},
    {47, {0, Ret::Int, true, "GetObjectId", ""}},
    {66, {0, Ret::Int, true, "Slot66", ""}},
    {69, {1, Ret::Int, true, "Slot69", "u"}},
    {98, {0, Ret::Int, true, "ObjectKind", ""}},
};
constexpr auto kOwnerSlots = Plain<99>(kOwnerAt);
constexpr drawfx::Iface kOwner{"cTSObject", 99, kOwnerSlots.data(), false, kDeclared};
// What the owner's slot 69 hands out: its slot 9 answers an object of a class (class id, iid, out).
constexpr At kHolderAt[] = {{9, {3, Ret::Int, true, "Slot9", "uua"}}};
constexpr auto kHolderSlots = Plain<10>(kHolderAt);
constexpr drawfx::Iface kHolder{"Holder", 10, kHolderSlots.data(), false, kDeclared};
// The linked object (+0x8c): slot 19 a bool.
constexpr At kLinkedAt[] = {{19, {0, Ret::Int, true, "Slot19", ""}}};
constexpr auto kLinkedSlots = Plain<20>(kLinkedAt);
constexpr drawfx::Iface kLinked{"Linked", 20, kLinkedSlots.data(), false, kDeclared};

// ---- the world ----
constexpr uint32_t kObjectSize = 0x180;
constexpr uint32_t kThisFace = 0x144, kMovedFace = 0x170, kAggregateAt = 0x13c;
constexpr unsigned kChildren = 3, kHolders = 4;

struct alignas(16) Object {
    uint8_t bytes[kObjectSize];
    int32_t vbtable[3];
    int32_t faceVbtable[2];
};

struct World {
    Object object;
    Object children[kChildren];
    char longName[40];
    Fake primary, face, decoy, owner, linked;
    Fake holders[kHolders];
    Fake childFaces[kChildren], childAggregates[kChildren];
    uint32_t faceAt;
};
World gw;

template <class T> T &At32(Object &o, uint32_t offset) { return *reinterpret_cast<T *>(o.bytes + offset); }
void *FaceThis(Object &o) { return o.bytes + kThisFace; }

// The owner's attributes: 0x6c-0x6f and 0x47 from value[0..4]; any other index is a call the bodies never make.
uint32_t Attribute(Fake &self, const uint32_t *args)
{
    switch (args[0]) {
    case 0x6c: return self.value[0];
    case 0x6d: return self.value[1];
    case 0x6e: return self.value[2];
    case 0x6f: return self.value[3];
    case 0x47: return self.value[4];
    }
    drawfx::gErrors.emplace_back("cTSObject::GetAttribute asked for an index the bodies do not read");
    return 0;
}
// Slot 69 (i): holder i from value[5..] as planted (a pointer per index; an index past them is an error).
uint32_t HolderAt(Fake &self, const uint32_t *args)
{
    if (args[0] >= kHolders) {
        drawfx::gErrors.emplace_back("cTSObject slot 69 asked for a holder past the count");
        return 0;
    }
    return gw.holders[args[0]].value[7] ? drawfx::P(&gw.holders[args[0]]) : 0;
}
// A holder's slot 9: value[0] the mode (0 no object, 1 the object and true, 2 the object but false), value[1] the
// child, value[2] the eax word's bits above al.
uint32_t HolderAnswer(Fake &self, const uint32_t *args)
{
    void **out = reinterpret_cast<void **>(uintptr_t(args[2]));
    const uint32_t mode = self.value[0];
    if (mode) *out = FaceThis(gw.children[self.value[1]]);
    return (self.value[2] & 0xffffff00u) | (mode == 1 ? 1u : 0u);
}
// Slots 53 / 54: the transform in value[0..6] written to the out pointer, which comes back.
uint32_t Transform(Fake &self, const uint32_t *args)
{
    auto *out = reinterpret_cast<uint32_t *>(uintptr_t(args[0]));
    for (unsigned i = 0; i < 7; ++i) out[i] = self.value[i];
    return args[0];
}

// The object's state a face call can see when it is made: the index +0xfc, the word +0x108 and the dirty byte +0x87.
// cObject's own slot 89 body (not written yet) and its GetOwner (slot 120, 0x2675e0) run on the object, so stores the
// caller made before or after the call are told apart.
void NoteObjectState(const char *label)
{
    const uint8_t *b = gw.object.bytes;
    uint32_t index, word = 0, dirty = b[0x87];
    std::memcpy(&index, b + 0xfc, 4);
    std::memcpy(&word, b + 0x108, 2);
    drawfx::Note(label, {index, word, dirty});
}
// Face slot 89: nothing returned (void), the state noted.
uint32_t FaceSlot89(Fake &, const uint32_t *)
{
    NoteObjectState("slot 89 sees");
    return 0;
}
// Face slot 120 (GetOwner): the owner chosen for this case in value[7], the state noted.
uint32_t FaceOwner(Fake &self, const uint32_t *)
{
    NoteObjectState("slot 120 sees");
    return self.value[7];
}

uint32_t Word(std::mt19937 &rng) { return uint32_t(rng()); }
// A signed 16-bit attribute with bits above it: boundaries planted.
uint32_t AttributeWord(std::mt19937 &rng)
{
    static const uint16_t kEdges[] = {0, 1, 0xffff, 0x7fff, 0x8000, 100, 0xff9c};
    const uint32_t high = Word(rng) & 0xffff0000u;
    const uint32_t pick = rng() % 10;
    const uint16_t low = pick < 7 ? kEdges[pick] : uint16_t(rng());
    return high | low;
}
float Finite(std::mt19937 &rng)
{
    switch (rng() % 6) {
    case 0: return 0.0f;
    case 1: return -0.0f;
    case 2: return float(int(rng() % 2001) - 1000) * 0.125f;
    default: return (float(rng() % 2000001) - 1000000.0f) / 999983.0f;
    }
}

void Build(uint32_t seed)
{
    World &w = gw;
    std::memset(&w.object, 0, sizeof(w.object));
    std::memset(w.children, 0, sizeof(w.children));
    std::memset(w.longName, 0, sizeof(w.longName));
    w.faceAt = (seed & 1) ? kMovedFace : kThisFace;
    w.primary.Reset<kPrimary>(100);
    w.face.Reset<kFace>(101);
    w.decoy.Reset<kFace>(102);
    w.owner.Reset<kOwner>(103);
    w.linked.Reset<kLinked>(104);
    for (unsigned i = 0; i < kHolders; ++i) w.holders[i].Reset<kHolder>(110 + i);
    for (unsigned i = 0; i < kChildren; ++i) {
        w.childFaces[i].Reset<kFace>(120 + i);
        w.childAggregates[i].Reset<kAggregate>(130 + i);
    }
}

// Fills the object (data from the rng, the faces embedded, the vbptr's table placing the real face) and the fakes.
void Fill(std::mt19937 &rng)
{
    World &w = gw;
    Object &o = w.object;
    std::memset(o.bytes, 0, sizeof(o.bytes));
    for (uint32_t at = 8; at < kObjectSize; at += 4) At32<uint32_t>(o, at) = Word(rng);
    o.vbtable[0] = -4;
    o.vbtable[1] = int32_t(kAggregateAt) - 4;
    o.vbtable[2] = int32_t(w.faceAt) - 4;
    At32<const int32_t *>(o, 4) = o.vbtable;
    w.primary.Embed(o.bytes);
    w.face.Embed(o.bytes + w.faceAt);
    if (w.faceAt != kThisFace) w.decoy.Embed(o.bytes + kThisFace);

    // The members the bodies read, boundaries planted.
    const uint32_t ownerPick = rng() % 6;
    At32<void *>(o, 0x88) = ownerPick ? static_cast<void *>(&w.owner) : nullptr;
    const uint32_t linkedPick = rng() % 4;
    At32<void *>(o, 0x8c) = linkedPick ? static_cast<void *>(&w.linked) : nullptr;
    if (rng() % 3 == 0) At32<uint8_t>(o, 0x7c) = uint8_t(rng() % 2);
    // The name (MSVC's string: buffer or pointer +0xa0, size +0xb0, capacity +0xb4): capacity 15 keeps it inline, 16
    // and more point at the heap's text.
    switch (rng() % 4) {
    case 0: At32<uint32_t>(o, 0xb4) = 15; break;
    case 1: At32<uint32_t>(o, 0xb4) = 16; break;
    case 2: At32<uint32_t>(o, 0xb4) = 0; break;
    }
    if (At32<uint32_t>(o, 0xb4) > 15) At32<char *>(o, 0xa0) = w.longName;
    // The word at +0x108 and the options at +0x10c: zero and the full set sometimes.
    if (rng() % 3 == 0) At32<uint16_t>(o, 0x108) = 0;
    if (rng() % 4 == 0) At32<uint32_t>(o, 0x10c) = rng() % 2 ? 0x1ffu : 0u;

    // The owner.
    for (unsigned i = 0; i < 5; ++i) w.owner.value[i] = AttributeWord(rng);
    w.owner.On(13, Attribute);
    w.owner.Returns(47, AttributeWord(rng));
    static const uint32_t kKinds[] = {2, 0, 1, 3, 0x102, 0xffffffffu};
    w.owner.Returns(98, kKinds[rng() % 6]);
    static const int32_t kCounts[] = {0, 1, 2, 3, 4, -1, int32_t(0x80000000)};
    w.owner.Returns(66, uint32_t(kCounts[rng() % 7]));
    w.owner.On(69, HolderAt);
    for (unsigned i = 0; i < kHolders; ++i) {
        Fake &h = w.holders[i];
        h.value[7] = rng() % 4 != 0; // present
        h.value[0] = rng() % 3;
        h.value[1] = rng() % kChildren;
        h.value[2] = Word(rng);
        h.On(9, HolderAnswer);
    }
    // The children: laid out as cObject, the face at +0x144 (its vbptr at +0x148: the aggregate at -0xc from it).
    for (unsigned i = 0; i < kChildren; ++i) {
        Object &c = w.children[i];
        for (uint32_t at = 8; at < kObjectSize; at += 4) At32<uint32_t>(c, at) = Word(rng);
        c.faceVbtable[0] = -4;
        c.faceVbtable[1] = int32_t(kAggregateAt) - int32_t(kThisFace + 4);
        At32<const int32_t *>(c, kThisFace + 4) = c.faceVbtable;
        w.childFaces[i].Embed(c.bytes + kThisFace);
        w.childAggregates[i].Embed(c.bytes + kAggregateAt);
    }
    // The linked object's slot 19: a bool in al, other bits above it.
    w.linked.Returns(19, (Word(rng) & 0xffffff00u) | (rng() % 2 ? uint32_t(rng() % 255 + 1) : 0u));

    // The real face (the decoy alike, so a call through it differs only by its id).
    for (Fake *f : {&w.face, &w.decoy}) {
        f->value[7] = ownerPick ? drawfx::P(&w.owner) : 0u;
        f->On(120, FaceOwner);
        f->On(89, FaceSlot89);
        f->Returns(108, AttributeWord(rng));
        for (unsigned i = 0; i < 7; ++i) f->value[i] = std::bit_cast<uint32_t>(Finite(rng));
        f->On(53, Transform);
        f->On(54, Transform);
    }
    w.primary.Returns(9, Word(rng));
}

void NoteObject(const char *label, Object &o)
{
    drawfx::Call c;
    c.note = label;
    for (uint32_t at = 0; at < kObjectSize; at += 4) c.words.push_back(At32<uint32_t>(o, at));
    drawfx::gLog.push_back(std::move(c));
}

using V0 = void(__fastcall *)(void *, void *);
using V1 = void(__fastcall *)(void *, void *, uint32_t);
using V2 = void(__fastcall *)(void *, void *, uint32_t, uint32_t);
using U0 = uint32_t(__fastcall *)(void *, void *);
using B0 = uint8_t(__fastcall *)(void *, void *);
using B1 = uint8_t(__fastcall *)(void *, void *, uint32_t);
using W0 = uint16_t(__fastcall *)(void *, void *);
using F0 = float(__fastcall *)(void *, void *);

difftest::Context *gCtx;
template <class F, class G> F Body(bool original, uint32_t rva, G ours)
{
    return original ? gCtx->Original<F>(rva) : reinterpret_cast<F>(ours);
}

// One case per seed (seed % kCases), the data from the rng.
constexpr unsigned kCases = 26;
void RunCase(unsigned which, bool original, std::mt19937 &rng)
{
    World &w = gw;
    Fill(rng);
    Object &o = w.object;
    void *const self = FaceThis(o);
    const uint32_t a = Word(rng), b = Word(rng);
    // A bool or byte argument with other bits set above it.
    const uint32_t flag = (Word(rng) & 0xffffff00u) | (rng() % 3 == 0 ? 0u : uint32_t(rng() % 255 + 1));
    switch (which) {
    case 0: Body<V0>(original, 0x258690, &B::ApplyTranslationAttributes)(o.bytes, nullptr); break;
    case 1: Body<V0>(original, 0x258770, &B::ApplyRotationAttribute)(o.bytes, nullptr); break;
    case 2: Body<V0>(original, 0x25d680, &B::ResetOptions)(self, nullptr); break;
    case 3: Body<V0>(original, 0x25c4e0, &B::ZeroLastDetailFrame)(self, nullptr); break;
    case 4: Body<V2>(original, 0x266b30, &B::CallPrimary9)(self, nullptr, a, b); break;
    case 5:
        if (!At32<void *>(o, 0x88)) At32<void *>(o, 0x88) = &w.owner; // (the body reads the owner unchecked)
        drawfx::Note("result", Body<U0>(original, 0x269cc0, &B::LoadAttribute47)(self, nullptr));
        break;
    case 6: Body<V2>(original, 0x266ae0, &B::SetOption)(self, nullptr, rng() % 9, flag); break;
    case 7: Body<V1>(original, 0x265930, &B::ResetState)(self, nullptr, flag); break;
    case 8: Body<V1>(original, 0x265970, &B::SetUnidentified117)(self, nullptr, flag); break;
    case 9: drawfx::Note("result", Body<W0>(original, 0x25cc40, &B::GetHolderId)(self, nullptr)); break;
    case 10: {
        // The word handed: equal to the stored one in its low half sometimes (with other bits above it).
        uint32_t value = Word(rng);
        if (rng() % 3 == 0) value = (value & 0xffff0000u) | At32<uint16_t>(o, 0x108);
        Body<V1>(original, 0x266790, &B::SetHolderId)(self, nullptr, value);
        break;
    }
    case 11: Body<V0>(original, 0x25a020, &B::ClearHolderId)(self, nullptr); break;
    case 12: drawfx::Note("result", Body<B0>(original, 0x25dcd0, &B::IsOutside)(self, nullptr)); break;
    case 13: drawfx::Note("result", Body<B0>(original, 0x25dce0, &B::GetOutsideSupport)(self, nullptr)); break;
    case 14: Body<V1>(original, 0x265670, &B::SetAllOptionsShown)(self, nullptr, flag); break;
    case 15: Body<V0>(original, 0x264850, &B::InvalidateLastDetailFrame)(self, nullptr); break;
    case 16: drawfx::Note("result", Body<U0>(original, 0x2675e0, &B::GetOwner)(self, nullptr)); break;
    case 17: drawfx::NoteFloat("result", Body<F0>(original, 0x25cc50, &B::GetWorldHeading)(self, nullptr)); break;
    case 18: drawfx::Note("result", Body<B0>(original, 0x25dd10, &B::HasName)(self, nullptr)); break;
    case 19: drawfx::Note("result", Body<U0>(original, 0x264910, &B::GetName)(self, nullptr)); break;
    case 20: drawfx::Note("result", Body<B0>(original, 0x25d900, &B::GetFlagBit0)(self, nullptr)); break;
    case 21: drawfx::Note("result", Body<B1>(original, 0x26b160, &B::TestOption)(self, nullptr, rng() % 9)); break;
    case 22: drawfx::Note("result", Body<U0>(original, 0x266bc0, &B::GetShadow)(self, nullptr)); break;
    case 23: drawfx::Note("result", Body<B0>(original, 0x25d4a0, &B::IsShadowEnabled)(self, nullptr)); break;
    case 24: drawfx::Note("result", Body<B0>(original, 0x25d910, &B::GetAllOptionsShown)(self, nullptr)); break;
    case 25: drawfx::Note("result", Body<B0>(original, 0x25dab0, &B::HasHolderId)(self, nullptr)); break;
    }
    NoteObject("object", o);
}

} // namespace

// Verifies: ApplyTranslationAttributes 0x258690, ApplyRotationAttribute 0x258770, and the cIObject slots ResetOptions
// 0x25d680, ZeroLastDetailFrame 0x25c4e0, CallPrimary9 0x266b30, LoadAttribute47 0x269cc0, SetOption 0x266ae0, ResetState
// 0x265930, SetUnidentified117 0x265970, GetHolderId 0x25cc40, SetHolderId 0x266790, ClearHolderId 0x25a020, IsOutside 0x25dcd0,
// GetOutsideSupport 0x25dce0, SetAllOptionsShown 0x265670, InvalidateLastDetailFrame 0x264850, GetOwner 0x2675e0, GetWorldHeading 0x25cc50,
// HasName 0x25dd10, GetName 0x264910, GetFlagBit0 0x25d900, TestOption 0x26b160, GetShadow 0x266bc0, IsShadowEnabled
// 0x25d4a0, GetAllOptionsShown 0x25d910, HasHolderId 0x25dab0.
DIFF_TEST(SG_ObjectSlots, 0x258690)
{
    gCtx = &ctx;
    sgfx::CheckSides(ctx, "cObject slots", kCases * 160, [&](uint32_t seed, drawfx::Cells &) { Build(seed); },
                     [&](bool original, std::mt19937 &rng) {
                         // (the case from the rng's first word: the seed's parity is the face's place)
                         const unsigned which = unsigned(rng() % kCases);
                         RunCase(which, original, rng);
                         ++ctx.cases;
                     });
}
