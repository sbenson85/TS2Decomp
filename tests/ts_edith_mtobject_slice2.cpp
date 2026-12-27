// Differential tests for the rest of cEdithMTObject (lane 261222zc): the constructor, the deleting destructor and the
// primary slots from 201 up (src/ts/cEdithMTObjectSlice2.cpp). Each slot runs the original, the hook row's
// replacement and our compiler's vtable slot (the slot the game's vtable holds the RVA in, so a slot-order mistake in
// the four slots past cITSObject's shows) on the same freshly built group of parts. Every virtual call lands in a
// logging fake; the cTSObject bodies a function calls directly are stood in for on all sides. Compared: the call log
// (slot, part, arguments), the result and every part's bytes.
// fakes: cIEdithMTObject, cITSObject, cEdithObject, cIEdithObject, cITSObjectDefinition, cITSObjectSelector, cIObject
//
// Narrowing (docs/verification.md):
//   - 0x548ce0: each part's selector and definition (part loop 0x548eb6..0x548f04) and the object's own selector
//     re-read (0x548e22..0x548e43; first read null-checked at 0x548db5..0x548dfc) are non-null; the master and its
//     definition may be null.
//   - 0x547470: GetDefaultRoomWeight calls through selector, master, and definition unchecked (0x547478..0x54748c),
//     so all three are non-null.
//   - 0x547220: only al of the null-lead answer is defined (0x54723c).
//   - bool arguments are compared by their low byte; 0x548070's second run passes `skipOwnTree` with only its low byte
//     defined (0x5480d9 stores one byte), and cTSObject reads only that byte.
//   - 0x546cc0: the destroyed object's vtable words are not compared (the base destructor, stood in for, would
//     overwrite them).
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "hooked_table.h"
#include "shape.h"
#include "vt_pairs.h"

#include "ts/cEdithMTObject.h"
#include "ts/cTSObjectSelector.h"

#include <climits>
#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <vector>

extern "C" const uint8_t ts2_cEdithMTObject_vftable;
extern "C" const uint8_t ts2_cEdithMTObject_treesim_vftable;
extern "C" const uint8_t ts2_cEdithMTObject_unknown_vftable;
extern "C" const uint8_t ts2_cEdithMTObject_edith_vftable;
extern "C" const uint8_t ts2_cEdithMTObject_face_vftable;
#pragma comment(linker, "/alternatename:_ts2_cEdithMTObject_vftable=??_7cEdithMTObject@@6BcITSObject@@@")
#pragma comment(linker, "/alternatename:_ts2_cEdithMTObject_treesim_vftable=??_7cEdithMTObject@@6BcITSTreeSim@@@")
#pragma comment(linker, "/alternatename:_ts2_cEdithMTObject_unknown_vftable=??_7cEdithMTObject@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cEdithMTObject_edith_vftable=??_7cEdithMTObject@@6BcEdithObject@@@")
#pragma comment(linker, "/alternatename:_ts2_cEdithMTObject_face_vftable=??_7cEdithMTObject@@6B@")

// Our base constructor and destructor, to stand in for them.
#pragma comment(linker, "/alternatename:_ts2_cTSObject_ctor=??0cTSObject@@QAE@PAVcITSObjectSelector@@PAVcEdithObjectModule@@@Z")
#pragma comment(linker, "/alternatename:_ts2_cTSObject_dtor=??1cTSObject@@UAE@XZ")
extern "C" void ts2_cTSObject_ctor();
extern "C" void ts2_cTSObject_dtor();

namespace {

const vtpair::Entry kPairs[] = {
    {"cEdithMTObject", cEdithMTObject::kVTablePrimary,
     [] { return static_cast<const void *>(&ts2_cEdithMTObject_vftable); }},
    {"cEdithMTObject@cITSTreeSim", cEdithMTObject::kVTableTreeSim,
     [] { return static_cast<const void *>(&ts2_cEdithMTObject_treesim_vftable); }},
    {"cEdithMTObject@cRZUnknown", cEdithMTObject::kVTableUnknown,
     [] { return static_cast<const void *>(&ts2_cEdithMTObject_unknown_vftable); }},
    {"cEdithMTObject@cIEdithObject", cEdithMTObject::kVTableEdith,
     [] { return static_cast<const void *>(&ts2_cEdithMTObject_edith_vftable); }},
    {"cEdithMTObject@cIEdithMTObject", cEdithMTObject::kVTableFace,
     [] { return static_cast<const void *>(&ts2_cEdithMTObject_face_vftable); }},
};
REGISTER_VT_PAIRS(kPairs);

constexpr uint32_t kFace = 0x2f0;
constexpr uint32_t kTreeFace = 4;
constexpr uint32_t kNesting = 0x84;
constexpr uint32_t kStride = 0x600;
constexpr int kParts = 4;
constexpr unsigned kPrimarySlots = 363;

alignas(16) uint8_t gMemory[kParts * kStride];

uint8_t *Part(int i) { return gMemory + i * kStride; }
uint8_t *Face(int i) { return Part(i) + kFace; }
int Index(const void *p) { return static_cast<int>((static_cast<const uint8_t *>(p) - gMemory) / kStride); }
struct FaceFields {
    uint32_t table, host, next;
};
FaceFields &Fields(void *face) { return *static_cast<FaceFields *>(face); }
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

template <class... W> void Note(W... words)
{
    difftest::NotCounted nc;
    if (gLog) (gLog->push_back(static_cast<uint32_t>(words)), ...);
}

// ---- the drawn state of one case ----

struct PartState {
    uint16_t objectId;
    int32_t fixed[2];
    uint16_t attribute46;
    int32_t kind;
    bool available, pending, ownPending, nullMain, testFlags, hasInfo, cleanup, component, shouldSkip, shouldSkipTree;
    bool masterNull, masterDefNull, found, collected, written, read, adjacency, routingContainer;
    uint32_t slotCount;
    float offset[3];
    uint16_t partFirst, partSecond, roomWeight, masterFirst, masterSecond;
};
struct State {
    PartState part[kParts];
    bool model, modelOk, noHost; // noHost: slot 6 answers null (tested by the two functions that check it)
    uint32_t junk;
} gState;

PartState &S(const void *p) { return gState.part[Index(p)]; }
// al only is defined by these answers; the rest of eax is junk.
uint32_t Al(bool value) { return 0x5a5a5a00u | (value ? 1u : 0u); }

// ---- primary slots ----

struct Selector {
    void *const *vt;
    int part;
    bool master;
} gSelectors[kParts], gMasters[kParts];
struct Definition {
    void *const *vt;
    int part;
    bool master;
} gDefinitions[kParts], gMasterDefinitions[kParts];
struct EdithFace {
    void *const *vt;
    int part;
} gEdiths[kParts];
void *gSelectorVt[30]{}, *gDefinitionVt[20]{}, *gEdithVt[16]{};

void *__fastcall GetMaster(Selector *self, void *)
{
    Note(0x327, self->part);
    return gState.part[self->part].masterNull ? nullptr : &gMasters[self->part];
}
void *__fastcall GetDefinition(Selector *self, void *)
{
    Note(0x304, self->part, self->master);
    if (!self->master) return &gDefinitions[self->part];
    return gState.part[self->part].masterDefNull ? nullptr : &gMasterDefinitions[self->part];
}
int32_t __fastcall GetWordField(Definition *self, void *, uint32_t index)
{
    Note(0x405, self->part, self->master, index);
    const PartState &s = gState.part[self->part];
    uint16_t value = s.roomWeight;
    if (index == 0x6a) value = self->master ? s.masterFirst : s.partFirst;
    if (index == 0x6b) value = self->master ? s.masterSecond : s.partSecond;
    return static_cast<int32_t>(0x77770000u | value);
}
bool __fastcall QueryComponents(EdithFace *self, void *, uint32_t iid, void **out)
{
    Note(0x206, self->part, iid, out ? 1u : 0u);
    return gState.part[self->part].component;
}
void __fastcall OnResetMain(EdithFace *self, void *) { Note(0x20c, self->part); }
void __fastcall OnResetComplete(EdithFace *self, void *) { Note(0x20d, self->part); }

// ---- the model behind slot 9 ----

struct Model {
    void *const *vt;
    const int32_t *vbtable;
    void *const *baseVt;
} gModel;
const int32_t kModelVbtable[2] = {0, 4};
void *gModelVt[104]{}, *gModelBaseVt[4]{};

uint32_t __fastcall ModelRelease(void *self, void *)
{
    Note(0x802, self == &gModel.baseVt);
    return 1;
}
uint8_t __fastcall WriteState(void *, void *, void *stream)
{
    Note(0x864, stream == reinterpret_cast<void *>(0x57000000));
    return gState.modelOk;
}
uint8_t __fastcall ReadState(void *, void *, void *stream, uint32_t version)
{
    Note(0x865, stream == reinterpret_cast<void *>(0x57000000), version);
    return gState.modelOk;
}
void __fastcall AddSkinTextureKeys(void *, void *, void *sink) { Note(0x866, shape::P(sink)); }

void *__fastcall GetEdithObject(void *self, void *) { Note(7, Id(self)); return &gEdiths[Index(self)]; }
uint8_t __fastcall QueryComponent(void *self, void *, uint32_t id, uint32_t iid, void **out)
{
    Note(9, Id(self), id, iid);
    // Success always comes with the model (the callers call through it unchecked); a failure may leave one behind,
    // which the caller still releases.
    if (!gState.model) return 0;
    *out = &gModel;
    return static_cast<uint8_t>(gState.junk & 1);
}
uint16_t __fastcall GetAttribute(void *self, void *, uint32_t index)
{
    Note(13, Id(self), index);
    return S(self).attribute46;
}
void __fastcall SetAttribute(void *self, void *, uint32_t index, uint32_t value) { Note(14, Id(self), index, value); }
uint8_t __fastcall TestFlags(void *self, void *, uint32_t mask) { Note(25, Id(self), mask); return S(self).testFlags; }
int32_t *__fastcall GetFixedPosition(void *self, void *) { Note(33, Id(self)); return S(self).fixed; }
uint16_t __fastcall GetObjectId(void *self, void *) { Note(47, Id(self)); return S(self).objectId; }
void *__fastcall GetObjectInfo(void *self, void *)
{
    Note(61, Id(self));
    return S(self).hasInfo ? &gSelectors[Index(self)] : nullptr;
}
float *__fastcall GetRoutingSlotOffset(void *self, void *, float *out, uint32_t index, float radius)
{
    uint32_t r;
    std::memcpy(&r, &radius, 4);
    Note(76, Id(self), index, r);
    std::memcpy(out, S(self).offset, sizeof(S(self).offset));
    return out;
}
float *__fastcall GetLeadTileOffset(void *self, void *, float *out)
{
    Note(85, Id(self));
    out[0] = S(self).offset[0], out[1] = S(self).offset[1], out[2] = S(self).offset[2];
    return out;
}
int32_t __fastcall ObjectKind(void *self, void *) { Note(98, Id(self)); return S(self).kind; }
uint8_t __fastcall IsAvailable(void *self, void *) { Note(188, Id(self)); return S(self).available; }
void __fastcall Reset(void *self, void *, uint32_t a, uint32_t b, uint32_t c, uint32_t d) { Note(201, Id(self), a, b, c, d); }
void __fastcall AdvancePhase(void *self, void *, int32_t phase, const void *args) { Note(202, Id(self), phase, shape::P(args)); }
void __fastcall Restart(void *self, void *) { Note(205, Id(self)); }
void __fastcall Set2E8(void *self, void *, uint32_t a) { Note(213, Id(self), a); }
uint32_t __fastcall Get2E8(void *self, void *) { Note(214, Id(self)); return 0x5a5a5a00u | (S(self).objectId & 0xff); }
void __fastcall Begin(void *self, void *) { Note(215, Id(self)); }
void __fastcall End(void *self, void *) { Note(216, Id(self)); }
void __fastcall Unplace(void *self, void *) { Note(217, Id(self)); }
void __fastcall Apply(void *self, void *) { Note(218, Id(self)); }
uint32_t __fastcall Pending(void *self, void *) { Note(219, Id(self)); return Al(S(self).pending); }
bool __fastcall IsRoutingContainer(void *self, void *) { Note(225, Id(self)); return S(self).routingContainer; }
void __fastcall FinishReset(void *self, void *) { Note(233, Id(self)); }
uint8_t __fastcall RunToCompletion(void *self, void *, uint32_t a, uint32_t b, uint32_t c)
{
    Note(236, Id(self), a, b, c);
    return 1;
}
uint8_t __fastcall NotifyObjectEvent(void *self, void *, uint32_t kind, uint32_t subject, uint16_t *args, uint32_t flag,
                                     uint32_t keepTemps)
{
    Note(238, Id(self), kind, subject, flag, keepTemps & 0xff);
    if (args)
        for (int i = 0; i < 8; ++i) Note(args[i]);
    return 1;
}
uint32_t __fastcall SlotCount(void *self, void *) { Note(250, Id(self)); return S(self).slotCount; }
uint8_t __fastcall Collect(void *self, void *, void *ids, uint32_t skip, const char *name, uint32_t d, uint32_t e,
                           uint32_t skipChildren)
{
    Note(284, Id(self), shape::P(ids), skip, shape::P(name), d, e, skipChildren);
    return static_cast<uint8_t>(S(self).collected);
}
void __fastcall SkinKeys(void *self, void *, void *sink) { Note(285, Id(self), shape::P(sink)); }
bool __fastcall WriteModel(void *self, void *, void *stream, uint32_t include)
{
    Note(286, Id(self), shape::P(stream), include & 0xff);
    return S(self).written;
}
bool __fastcall ReadModel(void *self, void *, void *stream, void *map, uint32_t include, int32_t version)
{
    Note(287, Id(self), shape::P(stream), shape::P(map), include & 0xff, version);
    return S(self).read;
}
bool __fastcall Remap(void *self, void *, void *map, uint32_t offset, uint32_t runTree)
{
    Note(288, Id(self), shape::P(map), offset & 0xffff, runTree & 0xff);
    return S(self).read;
}
bool __fastcall ShouldSkip(void *self, void *, uint32_t flag) { Note(337, Id(self), flag); return S(self).shouldSkip; }
// Slot 43 of the face at +4.
uint8_t __fastcall ShouldSkipTree(void *face, void *, uint32_t flag)
{
    Note(43, Id(face), flag);
    return gState.part[Index(face)].shouldSkipTree;
}
void __fastcall SetLead(void *self, void *, void *lead) { Note(359, Id(self), Id(lead)); }
void __fastcall SetNext(void *self, void *, void *next) { Note(360, Id(self), Id(next)); }

// ---- face slots (this is the face) ----

void *__fastcall FaceHost(void *face, void *)
{
    Note(0x506, Id(face));
    if (gState.noHost) return nullptr;
    const uint32_t host = Fields(face).host;
    return host ? reinterpret_cast<void *>(host) : face;
}
void *__fastcall FaceNext(void *face, void *) { Note(0x507, Id(face)); return reinterpret_cast<void *>(Fields(face).next); }
void *__fastcall FaceObject(void *face, void *)
{
    Note(0x50b, Id(face));
    return S(face).nullMain ? nullptr : Part(Index(face));
}
void *__fastcall FacePart(void *face, void *) { Note(0x50c, Id(face)); return Part(Index(face)); }
void __fastcall FaceUpdateAlt(void *face, void *) { Note(0x50e, Id(face)); }
bool __fastcall FaceHasTree(void *face, void *) { Note(0x50f, Id(face)); return S(face).adjacency; }

void *gPrimaryVt[kPrimarySlots]{};
void *gTreeVt[50]{};
void *gFaceVt[21]{};

template <class F> void Slot(void **vt, unsigned slot, F function) { vt[slot] = reinterpret_cast<void *>(function); }

void BuildTables()
{
    Slot(gPrimaryVt, 7, &GetEdithObject);
    Slot(gPrimaryVt, 9, &QueryComponent);
    Slot(gPrimaryVt, 13, &GetAttribute);
    Slot(gPrimaryVt, 14, &SetAttribute);
    Slot(gPrimaryVt, 25, &TestFlags);
    Slot(gPrimaryVt, 33, &GetFixedPosition);
    Slot(gPrimaryVt, 47, &GetObjectId);
    Slot(gPrimaryVt, 61, &GetObjectInfo);
    Slot(gPrimaryVt, 76, &GetRoutingSlotOffset);
    Slot(gPrimaryVt, 85, &GetLeadTileOffset);
    Slot(gPrimaryVt, 98, &ObjectKind);
    Slot(gPrimaryVt, 188, &IsAvailable);
    Slot(gPrimaryVt, 201, &Reset);
    Slot(gPrimaryVt, 202, &AdvancePhase);
    Slot(gPrimaryVt, 205, &Restart);
    Slot(gPrimaryVt, 213, &Set2E8);
    Slot(gPrimaryVt, 214, &Get2E8);
    Slot(gPrimaryVt, 215, &Begin);
    Slot(gPrimaryVt, 216, &End);
    Slot(gPrimaryVt, 217, &Unplace);
    Slot(gPrimaryVt, 218, &Apply);
    Slot(gPrimaryVt, 219, &Pending);
    Slot(gPrimaryVt, 225, &IsRoutingContainer);
    Slot(gPrimaryVt, 233, &FinishReset);
    Slot(gPrimaryVt, 236, &RunToCompletion);
    Slot(gPrimaryVt, 238, &NotifyObjectEvent);
    Slot(gPrimaryVt, 250, &SlotCount);
    Slot(gPrimaryVt, 284, &Collect);
    Slot(gPrimaryVt, 285, &SkinKeys);
    Slot(gPrimaryVt, 286, &WriteModel);
    Slot(gPrimaryVt, 287, &ReadModel);
    Slot(gPrimaryVt, 288, &Remap);
    Slot(gPrimaryVt, 337, &ShouldSkip);
    Slot(gPrimaryVt, 359, &SetLead);
    Slot(gPrimaryVt, 360, &SetNext);
    Slot(gTreeVt, 43, &ShouldSkipTree);
    Slot(gFaceVt, 6, &FaceHost);
    Slot(gFaceVt, 7, &FaceNext);
    Slot(gFaceVt, 11, &FaceObject);
    Slot(gFaceVt, 12, &FacePart);
    Slot(gFaceVt, 14, &FaceUpdateAlt);
    Slot(gFaceVt, 15, &FaceHasTree);
    Slot(gSelectorVt, 4, &GetDefinition);
    Slot(gSelectorVt, 27, &GetMaster);
    Slot(gDefinitionVt, 5, &GetWordField);
    Slot(gEdithVt, 6, &QueryComponents);
    Slot(gEdithVt, 12, &OnResetMain);
    Slot(gEdithVt, 13, &OnResetComplete);
    Slot(gModelBaseVt, 2, &ModelRelease);
    Slot(gModelVt, 100, &WriteState);
    Slot(gModelVt, 101, &ReadState);
    Slot(gModelVt, 102, &AddSkinTextureKeys);
}

// ---- the own cTSObject bodies ----

void __fastcall StandReset(void *self, void *, uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    Note(0x701, Id(self), a, b, c, d);
}
void __fastcall StandAdvance(void *self, void *, int32_t phase, const void *args)
{
    Note(0x702, Id(self), phase, shape::P(args));
}
void __fastcall StandRestart(void *self, void *) { Note(0x705, Id(self)); }
void __fastcall StandSet2E8(void *self, void *, uint32_t a) { Note(0x713, Id(self), a); }
uint32_t __fastcall StandGet2E8(void *self, void *) { Note(0x714, Id(self)); return 0x5a5a5a00u | (S(self).objectId & 0xff); }
uint32_t __fastcall StandPending(void *self, void *) { Note(0x719, Id(self)); return Al(S(self).ownPending); }
void __fastcall StandDirty(void *self, void *) { Note(0x721, Id(self)); }
void __fastcall StandBuilt(void *self, void *, uint32_t built) { Note(0x722, Id(self), built); }
void __fastcall StandObstacles(void *self, void *) { Note(0x723, Id(self)); }
void __fastcall StandGraphic(void *self, void *, uint32_t state) { Note(0x724, Id(self), state); }
bool __fastcall StandContainer(void *self, void *) { Note(0x725, Id(self)); return S(self).routingContainer; }
uint32_t __fastcall StandCleanup(void *self, void *) { Note(0x746, Id(self)); return Al(S(self).cleanup); }
int32_t __fastcall StandPortal(void *self, void *, uint32_t id, uint32_t portal)
{
    Note(0x728, Id(self), id, portal);
    return static_cast<int32_t>(gState.junk);
}
bool __fastcall StandPair(void *self, void *, uint16_t *first, uint16_t *second)
{
    Note(0x729, Id(self), shape::P(first), shape::P(second));
    return S(self).found;
}
void __fastcall StandEvent(void *self, void *, uint32_t event, uint32_t runOwnTree, uint32_t propagate, uint32_t argument)
{
    Note(0x744, Id(self), event, runOwnTree & 0xff, propagate & 0xff, argument);
}
uint8_t __fastcall StandCollect(void *self, void *, void *ids, uint32_t skip, const char *name, uint32_t d, uint32_t e,
                                uint32_t skipChildren)
{
    Note(0x784, Id(self), shape::P(ids), skip & 0xff, shape::P(name), d, e, skipChildren);
    return static_cast<uint8_t>(S(self).collected);
}
bool __fastcall StandWrite(void *self, void *, void *stream, uint32_t include)
{
    Note(0x786, Id(self), shape::P(stream), include & 0xff);
    return S(self).written;
}
bool __fastcall StandRead(void *self, void *, void *stream, void *map, uint32_t include, int32_t version)
{
    Note(0x787, Id(self), shape::P(stream), shape::P(map), include & 0xff, version);
    return S(self).read;
}
bool __fastcall StandRemap(void *self, void *, void *map, uint32_t offset, uint32_t runTree)
{
    Note(0x788, Id(self), shape::P(map), offset & 0xffff, runTree & 0xff);
    return S(self).read;
}
uint32_t __fastcall StandNode(void *self, void *, uint32_t out, uint32_t a2, float a3)
{
    uint32_t radius;
    std::memcpy(&radius, &a3, 4);
    Note(0x7d3, Id(self), a2, radius);
    float *const position = reinterpret_cast<float *>(out);
    position[0] = 10.5f, position[1] = -3.25f, position[2] = 100.0f;
    return 0x1234;
}
uint32_t __fastcall StandNotch(void *self, void *, uint32_t a) { Note(0x7d4, Id(self), a); return gState.junk; }
uint32_t __fastcall StandWall(void *self, void *) { Note(0x7d5, Id(self)); return Al(S(self).found); }
void __fastcall StandRects(void *self, void *) { Note(0x7d6, Id(self)); }
void __fastcall StandLinks(void *self, void *, void *target) { Note(0x7d7, Id(self), Id(target)); }
void __fastcall StandRoutes(void *self, void *) { Note(0x7d8, Id(self)); }
void *__fastcall StandSibling(void *self, void *) { Note(0x7d9, Id(self)); return Part((Index(self) + 1) % kParts); }
uint32_t __fastcall StandFlags(void *self, void *, uint32_t flags) { Note(0x7da, Id(self), flags); return flags; }

struct Stands {
    std::vector<shape::StandIn *> list;
    template <class M> void Body(uint32_t rva, M member, void *stand)
    {
        list.push_back(new shape::StandIn(
            rva, shape::VirtualMemberCode(member, vtpair::OurTable(cTSObject::kVTablePrimary)), stand));
    }
    Stands()
    {
        Body(0x53ccb0, &cTSObject::ResetObjectData, reinterpret_cast<void *>(&StandReset));
        Body(0x53aa80, &cTSObject::AdvancePhase, reinterpret_cast<void *>(&StandAdvance));
        Body(0x53d1a0, &cTSObject::RestartMainTree, reinterpret_cast<void *>(&StandRestart));
        Body(0x53d6e0, &cTSObject::SetUnidentified2E8, reinterpret_cast<void *>(&StandSet2E8));
        Body(0x52df50, &cTSObject::GetUnidentified2E8, reinterpret_cast<void *>(&StandGet2E8));
        Body(0x542fa0, &cTSObject::HasPendingRouteWait, reinterpret_cast<void *>(&StandPending));
        Body(0x543050, &cTSObject::MarkPlacementDirty, reinterpret_cast<void *>(&StandDirty));
        Body(0x5456c0, &cTSObject::SetBaseFootprintBuilt, reinterpret_cast<void *>(&StandBuilt));
        Body(0x546620, &cTSObject::UpdateRoutingObstacles, reinterpret_cast<void *>(&StandObstacles));
        Body(0x5455d0, &cTSObject::SetGraphicState, reinterpret_cast<void *>(&StandGraphic));
        Body(0x5aacf0, &cTSObject::IsRoutingContainer, reinterpret_cast<void *>(&StandContainer));
        Body(0x5aacd0, &cTSObject::HasCleanupTree, reinterpret_cast<void *>(&StandCleanup));
        Body(0x5ae8d0, &cTSObject::GetPortalIndex, reinterpret_cast<void *>(&StandPortal));
        Body(0x5aea00, &cTSObject::RefreshRoutingOwnerPair, reinterpret_cast<void *>(&StandPair));
        Body(0x52df60, &cTSObject::SendObjectEvent, reinterpret_cast<void *>(&StandEvent));
        Body(0x53a290, &cTSObject::CollectSubtreeObjectIds, reinterpret_cast<void *>(&StandCollect));
        Body(0x53a990, &cTSObject::WriteWithModel, reinterpret_cast<void *>(&StandWrite));
        Body(0x53a430, &cTSObject::ReadWithModel, reinterpret_cast<void *>(&StandRead));
        Body(0x53a560, &cTSObject::RemapObjectIds, reinterpret_cast<void *>(&StandRemap));
        Body(0x545f60, &cTSObject::QueryNodePositionInto, reinterpret_cast<void *>(&StandNode));
        Body(0x545cd0, &cTSObject::QueryNodeFacingNotch, reinterpret_cast<void *>(&StandNotch));
        Body(0x5ac9e0, &cTSObject::HasPlacementWallFlags, reinterpret_cast<void *>(&StandWall));
        Body(0x53fbb0, &cTSObject::PlaceFootprintRects, reinterpret_cast<void *>(&StandRects));
        Body(0x5ac9f0, &cTSObject::CollectNamedLinks, reinterpret_cast<void *>(&StandLinks));
        Body(0x5ae3a0, &cTSObject::FindGroupSibling, reinterpret_cast<void *>(&StandSibling));
        Body(0x53d780, &cTSObject::SetLowStateFlags, reinterpret_cast<void *>(&StandFlags));
        list.push_back(new shape::StandIn(0x5aad70, &cTSObject::AddRouteObstaclesImpl, &StandRoutes));
    }
    ~Stands()
    {
        while (!list.empty()) delete list.back(), list.pop_back();
    }
};

// ---- building a case ----

bool Coin(std::mt19937 &rng) { return (rng() >> 9) & 1; }
bool Rarely(std::mt19937 &rng) { return rng() % 4 == 0; }

struct Case {
    int self = 0;
    int count = 1; // parts in the group: 0 .. count - 1 in chain order, 0 the lead
    uint32_t arg[6]{};
};

Case Build(uint32_t seed)
{
    std::mt19937 rng(seed * 2654435761u + 29);
    Case c;
    gState = State{};
    gState.model = !Rarely(rng);
    gState.modelOk = !Rarely(rng);
    gState.junk = rng();
    std::memset(gMemory, 0, sizeof(gMemory));
    c.count = 1 + static_cast<int>(rng() % kParts);
    c.self = static_cast<int>(rng() % c.count);
    if (Coin(rng)) c.self = 0;
    const bool oneHasInfo = !Rarely(rng);
    for (int i = 0; i < kParts; ++i) {
        PartState &s = gState.part[i];
        s.objectId = static_cast<uint16_t>(rng());
        s.fixed[0] = static_cast<int32_t>(rng() % 0x400000) - 0x100000;
        s.fixed[1] = static_cast<int32_t>(rng() % 0x400000) - 0x100000;
        s.attribute46 = static_cast<uint16_t>(Coin(rng) ? 0 : rng() | 0x100);
        static const int32_t kKinds[] = {0, 8, 10, 0xd, 0x11, 0x12};
        s.kind = kKinds[rng() % 6];
        s.available = !Rarely(rng);
        s.pending = Rarely(rng);
        s.ownPending = Rarely(rng);
        s.testFlags = Rarely(rng);
        s.hasInfo = oneHasInfo;
        s.cleanup = rng() % 3 != 0;
        s.component = rng() % 3 == 0;
        s.shouldSkip = rng() % 5 == 0;
        s.shouldSkipTree = rng() % 5 == 0;
        s.masterNull = Rarely(rng);
        s.masterDefNull = Rarely(rng);
        s.found = Coin(rng);
        s.collected = !Rarely(rng);
        s.written = !Rarely(rng);
        s.read = !Rarely(rng);
        s.adjacency = Coin(rng);
        s.routingContainer = Coin(rng);
        s.slotCount = rng() % 4;
        // Few distances, so equal ones happen.
        static const float kOffsets[] = {0.0f, 1.0f, -1.0f, 2.0f, -0.5f};
        for (float &o : s.offset) o = kOffsets[rng() % 5];
        s.partFirst = static_cast<uint16_t>(Coin(rng) ? 0 : rng());
        s.partSecond = static_cast<uint16_t>(Coin(rng) ? 0 : rng());
        s.masterFirst = static_cast<uint16_t>(Coin(rng) ? 0 : rng());
        s.masterSecond = static_cast<uint16_t>(Coin(rng) ? 0 : rng());
        s.roomWeight = static_cast<uint16_t>(rng());

        uint8_t *const part = Part(i);
        shape::VTableAt(part, 0) = gPrimaryVt;
        shape::VTableAt(part, kTreeFace) = gTreeVt;
        shape::VTableAt(part, kFace) = gFaceVt;
        static const int16_t kNestings[] = {-1, 0, 1, 2, 0x7fff};
        const int16_t nesting = kNestings[rng() % 5];
        std::memcpy(part + kNesting, &nesting, 2);
        gSelectors[i] = {gSelectorVt, i, false};
        gMasters[i] = {gSelectorVt, i, true};
        gDefinitions[i] = {gDefinitionVt, i, false};
        gMasterDefinitions[i] = {gDefinitionVt, i, true};
        gEdiths[i] = {gEdithVt, i};
    }
    for (int i = 0; i < c.count; ++i) {
        Fields(Face(i)).host = i ? shape::P(Face(0)) : 0;
        Fields(Face(i)).next = i + 1 < c.count ? shape::P(Face(i + 1)) : 0;
    }
    gModel = {gModelVt, kModelVbtable, gModelBaseVt};
    for (uint32_t &a : c.arg) a = rng();
    return c;
}

struct Side {
    Log log;
    uint32_t result = 0;
    std::vector<uint8_t> memory;
};

// Runs `call(function, case)` over `cases` seeds with the original, the hook row's replacement and our vtable slot.
// `adjust` narrows or widens the drawn state of a case before the call.
template <class Fn, class Call, class Adjust>
void Compare(difftest::Context &ctx, uint32_t rva, Call call, Adjust adjust, uint32_t cases = 1500)
{
    const HookSpec *const row = hookedtable::HookAt(rva);
    if (!row) return ctx.Fail("0x%x is not hooked", rva);
    const unsigned slot = shape::SlotOf(cEdithMTObject::kVTablePrimary, kPrimarySlots, rva);
    if (slot == ~0u) return ctx.Fail("0x%x is in no primary slot", rva);
    void *const ours = vtpair::OurTable(cEdithMTObject::kVTablePrimary)[slot];
    BuildTables();
    Stands stands;
    for (uint32_t seed = 0; seed < cases; ++seed, ++ctx.cases) {
        Side sides[3];
        for (int side = 0; side < 3; ++side) {
            const Case c = Build(seed);
            adjust(c);
            const Fn function = side == 0 ? ctx.Original<Fn>(rva)
                                          : reinterpret_cast<Fn>(side == 1 ? row->replacement : ours);
            gLog = &sides[side].log;
            sides[side].result = call(function, c);
            gLog = nullptr;
            sides[side].memory.assign(gMemory, gMemory + sizeof(gMemory));
        }
        for (int side = 1; side < 3; ++side) {
            const char *const route = side == 1 ? "hook" : "vtable";
            const Log &a = sides[0].log, &b = sides[side].log;
            if (a != b) {
                size_t at = 0;
                while (at < a.size() && at < b.size() && a[at] == b[at]) ++at;
                ctx.Fail("0x%x %s seed %u: log differs at %u of %u/%u: %x %x %x vs %x %x %x", rva, route, seed,
                         unsigned(at), unsigned(a.size()), unsigned(b.size()), at < a.size() ? a[at] : 0,
                         at + 1 < a.size() ? a[at + 1] : 0, at + 2 < a.size() ? a[at + 2] : 0, at < b.size() ? b[at] : 0,
                         at + 1 < b.size() ? b[at + 1] : 0, at + 2 < b.size() ? b[at + 2] : 0);
            }
            if (sides[0].result != sides[side].result)
                ctx.Fail("0x%x %s seed %u: result %x vs %x", rva, route, seed, sides[0].result, sides[side].result);
            if (sides[0].memory != sides[side].memory) ctx.Fail("0x%x %s seed %u: parts differ", rva, route, seed);
        }
        if (!ctx.failures.empty()) break;
    }
}

const auto kAsDrawn = [](const Case &) {};
void *Self(const Case &c) { return Part(c.self); }
void *Opaque(uint32_t value) { return reinterpret_cast<void *>(value); }

using Fn0 = uint32_t(__thiscall *)(void *);
using Fn1 = uint32_t(__thiscall *)(void *, uint32_t);
using Fn2 = uint32_t(__thiscall *)(void *, uint32_t, uint32_t);
using Fn3 = uint32_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t);
using Fn4 = uint32_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t);
using Fn6 = uint32_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);

void Void0(difftest::Context &ctx, uint32_t rva)
{
    Compare<Fn0>(ctx, rva, [](Fn0 f, const Case &c) { f(Self(c)); return 0u; }, kAsDrawn);
}
void Byte0(difftest::Context &ctx, uint32_t rva)
{
    Compare<Fn0>(ctx, rva, [](Fn0 f, const Case &c) { return f(Self(c)) & 0xff; }, kAsDrawn);
}
void Word0(difftest::Context &ctx, uint32_t rva)
{
    Compare<Fn0>(ctx, rva, [](Fn0 f, const Case &c) { return f(Self(c)); }, kAsDrawn);
}
void Void1(difftest::Context &ctx, uint32_t rva)
{
    Compare<Fn1>(ctx, rva, [](Fn1 f, const Case &c) { f(Self(c), c.arg[0]); return 0u; }, kAsDrawn);
}

} // namespace

DIFF_TEST(EdithMTObject_ResetObjectData, 0x548ce0)
{
    Compare<Fn4>(
        ctx, 0x548ce0,
        [](Fn4 f, const Case &c) {
            // `a` with a zero low word now and then; `b`'s low byte zero now and then, its upper bytes junk.
            const uint32_t a = c.arg[4] % 3 == 0 ? c.arg[0] & 0xffff0000u : c.arg[0];
            const uint32_t b = c.arg[5] % 2 == 0 ? c.arg[1] & 0xffffff00u : c.arg[1] | 1u;
            f(Self(c), a, b, c.arg[2], c.arg[3]);
            return 0u;
        },
        [](const Case &) {
            for (PartState &s : gState.part) s.hasInfo = true;
        },
        4000);
}
DIFF_TEST(EdithMTObject_AdvancePhase, 0x5487c0)
{
    Compare<Fn2>(
        ctx, 0x5487c0,
        [](Fn2 f, const Case &c) {
            static const int32_t kPhases[] = {0, 0x20, 0x39, 0x3a, 0x3b, -1, INT_MAX, INT_MIN};
            f(Self(c), static_cast<uint32_t>(kPhases[c.arg[0] % 8]), c.arg[1]);
            return 0u;
        },
        kAsDrawn);
}
DIFF_TEST(EdithMTObject_RestartMainTree, 0x548fb0) { Void0(ctx, 0x548fb0); }
DIFF_TEST(EdithMTObject_NotifyEvent49, 0x547df0) { Void0(ctx, 0x547df0); }
DIFF_TEST(EdithMTObject_SetUnidentified2E8, 0x549020)
{
    Compare<Fn1>(
        ctx, 0x549020, [](Fn1 f, const Case &c) { f(Self(c), c.arg[0]); return 0u; },
        [](const Case &c) { gState.noHost = c.arg[1] % 5 == 0; });
}
DIFF_TEST(EdithMTObject_GetUnidentified2E8, 0x547220)
{
    Compare<Fn0>(
        ctx, 0x547220, [](Fn0 f, const Case &c) { return f(Self(c)) & 0xff; },
        [](const Case &c) { gState.noHost = c.arg[1] % 5 == 0; });
}
DIFF_TEST(EdithMTObject_BeginPlacementChange, 0x547190) { Void0(ctx, 0x547190); }
DIFF_TEST(EdithMTObject_EndPlacementChange, 0x5472c0) { Void0(ctx, 0x5472c0); }
DIFF_TEST(EdithMTObject_HasPendingRouteWait, 0x547700) { Byte0(ctx, 0x547700); }
DIFF_TEST(EdithMTObject_MarkPlacementDirty, 0x547a30) { Void0(ctx, 0x547a30); }
DIFF_TEST(EdithMTObject_SetBaseFootprintBuilt, 0x549170) { Void1(ctx, 0x549170); }
DIFF_TEST(EdithMTObject_UpdateRoutingObstacles, 0x5497c0) { Void0(ctx, 0x5497c0); }
DIFF_TEST(EdithMTObject_SetGraphicState, 0x549070) { Void1(ctx, 0x549070); }
DIFF_TEST(EdithMTObject_IsRoutingContainer, 0x5479b0)
{
    Compare<Fn0>(
        ctx, 0x5479b0, [](Fn0 f, const Case &c) { return f(Self(c)) & 0xff; },
        [](const Case &c) {
            // The lead's face may answer no object; an object may have no selector.
            gState.part[0].nullMain = c.self != 0 && c.arg[0] % 4 == 0;
            gState.part[0].hasInfo = c.arg[1] % 4 != 0;
        });
}
DIFF_TEST(EdithMTObject_IsClosestTileForRoutingSlot, 0x547740)
{
    Compare<Fn1>(
        ctx, 0x547740,
        [](Fn1 f, const Case &c) {
            // Slot indices around the counts, negative ones (the low word is signed) and junk above.
            static const uint16_t kSlots[] = {0, 1, 2, 3, 0xffff, 0x8000, 0x7fff};
            const uint32_t slot = (c.arg[0] & 0xffff0000u) | kSlots[c.arg[1] % 7];
            return f(Self(c), slot) & 0xff;
        },
        kAsDrawn, 4000);
}
DIFF_TEST(EdithMTObject_GetPortalIndex, 0x5486b0)
{
    Compare<Fn2>(ctx, 0x5486b0, [](Fn2 f, const Case &c) { return f(Self(c), c.arg[0], c.arg[1]); }, kAsDrawn);
}
DIFF_TEST(EdithMTObject_RefreshRoutingOwnerPair, 0x548720)
{
    Compare<Fn2>(ctx, 0x548720, [](Fn2 f, const Case &c) { return f(Self(c), c.arg[0], c.arg[1]) & 0xff; }, kAsDrawn);
}
DIFF_TEST(EdithMTObject_SendObjectEvent, 0x547270)
{
    Compare<Fn4>(
        ctx, 0x547270,
        [](Fn4 f, const Case &c) {
            f(Self(c), c.arg[0], (c.arg[1] & 0xffffff00u) | (c.arg[4] & 1),
              (c.arg[2] & 0xffffff00u) | ((c.arg[4] >> 1) & 1), c.arg[3]);
            return 0u;
        },
        kAsDrawn);
}
DIFF_TEST(EdithMTObject_CollectSubtreeObjectIds, 0x548070)
{
    Compare<Fn6>(
        ctx, 0x548070,
        [](Fn6 f, const Case &c) {
            const uint32_t e = (c.arg[4] & 0xffffff00u) | (c.arg[0] & 1);
            return f(Self(c), c.arg[1], c.arg[2], c.arg[3], c.arg[5], e, c.arg[0] >> 1) & 0xff;
        },
        kAsDrawn, 3000);
}
DIFF_TEST(EdithMTObject_AddModelSkinTextureKeys, 0x547f90) { Void1(ctx, 0x547f90); }
DIFF_TEST(EdithMTObject_WriteWithModel, 0x548360)
{
    Compare<Fn2>(
        ctx, 0x548360,
        [](Fn2 f, const Case &c) {
            return f(Self(c), 0x57000000, (c.arg[0] & 0xffffff00u) | (c.arg[1] & 1)) & 0xff;
        },
        kAsDrawn, 3000);
}
DIFF_TEST(EdithMTObject_ReadWithModel, 0x548120)
{
    Compare<Fn4>(
        ctx, 0x548120,
        [](Fn4 f, const Case &c) {
            return f(Self(c), 0x57000000, c.arg[0], (c.arg[1] & 0xffffff00u) | (c.arg[2] & 1), c.arg[3]) & 0xff;
        },
        kAsDrawn, 3000);
}
DIFF_TEST(EdithMTObject_RemapObjectIds, 0x548280)
{
    Compare<Fn3>(
        ctx, 0x548280,
        [](Fn3 f, const Case &c) {
            return f(Self(c), c.arg[0], c.arg[1], (c.arg[2] & 0xffffff00u) | (c.arg[3] & 1)) & 0xff;
        },
        kAsDrawn);
}
DIFF_TEST(EdithMTObject_QueryEdithInterface, 0x546eb0)
{
    Compare<Fn2>(
        ctx, 0x546eb0,
        [](Fn2 f, const Case &c) {
            void *out = nullptr;
            return f(Self(c), c.arg[0], shape::P(&out)) & 0xff;
        },
        kAsDrawn);
}
DIFF_TEST(EdithMTObject_QueryNodePositionInto, 0x549500)
{
    Compare<Fn3>(
        ctx, 0x549500,
        [](Fn3 f, const Case &c) {
            float out[4] = {};
            const uint32_t result = f(Self(c), shape::P(out), c.arg[0], c.arg[1]);
            uint32_t words[4];
            std::memcpy(words, out, sizeof(words));
            Note(words[0], words[1], words[2], words[3]);
            return result == shape::P(out) ? 1u : 0u;
        },
        kAsDrawn);
}
DIFF_TEST(EdithMTObject_QueryNodeFacingNotch, 0x549460)
{
    Compare<Fn1>(ctx, 0x549460, [](Fn1 f, const Case &c) { return f(Self(c), c.arg[0]); }, kAsDrawn);
}
DIFF_TEST(EdithMTObject_HasPlacementWallFlags, 0x548550) { Byte0(ctx, 0x548550); }
DIFF_TEST(EdithMTObject_PlaceFootprintRects, 0x546d10) { Void0(ctx, 0x546d10); }
DIFF_TEST(EdithMTObject_HasCleanupTree, 0x547680) { Byte0(ctx, 0x547680); }
DIFF_TEST(EdithMTObject_CollectNamedLinks, 0x548570)
{
    Compare<Fn1>(
        ctx, 0x548570,
        [](Fn1 f, const Case &c) {
            f(Self(c), shape::P(Part(static_cast<int>(c.arg[0] % kParts))));
            return 0u;
        },
        kAsDrawn);
}
DIFF_TEST(EdithMTObject_GetDefaultRoomWeight, 0x547470)
{
    Compare<Fn0>(
        ctx, 0x547470, [](Fn0 f, const Case &c) { return f(Self(c)); },
        [](const Case &) {
            // Unchecked in the original: the selector, its master and the master's definition.
            for (PartState &s : gState.part) s.hasInfo = true, s.masterNull = s.masterDefNull = false;
        });
}
DIFF_TEST(EdithMTObject_AddRouteObstacles, 0x548500) { Void0(ctx, 0x548500); }
DIFF_TEST(EdithMTObject_IsLead, 0x548790) { Byte0(ctx, 0x548790); }
DIFF_TEST(EdithMTObject_FindGroupSibling, 0x5485c0) { Word0(ctx, 0x5485c0); }
DIFF_TEST(EdithMTObject_SetLeadHost, 0x549110)
{
    Compare<Fn1>(
        ctx, 0x549110,
        [](Fn1 f, const Case &c) {
            const uint32_t pick = c.arg[0] % (kParts + 1);
            f(Self(c), pick < kParts ? shape::P(Face(static_cast<int>(pick))) : 0);
            return 0u;
        },
        kAsDrawn);
}
DIFF_TEST(EdithMTObject_SetNextHost, 0x549200) { Void1(ctx, 0x549200); }
DIFF_TEST(EdithMTObject_SetLowStateFlagsOnParts, 0x5490a0) { Void1(ctx, 0x5490a0); }
DIFF_TEST(EdithMTObject_GetCentreFixedPosition, 0x547370)
{
    Compare<Fn1>(
        ctx, 0x547370,
        [](Fn1 f, const Case &c) {
            int32_t out[3] = {static_cast<int32_t>(c.arg[0]), static_cast<int32_t>(c.arg[1]), 77};
            const uint32_t result = f(Self(c), shape::P(out));
            Note(out[0], out[1], out[2]);
            return result == shape::P(out) ? 1u : 0u;
        },
        kAsDrawn);
}

// ---- slot 179: the folded no-op our class overrides cTSObject with ----

DIFF_TEST(EdithMTObject_PlaceInContainerSlotFolded, 0x1b9a50)
{
    void *const ours = vtpair::OurTable(cEdithMTObject::kVTablePrimary)[179];
    BuildTables();
    for (uint32_t seed = 0; seed < 200; ++seed, ++ctx.cases) {
        Log logs[2];
        std::vector<uint8_t> memory[2];
        for (int side = 0; side < 2; ++side) {
            const Case c = Build(seed);
            const Fn2 f = side ? reinterpret_cast<Fn2>(ours) : ctx.Original<Fn2>(0x1b9a50);
            gLog = &logs[side];
            f(Self(c), c.arg[0], c.arg[1]);
            gLog = nullptr;
            memory[side].assign(gMemory, gMemory + sizeof(gMemory));
        }
        if (logs[0] != logs[1] || memory[0] != memory[1]) return ctx.Fail("slot 179 seed %u differs", seed);
    }
}

// ---- construction and destruction ----

namespace {

struct Built {
    alignas(16) uint8_t bytes[0x314 + 16];
};
Built gObject;

void *__fastcall StandBaseCtor(void *self, void *, void *selector, void *registry)
{
    Note(0x900, shape::P(self) - shape::P(gObject.bytes), shape::P(selector), shape::P(registry));
    return self;
}
void __fastcall StandJoin(void *face, void *, void *lead, uint32_t append)
{
    auto *const words = reinterpret_cast<uint32_t *>(face);
    Note(0x912, shape::P(face) - shape::P(gObject.bytes), shape::P(lead), append & 0xff, words[1], words[2]);
    // What the tile words hold now is written over after this returns.
    for (int i = 3; i < 9; ++i) words[i] = 0xdddddddd;
}
void __fastcall StandBaseDtor(void *self, void *) { Note(0x901, shape::P(self)); }

} // namespace

DIFF_TEST(EdithMTObject_Construct, 0x546be0)
{
    const HookSpec *const row = hookedtable::HookAt(0x546be0);
    if (!row) return ctx.Fail("0x546be0 is not hooked");
    shape::StandIn base(0x52c4b0, reinterpret_cast<void *>(&ts2_cTSObject_ctor), &StandBaseCtor);
    shape::StandIn join(0x546d60, vtpair::OurTable(cEdithMTObject::kVTableFace)[18], &StandJoin);
    using Ctor = void *(__thiscall *)(void *, void *, void *, void *);
    for (uint32_t seed = 0; seed < 500; ++seed, ++ctx.cases) {
        Log logs[2];
        std::vector<uint8_t> images[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed + 1);
            for (uint8_t &b : gObject.bytes) b = static_cast<uint8_t>(rng());
            const uint32_t selector = rng(), registry = rng(), lead = seed % 3 == 0 ? 0 : rng();
            const Ctor f = side ? reinterpret_cast<Ctor>(row->replacement) : ctx.Original<Ctor>(0x546be0);
            gLog = &logs[side];
            const void *const result = f(gObject.bytes, Opaque(selector), Opaque(registry), Opaque(lead));
            gLog = nullptr;
            if (result != gObject.bytes) ctx.Fail("ctor seed %u side %d: result", seed, side);
            for (uint32_t face : {0u, 4u, 8u, 0x74u, kFace}) {
                static const uint32_t kTables[] = {cEdithMTObject::kVTablePrimary, cEdithMTObject::kVTableTreeSim,
                                                   cEdithMTObject::kVTableUnknown, cEdithMTObject::kVTableEdith,
                                                   cEdithMTObject::kVTableFace};
                const int which = face == 0 ? 0 : face == 4 ? 1 : face == 8 ? 2 : face == 0x74 ? 3 : 4;
                if (!vtpair::IsTableOf(vtpair::WordAt(gObject.bytes, face),
                                       side ? vtpair::Side::Ours : vtpair::Side::Original, kTables[which]))
                    ctx.Fail("ctor seed %u side %d: vtable at +0x%x", seed, side, face);
            }
            images[side].assign(gObject.bytes, gObject.bytes + sizeof(gObject.bytes));
        }
        if (logs[0] != logs[1]) ctx.Fail("ctor seed %u: log differs", seed);
        if (!vtpair::SameByteVectors(images[0], images[1])) ctx.Fail("ctor seed %u: object differs", seed);
        if (!ctx.failures.empty()) break;
    }
}

DIFF_TEST(EdithMTObject_DeletingDestructor, 0x546cc0)
{
    const HookSpec *const row = hookedtable::HookAt(0x546cc0);
    if (!row) return ctx.Fail("0x546cc0 is not hooked");
    shape::StandIn base(0x52cef0, reinterpret_cast<void *>(&ts2_cTSObject_dtor), &StandBaseDtor);
    using Delete = void *(__thiscall *)(void *, uint32_t);
    for (uint32_t seed = 0; seed < 200; ++seed, ++ctx.cases) {
        Log logs[2];
        std::vector<uint8_t> images[2];
        const uint32_t flags = (seed & 3) | (seed % 5 == 0 ? 0xffffff00u : 0u);
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed + 1);
            void *const memory = flags & 1 ? ::operator new(sizeof(cEdithMTObject)) : gObject.bytes;
            for (uint32_t i = 0; i < sizeof(cEdithMTObject); ++i)
                static_cast<uint8_t *>(memory)[i] = static_cast<uint8_t>(rng());
            const Delete f = side ? reinterpret_cast<Delete>(row->replacement) : ctx.Original<Delete>(0x546cc0);
            bool freed;
            void *result;
            {
                difftest::FreeRecorder frees;
                gLog = &logs[side];
                result = f(memory, flags);
                gLog = nullptr;
                frees.Stop();
                freed = frees.Freed(memory);
            }
            // The base destructor was called on the object; its address is per side.
            if (logs[side].size() != 2 || logs[side][1] != shape::P(memory))
                ctx.Fail("dtor seed %u side %d: base destructor call", seed, side);
            if (result != memory) ctx.Fail("dtor seed %u side %d: result", seed, side);
            if (freed != ((flags & 1) != 0)) ctx.Fail("dtor seed %u side %d: freed %d", seed, side, freed);
            if (!(flags & 1)) {
                images[side].assign(gObject.bytes, gObject.bytes + sizeof(cEdithMTObject));
                // Vtable words: see the narrowing above.
                for (uint32_t face : {0u, 4u, 8u, 0x74u, kFace}) std::memset(images[side].data() + face, 0, 4);
            }
        }
        if (images[0] != images[1]) ctx.Fail("dtor seed %u: object differs", seed);
        if (!ctx.failures.empty()) break;
    }
}
