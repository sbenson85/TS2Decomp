// Differential tests of nTSSG::cObject's bones-step helpers (lane 261126b; src/sg/cObjectBones.h): each body called at
// its RVA and against ours, on an object both sides build alike.
//
// The object is laid out as in tests/sg_object_slots.cpp (sg/cObject.h, cObjectMembers): primary vfptr +0 (a fake: slots
// 9 / 10 PlaceFootprint / UnplaceFootprint, as cObjectPlacement's MoveTo / Unplace call them), vbptr +4, data +0x7c on.
// The vbptr's table places the cIObject face at +0x144 or, on odd seeds, at +0x170 with a decoy fake of the same
// interface at +0x144, so a body that calls through a fixed offset logs the decoy's id. The owner (+0x88,
// ifaces::cTSObject; cTSObject is the producer of its slots), the shadow (+0x8c, cIShadow), the other object the owner's
// slot 71 answers (a cTSObject fake), the scene cObject its slot 12 hands out (a second object laid out the same way,
// its aggregate at +0x13c), the multi-tile parts (cIEdithMTObject faces, as cEdithMTObject + 0x2f0 answers them: slot 6
// 0x547520 the lead part, 7 the next one, 11 the part's object) and their objects, the world DB (cell 0x10cc45c) and the
// message server are fakes.
//
// Stand-ins (both sides, tests/code_patch.h): RZMemory::Malloc 0x1be3b0 (a static block cleared to 0xcd at each side's
// start; the messages' 0x1c03b7 jumps to it), GetCachedMessageServer 0x9c5a89 (the server fake, or none), and, by a code
// UpdateShownBones 0x26a700 (ours since lane 261126g, tests/sg_object_shown_bones.cpp; the stand-in notes `this`). The
// standard message is the image's code on both sides; the server's MessageSend notes the message's words and counts it
// through its own AddRef, so its last Release never frees the block. Each case notes the result, the fakes' counts, the
// message block and every word of the object after the call.
//
// Arities (the image's callers and producers): face 119 (0x25d7d0, ret 8), 120 GetOwner, 126 (0x25b7e0, ret 0, ST0);
// primary 9 (ret 0x10), 10 (ret 0xc); owner 0 QueryInterface, 12 QueryModelInterface (ret 0xc), 42 GetDefinitionKey (ret
// 4: the position written to its out, the out answered), 43, 71 (0x52f840), 98, 138 (0x5312a0), 188; shadow 7 SetEnabled
// (ret 4); cIEdithMTObject 2 Release, 6 (0x547520), 7 (0x46390), 11 (0x512840), all ret 0; cIWorldDB 20
// SetFloorVisibility (ret 8); cIGZMessageServer2 3 MessageSend (ret 4).
//
// Narrowings (demands beyond what the original handles or determines):
//   SyncKind13Hidden has an owner (+0x88 is called unchecked); OtherObjectScale's face answers an owner (its slot 71 is
//   called on GetOwner's answer unchecked), and a model query that answers true writes its out (the out is used
//   unchecked). ApplyShownToFloor: the owner answers the cIEdithMTObject face (the query is not checked: ORIGINAL-BUG),
//   and the shadow is present (SetEnabled is called on +0x8c unchecked). SendRouteMessage has a message server
//   (MessageSend is called on it unchecked). Malloc succeeds (both message builders call a null message: ORIGINAL-BUG).
//   The WorldTile's pad bytes (13-15) are not compared: the original leaves them uninitialised; its x, y, level and
//   segments byte are. SetEnabled's argument is compared as the byte cShadow::SetEnabled 0x356930 reads (the original
//   passes its argument word on whole).
#include "code_patch.h"
#include "difftest.h"
#include "sgfx.h"

#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"
#include "sg/cObjectBones.h"

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <random>

namespace {

using drawfx::Fake;
using drawfx::Ret;
using drawfx::Slot;
using B = nTSSG::cObjectBonesBodies;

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
constexpr Slot kRelease{0, Ret::Int, true, "Release", ""};

// cIObject (135 slots): only the ones the bodies call are settled.
constexpr At kFaceAt[] = {
    {119, {2, Ret::Int, true, "SetTreeHidden", "uu"}},
    {120, {0, Ret::Int, true, "GetOwner", ""}},
    {126, {0, Ret::Float, true, "Scale", ""}},
};
constexpr auto kFaceSlots = Plain<135>(kFaceAt);
constexpr drawfx::Iface kFace{"cIObject", 135, kFaceSlots.data(), false, kDeclared};
// The primary table (13 slots): the footprint slots (position, facing, and two words).
constexpr At kPrimaryAt[] = {{9, {4, Ret::Int, true, "PlaceFootprint", "F3W1uu"}},
                             {10, {3, Ret::Int, true, "UnplaceFootprint", "F3W1u"}}};
constexpr auto kPrimarySlots = Plain<13>(kPrimaryAt);
constexpr drawfx::Iface kPrimary{"cObjectPrimary", 13, kPrimarySlots.data(), false, kDeclared};
// cIEdithObjectAggregate (the scene cObject's +0x13c): its release.
constexpr At kAggregateAt[] = {{2, kRelease}};
constexpr auto kAggregateSlots = Plain<3>(kAggregateAt);
constexpr drawfx::Iface kAggregate{"Aggregate", 3, kAggregateSlots.data(), false, kDeclared};
// ifaces::cTSObject (the owner, the other object, the parts' objects).
constexpr At kOwnerAt[] = {
    {0, {2, Ret::Int, true, "QueryInterface", "ua"}},
    {2, kRelease},
    {12, {3, Ret::Int, true, "QueryModelInterface", "uua"}},
    {42, {1, Ret::Int, true, "GetDefinitionKey", "a"}},
    {43, {0, Ret::Int, true, "GetFacingNotch", ""}},
    {71, {0, Ret::Int, true, "OtherObject", ""}},
    {98, {0, Ret::Int, true, "ObjectKind", ""}},
    {138, {0, Ret::Int, true, "IsMultiTile", ""}},
    {188, {0, Ret::Int, true, "IsAvailable", ""}},
};
constexpr auto kOwnerSlots = Plain<190>(kOwnerAt);
constexpr drawfx::Iface kOwner{"cTSObject", 190, kOwnerSlots.data(), false, kDeclared};
// nTSSG::cIShadow.
constexpr At kShadowAt[] = {{7, {1, Ret::Int, true, "SetEnabled", "b"}}};
constexpr auto kShadowSlots = Plain<22>(kShadowAt);
constexpr drawfx::Iface kShadow{"cIShadow", 22, kShadowSlots.data(), false, kDeclared};
// cIEdithMTObject (12 slots).
constexpr At kPartAt[] = {{2, kRelease},
                          {6, {0, Ret::Int, true, "LeadPart", ""}},
                          {7, {0, Ret::Int, true, "NextPart", ""}},
                          {11, {0, Ret::Int, true, "PartObject", ""}}};
constexpr auto kPartSlots = Plain<12>(kPartAt);
constexpr drawfx::Iface kPart{"cIEdithMTObject", 12, kPartSlots.data(), false, kDeclared};
// nTSWorld::cIWorldDB: 20 SetFloorVisibility (visible, tile: x, y, level words, the segments byte noted by the handler).
constexpr At kDbAt[] = {{20, {2, Ret::Int, true, "SetFloorVisibility", "uW3"}}};
constexpr auto kDbSlots = Plain<21>(kDbAt);
constexpr drawfx::Iface kDb{"cIWorldDB", 21, kDbSlots.data(), false, kDeclared};
// cIGZMessageServer2: 3 MessageSend.
constexpr At kServerAt[] = {{3, {1, Ret::Int, true, "MessageSend", "a"}}};
constexpr auto kServerSlots = Plain<10>(kServerAt);
constexpr drawfx::Iface kServer{"cIGZMessageServer2", 10, kServerSlots.data(), false, kDeclared};

// ---- the world ----
constexpr uint32_t kObjectSize = 0x180;
constexpr uint32_t kThisFace = 0x144, kMovedFace = 0x170, kAggregateFace = 0x13c;
constexpr uint32_t kWorldDbCell = 0x10cc45c;
constexpr uint32_t kModelClass = 0xfa1c39f7, kMultiTileIid = 0x5a6216f6;
constexpr unsigned kParts = 4;
constexpr uint32_t kMessageWords = 0x2c / 4;

struct alignas(16) Object {
    uint8_t bytes[kObjectSize];
    int32_t vbtable[3];
};

struct World {
    Object object, model;
    uint32_t faceAt;
    Fake primary, face, decoy, owner, shadow, other, modelFace, modelDecoy, modelAggregate, db, server;
    Fake parts[kParts], partObjects[kParts];
    unsigned partCount, lead;
    uint32_t kinds[2];
    unsigned kindCalls;
    bool serverPresent;
};
World gw;
alignas(16) uint32_t gMessageBlock[16];

template <class T> T &At32(Object &o, uint32_t offset) { return *reinterpret_cast<T *>(o.bytes + offset); }
uint32_t Word(std::mt19937 &rng) { return uint32_t(rng()); }
// A byte answer with other bits set above it (the callers read al).
uint32_t ByteWord(std::mt19937 &rng, uint32_t low) { return (Word(rng) & 0xffffff00u) | (low & 0xff); }
uint32_t AnyBool(std::mt19937 &rng) { return rng() % 3 == 0 ? 0u : rng() % 2 ? 1u : uint32_t(rng() % 255 + 1); }
float Finite(std::mt19937 &rng)
{
    switch (rng() % 6) {
    case 0: return 0.0f;
    case 1: return -0.0f;
    case 2: return float(int(rng() % 2001) - 1000) * 0.125f;
    case 3: return float(int(rng() % 129) - 64) - 0.0000001f * float(rng() % 2);
    default: return (float(rng() % 2000001) - 1000000.0f) / 999.983f;
    }
}

// ---- fake handlers ----
// The owner's kind (asked twice by SyncKind8Footprint): the planted kinds in turn.
uint32_t KindInTurn(Fake &, const uint32_t *) { return gw.kinds[gw.kindCalls++ ? 1 : 0]; }
// Slot 42 (out), as cTSObject answers it: the position (value[0..2]) written, the out answered.
uint32_t Position(Fake &self, const uint32_t *args)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[0])), self.value, 12);
    return args[0];
}
// The other object's slot 12 (class, iid, out): value[0] the mode (0 nothing written, 1 the model written, 2 the model
// written but false), the model counted (on its aggregate, where the release goes); value[1] the bits above al.
uint32_t ModelQuery(Fake &self, const uint32_t *args)
{
    const uint32_t mode = self.value[0];
    if (mode == 0) return self.value[1] & 0xffffff00u;
    *reinterpret_cast<void **>(uintptr_t(args[2])) = gw.model.bytes;
    ++gw.modelAggregate.refs;
    return (self.value[1] & 0xffffff00u) | (mode == 1 ? 1u : 0u);
}
// A part's slots: 6 the lead part, 7 the next part (none after the last), 11 the part's object.
unsigned PartIndex(const Fake &self) { return unsigned(&self - gw.parts); }
uint32_t LeadPart(Fake &, const uint32_t *) { return drawfx::P(&gw.parts[gw.lead]); }
uint32_t NextPart(Fake &self, const uint32_t *)
{
    const unsigned next = PartIndex(self) + 1;
    return next < gw.partCount ? drawfx::P(&gw.parts[next]) : 0u;
}
uint32_t PartObject(Fake &self, const uint32_t *) { return drawfx::P(&gw.partObjects[PartIndex(self)]); }
// The world DB's slot 20: the tile's segments byte (+12) noted (its pad bytes are not: see the narrowings).
uint32_t FloorVisibility(Fake &self, const uint32_t *args)
{
    drawfx::Note("segments", *reinterpret_cast<const uint8_t *>(uintptr_t(args[1]) + 12));
    return self.ret[20];
}
// The server's MessageSend: the message's words noted, the message counted through its own AddRef (slot 1).
uint32_t MessageSend(Fake &self, const uint32_t *args)
{
    void *const message = reinterpret_cast<void *>(uintptr_t(args[0]));
    if (message) {
        drawfx::Call c;
        c.note = "sent";
        for (uint32_t i = 0; i < kMessageWords; ++i) c.words.push_back(static_cast<uint32_t *>(message)[i]);
        drawfx::gLog.push_back(std::move(c));
        using AddRefFn = uint32_t(__thiscall *)(void *);
        (*reinterpret_cast<AddRefFn *const *>(message))[1](message);
    }
    return self.ret[3];
}

// ---- stand-ins (both sides) ----
void *__cdecl StandMalloc(uint32_t bytes)
{
    drawfx::Note("malloc", bytes);
    std::memset(gMessageBlock, 0xcd, sizeof(gMessageBlock));
    return gMessageBlock;
}
void *__cdecl StandServer()
{
    drawfx::Note("message server", 0);
    return gw.serverPresent ? &gw.server : nullptr;
}
void __fastcall StandShownBones(void *self, void *) { drawfx::Note("step 0x26a700", drawfx::P(self)); }

void Lay(Object &o, Fake &face, Fake &decoy, uint32_t faceAt, std::mt19937 &rng)
{
    std::memset(o.bytes, 0, sizeof(o.bytes));
    for (uint32_t at = 8; at < kObjectSize; at += 4) At32<uint32_t>(o, at) = Word(rng);
    o.vbtable[0] = -4;
    o.vbtable[1] = int32_t(kAggregateFace) - 4;
    o.vbtable[2] = int32_t(faceAt) - 4;
    At32<const int32_t *>(o, 4) = o.vbtable;
    face.Embed(o.bytes + faceAt);
    if (faceAt != kThisFace) decoy.Embed(o.bytes + kThisFace);
}

void Build(uint32_t seed, drawfx::Cells &cells)
{
    World &w = gw;
    std::memset(&w.object, 0, sizeof(w.object));
    std::memset(&w.model, 0, sizeof(w.model));
    std::memset(gMessageBlock, 0xcd, sizeof(gMessageBlock));
    w.faceAt = (seed & 1) ? kMovedFace : kThisFace;
    w.primary.Reset<kPrimary>(100);
    w.face.Reset<kFace>(101);
    w.decoy.Reset<kFace>(102);
    w.owner.Reset<kOwner>(103);
    w.shadow.Reset<kShadow>(104);
    w.other.Reset<kOwner>(105);
    w.modelFace.Reset<kFace>(106);
    w.modelDecoy.Reset<kFace>(107);
    w.modelAggregate.Reset<kAggregate>(108);
    w.db.Reset<kDb>(109);
    w.server.Reset<kServer>(110);
    for (unsigned i = 0; i < kParts; ++i) {
        w.parts[i].Reset<kPart>(120 + i);
        w.partObjects[i].Reset<kOwner>(130 + i);
    }
    cells.Set(kWorldDbCell, drawfx::P(&w.db));
}

constexpr uint32_t kKinds[] = {0x13, 0x13, 8, 9, 0x12, 0x14, 7, 10, 0, 0x113, 0x108};
constexpr uint32_t kFacings[] = {0, 1, 2, 6, 7, 8, 0xffffffffu, 0x80000000u};

void Fill(std::mt19937 &rng)
{
    World &w = gw;
    Object &o = w.object;
    Lay(o, w.face, w.decoy, w.faceAt, rng);
    w.primary.Embed(o.bytes);
    w.kindCalls = 0;
    // The members the bodies read, boundaries planted: mFootprintLifted (+0x81), mSeasonShown / mTreeHidden / mTreePinned
    // (+0x114..0x116) 0, 1, 2 or as filled;
    // mAttribute47 (+0xf0) about 0xb; the placed position and facing (+0xd4..0xe0) as filled.
    for (uint32_t at : {0x81u, 0x114u, 0x115u, 0x116u}) {
        const uint32_t pick = rng() % 5;
        if (pick < 4) At32<uint8_t>(o, at) = uint8_t(pick < 2 ? 0 : pick == 2 ? 1 : 2);
    }
    static const uint32_t kAttributes[] = {0xb, 0xb, 0xa, 0xc, 0x10b, 0xffffff0bu, 0};
    if (rng() % 5) At32<uint32_t>(o, 0xf0) = kAttributes[rng() % std::size(kAttributes)];
    At32<void *>(o, 0x88) = rng() % 6 ? static_cast<void *>(&w.owner) : nullptr;
    At32<void *>(o, 0x8c) = &w.shadow;

    // The owner: its kinds (the same twice mostly), availability, facing, position, multi-tile bit, other object.
    w.kinds[0] = kKinds[rng() % std::size(kKinds)];
    w.kinds[1] = rng() % 3 ? w.kinds[0] : kKinds[rng() % std::size(kKinds)];
    w.owner.On(98, KindInTurn);
    w.owner.Returns(188, ByteWord(rng, AnyBool(rng)));
    w.owner.Returns(43, rng() % 4 ? kFacings[rng() % std::size(kFacings)] : Word(rng));
    w.owner.On(42, Position);
    for (uint32_t &v : w.owner.value) v = std::bit_cast<uint32_t>(Finite(rng));
    w.owner.Returns(138, ByteWord(rng, AnyBool(rng)));
    w.owner.Returns(71, rng() % 4 ? drawfx::P(&w.other) : 0u);
    // The face's owner (OtherObjectScale) is the owner.
    for (Fake *f : {&w.face, &w.decoy}) f->Returns(120, drawfx::P(&w.owner));

    // The other object's model query and the model (laid out as a cObject, its face moved on some seeds).
    w.other.On(12, ModelQuery);
    w.other.value[0] = rng() % 3;
    w.other.value[1] = Word(rng);
    Lay(w.model, w.modelFace, w.modelDecoy, rng() % 2 ? kMovedFace : kThisFace, rng);
    w.modelAggregate.Embed(w.model.bytes + kAggregateFace);
    w.modelFace.ReturnsFloat(126, Finite(rng));
    w.modelDecoy.ReturnsFloat(126, Finite(rng));

    // The multi-tile parts: a chain of 1..4 from the lead (the face the owner answers is any of them), each part's object
    // multi-tile or not, at a position.
    w.partCount = 1 + rng() % kParts;
    w.lead = rng() % 4 ? 0 : rng() % w.partCount;
    w.owner.faceCount = 0;
    w.owner.AddFace(kMultiTileIid, w.parts[rng() % w.partCount]);
    for (unsigned i = 0; i < kParts; ++i) {
        w.parts[i].On(6, LeadPart);
        w.parts[i].On(7, NextPart);
        w.parts[i].On(11, PartObject);
        Fake &p = w.partObjects[i];
        p.Returns(138, ByteWord(rng, AnyBool(rng)));
        p.On(42, Position);
        for (uint32_t &v : p.value) v = std::bit_cast<uint32_t>(Finite(rng));
    }
    w.db.On(20, FloorVisibility);
    w.db.Returns(20, Word(rng));

    // The message server, present on most seeds.
    w.serverPresent = rng() % 5 != 0;
    w.server.On(3, MessageSend);
    w.server.Returns(3, ByteWord(rng, AnyBool(rng)));
}

void NoteObject(const char *label, Object &o)
{
    drawfx::Call c;
    c.note = label;
    for (uint32_t at = 0; at < kObjectSize; at += 4) c.words.push_back(At32<uint32_t>(o, at));
    drawfx::gLog.push_back(std::move(c));
}

using V0 = void(__cdecl *)();
using V1 = void(__fastcall *)(void *, void *, uint32_t);
using F0 = float(__fastcall *)(void *, void *);

difftest::Context *gCtx;
template <class F, class G> F Body(bool original, uint32_t rva, G ours)
{
    return original ? gCtx->Original<F>(rva) : reinterpret_cast<F>(ours);
}

constexpr unsigned kCases = 6;
void RunCase(unsigned which, bool original, std::mt19937 &rng)
{
    World &w = gw;
    Fill(rng);
    Object &o = w.object;
    void *const object = o.bytes;
    const uint32_t flag = ByteWord(rng, AnyBool(rng) * (rng() % 2));
    switch (which) {
    case 0:
        At32<void *>(o, 0x88) = &w.owner; // (narrowing: the owner is called unchecked)
        if (rng() % 2) {
            // Half the seeds steered to the attribute compare: mSeasonShown and mTreePinned clear, an available kind-0x13
            // owner, in use (any nonzero byte), the attribute from the planted list (whole dword compared).
            At32<uint8_t>(o, 0x114) = 0;
            At32<uint8_t>(o, 0x116) = 0;
            w.kinds[0] = w.kinds[1] = 0x13;
            w.owner.Returns(188, ByteWord(rng, 1));
            static const uint32_t kSteered[] = {0xb, 0xa, 0x10b, 0xffffff0bu, 0x100000b};
            At32<uint32_t>(o, 0xf0) = kSteered[rng() % std::size(kSteered)];
            Body<V1>(original, 0x266700, &B::SyncKind13Hidden)(object, nullptr, ByteWord(rng, 1 + rng() % 255));
            break;
        }
        Body<V1>(original, 0x266700, &B::SyncKind13Hidden)(object, nullptr, flag);
        break;
    case 1: Body<V1>(original, 0x265680, &B::SyncKind8Footprint)(object, nullptr, flag); break;
    case 2: {
        const float scale = Body<F0>(original, 0x262880, &B::OtherObjectScale)(object, nullptr);
        drawfx::Note("result", std::bit_cast<uint32_t>(scale));
        break;
    }
    case 3:
        At32<void *>(o, 0x88) = &w.owner; // (narrowing: the owner is called unchecked)
        Body<V1>(original, 0x265780, &B::ApplyShownToFloor)(object, nullptr, flag);
        break;
    case 4:
        w.serverPresent = true; // (narrowing: the server is called unchecked)
        Body<V1>(original, 0x266620, &B::SendRouteMessage)(object, nullptr, flag);
        break;
    case 5: Body<V0>(original, 0x269ce0, &nTSSG::SendWorldChangedMessage)(); break;
    }
    drawfx::Note("refs", {uint32_t(w.owner.refs), uint32_t(w.other.refs), uint32_t(w.modelAggregate.refs),
                          uint32_t(w.parts[0].refs), uint32_t(w.parts[1].refs), uint32_t(w.parts[2].refs),
                          uint32_t(w.parts[3].refs)});
    drawfx::Call c;
    c.note = "message block";
    for (uint32_t i = 0; i < kMessageWords; ++i) c.words.push_back(gMessageBlock[i]);
    drawfx::gLog.push_back(std::move(c));
    NoteObject("object", o);
    NoteObject("model", w.model);
}

} // namespace

// Verifies (lane 261126b): SendWorldChangedMessage 0x269ce0, SyncKind13Hidden 0x266700, SyncKind8Footprint 0x265680,
// OtherObjectScale 0x262880, ApplyShownToFloor 0x265780, SendRouteMessage 0x266620.
DIFF_TEST(SG_ObjectBones, 0x265780)
{
    gCtx = &ctx;
    shape::StandIn malloc{0x1be3b0, &RZMemory::Malloc, &StandMalloc};
    shape::StandIn server{0x9c5a89, &GetCachedMessageServer, &StandServer};
    shape::StandIn shownBones{0x26a700, &B::UpdateShownBones, &StandShownBones};
    unsigned reached[kCases] = {};
    sgfx::CheckSides(ctx, "cObject bones", kCases * 400, [&](uint32_t seed, drawfx::Cells &cells) { Build(seed, cells); },
                     [&](bool original, std::mt19937 &rng) {
                         const unsigned which = unsigned(rng() % kCases);
                         if (!original) ++reached[which];
                         RunCase(which, original, rng);
                         ++ctx.cases;
                     });
    for (unsigned i = 0; i < kCases; ++i)
        if (!reached[i]) ctx.Fail("a case was never run");
}
