// Differential, round-trip and 4-way lifetime tests for the eleventh cTSObject slice (src/ts/cTSObjectSlice11.cpp,
// lane 261220r): Write (slot 3, 0x53ebf0), Read (slot 4, 0x53b0b0), WriteWithModel (slot 286, 0x53a990),
// ReadWithModel (slot 287, 0x53a430), and their four private helpers WriteMaterialOverrides (0x53f220),
// ReadPositionData (0x53c0a0), ReadSlots (0x53c850) and ReadMaterialOverrides (0x53c2f0).
//
// Each case builds identical real cTSObject instances on the host heap (with recording fakes for all external
// interfaces: streams, globals/object-def-table, tree stack, use counters, inventory cursor, string set, containment
// slots, scene model + effects extension with virtual-base Release, material catalog/entries, data tables, particle
// effect descriptors, and GZCOM). The allocator service cache (0x10c95d4) and RZMemory::Malloc/Free are routed to a
// single block-tracking allocator fake, and the image's CRT new/delete/new[]/delete[] (0x824632, 0x824624, 0x8252b1,
// 0x6c4b50) are patched to the host CRT so both sides share identical heaps and 4-way lifetime tests (original Read /
// our Read x original ~cTSObject / our ~cTSObject) verify zero allocator-service leaks and full ABI compatibility.
//
// Narrowings (docs/verification.md):
// - Positions and heights are finite values in the game's reachable tile range (no NaN / int32 overflow in float->fixed
//   conversion).
// - Saved counts (object array lengths, material override counts, skipped legacy short counts) are non-negative (as
//   written by Write; negative counts in ReadMaterialOverrides or Read's array resize would wrap unsigned / throw).
// - In Read (0x53b0b0), version 0x1b..0x67 skipped shorts are read without a temporary new[]/delete[] allocation on our
//   side, and ReadMaterialOverrides keeps its temporary MaterialList on the stack instead of CRT new(12)/delete; CRT
//   allocation counts are therefore not compared (only allocator-service blocks and observable side effects/state).
// - LoadInteractionTable (slot 88) compares instance and groupSource by their low bytes (matching slot 88's verified
//   uint8_t ABI).
// - Version 5/6 metadata swaps in Read verify the exact uint32_t values passed to SetOwner (0 then version); the fake
//   stream retains and releases the cRZVariant through AddRef/Release so both sides leave zero leaked variants.
#include "code_patch.h"
#include "vt_pairs.h"
#include "difftest.h"
#include "shape.h"

#include "cas/cTSMaterialBase.h"
#include "cas/cTSMaterialCatalog.h"
#include "cas/cTSModelMaterialEntry.h"
#include "gz/cIGZIStream.h"
#include "gz/cIGZOStream.h"
#include "gz/cIGZSerializable.h"
#include "gz/cIGZString.h"
#include "rz/RZMemory.h"
#include "rz/StaticGetters.h"
#include "rz/cGZAllocatorService.h"
#include "rz/cRZString.h"
#include "rz/cRZVariant.h"
#include "sg/EffectKeys.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cTSObject.h"
#include "ts/cTSParticleEffectDescriptor.h"

#include "hook/hooks.h"

#include <algorithm>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <new>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace {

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

uint32_t HashBytes(const void *data, size_t len)
{
    const auto *p = static_cast<const uint8_t *>(data);
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < len; ++i) h = (h ^ p[i]) * 16777619u;
    return h;
}

uint32_t HashStr(const char *s)
{
    if (!s) return 0xffffffffu;
    return HashBytes(s, std::strlen(s));
}

uint32_t FloatBits(float f)
{
    uint32_t bits = 0;
    std::memcpy(&bits, &f, 4);
    return bits;
}

// ---- Trace & deterministic RNG ----

std::vector<uint32_t> gTrace;
uint32_t gRng = 0;

uint32_t NextRng()
{
    gRng = gRng * 1664525u + 1013904223u;
    return gRng;
}

template <typename... Args> void Note(uint32_t tag, Args... args)
{
    gTrace.push_back(tag);
    (gTrace.push_back(static_cast<uint32_t>(args)), ...);
}

// ---- Tracked allocator service (0x10c95d4 / RZMemory) ----

std::set<void *> gLiveServiceBlocks;
void *gAllocatorVt[6];
struct FakeAllocator {
    void **vt = gAllocatorVt;
} gAllocator;

void *__fastcall AllocServiceAlloc(void *, void *, uint32_t bytes)
{
    void *const p = std::malloc(bytes ? bytes : 1);
    gLiveServiceBlocks.insert(p);
    return p;
}

void __fastcall AllocServiceFree(void *, void *, void *block)
{
    if (!block) return;
    const size_t erased = gLiveServiceBlocks.erase(block);
    if (erased == 0) Note(9999, 0xbadf00du);
    std::free(block);
}

void *__cdecl GameMallocStandIn(uint32_t bytes) { return AllocServiceAlloc(nullptr, nullptr, bytes); }
void __cdecl GameFreeStandIn(void *block) { AllocServiceFree(nullptr, nullptr, block); }

void *__cdecl CrtNew(size_t n) { return ::operator new(n); }
void __cdecl CrtDelete(void *p) { ::operator delete(p); }
void *__cdecl CrtNewArray(size_t n) { return ::operator new[](n); }
void __cdecl CrtDeleteArray(void *p) { ::operator delete[](p); }

// ---- Fake virtual-base objects (model & effects extension) ----

constexpr int32_t kVbTable[2] = {0, 8}; // base subobject at +4 + 8 = +0xc

struct FakeVbObject {
    void **vt = nullptr;         // +0x00
    const int32_t *vb = kVbTable; // +0x04
    uint32_t id = 0;             // +0x08
    void **baseVt = nullptr;     // +0x0c (cIGZUnknown virtual base)
    int32_t refs = 0;            // +0x10
};

void *gModelVt[136];
void *gEffectsVt[24];
void *gVbUnknownVt[4];

FakeVbObject gModel;
FakeVbObject gEffectsOnModel;
FakeVbObject gEffectsStandalone;

uint32_t __fastcall VbAddRef(void *base, void *)
{
    auto *const obj = reinterpret_cast<FakeVbObject *>(static_cast<uint8_t *>(base) - 0x0c);
    ++obj->refs;
    Note(101, obj->id, static_cast<uint32_t>(obj->refs));
    return static_cast<uint32_t>(obj->refs);
}

uint32_t __fastcall VbRelease(void *base, void *)
{
    auto *const obj = reinterpret_cast<FakeVbObject *>(static_cast<uint8_t *>(base) - 0x0c);
    --obj->refs;
    Note(102, obj->id, static_cast<uint32_t>(obj->refs));
    return static_cast<uint32_t>(obj->refs);
}

// ---- Streams (real cIGZOStream / cIGZIStream subclasses) ----

class FakeOutStream : public cIGZOStream {
public:
    std::vector<uint8_t> bytes;
    uint32_t errorCode = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t Flush() override { return 1; }
    uint32_t SetSint8(int8_t v) override { return PutRaw(&v, 1); }
    uint32_t SetUint8(uint8_t v) override { return PutRaw(&v, 1); }
    uint32_t SetSint16(int16_t v) override { return PutRaw(&v, 2); }
    uint32_t SetUint16(uint16_t v) override { return PutRaw(&v, 2); }
    uint32_t SetSint32(int32_t v) override { return PutRaw(&v, 4); }
    uint32_t SetUint32(uint32_t v) override { return PutRaw(&v, 4); }
    uint32_t SetSint64(int64_t v) override { return PutRaw(&v, 8); }
    uint32_t SetUint64(uint64_t v) override { return PutRaw(&v, 8); }
    uint32_t SetFloat32(float v) override { return PutRaw(&v, 4); }
    uint32_t SetFloat64(double v) override { return PutRaw(&v, 8); }
    uint8_t SetRZCharStr(const char *s) override
    {
        const uint32_t len = s ? static_cast<uint32_t>(std::strlen(s)) : 0;
        PutRaw(&len, 4);
        if (len) PutRaw(s, len);
        return 1;
    }
    uint32_t SetGZStr(const cIGZString *text) override
    {
        const uint32_t len = text ? text->Strlen() : 0;
        PutRaw(&len, 4);
        if (len) PutRaw(text->Data(), len);
        return 1;
    }
    uint32_t SetGZSerializable(cIGZSerializable *) override { return 0; }
    uint32_t SetVoid(const void *data, uint32_t size) override { return PutRaw(data, size); }
    uint32_t GetError() override
    {
        Note(218, errorCode & 0xffu);
        return errorCode;
    }
    void *SetOwner(cIGZVariant *) override { return nullptr; }
    cIGZVariant *GetOwner() override { return nullptr; }
    bool SetByteOrder(uint32_t) override { return true; }
    bool Reset() override
    {
        bytes.clear();
        return true;
    }

private:
    uint32_t PutRaw(const void *p, size_t n)
    {
        const auto *b = static_cast<const uint8_t *>(p);
        bytes.insert(bytes.end(), b, b + n);
        return 1;
    }
};

class FakeInStream : public cIGZIStream {
public:
    std::vector<uint8_t> bytes;
    size_t pos = 0;
    uint32_t errorCode = 0;
    cIGZVariant *owner = nullptr;

    ~FakeInStream() override
    {
        if (owner) owner->Release();
    }

    void SetVersion(uint32_t version)
    {
        auto *const v = new cRZVariant(version);
        v->AddRef();
        if (owner) owner->Release();
        owner = v;
    }

    template <typename T> void Push(T value)
    {
        const auto *b = reinterpret_cast<const uint8_t *>(&value);
        bytes.insert(bytes.end(), b, b + sizeof(T));
    }

    void PushGZStr(const std::string &s)
    {
        Push<uint32_t>(static_cast<uint32_t>(s.size()));
        bytes.insert(bytes.end(), s.begin(), s.end());
    }

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t Skip(uint32_t count) override
    {
        pos = (std::min)(bytes.size(), pos + count);
        return 1;
    }
    bool GetSint8(int8_t *v) override { return ReadRaw(v, 1); }
    bool GetUint8(uint8_t *v) override { return ReadRaw(v, 1); }
    bool GetSint16(int16_t *v) override { return ReadRaw(v, 2); }
    bool GetUint16(uint16_t *v) override { return ReadRaw(v, 2); }
    bool GetSint32(int32_t *v) override { return ReadRaw(v, 4); }
    bool GetUint32(uint32_t *v) override { return ReadRaw(v, 4); }
    bool GetSint64(int64_t *v) override { return ReadRaw(v, 8); }
    bool GetUint64(uint64_t *v) override { return ReadRaw(v, 8); }
    bool GetFloat32(float *v) override { return ReadRaw(v, 4); }
    bool GetFloat64(double *v) override { return ReadRaw(v, 8); }
    uint8_t GetRZCharStr(char *buf, uint32_t size) override
    {
        uint32_t len = 0;
        if (!ReadRaw(&len, 4)) return 0;
        const uint32_t take = (std::min)(len, size ? size - 1 : 0u);
        if (take) ReadRaw(buf, take);
        if (len > take) Skip(len - take);
        if (size) buf[take] = '\0';
        return 1;
    }
    uint8_t GetGZStr(cIGZString *text) override
    {
        uint32_t len = 0;
        if (!ReadRaw(&len, 4)) return 0;
        std::string s(len, '\0');
        if (len) ReadRaw(s.data(), len);
        text->FromChar(s.c_str(), len);
        return 1;
    }
    uint32_t GetGZSerializable(cIGZSerializable *) override { return 0; }
    uint32_t GetVoid(void *data, uint32_t size) override { return ReadRaw(data, size) ? 1u : 0u; }
    uint32_t GetError() override
    {
        Note(318, errorCode & 0xffu);
        return errorCode;
    }
    void *SetOwner(cIGZVariant *newOwner) override
    {
        Note(319, newOwner ? *newOwner->AsUint32Ref() : 0xdead0000u);
        if (newOwner) newOwner->AddRef();
        if (owner) owner->Release();
        owner = newOwner;
        return &owner;
    }
    cIGZVariant *GetOwner() override
    {
        Note(320);
        return owner;
    }
    bool SetByteOrder(uint32_t) override { return true; }
    bool Reset() override
    {
        pos = 0;
        return true;
    }

private:
    bool ReadRaw(void *dst, size_t n)
    {
        if (pos + n > bytes.size()) {
            std::memset(dst, 0, n);
            return false;
        }
        std::memcpy(dst, bytes.data() + pos, n);
        pos += n;
        return true;
    }
};

// ---- Fakes for external objects ----

struct FakeSlot {
    void **vt = nullptr;
    int32_t id = 0;
    int16_t occupant = 0;
    int32_t refs = 0;
};

struct FakeMaterialBase {
    void **vt = nullptr;
    std::string name;
};

struct FakeMaterialEntry {
    void **vt = nullptr;
    int32_t id = 0;
    int32_t refs = 0;
    std::string modelName;
    std::string subsetName;
    FakeMaterialBase base;
};

struct FakeSimple {
    void **vt = nullptr;
    int32_t refs = 1;
};

void *gObjVt[360];
void *gTreeSimVt[50];
void *gGlobalsVt[30];
void *gDefTableVt[40];
void *gTreeStackVt[16];
void *gUseCountersVt[12];
void *gInvCursorVt[10];
void *gStringSetVt[38];
void *gSlotVt[12];
void *gParticleDescVt[8];
void *gMatEntryVt[14];
void *gMatBaseVt[16];
void *gMatCatalogVt[14];
void *gDataTablesVt[38];
void *gDataTablesSerialVt[6];
void *gComVt[8];
void *gSelectorVt[64];
void *gSimpleCountedVt[8];

FakeSimple gGlobals;
FakeSimple gDummyGate;
FakeSimple gDummyServiceC;
FakeSimple gDefTable;
FakeSimple gBehaviorFinder;
FakeSimple gXmtoSelector;
FakeSimple gOtherSelector;
FakeSimple gTreeStack;
FakeSimple gUseCounters;
FakeSimple gInvCursor;
FakeSimple gStringSet;
FakeSimple gParticleDesc;
FakeSimple gMatCatalog;
FakeSimple gDataTables;
FakeSimple gDataTablesSerial;
FakeSimple gCom;

constexpr size_t kSlotPoolSize = 16;
FakeSlot gSlotPool[kSlotPoolSize];
size_t gNextPoolSlot = 0;

constexpr size_t kMatPoolSize = 8;
FakeMaterialEntry gMatPool[kMatPoolSize];

struct CaseConfig {
    bool hasModel = false;
    bool hasModelEffects = false;
    bool modelWriteOk = true;
    bool modelReadOk = true;
    bool hasCatalog = true;
    uint32_t containerSlotCount = 0;
    std::vector<cRZString> stringSetReadTexts;
    std::vector<std::string> stringSetWritten;
    std::vector<int> catalogCandidates; // indices into gMatPool (-1 => nullptr)
    cTSObject *activeObj = nullptr;
} gCfg;

// ---- Object vtable fakes ----

uint32_t __fastcall ObjFindModelInterface(void *, void *, uint32_t clsid, uint32_t iid, void **out)
{
    Note(1009, clsid, iid);
    if (!gCfg.hasModel) return 0;
    ++gModel.refs;
    *out = &gModel;
    return 1;
}

void __fastcall ObjSetAttribute(void *self, void *, uint32_t index, uint32_t value)
{
    Note(1014, index, value & 0xffffu);
    auto *const obj = static_cast<cTSObject *>(self);
    const uint16_t i = static_cast<uint16_t>(index);
    if (i < 0x72) obj->mData[i] = static_cast<uint16_t>(value);
}

int32_t *__fastcall ObjGetFixedPosition(void *self, void *)
{
    Note(1033);
    return static_cast<cTSObject *>(self)->mPosition;
}

int16_t __fastcall ObjGetCategory(void *self, void *)
{
    Note(1036);
    return static_cast<int16_t>(static_cast<cTSObject *>(self)->mLevel);
}

uint32_t __fastcall ObjSetLevel(void *self, void *, uint32_t level)
{
    Note(1037, level);
    auto *const obj = static_cast<cTSObject *>(self);
    obj->mLevel = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(level)));
    return obj->mLevel;
}

uint32_t __fastcall ObjGetSlotCount(void *self, void *)
{
    Note(1066);
    return static_cast<cTSObject *>(self)->mSlots.Size();
}

uint32_t __fastcall ObjGetContainerSlotCount(void *, void *)
{
    Note(1067);
    return gCfg.containerSlotCount;
}

bool __fastcall ObjLoadInteractionTable(void *, void *, uint8_t instance, uint8_t groupSource, uint32_t msgData)
{
    Note(1088, instance, groupSource, msgData);
    return true;
}

void *__fastcall ObjGetUseCounters(void *, void *)
{
    Note(1109);
    return &gUseCounters;
}

bool __fastcall ObjWriteAlarms(void *, void *, cIGZOStream *stream)
{
    Note(1305);
    stream->SetUint32(0xa1a2a3a4u);
    return true;
}

bool __fastcall ObjReadAlarms(void *, void *, cIGZIStream *stream)
{
    uint32_t marker = 0;
    stream->GetUint32(&marker);
    Note(1306, marker);
    return true;
}

void *__fastcall ObjGetDataTables(void *, void *)
{
    Note(1307);
    return &gDataTables;
}

void *__fastcall TreeSimGetStack(void *, void *)
{
    Note(1404);
    return &gTreeStack;
}

// ---- External interface fakes ----

uint32_t __fastcall SimpleAddRef(void *self, void *)
{
    auto *const s = static_cast<FakeSimple *>(self);
    return static_cast<uint32_t>(++s->refs);
}

uint32_t __fastcall SimpleRelease(void *self, void *)
{
    auto *const s = static_cast<FakeSimple *>(self);
    return static_cast<uint32_t>(--s->refs);
}

void *__fastcall GlobalsGetSimulator(void *, void *)
{
    return &gDummyGate;
}

void *__fastcall GlobalsGetObjectDefTable(void *, void *)
{
    Note(2024);
    return &gDefTable;
}

void *__fastcall DefTableGetBehaviorFinder(void *, void *)
{
    Note(2103);
    return &gBehaviorFinder;
}

void *__fastcall DefTableGetXmtoSelector(void *, void *)
{
    Note(2137);
    return &gXmtoSelector;
}

uint8_t __fastcall TreeStackWrite(void *, void *, cIGZOStream *stream, void *finder)
{
    Note(2211, finder == &gBehaviorFinder ? 1u : 0u);
    stream->SetUint32(0x57ac1111u);
    return 1;
}

uint8_t __fastcall TreeStackRead(void *, void *, cIGZIStream *stream, void *finder, uint32_t defaultWord)
{
    uint32_t marker = 0;
    stream->GetUint32(&marker);
    Note(2212, finder == &gBehaviorFinder ? 1u : 0u, defaultWord, marker);
    return 1;
}

bool __fastcall UseCountersWrite(void *, void *, cIGZOStream *stream, uint32_t person)
{
    Note(2303, person);
    stream->SetUint32(0x0c001234u);
    return true;
}

bool __fastcall UseCountersRead(void *, void *, cIGZIStream *stream, uint32_t person)
{
    const uint32_t ver = stream->GetOwner() ? *stream->GetOwner()->AsUint32Ref() : 0xbad00000u;
    uint32_t marker = 0;
    stream->GetUint32(&marker);
    Note(2304, person, ver, marker);
    return true;
}

bool __fastcall InvCursorWrite(void *, void *, cIGZOStream *stream)
{
    Note(2403);
    stream->SetUint32(0x14700001u);
    return true;
}

bool __fastcall InvCursorRead(void *, void *, cIGZIStream *stream)
{
    uint32_t marker = 0;
    stream->GetUint32(&marker);
    Note(2404, marker);
    return true;
}

uint32_t __fastcall StringSetGetCount(void *, void *, int32_t lang)
{
    Note(2505, static_cast<uint32_t>(lang));
    return static_cast<uint32_t>(gCfg.stringSetReadTexts.size());
}

const cRZString *__fastcall StringSetGetString(void *, void *, uint32_t idx, int32_t lang)
{
    Note(2506, idx, static_cast<uint32_t>(lang));
    return &gCfg.stringSetReadTexts[idx];
}

void __fastcall StringSetSetString(void *, void *, const cIGZString *text, uint32_t idx, int32_t lang)
{
    const char *const s = text ? text->ToChar() : "";
    Note(2510, idx, static_cast<uint32_t>(lang), HashStr(s));
    if (gCfg.stringSetWritten.size() <= idx) gCfg.stringSetWritten.resize(idx + 1);
    gCfg.stringSetWritten[idx] = s;
}

uint32_t __fastcall SlotAddRef(void *self, void *)
{
    auto *const s = static_cast<FakeSlot *>(self);
    ++s->refs;
    Note(2601, static_cast<uint32_t>(s->id), static_cast<uint32_t>(s->refs));
    return static_cast<uint32_t>(s->refs);
}

uint32_t __fastcall SlotRelease(void *self, void *)
{
    auto *const s = static_cast<FakeSlot *>(self);
    --s->refs;
    Note(2602, static_cast<uint32_t>(s->id), static_cast<uint32_t>(s->refs));
    return static_cast<uint32_t>(s->refs);
}

int16_t __fastcall SlotGetOccupantId(void *self, void *)
{
    auto *const s = static_cast<FakeSlot *>(self);
    Note(2604, static_cast<uint32_t>(s->id), static_cast<uint16_t>(s->occupant));
    return s->occupant;
}

void __fastcall SlotSetOccupantId(void *self, void *, int16_t id)
{
    auto *const s = static_cast<FakeSlot *>(self);
    s->occupant = id;
    Note(2608, static_cast<uint32_t>(s->id), static_cast<uint16_t>(id));
}

bool __fastcall ModelFindExtension(void *, void *, uint32_t iid, void **out, void *start)
{
    Note(2724, iid, start ? 1u : 0u);
    if (!gCfg.hasModelEffects) {
        *out = nullptr;
        return false;
    }
    ++gEffectsOnModel.refs;
    *out = &gEffectsOnModel;
    return true;
}

uint8_t __fastcall ModelWriteState(void *, void *, cIGZOStream *stream)
{
    Note(27100);
    stream->SetUint32(0x30de1001u);
    return gCfg.modelWriteOk ? 1u : 0u;
}

uint8_t __fastcall ModelReadState(void *, void *, cIGZIStream *stream, uint32_t version)
{
    uint32_t marker = 0;
    stream->GetUint32(&marker);
    Note(27101, version, marker);
    return gCfg.modelReadOk ? 1u : 0u;
}

void __fastcall EffectsReadRecords(void *self, void *, cIGZIStream *stream)
{
    auto *const ext = static_cast<FakeVbObject *>(self);
    uint32_t marker = 0;
    stream->GetUint32(&marker);
    Note(2818, ext->id, marker);
}

void __fastcall EffectsWriteRecords(void *self, void *, cIGZOStream *stream)
{
    auto *const ext = static_cast<FakeVbObject *>(self);
    Note(2819, ext->id);
    stream->SetUint32(0xefec1234u);
}

bool __fastcall ParticleDescRead(void *, void *, cIGZIStream *stream)
{
    uint32_t marker = 0;
    stream->GetUint32(&marker);
    Note(2904, marker);
    return true;
}

uint32_t __fastcall MatEntryAddRef(void *self, void *)
{
    auto *const e = static_cast<FakeMaterialEntry *>(self);
    ++e->refs;
    Note(3001, static_cast<uint32_t>(e->id), static_cast<uint32_t>(e->refs));
    return static_cast<uint32_t>(e->refs);
}

uint32_t __fastcall MatEntryRelease(void *self, void *)
{
    auto *const e = static_cast<FakeMaterialEntry *>(self);
    --e->refs;
    Note(3002, static_cast<uint32_t>(e->id), static_cast<uint32_t>(e->refs));
    return static_cast<uint32_t>(e->refs);
}

void *__fastcall MatEntryGetBase(void *self, void *)
{
    auto *const e = static_cast<FakeMaterialEntry *>(self);
    Note(3003, static_cast<uint32_t>(e->id));
    return &e->base;
}

GZString *__fastcall MatEntryGetModelName(void *self, void *, GZString *out)
{
    auto *const e = static_cast<FakeMaterialEntry *>(self);
    Note(3005, static_cast<uint32_t>(e->id));
    return ::new (out) GZString(e->modelName.c_str(), e->modelName.size());
}

GZString *__fastcall MatEntryGetSubsetName(void *self, void *, GZString *out)
{
    auto *const e = static_cast<FakeMaterialEntry *>(self);
    Note(3006, static_cast<uint32_t>(e->id));
    return ::new (out) GZString(e->subsetName.c_str(), e->subsetName.size());
}

const char *__fastcall MatBaseGetName(void *self, void *)
{
    auto *const b = static_cast<FakeMaterialBase *>(self);
    Note(3013, HashStr(b->name.c_str()));
    return b->name.c_str();
}

void __fastcall MatCatalogGetByName(void *, void *, MaterialList *out, const std::string &name,
                                    const std::string *subsetFilter, const uint32_t *keyFilter)
{
    Note(3108, HashStr(name.c_str()), subsetFilter ? HashStr(subsetFilter->c_str()) : 0u, keyFilter ? 1u : 0u);
    out->Clear();
    for (int idx : gCfg.catalogCandidates) {
        if (idx < 0)
            out->PushBack(nullptr);
        else
            out->PushBack(&gMatPool[idx]);
    }
}

void __fastcall DataTablesSetDirty(void *, void *, uint32_t dirty)
{
    Note(3215, dirty);
}

void *__fastcall DataTablesGetSerializable(void *, void *)
{
    Note(3236);
    return &gDataTablesSerial;
}

bool __fastcall DataTablesSerialWrite(void *, void *, cIGZOStream *stream)
{
    Note(3303);
    stream->SetUint32(0xda7a0001u);
    return true;
}

bool __fastcall DataTablesSerialRead(void *, void *, cIGZIStream *stream)
{
    uint32_t marker = 0;
    stream->GetUint32(&marker);
    Note(3304, marker);
    return true;
}

bool __fastcall ComGetClassObject(void *, void *, uint32_t clsid, uint32_t iid, void **out)
{
    Note(3403, clsid, iid);
    if (clsid == 0xfba4da53u && iid == 0xfba4da4du) {
        FakeSlot &slot = gSlotPool[gNextPoolSlot++ % kSlotPoolSize];
        ++slot.refs;
        *out = &slot;
        return true;
    }
    if (clsid == cTSParticleEffectDescriptor::kClass && iid == cTSParticleEffectDescriptor::kClass) {
        ++gParticleDesc.refs;
        *out = &gParticleDesc;
        return true;
    }
    if (clsid == 0xabb263dau && iid == 0xbb263d5u) {
        ++gEffectsStandalone.refs;
        *out = &gEffectsStandalone;
        return true;
    }
    *out = nullptr;
    return false;
}

cIGZCOM *__cdecl GZCOMStandIn()
{
    Note(3500);
    return reinterpret_cast<cIGZCOM *>(&gCom);
}

nGZSceneGraph::cITSEffectsExtension *__cdecl EffectManagerOfStandIn(nGZSceneGraph::cICompositionTreeNode *node)
{
    Note(3501, node == reinterpret_cast<void *>(&gModel) ? 1u : 0u);
    return reinterpret_cast<nGZSceneGraph::cITSEffectsExtension *>(&gEffectsOnModel);
}

void __fastcall SelectorReleaseLoadRef(void *, void *) { Note(3661); }

void SetUpVtables()
{
    static bool done = false;
    if (done) return;
    done = true;

    Set(gAllocatorVt, 3, &AllocServiceAlloc);
    Set(gAllocatorVt, 4, &AllocServiceFree);

    Set(gVbUnknownVt, 1, &VbAddRef);
    Set(gVbUnknownVt, 2, &VbRelease);

    Set(gObjVt, 9, &ObjFindModelInterface);
    Set(gObjVt, 14, &ObjSetAttribute);
    Set(gObjVt, 33, &ObjGetFixedPosition);
    Set(gObjVt, 36, &ObjGetCategory);
    Set(gObjVt, 37, &ObjSetLevel);
    Set(gObjVt, 66, &ObjGetSlotCount);
    Set(gObjVt, 67, &ObjGetContainerSlotCount);
    Set(gObjVt, 88, &ObjLoadInteractionTable);
    Set(gObjVt, 109, &ObjGetUseCounters);
    Set(gObjVt, 305, &ObjWriteAlarms);
    Set(gObjVt, 306, &ObjReadAlarms);
    Set(gObjVt, 307, &ObjGetDataTables);

    Set(gTreeSimVt, 4, &TreeSimGetStack);

    Set(gGlobalsVt, 1, &SimpleAddRef);
    Set(gGlobalsVt, 2, &SimpleRelease);
    Set(gGlobalsVt, 3, &GlobalsGetSimulator);
    Set(gGlobalsVt, 24, &GlobalsGetObjectDefTable);

    Set(gSimpleCountedVt, 1, &SimpleAddRef);
    Set(gSimpleCountedVt, 2, &SimpleRelease);

    Set(gDefTableVt, 3, &DefTableGetBehaviorFinder);
    Set(gDefTableVt, 37, &DefTableGetXmtoSelector);

    Set(gTreeStackVt, 11, &TreeStackWrite);
    Set(gTreeStackVt, 12, &TreeStackRead);

    Set(gUseCountersVt, 3, &UseCountersWrite);
    Set(gUseCountersVt, 4, &UseCountersRead);

    Set(gInvCursorVt, 1, &SimpleAddRef);
    Set(gInvCursorVt, 2, &SimpleRelease);
    Set(gInvCursorVt, 3, &InvCursorWrite);
    Set(gInvCursorVt, 4, &InvCursorRead);

    Set(gStringSetVt, 1, &SimpleAddRef);
    Set(gStringSetVt, 2, &SimpleRelease);
    Set(gStringSetVt, 5, &StringSetGetCount);
    Set(gStringSetVt, 6, &StringSetGetString);
    Set(gStringSetVt, 10, &StringSetSetString);

    Set(gSlotVt, 1, &SlotAddRef);
    Set(gSlotVt, 2, &SlotRelease);
    Set(gSlotVt, 4, &SlotGetOccupantId);
    Set(gSlotVt, 8, &SlotSetOccupantId);

    Set(gModelVt, 24, &ModelFindExtension);
    Set(gModelVt, 100, &ModelWriteState);
    Set(gModelVt, 101, &ModelReadState);

    Set(gEffectsVt, 18, &EffectsReadRecords);
    Set(gEffectsVt, 19, &EffectsWriteRecords);

    Set(gParticleDescVt, 1, &SimpleAddRef);
    Set(gParticleDescVt, 2, &SimpleRelease);
    Set(gParticleDescVt, 4, &ParticleDescRead);

    Set(gMatEntryVt, 1, &MatEntryAddRef);
    Set(gMatEntryVt, 2, &MatEntryRelease);
    Set(gMatEntryVt, 3, &MatEntryGetBase);
    Set(gMatEntryVt, 5, &MatEntryGetModelName);
    Set(gMatEntryVt, 6, &MatEntryGetSubsetName);

    Set(gMatBaseVt, 13, &MatBaseGetName);
    Set(gMatCatalogVt, 8, &MatCatalogGetByName);

    Set(gDataTablesVt, 1, &SimpleAddRef);
    Set(gDataTablesVt, 2, &SimpleRelease);
    Set(gDataTablesVt, 15, &DataTablesSetDirty);
    Set(gDataTablesVt, 36, &DataTablesGetSerializable);

    Set(gDataTablesSerialVt, 3, &DataTablesSerialWrite);
    Set(gDataTablesSerialVt, 4, &DataTablesSerialRead);

    Set(gComVt, 3, &ComGetClassObject);

    Set(gSelectorVt, 1, &SimpleAddRef);
    Set(gSelectorVt, 2, &SimpleRelease);
    Set(gSelectorVt, 61, &SelectorReleaseLoadRef);
}

// ---- RAII harness guarding all global image cells & patches ----

struct ImageCell {
    void **cell;
    void *saved;
    ImageCell(difftest::Context &ctx, uint32_t rva, void *value) : cell(ctx.image.At<void *>(rva)), saved(*cell)
    {
        *cell = value;
    }
    ~ImageCell() { *cell = saved; }
    ImageCell(const ImageCell &) = delete;
    ImageCell &operator=(const ImageCell &) = delete;
};

struct Harness {
    ImageCell framework;
    ImageCell tsGlobals;
    ImageCell serviceC;
    ImageCell debugService;
    ImageCell matCatalog;
    ImageCell allocCache;
    int32_t *allocGuard;
    int32_t savedAllocGuard;
    shape::StandIn mallocs{0x1be3b0, &RZMemory::Malloc, &GameMallocStandIn};
    shape::StandIn frees{0x1be3a1, &RZMemory::Free, &GameFreeStandIn};
    shape::StandIn com{0x1ae18d, &GZCOM, &GZCOMStandIn};
    shape::StandIn effectMgr{0xb3c1d0, &nTSSG::EffectManagerOf, &EffectManagerOfStandIn};
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&CrtNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&CrtDelete)};
    shape::CodePatch gameNewArr{0x8252b1, shape::CodeOf(&CrtNewArray)};
    shape::CodePatch gameDeleteArr{0x6c4b50, shape::CodeOf(&CrtDeleteArray)};

    explicit Harness(difftest::Context &ctx)
        : framework(ctx, 0x10c9378, nullptr), tsGlobals(ctx, 0x10cc288, &gGlobals),
          serviceC(ctx, 0x10cc290, &gDummyServiceC), debugService(ctx, 0x10cc294, nullptr),
          matCatalog(ctx, 0x10faf7c, &gMatCatalog), allocCache(ctx, 0x10c95d4, &gAllocator),
          allocGuard(ctx.image.At<int32_t>(0x10c95d8)), savedAllocGuard(*allocGuard)
    {
        SetUpVtables();
        gGlobals = {gGlobalsVt, 5};
        gDummyGate = {gSimpleCountedVt, 5};
        gDummyServiceC = {gSimpleCountedVt, 5};
        *allocGuard = INT32_MIN;
    }
    ~Harness() { *allocGuard = savedAllocGuard; }
    Harness(const Harness &) = delete;
    Harness &operator=(const Harness &) = delete;
};

void ResetFakes(Harness &h, bool useCatalog)
{
    gTrace.clear();
    gCfg = CaseConfig{};
    gCfg.hasCatalog = useCatalog;
    *h.matCatalog.cell = useCatalog ? static_cast<void *>(&gMatCatalog) : nullptr;
    gGlobals = {gGlobalsVt, 5};
    gDummyGate = {gSimpleCountedVt, 5};
    gDummyServiceC = {gSimpleCountedVt, 5};
    gDefTable = {gDefTableVt, 1};
    gBehaviorFinder = {nullptr, 1};
    gXmtoSelector = {gSelectorVt, 5};
    gOtherSelector = {gSelectorVt, 5};
    gTreeStack = {gTreeStackVt, 1};
    gUseCounters = {gUseCountersVt, 1};
    gInvCursor = {gInvCursorVt, 5};
    gStringSet = {gStringSetVt, 5};
    gParticleDesc = {gParticleDescVt, 5};
    gMatCatalog = {gMatCatalogVt, 1};
    gDataTables = {gDataTablesVt, 5};
    gDataTablesSerial = {gDataTablesSerialVt, 1};
    gCom = {gComVt, 1};

    gModel = {gModelVt, kVbTable, 1, gVbUnknownVt, 5};
    gEffectsOnModel = {gEffectsVt, kVbTable, 2, gVbUnknownVt, 5};
    gEffectsStandalone = {gEffectsVt, kVbTable, 3, gVbUnknownVt, 5};

    gNextPoolSlot = 0;
    for (size_t i = 0; i < kSlotPoolSize; ++i) {
        gSlotPool[i] = {gSlotVt, static_cast<int32_t>(i), static_cast<int16_t>(10 + i), 5};
    }

    static const char *const kModels[kMatPoolSize] = {
        "chair",
        "tableLongModelNamePastInlineBuffer",
        "lamp",
        "sofa",
        "bed_cres",
        "counterLongModelNameForHeapAlloc",
        "desk",
        "shelf",
    };
    static const char *const kSubsets[kMatPoolSize] = {
        "wood",
        "fabricLongSubsetNamePastInline",
        "shade",
        "cushion",
        "frame",
        "topLongSubsetNameForHeapAlloc",
        "metal",
        "glass",
    };
    static const char *const kMaterials[kMatPoolSize] = {
        "pine_clean",
        "velvetRedLongMaterialNamePastInline",
        "brass_lit",
        "Linen_Clean",
        "linen_clean",
        "graniteLongMaterialNameForHeap",
        "chrome_dirty",
        "clear_glass",
    };
    for (size_t i = 0; i < kMatPoolSize; ++i) {
        gMatPool[i].vt = gMatEntryVt;
        gMatPool[i].id = static_cast<int32_t>(i);
        gMatPool[i].refs = 5;
        gMatPool[i].modelName = kModels[i];
        gMatPool[i].subsetName = kSubsets[i];
        gMatPool[i].base.vt = gMatBaseVt;
        gMatPool[i].base.name = kMaterials[i];
    }
}

// ---- Scoped real cTSObject ----

struct TestObject {
    alignas(16) uint8_t storage[sizeof(cTSObject)];
    cTSObject *obj = nullptr;

    TestObject()
    {
        std::memset(storage, 0, sizeof(storage));
        obj = ::new (storage) cTSObject();
        std::memcpy(obj, &gObjVtPtr, 4);
        std::memcpy(static_cast<cEdithObject *>(obj), &gTreeSimVtPtr, 4);
        obj->mContext = reinterpret_cast<cITSGlobals *>(&gGlobals);
        obj->mInventoryCursor = reinterpret_cast<cITSInventoryToken *>(&gInvCursor);
        obj->mStringSet = reinterpret_cast<cITSStringSet *>(&gStringSet);
        obj->mSelector = reinterpret_cast<cITSObjectSelector *>(&gOtherSelector);
    }

    ~TestObject()
    {
        if (obj) DestroyWithOurs();
    }

    void DestroyWithOurs()
    {
        if (!obj) return;
        obj->cTSObject::~cTSObject();
        obj = nullptr;
    }

    void DestroyWithOriginal(difftest::Context &ctx)
    {
        if (!obj) return;
        using DtorFn = void(__thiscall *)(void *);
        ctx.Original<DtorFn>(0x52cef0)(obj);
        obj = nullptr;
    }

    TestObject(const TestObject &) = delete;
    TestObject &operator=(const TestObject &) = delete;

    static inline void *gObjVtPtr = gObjVt;
    static inline void *gTreeSimVtPtr = gTreeSimVt;
};

// Snapshots the full observable state of a cTSObject + fake pools after a call.
struct ObjectSnapshot {
    uint32_t ret = 0;
    std::vector<uint32_t> trace;
    std::vector<uint8_t> outBytes;
    size_t inPos = 0;

    int32_t pos[2] = {};
    uint32_t level = 0;
    uint16_t objectId = 0;
    uint32_t stateFlags = 0;
    uint16_t secondaryFlags = 0;
    uint32_t standingHeightBits = 0;
    uint32_t heightOffsetBits = 0;
    uint32_t unid284 = 0;
    uint32_t unid194 = 0;
    uint16_t companionId = 0;
    uint16_t temps[8] = {};
    uint16_t data[0x72] = {};
    uint8_t invEntry[16] = {};
    std::vector<uint16_t> owner1;
    std::vector<uint16_t> owner2;
    std::vector<std::vector<int16_t>> objArrays;
    std::vector<int16_t> objCursors;
    std::vector<std::pair<int32_t, int16_t>> slots;
    std::vector<std::pair<std::string, int32_t>> materials;
    std::vector<std::string> stringSetWritten;
    std::vector<int32_t> matRefs;
    std::vector<int32_t> slotRefs;
    int32_t vbRefs[3] = {};
    int32_t particleRefs = 0;
    std::map<int16_t, int16_t> idMap;

    bool operator==(const ObjectSnapshot &) const = default;
};

ObjectSnapshot Capture(const cTSObject *obj, uint32_t ret, const std::vector<uint8_t> *outBytes = nullptr,
                       size_t inPos = 0, const std::map<int16_t, int16_t> *idMap = nullptr)
{
    ObjectSnapshot s;
    s.ret = ret;
    s.trace = gTrace;
    if (outBytes) s.outBytes = *outBytes;
    s.inPos = inPos;
    s.pos[0] = obj->mPosition[0];
    s.pos[1] = obj->mPosition[1];
    s.level = obj->mLevel;
    s.objectId = obj->mObjectId;
    s.stateFlags = obj->mStateFlags;
    s.secondaryFlags = obj->mSecondaryFlags;
    s.standingHeightBits = FloatBits(obj->mStandingHeight);
    s.heightOffsetBits = FloatBits(obj->mHeightOffset);
    s.unid284 = obj->mObjectGroupId;
    s.unid194 = obj->mUnidentified194;
    s.companionId = obj->mCompanionObjectId;
    std::memcpy(s.temps, obj->mTemps, sizeof(s.temps));
    std::memcpy(s.data, obj->mData, sizeof(s.data));
    std::memcpy(s.invEntry, obj->mInventoryEntry, sizeof(s.invEntry));
    if (obj->mOwnerTable1 && obj->mOwnerTable1Count > 0)
        s.owner1.assign(obj->mOwnerTable1, obj->mOwnerTable1 + obj->mOwnerTable1Count);
    if (obj->mOwnerTable2 && obj->mOwnerTable2Count > 0)
        s.owner2.assign(obj->mOwnerTable2, obj->mOwnerTable2 + obj->mOwnerTable2Count);
    for (const auto &arr : obj->mObjectArrays) s.objArrays.emplace_back(arr.begin(), arr.end());
    s.objCursors = obj->mObjectArrayCursors;
    for (void *const *p = obj->mSlots.mFirst; p != obj->mSlots.mLast; ++p) {
        auto *const slot = static_cast<FakeSlot *>(*p);
        s.slots.push_back({slot ? slot->id : -1, slot ? slot->occupant : int16_t{0}});
    }
    for (const auto &[k, v] : obj->mMaterialOverrides) {
        auto *const entry = reinterpret_cast<FakeMaterialEntry *>(v.Get());
        s.materials.push_back({k.mString, entry ? entry->id : -1});
    }
    s.stringSetWritten = gCfg.stringSetWritten;
    for (size_t i = 0; i < kMatPoolSize; ++i) s.matRefs.push_back(gMatPool[i].refs);
    for (size_t i = 0; i < kSlotPoolSize; ++i) s.slotRefs.push_back(gSlotPool[i].refs);
    s.vbRefs[0] = gModel.refs;
    s.vbRefs[1] = gEffectsOnModel.refs;
    s.vbRefs[2] = gEffectsStandalone.refs;
    s.particleRefs = gParticleDesc.refs;
    if (idMap) s.idMap = *idMap;
    return s;
}

void ReportSnapshotDiff(difftest::Context &ctx, const char *name, uint32_t seed, const ObjectSnapshot &a,
                        const ObjectSnapshot &b)
{
    if (a.ret != b.ret)
        ctx.Fail("%s seed %u: ret 0x%x != 0x%x", name, seed, a.ret, b.ret);
    else if (a.trace != b.trace) {
        size_t i = 0;
        while (i < a.trace.size() && i < b.trace.size() && a.trace[i] == b.trace[i]) ++i;
        ctx.Fail("%s seed %u: trace len %zu/%zu first diff at %zu (0x%x vs 0x%x)", name, seed, a.trace.size(),
                 b.trace.size(), i, i < a.trace.size() ? a.trace[i] : 0u, i < b.trace.size() ? b.trace[i] : 0u);
    } else if (a.outBytes != b.outBytes) {
        size_t i = 0;
        while (i < a.outBytes.size() && i < b.outBytes.size() && a.outBytes[i] == b.outBytes[i]) ++i;
        ctx.Fail("%s seed %u: outBytes len %zu/%zu first diff at %zu", name, seed, a.outBytes.size(),
                 b.outBytes.size(), i);
    } else if (a.inPos != b.inPos)
        ctx.Fail("%s seed %u: inPos %zu != %zu", name, seed, a.inPos, b.inPos);
    else if (a.materials != b.materials)
        ctx.Fail("%s seed %u: materials differ (%zu/%zu)", name, seed, a.materials.size(), b.materials.size());
    else if (a.slots != b.slots)
        ctx.Fail("%s seed %u: slots differ (%zu/%zu)", name, seed, a.slots.size(), b.slots.size());
    else if (a.objArrays != b.objArrays || a.objCursors != b.objCursors)
        ctx.Fail("%s seed %u: object arrays/cursors differ", name, seed);
    else if (a.owner1 != b.owner1 || a.owner2 != b.owner2)
        ctx.Fail("%s seed %u: owner tables differ", name, seed);
    else
        ctx.Fail("%s seed %u: object fields or refcounts differ", name, seed);
}

// Helper to populate a TestObject with rich random state for Write / round-trip tests.
void PopulateObject(cTSObject *obj, std::mt19937 &r)
{
    obj->mPosition[0] = (static_cast<int32_t>(r() % 4096) - 2048) << 8;
    obj->mPosition[1] = (static_cast<int32_t>(r() % 4096) - 2048) << 8;
    obj->mLevel = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(r() % 10 - 2)));
    obj->mObjectId = static_cast<uint16_t>(r() % 500);
    obj->mStandingHeight = static_cast<float>(static_cast<int32_t>(r() % 400) - 200) / 16.0f;
    obj->mHeightOffset = static_cast<float>(static_cast<int32_t>(r() % 200) - 100) / 16.0f;
    obj->mObjectGroupId = r();
    obj->mUnidentified194 = r();
    obj->mCompanionObjectId = static_cast<uint16_t>(r());
    obj->mSecondaryFlags = static_cast<uint16_t>(r());
    obj->mStateFlags = r();

    const int16_t c1 = static_cast<int16_t>(r() % 5);
    obj->mOwnerTable1Count = c1;
    if (c1 > 0) {
        obj->mOwnerTable1 = new uint16_t[static_cast<size_t>(c1)];
        for (int16_t i = 0; i < c1; ++i) obj->mOwnerTable1[i] = static_cast<uint16_t>(r());
    }
    const int16_t c2 = static_cast<int16_t>(r() % 5);
    obj->mOwnerTable2Count = c2;
    if (c2 > 0) {
        obj->mOwnerTable2 = new uint16_t[static_cast<size_t>(c2)];
        for (int16_t i = 0; i < c2; ++i) obj->mOwnerTable2[i] = static_cast<uint16_t>(r());
    }
    for (uint16_t &w : obj->mTemps) w = static_cast<uint16_t>(r());
    for (uint16_t &w : obj->mData) w = static_cast<uint16_t>(r());
    for (uint8_t &b : obj->mInventoryEntry) b = static_cast<uint8_t>(r());

    const uint32_t arrCount = r() % 4;
    obj->mObjectArrays.resize(arrCount);
    for (uint32_t i = 0; i < arrCount; ++i) {
        const uint32_t len = (r() % 4 == 0) ? (17 + r() % 6) : (r() % 5);
        obj->mObjectArrays[i].resize(len);
        for (uint32_t j = 0; j < len; ++j) obj->mObjectArrays[i][j] = static_cast<int16_t>(r());
    }
    const uint32_t curCount = r() % 4;
    obj->mObjectArrayCursors.resize(curCount);
    for (uint32_t i = 0; i < curCount; ++i) obj->mObjectArrayCursors[i] = static_cast<int16_t>(r());

    const uint32_t slotCount = r() % 5;
    for (uint32_t i = 0; i < slotCount; ++i) {
        gSlotPool[i].occupant = static_cast<int16_t>(r());
        obj->mSlots.PushBack(&gSlotPool[i]);
    }

    const uint32_t matCount = r() % 4;
    for (uint32_t i = 0; i < matCount; ++i) {
        const size_t idx = r() % kMatPoolSize;
        const cRZString key(gMatPool[idx].subsetName.c_str());
        if (r() % 5 == 0)
            obj->mMaterialOverrides[key] = nullptr;
        else
            obj->mMaterialOverrides[key] = reinterpret_cast<cITSModelMaterialEntry *>(&gMatPool[idx]);
    }

    static const char *const kStrs[] = {"", "short", "a string long enough to exceed MSVC SSO capacity"};
    const uint32_t strCount = r() % 4;
    for (uint32_t i = 0; i < strCount; ++i) gCfg.stringSetReadTexts.emplace_back(kStrs[r() % 3]);
}

// Helper to build a well-formed versioned stream matching cTSObject::Read's exact format for `version`.
void BuildVersionedReadStream(FakeInStream &in, uint32_t version, std::mt19937 &r, bool hasXmto, bool hasEffects,
                              int32_t objArraysInStream, int32_t objCursorsInStream, int16_t slotHeader)
{
    in.SetVersion(version);
    // 1. ReadPositionData
    if (version <= 0x66) {
        for (int i = 0; i < 6; ++i) in.Push<int32_t>(static_cast<int32_t>(r() % 4096) - 2048);
    } else {
        for (int i = 0; i < 6; ++i) in.Push<float>(static_cast<float>(static_cast<int32_t>(r() % 2048) - 1024) / 16.0f);
    }
    if (version >= 0x19) {
        const int32_t level = (r() % 4 == 0) ? static_cast<int32_t>(0xdeadbeefu) : static_cast<int32_t>(r() % 8 - 2);
        in.Push<int32_t>(level);
    }
    if (version < 0x2f) {
        in.Push<int16_t>(static_cast<int16_t>(r() % 500));
        in.Push<int16_t>(static_cast<int16_t>(r()));
    } else {
        in.Push<int16_t>(static_cast<int16_t>(r()));
        if (version == 0x37) {
            const uint32_t flags = (r() % 3 == 0) ? 0xdeadbeefu : r();
            in.Push<uint32_t>(flags);
        }
        if (version >= 0x69) in.Push<float>(static_cast<float>(static_cast<int32_t>(r() % 400) - 200) / 16.0f);
        if (version >= 0x74) in.Push<int32_t>(static_cast<int32_t>(r()));
        if (version >= 0x86) in.Push<int16_t>(static_cast<int16_t>(r()));
        if (version >= 0xd7) in.Push<float>(static_cast<float>(static_cast<int32_t>(r() % 200) - 100) / 16.0f);
    }

    // 2. Owner tables, temps, attributes, inventory, object arrays/cursors
    if (version == 0) {
        for (int i = 0; i < 8 + 32 + 32; ++i) in.Push<int16_t>(static_cast<int16_t>(r()));
    } else if (version <= 0xa) {
        for (int i = 0; i < 8 + 8 + 0x24; ++i) in.Push<int16_t>(static_cast<int16_t>(r()));
    } else {
        if (version < 0x18) {
            for (int i = 0; i < 8; ++i) in.Push<int16_t>(static_cast<int16_t>(r()));
        } else {
            const int16_t c1 = (r() % 6 == 0) ? int16_t{-1} : static_cast<int16_t>(r() % 5);
            in.Push<int16_t>(c1);
            for (int i = 0; i < c1; ++i) in.Push<int16_t>(static_cast<int16_t>(r()));
            if (version >= 0x7a) {
                const int16_t c2 = static_cast<int16_t>(r() % 6);
                in.Push<int16_t>(c2);
                for (int i = 0; i < c2; ++i) in.Push<int16_t>(static_cast<int16_t>(r()));
            }
        }
        for (int i = 0; i < 8; ++i) in.Push<int16_t>(static_cast<int16_t>(r()));
        int32_t attrs = 0x72;
        if (version < 0x7d) attrs = 0x48;
        else if (version < 0x7e) attrs = 0x4e;
        else if (version < 0x86) attrs = 0x4f;
        else if (version < 0x89) attrs = 0x50;
        else if (version < 0x91) attrs = 0x53;
        else if (version < 0x94) attrs = 0x54;
        else if (version < 0x98) attrs = 0x55;
        else if (version < 0x99) attrs = 0x56;
        else if (version < 0xa3) attrs = 0x57;
        else if (version < 0xb2) attrs = 0x58;
        else if (version < 0xb3) attrs = 0x62;
        else if (version < 0xb6) attrs = 0x63;
        else if (version < 0xbb) attrs = 0x65;
        else if (version < 0xbc) attrs = 0x66;
        else if (version < 0xbf) attrs = 0x67;
        else if (version < 0xc0) attrs = 0x68;
        else if (version < 0xc6) attrs = 0x6c;
        else if (version < 0xc8) attrs = 0x6f;
        else if (version < 0xc9) attrs = 0x70;
        else if (version < 0xd6) attrs = 0x71;
        for (int i = 0; i < attrs; ++i) in.Push<int16_t>(static_cast<int16_t>(r()));

        if (version >= 0x66) {
            for (int i = 0; i < 8; ++i) in.Push<int16_t>(static_cast<int16_t>(r()));
            in.Push<uint32_t>(r()); // InvCursorRead marker
        }
        if (version >= 0x71) {
            in.Push<int16_t>(static_cast<int16_t>(objArraysInStream));
            for (int i = 0; i < objArraysInStream; ++i) {
                const int16_t len = (r() % 3 == 0) ? static_cast<int16_t>(18 + r() % 5) : static_cast<int16_t>(r() % 4);
                in.Push<int16_t>(len);
                for (int j = 0; j < len; ++j) in.Push<int16_t>(static_cast<int16_t>(r()));
            }
            in.Push<int16_t>(static_cast<int16_t>(objCursorsInStream));
            for (int i = 0; i < objCursorsInStream; ++i) in.Push<int16_t>(static_cast<int16_t>(r()));
        }
    }

    // 3. Version 0x8e/0x8f, mUnidentified194, string set
    if (version == 0x8e || version == 0x8f) in.Push<int32_t>(static_cast<int32_t>(r()));
    if (version >= 0x8f) in.Push<int32_t>(static_cast<int32_t>(r()));
    if (version >= 0x81) {
        const int16_t sc = static_cast<int16_t>(r() % 4);
        in.Push<int16_t>(sc);
        static const char *const kWords[] = {"", "alpha", "long_string_past_small_string_optimization_16"};
        for (int i = 0; i < sc; ++i) in.PushGZStr(kWords[r() % 3]);
    }

    // 4. Secondary flags, tree stack, use counters
    in.Push<uint16_t>(static_cast<uint16_t>(r()));
    in.Push<uint32_t>(r()); // TreeStackRead marker
    if (version >= 5) in.Push<uint32_t>(r()); // UseCountersRead marker

    // 5. ReadSlots
    if (version >= 5) {
        in.Push<int16_t>(slotHeader);
        if (slotHeader < 0) {
            if (slotHeader == -100) in.Push<int16_t>(static_cast<int16_t>(r()));
            const int16_t cnt = static_cast<int16_t>(r() % 4);
            in.Push<int16_t>(cnt);
            for (int i = 0; i < cnt; ++i) in.Push<int16_t>(static_cast<int16_t>(r()));
        } else {
            if (slotHeader > 0) {
                in.Push<int16_t>(static_cast<int16_t>(r()));
                in.Push<int16_t>(static_cast<int16_t>(r()));
            }
            for (int i = 0; i < slotHeader - 1; ++i) {
                in.Push<int16_t>(static_cast<int16_t>(r()));
                in.Push<int16_t>(static_cast<int16_t>(r()));
            }
        }
    }

    // 6. Legacy skipped array (0x1b..0x67)
    if (version >= 0x1b && version <= 0x67) {
        const int16_t skip = static_cast<int16_t>(r() % 4);
        in.Push<int16_t>(skip);
        for (int i = 0; i < skip; ++i) in.Push<int16_t>(static_cast<int16_t>(r()));
    }

    // 7. Effects, material overrides, alarms (or particle descriptors)
    if (version >= 0x93) {
        in.Push<int16_t>(hasEffects ? int16_t{1} : int16_t{0});
        if (hasEffects) in.Push<uint32_t>(r()); // EffectsReadRecords marker
        if (version >= 0x95) {
            const int16_t mc = static_cast<int16_t>(r() % 3);
            in.Push<int16_t>(mc);
            for (int i = 0; i < mc; ++i) {
                const size_t pick = r() % kMatPoolSize;
                in.PushGZStr(gMatPool[pick].modelName);
                in.PushGZStr(gMatPool[pick].subsetName);
                in.PushGZStr(gMatPool[pick].base.name);
            }
        }
        if (version >= 0x96) in.Push<uint32_t>(r()); // ReadAlarms marker
    } else if (version >= 0x65) {
        in.Push<uint32_t>(r());
        const int32_t dc = static_cast<int32_t>(r() % 3);
        in.Push<int32_t>(dc);
        for (int i = 0; i < dc; ++i) in.Push<uint32_t>(r()); // ParticleDescRead marker
    }

    // 8. XMTO tail
    if (hasXmto) {
        for (int i = 0; i < 6; ++i) in.Push<int32_t>(static_cast<int32_t>(r()));
        in.Push<int16_t>(static_cast<int16_t>(r()));
    }
}

} // namespace

// ---- 1. WriteMaterialOverrides (0x53f220) ----

DIFF_TEST(TSObject_WriteMaterialOverrides, 0x53f220)
{
    using Fn = void(__thiscall *)(void *, cIGZOStream *);
    Harness h(ctx);
    const Fn orig = ctx.Original<Fn>(0x53f220);
    const Fn ours = Ours<Fn>(&cTSObject::WriteMaterialOverrides);

    for (uint32_t seed = 0; seed < 400; ++seed) {
        auto run = [&](Fn fn) {
            std::mt19937 r(seed * 2654435761u + 11);
            ResetFakes(h, true);
            gLiveServiceBlocks.clear();
            TestObject to;
            const uint32_t count = seed < 4 ? seed : (r() % 5);
            for (uint32_t i = 0; i < count; ++i) {
                const size_t idx = (seed + i) % kMatPoolSize;
                const cRZString key(gMatPool[idx].subsetName.c_str());
                if (i == 0 && (seed % 3 == 0))
                    to.obj->mMaterialOverrides[key] = nullptr;
                else
                    to.obj->mMaterialOverrides[key] = reinterpret_cast<cITSModelMaterialEntry *>(&gMatPool[idx]);
            }
            FakeOutStream out;
            fn(to.obj, &out);
            const ObjectSnapshot snap = Capture(to.obj, 0, &out.bytes);
            to.DestroyWithOurs();
            if (!gLiveServiceBlocks.empty()) ctx.Fail("WriteMaterialOverrides seed %u leaked %zu service blocks", seed, gLiveServiceBlocks.size());
            return snap;
        };
        const ObjectSnapshot a = run(orig);
        const ObjectSnapshot b = run(ours);
        ++ctx.cases;
        if (!(a == b)) ReportSnapshotDiff(ctx, "WriteMaterialOverrides", seed, a, b);
    }
}

// ---- 2. ReadMaterialOverrides (0x53c2f0) ----

DIFF_TEST(TSObject_ReadMaterialOverrides, 0x53c2f0)
{
    using Fn = void(__thiscall *)(void *, cIGZIStream *);
    Harness h(ctx);
    const Fn orig = ctx.Original<Fn>(0x53c2f0);
    const Fn ours = Ours<Fn>(&cTSObject::ReadMaterialOverrides);

    for (uint32_t seed = 0; seed < 500; ++seed) {
        auto run = [&](Fn fn) {
            std::mt19937 r(seed * 2654435761u + 23);
            const bool useCatalog = (seed % 7) != 0;
            ResetFakes(h, useCatalog);
            gLiveServiceBlocks.clear();
            // Mix null, non-matching (case-different: "Linen_Clean" vs "linen_clean"), and matching candidates.
            gCfg.catalogCandidates.clear();
            const uint32_t candCount = r() % 6;
            for (uint32_t i = 0; i < candCount; ++i)
                gCfg.catalogCandidates.push_back((r() % 5 == 0) ? -1 : static_cast<int>(r() % kMatPoolSize));

            TestObject to;
            // Pre-populate an entry so overwrite & Release of old override are tested.
            if (r() % 2) {
                const size_t pre = r() % kMatPoolSize;
                to.obj->mMaterialOverrides[cRZString(gMatPool[pre].subsetName.c_str())] =
                    reinterpret_cast<cITSModelMaterialEntry *>(&gMatPool[(pre + 1) % kMatPoolSize]);
            }

            FakeInStream in;
            const int16_t count = seed == 0 ? int16_t{0} : static_cast<int16_t>(r() % 4);
            in.Push<int16_t>(count);
            for (int16_t i = 0; i < count; ++i) {
                const size_t pick = r() % kMatPoolSize;
                in.PushGZStr(gMatPool[pick].modelName);
                in.PushGZStr(gMatPool[pick].subsetName);
                // Sometimes ask for mismatched case ("Linen_Clean" vs "linen_clean") or unknown material.
                const size_t matPick = (r() % 4 == 0) ? ((pick + 1) % kMatPoolSize) : pick;
                in.PushGZStr(gMatPool[matPick].base.name);
            }
            fn(to.obj, &in);
            const ObjectSnapshot snap = Capture(to.obj, 0, nullptr, in.pos);
            to.DestroyWithOurs();
            if (!gLiveServiceBlocks.empty()) ctx.Fail("ReadMaterialOverrides seed %u leaked %zu service blocks", seed, gLiveServiceBlocks.size());
            return snap;
        };
        const ObjectSnapshot a = run(orig);
        const ObjectSnapshot b = run(ours);
        ++ctx.cases;
        if (!(a == b)) ReportSnapshotDiff(ctx, "ReadMaterialOverrides", seed, a, b);
    }
}

// ---- 3. ReadPositionData (0x53c0a0) ----

DIFF_TEST(TSObject_ReadPositionData, 0x53c0a0)
{
    using Fn = void(__thiscall *)(void *, cIGZIStream *);
    Harness h(ctx);
    const Fn orig = ctx.Original<Fn>(0x53c0a0);
    const Fn ours = Ours<Fn>(&cTSObject::ReadPositionData);

    static const uint32_t kVersions[] = {
        0, 0x18, 0x19, 0x2e, 0x2f, 0x36, 0x37, 0x38, 0x66, 0x67, 0x68, 0x69, 0x73, 0x74, 0x85, 0x86, 0xd6, 0xd7, 0x100,
    };
    for (uint32_t seed = 0; seed < 500; ++seed) {
        const uint32_t version = kVersions[seed % std::size(kVersions)];
        auto run = [&](Fn fn) {
            std::mt19937 r(seed * 2654435761u + 37);
            ResetFakes(h, false);
            TestObject to;
            to.obj->mStandingHeight = 9.5f;
            to.obj->mHeightOffset = 3.25f;
            to.obj->mObjectGroupId = 0x12345678u;
            to.obj->mCompanionObjectId = 0x4444u;
            to.obj->mStateFlags = 0x5555aaaa;
            to.obj->mObjectId = 0x0077;
            to.obj->mData[0xb] = 0x0088;

            FakeInStream in;
            in.SetVersion(version);
            if (version <= 0x66) {
                for (int i = 0; i < 6; ++i) in.Push<int32_t>(static_cast<int32_t>(r() % 8192) - 4096);
            } else {
                for (int i = 0; i < 6; ++i)
                    in.Push<float>(static_cast<float>(static_cast<int32_t>(r() % 4096) - 2048) / 16.0f);
            }
            if (version >= 0x19) {
                const int32_t lv = (r() % 3 == 0) ? static_cast<int32_t>(0xdeadbeefu) : static_cast<int32_t>(r() % 10 - 3);
                in.Push<int32_t>(lv);
            }
            if (version < 0x2f) {
                in.Push<int16_t>(static_cast<int16_t>(r()));
                in.Push<int16_t>(static_cast<int16_t>(r()));
            } else {
                in.Push<int16_t>(static_cast<int16_t>(r()));
                if (version == 0x37) in.Push<uint32_t>((r() % 2 == 0) ? 0xdeadbeefu : r());
                if (version >= 0x69) in.Push<float>(static_cast<float>(static_cast<int32_t>(r() % 400) - 200) / 16.0f);
                if (version >= 0x74) in.Push<int32_t>(static_cast<int32_t>(r()));
                if (version >= 0x86) in.Push<int16_t>(static_cast<int16_t>(r()));
                if (version >= 0xd7) in.Push<float>(static_cast<float>(static_cast<int32_t>(r() % 200) - 100) / 16.0f);
            }

            fn(to.obj, &in);
            return Capture(to.obj, 0, nullptr, in.pos);
        };
        const ObjectSnapshot a = run(orig);
        const ObjectSnapshot b = run(ours);
        ++ctx.cases;
        if (!(a == b)) ReportSnapshotDiff(ctx, "ReadPositionData", seed, a, b);
    }
}

// ---- 4. ReadSlots (0x53c850) ----

DIFF_TEST(TSObject_ReadSlots, 0x53c850)
{
    using Fn = void(__thiscall *)(void *, cIGZIStream *);
    Harness h(ctx);
    const Fn orig = ctx.Original<Fn>(0x53c850);
    const Fn ours = Ours<Fn>(&cTSObject::ReadSlots);

    static const uint32_t kVersions[] = {0, 4, 5, 6, 0x100};
    static const int16_t kHeaders[] = {-101, -100, -1, 0, 1, 2, 5};
    for (uint32_t seed = 0; seed < 500; ++seed) {
        const uint32_t version = kVersions[seed % std::size(kVersions)];
        const int16_t header = kHeaders[(seed / std::size(kVersions)) % std::size(kHeaders)];
        auto run = [&](Fn fn) {
            std::mt19937 r(seed * 2654435761u + 53);
            ResetFakes(h, false);
            gLiveServiceBlocks.clear();
            TestObject to;
            const uint32_t preSlots = r() % 4;
            for (uint32_t i = 0; i < preSlots; ++i) to.obj->mSlots.PushBack(&gSlotPool[gNextPoolSlot++]);

            FakeInStream in;
            in.SetVersion(version);
            if (version >= 5) {
                in.Push<int16_t>(header);
                if (header < 0) {
                    if (header == -100) in.Push<int16_t>(static_cast<int16_t>(r()));
                    const int16_t cnt = (r() % 5 == 0) ? int16_t{-1} : static_cast<int16_t>(r() % 6);
                    in.Push<int16_t>(cnt);
                    for (int16_t i = 0; i < cnt; ++i) in.Push<int16_t>(static_cast<int16_t>(r()));
                } else {
                    if (header > 0) {
                        in.Push<int16_t>(static_cast<int16_t>(r()));
                        in.Push<int16_t>(static_cast<int16_t>(r()));
                    }
                    for (int16_t i = 0; i < header - 1; ++i) {
                        in.Push<int16_t>(static_cast<int16_t>(r()));
                        in.Push<int16_t>(static_cast<int16_t>(r()));
                    }
                }
            }

            fn(to.obj, &in);
            const ObjectSnapshot snap = Capture(to.obj, 0, nullptr, in.pos);
            to.DestroyWithOurs();
            if (!gLiveServiceBlocks.empty()) ctx.Fail("ReadSlots seed %u leaked %zu service blocks", seed, gLiveServiceBlocks.size());
            return snap;
        };
        const ObjectSnapshot a = run(orig);
        const ObjectSnapshot b = run(ours);
        ++ctx.cases;
        if (!(a == b)) ReportSnapshotDiff(ctx, "ReadSlots", seed, a, b);
    }
}

// ---- 5. Write (0x53ebf0) ----

DIFF_TEST(TSObject_Write, 0x53ebf0)
{
    using Fn = bool(__thiscall *)(void *, cIGZOStream *);
    Harness h(ctx);
    const Fn orig = ctx.Original<Fn>(0x53ebf0);
    const Fn ours = Ours<Fn>(&cTSObject::Write);

    for (uint32_t seed = 0; seed < 400; ++seed) {
        auto run = [&](Fn fn) {
            std::mt19937 r(seed * 2654435761u + 71);
            ResetFakes(h, true);
            gLiveServiceBlocks.clear();
            gCfg.hasModel = (seed % 3) != 0;
            gCfg.hasModelEffects = (seed % 2) == 0;

            TestObject to;
            PopulateObject(to.obj, r);
            FakeOutStream out;
            out.errorCode = (r() % 4 == 0) ? ((r() & 0xffffff00u) | (1u + r() % 7)) : (r() & 0xffffff00u);

            const uint32_t ok = fn(to.obj, &out);
            const ObjectSnapshot snap = Capture(to.obj, ok, &out.bytes);
            to.DestroyWithOurs();
            if (!gLiveServiceBlocks.empty()) ctx.Fail("Write seed %u leaked %zu service blocks", seed, gLiveServiceBlocks.size());
            return snap;
        };
        const ObjectSnapshot a = run(orig);
        const ObjectSnapshot b = run(ours);
        ++ctx.cases;
        if (!(a == b)) ReportSnapshotDiff(ctx, "Write", seed, a, b);
    }
}

// ---- 6. Read (0x53b0b0) — EVERY version threshold + container growth + error paths ----

DIFF_TEST(TSObject_Read, 0x53b0b0)
{
    using Fn = bool(__thiscall *)(void *, cIGZIStream *);
    Harness h(ctx);
    const Fn orig = ctx.Original<Fn>(0x53b0b0);
    const Fn ours = Ours<Fn>(&cTSObject::Read);

    // Every single version boundary t-1, t, t+1 in 0x53b0b0 and its helpers:
    static const uint32_t kAllVersions[] = {
        0x00, 0x01, 0x04, 0x05, 0x06, 0x07, 0x0a, 0x0b, 0x0c, 0x0d, 0x17, 0x18, 0x19, 0x1a, 0x1b, 0x21, 0x22, 0x2e,
        0x2f, 0x33, 0x34, 0x36, 0x37, 0x38, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x70, 0x71, 0x73, 0x74, 0x79, 0x7a,
        0x7c, 0x7d, 0x7e, 0x80, 0x81, 0x85, 0x86, 0x88, 0x89, 0x8d, 0x8e, 0x8f, 0x90, 0x91, 0x92, 0x93, 0x94, 0x95,
        0x96, 0x97, 0x98, 0x99, 0xa2, 0xa3, 0xaa, 0xab, 0xb0, 0xb1, 0xb2, 0xb3, 0xb5, 0xb6, 0xba, 0xbb, 0xbc, 0xbe,
        0xbf, 0xc0, 0xc5, 0xc6, 0xc7, 0xc8, 0xc9, 0xd5, 0xd6, 0xd7, 0xf0,
    };

    const uint32_t totalCases = static_cast<uint32_t>(std::size(kAllVersions)) * 8u;
    for (uint32_t seed = 0; seed < totalCases; ++seed) {
        const uint32_t version = kAllVersions[seed % std::size(kAllVersions)];
        auto run = [&](Fn fn) {
            std::mt19937 r(seed * 2654435761u + 97);
            ResetFakes(h, (r() % 5) != 0);
            gLiveServiceBlocks.clear();
            gCfg.hasModel = (r() % 2) == 0;
            gCfg.hasModelEffects = (r() % 2) == 0;
            gCfg.containerSlotCount = r() % 7;
            gCfg.catalogCandidates = {0, -1, 1, 2, 3, 4, 5, 6, 7};

            TestObject to;
            to.obj->mObjectId = static_cast<uint16_t>(r() % 400);
            const bool isXmtoSel = (r() % 3) == 0;
            to.obj->mSelector =
                reinterpret_cast<cITSObjectSelector *>(isXmtoSel ? &gXmtoSelector : &gOtherSelector);
            to.obj->mInitFlags = (r() % 2) ? 1u : 0u;
            const bool hasXmto = isXmtoSel && (to.obj->mInitFlags & 1u);

            // Pre-allocate owner tables (needed for version < 0x18 and to exercise grow/keep on >= 0x18).
            to.obj->mOwnerTable1Count = 8;
            to.obj->mOwnerTable1 = new uint16_t[8]();
            to.obj->mOwnerTable2Count = static_cast<int16_t>(r() % 4);
            if (to.obj->mOwnerTable2Count > 0) {
                to.obj->mOwnerTable2 = new uint16_t[static_cast<size_t>(to.obj->mOwnerTable2Count)];
                for (int16_t i = 0; i < to.obj->mOwnerTable2Count; ++i) to.obj->mOwnerTable2[i] = 0x5555;
            }
            for (uint16_t &w : to.obj->mData) w = static_cast<uint16_t>(r());

            // Pre-populate mObjectArrays and mObjectArrayCursors to test <, ==, > vs stream counts!
            const uint32_t existingArrays = r() % 4;
            to.obj->mObjectArrays.resize(existingArrays);
            for (uint32_t i = 0; i < existingArrays; ++i) to.obj->mObjectArrays[i].resize(r() % 6);
            to.obj->mObjectArrayCursors.resize(r() % 4, 0x1234);

            const int32_t streamArrays = static_cast<int32_t>(r() % 4);
            const int32_t streamCursors = static_cast<int32_t>(r() % 4);
            static const int16_t kSlotHdrs[] = {-101, -100, 0, 1, 3};
            const int16_t slotHdr = kSlotHdrs[r() % std::size(kSlotHdrs)];
            const bool hasEffects = (r() % 2) == 0;

            FakeInStream in;
            BuildVersionedReadStream(in, version, r, hasXmto, hasEffects, streamArrays, streamCursors, slotHdr);
            in.errorCode = (r() % 5 == 0) ? ((r() & 0xffffff00u) | (1u + r() % 3)) : (r() & 0xffffff00u);

            const uint32_t ok = fn(to.obj, &in);
            const ObjectSnapshot snap = Capture(to.obj, ok, nullptr, in.pos);
            to.DestroyWithOurs();
            if (!gLiveServiceBlocks.empty()) ctx.Fail("Read seed %u (v=0x%x) leaked %zu service blocks", seed, version, gLiveServiceBlocks.size());
            return snap;
        };
        const ObjectSnapshot a = run(orig);
        const ObjectSnapshot b = run(ours);
        ++ctx.cases;
        if (!(a == b)) ReportSnapshotDiff(ctx, "Read", seed, a, b);
    }
}

// ---- 7. WriteWithModel (slot 286, 0x53a990) ----

DIFF_TEST(TSObject_WriteWithModel, 0x53a990)
{
    using Fn = bool(__thiscall *)(void *, cIGZOStream *, bool);
    Harness h(ctx);
    const Fn orig = ctx.Original<Fn>(0x53a990);
    const Fn ours = Ours<Fn>(&cTSObject::WriteWithModel);

    for (uint32_t seed = 0; seed < 200; ++seed) {
        auto run = [&](Fn fn) {
            std::mt19937 r(seed * 2654435761u + 131);
            ResetFakes(h, true);
            gLiveServiceBlocks.clear();
            gCfg.hasModel = (seed % 3) != 0;
            gCfg.hasModelEffects = (seed % 2) == 0;
            gCfg.modelWriteOk = (seed % 4) != 0;

            TestObject to;
            PopulateObject(to.obj, r);
            FakeOutStream out;
            out.errorCode = (seed % 5 == 0) ? 1u : 0u;
            const bool includeModel = (seed % 2) == 0;

            const uint32_t ok = fn(to.obj, &out, includeModel);
            const ObjectSnapshot snap = Capture(to.obj, ok, &out.bytes);
            to.DestroyWithOurs();
            if (!gLiveServiceBlocks.empty()) ctx.Fail("WriteWithModel seed %u leaked %zu service blocks", seed, gLiveServiceBlocks.size());
            return snap;
        };
        const ObjectSnapshot a = run(orig);
        const ObjectSnapshot b = run(ours);
        ++ctx.cases;
        if (!(a == b)) ReportSnapshotDiff(ctx, "WriteWithModel", seed, a, b);
    }
}

// ---- 8. ReadWithModel (slot 287, 0x53a430) ----

DIFF_TEST(TSObject_ReadWithModel, 0x53a430)
{
    using Fn = bool(__thiscall *)(void *, cIGZIStream *, std::map<int16_t, int16_t> *, bool, int32_t);
    Harness h(ctx);
    const Fn orig = ctx.Original<Fn>(0x53a430);
    const Fn ours = Ours<Fn>(&cTSObject::ReadWithModel);

    static const int32_t kPortalVersions[] = {-1, 0, 3, 4, 5, 20};
    for (uint32_t seed = 0; seed < 240; ++seed) {
        const int32_t pver = kPortalVersions[seed % std::size(kPortalVersions)];
        auto run = [&](Fn fn) {
            std::mt19937 r(seed * 2654435761u + 157);
            ResetFakes(h, true);
            gLiveServiceBlocks.clear();
            gCfg.hasModel = (seed % 3) != 0;
            gCfg.modelReadOk = (seed % 4) != 0;
            gCfg.catalogCandidates = {0, 1, 2, 3, 4, 5, 6, 7};

            TestObject to;
            to.obj->mObjectId = static_cast<uint16_t>(100 + seed % 200);
            to.obj->mObjectArrays.resize(2);
            to.obj->mObjectArrayCursors.resize(2);

            FakeInStream in;
            // Include legacy stream version 0x20 (< 0x2f) where Read overwrites mObjectId, verifying that
            // ReadWithModel maps mData[0xb] -> pre-Read oldObjectId rather than post-Read mObjectId.
            const uint32_t streamVer = (seed % 3 == 0) ? 0x20u : 0xe0u;
            BuildVersionedReadStream(in, streamVer, r, false, (r() % 2) == 0, 2, 2, -101);
            in.Push<uint32_t>(r()); // DataTablesSerialRead marker
            in.Push<uint32_t>(r()); // ModelReadState marker
            in.errorCode = (seed % 5 == 0) ? 1u : 0u;

            std::map<int16_t, int16_t> idMap;
            if (r() % 2) idMap[static_cast<int16_t>(r() % 10)] = 42;
            const bool includeModel = (seed % 2) == 0;

            const uint32_t ok = fn(to.obj, &in, &idMap, includeModel, pver);
            const ObjectSnapshot snap = Capture(to.obj, ok, nullptr, in.pos, &idMap);
            to.DestroyWithOurs();
            if (!gLiveServiceBlocks.empty()) ctx.Fail("ReadWithModel seed %u leaked %zu service blocks", seed, gLiveServiceBlocks.size());
            return snap;
        };
        const ObjectSnapshot a = run(orig);
        const ObjectSnapshot b = run(ours);
        ++ctx.cases;
        if (!(a == b)) ReportSnapshotDiff(ctx, "ReadWithModel", seed, a, b);
    }
}

// ---- 9. Populated Write -> Read round-trip & 4-way lifetime/allocator safety ----

DIFF_TEST(TSObject_WriteReadRoundTripAndLifetime, 0x53b0b0)
{
    using WriteFn = bool(__thiscall *)(void *, cIGZOStream *);
    using ReadFn = bool(__thiscall *)(void *, cIGZIStream *);
    Harness h(ctx);
    const WriteFn origWrite = ctx.Original<WriteFn>(0x53ebf0);
    const WriteFn ourWrite = Ours<WriteFn>(&cTSObject::Write);
    const ReadFn origRead = ctx.Original<ReadFn>(0x53b0b0);
    const ReadFn ourRead = Ours<ReadFn>(&cTSObject::Read);

    for (uint32_t seed = 0; seed < 40; ++seed) {
        // 1. Serialize a populated source object with BOTH original Write and our Write; verify byte-for-byte identity.
        std::vector<uint8_t> bytesOrig;
        std::vector<uint8_t> bytesOurs;
        uint32_t srcArrays = 0;
        uint32_t srcCursors = 0;
        for (int side = 0; side < 2; ++side) {
            std::mt19937 r(seed * 2654435761u + 313);
            ResetFakes(h, true);
            gLiveServiceBlocks.clear();
            gCfg.hasModel = (seed % 2) == 0;
            gCfg.hasModelEffects = true;
            TestObject src;
            PopulateObject(src.obj, r);
            srcArrays = static_cast<uint32_t>(src.obj->mObjectArrays.size());
            srcCursors = static_cast<uint32_t>(src.obj->mObjectArrayCursors.size());
            FakeOutStream out;
            const bool ok = (side == 0 ? origWrite : ourWrite)(src.obj, &out);
            if (!ok) ctx.Fail("RoundTrip seed %u side %d Write returned false", seed, side);
            (side == 0 ? bytesOrig : bytesOurs) = out.bytes;
            src.DestroyWithOurs();
            if (!gLiveServiceBlocks.empty())
                ctx.Fail("RoundTrip seed %u Write side %d leaked %zu blocks", seed, side, gLiveServiceBlocks.size());
        }
        ++ctx.cases;
        if (bytesOrig != bytesOurs) {
            ctx.Fail("RoundTrip seed %u: Write bytes differ (%zu vs %zu)", seed, bytesOrig.size(), bytesOurs.size());
            continue;
        }

        // 2. 4-way lifetime matrix: (orig Read / our Read) x (orig ~cTSObject / our ~cTSObject).
        ObjectSnapshot baseline;
        for (int combo = 0; combo < 4; ++combo) {
            const bool useOurRead = (combo & 1) != 0;
            const bool useOurDtor = (combo & 2) != 0;
            ResetFakes(h, true);
            gLiveServiceBlocks.clear();
            gCfg.hasModel = (seed % 2) == 0;
            gCfg.hasModelEffects = true;
            gCfg.catalogCandidates = {0, 1, 2, 3, 4, 5, 6, 7};

            TestObject dst;
            dst.obj->mObjectArrays.resize(srcArrays);
            dst.obj->mObjectArrayCursors.resize(srcCursors);
            FakeInStream in;
            in.bytes = bytesOurs;
            in.SetVersion(0xe0);

            const bool ok = (useOurRead ? ourRead : origRead)(dst.obj, &in);
            if (!ok || in.pos != in.bytes.size())
                ctx.Fail("RoundTrip seed %u combo %d: Read failed or pos %zu != %zu", seed, combo, in.pos, in.bytes.size());

            const ObjectSnapshot snap = Capture(dst.obj, ok ? 1u : 0u, nullptr, in.pos);
            if (combo == 0)
                baseline = snap;
            else if (!(snap == baseline))
                ReportSnapshotDiff(ctx, "RoundTrip", seed * 4 + static_cast<uint32_t>(combo), baseline, snap);

            if (useOurDtor)
                dst.DestroyWithOurs();
            else
                dst.DestroyWithOriginal(ctx);

            if (!gLiveServiceBlocks.empty())
                ctx.Fail("RoundTrip seed %u combo %d (ourRead=%d, ourDtor=%d): %zu live service blocks after dtor!",
                         seed, combo, useOurRead, useOurDtor, gLiveServiceBlocks.size());
            ++ctx.cases;
        }
    }
}
