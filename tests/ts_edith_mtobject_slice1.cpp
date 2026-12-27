// Differential tests for cEdithMTObject (lane 261222u): its cTSObject overrides, its cIEdithMTObject face, the three
// face thunks and the three group helpers (src/ts/cEdithMTObjectSlice1.cpp). Each side calls the original or the hook
// row's replacement on the same freshly built group of parts. Every virtual call lands in a logging fake; the own
// cTSObject bodies and the helpers a function calls directly are stood in for on both sides. Compared: the call log
// (slot, part, arguments), the result and every part's bytes.
// fakes: cIEdithMTObject, cITSObject, cITSObjectDefinition, cITSObjectSelector, cIGZIStream, cIGZOStream, cIWorldDB
//
// Narrowing (docs/verification.md):
//   - 0x5488b0: the words an older stream does not hold are uninitialised in the original (0x548954..0x548961); only
//     the words the version holds are compared on the face's setters. A non-zero lead id names a live object
//     (0x548987 does not check).
//   - 0x547a70: the original calls GetHost through the word at the neighbour face + 0x2f0 (0x547bc4) and its own
//     face's GetHost (0x547bd3), and drops both (the merge behind them never runs); ours calls neither, so GetHost is
//     not logged there.
//   - 0x546f10, 0x547400, 0x549250: a part's face, object and world database are non-null (unchecked in the original).
#include "code_patch.h"
#include "difftest.h"
#include "hooked_table.h"
#include "shape.h"
#include "vt_pairs.h"

#include "rz/StaticGetters.h"
#include "ts/cEdithMTObject.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

TS2_OWNED_STATIC(void *, 10cc298);

namespace {

constexpr uint32_t kFace = 0x2f0;
constexpr uint32_t kExtraFace = 0x5e0; // face + 0x2f0, which 0x547a70 calls through
constexpr uint32_t kStride = 0x700;
constexpr int kParts = 4;

alignas(16) uint8_t gMemory[kParts * kStride];

uint8_t *Part(int i) { return gMemory + i * kStride; }
uint8_t *Face(int i) { return Part(i) + kFace; }
int Index(const void *p) { return static_cast<int>((static_cast<const uint8_t *>(p) - gMemory) / kStride); }
// The multi-tile face as the fakes read and seed it: the cEdithMTObject fields from +0x2f0.
struct FaceFields {
    uint32_t table, host, next, tile[3], alt[3];
};
FaceFields &Fields(void *face) { return *static_cast<FaceFields *>(face); }
// A whole fake part: the globals pointer and the face.
struct PartFields {
    uint8_t head[0x40];
    uint32_t globals;
    uint8_t body[0x2f0 - 0x44];
    FaceFields face;
};
static_assert(sizeof(PartFields) == 0x314);
PartFields &FieldsOfPart(void *part) { return *static_cast<PartFields *>(part); }
// A pointer as a log word: parts and faces by index, so a wrong one shows as itself.
uint32_t Id(const void *p)
{
    if (!p) return 0;
    const auto *b = static_cast<const uint8_t *>(p);
    if (b >= gMemory && b < gMemory + sizeof(gMemory))
        return 0x1000u + Index(p) * 0x1000u + static_cast<uint32_t>((b - gMemory) % kStride);
    return 0xffffffffu;
}

using Log = std::vector<uint32_t>;
Log *gLog = nullptr;
bool gLogGetHost = true;

template <class... W> void Note(W... words)
{
    difftest::NotCounted nc;
    if (gLog) (gLog->push_back(static_cast<uint32_t>(words)), ...);
}

// ---- the drawn state of one case ----

struct PartState {
    uint16_t attribute[2]; // attribute 1 and any other
    uint16_t objectId;
    int32_t fixed[2];
    int16_t category;
    uint16_t placementFlags;
    int32_t attribute29Or69;
    bool attributeF, forwards, available, shares, query, inside, component;
    int selector;
    int16_t field[2]; // definition words 8 / 0x1f
    int32_t wideField;
    uint32_t treeEntry;
    int32_t subHigh, subLow, level38;
    int16_t subIndexWord;
    float key[3];
    float height;
    uint32_t footprint;
};
struct State {
    uint32_t seed;
    PartState part[kParts];
    int32_t stream[8];
    int16_t leadId;
    uint32_t version, error;
    uint32_t results; // answers of the stood-in bodies
    int count;        // objects per tile
} gState;

// ---- primary slots ----

PartState &S(const void *p) { return gState.part[Index(p)]; }

bool __fastcall QueryInterface(void *self, void *, uint32_t iid, void **out)
{
    Note(0x100, Id(self), iid);
    if (iid == cEdithMTObject::kIidEdithMTObjectFace) *out = Face(Index(self));
    else if (iid == cEdithMTObject::kIidEdithMTObject) *out = Part(Index(self));
    else return false;
    return true;
}
uint32_t __fastcall AddRef(void *self, void *) { Note(0x101, Id(self)); return 2; }
uint32_t __fastcall Release(void *self, void *) { Note(0x102, Id(self)); return 1; }

struct Component {
    void *const *vt;
    int part;
} gComponents[kParts];
bool __fastcall QueryComponent(Component *self, void *, uint32_t id, uint32_t iid, void **out)
{
    Note(0x205, self->part, id, iid, out ? 1u : 0u);
    return gState.part[self->part].component;
}
void *gComponentVt[8]{};

void *__fastcall GetEdithObject(void *self, void *) { Note(7, Id(self)); return &gComponents[Index(self)]; }
uint16_t __fastcall GetAttribute(void *self, void *, uint32_t index)
{
    Note(13, Id(self), index);
    return S(self).attribute[index == 1 ? 0 : 1];
}
void __fastcall SetAttribute(void *self, void *, uint32_t index, uint32_t value) { Note(14, Id(self), index, value); }
int32_t *__fastcall GetFixedPosition(void *self, void *) { Note(33, Id(self)); return S(self).fixed; }
int16_t __fastcall GetCategory(void *self, void *) { Note(36, Id(self)); return S(self).category; }
float *__fastcall GetDefinitionKey(void *self, void *, float *out)
{
    Note(42, Id(self));
    std::memcpy(out, S(self).key, sizeof(S(self).key));
    return out;
}
float __fastcall GetStandingHeight(void *self, void *) { Note(44, Id(self)); return S(self).height; }
uint16_t __fastcall GetObjectId(void *self, void *) { Note(47, Id(self)); return S(self).objectId; }

struct Selector {
    void *const *vt;
    int index;
} gSelectors[4], gMasters[4];
struct Definition {
    void *const *vt;
    int part;
} gDefinitions[kParts];
void *gSelectorVt[30]{}, *gDefinitionVt[20]{};
void *__fastcall GetObjectInfo(void *self, void *) { Note(61, Id(self)); return &gSelectors[S(self).selector]; }
void *__fastcall GetMaster(Selector *self, void *) { Note(0x327, self->index); return &gMasters[self->index]; }
void *__fastcall GetDefinition(Selector *self, void *) { Note(0x304, self->index); return &gDefinitions[self->index]; }
int32_t __fastcall GetField(Definition *self, void *, uint32_t index)
{
    Note(0x403, self->part, index);
    const PartState &s = gState.part[self->part];
    return index == 0x38 ? s.level38 : s.wideField;
}
int32_t __fastcall GetWordField(Definition *self, void *, uint32_t index)
{
    Note(0x405, self->part, index);
    const PartState &s = gState.part[self->part];
    if (index == 0x12) return static_cast<int32_t>(0x55550000u | static_cast<uint16_t>(s.subIndexWord));
    return static_cast<int32_t>(0x77770000u | static_cast<uint16_t>(s.field[index == 8 ? 0 : 1]));
}
void __fastcall GetMultiTileSubIndex(Definition *self, void *, int32_t *high, int32_t *low)
{
    Note(0x40a, self->part);
    *high = gState.part[self->part].subHigh;
    *low = gState.part[self->part].subLow;
}
void *__fastcall GetAttributeTable(void *self, void *) { Note(64, Id(self)); return &gDefinitions[Index(self)]; }
uint32_t __fastcall GetEntryTreeId(void *self, void *, uint32_t entry) { Note(93, Id(self), entry); return S(self).treeEntry; }
uint8_t __fastcall ForwardsPrimitives(void *self, void *) { Note(104, Id(self)); return S(self).forwards; }
int32_t __fastcall GetAttribute29Or69(void *self, void *) { Note(111, Id(self)); return S(self).attribute29Or69; }
bool __fastcall HasAttributeF(void *self, void *) { Note(133, Id(self)); return S(self).attributeF; }
uint16_t __fastcall GetPlacementFlags(void *self, void *) { Note(153, Id(self)); return S(self).placementFlags; }
void __fastcall SetPosition(void *self, void *, const uint32_t *position, float height, uint32_t flags)
{
    uint32_t h;
    std::memcpy(&h, &height, 4);
    Note(171, Id(self), position[0], position[1], position[2], h, flags);
}
bool __fastcall SharesGroupWith(void *self, void *, void *other)
{
    Note(176, Id(self), Id(other));
    return other && S(other).shares;
}
uint8_t __fastcall SlotFootprint(void *self, void *, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f)
{
    Note(182, Id(self), a, b, c, d, e, f);
    return static_cast<uint8_t>(S(self).footprint);
}
uint32_t __fastcall SlotRects(void *self, void *, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e)
{
    Note(183, Id(self), a, b, c, d, e);
    return S(self).footprint;
}
uint8_t __fastcall IsAvailable(void *self, void *) { Note(188, Id(self)); return S(self).available; }
void __fastcall LoadOrQueueModel(void *self, void *) { Note(199, Id(self)); }
void __fastcall NotifyRouting(void *self, void *) { Note(207, Id(self)); }
void __fastcall NotifyTransform(void *self, void *) { Note(208, Id(self)); }
void __fastcall BeginChange(void *self, void *) { Note(215, Id(self)); }
void __fastcall EndChange(void *self, void *) { Note(216, Id(self)); }
uint8_t __fastcall NotifyObjectEvent(void *self, void *, uint32_t kind, uint32_t subject, uint16_t *args, uint32_t flag,
                                     uint32_t keepTemps)
{
    Note(238, Id(self), kind, subject, flag, keepTemps & 0xff);
    if (args) Note(args[0], args[1], args[2], args[3]);
    return 1;
}
void __fastcall SetLeadHost(void *self, void *, void *lead)
{
    Note(359, Id(self), Id(lead));
    FieldsOfPart(self).face.host = shape::P(lead);
}
void __fastcall SetNextHost(void *self, void *, void *next)
{
    Note(360, Id(self), Id(next));
    FieldsOfPart(self).face.next = shape::P(next);
}

// ---- face slots (this is the face) ----

bool __fastcall FaceQuery(void *face, void *, uint32_t iid, void **out)
{
    Note(0x500, Id(face), iid);
    if (iid != cEdithMTObject::kIidEdithMTObject) return false;
    *out = Part(Index(face));
    return true;
}
uint32_t __fastcall FaceAddRef(void *face, void *) { Note(0x501, Id(face)); return 2; }
uint32_t __fastcall FaceRelease(void *face, void *) { Note(0x502, Id(face)); return 1; }
void *__fastcall FaceHost(void *face, void *)
{
    if (gLogGetHost) Note(0x506, Id(face));
    const uint32_t host = Fields(face).host;
    return host ? reinterpret_cast<void *>(host) : face;
}
void *__fastcall FaceNext(void *face, void *) { Note(0x507, Id(face)); return reinterpret_cast<void *>(Fields(face).next); }
void __fastcall FaceTile(void *face, void *, int32_t *y, int32_t *x, int32_t *level)
{
    Note(0x508, Id(face));
    const FaceFields &f = Fields(face);
    *y = f.tile[0], *x = f.tile[1], *level = f.tile[2];
}
void __fastcall FaceAlt(void *face, void *, int32_t *y, int32_t *x, int32_t *level)
{
    Note(0x509, Id(face));
    const FaceFields &f = Fields(face);
    *y = f.alt[0], *x = f.alt[1], *level = f.alt[2];
}
void *__fastcall FaceObject(void *face, void *) { Note(0x50b, Id(face)); return Part(Index(face)); }
void *__fastcall FacePart(void *face, void *) { Note(0x50c, Id(face)); return Part(Index(face)); }
void __fastcall FaceUpdateAlt(void *face, void *) { Note(0x50e, Id(face)); }
bool __fastcall FaceHasTree(void *face, void *) { Note(0x50f, Id(face)); return (gState.results & 1) != 0; }
void __fastcall FaceAttach(void *face, void *) { Note(0x510, Id(face)); }
void __fastcall FaceLeave(void *face, void *) { Note(0x511, Id(face)); }
void __fastcall FaceJoin(void *face, void *, void *lead, uint32_t append) { Note(0x512, Id(face), Id(lead), append & 0xff); }
void __fastcall FaceSetTile(void *face, void *, int32_t y, int32_t x, int32_t level)
{
    if (gState.version >= 0x28) Note(0x513, Id(face), y, x, level);
    else Note(0x513, Id(face));
}
void __fastcall FaceSetAlt(void *face, void *, int32_t y, int32_t x, int32_t level)
{
    if (gState.version >= 0x3a) Note(0x514, Id(face), y, x, level);
    else Note(0x514, Id(face), y, x);
}

void *gPrimaryVt[364]{};
void *gFaceVt[21]{};

template <class F> void Slot(void **vt, unsigned slot, F function) { vt[slot] = reinterpret_cast<void *>(function); }

void BuildTables()
{
    Slot(gPrimaryVt, 0, &QueryInterface);
    Slot(gPrimaryVt, 1, &AddRef);
    Slot(gPrimaryVt, 2, &Release);
    Slot(gPrimaryVt, 7, &GetEdithObject);
    Slot(gPrimaryVt, 13, &GetAttribute);
    Slot(gPrimaryVt, 14, &SetAttribute);
    Slot(gPrimaryVt, 33, &GetFixedPosition);
    Slot(gPrimaryVt, 36, &GetCategory);
    Slot(gPrimaryVt, 42, &GetDefinitionKey);
    Slot(gPrimaryVt, 44, &GetStandingHeight);
    Slot(gPrimaryVt, 47, &GetObjectId);
    Slot(gPrimaryVt, 61, &GetObjectInfo);
    Slot(gPrimaryVt, 64, &GetAttributeTable);
    Slot(gPrimaryVt, 93, &GetEntryTreeId);
    Slot(gPrimaryVt, 104, &ForwardsPrimitives);
    Slot(gPrimaryVt, 111, &GetAttribute29Or69);
    Slot(gPrimaryVt, 133, &HasAttributeF);
    Slot(gPrimaryVt, 153, &GetPlacementFlags);
    Slot(gPrimaryVt, 171, &SetPosition);
    Slot(gPrimaryVt, 176, &SharesGroupWith);
    Slot(gPrimaryVt, 182, &SlotFootprint);
    Slot(gPrimaryVt, 183, &SlotRects);
    Slot(gPrimaryVt, 188, &IsAvailable);
    Slot(gPrimaryVt, 199, &LoadOrQueueModel);
    Slot(gPrimaryVt, 207, &NotifyRouting);
    Slot(gPrimaryVt, 208, &NotifyTransform);
    Slot(gPrimaryVt, 215, &BeginChange);
    Slot(gPrimaryVt, 216, &EndChange);
    Slot(gPrimaryVt, 238, &NotifyObjectEvent);
    Slot(gPrimaryVt, 359, &SetLeadHost);
    Slot(gPrimaryVt, 360, &SetNextHost);
    Slot(gFaceVt, 0, &FaceQuery);
    Slot(gFaceVt, 1, &FaceAddRef);
    Slot(gFaceVt, 2, &FaceRelease);
    Slot(gFaceVt, 6, &FaceHost);
    Slot(gFaceVt, 7, &FaceNext);
    Slot(gFaceVt, 8, &FaceTile);
    Slot(gFaceVt, 9, &FaceAlt);
    Slot(gFaceVt, 11, &FaceObject);
    Slot(gFaceVt, 12, &FacePart);
    Slot(gFaceVt, 14, &FaceUpdateAlt);
    Slot(gFaceVt, 15, &FaceHasTree);
    Slot(gFaceVt, 16, &FaceAttach);
    Slot(gFaceVt, 17, &FaceLeave);
    Slot(gFaceVt, 18, &FaceJoin);
    Slot(gFaceVt, 19, &FaceSetTile);
    Slot(gFaceVt, 20, &FaceSetAlt);
    Slot(gComponentVt, 5, &QueryComponent);
    Slot(gSelectorVt, 4, &GetDefinition);
    Slot(gSelectorVt, 27, &GetMaster);
    Slot(gDefinitionVt, 3, &GetField);
    Slot(gDefinitionVt, 5, &GetWordField);
    Slot(gDefinitionVt, 10, &GetMultiTileSubIndex);
}

// ---- streams, globals and the world database ----

struct Object {
    void *const *vt;
};
void *gStreamVt[24]{}, *gVariantVt[100]{}, *gGlobalsVt[40]{}, *gTableVt[40]{}, *gDbVt[80]{};
Object gStream{gStreamVt}, gVariant{gVariantVt}, gGlobals{gGlobalsVt}, gTable{gTableVt}, gDb{gDbVt};
int gStreamAt = 0;

bool __fastcall Get16(Object *, void *, int16_t *out)
{
    Note(0x606);
    *out = gState.leadId;
    return true;
}
bool __fastcall Get32(Object *, void *, int32_t *out)
{
    Note(0x608);
    *out = gState.stream[gStreamAt++ & 7];
    return true;
}
uint32_t __fastcall Set16(Object *, void *, uint32_t value) { Note(0x616, value & 0xffff); return 1; }
uint32_t __fastcall Set32(Object *, void *, uint32_t value) { Note(0x618, value); return 1; }
uint32_t __fastcall GetError(Object *, void *) { Note(0x612); return gState.error; }
void *__fastcall GetOwner(Object *, void *) { Note(0x620); return &gVariant; }
uint32_t *__fastcall AsUint32Ref(Object *, void *) { Note(0x678); return &gState.version; }
void *__fastcall GetObjectTable(Object *, void *) { Note(0x626); return &gTable; }
void *__fastcall FindObject(Object *, void *, int32_t id)
{
    Note(0x629, id);
    return Part(static_cast<uint32_t>(id) % kParts);
}
int32_t __fastcall CountObjects(Object *, void *, const int32_t *tile)
{
    Note(0x665, tile[0], tile[1], tile[2]);
    return gState.count;
}
bool __fastcall IsInside(Object *, void *, const int32_t *tile)
{
    Note(0x671, tile[0], tile[1], tile[2]);
    return S(Part((tile[0] + tile[1]) & (kParts - 1))).inside;
}
void *__cdecl TileObject(int32_t index, const int32_t *tile, int32_t footprints)
{
    Note(0x690, index, tile[0], tile[1], tile[2], footprints);
    const uint32_t pick = static_cast<uint32_t>(tile[0] * 7 + tile[1] * 3 + index + gState.seed) % (kParts + 1);
    return pick < kParts ? Part(pick) : nullptr;
}

// ---- the own cTSObject bodies and the helpers ----

bool __fastcall StandWrite(void *self, void *, void *stream)
{
    Note(0x703, Id(self), stream == &gStream);
    return true;
}
bool __fastcall StandRead(void *self, void *, void *stream)
{
    Note(0x704, Id(self), stream == &gStream);
    return true;
}
bool Result(const void *self, int shift) { return ((gState.results >> (shift + Index(self))) & 1) != 0; }
// al only is defined by these bodies; the rest of eax is junk.
uint32_t Al(const void *self, int shift) { return 0x5a5a5a00u | (Result(self, shift) ? 1u : 0u); }
uint32_t __fastcall StandAnimation(void *self, void *) { Note(0x779, Id(self)); return Al(self, 1); }
uint32_t __fastcall StandBlocked(void *self, void *) { Note(0x77c, Id(self)); return Al(self, 1); }
uint32_t __fastcall StandSeat(void *self, void *) { Note(0x77d, Id(self)); return Al(self, 1); }
uint32_t __fastcall StandQuad(void *self, void *) { Note(0x77f, Id(self)); return Al(self, 5); }
void __fastcall StandFacing(void *self, void *, void *facing, uint32_t flag)
{
    Note(0x7aa, Id(self), shape::P(facing), flag);
}
void __fastcall StandPosition(void *self, void *, const uint32_t *position, float height, uint32_t flags)
{
    uint32_t h;
    std::memcpy(&h, &height, 4);
    Note(0x7ab, Id(self), position[0], position[1], position[2], h, flags);
}
void __fastcall StandPut(void *self, void *, void *container, int32_t slot, uint32_t flag)
{
    Note(0x7ae, Id(self), shape::P(container), slot, flag);
}
void __fastcall StandRemove(void *self, void *, uint32_t unplace, uint32_t partOnly)
{
    Note(0x7af, Id(self), unplace & 0xff, partOnly & 0xff);
}
void __fastcall StandFacingNotify(void *self, void *, uint32_t facing) { Note(0x7b1, Id(self), facing); }
void __fastcall StandNote(void *self, void *, uint32_t position, float value)
{
    uint32_t v;
    std::memcpy(&v, &value, 4);
    Note(0x7b2, Id(self), position, v);
}
uint8_t __fastcall StandFootprint(void *self, void *, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e,
                                  uint32_t f)
{
    Note(0x7b6, Id(self), a, b, c, d, e, f);
    return static_cast<uint8_t>(gState.results);
}
uint32_t __fastcall StandRects(void *self, void *, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e)
{
    Note(0x7b7, Id(self), a, b, c, d, e);
    return gState.results;
}
void __fastcall StandInitialize(void *self, void *, uint32_t argument) { Note(0x7c6, Id(self), argument); }
void __fastcall StandLeave(void *self, void *) { Note(0x7d0, Id(self)); }
void __fastcall StandGroup(void *self, void *) { Note(0x7d1, Id(self)); }
void __fastcall StandAdjacency(void *self, void *) { Note(0x7d2, Id(self)); }

// Every own body and helper the functions under test call directly, except `keep` (the helper being tested).
struct Stands {
    std::vector<shape::StandIn *> list;
    template <class M> void Body(uint32_t rva, M member, void *stand)
    {
        list.push_back(new shape::StandIn(rva, shape::VirtualMemberCode(member, vtpair::OurTable(cTSObject::kVTablePrimary)), stand));
    }
    explicit Stands(uint32_t keep)
    {
        Body(0x53ebf0, &cTSObject::Write, reinterpret_cast<void *>(&StandWrite));
        Body(0x53b0b0, &cTSObject::Read, reinterpret_cast<void *>(&StandRead));
        Body(0x533c20, &cTSObject::HasActiveAnimationState, reinterpret_cast<void *>(&StandAnimation));
        Body(0x533bd0, &cTSObject::IsSlotBlocked1B, reinterpret_cast<void *>(&StandBlocked));
        Body(0x531250, &cTSObject::IsMultiSlotSeat, reinterpret_cast<void *>(&StandSeat));
        Body(0x53dc00, &cTSObject::HasPlacementQuadFlags, reinterpret_cast<void *>(&StandQuad));
        Body(0x543600, &cTSObject::SetFacing, reinterpret_cast<void *>(&StandFacing));
        Body(0x5457f0, &cTSObject::SetPosition, reinterpret_cast<void *>(&StandPosition));
        Body(0x5438e0, &cTSObject::PutInContainerSlot, reinterpret_cast<void *>(&StandPut));
        Body(0x544a00, &cTSObject::RemoveFromContainerSlot, reinterpret_cast<void *>(&StandRemove));
        Body(0x546810, &cTSObject::SetFacingAndNotify, reinterpret_cast<void *>(&StandFacingNotify));
        Body(0x546890, &cTSObject::NoteWorldPosition, reinterpret_cast<void *>(&StandNote));
        Body(0x540560, &cTSObject::GetSpatialFootprint, reinterpret_cast<void *>(&StandFootprint));
        Body(0x5406f0, &cTSObject::GetTileFootprintRects, reinterpret_cast<void *>(&StandRects));
        Body(0x5342d0, &cTSObject::InitializeObject, reinterpret_cast<void *>(&StandInitialize));
        if (keep != 0x548ad0)
            list.push_back(new shape::StandIn(0x548ad0, &cEdithMTObject::LeaveGroup, &StandLeave));
        if (keep != 0x549580)
            list.push_back(new shape::StandIn(0x549580, &cEdithMTObject::UpdateGroupAdjacency, &StandGroup));
        if (keep != 0x549620)
            list.push_back(new shape::StandIn(0x549620, &cEdithMTObject::UpdateAdjacency, &StandAdjacency));
        list.push_back(new shape::StandIn(0x7e3690, &worldobjects::TileObject, &TileObject));
    }
    ~Stands()
    {
        while (!list.empty()) delete list.back(), list.pop_back();
    }
};

// ---- building a case ----

int32_t Small(std::mt19937 &rng) { return static_cast<int32_t>(rng() % 7) - 3; }
bool Coin(std::mt19937 &rng) { return (rng() >> 9) & 1; }

struct Case {
    int self = 0;
    int count = 1; // parts in the group: 0 .. count - 1 in chain order, 0 the lead
    uint32_t arg[6]{};
    float real[3]{};
    uint32_t position[3]{};
};

// Draws the state and builds the parts. `join`: the part under test is not in the group yet.
Case Build(uint32_t seed, bool join)
{
    std::mt19937 rng(seed * 2654435761u + 17);
    Case c;
    gState = State{};
    gState.seed = seed;
    gState.results = rng();
    gState.count = static_cast<int>(rng() % 3);
    gState.leadId = Coin(rng) ? 0 : static_cast<int16_t>(rng() % 0x200 - 0x100);
    static const uint32_t kVersions[] = {0, 0x27, 0x28, 0x29, 0x39, 0x3a, 0x3b, 0x80000000u};
    gState.version = kVersions[rng() % 8];
    gState.error = Coin(rng) ? 0 : (rng() % 3 ? 1 : 0x100);
    for (int32_t &word : gState.stream) word = static_cast<int32_t>(rng());

    std::memset(gMemory, 0, sizeof(gMemory));
    c.count = 1 + static_cast<int>(rng() % (join ? kParts - 1 : kParts));
    c.self = join ? (rng() % 4 == 0 ? static_cast<int>(rng() % c.count) : c.count) : static_cast<int>(rng() % c.count);
    const bool anyAttributeF = Coin(rng);
    for (int i = 0; i < kParts; ++i) {
        PartState &s = gState.part[i];
        s.attribute[0] = static_cast<uint16_t>(rng() % 3 ? (rng() % 4) * 2 : rng());
        s.attribute[1] = static_cast<uint16_t>(rng());
        s.objectId = static_cast<uint16_t>(rng());
        s.fixed[0] = static_cast<int32_t>((rng() % 40 + 2) << 16 | (rng() & 0xffff));
        s.fixed[1] = static_cast<int32_t>((rng() % 40 + 2) << 16 | (rng() & 0xffff));
        s.category = static_cast<int16_t>(1 + rng() % 4);
        s.placementFlags = static_cast<uint16_t>(rng() % 3 ? (rng() & 0xffa0) : rng());
        s.attribute29Or69 = static_cast<int32_t>(rng() % 41) - 20;
        s.attributeF = anyAttributeF && rng() % 3 == 0;
        s.forwards = rng() % 4 != 0;
        s.available = rng() % 4 != 0;
        s.shares = Coin(rng);
        s.inside = rng() % 4 != 0;
        s.component = rng() % 3 == 0;
        s.selector = static_cast<int>(rng() % 2);
        const int16_t master = static_cast<int16_t>(rng() % 3 ? 1 + rng() % 3 : static_cast<uint32_t>(Small(rng)));
        s.field[0] = master;
        s.field[1] = static_cast<int16_t>(rng() % 3 ? -master : master);
        s.wideField = rng() % 3 ? -master : Small(rng);
        s.treeEntry = rng() % 3 == 0 ? 0x10000u * (rng() & 1) : rng();
        s.subHigh = Small(rng), s.subLow = Small(rng), s.level38 = Small(rng);
        s.subIndexWord = static_cast<int16_t>(rng());
        for (float &k : s.key) k = static_cast<float>(rng() % 100) / 4.0f;
        s.height = static_cast<float>(rng() % 100) / 8.0f;
        s.footprint = rng();

        uint8_t *const part = Part(i);
        shape::VTableAt(part, 0) = gPrimaryVt;
        shape::VTableAt(part, kFace) = gFaceVt;
        shape::VTableAt(part, kExtraFace) = gFaceVt;
        PartFields &fields = FieldsOfPart(part);
        fields.globals = shape::P(&gGlobals);
        fields.face.tile[0] = Small(rng), fields.face.tile[1] = Small(rng), fields.face.tile[2] = Small(rng);
        fields.face.alt[0] = Small(rng), fields.face.alt[1] = Small(rng), fields.face.alt[2] = Small(rng);
        gComponents[i] = {gComponentVt, i};
        gDefinitions[i] = {gDefinitionVt, i};
    }
    for (int i = 0; i < 4; ++i) gSelectors[i] = {gSelectorVt, i}, gMasters[i] = {gSelectorVt, i};
    for (int i = 0; i < c.count; ++i) {
        FieldsOfPart(Part(i)).face.host = i ? shape::P(Face(0)) : 0;
        FieldsOfPart(Part(i)).face.next = i + 1 < c.count ? shape::P(Face(i + 1)) : 0;
    }
    for (uint32_t &a : c.arg) a = rng();
    for (float &r : c.real) r = static_cast<float>(rng() % 200) / 8.0f;
    c.position[0] = shape::P(nullptr);
    float at[2] = {static_cast<float>(rng() % 160) / 4.0f + 4.0f, static_cast<float>(rng() % 160) / 4.0f + 4.0f};
    std::memcpy(c.position, at, sizeof(at));
    c.position[2] = 1 + rng() % 4;
    gStreamAt = 0;
    return c;
}

struct Side {
    Log log;
    uint32_t result = 0;
    std::vector<uint8_t> memory;
};

// Runs `call(function, case)` over `cases` seeds with the original and with the hook row's replacement.
template <class Fn, class Call>
void Compare(difftest::Context &ctx, uint32_t rva, Call call, bool join = false, uint32_t cases = 600)
{
    const HookSpec *const row = hookedtable::HookAt(rva);
    if (!row) return ctx.Fail("0x%x is not hooked", rva);
    BuildTables();
    Slot(gStreamVt, 18, &GetError);
    Slot(gStreamVt, 20, &GetOwner);
    Slot(gVariantVt, 78, &AsUint32Ref);
    Slot(gGlobalsVt, 26, &GetObjectTable);
    Slot(gTableVt, 29, &FindObject);
    Slot(gDbVt, 65, &CountObjects);
    Slot(gDbVt, 71, &IsInside);
    void *const savedDb = ts2_rva_10cc45c, *const savedOther = ts2_rva_10cc298;
    ts2_rva_10cc45c = ts2_rva_10cc298 = &gDb;
    {
        Stands stands(rva);
        for (uint32_t seed = 0; seed < cases; ++seed, ++ctx.cases) {
            Side sides[2];
            for (int side = 0; side < 2; ++side) {
                const Case c = Build(seed, join);
                const Fn function = side ? reinterpret_cast<Fn>(row->replacement) : ctx.Original<Fn>(rva);
                gLog = &sides[side].log;
                sides[side].result = call(function, c);
                gLog = nullptr;
                sides[side].memory.assign(gMemory, gMemory + sizeof(gMemory));
            }
            const Log &a = sides[0].log, &b = sides[1].log;
            if (a != b) {
                size_t at = 0;
                while (at < a.size() && at < b.size() && a[at] == b[at]) ++at;
                ctx.Fail("0x%x seed %u: log differs at %u of %u/%u: %x %x %x vs %x %x %x", rva, seed, unsigned(at),
                         unsigned(a.size()), unsigned(b.size()), at < a.size() ? a[at] : 0,
                         at + 1 < a.size() ? a[at + 1] : 0, at + 2 < a.size() ? a[at + 2] : 0, at < b.size() ? b[at] : 0,
                         at + 1 < b.size() ? b[at + 1] : 0, at + 2 < b.size() ? b[at + 2] : 0);
            }
            if (sides[0].result != sides[1].result)
                ctx.Fail("0x%x seed %u: result %x vs %x", rva, seed, sides[0].result, sides[1].result);
            if (sides[0].memory != sides[1].memory) ctx.Fail("0x%x seed %u: parts differ", rva, seed);
            if (!ctx.failures.empty()) break;
        }
    }
    ts2_rva_10cc45c = savedDb;
    ts2_rva_10cc298 = savedOther;
}

void *Self(const Case &c) { return Part(c.self); }
void *SelfFace(const Case &c) { return Face(c.self); }

using NoArgs = uint32_t(__thiscall *)(void *);
using OneArg = uint32_t(__thiscall *)(void *, uint32_t);
using TwoArgs = uint32_t(__thiscall *)(void *, uint32_t, uint32_t);
using ThreeArgs = uint32_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t);
using Ptr = uint32_t(__thiscall *)(void *, void *);
using VoidNo = void(__thiscall *)(void *);

// The object's virtual slots as this + nothing: a void body, a byte result or a word result.
void Void(difftest::Context &ctx, uint32_t rva, bool face, bool join = false)
{
    Compare<VoidNo>(ctx, rva, [face](VoidNo f, const Case &c) { f(face ? SelfFace(c) : Self(c)); return 0u; }, join);
}
void Byte(difftest::Context &ctx, uint32_t rva, bool face)
{
    Compare<NoArgs>(ctx, rva, [face](NoArgs f, const Case &c) { return f(face ? SelfFace(c) : Self(c)) & 0xff; });
}
void Full(difftest::Context &ctx, uint32_t rva)
{
    Compare<NoArgs>(ctx, rva, [](NoArgs f, const Case &c) { return f(Self(c)); });
}

void WriteTest(difftest::Context &ctx, uint32_t rva, bool face)
{
    Slot(gStreamVt, 6, &Set16);
    Slot(gStreamVt, 8, &Set32);
    Compare<Ptr>(ctx, rva, [face](Ptr f, const Case &c) { return f(face ? SelfFace(c) : Self(c), &gStream) & 0xff; });
}
void ReadTest(difftest::Context &ctx, uint32_t rva, bool face)
{
    Slot(gStreamVt, 6, &Get16);
    Slot(gStreamVt, 8, &Get32);
    Compare<Ptr>(ctx, rva, [face](Ptr f, const Case &c) { return f(face ? SelfFace(c) : Self(c), &gStream) & 0xff; });
}

} // namespace

DIFF_TEST(EdithMTObject_Write, 0x5498d0) { WriteTest(ctx, 0x5498d0, false); }
DIFF_TEST(EdithMTObject_WriteThunk, 0x5499a3) { WriteTest(ctx, 0x5499a3, true); }
DIFF_TEST(EdithMTObject_Read, 0x5488b0) { ReadTest(ctx, 0x5488b0, false); }
DIFF_TEST(EdithMTObject_ReadThunk, 0x5489f8) { ReadTest(ctx, 0x5489f8, true); }
DIFF_TEST(EdithMTObject_GetGZCLSID, 0x547490) { Full(ctx, 0x547490); }
DIFF_TEST(EdithMTObject_GetGZCLSIDThunk, 0x547496)
{
    Compare<NoArgs>(ctx, 0x547496, [](NoArgs f, const Case &c) { return f(SelfFace(c)); });
}

DIFF_TEST(EdithMTObject_QueryModelInterface, 0x546f10)
{
    Compare<ThreeArgs>(ctx, 0x546f10, [](ThreeArgs f, const Case &c) {
        void *out = nullptr;
        return f(Self(c), c.arg[0], c.arg[1], shape::P(&out)) & 0xff;
    });
}
DIFF_TEST(EdithMTObject_GetDefinitionField12, 0x547650) { Full(ctx, 0x547650); }
DIFF_TEST(EdithMTObject_GetLeadTileOffset, 0x547540)
{
    Compare<Ptr>(ctx, 0x547540, [](Ptr f, const Case &c) {
        uint32_t out[4] = {c.arg[0], c.arg[1], c.arg[2], c.arg[3]};
        const uint32_t result = f(Self(c), out);
        Note(out[0], out[1], out[2], out[3]);
        return result == shape::P(out) ? 1u : 0u;
    });
}
DIFF_TEST(EdithMTObject_GetObjectKeyConst, 0x5474b0) { Full(ctx, 0x5474b0); }
DIFF_TEST(EdithMTObject_GetObjectKey, 0x549490) { Full(ctx, 0x549490); }
DIFF_TEST(EdithMTObject_CountParts, 0x547d10) { Full(ctx, 0x547d10); }
DIFF_TEST(EdithMTObject_GetScaledAttribute29Or69, 0x547400) { Full(ctx, 0x547400); }
DIFF_TEST(EdithMTObject_HasActiveAnimationState, 0x5478a0) { Byte(ctx, 0x5478a0, false); }
DIFF_TEST(EdithMTObject_IsSlotBlocked1B, 0x547860) { Byte(ctx, 0x547860, false); }
DIFF_TEST(EdithMTObject_IsMultiSlotSeat, 0x5476c0) { Byte(ctx, 0x5476c0, false); }
DIFF_TEST(EdithMTObject_HasPlacementQuadFlags, 0x549410) { Byte(ctx, 0x549410, false); }

DIFF_TEST(EdithMTObject_SetFacing, 0x547ed0)
{
    Compare<TwoArgs>(ctx, 0x547ed0, [](TwoArgs f, const Case &c) {
        f(Self(c), c.arg[0], c.arg[1]);
        return 0u;
    });
}
DIFF_TEST(EdithMTObject_SetPosition, 0x549250)
{
    using Fn = void(__thiscall *)(void *, const uint32_t *, float, uint32_t);
    Compare<Fn>(ctx, 0x549250, [](Fn f, const Case &c) {
        f(Self(c), c.position, c.real[0], c.arg[0]);
        return 0u;
    });
}
DIFF_TEST(EdithMTObject_PutInContainerSlot, 0x5484b0)
{
    Compare<ThreeArgs>(ctx, 0x5484b0, [](ThreeArgs f, const Case &c) {
        f(Self(c), c.arg[0], c.arg[1], c.arg[2]);
        return 0u;
    });
}
DIFF_TEST(EdithMTObject_RemoveFromContainerSlot, 0x548c40)
{
    Compare<TwoArgs>(ctx, 0x548c40, [](TwoArgs f, const Case &c) {
        // Junk above each flag byte.
        f(Self(c), (c.arg[0] & 0xffffff00u) | (c.arg[2] & 1), (c.arg[1] & 0xffffff00u) | ((c.arg[2] >> 1) & 1));
        return 0u;
    });
}
DIFF_TEST(EdithMTObject_SharesGroupWith, 0x5478e0)
{
    Compare<Ptr>(ctx, 0x5478e0, [](Ptr f, const Case &c) {
        const uint32_t pick = c.arg[0] % (kParts + 1);
        return f(Self(c), pick < kParts ? Part(pick) : nullptr) & 0xff;
    });
}
DIFF_TEST(EdithMTObject_SetFacingAndNotify, 0x549810)
{
    Compare<OneArg>(ctx, 0x549810, [](OneArg f, const Case &c) {
        f(Self(c), c.arg[0]);
        return 0u;
    });
}
DIFF_TEST(EdithMTObject_NoteWorldPosition, 0x549860)
{
    using Fn = void(__thiscall *)(void *, uint32_t, float);
    Compare<Fn>(ctx, 0x549860, [](Fn f, const Case &c) {
        f(Self(c), c.arg[0], c.real[0]);
        return 0u;
    });
}
DIFF_TEST(EdithMTObject_NotifyEvent12, 0x547e70) { Void(ctx, 0x547e70, false); }
DIFF_TEST(EdithMTObject_NotifyEvent50, 0x547e30) { Void(ctx, 0x547e30, false); }
DIFF_TEST(EdithMTObject_GetSpatialFootprint, 0x546f80)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
    Compare<Fn>(ctx, 0x546f80, [](Fn f, const Case &c) {
        return f(Self(c), c.arg[0], c.arg[1], c.arg[2], c.arg[3], c.arg[4], c.arg[5]) & 0xff;
    });
}
DIFF_TEST(EdithMTObject_GetTileFootprintRects, 0x546ff0)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
    Compare<Fn>(ctx, 0x546ff0, [](Fn f, const Case &c) {
        return f(Self(c), c.arg[0], c.arg[1], c.arg[2], c.arg[3], c.arg[4]) & 0xff;
    });
}
DIFF_TEST(EdithMTObject_InitializeObject, 0x547d40)
{
    Compare<OneArg>(ctx, 0x547d40, [](OneArg f, const Case &c) {
        f(Self(c), c.arg[0]);
        return 0u;
    });
}

// ---- the face ----

namespace {
void GetterTest(difftest::Context &ctx, uint32_t rva)
{
    Compare<ThreeArgs>(ctx, rva, [](ThreeArgs f, const Case &c) {
        uint32_t out[3] = {c.arg[0], c.arg[1], c.arg[2]};
        f(SelfFace(c), shape::P(&out[0]), shape::P(&out[1]), shape::P(&out[2]));
        Note(out[0], out[1], out[2]);
        return 0u;
    });
}
void SetterTest(difftest::Context &ctx, uint32_t rva)
{
    Compare<ThreeArgs>(ctx, rva, [](ThreeArgs f, const Case &c) {
        f(SelfFace(c), c.arg[0], c.arg[1], c.arg[2]);
        return 0u;
    });
}
} // namespace

DIFF_TEST(EdithMTObject_GetTilePosition, 0x547610) { GetterTest(ctx, 0x547610); }
DIFF_TEST(EdithMTObject_GetAltTilePosition, 0x547630) { GetterTest(ctx, 0x547630); }
DIFF_TEST(EdithMTObject_SetTilePosition, 0x549210) { SetterTest(ctx, 0x549210); }
DIFF_TEST(EdithMTObject_SetAltTilePosition, 0x549230) { SetterTest(ctx, 0x549230); }
DIFF_TEST(EdithMTObject_SetAttributeOnParts, 0x5491c0)
{
    Compare<TwoArgs>(ctx, 0x5491c0, [](TwoArgs f, const Case &c) {
        f(SelfFace(c), c.arg[0], c.arg[1]);
        return 0u;
    });
}
DIFF_TEST(EdithMTObject_UpdateAltTilePositions, 0x547050) { Void(ctx, 0x547050, true); }
DIFF_TEST(EdithMTObject_HasAdjacencyTree, 0x547840) { Byte(ctx, 0x547840, true); }
DIFF_TEST(EdithMTObject_AttachToNeighbours, 0x547a70)
{
    gLogGetHost = false;
    Void(ctx, 0x547a70, true);
    gLogGetHost = true;
}
DIFF_TEST(EdithMTObject_LeaveGroupAndRefreshAdjacency, 0x548a10) { Void(ctx, 0x548a10, true); }
DIFF_TEST(EdithMTObject_JoinGroup, 0x546d60)
{
    Compare<TwoArgs>(
        ctx, 0x546d60,
        [](TwoArgs f, const Case &c) {
            void *lead = Face(0);
            if (c.arg[0] % 5 == 0) lead = nullptr;
            // Junk above the flag byte.
            f(SelfFace(c), shape::P(lead), (c.arg[1] & 0xffffff00u) | (c.arg[2] & 1));
            return 0u;
        },
        true, 1500);
}

// ---- the helpers ----

DIFF_TEST(EdithMTObject_LeaveGroup, 0x548ad0) { Void(ctx, 0x548ad0, false); }
DIFF_TEST(EdithMTObject_UpdateGroupAdjacency, 0x549580) { Void(ctx, 0x549580, false); }
DIFF_TEST(EdithMTObject_UpdateAdjacency, 0x549620) { Void(ctx, 0x549620, false); }
