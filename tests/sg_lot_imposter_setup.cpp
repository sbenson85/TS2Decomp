// Differential tests for the lot imposter manager's set-up steps (lane 261112c, scenegraph row LT2b2c;
// src/sg/cLotImposterManagerSetup.cpp): PrepareSliceHeights 0x3691a0 and LoadLotImages 0x366670.
//
// LotImposterSetup_SliceHeights: the slice creator's members (0xb52d20 SetName, 0xb52d00 SetOrigin, 0xb52ce0 SetExtent,
// 0xb518d0 ClearSliceHeights, 0xb51440 AddSliceHeight, 0xb51550 AddSliceHeightRange; ours since lane 261129n, verified by
// tests/sg_slice_imposter_creator.cpp) stood in on both sides by
// logging stand-ins: the object they are called on (the manager is a registered block: +0xb0), their arguments (float
// bits, pointers by kind, the name's text and whether it is m080's own buffer), the live heap blocks and the settings
// fake's reference count. The framework (cell 0x10c9378) slot 5 logs the out cell and answers the settings fake, whose
// slot 9 logs the key string (size, capacity, text, buffer) and the any (its type through its own slot 4, its byte).
// The manager's heights (+0x30 / +0x34), step (+0x13c), records (m140 over a static buffer of 8, end sometimes inside a
// record) and m080's text are drawn (NaN, infinities, -0, halves, integers, 2^22..2^31, denormals, through bit_cast), and
// scripted mutations at chosen calls change them under the function (the count re-read each pass, the heights read
// after the loop). Compared: the ordered log, the manager's bytes, the records, the fakes, the heap blocks.
//
// LotImposterSetup_Images: the fakes of the resources test (tests/sg_lot_imposter_loading.cpp) for CurrentLotName and
// OpenLotResource (ours), the resource manager (0x20deb5 stood in; slot 10 logs the key) and the opened resource: slot 19
// logs the vector it is given (its words: empty) and the filter (its block, reference count, type, its own slot 3 asked
// about a few keys), may hold a reference to it, and fills the vector (0-6 keys, spare capacity, sometimes an empty
// block) through the allocator service; slots 26 / 10 / 2 log the key, the live blocks and the order; mutations at chosen
// calls pop, push or rewrite keys within the capacity (the end re-read each pass).
//
// LotImposterSetup_Definitions (ApplyDefinitionsToObjects 0x364cd0): the level service (0x20df51 stood in) answers a
// scene or none; the scene's slot 44 logs whether the filter is the objects filter and hands out cursor / begin / end
// iterator fakes over a cycle of positions (slot 3 copy: a fresh fake, the cursor itself or the begin; slot 4 answers
// with junk upper bytes; slot 5 an object by position; slot 6 steps). Objects answer QueryInterface (written or not on a
// no) with faces whose virtual base is a counted fake; ApplyDefinition (0x365410, ours) is stood in on both sides (logs
// its arguments and the node's state; sets the node, counted, and up to three modes). The director framework's slot 3
// makes the counted `made` fake; the object's slot 54 fills the 28-byte buffer and answers it or a static block, which
// made's slot 63 reads. Mutations move the end or cursor and change answers mid-loop. Compared: the log, the manager,
// the static blocks, every fake's count and position, the heap blocks.
#include "sg/RoofFaces.h"
#include "code_patch.h"
#include "difftest.h"
#include "vt_pairs.h"
#include "free_recorder.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "hook/hooks.h"
#include "misc/SmallVirtuals.h"
#include "rz/GameAllocator.h"
#include "rz/ServiceGetters.h" // GetCachedPersistResourceManager
#include "rz/cRZString.h"
#include "sg/cLotImposterManager.h"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace lotimpsetup_test {

using namespace svcfx;
using Mgr = nTSSG::cLotImposterManager;

const void *OurObjectsFilterVT()
{
    static const nTSSG::cTSSGObjectsFilter sample;
    const void *vt;
    std::memcpy(&vt, &sample, sizeof(vt));
    return vt;
}
const vtpair::Entry kObjectsFilterPairs[] = {
    {"nTSSG::cTSSGObjectsFilter", 0xdb608c, &OurObjectsFilterVT},
};
REGISTER_VT_PAIRS(kObjectsFilterPairs);

void PutW(void *o, uint32_t off, uint32_t v) { std::memcpy(static_cast<uint8_t *>(o) + off, &v, 4); }
uint32_t W(const void *o, uint32_t off)
{
    uint32_t v;
    std::memcpy(&v, static_cast<const uint8_t *>(o) + off, 4);
    return v;
}
uint32_t Live() { return uint32_t(normwords::gHeapLive); }

const char *const kTexts[] = {"", "lot", "Lot_0123456789abcdefg", "N001_Lot7", "0123456789abcde", "0123456789abcdef"};
constexpr unsigned kTextCount = 6;

void LogText(const char *text, uint32_t size)
{
    Ev(size);
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < size; ++i) h = (h ^ uint8_t(text[i])) * 16777619u;
    Ev(h);
}

// Float bits: zeros, halves (the ceiling's ties), integers, the trick's edges (2^22, 2^23, below 0.5), the int range's
// edge, infinities, quiet and signalling NaNs with payloads and signs, a denormal.
const uint32_t kFloats[] = {
    0x00000000, 0x80000000, 0x3f000000, 0xbf000000, 0x3fc00000, 0x40200000, 0x3f800000, 0xbf800000, 0x41200000,
    0x4b000000, 0x4a800000, 0x4affffff, 0x4b400000, 0x7f800000, 0xff800000, 0x7fc00000, 0xffc00001, 0x7f800001,
    0x3eaaaaab, 0xc1a40000, 0x40490fdb, 0x00000001, 0x4f000000, 0xcf000001, 0x3effffff, 0xbeffffff, 0x41a00000,
};
uint32_t DrawFloat(std::mt19937 &gen)
{
    switch (gen() % 4) {
    case 0:
    case 1: return kFloats[gen() % std::size(kFloats)];
    case 2: return std::bit_cast<uint32_t>(float(int(gen() % 801) - 400) * 0.25f);
    default: return std::bit_cast<uint32_t>(float(int(gen() % 2001) - 1000) / 7.0f);
    }
}

// The manager image (junk but for what a test sets) and its m080's test vtable (no slot may be called).
alignas(16) uint8_t gMgr[Mgr::kSize];
constexpr uint32_t kMgrTag = 0x7a000000;
void *gNameVT[34];
void __fastcall NameBadSlot(void *, void *)
{
    std::fprintf(stderr, "setup test: an unexpected string slot\n");
    std::abort();
}
cRZString *Name() { return reinterpret_cast<cRZString *>(gMgr + 0x80); }

struct Mutation {
    uint32_t at, kind, a, b;
};
uint32_t gTick;
const Mutation *gMutations = nullptr;
void (*gMutate)(const Mutation &) = nullptr;
void Tick()
{
    ++gTick;
    for (int i = 0; i < 3; ++i)
        if (gMutations[i].kind && gMutations[i].at == gTick) {
            difftest::NotCounted bookkeeping;
            Ev(0x3070), Ev(gMutations[i].kind);
            gMutate(gMutations[i]);
        }
}

// ---- 0x3691a0 ----

enum : unsigned { fService = 0, fSettings };

constexpr unsigned kRecords = 8;
alignas(16) uint8_t gRecords[kRecords * 0x50];

struct HeightScript {
    unsigned text;
    uint32_t records, partial; // m140's end: records whole records and `partial` bytes of the next
    uint32_t rec[kRecords][20];
    uint32_t minH, maxH, step;
    uint32_t serviceAnswer, getAnswer;
    Mutation m[3];
};
HeightScript gH;

void MutateHeights(const Mutation &m)
{
    switch (m.kind) {
    case 1: PutW(gMgr, 0x144, P(gRecords + 0x50 * (m.a % (kRecords + 1)) + (m.a % 3 ? 0 : m.b % 0x50))); break;
    case 2: PutW(gMgr, 0x30, m.b); break;
    case 3: PutW(gMgr, 0x34, m.b); break;
    case 4: PutW(gMgr, 0x13c, m.b); break;
    case 5: PutW(gRecords, 0x50 * (m.a % kRecords) + 4 * (m.a / kRecords % 20), m.b); break;
    default: break;
    }
}

void LogSelf(void *self) { Ev(Norm(P(self))), Ev(Live()); }
void __fastcall StandSetName(void *self, void *, const char *name)
{
    Ev(0xd20), LogSelf(self);
    Ev(name == Name()->mString.c_str());
    LogText(name, uint32_t(std::strlen(name)));
    Tick();
}
void __fastcall StandSetOrigin(void *self, void *, const uint32_t *xy)
{
    Ev(0xd00), LogSelf(self), Ev(Norm(P(xy))), Ev(xy[0]), Ev(xy[1]);
    Tick();
}
void __fastcall StandSetExtent(void *self, void *, const uint32_t *xy)
{
    Ev(0xce0), LogSelf(self), Ev(Norm(P(xy))), Ev(xy[0]), Ev(xy[1]);
    Tick();
}
void __fastcall StandClear(void *self, void *)
{
    Ev(0x18d0), LogSelf(self), Ev(uint32_t(F(fSettings).refs));
    Tick();
}
void __fastcall StandAdd(void *self, void *, uint32_t height)
{
    Ev(0x1440), LogSelf(self), Ev(height);
    Tick();
}
void __fastcall StandRange(void *self, void *, uint32_t low, uint32_t high, uint32_t step)
{
    Ev(0x1550), LogSelf(self), Ev(low), Ev(high), Ev(step), Ev(uint32_t(F(fSettings).refs));
    Tick();
}

// The framework's GetSystemService(id, iid, out): the out cell as it was, then the settings fake written into it.
uint32_t ServiceQuery(Obj *, uint32_t *args)
{
    Ev(Norm(args[2])), Ev(*reinterpret_cast<const uint32_t *>(args[2]));
    *reinterpret_cast<void **>(args[2]) = &F(fSettings);
    Tick();
    return gH.serviceAnswer;
}
// The settings' GetPropertyValue(key, any): the key string (a GZServiceString: buffer or pointer, size, capacity) and
// the any (its own GetType, its byte).
uint32_t SettingsGet(Obj *, uint32_t *args)
{
    const auto *key = reinterpret_cast<const uint8_t *>(args[0]);
    const uint32_t size = W(key, 0x10), capacity = W(key, 0x14);
    Ev(Norm(args[0])), Ev(size), Ev(capacity);
    const char *text = reinterpret_cast<const char *>(key);
    if (capacity > 15) {
        Ev(Norm(W(key, 0)));
        text = reinterpret_cast<const char *>(uintptr_t(W(key, 0)));
    }
    LogText(text, size), Ev(uint8_t(text[size]));
    void *any = reinterpret_cast<void *>(args[1]);
    Ev(Norm(args[1]));
    const auto getType = reinterpret_cast<uint32_t(__thiscall *)(void *)>((*static_cast<void ***>(any))[4]);
    Ev(getType(any)), Ev(static_cast<const uint8_t *>(any)[4]);
    Ev(Live());
    Tick();
    return gH.getAnswer;
}

void BuildHeightsManager()
{
    difftest::NotCounted bookkeeping;
    std::memset(gMgr, 0xc5, sizeof(gMgr));
    cRZString *name = Name();
    name->mVTable = gNameVT;
    std::construct_at(&name->mString, kTexts[gH.text]);
    name->mRefCount = 3;
    PutW(gMgr, 0x30, gH.minH), PutW(gMgr, 0x34, gH.maxH), PutW(gMgr, 0x13c, gH.step);
    PutW(gMgr, 0x140, P(gRecords)), PutW(gMgr, 0x144, P(gRecords + 0x50 * gH.records + gH.partial));
    PutW(gMgr, 0x148, P(gRecords + sizeof(gRecords)));
    std::memcpy(gRecords, gH.rec, sizeof(gRecords));
}

// ---- 0x366670 ----

enum : unsigned {
    fSingleton = 2, fApp, fSlot23, fCurrent, fCurName, fLot, fLotName, fPersist, fResources, fOpened, fFramework,
};
constexpr uint32_t kImageType = 0x856ddbac;

struct ImageScript {
    bool hasApp, appLot, svcLot, persistCached, openWrites;
    unsigned lotText, curText;
    uint32_t group, openResult;
    unsigned keys, spare; // keys written, spare capacity after them
    bool emptyBlock;      // no keys but a block
    bool holdFilter;      // slot 19 keeps a reference to the filter
    uint32_t keyWords[12][4];
    Mutation m[3];
};
ImageScript gI;
const void *gStringVT;
uint32_t *gVector = nullptr;  // the vector slot 19 was given: begin, end, capacity
void *gHeldFilter = nullptr;
int gCurrentKey = -1;         // the index of the key last given to slot 10 / 26

uint32_t KeyIndex(const void *k)
{
    if (!gVector || !gVector[0]) return 0xff;
    const auto at = P(k);
    return at >= gVector[0] && at < gVector[2] ? (at - gVector[0]) / 16 : 0xff;
}
void LogKey(const void *p)
{
    const auto *k = static_cast<const uint32_t *>(p);
    Ev(Norm(P(p))), Ev(KeyIndex(p));
    for (int i = 0; i < 4; ++i) Ev(k[i]);
}
void LogString(const void *p)
{
    const auto *s = static_cast<const cRZString *>(p);
    Ev(0x57a1), Ev(vtpair::IsTable(s->mVTable, 0xd9b470)), Ev(s->mRefCount);
    LogText(s->mString.data(), uint32_t(s->mString.size()));
    Ev(s->mString.capacity() > 15);
}

void MutateImages(const Mutation &m)
{
    if (!gVector || !gVector[0]) return;
    const uint32_t count = (gVector[1] - gVector[0]) / 16, capacity = (gVector[2] - gVector[0]) / 16;
    switch (m.kind) {
    case 1: // pop, leaving the key in hand and the ones before it (the loop's end test is an inequality)
        if (int(count) >= gCurrentKey + 2) gVector[1] -= 16;
        break;
    case 2: // push within the capacity
        if (count < capacity) {
            std::memcpy(reinterpret_cast<void *>(uintptr_t(gVector[1])), gI.keyWords[8 + m.a % 4], 16);
            gVector[1] += 16;
        }
        break;
    case 3: // rewrite a key's word
        if (count) PutW(reinterpret_cast<void *>(uintptr_t(gVector[0])), 16 * (m.a % count) + 4 * (m.b % 4), m.b);
        break;
    default: break;
    }
}

uint32_t Length(unsigned text) { return uint32_t(std::strlen(kTexts[text])); }
uint32_t AppOf(Obj *, uint32_t *) { return gI.hasApp ? P(&F(fApp)) : 0; }
uint32_t AppLot(Obj *, uint32_t *args)
{
    LogString(reinterpret_cast<const void *>(args[0]));
    return gI.appLot ? P(&F(fLot)) : 0;
}
uint32_t SvcLot(Obj *, uint32_t *) { return gI.svcLot ? P(&F(fLot)) : 0; }
uint32_t LotLength(Obj *, uint32_t *) { return Length(gI.lotText); }
uint32_t LotText(Obj *, uint32_t *) { return P(kTexts[gI.lotText]); }
uint32_t CurLength(Obj *, uint32_t *) { return Length(gI.curText); }
uint32_t CurText(Obj *, uint32_t *) { return P(kTexts[gI.curText]); }
uint32_t PersistGroup(Obj *, uint32_t *args)
{
    LogString(reinterpret_cast<const void *>(args[0]));
    Ev(Live());
    return gI.group;
}
uint32_t PersistOpen(Obj *, uint32_t *args)
{
    const auto *k = reinterpret_cast<const uint32_t *>(args[0]);
    for (int i = 0; i < 4; ++i) Ev(k[i]);
    if ((gI.openResult & 0xff) || gI.openWrites) *reinterpret_cast<void **>(args[2]) = &F(fOpened);
    return gI.openResult;
}
uint32_t ServiceQuery2(Obj *, uint32_t *args)
{
    Ev(0x5e7c), Ev(args[0]), Ev(args[1]);
    *reinterpret_cast<void **>(args[2]) = &F(fPersist);
    return 1;
}
// The opened resource's keys-where(vector, filter).
uint32_t OpenedKeys(Obj *, uint32_t *args)
{
    auto *vector = reinterpret_cast<uint32_t *>(args[0]);
    Ev(Norm(args[0])), Ev(vector[0]), Ev(vector[1]), Ev(vector[2]);
    void *filter = reinterpret_cast<void *>(args[1]);
    Ev(Norm(args[1]));
    if (filter) {
        Ev(W(filter, 4)), Ev(W(filter, 8));
        void **vt = *static_cast<void ***>(filter);
        const auto included = reinterpret_cast<uint32_t(__thiscall *)(void *, const uint32_t *)>(vt[3]);
        for (int i = 0; i < 3; ++i) Ev(included(filter, gI.keyWords[i]) & 0xff);
        if (gI.holdFilter) {
            Ev(reinterpret_cast<uint32_t(__thiscall *)(void *)>(vt[1])(filter));
            gHeldFilter = filter;
        }
    }
    gVector = vector;
    const uint32_t capacity = gI.keys + gI.spare;
    if (capacity || gI.emptyBlock) {
        auto *block = static_cast<uint8_t *>(as2::AllocateViaAllocatorService(16 * (capacity ? capacity : 1), 0));
        std::memcpy(block, gI.keyWords, 16 * gI.keys);
        vector[0] = P(block), vector[1] = P(block + 16 * gI.keys), vector[2] = P(block + 16 * (capacity ? capacity : 1));
    }
    Ev(Live());
    Tick();
    return 0x19;
}
uint32_t ResourceLoad(Obj *, uint32_t *args)
{
    LogKey(reinterpret_cast<const void *>(args[0]));
    gCurrentKey = int(KeyIndex(reinterpret_cast<const void *>(args[0])));
    Tick();
    return 0x10ad;
}
uint32_t OpenedAdd(Obj *, uint32_t *args)
{
    LogKey(reinterpret_cast<const void *>(args[0]));
    gCurrentKey = int(KeyIndex(reinterpret_cast<const void *>(args[0])));
    Ev(gVector ? gVector[1] - gVector[0] : 0);
    Tick();
    return 0xadd;
}
uint32_t OpenedCommit(Obj *, uint32_t *)
{
    Ev(Live()), Ev(gHeldFilter ? W(gHeldFilter, 4) : 0xdead);
    Tick();
    return 0xc0;
}
uint32_t OpenedRelease(Obj *self, uint32_t *)
{
    Ev(Live()), Ev(gHeldFilter ? W(gHeldFilter, 4) : 0xdead);
    return uint32_t(--self->refs);
}
void *__cdecl StandResources()
{
    Ev(0xdeb5), Ev(Live());
    Tick();
    return &F(fResources);
}

void BeginImages()
{
    F(fSingleton).Set(6, "", 0, &AppOf);
    F(fApp).Set(56, "x", 0, &AppLot);
    F(fSlot23).Set(9, "", 0, &SvcLot);
    F(fSlot23).Set(6, "", &F(fCurrent));
    F(fCurrent).Set(8, "", &F(fCurName));
    F(fCurName).Set(7, "", 0, &CurLength);
    F(fCurName).Set(6, "", 0, &CurText);
    F(fLot).Set(8, "", &F(fLotName));
    F(fLot).Set(19, "", &F(fLotName));
    F(fLotName).Set(7, "", 0, &LotLength);
    F(fLotName).Set(6, "", 0, &LotText);
    F(fPersist).Set(11, "x", 0, &PersistGroup);
    F(fPersist).Set(34, "xdp", 0, &PersistOpen);
    F(fResources).Set(10, "x", 0, &ResourceLoad);
    F(fOpened).Set(19, "xx", 0, &OpenedKeys);
    F(fOpened).Set(26, "x", 0, &OpenedAdd);
    F(fOpened).Set(10, "", 0, &OpenedCommit);
    F(fOpened).Set(2, "", 0, &OpenedRelease);
    F(fFramework).Set(5, "xxx", 0, &ServiceQuery2);
}

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

// ---- 0x364cd0 ----

enum : unsigned {
    fLevel = 0, fScene, fCursor, fBegin, fEnd, fCopy, fDirector, fMade, fHolder, fNode,
    fObject0, fBase0 = fObject0 + 4,
};
constexpr uint32_t kPositions = 6; // the iterators' positions (a cycle: every cursor reaches every end)
constexpr uint32_t kFaceTag = 0x7b000000, kTransformTag = 0x7c000000;

struct DefScript {
    bool scene;
    uint32_t cursorAt, beginAt, endAt; // the iterators' positions
    unsigned copyKind;                 // begin's slot 3: fCopy, the cursor itself, the begin
    uint32_t atJunk;                   // the iterators' answers' upper bytes
    uint32_t qiAnswer[4];
    bool qiWrites[4];  // a face written even when the answer is no
    uint32_t defAnswer[8];
    bool defNode[8];   // ApplyDefinition's stand-in sets the node
    unsigned defModes[8];
    uint32_t transform[4][7];
    bool transformStatic[4]; // the object's slot 54 answers a static block, not the buffer
    Mutation m[3];
};
DefScript gD;
unsigned gDefCalls;
const void *gFilterVT;
alignas(8) uint8_t gTransformStatic[4][32];

// The faces: a junk vtable word, the vbptr (+4) to {0, offset to the base fake}; released through the base.
struct FaceBlock {
    uint32_t vt;
    const int32_t *vbptr;
    uint32_t pad[2];
};
FaceBlock gFaces[4];
int32_t gVbTables[4][2];

uint32_t &Pos(Obj *o) { return o->value[0]; }
uint32_t IterAt(Obj *self, uint32_t *args)
{
    auto *other = reinterpret_cast<Obj *>(uintptr_t(args[0]));
    const bool at = Pos(self) == Pos(other);
    Tick();
    return (gD.atJunk & ~0xffu) | uint32_t(at);
}
uint32_t IterCopy(Obj *self, uint32_t *)
{
    Obj *copy = gD.copyKind == 0 ? &F(fCopy) : gD.copyKind == 1 ? &F(fCursor) : self;
    if (copy == &F(fCopy)) Pos(copy) = Pos(self);
    ++copy->refs;
    Tick();
    return P(copy);
}
uint32_t IterGet(Obj *self, uint32_t *)
{
    Tick();
    return P(&F(fObject0 + Pos(self) % 4));
}
uint32_t IterNext(Obj *self, uint32_t *)
{
    Pos(self) = (Pos(self) + 1) % kPositions;
    Tick();
    if (gTick > 2000) {
        std::fprintf(stderr, "definitions test: the loop does not end\n");
        std::abort();
    }
    return 0x6e;
}
void SetIterator(unsigned f, uint32_t at)
{
    Pos(&F(f)) = at;
    F(f).Values("d");
    F(f).Set(3, "", 0, &IterCopy);
    F(f).Set(4, "p", 0, &IterAt);
    F(f).Set(5, "", 0, &IterGet);
    F(f).Set(6, "", 0, &IterNext);
}

uint32_t SceneObjects(Obj *, uint32_t *args)
{
    const void *filterVT = nullptr;
    std::memcpy(&filterVT, reinterpret_cast<const void *>(uintptr_t(args[2])), sizeof(filterVT));
    Ev(vtpair::IsTable(filterVT, 0xdb608c));
    auto *range = reinterpret_cast<uint32_t *>(args[0]);
    range[0] = P(&F(fCursor)), range[1] = P(&F(fBegin)), range[2] = P(&F(fEnd));
    Tick();
    return 0x44;
}
// The object's QueryInterface(iid, &face): the out cell as it was, then the face (its base counted) when written.
uint32_t ObjectQuery(Obj *self, uint32_t *args)
{
    const unsigned k = self->id - 200 - fObject0;
    auto *out = reinterpret_cast<uint32_t *>(args[1]);
    Ev(Norm(*out));
    if ((gD.qiAnswer[k] & 0xff) || gD.qiWrites[k]) *out = P(&gFaces[k]), ++F(fBase0 + k).refs;
    Tick();
    return gD.qiAnswer[k];
}
uint32_t ObjectTransform(Obj *self, uint32_t *args)
{
    const unsigned k = self->id - 200 - fObject0;
    auto *buffer = reinterpret_cast<uint32_t *>(args[0]);
    std::memcpy(buffer, gD.transform[k], 28);
    Tick();
    return gD.transformStatic[k] ? P(gTransformStatic[k]) : args[0];
}
uint32_t MadeTransform(Obj *, uint32_t *args)
{
    const auto *t = reinterpret_cast<const uint32_t *>(args[0]);
    for (int i = 0; i < 7; ++i) Ev(t[i]);
    Tick();
    return 0x63;
}
uint32_t DirectorCreate(Obj *, uint32_t *args)
{
    auto *out = reinterpret_cast<uint32_t *>(args[2]);
    Ev(Norm(*out)), Ev(Live());
    *out = P(&F(fMade));
    ++F(fMade).refs;
    Tick();
    return 1;
}
uint32_t Logged(Obj *, uint32_t *)
{
    Tick();
    return 0x45;
}

// ApplyDefinition (0x365410, ours) stood in: what it is given, then the node (counted) and modes it may set.
uint32_t __fastcall StandApplyDefinition(void *self, void *, void *face, nTSSG::cDesignModeNode *target)
{
    const unsigned call = gDefCalls++ % 8;
    Ev(0x5410), Ev(Norm(P(self))), Ev(Norm(P(face))), Ev(Norm(P(target))), Ev(Norm(P(target->mNode.mNode)));
    Ev(uint32_t(target->mModes.mModes.size())), Ev(uint32_t(target->mModes.mName.mString.size())), Ev(Live());
    if (gD.defNode[call]) {
        target->mNode.mNode = reinterpret_cast<nGZSceneGraph::cIResourceNode *>(&F(fNode));
        ++F(fNode).refs;
    }
    static const char *const kKeys[] = {"subset_a", "Subset_B_with_a_long_name", "c"};
    for (unsigned i = 0; i < gD.defModes[call]; ++i) target->mModes.AddDesignMode(kKeys[i], "material_0123456789");
    Tick();
    return gD.defAnswer[call];
}
void *__cdecl StandLevel()
{
    Ev(0xdf51);
    Tick();
    return &F(fLevel);
}

void MutateDefinitions(const Mutation &m)
{
    switch (m.kind) {
    case 1: Pos(&F(fEnd)) = m.a % kPositions; break;
    case 2: Pos(&F(fCursor)) = Pos(&F(fCopy)) = m.a % kPositions; break;
    case 3: gD.qiAnswer[m.a % 4] = m.b; break;
    case 4: gD.defAnswer[m.a % 8] = m.b; break;
    case 5: gD.transformStatic[m.a % 4] = !gD.transformStatic[m.a % 4]; break;
    default: break;
    }
}

} // namespace lotimpsetup_test

using namespace lotimpsetup_test;

DIFF_TEST(LotImposterSetup_SliceHeights, 0x3691a0)
{
    AllocatorScope allocator;
    Globals globals;
    globals.Set(0x10c9378, &F(fService));
    using Creator = ::cTSSliceImposterCreator;
    shape::StandIn setName{0xb52d20, &Creator::SetName, &StandSetName};
    shape::StandIn setOrigin{0xb52d00, &Creator::SetOrigin, &StandSetOrigin};
    shape::StandIn setExtent{0xb52ce0, &Creator::SetExtent, &StandSetExtent};
    shape::StandIn clear{0xb518d0, &Creator::ClearSliceHeights, &StandClear};
    shape::StandIn add{0xb51440, &Creator::AddSliceHeight, &StandAdd};
    shape::StandIn range{0xb51550, &Creator::AddSliceHeightRange, &StandRange};
    for (void *&s : gNameVT) s = reinterpret_cast<void *>(&NameBadSlot);
    gMutate = &MutateHeights;
    gMutations = gH.m;

    using Fn = void(__thiscall *)(void *);
    const Fn original = ctx.Original<Fn>(0x3691a0), ours = reinterpret_cast<Fn>(MemberAddress<&Mgr::PrepareSliceHeights>());

    static const uint32_t kAnswers[] = {0, 1, 0x100, 0xffffff01};
    int looped = 0, mutated = 0, nans = 0, long_ = 0, records = 0;
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x3691a0u);
        auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
        HeightScript s{};
        s.text = draw(kTextCount);
        s.records = draw(4) ? draw(kRecords + 1) : draw(3);
        s.partial = draw(4) ? 0 : (s.records < kRecords ? draw(0x50) : 0);
        for (auto &r : s.rec)
            for (auto &w : r) w = DrawFloat(gen);
        s.minH = DrawFloat(gen), s.maxH = DrawFloat(gen), s.step = draw(3) ? 0x3f800000 : DrawFloat(gen);
        s.serviceAnswer = kAnswers[draw(4)], s.getAnswer = kAnswers[draw(4)];
        for (Mutation &m : s.m)
            if (draw(2)) m = {1 + draw(2 * s.records + 8), 1 + draw(5), gen(), DrawFloat(gen)};

        Blob outcome[2];
        long long blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            gH = s;
            ResetAll();
            BuildHeightsManager();
            AddRange(gMgr, sizeof(gMgr), kMgrTag);
            F(fService).Set(5, "ddx", 0, &ServiceQuery);
            F(fSettings).Set(9, "xx", 0, &SettingsGet);
            gTick = 0;
            {
                difftest::AllocationCounter counter;
                (side ? ours : original)(gMgr);
                blocks[side] = counter.Blocks();
            }
            difftest::NotCounted bookkeeping;
            Blob &b = outcome[side];
            b = gEv;
            gEv.clear();
            b.push_back(0xeeee), b.push_back(gTick), b.push_back(Live());
            const cRZString *name = Name();
            b.push_back(name->mVTable == gNameVT), b.push_back(name->mRefCount), b.push_back(name->mString == kTexts[s.text]);
            for (uint32_t off = 0; off < Mgr::kSize; off += 4)
                if (off < 0x80 || off >= 0xa0) b.push_back(W(gMgr, off));
            for (uint32_t off = 0; off < sizeof(gRecords); off += 4) b.push_back(W(gRecords, off));
            CaptureFakes(b);
            std::destroy_at(&Name()->mString);
            if (side) {
                for (size_t k = 0; k < b.size(); ++k) {
                    if (b[k] == 0x1440) ++records;
                    if (b[k] == 0x3070) ++mutated;
                }
                looped += W(gMgr, 0x144) - W(gMgr, 0x140) >= 0xa0;
                nans += (s.minH & 0x7f800000) == 0x7f800000 || (s.maxH & 0x7f800000) == 0x7f800000;
                long_ += std::strlen(kTexts[s.text]) > 15;
            }
        }
        if (!Same(ctx, outcome[0], outcome[1], "heights", seed)) break;
        if (blocks[0] != blocks[1]) ctx.Fail("seed %u: heap blocks %lld vs %lld", seed, blocks[0], blocks[1]);
        if (ctx.failures.size() >= 6) return;
    }
    if (looped < 1000 || mutated < 1000 || nans < 300 || long_ < 600 || records < 10000)
        ctx.Fail("coverage: looped %d, mutated %d, non-finite %d, long names %d, heights %d", looped, mutated, nans, long_,
                 records);
}

DIFF_TEST(LotImposterSetup_Images, 0x366670)
{
    AllocatorScope allocator;
    Globals globals;
    globals.Set(kAppCell, &F(fSingleton));
    globals.Set(kSlot23Cache, &F(fSlot23));
    globals.Set(kPersistCell, &F(fPersist));
    globals.Set(0x10c9378, &F(fFramework));
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::StandIn resources(0x20deb5, &GetCachedPersistResourceManager, &StandResources);
    gStringVT = ctx.image.At(0xd9b470);
    for (void *&s : gNameVT) s = reinterpret_cast<void *>(&NameBadSlot);
    gMutate = &MutateImages;
    gMutations = gI.m;

    using Fn = void(__thiscall *)(void *);
    const Fn original = ctx.Original<Fn>(0x366670), ours = reinterpret_cast<Fn>(MemberAddress<&Mgr::LoadLotImages>());

    int none = 0, unopened = 0, empty = 0, committed = 0, loaded = 0, held = 0, mutated = 0;
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x366670u);
        auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
        ImageScript s{};
        s.hasApp = draw(2) != 0, s.appLot = draw(8) != 0, s.svcLot = draw(6) != 0, s.persistCached = draw(2) != 0;
        s.openWrites = draw(2) != 0;
        s.lotText = draw(kTextCount), s.curText = draw(kTextCount);
        static const uint32_t kOpened[] = {1, 0xffffff01, 0x5a5a5a01}, kNotOpened[] = {0, 0x100, 0xff00};
        s.group = gen(), s.openResult = draw(5) ? kOpened[draw(3)] : kNotOpened[draw(3)];
        s.keys = draw(4) ? draw(7) : 0, s.spare = draw(3) ? 0 : draw(4), s.emptyBlock = draw(2) != 0;
        s.holdFilter = draw(3) == 0;
        for (unsigned i = 0; i < 12; ++i) {
            s.keyWords[i][0] = draw(3) ? kImageType : (draw(2) ? kImageType ^ 1 : gen());
            for (unsigned k = 1; k < 4; ++k) s.keyWords[i][k] = draw(2) ? gen() : 0x6b000000u | i << 8 | k;
        }
        for (Mutation &m : s.m)
            if (draw(2)) m = {1 + draw(2 * s.keys + 3), 1 + draw(3), gen(), gen()};

        Blob outcome[2];
        long long blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            gI = s;
            ResetAll();
            BeginImages();
            gVector = nullptr, gHeldFilter = nullptr, gCurrentKey = -1, gTick = 0;
            *ctx.image.At<void *>(kPersistCell) = s.persistCached ? &F(fPersist) : nullptr;
            {
                difftest::NotCounted bookkeeping;
                std::memset(gMgr, 0xc5, sizeof(gMgr));
            }
            difftest::AllocationCounter counter;
            (side ? ours : original)(gMgr);
            if (gHeldFilter) {
                Ev(0xf17e), Ev(W(gHeldFilter, 4)), Ev(Live());
                void **vt = *static_cast<void ***>(gHeldFilter);
                Ev(reinterpret_cast<uint32_t(__thiscall *)(void *)>(vt[2])(gHeldFilter));
                Ev(Live());
            }
            blocks[side] = counter.Blocks();
            counter.Stop();
            difftest::NotCounted bookkeeping;
            Blob &b = outcome[side];
            b = gEv;
            gEv.clear();
            b.push_back(0xeeee), b.push_back(gTick), b.push_back(Live());
            for (uint32_t off = 0; off < Mgr::kSize; off += 4) b.push_back(W(gMgr, off));
            CaptureFakes(b);
            if (side) {
                bool any = false, commit = false, open = false;
                for (size_t k = 0; k + 2 < b.size(); ++k) {
                    if (b[k] != evCall) continue;
                    if (b[k + 1] == 200 + fOpened && b[k + 2] == 19) open = true;
                    if (b[k + 1] == 200 + fOpened && b[k + 2] == 10) commit = true;
                    if (b[k + 1] == 200 + fResources && b[k + 2] == 10) any = true, ++loaded;
                }
                for (uint32_t w : b) mutated += w == 0x3070;
                none += !(s.svcLot);
                unopened += s.svcLot && !open;
                empty += open && !any;
                committed += commit;
                held += gHeldFilter != nullptr;
            }
        }
        if (!Same(ctx, outcome[0], outcome[1], "images", seed)) break;
        if (blocks[0] != blocks[1]) ctx.Fail("seed %u: heap blocks %lld vs %lld", seed, blocks[0], blocks[1]);
        if (ctx.failures.size() >= 6) return;
    }
    if (none < 200 || unopened < 300 || empty < 300 || committed < 800 || loaded < 3000 || held < 300 || mutated < 500)
        ctx.Fail("coverage: no lot %d, not opened %d, no keys %d, committed %d, loaded %d, held %d, mutated %d", none,
                 unopened, empty, committed, loaded, held, mutated);
}

DIFF_TEST(LotImposterSetup_Definitions, 0x364cd0)
{
    AllocatorScope allocator;
    Globals globals;
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::StandIn level(0x20df51, &nTSSG::GetCachedLevelService, shape::CodeOf(&StandLevel));
    shape::StandIn define(0x365410, &Mgr::ApplyDefinition, &StandApplyDefinition);
    gFilterVT = ctx.image.At(0xdb608c);
    gFrameworkIndex = fDirector;
    gMutate = &MutateDefinitions;
    gMutations = gD.m;
    for (unsigned k = 0; k < 4; ++k) {
        gFaces[k] = {0xfacef000u + k, gVbTables[k], {0x11, 0x22}};
        gVbTables[k][0] = 0;
        gVbTables[k][1] = int32_t(P(&F(fBase0 + k)) - P(&gFaces[k].vbptr));
    }

    using Fn = void(__thiscall *)(void *);
    const Fn original = ctx.Original<Fn>(0x364cd0),
             ours = reinterpret_cast<Fn>(MemberAddress<&Mgr::ApplyDefinitionsToObjects>());

    static const uint32_t kAnswers[] = {0, 1, 0x100, 0xffffff01, 0x5a5a5a00};
    int noScene = 0, copied = 0, copySame = 0, defined = 0, refused = 0, faceOnNo = 0, mutated = 0, staticT = 0;
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x364cd0u);
        auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
        DefScript s{};
        s.scene = draw(10) != 0;
        s.cursorAt = draw(kPositions), s.beginAt = draw(3) ? s.cursorAt : draw(kPositions), s.endAt = draw(kPositions);
        s.copyKind = draw(3), s.atJunk = draw(2) ? 0 : gen();
        for (unsigned k = 0; k < 4; ++k) {
            s.qiAnswer[k] = kAnswers[draw(5)], s.qiWrites[k] = draw(2) != 0, s.transformStatic[k] = draw(3) == 0;
            for (uint32_t &w : s.transform[k]) w = gen();
        }
        for (unsigned i = 0; i < 8; ++i) s.defAnswer[i] = kAnswers[draw(5)], s.defNode[i] = draw(3) != 0, s.defModes[i] = draw(4);
        for (Mutation &m : s.m)
            if (draw(2)) m = {1 + draw(40), 1 + draw(5), gen(), kAnswers[draw(5)]};

        Blob outcome[2];
        long long blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            gD = s;
            ResetAll();
            gDefCalls = 0, gTick = 0;
            {
                difftest::NotCounted bookkeeping;
                std::memset(gMgr, 0xc5, sizeof(gMgr));
                std::memset(gTransformStatic, 0x7c, sizeof(gTransformStatic));
                PutW(gMgr, 0x48, P(&F(fHolder)));
            }
            AddRange(gMgr, sizeof(gMgr), kMgrTag);
            AddRange(gFaces, sizeof(gFaces), kFaceTag);
            AddRange(gTransformStatic, sizeof(gTransformStatic), kTransformTag);
            F(fLevel).Set(17, "", s.scene ? &F(fScene) : nullptr);
            F(fScene).Set(44, "pdx", 0, &SceneObjects);
            SetIterator(fCursor, s.cursorAt), SetIterator(fBegin, s.beginAt), SetIterator(fEnd, s.endAt);
            SetIterator(fCopy, 0);
            F(fDirector).Set(3, "ddx", 0, &DirectorCreate);
            F(fMade).Set(63, "x", 0, &MadeTransform);
            F(fMade).Set(45, "p", 0, &Logged);
            F(fHolder).Set(45, "p", 0, &Logged);
            for (unsigned k = 0; k < 4; ++k) {
                F(fObject0 + k).Set(0, "dp", 0, &ObjectQuery);
                F(fObject0 + k).Set(54, "p", 0, &ObjectTransform);
            }
            {
                difftest::AllocationCounter counter;
                (side ? ours : original)(gMgr);
                blocks[side] = counter.Blocks();
            }
            difftest::NotCounted bookkeeping;
            Blob &b = outcome[side];
            b = gEv;
            gEv.clear();
            b.push_back(0xeeee), b.push_back(gTick), b.push_back(Live()), b.push_back(gDefCalls);
            for (uint32_t off = 0; off < Mgr::kSize; off += 4) b.push_back(W(gMgr, off));
            for (const auto &t : gTransformStatic)
                for (uint32_t off = 0; off < 32; off += 4) b.push_back(W(t, off));
            CaptureFakes(b);
            if (side) {
                noScene += !s.scene;
                for (size_t k = 0; k + 2 < b.size(); ++k) {
                    if (b[k] == 0x3070) ++mutated;
                    if (b[k] != evCall) continue;
                    if (b[k + 1] == 200 + fBegin && b[k + 2] == 3) ++copied, copySame += s.copyKind == 1;
                    if (b[k + 1] == 200 + fHolder && b[k + 2] == 45) ++defined;
                    if (b[k + 1] >= 200 + fBase0 && b[k + 1] < 204 + fBase0 && b[k + 2] == 2) ++faceOnNo;
                }
                refused += int(gDefCalls);
                for (unsigned k = 0; k < 4; ++k) staticT += s.transformStatic[k];
            }
        }
        if (!Same(ctx, outcome[0], outcome[1], "definitions", seed)) break;
        if (blocks[0] != blocks[1]) ctx.Fail("seed %u: heap blocks %lld vs %lld", seed, blocks[0], blocks[1]);
        if (ctx.failures.size() >= 6) return;
    }
    if (noScene < 150 || copied < 500 || copySame < 100 || defined < 1000 || refused < 2500 || faceOnNo < 4000 ||
        mutated < 1000)
        ctx.Fail("coverage: no scene %d, copied %d, copy is cursor %d, defined %d, definitions %d, faces released %d, "
                 "mutated %d",
                 noScene, copied, copySame, defined, refused, faceOnNo, mutated);
}
