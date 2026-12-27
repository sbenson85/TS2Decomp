// Differential tests for the tenth cTSObject slice's placement half (src/ts/cTSObjectSlice10.cpp): SetFacing (slot 170,
// 0x543600), SetPosition (171, 0x5457f0), SetHeightOffset (172, 0x5454d0), PutInContainerSlot (174, 0x5438e0),
// RemoveFromContainerSlot (175, 0x544a00), SetAvailablePlacement (193, 0x5466a0), SetFixedPosition (197, 0x5456d0) and
// UpdateNeighbourFacingFlags (0x546360). The text and persist slots are in ts_object_slice10_text.cpp.
//
// Each case builds the same random world twice (tests/ts_object_world.h): the object at 0, recording object fakes after
// it, and the world DB, its partitions, the globals, the environment score manager and the sim service as recording
// fakes. The fake objects form a random forest (each held object in one slot of a lower-numbered holder, no cycles):
// slot counts, slot objects, container ids, container slots and linked objects all answer from it, so the object
// iterator (cEdithObjectIterator) walks a well-formed tile. Some parentless objects form the tile's chain, which the
// FirstObjectOnTile / ObjectOnTileAfter / ObjectOnTileBefore stand-ins answer. TileObject, IsLevelBelowDeckFoundation
// and PartitionMaskRotated (which read the world's object index and heights) are recording stand-ins on both sides;
// the pure tile math runs for real. Messages go to a recording message server (their pointer data words compared by
// what they point at); the image's operator new / delete (vectors) are ours for the test's length.
//
// Narrowings (docs/verification.md):
// - Attribute writes compare by their low 16 bits (the attribute table stores words).
// - Heights and extents are finite (the game's are); int16 / uint16 answers come back sign / zero extended, as the
//   game's bodies return them; bool answers carry random high bits.
// - Tiles compare by (x, y, level), plus the segment mask where the caller sets it.
#include "code_patch.h"
#include "vt_pairs.h"
#include "shape.h"
#include "ts_object_world.h"

#include "gz/cGZMessageServer2.h"
#include "rz/RZMemory.h"
#include "rz/cRZMessage2Standard.h"
#include "world/WorldHeights.h"
#include "world/WorldObjectQueries.h"
#include "world/cWorldDB.h"

#include "hook/hooks.h"

#include <climits>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <random>
#include <utility>
#include <vector>

namespace {

using tsworld::Note;
using tsworld::Rel;
using tsworld::World;

uint32_t gRandom = 0; // the fakes' drawn answers, in call order
uint32_t NextRandom()
{
    gRandom = gRandom * 1664525u + 1013904223u;
    return gRandom;
}

uint32_t BoolAnswer()
{
    const uint32_t answer = NextRandom();
    return (answer & 0xffffff00u) | ((answer >> 8) & 1u);
}

template <typename Fn> void Set(void **vtable, size_t slot, Fn fn)
{
    vtable[slot] = reinterpret_cast<void *>(fn);
}

template <typename Fn, typename Member> Fn Ours(Member member)
{
    void *code = shape::MemberCodeWord(member);
    uint32_t offset = 0;
    if (shape::VcallThunkOffset(code, &offset)) {
        auto *const vt = vtpair::OurTable(cTSObject::kVTablePrimary);
        return reinterpret_cast<Fn>(vt[offset / 4]);
    }
    return reinterpret_cast<Fn>(code);
}

uint32_t FloatBits(float f)
{
    uint32_t bits;
    std::memcpy(&bits, &f, 4);
    return bits;
}

uint32_t Word(const void *at, size_t index = 0)
{
    uint32_t value;
    std::memcpy(&value, static_cast<const uint8_t *>(at) + 4 * index, 4);
    return value;
}

// ---- The world ----

constexpr size_t kServiceC = 0x048;
constexpr size_t kData = 0x0a6;
constexpr size_t kPosition = 0x1d0;
constexpr size_t kLevel = 0x1d8;
constexpr size_t kExtentBottom = 0x228;
constexpr size_t kExtentTop = 0x22c;
constexpr size_t kHeightOffset = 0x224;
constexpr size_t kCompanion = 0x2a4;

constexpr size_t kService = 0x1000;
constexpr size_t kWorldDb = 0x1010;
constexpr size_t kPartitions = 0x1020;
constexpr size_t kGlobals = 0x1030;
constexpr size_t kScores = 0x1040;
constexpr size_t kObjects = 0x1100; // the fake objects (1..kObjectCount-1), kObjectSize apart
constexpr size_t kObjectSize = 0x10;
constexpr int kObjectCount = 12; // index 0 is the object under test
constexpr size_t kSlots = 0x1200; // slot fakes (cITSObjectSlot), 0x10 apart
constexpr int kSlotCount = 4;
constexpr size_t kFixed = 0x1300; // each object's 16.16 position, 8 bytes apart
constexpr size_t kPoint = 0x1400; // SetPosition's point
constexpr size_t kFacingArg = 0x1410;
constexpr size_t kRects = 0x1420; // the footprint rects GetFootprintRects answers
constexpr size_t kFixedArg = 0x1440;

void *gObjVt[400];
void *gServiceVt[40];
void *gWorldDbVt[100];
void *gPartitionsVt[90];
void *gGlobalsVt[40];
void *gScoresVt[20];
void *gSlotVt[12];

constexpr int kMaxSlots = 4;

struct ObjectState {
    int parent = -1;   // the holder, or -1
    int slotInParent = 0;
    int slotCount = 0;
    int slots[kMaxSlots] = {-1, -1, -1, -1}; // held object index, or -1
    int16_t category = 0;
    uint16_t id = 0;
    uint8_t tile[3] = {};
};

struct CaseState {
    ObjectState objects[kObjectCount];
    std::vector<int> chain; // the tile's objects in order (parentless)
    int mainContainer = -1; // the object under test's linked object
    int16_t mainContainerSlot = 0;
    int slotFakes[kObjectCount][kMaxSlots] = {}; // per (holder, slot): a slot fake index, or -1
    uint32_t salt = 0;
    std::map<std::pair<int, uint32_t>, uint16_t> attributes;
} gCase;

size_t ObjectAt(int index) { return index == 0 ? 0 : kObjects + kObjectSize * static_cast<size_t>(index - 1); }
int IndexOf(const void *self)
{
    const uint32_t rel = Rel(self);
    return rel == 0 ? 0 : static_cast<int>(1 + (rel - kObjects) / kObjectSize);
}
void *ObjectPointer(int index) { return index < 0 ? nullptr : tsworld::gWorld->At(ObjectAt(index)); }

uint16_t &Attribute(int object, uint32_t index)
{
    const auto key = std::make_pair(object, index);
    auto it = gCase.attributes.find(key);
    if (it == gCase.attributes.end()) {
        uint32_t h = gCase.salt ^ (static_cast<uint32_t>(object) * 0x9e3779b9u) ^ (index * 0x85ebca6bu);
        h = (h ^ (h >> 15)) * 0x2c1b3c6du;
        h ^= h >> 13;
        // Facings are mostly notches 0..7.
        const uint16_t value = index == 1 && (h >> 20) % 6 ? static_cast<uint16_t>(h % 8) : static_cast<uint16_t>(h);
        it = gCase.attributes.emplace(key, value).first;
    }
    return it->second;
}

// ---- Object fakes (gObjVt) ----

uint32_t __fastcall AddRefFake(void *self, void *) { return Note(1, self), NextRandom(); }
uint32_t __fastcall ReleaseFake(void *self, void *) { return Note(2, self), NextRandom(); }
uint32_t __fastcall GetAttributeFake(void *self, void *, uint32_t index)
{
    Note(13, self, index);
    return Attribute(IndexOf(self), index);
}
void __fastcall SetAttributeFake(void *self, void *, uint32_t index, uint32_t value)
{
    Note(14, self, index, value & 0xffffu);
    Attribute(IndexOf(self), index) = static_cast<uint16_t>(value);
}
uint32_t __fastcall TestFlagsFake(void *self, void *, uint32_t mask) { return Note(25, self, mask), BoolAnswer(); }
void *__fastcall GetFixedPositionFake(void *self, void *)
{
    Note(33, self);
    return tsworld::gWorld->At(kFixed + 8 * static_cast<size_t>(IndexOf(self)));
}
uint32_t __fastcall GetCategoryFake(void *self, void *)
{
    Note(36, self);
    return static_cast<uint32_t>(static_cast<int32_t>(gCase.objects[IndexOf(self)].category));
}
// The subject's (index 0) placement as a callee would see it; the other fake objects are too small to hold one.
uint32_t SubjectX(const void *self) { return IndexOf(self) == 0 ? tsworld::gWorld->Get<uint32_t>(kPosition) : 0; }
uint32_t SubjectY(const void *self) { return IndexOf(self) == 0 ? tsworld::gWorld->Get<uint32_t>(kPosition + 4) : 0; }
uint32_t SubjectData5(const void *self) { return IndexOf(self) == 0 ? tsworld::gWorld->Get<uint16_t>(kData + 2 * 5) : 0; }

uint32_t __fastcall SetLevelFake(void *self, void *, uint32_t level)
{
    Note(37, self, level, SubjectX(self), SubjectY(self));
    return NextRandom();
}
void __fastcall SetOwnerFake(void *self, void *, uint32_t id, uint32_t data, uint32_t propagate)
{
    Note(38, self, id, data, propagate & 0xffu);
}
void *__fastcall GetDefinitionKeyFake(void *self, void *, float *out)
{
    Note(42, self);
    for (int i = 0; i < 3; ++i) out[i] = static_cast<float>(static_cast<int32_t>(NextRandom() % 2000) - 1000) / 16.0f;
    return out;
}
uint32_t __fastcall GetFacingNotchFake(void *self, void *) { return Note(43, self), NextRandom() % 8; }
uint32_t __fastcall GetObjectIdFake(void *self, void *)
{
    Note(47, self);
    return gCase.objects[IndexOf(self)].id;
}
void *__fastcall GetFootprintRectsFake(void *self, void *, void *position, int32_t *notch)
{
    Note(65, self, Rel(position), *notch);
    return tsworld::gWorld->At(kRects);
}
uint32_t __fastcall GetSlotCountFake(void *self, void *)
{
    Note(66, self);
    return static_cast<uint32_t>(gCase.objects[IndexOf(self)].slotCount);
}
void *__fastcall GetSlotFake(void *self, void *, int32_t index)
{
    Note(68, self, index);
    const int object = IndexOf(self);
    if (index < 0 || index >= kMaxSlots || gCase.slotFakes[object][index] < 0) return nullptr;
    return tsworld::gWorld->At(kSlots + 0x10 * static_cast<size_t>(gCase.slotFakes[object][index]));
}
void *__fastcall GetSlotObjectFake(void *self, void *, int32_t index)
{
    Note(69, self, index);
    const ObjectState &state = gCase.objects[IndexOf(self)];
    if (index < 0 || index >= kMaxSlots) return nullptr;
    return ObjectPointer(state.slots[index]);
}
void *__fastcall GetLinkedObjectFake(void *self, void *)
{
    Note(71, self);
    const int object = IndexOf(self);
    return ObjectPointer(object == 0 ? gCase.mainContainer : gCase.objects[object].parent);
}
uint32_t __fastcall HasLinkedObjectFake(void *self, void *)
{
    Note(72, self);
    const uint32_t answer = NextRandom() & 0xffffff00u;
    const int object = IndexOf(self);
    return answer | ((object == 0 ? gCase.mainContainer : gCase.objects[object].parent) >= 0 ? 1u : 0u);
}
uint32_t __fastcall GetContainerIdFake(void *self, void *)
{
    Note(73, self);
    const ObjectState &state = gCase.objects[IndexOf(self)];
    return state.parent < 0 ? 0u : 100u + static_cast<uint32_t>(state.parent);
}
uint32_t __fastcall GetContainerSlotFake(void *self, void *)
{
    Note(74, self);
    const int object = IndexOf(self);
    return static_cast<uint32_t>(
        static_cast<int32_t>(object == 0 ? gCase.mainContainerSlot : static_cast<int16_t>(gCase.objects[object].slotInParent)));
}
uint32_t __fastcall GetEntryTreeIdFake(void *self, void *, uint32_t entry)
{
    Note(93, self, entry);
    const uint32_t answer = NextRandom();
    return (answer >> 8) % 3 ? answer : answer & 0xffff0000u;
}
uint8_t *__fastcall GetTileBytesFake(void *self, void *, uint8_t *out)
{
    Note(101, self);
    std::memcpy(out, gCase.objects[IndexOf(self)].tile, 3);
    return out;
}
float __fastcall GetWallHeightFake(void *self, void *)
{
    Note(3095, self);
    return static_cast<float>(NextRandom() % 400) / 16.0f;
}

#define BOOL_FAKE(Name, slot)                                                                                          \
    uint32_t __fastcall Name(void *self, void *) { return Note(slot, self), BoolAnswer(); }
#define VOID_FAKE(Name, slot)                                                                                          \
    void __fastcall Name(void *self, void *) { Note(slot, self); }
BOOL_FAKE(ForwardsPrimitivesFake, 104)
BOOL_FAKE(GetCastsShadowFake, 106)
BOOL_FAKE(Slot107Fake, 107)
BOOL_FAKE(HasSlotFlag1AFake, 123)
BOOL_FAKE(NotifiesWorldOnUnplaceFake, 138)
BOOL_FAKE(Slot144Fake, 144)
BOOL_FAKE(IsAvailableFake, 188)
BOOL_FAKE(HasTree6Fake, 192)
VOID_FAKE(NotifyEvent9Fake, 207)
VOID_FAKE(EndPlacementChangeFake, 216)
VOID_FAKE(UnplaceModelFake, 321)
VOID_FAKE(RemoveCompanionObjectFake, 354)
#undef BOOL_FAKE
#undef VOID_FAKE

// A placement change starts from the object's current position.
void __fastcall BeginPlacementChangeFake(void *self, void *) { Note(215, self, SubjectX(self), SubjectY(self)); }
void __fastcall SetFacingFake(void *self, void *, int32_t *facing, uint32_t flag) { Note(170, self, *facing, flag); }
void __fastcall SetAvailablePlacementFake(void *self, void *, uint32_t force) { Note(193, self, force); }
void __fastcall SetFixedPositionFake(void *self, void *, const int32_t *fixed, uint32_t level, uint32_t flag)
{
    Note(197, self, fixed[0], fixed[1], level, flag);
}
uint32_t __fastcall NotifyObjectEventFake(void *self, void *, uint32_t kind, uint32_t subject, void *args, uint32_t a3,
                                          uint32_t a4)
{
    Note(238, self, kind, subject, Rel(args), a3, a4, SubjectData5(self)); // the event's handlers read the flags
    return NextRandom();
}
void __fastcall SetModelFacingFake(void *self, void *, int32_t *facing, uint32_t flag) { Note(318, self, *facing, flag); }
void __fastcall MoveModelToFake(void *self, void *, float *point, float height, uint32_t flag)
{
    Note(319, self, Rel(point), FloatBits(height), flag);
}
void __fastcall PutModelInContainerSlotFake(void *self, void *, void *container, int32_t slot, uint32_t flag)
{
    Note(320, self, Rel(container), slot, flag);
}
uint32_t __fastcall GetModelFacingFake(void *self, void *, int32_t *out)
{
    Note(323, self);
    *out = static_cast<int32_t>(NextRandom() % 20) - 6;
    return BoolAnswer();
}

// ---- Other fakes ----

int32_t __fastcall DeltaYFake(void *self, void *, uint32_t direction)
{
    Note(4030, self, direction);
    return static_cast<int32_t>(NextRandom() % 3) - 1;
}
int32_t __fastcall DeltaXFake(void *self, void *, uint32_t direction)
{
    Note(4031, self, direction);
    return static_cast<int32_t>(NextRandom() % 3) - 1;
}

void NoteTile(uint32_t slot, const void *self, const nTSWorld::WorldTile *tile)
{
    Note(slot, self, tile->x, tile->y, tile->level);
}

void __fastcall SetFloorVisibilityFake(void *self, void *, uint8_t visible, const nTSWorld::WorldTile *tile)
{
    NoteTile(3020, self, tile);
    Note(3020, self, visible, static_cast<uint8_t>(tile->segments));
}
void __fastcall AddObjectRectsFake(void *self, void *, int32_t id, const void *rects, int32_t level)
{
    Note(3021, self, id, Rel(rects), level);
}
void __fastcall AddObjectAtFake(void *self, void *, int32_t id, const float *point)
{
    Note(3022, self, id, Word(point), Word(point, 1), Word(point, 2));
}
void __fastcall RemoveObjectFake(void *self, void *, int32_t id) { Note(3023, self, id); }
void __fastcall RemoveObjectAtFake(void *self, void *, int32_t id, const float *point)
{
    Note(3025, self, id, Word(point), Word(point, 1), Word(point, 2));
}
void __fastcall SetObjectVertexFake(void *self, void *, int32_t id, const float *vertex)
{
    Note(3026, self, id, Word(vertex), Word(vertex, 1), Word(vertex, 2));
}
void __fastcall RemoveObjectVertexFake(void *self, void *, int32_t id, const float *vertex)
{
    Note(3027, self, id, Word(vertex), Word(vertex, 1), Word(vertex, 2));
}
void *__fastcall GetPartitionsFake(void *self, void *)
{
    Note(3039, self);
    return tsworld::gWorld->At(kPartitions);
}
int32_t __fastcall CountObjectsFake(void *self, void *, const nTSWorld::WorldTile *tile)
{
    NoteTile(3065, self, tile);
    const uint32_t answer = NextRandom();
    return (answer >> 8) % 9 == 0 ? -1 : static_cast<int32_t>((answer >> 12) % 4);
}
uint32_t __fastcall IsInsideFake(void *self, void *, const nTSWorld::WorldTile *tile)
{
    NoteTile(3071, self, tile);
    const uint32_t answer = NextRandom();
    return (answer & 0xffffff00u) | ((answer >> 8) % 5 ? 1u : 0u);
}
uint32_t __fastcall GetRoomAtPositionFake(void *self, void *, const float *position, int32_t kind, uint32_t exact)
{
    Note(4080, self, Word(position), Word(position, 1), Word(position, 2), kind, exact & 0xffu);
    return static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(NextRandom() % 7 - 1)));
}
void *__fastcall GetScoresFake(void *self, void *)
{
    Note(5020, self);
    return (NextRandom() >> 8) % 4 ? tsworld::gWorld->At(kScores) : nullptr;
}
int32_t __fastcall GetRoomIdFake(void *self, void *, int16_t room, const float *position)
{
    Note(6009, self, room, Word(position), Word(position, 1), Word(position, 2));
    return static_cast<int32_t>(NextRandom());
}
uint32_t __fastcall GetOccupantIdFake(void *self, void *)
{
    Note(7004, self);
    return static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(NextRandom() % 3 ? 0 : NextRandom())));
}
void __fastcall SetOccupantIdFake(void *self, void *, int16_t id) { Note(7008, self, id); }

struct Setup {
    Setup()
    {
        Set(gObjVt, 1, &AddRefFake);
        Set(gObjVt, 2, &ReleaseFake);
        Set(gObjVt, 13, &GetAttributeFake);
        Set(gObjVt, 14, &SetAttributeFake);
        Set(gObjVt, 25, &TestFlagsFake);
        Set(gObjVt, 33, &GetFixedPositionFake);
        Set(gObjVt, 36, &GetCategoryFake);
        Set(gObjVt, 37, &SetLevelFake);
        Set(gObjVt, 38, &SetOwnerFake);
        Set(gObjVt, 42, &GetDefinitionKeyFake);
        Set(gObjVt, 43, &GetFacingNotchFake);
        Set(gObjVt, 47, &GetObjectIdFake);
        Set(gObjVt, 65, &GetFootprintRectsFake);
        Set(gObjVt, 66, &GetSlotCountFake);
        Set(gObjVt, 68, &GetSlotFake);
        Set(gObjVt, 69, &GetSlotObjectFake);
        Set(gObjVt, 71, &GetLinkedObjectFake);
        Set(gObjVt, 72, &HasLinkedObjectFake);
        Set(gObjVt, 73, &GetContainerIdFake);
        Set(gObjVt, 74, &GetContainerSlotFake);
        Set(gObjVt, 93, &GetEntryTreeIdFake);
        Set(gObjVt, 101, &GetTileBytesFake);
        Set(gObjVt, 104, &ForwardsPrimitivesFake);
        Set(gObjVt, 106, &GetCastsShadowFake);
        Set(gObjVt, 107, &Slot107Fake);
        Set(gObjVt, 123, &HasSlotFlag1AFake);
        Set(gObjVt, 138, &NotifiesWorldOnUnplaceFake);
        Set(gObjVt, 144, &Slot144Fake);
        Set(gObjVt, 170, &SetFacingFake);
        Set(gObjVt, 188, &IsAvailableFake);
        Set(gObjVt, 192, &HasTree6Fake);
        Set(gObjVt, 193, &SetAvailablePlacementFake);
        Set(gObjVt, 197, &SetFixedPositionFake);
        Set(gObjVt, 207, &NotifyEvent9Fake);
        Set(gObjVt, 215, &BeginPlacementChangeFake);
        Set(gObjVt, 216, &EndPlacementChangeFake);
        Set(gObjVt, 238, &NotifyObjectEventFake);
        Set(gObjVt, 318, &SetModelFacingFake);
        Set(gObjVt, 319, &MoveModelToFake);
        Set(gObjVt, 320, &PutModelInContainerSlotFake);
        Set(gObjVt, 321, &UnplaceModelFake);
        Set(gObjVt, 323, &GetModelFacingFake);
        Set(gObjVt, 354, &RemoveCompanionObjectFake);
        Set(gServiceVt, 30, &DeltaYFake);
        Set(gServiceVt, 31, &DeltaXFake);
        Set(gWorldDbVt, 20, &SetFloorVisibilityFake);
        Set(gWorldDbVt, 21, &AddObjectRectsFake);
        Set(gWorldDbVt, 22, &AddObjectAtFake);
        Set(gWorldDbVt, 23, &RemoveObjectFake);
        Set(gWorldDbVt, 25, &RemoveObjectAtFake);
        Set(gWorldDbVt, 26, &SetObjectVertexFake);
        Set(gWorldDbVt, 27, &RemoveObjectVertexFake);
        Set(gWorldDbVt, 39, &GetPartitionsFake);
        Set(gWorldDbVt, 65, &CountObjectsFake);
        Set(gWorldDbVt, 71, &IsInsideFake);
        Set(gWorldDbVt, 95, &GetWallHeightFake);
        Set(gPartitionsVt, 80, &GetRoomAtPositionFake);
        Set(gGlobalsVt, 20, &GetScoresFake);
        Set(gScoresVt, 9, &GetRoomIdFake);
        Set(gSlotVt, 4, &GetOccupantIdFake);
        Set(gSlotVt, 8, &SetOccupantIdFake);
    }
} const gSetup;

// ---- Stand-ins for the world queries (both sides) ----

int ChainIndex(const void *object)
{
    const int index = IndexOf(object);
    for (size_t i = 0; i < gCase.chain.size(); ++i)
        if (gCase.chain[i] == index) return static_cast<int>(i);
    return -1;
}

ifaces::cTSObject *__cdecl FirstObjectOnTileStandIn(const nTSWorld::WorldTile *tile, int32_t footprints)
{
    NoteTile(9001, nullptr, tile);
    Note(9001, nullptr, footprints);
    return static_cast<ifaces::cTSObject *>(gCase.chain.empty() ? nullptr : ObjectPointer(gCase.chain[0]));
}
ifaces::cTSObject *__cdecl ObjectOnTileAfterStandIn(const nTSWorld::WorldTile *tile, ifaces::cTSObject *object,
                                                    int32_t footprints)
{
    NoteTile(9002, object, tile);
    Note(9002, nullptr, footprints);
    const int at = ChainIndex(object);
    if (at < 0 || at + 1 >= static_cast<int>(gCase.chain.size())) return nullptr;
    return static_cast<ifaces::cTSObject *>(ObjectPointer(gCase.chain[at + 1]));
}
ifaces::cTSObject *__cdecl ObjectOnTileBeforeStandIn(const nTSWorld::WorldTile *tile, ifaces::cTSObject *object,
                                                     int32_t footprints)
{
    NoteTile(9003, object, tile);
    Note(9003, nullptr, footprints);
    const int at = ChainIndex(object);
    if (at <= 0) return nullptr;
    return static_cast<ifaces::cTSObject *>(ObjectPointer(gCase.chain[at - 1]));
}
void *__cdecl TileObjectStandIn(int32_t index, const nTSWorld::WorldTile *tile, int32_t footprints)
{
    NoteTile(9004, nullptr, tile);
    Note(9004, nullptr, index, footprints);
    const uint32_t answer = NextRandom();
    return (answer >> 8) % 5 ? ObjectPointer(static_cast<int>((answer >> 12) % kObjectCount)) : nullptr;
}
bool __cdecl IsLevelBelowDeckFoundationStandIn(const worldmath::TileQuadrant *tile)
{
    Note(9005, nullptr, tile->x, tile->y, tile->level, tile->quadrant);
    return (NextRandom() >> 8) % 2 != 0;
}
uint32_t __cdecl PartitionMaskRotatedStandIn(const nTSWorld::WorldTile *tile, uint32_t rotation)
{
    NoteTile(9006, nullptr, tile);
    Note(9006, nullptr, rotation);
    return NextRandom();
}

// ---- Messages and allocation ----

int gBlocks = 0;

struct FakeServer final : cIGZMessageServer2 {
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool MessageSend(cIGZMessage2 *message) override
    {
        const auto *const standard = static_cast<const cRZMessage2Standard *>(message);
        Note(17003, this, standard->mType, standard->mRefCount, standard->mFlags);
        for (int i = 0; i < 4; ++i) {
            const uint32_t word = standard->mData[i];
            // The moved message's second word and the container message's fourth point at a position.
            const bool point = (standard->mType == 0xac2a8525 && i == 1) || (standard->mType == 0xcc2a8530 && i == 3);
            if (point) {
                const void *const at = reinterpret_cast<const void *>(static_cast<uintptr_t>(word));
                Note(17003, nullptr, Word(at), Word(at, 1), Word(at, 2));
            } else {
                Note(17003, nullptr, tsworld::RelWord(word));
            }
        }
        return true;
    }
    bool MessagePost(cIGZMessage2 *, bool) override { return Note(17004, this), true; }
    bool AddNotification(cIGZMessageTarget2 *, uint32_t) override { return true; }
    bool RemoveNotification(cIGZMessageTarget2 *, uint32_t) override { return true; }
    int32_t GeneralMessagePostToTarget(cIGZMessage2 *, cIGZMessageTarget2 *) override { return 1; }
    int32_t CancelGeneralMessagePostsToTarget(cIGZMessageTarget2 *) override { return 0; }
    bool OnTick(uint32_t) override { return true; }
    uint32_t GetMessageQueueSize() override { return 0; }
    void SetAlwaysClearQueueOnTick(bool) override {}
    uint32_t RefCount() override { return 1; }
    bool CreateMessage(uint32_t, uint32_t, void **) override { return false; }
};

void *__cdecl MessageMalloc(uint32_t size)
{
    ++gBlocks;
    return std::malloc(size);
}
void __cdecl MessageFree(void *block)
{
    --gBlocks;
    std::free(block);
}
void *__cdecl GameNew(size_t size)
{
    ++gBlocks;
    return ::operator new(size);
}
void __cdecl GameDelete(void *block)
{
    if (block) --gBlocks;
    ::operator delete(block);
}

// The allocator service the image's counted-pointer vectors use (FreeThroughAllocatorService 0x197100's static: cache
// 0x10c95d4, guard 0x10c95d8), counted with the memory functions: our side takes the same blocks through RZMemory.
uint32_t __fastcall ServiceNop(void *, void *) { return 0; }
void *__fastcall ServiceAlloc(void *, void *, uint32_t n) { return MessageMalloc(n ? n : 1); }
void __fastcall ServiceFree(void *, void *, void *p) { MessageFree(p); }
void *gAllocatorVt[5] = {reinterpret_cast<void *>(&ServiceNop), reinterpret_cast<void *>(&ServiceNop),
                         reinterpret_cast<void *>(&ServiceNop), reinterpret_cast<void *>(&ServiceAlloc),
                         reinterpret_cast<void *>(&ServiceFree)};
void *gAllocatorObject = gAllocatorVt;

struct AllocatorServiceFake {
    void **cache;
    int32_t *guard;
    void *savedCache;
    int32_t savedGuard;
    explicit AllocatorServiceFake(difftest::Context &ctx)
        : cache(ctx.image.At<void *>(0x10c95d4)), guard(ctx.image.At<int32_t>(0x10c95d8)), savedCache(*cache),
          savedGuard(*guard)
    {
        *cache = &gAllocatorObject;
        *guard = INT32_MIN;
    }
    ~AllocatorServiceFake()
    {
        *cache = savedCache;
        *guard = savedGuard;
    }
    AllocatorServiceFake(const AllocatorServiceFake &) = delete;
    AllocatorServiceFake &operator=(const AllocatorServiceFake &) = delete;
};

// One image cell pointed at a world fake for a test's length (restored after).
struct ImageCell {
    void **cell;
    void *saved;
    ImageCell(difftest::Context &ctx, uint32_t rva) : cell(ctx.image.At<void *>(rva)), saved(*cell) {}
    ~ImageCell() { *cell = saved; }
    ImageCell(const ImageCell &) = delete;
    ImageCell &operator=(const ImageCell &) = delete;
};

struct Harness;
Harness *gHarness = nullptr;

struct Harness {
    FakeServer server;
    ImageCell serverCell;
    ImageCell worldDbCell;      // ::GetWorldDB (0x20e0b2)
    ImageCell worldServiceCell; // worldsvc::GetWorldDB / CachedWorldDB (0x212e61)
    ImageCell globalsCell;      // TSGlobals (0x20ddfb)
    shape::StandIn mallocs{0x1be3b0, &RZMemory::Malloc, &MessageMalloc};
    shape::StandIn frees{0x1be3a1, &RZMemory::Free, &MessageFree};
    AllocatorServiceFake allocatorService;
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&GameDelete)};
    shape::StandIn first{0x7deff0, &worldobjects::FirstObjectOnTile, &FirstObjectOnTileStandIn};
    shape::StandIn after{0x7e33d0, &worldobjects::ObjectOnTileAfter, &ObjectOnTileAfterStandIn};
    shape::StandIn before{0x7e3e50, &worldobjects::ObjectOnTileBefore, &ObjectOnTileBeforeStandIn};
    shape::StandIn tileObject{0x7e3690, &worldobjects::TileObject, &TileObjectStandIn};
    shape::StandIn deck{0x7e0430, &worldheights::IsLevelBelowDeckFoundation, &IsLevelBelowDeckFoundationStandIn};
    shape::StandIn mask{0x7e5810, &worldheights::PartitionMaskRotated, &PartitionMaskRotatedStandIn};
    explicit Harness(difftest::Context &ctx)
        : serverCell(ctx, 0x10f519c), worldDbCell(ctx, 0x10cc298), worldServiceCell(ctx, 0x10cc45c),
          globalsCell(ctx, 0x10cc288), allocatorService(ctx)
    {
        *serverCell.cell = &server;
        gHarness = this;
    }
    ~Harness() { gHarness = nullptr; }
};

// ---- Building ----

float RandomFloat(std::mt19937 &r, float scale) { return static_cast<float>(static_cast<int32_t>(r() % 2001) - 1000) * scale; }

void Build(World &w, uint32_t seed)
{
    std::mt19937 r = tsworld::Randomize(w, seed);
    gCase = CaseState{};
    gCase.salt = r();

    w.Put<void *>(0, gObjVt);
    w.Link(kServiceC, kService);
    w.Put<void *>(kService, gServiceVt);
    w.Put<void *>(kWorldDb, gWorldDbVt);
    w.Put<void *>(kPartitions, gPartitionsVt);
    w.Put<void *>(kGlobals, gGlobalsVt);
    w.Put<void *>(kScores, gScoresVt);
    for (int i = 1; i < kObjectCount; ++i) w.Put<void *>(ObjectAt(i), gObjVt);
    for (int i = 0; i < kSlotCount; ++i) w.Put<void *>(kSlots + 0x10 * static_cast<size_t>(i), gSlotVt);

    // The object's own fields: finite heights, a facing notch, flag words with their tested bits either way.
    w.Put<float>(kExtentBottom, RandomFloat(r, 1.0f / 256));
    w.Put<float>(kExtentTop, RandomFloat(r, 1.0f / 256));
    w.Put<float>(kHeightOffset, RandomFloat(r, 1.0f / 64));
    w.Put<uint16_t>(kData + 2, static_cast<uint16_t>(r() % 5 ? r() % 8 : r()));
    w.Put<uint32_t>(kLevel, r() % 6);
    w.Put<uint16_t>(kCompanion, static_cast<uint16_t>(r() % 2 ? 0 : r()));

    // The forest: each object after the first held in a free slot of a lower one, or parentless.
    for (int i = 0; i < kObjectCount; ++i) {
        ObjectState &state = gCase.objects[i];
        state.slotCount = static_cast<int>(r() % (kMaxSlots + 1));
        state.category = static_cast<int16_t>(r() % 7 ? static_cast<int32_t>(r() % 6) - 1 : static_cast<int32_t>(r()));
        state.id = static_cast<uint16_t>(r() % 4 ? r() % 300 : r());
        for (uint8_t &b : state.tile) b = static_cast<uint8_t>(r() % 5 ? r() % 64 : r());
        for (int s = 0; s < kMaxSlots; ++s) gCase.slotFakes[i][s] = r() % 4 ? static_cast<int>(r() % kSlotCount) : -1;
        if (i == 0 || r() % 3 == 0) continue;
        const int holder = static_cast<int>(r() % static_cast<uint32_t>(i));
        ObjectState &parent = gCase.objects[holder];
        for (int s = 0; s < parent.slotCount; ++s) {
            if (parent.slots[s] >= 0 || r() % 3 == 0) continue;
            parent.slots[s] = i;
            state.parent = holder;
            state.slotInParent = s;
            break;
        }
    }
    // The tile's chain: some parentless objects, in a random order.
    for (int i = 0; i < kObjectCount; ++i)
        if (gCase.objects[i].parent < 0 && r() % 3) gCase.chain.push_back(i);
    for (size_t i = gCase.chain.size(); i > 1; --i) std::swap(gCase.chain[i - 1], gCase.chain[r() % i]);
    gCase.mainContainer = r() % 3 ? static_cast<int>(1 + r() % (kObjectCount - 1)) : -1;
    gCase.mainContainerSlot = static_cast<int16_t>(r() % 4 ? r() % 4 : r());

    // Positions: tiles and fractions within, on small lots.
    for (int i = 0; i < kObjectCount; ++i)
        for (int k = 0; k < 2; ++k) w.Put<uint32_t>(kFixed + 8 * i + 4 * k, (r() % 64) << 16 | (r() & 0xffff));
    w.Put<float>(kPoint, static_cast<float>(r() % 4096) / 64.0f);
    w.Put<float>(kPoint + 4, static_cast<float>(r() % 4096) / 64.0f);
    w.Put<int32_t>(kPoint + 8, static_cast<int32_t>(r() % 5));
    w.Put<int32_t>(kFacingArg, static_cast<int32_t>(r() % 6 ? r() % 8 : r()));
    for (int k = 0; k < 2; ++k) w.Put<uint32_t>(kFixedArg + 4 * k, (r() % 64) << 16 | (r() & 0xffff));

    *gHarness->worldDbCell.cell = w.At(kWorldDb);
    *gHarness->worldServiceCell.cell = w.At(kWorldDb);
    *gHarness->globalsCell.cell = r() % 5 ? w.At(kGlobals) : nullptr;
    gRandom = r();
}

uint32_t gPick = 0; // the case's argument choices

void BuildWithPick(World &w, uint32_t seed)
{
    Build(w, seed);
    std::mt19937 r(seed + 1010);
    gPick = r();
}

// Runs `call` and returns the blocks left allocated (0 when everything taken was given back).
template <typename Call> uint32_t Counted(Call call)
{
    gBlocks = 0;
    call();
    return static_cast<uint32_t>(gBlocks);
}

} // namespace

// 0x546360: UpdateNeighbourFacingFlags (cdecl; SetFacing / SetPosition / RemoveFromContainerSlot's tile refresh).
DIFF_TEST(TSObject_UpdateNeighbourFacingFlags, 0x546360)
{
    using Fn = void(__cdecl *)(ifaces::SimServiceC *, int32_t, int32_t, int32_t);
    Harness harness(ctx);
    const Fn original = ctx.Original<Fn>(0x546360);
    const Fn ours = &cTSObject::UpdateNeighbourFacingFlags;
    auto run = [](Fn fn) {
        return [fn](World &w) {
            const int32_t y = static_cast<int32_t>(gPick % 70);
            const int32_t x = static_cast<int32_t>(gPick / 70 % 70);
            const int32_t level = static_cast<int32_t>(gPick / 4900 % 7) - 1;
            return Counted([&] { fn(reinterpret_cast<ifaces::SimServiceC *>(w.At(kService)), y, x, level); });
        };
    };
    tsworld::Compare(ctx, "UpdateNeighbourFacingFlags", 6000, BuildWithPick, run(original), run(ours));
}

// 0x543600: SetFacing, slot 170.
DIFF_TEST(TSObject_SetFacing, 0x543600)
{
    using Fn = void(__thiscall *)(void *, int32_t *, uint32_t);
    Harness harness(ctx);
    const Fn original = ctx.Original<Fn>(0x543600);
    const Fn ours = Ours<Fn>(&cTSObject::SetFacing);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            return Counted([&] { fn(w.data, reinterpret_cast<int32_t *>(w.At(kFacingArg)), gPick % 3); });
        };
    };
    tsworld::Compare(ctx, "SetFacing", 5000, BuildWithPick, run(original), run(ours));
}

// 0x5457f0: SetPosition, slot 171 (RemoveFromContainerSlot and UpdateNeighbourFacingFlags run inside it).
DIFF_TEST(TSObject_SetPosition, 0x5457f0)
{
    using Fn = void(__thiscall *)(void *, void *, float, uint32_t);
    Harness harness(ctx);
    const Fn original = ctx.Original<Fn>(0x5457f0);
    const Fn ours = Ours<Fn>(&cTSObject::SetPosition);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            const float height = static_cast<float>(gPick % 801) / 32.0f - 5.0f;
            return Counted([&] { fn(w.data, w.At(kPoint), height, gPick >> 16 & 3); });
        };
    };
    tsworld::Compare(ctx, "SetPosition", 5000, BuildWithPick, run(original), run(ours));
}

// 0x5454d0: SetHeightOffset, slot 172.
DIFF_TEST(TSObject_SetHeightOffset, 0x5454d0)
{
    using Fn = void(__thiscall *)(void *, float);
    Harness harness(ctx);
    const Fn original = ctx.Original<Fn>(0x5454d0);
    const Fn ours = Ours<Fn>(&cTSObject::SetHeightOffset);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            const float height = static_cast<float>(static_cast<int32_t>(gPick % 1601) - 800) / 32.0f;
            fn(w.data, height);
            return 0u;
        };
    };
    tsworld::Compare(ctx, "SetHeightOffset", 4000, BuildWithPick, run(original), run(ours));
}

// 0x5438e0: PutInContainerSlot, slot 174 (RemoveFromContainerSlot runs inside it).
DIFF_TEST(TSObject_PutInContainerSlot, 0x5438e0)
{
    using Fn = void(__thiscall *)(void *, void *, int32_t, uint32_t);
    Harness harness(ctx);
    const Fn original = ctx.Original<Fn>(0x5438e0);
    const Fn ours = Ours<Fn>(&cTSObject::PutInContainerSlot);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            void *const container = w.At(ObjectAt(static_cast<int>(1 + gPick % (kObjectCount - 1))));
            const int32_t slot = gPick / 16 % 5 ? static_cast<int32_t>(gPick / 64 % 4) : static_cast<int32_t>(gPick);
            return Counted([&] { fn(w.data, container, slot, gPick >> 20 & 3); });
        };
    };
    tsworld::Compare(ctx, "PutInContainerSlot", 5000, BuildWithPick, run(original), run(ours));
}

// 0x544a00: RemoveFromContainerSlot, slot 175.
DIFF_TEST(TSObject_RemoveFromContainerSlot, 0x544a00)
{
    using Fn = void(__thiscall *)(void *, uint32_t, uint32_t);
    Harness harness(ctx);
    const Fn original = ctx.Original<Fn>(0x544a00);
    const Fn ours = Ours<Fn>(&cTSObject::RemoveFromContainerSlot);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            static constexpr uint32_t kArgs[] = {0, 1, 0x100, 2};
            return Counted([&] { fn(w.data, kArgs[gPick % 4], kArgs[gPick / 4 % 4]); });
        };
    };
    tsworld::Compare(ctx, "RemoveFromContainerSlot", 6000, BuildWithPick, run(original), run(ours));
}

// 0x5466a0: SetAvailablePlacement, slot 193.
DIFF_TEST(TSObject_SetAvailablePlacement, 0x5466a0)
{
    using Fn = void(__thiscall *)(void *, uint32_t);
    Harness harness(ctx);
    const Fn original = ctx.Original<Fn>(0x5466a0);
    const Fn ours = Ours<Fn>(&cTSObject::SetAvailablePlacement);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            static constexpr uint32_t kArgs[] = {0, 1, 0x100, 0x80000000u};
            fn(w.data, kArgs[gPick % 4]);
            return 0u;
        };
    };
    tsworld::Compare(ctx, "SetAvailablePlacement", 5000, BuildWithPick, run(original), run(ours));
}

// 0x5456d0: SetFixedPosition, slot 197.
DIFF_TEST(TSObject_SetFixedPosition, 0x5456d0)
{
    using Fn = void(__thiscall *)(void *, int32_t *, uint32_t, uint32_t);
    Harness harness(ctx);
    const Fn original = ctx.Original<Fn>(0x5456d0);
    const Fn ours = Ours<Fn>(&cTSObject::SetFixedPosition);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            const uint32_t level = gPick % 5 ? gPick % 6 : gPick;
            fn(w.data, reinterpret_cast<int32_t *>(w.At(kFixedArg)), level, gPick >> 24 & 1);
            return 0u;
        };
    };
    tsworld::Compare(ctx, "SetFixedPosition", 4000, BuildWithPick, run(original), run(ours));
}
