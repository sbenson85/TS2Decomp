// Differential test of nTSSG::cObject's MakeNewCharacter 0x267ee0 (opcode 0x13 of the aggregate's slot 15; lane 261126f;
// src/sg/cObjectPrimitives.cpp). Both sides run on a world built afresh from the same seed; each receiver is a fake of
// its own with a table of the slots the body calls, every slot at its image arity (the interfaces' declarations: the
// stack element ifaces::cTSTreeStackElem, the owner, the stack and parent objects ifaces::cTSObject, the globals
// ifaces::cITSGlobals and its tables and neighbour manager, the persist system ifaces::cITSPersistSystem, Create-a-Sim's
// system nTSCASCore::cITSCASSystem, the message server's post). Any other slot traps. Answers come from the world's
// draws, by call order, so a call made in another order or with other arguments shows in the event log.
//
// Compared per case: the result or the thrown short, the event log (every fake call with its arguments, pointers as
// fake ids), the id list's contents, the element's resume state and every counted fake's final reference count.
// Not compared: the original's local-time reading (_time64 / localtime stood in with zeros; its results are dropped, and
// ours does not read the time at all).
#include "code_patch.h"
#include "difftest.h"
#include "drawfx_core.h"
#include "ts_services_fixture.h"

#include "cas/cTSCASSystem.h"
#include "cas/cTSSkinCatalog.h"
#include "rz/cRZRandom.h"
#include "sg/cObjectPrimitives.h"

#include <cstdint>
#include <cstring>
#include <ctime>
#include <random>
#include <vector>

namespace {

using nTSCASCore::CASItem;
using nTSCASCore::CASItemVector;
using nTSCASCore::SkinKey;
using KeyVector = std::vector<SkinKey, GZServiceAllocator<SkinKey>>;
using CharacterIds = std::vector<int16_t, GZServiceAllocator<int16_t>>; // the stack object's list: allocator-service storage

struct TrapHit {};

std::vector<uint32_t> gLog;
void L(uint32_t tag, std::initializer_list<uint32_t> words)
{
    gLog.push_back(0xe0000000u | tag << 8 | uint32_t(words.size()));
    for (uint32_t w : words) gLog.push_back(w);
}

// A fake: its table, its id (logged for its address) and a reference count (slots 1 / 2 where it has them).
struct Fake {
    void **vt;
    uint32_t id;
    int32_t refs;
};

template <unsigned N> struct Table {
    void *slots[N];
};

void __fastcall Trap(Fake *self, void *)
{
    L(0xbad, {self->id});
    throw TrapHit{};
}
template <unsigned N> void FillTraps(Table<N> &t)
{
    for (auto &s : t.slots) s = reinterpret_cast<void *>(&Trap);
}

// ---- the world ----
constexpr unsigned kOutfits = 4, kProps = 3, kKeys = 5, kParents = 2;

struct World {
    // the object under test: +4 vbptr, +0x88 the owner, +0x144 its cIObject face
    alignas(8) uint8_t object[0x150];
    int32_t vbtable[3];
    Fake globals, objectTable, defTable, neighbourMgr, neighbours[kParents], infos[kParents], elem, owner, resolver,
        stackObject, parentObjects[kParents], records[2], definitions[2], fileRefs[2], persist, cas, server;
    Fake outfits[kOutfits], props[kProps], bin;
    uint8_t holder[0x10];      // the owner's slot 289 object (+0xa: a definition id)
    CharacterIds ids;  // the stack object's list (slot 265)
    bool hasIds;
    int16_t count;             // slot 266
    uint16_t stackId;
    int32_t resume;
    uint8_t localCount;
    uint16_t locals[40];
    int16_t args[4];
    uint32_t resolvedBase;
    uint32_t parentKey[kParents];
    uint16_t neighbourId[kParents];
    uint32_t neighbourFlags[kParents];
    uint32_t definitionField[2];
    bool recordHasDefinition[2];
    uint32_t fileGroup[2];
    uint32_t outfitAges[kOutfits], outfitGenders[kOutfits];
    // answers by call order
    Fake *objectAnswers[3];      unsigned objectCall;
    Fake *recordAnswers[3];      unsigned recordCall;
    Fake *neighbourAnswers[2];   unsigned neighbourCall;
    int32_t createAnswers[12];   unsigned createCall;
    uint8_t resultAnswers[16];   unsigned resultCall;
    bool binFound;
    Fake *binOut;
    unsigned rowCount;
    Fake *rowProps[4];
    unsigned keyCount;
    SkinKey keys[kKeys];
    uint8_t resourceFound[kKeys];
    uint8_t param[0x14];
    uint32_t clockSeed;
};
World gW;

uint32_t Id(const void *p)
{
    if (!p) return 0;
    if (p == gW.object + 0x144) return 1;
    const Fake *const all[] = {&gW.globals, &gW.objectTable, &gW.defTable, &gW.neighbourMgr, &gW.neighbours[0],
                               &gW.neighbours[1], &gW.infos[0], &gW.infos[1], &gW.elem, &gW.owner, &gW.resolver,
                               &gW.stackObject, &gW.parentObjects[0], &gW.parentObjects[1], &gW.records[0],
                               &gW.records[1], &gW.definitions[0], &gW.definitions[1], &gW.fileRefs[0], &gW.fileRefs[1],
                               &gW.persist, &gW.cas, &gW.server, &gW.outfits[0], &gW.outfits[1], &gW.outfits[2],
                               &gW.outfits[3], &gW.props[0], &gW.props[1], &gW.props[2], &gW.bin};
    for (const Fake *f : all)
        if (p == f) return f->id;
    if (p == gW.holder) return 0x77;
    return 0xdead;
}

// ---- counted objects (cIGZUnknown: AddRef 1, Release 2; the loaded outfits' 22 ages, 23 genders) ----
uint32_t __fastcall AddRef(Fake *self, void *) { return uint32_t(++self->refs); }
uint32_t __fastcall Release(Fake *self, void *) { return uint32_t(--self->refs); }
uint32_t __fastcall OutfitAges(Fake *self, void *)
{
    const unsigned k = unsigned(self - gW.outfits);
    L(22, {self->id});
    return gW.outfitAges[k];
}
uint32_t __fastcall OutfitGenders(Fake *self, void *)
{
    const unsigned k = unsigned(self - gW.outfits);
    L(23, {self->id});
    return gW.outfitGenders[k];
}

// ---- the simulator's globals (cITSGlobals): 10 neighbour manager, 24 definitions, 26 objects ----
void *__fastcall GlobalsNeighbours(Fake *self, void *) { L(0x100 + 10, {self->id}); return &gW.neighbourMgr; }
void *__fastcall GlobalsDefinitions(Fake *self, void *) { L(0x100 + 24, {self->id}); return &gW.defTable; }
void *__fastcall GlobalsObjects(Fake *self, void *) { L(0x100 + 26, {self->id}); return &gW.objectTable; }

// GscObjectTable 29 FindObject(id)
void *__fastcall FindObject(Fake *self, void *, int32_t id)
{
    L(29, {self->id, uint32_t(id)});
    return gW.objectCall < 3 ? gW.objectAnswers[gW.objectCall++] : nullptr;
}
// GscObjectDefTable 14 FindRecord(id)
void *__fastcall FindRecord(Fake *self, void *, uint32_t id)
{
    L(14, {self->id, id});
    return gW.recordCall < 3 ? gW.recordAnswers[gW.recordCall++] : nullptr;
}
// a record: 4 its definition, 67 its file reference; a definition: 3 a field; a file reference: 11 its group
void *__fastcall RecordDefinition(Fake *self, void *)
{
    const unsigned k = unsigned(self - gW.records);
    L(4, {self->id});
    return gW.recordHasDefinition[k] ? &gW.definitions[k] : nullptr;
}
void *__fastcall RecordFileRef(Fake *self, void *)
{
    const unsigned k = unsigned(self - gW.records);
    L(67, {self->id});
    return &gW.fileRefs[k];
}
uint32_t __fastcall DefinitionField(Fake *self, void *, uint32_t field)
{
    L(3, {self->id, field});
    return gW.definitionField[self - gW.definitions];
}
uint32_t __fastcall FileGroup(Fake *self, void *)
{
    L(11, {self->id});
    return gW.fileGroup[self - gW.fileRefs];
}

// cITSNeighborManager 16 GetNeighbor(id, includeAll), 17 FindNeighborByKey(key); cITSNeighbor 8 GetId, 19 flags
void *__fastcall GetNeighbor(Fake *self, void *, int32_t id, uint8_t includeAll)
{
    L(16, {self->id, uint32_t(id), includeAll});
    return gW.neighbourCall < 2 ? gW.neighbourAnswers[gW.neighbourCall++] : nullptr;
}
void *__fastcall FindNeighborByKey(Fake *self, void *, uint32_t key)
{
    L(17, {self->id, key});
    return gW.neighbourCall < 2 ? gW.neighbourAnswers[gW.neighbourCall++] : nullptr;
}
uint16_t __fastcall NeighbourId(Fake *self, void *)
{
    L(8, {self->id});
    return gW.neighbourId[self - gW.neighbours];
}
uint32_t __fastcall NeighbourFlags(Fake *self, void *)
{
    L(19, {self->id});
    return gW.neighbourFlags[self - gW.neighbours];
}
// TokenObjectInfo 28 GetDataId
uint32_t __fastcall DataId(Fake *self, void *)
{
    L(28, {self->id});
    return gW.parentKey[self - gW.infos];
}

// cTSTreeStackElem 12 GetStackObjectId, 18 GetResumeState, 19 SetResumeState, 27 GetLocalCount, 31 GetLocal
uint16_t __fastcall StackObjectId(Fake *self, void *) { L(0x200 + 12, {self->id}); return gW.stackId; }
int32_t __fastcall ResumeState(Fake *self, void *) { L(0x200 + 18, {self->id}); return gW.resume; }
void __fastcall SetResume(Fake *self, void *, int32_t state)
{
    L(0x200 + 19, {self->id, uint32_t(state)});
    gW.resume = state;
}
uint8_t __fastcall LocalCount(Fake *self, void *) { L(0x200 + 27, {self->id}); return gW.localCount; }
uint16_t __fastcall GetLocal(Fake *self, void *, int32_t index)
{
    L(0x200 + 31, {self->id, uint32_t(index)});
    return gW.locals[uint32_t(index) % 40];
}

// the object's cIObject face: 120 GetOwner
void *__fastcall GetOwner(Fake *self, void *) { L(120, {Id(self)}); return &gW.owner; }

// cTSObject: 6 the parent resolver, 19 GetArgument, 61 GetObjectInfo, 265 the id list, 266 its count, 289 the
// definition holder; the resolver's 7 (kind, id, 0, 0, 0, 0, 0)
void *__fastcall OwnerResolver(Fake *self, void *) { L(0x300 + 6, {self->id}); return &gW.resolver; }
int16_t __fastcall GetArgument(Fake *self, void *, uint32_t index)
{
    L(0x300 + 19, {self->id, index});
    return gW.args[index & 3];
}
void *__fastcall ObjectInfo(Fake *self, void *)
{
    L(0x300 + 61, {self->id});
    return &gW.infos[self - gW.parentObjects];
}
void *__fastcall IdList(Fake *self, void *, uint32_t zero)
{
    L(0x300 + 265, {self->id, zero});
    return gW.hasIds ? &gW.ids : nullptr;
}
int16_t __fastcall IdCount(Fake *self, void *) { L(0x300 + 266, {self->id}); return gW.count; }
void *__fastcall DefinitionHolder(Fake *self, void *) { L(0x300 + 289, {self->id}); return gW.holder; }
int16_t __fastcall ResolveParent(Fake *self, void *, uint32_t kind, uint32_t id, uint32_t a, uint32_t b, uint32_t c,
                                 uint32_t d, uint32_t e)
{
    L(7, {self->id, kind, id, a, b, c, d, e});
    return int16_t(gW.resolvedBase + kind * 3 + id);
}

// cITSPersistSystem 5 GetResource(key, iid, out, a, b), 36 ListKeys(keys, group, type)
uint8_t __fastcall GetResource(Fake *self, void *, const SkinKey *key, uint32_t iid, void **out, uint32_t a, uint32_t b)
{
    L(0x400 + 5, {self->id, key->type, key->group, key->instance, key->resource, iid, uint32_t(out != nullptr), a, b,
                  uint32_t(*out != nullptr)});
    const unsigned k = key->instance % kKeys;
    if (!gW.resourceFound[k]) return 0;
    Fake *const outfit = &gW.outfits[k % kOutfits];
    ++outfit->refs;
    *out = outfit;
    return gW.resourceFound[k];
}
uint32_t __fastcall ListKeys(Fake *self, void *, void *keys, uint32_t group, uint32_t type)
{
    L(0x400 + 36, {self->id, uint32_t(keys != nullptr), group, type});
    auto *const list = static_cast<KeyVector *>(keys);
    L(0x400 + 37, {uint32_t(list->size())});
    for (unsigned i = 0; i < gW.keyCount; ++i) list->push_back(gW.keys[i]);
    return gW.keyCount;
}

// cITSCASSystem 5 CreateSim, 6 CreateChild, 12 GetResult, 19 FindBinByName, 25 FilterFragments
int32_t __fastcall CreateSim(Fake *self, void *, int32_t age, uint32_t ages, uint32_t gender, uint32_t arg4,
                             uint32_t kind, uint32_t outfitKind, void *extra, uint32_t now)
{
    L(0x500 + 5, {self->id, uint32_t(age), ages, gender, arg4, kind, outfitKind, Id(extra), now});
    return gW.createCall < 12 ? gW.createAnswers[gW.createCall++] : -1;
}
int32_t __fastcall CreateChild(Fake *self, void *, void *a, void *b, uint32_t kind, uint32_t now)
{
    L(0x500 + 6, {self->id, uint32_t(uintptr_t(a)), uint32_t(uintptr_t(b)), kind, now});
    return gW.createCall < 12 ? gW.createAnswers[gW.createCall++] : -1;
}
uint8_t __fastcall GetResult(Fake *self, void *, uint32_t simId, bool *out)
{
    L(0x500 + 12, {self->id, simId, uint32_t(out != nullptr)});
    const uint8_t answer = gW.resultCall < 16 ? gW.resultAnswers[gW.resultCall++] : 1;
    if (out) *out = (answer & 2) != 0;
    return answer;
}
uint8_t __fastcall FindBinByName(Fake *self, void *, const char *name, uint32_t iid, void **out)
{
    L(0x500 + 19, {self->id, uint32_t(std::strcmp(name, "EP2 Downtownie Bin") == 0), iid, uint32_t(out != nullptr),
                   uint32_t(*out != nullptr)});
    if (gW.binOut) {
        ++gW.binOut->refs;
        *out = gW.binOut;
    }
    return gW.binFound;
}
uint8_t __fastcall FilterFragments(Fake *self, void *, void *bin, void *out, uint32_t ages, uint32_t genders,
                                   uint32_t flags, const SkinKey *keyA, const SkinKey *keyB, uint32_t type)
{
    auto *const rows = static_cast<CASItemVector *>(out);
    L(0x500 + 25, {self->id, Id(bin), uint32_t(rows->size()), ages, genders, flags, uint32_t(keyA != nullptr),
                   uint32_t(keyB != nullptr), type});
    rows->reserve(gW.rowCount);
    for (unsigned i = 0; i < gW.rowCount; ++i) {
        rows->emplace_back();
        rows->back().refs[5].Assign(reinterpret_cast<cIGZUnknown *>(gW.rowProps[i]));
        rows->back().refs[0].Assign(reinterpret_cast<cIGZUnknown *>(&gW.bin));
    }
    return 1;
}

// the message server's post (message, 0): the message's words noted, the message kept (its own AddRef, slot 1) so the
// last Release never frees it (as tests/sg_object_placement.cpp's)
uint32_t __fastcall Post(Fake *self, void *, void *message, uint32_t zero)
{
    std::vector<uint32_t> words;
    if (message)
        for (unsigned i = 1; i < 11; ++i) {
            const uint32_t word = static_cast<uint32_t *>(message)[i];
            // +8 is the flags byte; its three padding bytes are whatever the heap block held (neither side sets them)
            words.push_back(i == 2 ? word & 0xffu : word);
        }
    L(0x600 + 4, {self->id, uint32_t(message != nullptr), zero});
    for (uint32_t w : words) gLog.push_back(w);
    if (message) {
        using AddRefFn = uint32_t(__thiscall *)(void *);
        (*reinterpret_cast<AddRefFn *const *>(message))[1](message);
    }
    return 1;
}

// ---- tables ----
Table<2 + 22> gCountedVT; // 1, 2, 22, 23
Table<27> gGlobalsVT;
Table<30> gObjectTableVT;
Table<15> gDefTableVT;
Table<68> gRecordVT;
Table<4> gDefinitionVT;
Table<12> gFileRefVT;
Table<18> gNeighbourMgrVT;
Table<20> gNeighbourVT;
Table<29> gInfoVT;
Table<32> gElemVT;
Table<121> gFaceVT;
Table<290> gObjectVT;
Table<8> gResolverVT;
Table<37> gPersistVT;
Table<26> gCASVT;
Table<5> gServerVT;

template <class F> void *V(F f) { return reinterpret_cast<void *>(f); }

void BuildTables()
{
    FillTraps(gCountedVT); FillTraps(gGlobalsVT); FillTraps(gObjectTableVT); FillTraps(gDefTableVT);
    FillTraps(gRecordVT); FillTraps(gDefinitionVT); FillTraps(gFileRefVT); FillTraps(gNeighbourMgrVT);
    FillTraps(gNeighbourVT); FillTraps(gInfoVT); FillTraps(gElemVT); FillTraps(gFaceVT); FillTraps(gObjectVT);
    FillTraps(gResolverVT); FillTraps(gPersistVT); FillTraps(gCASVT); FillTraps(gServerVT);
    gCountedVT.slots[1] = V(&AddRef);
    gCountedVT.slots[2] = V(&Release);
    gCountedVT.slots[22] = V(&OutfitAges);
    gCountedVT.slots[23] = V(&OutfitGenders);
    gGlobalsVT.slots[10] = V(&GlobalsNeighbours);
    gGlobalsVT.slots[24] = V(&GlobalsDefinitions);
    gGlobalsVT.slots[26] = V(&GlobalsObjects);
    gObjectTableVT.slots[29] = V(&FindObject);
    gDefTableVT.slots[14] = V(&FindRecord);
    gRecordVT.slots[4] = V(&RecordDefinition);
    gRecordVT.slots[67] = V(&RecordFileRef);
    gDefinitionVT.slots[3] = V(&DefinitionField);
    gFileRefVT.slots[11] = V(&FileGroup);
    gNeighbourMgrVT.slots[16] = V(&GetNeighbor);
    gNeighbourMgrVT.slots[17] = V(&FindNeighborByKey);
    gNeighbourVT.slots[8] = V(&NeighbourId);
    gNeighbourVT.slots[19] = V(&NeighbourFlags);
    gInfoVT.slots[28] = V(&DataId);
    gElemVT.slots[12] = V(&StackObjectId);
    gElemVT.slots[18] = V(&ResumeState);
    gElemVT.slots[19] = V(&SetResume);
    gElemVT.slots[27] = V(&LocalCount);
    gElemVT.slots[31] = V(&GetLocal);
    gFaceVT.slots[120] = V(&GetOwner);
    gObjectVT.slots[6] = V(&OwnerResolver);
    gObjectVT.slots[19] = V(&GetArgument);
    gObjectVT.slots[61] = V(&ObjectInfo);
    gObjectVT.slots[265] = V(&IdList);
    gObjectVT.slots[266] = V(&IdCount);
    gObjectVT.slots[289] = V(&DefinitionHolder);
    gResolverVT.slots[7] = V(&ResolveParent);
    gPersistVT.slots[5] = V(&GetResource);
    gPersistVT.slots[36] = V(&ListKeys);
    gCASVT.slots[5] = V(&CreateSim);
    gCASVT.slots[6] = V(&CreateChild);
    gCASVT.slots[12] = V(&GetResult);
    gCASVT.slots[19] = V(&FindBinByName);
    gCASVT.slots[25] = V(&FilterFragments);
    gServerVT.slots[4] = V(&Post);
}

void Init(Fake &f, void *vt, uint32_t id)
{
    f.vt = static_cast<void **>(vt);
    f.id = id;
    f.refs = 1;
}

template <class T, size_t N> const T &Pick(std::mt19937 &rng, const T (&from)[N]) { return from[rng() % N]; }
bool Chance(std::mt19937 &rng, unsigned percent) { return rng() % 100 < percent; }

// The world for one case: every draw from the case's own generator, the same on both sides.
void Build(uint32_t seed)
{
    std::mt19937 rng(seed);
    World &w = gW;
    w.ids.clear();
    w.ids.shrink_to_fit();
    std::memset(w.object, 0, sizeof(w.object));
    w.vbtable[0] = -4;
    w.vbtable[1] = 0;
    w.vbtable[2] = 0x140; // the cIObject face at +0x144
    const int32_t *vbtable = w.vbtable;
    std::memcpy(w.object + 4, &vbtable, 4);
    void *faceVT = gFaceVT.slots;
    std::memcpy(w.object + 0x144, &faceVT, 4);
    Fake *owner = &w.owner;
    std::memcpy(w.object + 0x88, &owner, 4);

    Init(w.globals, gGlobalsVT.slots, 10);
    Init(w.objectTable, gObjectTableVT.slots, 11);
    Init(w.defTable, gDefTableVT.slots, 12);
    Init(w.neighbourMgr, gNeighbourMgrVT.slots, 13);
    for (unsigned k = 0; k < kParents; ++k) {
        Init(w.neighbours[k], gNeighbourVT.slots, 14 + k);
        Init(w.infos[k], gInfoVT.slots, 16 + k);
        Init(w.parentObjects[k], gObjectVT.slots, 18 + k);
    }
    Init(w.elem, gElemVT.slots, 20);
    Init(w.owner, gObjectVT.slots, 21);
    Init(w.resolver, gResolverVT.slots, 22);
    Init(w.stackObject, gObjectVT.slots, 23);
    for (unsigned k = 0; k < 2; ++k) {
        Init(w.records[k], gRecordVT.slots, 24 + k);
        Init(w.definitions[k], gDefinitionVT.slots, 26 + k);
        Init(w.fileRefs[k], gFileRefVT.slots, 28 + k);
    }
    Init(w.persist, gPersistVT.slots, 30);
    Init(w.cas, gCASVT.slots, 31);
    Init(w.server, gServerVT.slots, 32);
    for (unsigned k = 0; k < kOutfits; ++k) Init(w.outfits[k], gCountedVT.slots, 40 + k);
    for (unsigned k = 0; k < kProps; ++k) Init(w.props[k], gCountedVT.slots, 50 + k);
    Init(w.bin, gCountedVT.slots, 60);

    // the id list: sometimes absent, sometimes holding earlier ids (a resumed child pass asks about each)
    w.hasIds = !Chance(rng, 4);
    for (unsigned n = rng() % 5; n; --n) w.ids.push_back(int16_t(rng() % 3 ? rng() % 40 : 0x8000 + rng() % 4));
    static const int16_t kCounts[] = {1, 1, 1, 2, 7, 0, -1, INT16_MIN};
    w.count = Chance(rng, 85) ? 1 : Pick(rng, kCounts);
    w.stackId = uint16_t(rng() % 3 ? rng() % 200 : 0x8000 + rng() % 200);
    static const int32_t kResume[] = {0, 0, 0, 1, 2, -1};
    w.resume = Pick(rng, kResume);

    // locals: the boundary values of each test the body makes on them
    static const uint16_t kLocalValues[] = {0, 1, 2, 3, 4, 5, 8, 0x10, 0x20, 0xffff, 0xfffe, 0x7fff, 0x8000, 0x100, 0x101};
    for (auto &l : w.locals) l = Pick(rng, kLocalValues);
    w.localCount = uint8_t(Chance(rng, 85) ? 20 + rng() % 12 : rng() % 21);
    static const int16_t kArgs[] = {0, 1, 2, 3, 10, 11, -1, 0x7fff, INT16_MIN, 9, 5, 0x1234};
    for (auto &a : w.args) a = Pick(rng, kArgs);
    w.resolvedBase = rng() % 0x30000;
    for (unsigned k = 0; k < kParents; ++k) {
        w.parentKey[k] = rng();
        w.neighbourId[k] = uint16_t(rng() % 3 ? rng() % 100 : 0x8000 + rng() % 100);
    }
    static const uint32_t kFlags[] = {0, 2, 4, 6, 1, 8, 0x10006};
    w.neighbourFlags[0] = Pick(rng, kFlags);
    w.neighbourFlags[1] = Chance(rng, 50) ? w.neighbourFlags[0] : Pick(rng, kFlags);
    static const uint32_t kFields[] = {0x11, 0x10, 0x12, 0, 0x111};
    for (unsigned k = 0; k < 2; ++k) {
        w.recordHasDefinition[k] = !Chance(rng, 20);
        w.definitionField[k] = Chance(rng, 70) ? 0 : Pick(rng, kFields);
        w.fileGroup[k] = rng();
    }
    static const uint32_t kMasks[] = {0, 0, 1, 2, 4, 8, 3, 0x10, 0x20, 0x40, 0xffffffff};
    for (unsigned k = 0; k < kOutfits; ++k) {
        w.outfitAges[k] = Pick(rng, kMasks);
        w.outfitGenders[k] = Pick(rng, kMasks);
    }
    Fake *const maybeObject[] = {&w.stackObject, &w.parentObjects[0], &w.parentObjects[1]};
    w.objectAnswers[0] = Chance(rng, 95) ? maybeObject[0] : nullptr;
    w.objectAnswers[1] = Chance(rng, 90) ? maybeObject[1] : nullptr;
    w.objectAnswers[2] = Chance(rng, 90) ? maybeObject[2] : nullptr;
    w.objectCall = 0;
    for (auto &r : w.recordAnswers) r = Chance(rng, 85) ? &w.records[rng() % 2] : nullptr;
    w.recordCall = 0;
    for (unsigned k = 0; k < kParents; ++k) w.neighbourAnswers[k] = Chance(rng, 92) ? &w.neighbours[k] : nullptr;
    w.neighbourCall = 0;
    // Boundary ids: -1 (no sim), other negatives (only -1 means none), and values past 16 bits (the list keeps a short).
    static const int32_t kOddIds[] = {-2, -0x8000, INT32_MIN, 0xffff, 0x18000};
    for (auto &c : w.createAnswers)
        c = Chance(rng, 15) ? -1 : Chance(rng, 10) ? kOddIds[rng() % 5] : int32_t(rng() % 3 ? rng() % 500 : 0x18000 + rng() % 9);
    w.createCall = 0;
    static const uint8_t kResults[] = {1, 1, 1, 1, 0, 2, 3, 0xff};
    for (auto &r : w.resultAnswers) r = Pick(rng, kResults);
    w.resultCall = 0;
    w.binFound = Chance(rng, 80);
    w.binOut = Chance(rng, 85) ? &w.bin : nullptr;
    w.rowCount = rng() % 5;
    for (auto &p : w.rowProps) p = Chance(rng, 75) ? &w.props[rng() % kProps] : nullptr;
    w.keyCount = rng() % (kKeys + 1);
    for (unsigned i = 0; i < kKeys; ++i) {
        w.keys[i] = {Chance(rng, 80) ? 0xac598eacu : (Chance(rng, 50) ? 0xac598eadu : 0xac598ea8u), rng(), i, rng()};
        static const uint8_t kFound[] = {1, 1, 1, 0, 2};
        w.resourceFound[i] = Pick(rng, kFound);
    }
    std::memset(w.holder, 0, sizeof(w.holder));
    const uint32_t held = rng() % 4 ? rng() % 64 : rng();
    std::memcpy(w.holder + 0xa, &held, 4);

    // the operand
    for (auto &b : w.param) b = uint8_t(rng());
    for (int i : {4, 5, 6, 0x12}) w.param[i] = uint8_t(Chance(rng, 92) ? rng() % 20 : 20 + rng() % 12); // local indices
    w.param[0xd] = uint8_t(rng() & ~(rng() % 2 ? 0x18 : 0)); // the definition flags half the time clear
    const uint32_t source = rng() % 5 < 2 ? 1u : (rng() % 2 ? rng() % 64 : rng());
    std::memcpy(w.param + 0xe, &source, 4);
    w.clockSeed = rng();
}

uint32_t gClock;
long __cdecl ImageClock() { return long(gClock); }
uint32_t ClockSeed(int, uint32_t) { return gClock; }
__time64_t __cdecl StandTime64(__time64_t *out)
{
    if (out) *out = 0;
    return 0;
}
int __cdecl StandLocalTime(struct tm *out, const __time64_t *)
{
    std::memset(out, 0, sizeof(*out));
    return 0;
}

struct Outcome {
    int32_t ret = -100;
    int32_t thrown = -1;
    bool trapped = false;
    std::vector<uint32_t> log;
    std::vector<int16_t> ids;  // a copy of the list after the run
    int32_t resume = 0;
    std::vector<int32_t> refs;
};

using Fn = int32_t(__thiscall *)(void *, void *, const uint8_t *);

Outcome Run(uint32_t seed, Fn original)
{
    Build(seed);
    gLog.clear();
    gClock = gW.clockSeed;
    Outcome o;
    try {
        if (original) o.ret = original(gW.object, &gW.elem, gW.param);
        else o.ret = nTSSG::cObjectPrimitivesBodies::MakeNewCharacter(gW.object, nullptr, &gW.elem, gW.param);
    } catch (short code) {
        o.thrown = code;
    } catch (TrapHit &) {
        o.trapped = true;
    }
    o.log = gLog;
    o.ids.assign(gW.ids.begin(), gW.ids.end());
    o.resume = gW.resume;
    for (const Fake *f : {&gW.outfits[0], &gW.outfits[1], &gW.outfits[2], &gW.outfits[3], &gW.props[0], &gW.props[1],
                          &gW.props[2], &gW.bin})
        o.refs.push_back(f->refs);
    return o;
}


} // namespace

// Verifies (lane 261126f): nTSSG::cObject's MakeNewCharacter 0x267ee0.
DIFF_TEST(SG_ObjectMakeNewCharacter, 0x267ee0)
{
    BuildTables();
    svcfx::AllocatorScope allocator;
    drawfx::Cells cells;
    cells.Set(0x10cc288, &gW.globals);  // TSGlobals: the simulator's globals
    cells.Set(0x10faf6c, &gW.persist);  // the persist system's cache
    cells.Set(0x10cc8ec, &gW.cas);      // Create-a-Sim's system service's cache
    cells.Set(0x10f519c, &gW.server);   // the message server's cache
    shape::CodePatch clock{0x1ba00bu, reinterpret_cast<const void *>(&ImageClock)};
    shape::CodePatch time{0x82fbf6u, reinterpret_cast<const void *>(&StandTime64)};
    shape::CodePatch localTime{0x82fb8cu, reinterpret_cast<const void *>(&StandLocalTime)};
    const auto savedClock = gRZRandomClockSeedOverride;
    gRZRandomClockSeedOverride = &ClockSeed;
    gLog.reserve(4096);

    const Fn original = ctx.Original<Fn>(0x267ee0);
    // every outcome the body has, reached by ours at least once
    const int32_t kOutcomes[] = {0, 1, 2, -8, -0x15, -0x37, -0x6c, -0x76, -0x7a, -0x94, -0x9e};
    unsigned reached[11] = {};
    unsigned failures = 0;
    for (uint32_t seed = 0; seed < 6000 && failures < 5; ++seed) {
        const Outcome a = Run(seed, original);
        const Outcome b = Run(seed, nullptr);
        ++ctx.cases;
        const int32_t outcome = b.thrown >= 0 ? -b.thrown : b.ret;
        for (unsigned i = 0; i < 11; ++i)
            if (outcome == kOutcomes[i]) ++reached[i];
        if (a.trapped || b.trapped) {
            ctx.Fail("seed %u: an unexpected slot was called (original %d, ours %d)", seed, int(a.trapped), int(b.trapped));
            ++failures;
            continue;
        }
        if (a.ret != b.ret || a.thrown != b.thrown) {
            ctx.Fail("seed %u: result %d / thrown %d, ours %d / %d", seed, a.ret, a.thrown, b.ret, b.thrown);
            ++failures;
        } else if (a.log != b.log) {
            size_t at = 0;
            while (at < a.log.size() && at < b.log.size() && a.log[at] == b.log[at]) ++at;
            ctx.Fail("seed %u: event log differs at word %u (%08x, ours %08x)", seed, unsigned(at),
                     at < a.log.size() ? a.log[at] : 0u, at < b.log.size() ? b.log[at] : 0u);
            ++failures;
        } else if (a.ids != b.ids) {
            ctx.Fail("seed %u: id list differs (%u ids, ours %u)", seed, unsigned(a.ids.size()), unsigned(b.ids.size()));
            ++failures;
        } else if (a.resume != b.resume) {
            ctx.Fail("seed %u: resume state %d, ours %d", seed, a.resume, b.resume);
            ++failures;
        } else if (a.refs != b.refs) {
            ctx.Fail("seed %u: reference counts differ", seed);
            ++failures;
        }
    }
    for (unsigned i = 0; i < 11; ++i)
        if (!reached[i]) ctx.Fail("outcome %d never reached", kOutcomes[i]);
    gRZRandomClockSeedOverride = savedClock;
    gW.ids.clear();  // its block goes back to the service while the scope stands
    gW.ids.shrink_to_fit();
}
