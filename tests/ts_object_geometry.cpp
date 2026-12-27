// Differential tests for cTSObject's geometry (src/ts/cTSObjectGeometry.cpp): positions up the chain of containers,
// slot offsets, positions and facings, the ground position and the distance to another object. Each case builds the
// same random world twice (tests/ts_object_world.h): the object, up to three containers above it, eight slots (each a
// routing face over a cITSSlot record) and an output buffer, every object a fake answering from per-case tables. The
// two ground helpers (0x7dddc0 WithGroundHeight, 0x7ddd90 WithLevelOfGround) stand in on both sides and log their
// input, so the world's heights need no lot. Compares return value, recorded calls (floats as bits) and changed bytes.
#include "code_patch.h"
#include "gz/cIGZString.h"
#include "ts_object_world.h"
#include "world/WorldHeights.h"
#include "world/WorldTileMath.h"

#include <bit>
#include <cstdint>
#include <cstring>

namespace {

using tsworld::Note;
using tsworld::Rel;
using tsworld::RelWord;
using tsworld::World;

constexpr size_t kContainers = 0x1000; // objects 1..3, 0x40 apart (object 0 is the world's object)
constexpr size_t kFaces = 0x1100;      // the slots' routing faces, 0x10 apart
constexpr size_t kRecords = 0x1200;    // the slots' cITSSlot records, 0x10 apart
constexpr size_t kFixed = 0x1300;      // each object's 16.16 position, 8 bytes apart
constexpr size_t kOut = 0x1400;        // the caller's output buffer
constexpr size_t kAltOut = 0x1440;     // where a fake's answer sometimes lands instead of the buffer it was given
constexpr size_t kObjects = 4;
constexpr size_t kSlots = 8;

struct ObjectState {
    uint32_t hasLinked;    // slot 72's answer (al)
    int32_t linked;        // slot 71: the object above, or -1 for null
    uint32_t containerSlot; // slot 74's answer (ax)
    uint32_t facing;       // GetAttribute(1)
    uint32_t slotCount, routingCount, modelCount;
    float key[3];          // GetDefinitionKey
    uint32_t category;     // slot 36's answer (ax)
};

struct SlotState {
    float x, y, z;
    uint32_t flags;
    int32_t facing;
    uint32_t negates, ignores; // al
    uint32_t routingFace;      // QueryInterface finds the routing face (al)
    uint32_t named;            // GetSlotName answers (al)
    int32_t nodeFacing;        // slot 84 / 316 answers
};

ObjectState gObject[kObjects];
SlotState gSlot[kSlots];
uint32_t gNullSlot = 0;   // bit i: slot i's lookups answer null (only where the caller checks: GetSlotStackHeight)
bool gNullSlots = false;  // the running test lets slot lookups answer null
uint32_t gAltAnswer = 0;  // a fake that answers a buffer answers kAltOut instead
uint32_t gSpatial = 0;    // slot 327's answer (al)
float gGround = 0.0f;     // the ground height the stand-in answers
int32_t gLevel = 0;       // the level the stand-in answers
float gLead[3];
float gNode[3];

World &W()
{
    return *tsworld::gWorld;
}

uint32_t Bits(float f)
{
    return std::bit_cast<uint32_t>(f);
}

size_t ObjectIndex(void *self)
{
    if (self == W().data) return 0;
    return (static_cast<uint8_t *>(self) - W().At(kContainers)) / 0x40 + 1;
}

ObjectState &ObjectOf(void *self)
{
    return gObject[ObjectIndex(self)];
}

void *ObjectAt(size_t i)
{
    return i == 0 ? static_cast<void *>(W().data) : W().At(kContainers + 0x40 * (i - 1));
}

size_t SlotIndex(void *self, size_t base)
{
    return (static_cast<uint8_t *>(self) - W().At(base)) / 0x10;
}

void *Face(uint32_t i)
{
    return (gNullSlot >> (i % kSlots)) & 1 ? nullptr : W().At(kFaces + 0x10 * (i % kSlots));
}

// Writes three floats derived from `seed` into `out`, then answers `out` or the alternative buffer.
float *Answer(float *out, uint32_t seed)
{
    out[0] = static_cast<float>(static_cast<int32_t>(seed % 97) - 48) * 0.25f;
    out[1] = static_cast<float>(static_cast<int32_t>(seed % 89) - 44) * 0.5f;
    out[2] = static_cast<float>(static_cast<int32_t>(seed % 83) - 41) * 0.125f;
    if (!gAltAnswer) return out;
    float *const alt = reinterpret_cast<float *>(W().At(kAltOut));
    alt[0] = out[2], alt[1] = out[0], alt[2] = out[1];
    return alt;
}

// ---- the object's own slots ----

uint32_t __fastcall GetAttributeFake(void *self, void *, uint32_t index)
{
    Note(13, self, index);
    return ObjectOf(self).facing;
}

void *__fastcall GetFixedPositionFake(void *self, void *)
{
    Note(33, self);
    return W().At(kFixed + 8 * ObjectIndex(self));
}

uint32_t __fastcall GetCategoryFake(void *self, void *)
{
    Note(36, self);
    return ObjectOf(self).category;
}

void *__fastcall GetDefinitionKeyFake(void *self, void *, float *out)
{
    Note(42, self); // out is the caller's stack buffer: its address differs between the sides
    std::memcpy(out, ObjectOf(self).key, 12);
    return out;
}

uint32_t __fastcall GetSlotCountFake(void *self, void *)
{
    Note(66, self);
    return ObjectOf(self).slotCount;
}

void *__fastcall GetSlotFake(void *self, void *, uint32_t index)
{
    Note(68, self, index);
    return Face(index);
}

void *__fastcall GetLinkedObjectFake(void *self, void *)
{
    Note(71, self);
    const int32_t linked = ObjectOf(self).linked;
    return linked < 0 ? nullptr : ObjectAt(static_cast<size_t>(linked));
}

uint32_t __fastcall HasLinkedObjectFake(void *self, void *)
{
    Note(72, self);
    return ObjectOf(self).hasLinked;
}

uint32_t __fastcall GetContainerSlotFake(void *self, void *)
{
    Note(74, self);
    return ObjectOf(self).containerSlot;
}

float *__fastcall GetSlotOffsetFake(void *self, void *, float *out, uint32_t index)
{
    Note(75, self, index);
    return Answer(out, index * 7 + static_cast<uint32_t>(ObjectIndex(self)));
}

uint32_t __fastcall GetSlotNameFake(void *self, void *, void *slot, uint32_t index, cIGZString *name, uint32_t flag)
{
    Note(82, self, Rel(slot), index, flag & 0xffu);
    const size_t i = SlotIndex(slot, kRecords);
    if (gSlot[i].named & 1) {
        char text[] = "node0";
        text[4] = static_cast<char>('0' + i);
        name->FromChar(text);
    }
    return gSlot[i].named;
}

float *__fastcall GetSlotWorldOffsetFake(void *self, void *, float *out, void *slot, uint32_t index, float radius)
{
    Note(83, self, Rel(slot), index, Bits(radius));
    return Answer(out, static_cast<uint32_t>(SlotIndex(slot, kRecords)) * 13 + Bits(radius));
}

int32_t __fastcall GetSlotFacingFake(void *self, void *, void *slot, uint32_t index)
{
    Note(84, self, Rel(slot), index);
    return gSlot[SlotIndex(slot, kRecords)].nodeFacing;
}

// Declared void, but the real body answers `out`, and the callers read the answer.
float *__fastcall GetLeadTileOffsetFake(void *self, void *, float *out)
{
    Note(85, self);
    std::memcpy(out, gLead, 12);
    return gAltAnswer ? Answer(out, 5) : out;
}

uint32_t __fastcall GetRoutingSlotCountFake(void *self, void *)
{
    Note(250, self);
    return ObjectOf(self).routingCount;
}

void *__fastcall GetRoutingSlotFake(void *self, void *, uint32_t index)
{
    Note(251, self, index);
    return Face(index);
}

uint32_t __fastcall GetModelSlotCountFake(void *self, void *)
{
    Note(253, self);
    return ObjectOf(self).modelCount;
}

void *__fastcall GetModelSlotFake(void *self, void *, uint32_t index)
{
    Note(254, self, index);
    return Face(index + 3);
}

// The node lookups see the name's text, not its address.
uint32_t NameWord(const char *name)
{
    uint32_t word = 0;
    std::memcpy(&word, name + 2, 4); // "de" and the digit and terminator, or what an empty name holds
    return name[0] ? word : 0;
}

float *__fastcall QueryNodePositionIntoFake(void *self, void *, float *out, char *name, float radius)
{
    Note(315, self, NameWord(name), Bits(radius));
    std::memcpy(out, gNode, 12);
    return gAltAnswer ? Answer(out, Bits(radius)) : out;
}

int32_t __fastcall QueryNodeFacingNotchFake(void *self, void *, char *name)
{
    Note(316, self, NameWord(name));
    return static_cast<int32_t>(NameWord(name) % 11) - 5;
}

uint32_t __fastcall QuerySpatialPositionFake(void *self, void *, float *out)
{
    Note(327, self);
    if (gSpatial & 1) std::memcpy(out, gNode, 12);
    return gSpatial;
}

// ---- a slot's routing face and record ----

void *__fastcall GetSlotDataFake(void *self, void *)
{
    Note(3, self);
    return W().At(kRecords + 0x10 * SlotIndex(self, kFaces));
}

int32_t __fastcall GetFacingFake(void *self, void *)
{
    Note(15, self);
    return gSlot[SlotIndex(self, kFaces)].facing;
}

uint32_t __fastcall NegatesActorRadiusFake(void *self, void *)
{
    Note(23, self);
    return gSlot[SlotIndex(self, kFaces)].negates;
}

uint32_t __fastcall IgnoresActorRadiusFake(void *self, void *)
{
    Note(25, self);
    return gSlot[SlotIndex(self, kFaces)].ignores;
}

uint32_t __fastcall FaceReleaseFake(void *self, void *)
{
    Note(2, self);
    return 1;
}

uint32_t __fastcall QueryInterfaceFake(void *self, void *, uint32_t iid, void **out)
{
    Note(0, self, iid);
    const size_t i = SlotIndex(self, kRecords);
    if (gSlot[i].routingFace & 1) *out = W().At(kFaces + 0x10 * i);
    return gSlot[i].routingFace;
}

float __fastcall GetXFake(void *self, void *)
{
    Note(4, self);
    return gSlot[SlotIndex(self, kRecords)].x;
}

float __fastcall GetYFake(void *self, void *)
{
    Note(5, self);
    return gSlot[SlotIndex(self, kRecords)].y;
}

float __fastcall GetZFake(void *self, void *)
{
    Note(6, self);
    return gSlot[SlotIndex(self, kRecords)].z;
}

uint32_t __fastcall GetFlagsFake(void *self, void *)
{
    Note(8, self);
    return gSlot[SlotIndex(self, kRecords)].flags;
}

// ---- the ground helpers, on both sides ----

float *__cdecl StandGround(float *out, const float *in)
{
    tsworld::gTrace.push_back(0x7dddc0);
    for (int i = 0; i < 3; ++i) tsworld::gTrace.push_back(Bits(in[i]));
    out[0] = in[0];
    out[1] = in[1];
    out[2] = gGround;
    return out;
}

nTSWorld::WorldPoint *__cdecl StandLevel(nTSWorld::WorldPoint *out, const float *in)
{
    tsworld::gTrace.push_back(0x7ddd90);
    for (int i = 0; i < 3; ++i) tsworld::gTrace.push_back(Bits(in[i]));
    out->x = in[0];
    out->y = in[1];
    out->level = gLevel;
    return out;
}

void *gObjectVt[330];
void *gFaceVt[26];
void *gRecordVt[9];

template <typename Fn> void Set(void **vtable, size_t slot, Fn fn)
{
    vtable[slot] = reinterpret_cast<void *>(fn);
}

struct VtableSetup {
    VtableSetup()
    {
        Set(gObjectVt, 13, &GetAttributeFake);
        Set(gObjectVt, 33, &GetFixedPositionFake);
        Set(gObjectVt, 36, &GetCategoryFake);
        Set(gObjectVt, 42, &GetDefinitionKeyFake);
        Set(gObjectVt, 66, &GetSlotCountFake);
        Set(gObjectVt, 68, &GetSlotFake);
        Set(gObjectVt, 71, &GetLinkedObjectFake);
        Set(gObjectVt, 72, &HasLinkedObjectFake);
        Set(gObjectVt, 74, &GetContainerSlotFake);
        Set(gObjectVt, 75, &GetSlotOffsetFake);
        Set(gObjectVt, 82, &GetSlotNameFake);
        Set(gObjectVt, 83, &GetSlotWorldOffsetFake);
        Set(gObjectVt, 84, &GetSlotFacingFake);
        Set(gObjectVt, 85, &GetLeadTileOffsetFake);
        Set(gObjectVt, 250, &GetRoutingSlotCountFake);
        Set(gObjectVt, 251, &GetRoutingSlotFake);
        Set(gObjectVt, 253, &GetModelSlotCountFake);
        Set(gObjectVt, 254, &GetModelSlotFake);
        Set(gObjectVt, 315, &QueryNodePositionIntoFake);
        Set(gObjectVt, 316, &QueryNodeFacingNotchFake);
        Set(gObjectVt, 327, &QuerySpatialPositionFake);
        Set(gFaceVt, 2, &FaceReleaseFake);
        Set(gFaceVt, 3, &GetSlotDataFake);
        Set(gFaceVt, 15, &GetFacingFake);
        Set(gFaceVt, 23, &NegatesActorRadiusFake);
        Set(gFaceVt, 25, &IgnoresActorRadiusFake);
        Set(gRecordVt, 0, &QueryInterfaceFake);
        Set(gRecordVt, 4, &GetXFake);
        Set(gRecordVt, 5, &GetYFake);
        Set(gRecordVt, 6, &GetZFake);
        Set(gRecordVt, 8, &GetFlagsFake);
    }
} const gVtableSetup;

uint32_t BoolRet(std::mt19937 &r)
{
    return (r() & 0xffffff00u) | (r() % 2);
}

float SmallFloat(std::mt19937 &r)
{
    return static_cast<float>(static_cast<int32_t>(r() % 2001) - 1000) / 16.0f;
}

// A count or index word: mostly small, sometimes negative or huge.
uint32_t CountWord(std::mt19937 &r)
{
    if (r() % 8 == 0) return r();
    return static_cast<uint32_t>(static_cast<int32_t>(r() % 12) - 2);
}

void Build(World &w, uint32_t seed)
{
    std::mt19937 r = tsworld::Randomize(w, seed);
    w.Put<void *>(0x000, gObjectVt);
    const size_t depth = r() % kObjects; // how many containers sit above the object
    for (size_t i = 0; i < kObjects; ++i) {
        if (i) w.Put<void *>(kContainers + 0x40 * (i - 1), gObjectVt);
        ObjectState &o = gObject[i];
        o.hasLinked = (r() & 0xffffff00u) | (i < depth ? 1u : r() % 8 == 0);
        o.linked = i < depth && r() % 8 ? static_cast<int32_t>(i + 1) : -1;
        o.containerSlot = (r() & 0xffff0000u) | static_cast<uint16_t>(CountWord(r));
        o.facing = (r() & 0xffff0000u) | (r() % 4 ? r() % 8 : r() & 0xffffu);
        o.slotCount = CountWord(r);
        o.routingCount = CountWord(r);
        o.modelCount = CountWord(r);
        for (float &k : o.key) k = SmallFloat(r);
        o.category = r() % 4 ? (r() & 0xffff0000u) | (r() % 6) : r();
        w.Put<int32_t>(kFixed + 8 * i, static_cast<int32_t>(r() % 0x800000) - 0x400000);
        w.Put<int32_t>(kFixed + 8 * i + 4, static_cast<int32_t>(r() % 0x800000) - 0x400000);
    }
    for (size_t i = 0; i < kSlots; ++i) {
        w.Put<void *>(kFaces + 0x10 * i, gFaceVt);
        w.Put<void *>(kRecords + 0x10 * i, gRecordVt);
        SlotState &s = gSlot[i];
        s.x = SmallFloat(r), s.y = SmallFloat(r), s.z = SmallFloat(r);
        s.flags = r() & ~0x20000u;
        if (r() % 3 == 0) s.flags |= 0x20000u;
        s.facing = r() % 4 ? static_cast<int32_t>(r() % 17) - 8 : static_cast<int32_t>(r());
        s.negates = BoolRet(r);
        s.ignores = r() % 3 ? BoolRet(r) & ~1u : BoolRet(r);
        s.routingFace = BoolRet(r);
        s.named = BoolRet(r);
        s.nodeFacing = r() % 4 ? static_cast<int32_t>(r() % 25) - 12 : static_cast<int32_t>(r());
    }
    gNullSlot = gNullSlots && r() % 3 == 0 ? r() & r() : 0u;
    gAltAnswer = r() % 4 == 0;
    gSpatial = BoolRet(r);
    gGround = SmallFloat(r);
    gLevel = static_cast<int32_t>(r() % 6) - 1;
    for (float &f : gLead) f = SmallFloat(r);
    for (float &f : gNode) f = SmallFloat(r);
    w.Put<int32_t>(0x1d8, static_cast<int32_t>(r() % 6) - 1); // mLevel
}

cTSObject *Object(World &w)
{
    return w.Object();
}

float *Out(World &w)
{
    return reinterpret_cast<float *>(w.At(kOut));
}

// A radius: zero on some cases.
float RadiusArg(std::mt19937 &r)
{
    switch (r() % 4) {
    case 0: return 0.0f;
    case 1: return -SmallFloat(r);
    default: return SmallFloat(r);
    }
}

uint32_t gIndex = 0;
float gRadius = 0.0f;

void BuildWithArgs(World &w, uint32_t seed)
{
    Build(w, seed);
    std::mt19937 r(seed * 40503u + 11);
    gIndex = CountWord(r);
    gRadius = RadiusArg(r);
}

struct Patches {
    shape::StandIn ground{0x7dddc0, &worldmath::WithGroundHeight, &StandGround};
    shape::StandIn level{0x7ddd90, &worldheights::WithLevelOfGround, &StandLevel};
};

using FnOut = float *(__thiscall *)(void *, float *);
using FnOutIndex = float *(__thiscall *)(void *, float *, uint32_t);
using FnOutIndexRadius = float *(__thiscall *)(void *, float *, uint32_t, float);

// A slot that fills the caller's buffer from the object alone.
void CompareOut(difftest::Context &ctx, const char *name, uint32_t rva, float *(*ours)(cTSObject *, float *))
{
    const Patches patches;
    const FnOut original = ctx.Original<FnOut>(rva);
    tsworld::Compare(
        ctx, name, 3000, Build, [original](World &w) { return Rel(original(w.data, Out(w))); },
        [ours](World &w) { return Rel(ours(Object(w), Out(w))); });
}

// A slot that fills the caller's buffer from slot `index`.
void CompareOutIndex(difftest::Context &ctx, const char *name, uint32_t rva,
                     float *(*ours)(cTSObject *, float *, uint32_t))
{
    const FnOutIndex original = ctx.Original<FnOutIndex>(rva);
    tsworld::Compare(
        ctx, name, 3000, BuildWithArgs, [original](World &w) { return Rel(original(w.data, Out(w), gIndex)); },
        [ours](World &w) { return Rel(ours(Object(w), Out(w), gIndex)); });
}

void CompareOutIndexRadius(difftest::Context &ctx, const char *name, uint32_t rva,
                           float *(*ours)(cTSObject *, float *, uint32_t, float))
{
    const FnOutIndexRadius original = ctx.Original<FnOutIndexRadius>(rva);
    tsworld::Compare(
        ctx, name, 3000, BuildWithArgs,
        [original](World &w) { return Rel(original(w.data, Out(w), gIndex, gRadius)); },
        [ours](World &w) { return Rel(ours(Object(w), Out(w), gIndex, gRadius)); });
}

} // namespace

DIFF_TEST(TSObject_GetPlacedPosition, 0x542dd0)
{
    CompareOut(ctx, "GetPlacedPosition", 0x542dd0, [](cTSObject *o, float *out) { return o->cTSObject::GetPlacedPosition(out); });
}

DIFF_TEST(TSObject_GetWorldPosition, 0x542cb0)
{
    CompareOut(ctx, "GetWorldPosition", 0x542cb0, [](cTSObject *o, float *out) { return o->cTSObject::GetWorldPosition(out); });
}

DIFF_TEST(TSObject_GetGroundPosition, 0x546300)
{
    CompareOut(ctx, "GetGroundPosition", 0x546300, [](cTSObject *o, float *out) { return o->cTSObject::GetGroundPosition(out); });
}

DIFF_TEST(TSObject_GetSlotStackHeight, 0x542c20)
{
    using Fn = float(__thiscall *)(void *, uint32_t);
    const Fn original = ctx.Original<Fn>(0x542c20);
    // The only caller here that checks the slot it gets; the others take an in-range slot as present, on both sides.
    gNullSlots = true;
    tsworld::Compare(
        ctx, "GetSlotStackHeight", 3000, BuildWithArgs, [original](World &w) { return Bits(original(w.data, gIndex)); },
        [](World &w) { return Bits(Object(w)->cTSObject::GetSlotStackHeight(static_cast<int32_t>(gIndex))); });
    gNullSlots = false;
}

DIFF_TEST(TSObject_GetSlotOffset, 0x546130)
{
    CompareOutIndex(ctx, "GetSlotOffset", 0x546130,
                    [](cTSObject *o, float *out, uint32_t i) { return o->cTSObject::GetSlotOffset(out, i); });
}

DIFF_TEST(TSObject_GetRoutingSlotOffset, 0x5461b0)
{
    CompareOutIndexRadius(ctx, "GetRoutingSlotOffset", 0x5461b0, [](cTSObject *o, float *out, uint32_t i, float r) {
        return o->cTSObject::GetRoutingSlotOffset(out, i, r);
    });
}

DIFF_TEST(TSObject_GetTargetSlotOffset, 0x546280)
{
    CompareOutIndex(ctx, "GetTargetSlotOffset", 0x546280,
                    [](cTSObject *o, float *out, uint32_t i) { return o->cTSObject::GetTargetSlotOffset(out, i); });
}

DIFF_TEST(TSObject_GetSlotPosition, 0x5434d0)
{
    CompareOutIndex(ctx, "GetSlotPosition", 0x5434d0,
                    [](cTSObject *o, float *out, uint32_t i) { return o->cTSObject::GetSlotPosition(out, i); });
}

DIFF_TEST(TSObject_GetModelSlotPosition, 0x546060)
{
    CompareOutIndex(ctx, "GetModelSlotPosition", 0x546060,
                    [](cTSObject *o, float *out, uint32_t i) { return o->cTSObject::GetModelSlotPosition(out, i); });
}

DIFF_TEST(TSObject_GetBonePosition, 0x545280)
{
    CompareOutIndexRadius(ctx, "GetBonePosition", 0x545280, [](cTSObject *o, float *out, uint32_t i, float r) {
        return o->cTSObject::GetBonePosition(out, i, r);
    });
}

DIFF_TEST(TSObject_GetSlotWorldOffset, 0x545cf0)
{
    // The slot is one of the eight records; the index is passed on to the name and facing lookups. A named slot
    // without a name answers the default node position (0x10daf34, 0x10daf3c), zero in the unloaded image, so the
    // test gives it three distinct values for the run and puts the bytes back after.
    using Fn = float *(__thiscall *)(void *, float *, void *, uint32_t, float);
    const Fn original = ctx.Original<Fn>(0x545cf0);
    struct DefaultPosition {
        uint8_t *low, *high;
        uint8_t savedLow[8], savedHigh[4];
        DefaultPosition(uint8_t *l, uint8_t *h) : low(l), high(h)
        {
            std::memcpy(savedLow, low, 8);
            std::memcpy(savedHigh, high, 4);
            const float xy[2] = {1.5f, -2.25f}, z = 3.75f;
            std::memcpy(low, xy, 8);
            std::memcpy(high, &z, 4);
        }
        ~DefaultPosition()
        {
            std::memcpy(low, savedLow, 8);
            std::memcpy(high, savedHigh, 4);
        }
    } defaults{ctx.image.At<uint8_t>(0x10daf34), ctx.image.At<uint8_t>(0x10daf3c)};
    auto record = [](World &w) { return reinterpret_cast<cITSSlot *>(w.At(kRecords + 0x10 * (gIndex % kSlots))); };
    tsworld::Compare(
        ctx, "GetSlotWorldOffset", 3000, BuildWithArgs,
        [original, record](World &w) { return Rel(original(w.data, Out(w), record(w), gIndex, gRadius)); },
        [record](World &w) {
            return Rel(Object(w)->cTSObject::GetSlotWorldOffset(Out(w), record(w), static_cast<int32_t>(gIndex), gRadius));
        });
}

DIFF_TEST(TSObject_GetSlotFacing, 0x545ba0)
{
    using Fn = uint32_t(__thiscall *)(void *, void *, uint32_t);
    const Fn original = ctx.Original<Fn>(0x545ba0);
    auto record = [](World &w) { return reinterpret_cast<cITSSlot *>(w.At(kRecords + 0x10 * (gIndex % kSlots))); };
    tsworld::Compare(
        ctx, "GetSlotFacing", 3000, BuildWithArgs,
        [original, record](World &w) { return original(w.data, record(w), gIndex); },
        [record](World &w) { return static_cast<uint32_t>(Object(w)->cTSObject::GetSlotFacing(record(w), gIndex)); });
}

DIFF_TEST(TSObject_GetDistanceScale, 0x5415a0)
{
    // The other object is one of the containers; the level height is any float, zero on some cases.
    using Fn = float(__thiscall *)(void *, void *, float);
    const Fn original = ctx.Original<Fn>(0x5415a0);
    auto other = [](World &w) { return w.At(kContainers + 0x40 * (gIndex % 3)); };
    tsworld::Compare(
        ctx, "GetDistanceScale", 3000, BuildWithArgs,
        [original, other](World &w) { return Bits(original(w.data, other(w), gRadius)); },
        [other](World &w) {
            return Bits(Object(w)->cTSObject::GetDistanceScale(reinterpret_cast<ifaces::cTSObject *>(other(w)), gRadius));
        });
}
