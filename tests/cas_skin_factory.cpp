// Differential tests for nTSCASCore::cTSSkinEntryFactory (src/cas/cTSSkinFactory.cpp), every slot of both its tables.
//
// SkinFactory_Read (0xb7e360) and _Write (0xb821d0). Real: the temporary property set and its serializer, over the
// byte-stream fake of gz_property_set_serializer.h. Fakes (ts_services_fixture.h): the record (stream by QI, key, segment by
// slot 15), the persist system (key list by slot 5, slot 3 the manager whose slot 34 finds the segment, slot 16 saves), the
// key list and its resource, the framework that makes a list, the resource and its entry, whose load / save slots (29 / 28)
// log the set's contents (save also fills it). Compared: the answer, every fake call with its arguments in order, reference
// counts, the stream calls, the bytes written, the blocks left allocated (none). The fakes' bools carry noise above al. An
// XML write ends where the serializer asks the framework for an XML writer (refused; gz_property_set_xml_write.cpp has the
// rest). Left out: Write with a persist system that says it has the key list and hands out none (both sides then
// call a null list; the real one always fills the pointer when it succeeds).
//
// SkinFactory_CreateInstance: slot 3 (folded 0x5522d0) through each side's table: CreateInstanceByType, then Read.
//
// SkinFactory_Lifetime: random QueryInterface / AddRef / Release calls through the +0 table (QI 0xb7bd10) and the +4
// one (thunk 0xb7bd37), then the last Release or the deleting destructor (0xb72f3f, 0x3a2aa0) called for itself.
//
// SkinEntryFactory_CreateInstanceByType (0xb76970) exercises all 10 verified cTSSkinBase subclasses plus invalid/boundary
// resource type IDs against base, concrete, cross-type, and unknown interface IIDs. Compares return value, out-pointer
// modification, face offset, returned face and all 4 object vtable words (normalised through registered vt_pairs),
// GetType(), GetSkinType(), reference counts across AddRef / Release, and exact live/final heap block and byte counts
// (AllocationCounter).
#include "cas/cTSHairToneEntry.h"
#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSPartArchetypeEntry.h"
#include "cas/cTSPartBodyOptionEntry.h"
#include "cas/cTSPartModifierEntry.h"
#include "cas/cTSPartNeutralEntry.h"
#include "cas/cTSPartRegionMaskEntry.h"
#include "cas/cTSSkinBase.h"
#include "cas/cTSSkinEntry.h"
#include "cas/cTSSkinFactory.h"
#include "cas/cTSSkinToneEntry.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "ts/cTSPersistResKeyList.h"
#include "difftest.h"
#include "free_recorder.h"
#include "game/vtable.h"
#include "gz_property_set_serializer.h"
#include "inline_any.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include <cstdint>
#include <cstring>
#include <iterator>
#include <random>
#include <vector>

namespace {

using difftest::AllocationCounter;
using nTSCASCore::cITSHairToneEntry;
using nTSCASCore::cITSMeshOverlayEntry;
using nTSCASCore::cITSPartArchetypeEntry;
using nTSCASCore::cITSPartBodyOptionEntry;
using nTSCASCore::cITSPartModifierEntry;
using nTSCASCore::cITSPartNeutralEntry;
using nTSCASCore::cITSPartRegionMaskEntry;
using nTSCASCore::cITSSkinEntry;
using nTSCASCore::cITSSkinEntryBase;
using nTSCASCore::cITSSkinToneEntry;
using nTSCASCore::cITSTextureOverlayEntry;
using nTSCASCore::cITSBinableResource;
using nTSCASCore::cTSHairToneEntry;
using nTSCASCore::cTSMeshOverlayEntry;
using nTSCASCore::cTSPartArchetypeEntry;
using nTSCASCore::cTSPartBodyOptionEntry;
using nTSCASCore::cTSPartModifierEntry;
using nTSCASCore::cTSPartNeutralEntry;
using nTSCASCore::cTSPartRegionMaskEntry;
using nTSCASCore::cTSSkinBase;
using nTSCASCore::cTSSkinEntry;
using nTSCASCore::cTSSkinEntryFactory;
using nTSCASCore::cTSSkinEntryFactoryAdapters;
using nTSCASCore::cTSSkinToneEntry;
using nTSCASCore::cTSTextureOverlayEntry;

template <typename R, typename... A> R CallSlot(void *obj, int slot, A... args)
{
    return VirtualSlot<R(__thiscall *)(void *, A...)>(obj, slot)(obj, args...);
}

uint32_t ReadWord(const void *p, size_t offset)
{
    uint32_t w = 0;
    std::memcpy(&w, static_cast<const uint8_t *>(p) + offset, sizeof(w));
    return w;
}

struct SkinTypeSpec {
    const char *name;
    uint32_t resourceType;
    uint32_t ownIid;
    uint32_t skinType;
    uint32_t size;
    uint32_t primaryVtRva;
    uint32_t binableVtRva;
    uint32_t selfDescVtRva;
    uint32_t ownVtRva;
};

constexpr SkinTypeSpec kValidTypes[] = {
    {"cTSSkinEntry", nTSCASCore::kTypeSkinEntry, cITSSkinEntry::kInterfaceId, cTSSkinEntry::kSkinTypeSkin,
     sizeof(cTSSkinEntry), cTSSkinEntry::kPrimaryVTable, cTSSkinEntry::kBinableVTable,
     cTSSkinEntry::kSelfDescribingVTable, cTSSkinEntry::kSkinEntryVTable},
    {"cTSSkinToneEntry", nTSCASCore::kTypeSkinToneEntry, cITSSkinToneEntry::kInterfaceId,
     cTSSkinToneEntry::kSkinTypeSkinTone, sizeof(cTSSkinToneEntry), cTSSkinToneEntry::kPrimaryVTable,
     cTSSkinToneEntry::kBinableVTable, cTSSkinToneEntry::kSelfDescribingVTable, cTSSkinToneEntry::kSkinToneVTable},
    {"cTSHairToneEntry", nTSCASCore::kTypeHairToneEntry, cITSHairToneEntry::kInterfaceId,
     cTSHairToneEntry::kSkinTypeHairTone, sizeof(cTSHairToneEntry), cTSHairToneEntry::kPrimaryVTable,
     cTSHairToneEntry::kBinableVTable, cTSHairToneEntry::kSelfDescribingVTable, cTSHairToneEntry::kHairToneVTable},
    {"cTSTextureOverlayEntry", nTSCASCore::kTypeTextureOverlayEntry, cITSTextureOverlayEntry::kInterfaceId,
     cTSTextureOverlayEntry::kSkinTypeTextureOverlay, sizeof(cTSTextureOverlayEntry),
     cTSTextureOverlayEntry::kPrimaryVTable, cTSTextureOverlayEntry::kBinableVTable,
     cTSTextureOverlayEntry::kSelfDescribingVTable, cTSTextureOverlayEntry::kTextureOverlayVTable},
    {"cTSMeshOverlayEntry", nTSCASCore::kTypeMeshOverlayEntry, cITSMeshOverlayEntry::kInterfaceId,
     cTSMeshOverlayEntry::kSkinTypeMeshOverlay, sizeof(cTSMeshOverlayEntry), cTSMeshOverlayEntry::kPrimaryVTable,
     cTSMeshOverlayEntry::kBinableVTable, cTSMeshOverlayEntry::kSelfDescribingVTable,
     cTSMeshOverlayEntry::kMeshOverlayVTable},
    {"cTSPartNeutralEntry", nTSCASCore::kTypePartNeutralEntry, cITSPartNeutralEntry::kInterfaceId,
     cTSPartNeutralEntry::kSkinTypePartNeutral, sizeof(cTSPartNeutralEntry), cTSPartNeutralEntry::kPrimaryVTable,
     cTSPartNeutralEntry::kBinableVTable, cTSPartNeutralEntry::kSelfDescribingVTable,
     cTSPartNeutralEntry::kPartNeutralVTable},
    {"cTSPartRegionMaskEntry", nTSCASCore::kTypePartRegionMaskEntry, cITSPartRegionMaskEntry::kInterfaceId,
     cTSPartRegionMaskEntry::kSkinTypePartRegionMask, sizeof(cTSPartRegionMaskEntry),
     cTSPartRegionMaskEntry::kPrimaryVTable, cTSPartRegionMaskEntry::kBinableVTable,
     cTSPartRegionMaskEntry::kSelfDescribingVTable, cTSPartRegionMaskEntry::kPartRegionMaskVTable},
    {"cTSPartArchetypeEntry", nTSCASCore::kTypePartArchetypeEntry, cITSPartArchetypeEntry::kInterfaceId,
     cTSPartArchetypeEntry::kSkinTypeFaceArchetype, sizeof(cTSPartArchetypeEntry),
     cTSPartArchetypeEntry::kPrimaryVTable, cTSPartArchetypeEntry::kBinableVTable,
     cTSPartArchetypeEntry::kSelfDescribingVTable, cTSPartArchetypeEntry::kPartArchetypeVTable},
    {"cTSPartModifierEntry", nTSCASCore::kTypePartModifierEntry, cITSPartModifierEntry::kInterfaceId,
     cTSPartModifierEntry::kSkinTypeFaceModifier, sizeof(cTSPartModifierEntry), cTSPartModifierEntry::kPrimaryVTable,
     cTSPartModifierEntry::kBinableVTable, cTSPartModifierEntry::kSelfDescribingVTable,
     cTSPartModifierEntry::kPartModifierVTable},
    {"cTSPartBodyOptionEntry", nTSCASCore::kTypePartBodyOptionEntry, cITSPartBodyOptionEntry::kInterfaceId,
     cTSPartBodyOptionEntry::kSkinTypeBodyOption, sizeof(cTSPartBodyOptionEntry),
     cTSPartBodyOptionEntry::kPrimaryVTable, cTSPartBodyOptionEntry::kBinableVTable,
     cTSPartBodyOptionEntry::kSelfDescribingVTable, cTSPartBodyOptionEntry::kPartBodyOptionVTable},
};

constexpr uint32_t kInvalidTypes[] = {
    0x00000000u,
    nTSCASCore::kTypeMeshOverlayEntry - 1u,
    nTSCASCore::kTypeMeshOverlayEntry + 1u,
    nTSCASCore::kTypeHairToneEntry - 1u,
    nTSCASCore::kTypeHairToneEntry + 1u,
    nTSCASCore::kTypePartBodyOptionEntry - 1u,
    nTSCASCore::kTypePartBodyOptionEntry + 1u,
    nTSCASCore::kTypeSkinEntry - 1u,
    nTSCASCore::kTypeSkinEntry + 1u,
    0x12345678u,
    0xffffffffu,
};

struct RunSnapshot {
    uint8_t ok = 0;
    bool outChanged = false;
    bool outNonNull = false;
    uint32_t faceOffset = 0;
    uint32_t outVt = 0;
    uint32_t primaryVt = 0;
    uint32_t binableVt = 0;
    uint32_t selfDescVt = 0;
    uint32_t ownVt = 0;
    uint32_t resourceType = 0;
    uint32_t skinType = 0;
    uint32_t refCountAfterQi = 0;
    uint32_t refAfterPrimaryRelease = 0;
    uint32_t refAfterAddRef = 0;
    uint32_t refAfterFirstRelease = 0;
    uint32_t refAfterFinalRelease = 0;
    long long liveBlocks = 0;
    long long liveBytes = 0;
    long long endBlocks = 0;
    long long endBytes = 0;
};

RunSnapshot RunOne(difftest::Context &ctx, int side, uint32_t type, uint32_t iid)
{
    RunSnapshot snap{};
    void *const sentinel = reinterpret_cast<void *>(uintptr_t(0x12345678u));
    void *out = sentinel;
    uint32_t origFactory[4] = {};
    cTSSkinEntryFactory ownFactory;

    AllocationCounter alloc;
    if (side == 0) {
        using OrigFn = uint8_t(__thiscall *)(void *, uint32_t, uint32_t, void **, uint32_t, uint32_t);
        snap.ok = ctx.Original<OrigFn>(0xb76970)(origFactory, type, iid, &out, 0x11111111u, 0x22222222u);
    } else {
        snap.ok = cTSSkinEntryFactoryAdapters::CreateInstanceByType(&ownFactory, nullptr, type, iid, &out, 0x11111111u,
                                                                    0x22222222u)
                      ? 1u
                      : 0u;
    }

    snap.outChanged = (out != sentinel);
    snap.outNonNull = (out != nullptr && out != sentinel);
    snap.liveBlocks = alloc.Blocks();
    snap.liveBytes = alloc.Bytes();

    if (snap.ok && snap.outNonNull) {
        snap.outVt = ReadWord(out, 0);
        void *primary = nullptr;
        const uint8_t qiOk = CallSlot<uint8_t>(out, 0, cITSSkinEntryBase::kInterfaceId, &primary);
        if (qiOk && primary) {
            snap.faceOffset = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(out) -
                                                    reinterpret_cast<uintptr_t>(primary));
            snap.primaryVt = ReadWord(primary, 0x00);
            snap.binableVt = ReadWord(primary, 0x04);
            snap.selfDescVt = ReadWord(primary, 0x08);
            snap.ownVt = ReadWord(primary, 0x78);
            snap.resourceType = CallSlot<uint32_t>(primary, 5);
            snap.skinType = CallSlot<uint32_t>(primary, 12);
            snap.refCountAfterQi = CallSlot<uint32_t>(primary, 11);
            snap.refAfterPrimaryRelease = CallSlot<uint32_t>(primary, 2);
        }
        snap.refAfterAddRef = CallSlot<uint32_t>(out, 1);
        snap.refAfterFirstRelease = CallSlot<uint32_t>(out, 2);
        snap.refAfterFinalRelease = CallSlot<uint32_t>(out, 2);
    }

    snap.endBlocks = alloc.Blocks();
    snap.endBytes = alloc.Bytes();
    return snap;
}

bool SameSnapshot(const RunSnapshot &orig, const RunSnapshot &ours)
{
    return orig.ok == ours.ok && orig.outChanged == ours.outChanged && orig.outNonNull == ours.outNonNull &&
           orig.faceOffset == ours.faceOffset && vtpair::Same(orig.outVt, ours.outVt) &&
           vtpair::Same(orig.primaryVt, ours.primaryVt) && vtpair::Same(orig.binableVt, ours.binableVt) &&
           vtpair::Same(orig.selfDescVt, ours.selfDescVt) && vtpair::Same(orig.ownVt, ours.ownVt) &&
           orig.resourceType == ours.resourceType && orig.skinType == ours.skinType &&
           orig.refCountAfterQi == ours.refCountAfterQi &&
           orig.refAfterPrimaryRelease == ours.refAfterPrimaryRelease &&
           orig.refAfterAddRef == ours.refAfterAddRef &&
           orig.refAfterFirstRelease == ours.refAfterFirstRelease &&
           orig.refAfterFinalRelease == ours.refAfterFinalRelease && orig.liveBlocks == ours.liveBlocks &&
           orig.liveBytes == ours.liveBytes && orig.endBlocks == ours.endBlocks && orig.endBytes == ours.endBytes;
}

// ---- the factory's tables ----

template <size_t Offset> const void *FactoryOwnVTable()
{
    static const cTSSkinEntryFactory probe;
    return reinterpret_cast<const void *>(uintptr_t(ReadWord(&probe, Offset)));
}
const vtpair::Entry kFactoryPairs[] = {
    {"cTSSkinEntryFactory", cTSSkinEntryFactory::kVTable, &FactoryOwnVTable<0>},
    {"cTSSkinEntryFactory+4", cTSSkinEntryFactory::kUnknownVTable, &FactoryOwnVTable<4>},
};
REGISTER_VT_PAIRS(kFactoryPairs);

// A factory as cTSSkinCatalog::Init builds it: ours by its constructor, the original's by hand (its constructor is inline
// there) in a block of the game's operator new.
void *NewFactory(difftest::Context &ctx, bool ours)
{
    if (ours) return new cTSSkinEntryFactory;
    auto *words = static_cast<uint32_t *>(ctx.Original<void *(__cdecl *)(size_t)>(0x824632)(sizeof(cTSSkinEntryFactory)));
    words[0] = svcfx::P(GameAddress<void>(cTSSkinEntryFactory::kVTable));
    words[1] = svcfx::P(GameAddress<void>(cTSSkinEntryFactory::kUnknownVTable));
    words[2] = 0;
    words[3] = 0;
    return words;
}

// ---- Read / Write: the fakes ----

using psfake::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;

enum : unsigned { kRecord = 0, kSource = 2, kChildSegment = 7, kKeyList, kFoundSegment, kPersist, kManager, kListResource, kFramework };
constexpr svcfx::ValueKinds kValueKinds[] = {{kRecord, "ddd"}, {kSource, "d"}, {kPersist, "ddd"}, {kManager, "dd"}};
constexpr uint32_t kInputStreamIid = 0x051b11bd, kOutputStreamIid = 0xc51b11cb;

// What a run's fakes answer.
enum : uint32_t {
    kHasStream = 1,    // the record answers its stream
    kHasChild = 2,     // ... and its segment
    kGivesList = 4,    // the persist system fills the key list
    kListFound = 8,    // ... and says so
    kHasEntry = 0x10,  // the resource answers cITSSkinEntryBase
    kGivesFound = 0x20, // Read: the manager fills the segment
    kFindSays = 0x40,   // ... and says so
    kSaves = 0x20,     // Write: the persist system saves the list
    kXml = 0x40,       // Write: the factory's +0xc byte
    kMasks = 0x80,
};

uint32_t gKey[4];
void *gEntryTable[30];
struct FakeEntry {
    void **table;
} gEntry{gEntryTable};

void LogKeyAt(uint32_t at)
{
    for (int i = 0; i < 4; ++i) Ev(reinterpret_cast<const uint32_t *>(uintptr_t(at))[i]);
}
void LogSet(void *set)
{
    const Blob dump = psfake::DumpSet(set);
    Ev(uint32_t(dump.size()));
    Ev(psfake::Hash(dump.data(), dump.size() * 4));
}
void PutUint32(void *set, const char *name, const void *table, uint32_t value)
{
    InlineAny any{table, value};
    GZServiceString key(name);
    CallSlot<uint8_t, void *, void *>(set, 3, &key, &any);
}
void __fastcall EntryRead(FakeEntry *, void *, void *set, uint32_t list, void *segment)
{
    Ev(0x91d);
    LogSet(set);
    Ev(list);
    Ev(svcfx::Norm(svcfx::P(segment)));
}
void __fastcall EntryWrite(FakeEntry *, void *, void *set, uint32_t list)
{
    Ev(0x91c);
    LogSet(set);
    Ev(list);
    PutUint32(set, "product", GameAddress<const void>(gzany::kUint32VTable), 0x1234u);
    PutUint32(set, "flag", GameAddress<const void>(gzany::kBooleanVTable), 1);
}
uint32_t __fastcall EntryRelease(FakeEntry *, void *)
{
    Ev(0x902);
    return 0;
}

// Writes an out-parameter given as a logged argument word.
void HandOut(uint32_t at, void *object) { std::memcpy(reinterpret_cast<void *>(uintptr_t(at)), &object, sizeof(object)); }
uint32_t Said(uint32_t yes) { return 0x5a00u | (yes ? 1u : 0u); } // a bool with noise above al

uint32_t RecordQI(Obj *self, uint32_t *args)
{
    if (args[0] != self->value[0] || !self->value[1]) return Said(0);
    HandOut(args[1], &psfake::gStream);
    return Said(1);
}
uint32_t RecordChild(Obj *self, uint32_t *args)
{
    if (self->value[2]) HandOut(args[1], &F(kChildSegment));
    return Said(self->value[2]);
}
uint32_t GetResource(Obj *self, uint32_t *args)
{
    LogKeyAt(args[0]);
    if (self->value[0]) HandOut(args[2], &F(kKeyList));
    return Said(self->value[1]);
}
uint32_t SaveResource(Obj *self, uint32_t *) { return Said(self->value[2]); }
uint32_t FindSegment(Obj *self, uint32_t *args)
{
    LogKeyAt(args[0]);
    if (self->value[0]) HandOut(args[1], &F(kFoundSegment));
    return Said(self->value[1]);
}
uint32_t SetKey(Obj *, uint32_t *args)
{
    LogKeyAt(args[0]);
    return Said(1);
}
uint32_t MakeList(Obj *, uint32_t *args) // the key list; not the XML writer the XML serializer asks for
{
    if (args[0] != cTSPersistResKeyList::kClassId) return Said(0);
    HandOut(args[2], &F(kKeyList));
    return Said(1);
}
uint32_t SourceQI(Obj *self, uint32_t *args)
{
    if (args[0] != cITSSkinEntryBase::kInterfaceId || !self->value[0]) return Said(0);
    HandOut(args[1], &gEntry);
    return Said(1);
}

void SetUpFakes(uint32_t type, uint32_t streamIid, uint32_t mask)
{
    svcfx::ResetAll();
    gEntryTable[2] = reinterpret_cast<void *>(&EntryRelease);
    gEntryTable[28] = reinterpret_cast<void *>(&EntryWrite);
    gEntryTable[29] = reinterpret_cast<void *>(&EntryRead);
    const uint32_t key[4] = {type, 0x7f00aa01, 0x55, 0x66};
    std::memcpy(gKey, key, sizeof(gKey));
    svcfx::AddRange(gKey, sizeof(gKey), 0x6e000000);
    svcfx::AddRange(&gEntry, sizeof(gEntry), 0x6c000000);
    svcfx::AddRange(&psfake::gStream, sizeof(psfake::gStream), 0x6d000000);
    F(kRecord).value[0] = streamIid;
    F(kRecord).value[1] = mask & kHasStream;
    F(kRecord).value[2] = mask & kHasChild;
    F(kRecord).Set(0, "dp", 0, &RecordQI);
    F(kRecord).Set(3, 0, gKey);
    F(kRecord).Set(15, "dp", 0, &RecordChild);
    F(kPersist).value[0] = mask & kGivesList;
    F(kPersist).value[1] = mask & kListFound;
    F(kPersist).value[2] = mask & kSaves;
    F(kPersist).Set(3, 0, &F(kManager));
    F(kPersist).Set(5, "pdpdd", 0, &GetResource);
    F(kPersist).Set(16, "pp", 0, &SaveResource);
    F(kManager).value[0] = mask & kGivesFound;
    F(kManager).value[1] = mask & kFindSays;
    F(kManager).Set(34, "pp", 0, &FindSegment);
    F(kKeyList).Set(7, 0, 0x7777);
    F(kKeyList).Set(5, 0, &F(kListResource));
    F(kListResource).Set(4, "p", 0, &SetKey);
    F(kFramework).Set(3, "ddp", 0, &MakeList);
    svcfx::gFrameworkIndex = kFramework;
    F(kSource).value[0] = mask & kHasEntry;
    F(kSource).Set(0, "dp", 0, &SourceQI);
}

std::vector<uint8_t> SkinRecord()
{
    psfake::Bytes r;
    r.U32(gzpropser::kBinaryMagic);
    r.U16(2);
    r.U32(2);
    r.U32(gzany::kTypeUint32);
    r.Text("product");
    r.U32(7);
    r.U32(gzany::kTypeString);
    r.Text("name");
    r.Text("a name longer than the small buffer");
    return r.b;
}

// One Read or Write on one side: the answer, the events, the fakes, the stream and the blocks left allocated.
Blob RunIo(difftest::Context &ctx, bool ours, bool read, uint32_t type, uint32_t mask, const std::vector<uint8_t> &data,
           int failAt)
{
    SetUpFakes(type, read ? kInputStreamIid : kOutputStreamIid, mask);
    psfake::Begin(read, data, failAt, true);
    psfake::g.log.reserve(4096); // the fakes' own growth is not the factory's
    psfake::g.out.reserve(4096);
    alignas(4) uint8_t gameFactory[sizeof(cTSSkinEntryFactory)] = {};
    cTSSkinEntryFactory ownFactory;
    const bool xml = !read && (mask & kXml);
    gameFactory[0xc] = xml;
    ownFactory.mWriteXml = xml;
    auto *resource = reinterpret_cast<cIGZUnknown *>(&F(kSource));
    auto *record = reinterpret_cast<cIGZUnknown *>(&F(kRecord));

    AllocationCounter alloc;
    uint8_t ok;
    if (ours) {
        ok = read ? cTSSkinEntryFactoryAdapters::Read(&ownFactory, nullptr, resource, record)
                  : cTSSkinEntryFactoryAdapters::Write(&ownFactory, nullptr, resource, record);
    } else {
        using Fn = uint8_t(__thiscall *)(void *, void *, void *);
        ok = ctx.Original<Fn>(read ? 0xb7e360 : 0xb821d0)(gameFactory, resource, record);
    }
    alloc.Stop();

    Blob b{ok};
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    svcfx::CaptureFakes(b, kValueKinds);
    b.insert(b.end(), psfake::g.log.begin(), psfake::g.log.end());
    b.push_back(uint32_t(psfake::g.out.size()));
    b.push_back(psfake::Hash(psfake::g.out.data(), psfake::g.out.size()));
    b.push_back(uint32_t(psfake::gStream.refs));
    b.push_back(uint32_t(psfake::gRecord.refs));
    b.push_back(uint32_t(alloc.Blocks()));
    b.push_back(uint32_t(alloc.Bytes()));
    return b;
}

void CompareIo(difftest::Context &ctx, bool read, uint32_t type, uint32_t mask, const std::vector<uint8_t> &data, int failAt,
               uint32_t &succeeded)
{
    const Blob original = RunIo(ctx, false, read, type, mask, data, failAt);
    const Blob ours = RunIo(ctx, true, read, type, mask, data, failAt);
    ++ctx.cases;
    succeeded += original[0];
    if (original != ours) {
        size_t i = 0;
        while (i < original.size() && i < ours.size() && original[i] == ours[i]) ++i;
        ctx.Fail("type %08x mask %02x size %zu fail %d: ok %u/%u, word %zu of %zu/%zu: %08x/%08x", type, mask, data.size(),
                 failAt, original[0], ours[0], i, original.size(), ours.size(), i < original.size() ? original[i] : 0,
                 i < ours.size() ? ours[i] : 0);
    }
    if (ours[ours.size() - 2] != 0) {
        ctx.Fail("type %08x mask %02x size %zu fail %d: %d blocks left", type, mask, data.size(), failAt,
                 int(ours[ours.size() - 2]));
    }
}

} // namespace

DIFF_TEST(SkinFactory_Read, 0xb7e360)
{
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    globals.Set(svcfx::kPersistCell, &F(kPersist));
    const std::vector<uint8_t> whole = SkinRecord();
    const std::vector<uint8_t> cut(whole.begin(), whole.end() - 3);
    uint32_t succeeded = 0;
    const auto run = [&](uint32_t type) {
        for (uint32_t mask = 0; mask < kMasks; ++mask) {
            CompareIo(ctx, true, type, mask, whole, -1, succeeded);
            if (mask & kHasStream) CompareIo(ctx, true, type, mask, cut, -1, succeeded);
        }
    };
    for (const SkinTypeSpec &spec : kValidTypes) run(spec.resourceType);
    // Every type, with its entry, reads whatever else is missing.
    if (succeeded != std::size(kValidTypes) * (kMasks / 4)) ctx.Fail("%u reads succeeded", succeeded);
    for (uint32_t type : kInvalidTypes) run(type);
    if (succeeded != std::size(kValidTypes) * (kMasks / 4)) ctx.Fail("a read of an unknown type succeeded");
}

DIFF_TEST(SkinFactory_Write, 0xb821d0)
{
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    globals.Set(svcfx::kPersistCell, &F(kPersist));
    uint32_t succeeded = 0;
    const auto run = [&](uint32_t type) {
        for (uint32_t mask = 0; mask < kMasks; ++mask) {
            if ((mask & kListFound) && !(mask & kGivesList)) continue; // left out (above)
            for (int failAt = -1; failAt < 4; ++failAt) CompareIo(ctx, false, type, mask, {}, failAt, succeeded);
        }
    };
    for (const SkinTypeSpec &spec : kValidTypes) run(spec.resourceType);
    const uint32_t known = succeeded;
    if (known == 0) ctx.Fail("no write succeeded");
    for (uint32_t type : kInvalidTypes) run(type);
    if (succeeded != known) ctx.Fail("a write of an unknown type succeeded");
}

DIFF_TEST(SkinFactory_CreateInstance, 0x5522d0)
{
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    globals.Set(svcfx::kPersistCell, &F(kPersist));
    const std::vector<uint8_t> data = SkinRecord();
    const auto run = [&](bool ours, uint32_t type, uint32_t mask, uint32_t iid) {
        SetUpFakes(type, kInputStreamIid, mask);
        psfake::Begin(true, data, -1, true);
        psfake::g.log.reserve(4096);
        Blob b; // the test's own growth is not the factory's
        b.reserve(256);
        AllocationCounter alloc;
        void *factory = NewFactory(ctx, ours);
        CallSlot<uint32_t>(factory, 1);
        void *made = nullptr;
        const uint8_t ok = CallSlot<uint8_t, void *, uint32_t, void **, uint32_t, uint32_t>(factory, 3, &F(kRecord), iid,
                                                                                           &made, 1, 2);
        b.push_back(ok);
        b.push_back(made != nullptr);
        if (made) {
            void *base = nullptr;
            b.push_back(CallSlot<uint8_t>(made, 0, uint32_t(cITSSkinEntryBase::kInterfaceId), &base));
            b.push_back(vtpair::ToGame(ReadWord(base, 0)));
            b.push_back(CallSlot<uint32_t>(base, 5));
            b.push_back(CallSlot<uint16_t>(base, 15)); // the product, from the record
            b.push_back(CallSlot<uint32_t>(base, 2));
            b.push_back(CallSlot<uint32_t>(made, 2));
        }
        b.push_back(CallSlot<uint32_t>(factory, 2));
        alloc.Stop();
        b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
        b.insert(b.end(), psfake::g.log.begin(), psfake::g.log.end());
        b.push_back(uint32_t(alloc.Blocks()));
        b.push_back(uint32_t(alloc.Bytes()));
        return b;
    };
    for (const SkinTypeSpec &spec : kValidTypes) {
        for (uint32_t type : {spec.resourceType, spec.resourceType + 1}) {
            for (uint32_t mask : {0u, uint32_t(kHasStream), uint32_t(kHasStream | kHasChild)}) {
                for (uint32_t iid : {spec.ownIid, uint32_t(cITSSkinEntryBase::kInterfaceId), 0xdeadbeefu}) {
                    const Blob original = run(false, type, mask, iid);
                    const Blob ours = run(true, type, mask, iid);
                    ++ctx.cases;
                    const bool makes = type == spec.resourceType && mask != 0 && iid != 0xdeadbeefu;
                    if (original != ours || ours[0] != uint32_t(makes) || ours[ours.size() - 2] != 0) {
                        ctx.Fail("%s type %08x mask %x iid %08x: ok %u/%u, made %u/%u, blocks left %d/%d", spec.name, type, mask,
                                 iid, original[0], ours[0], original[1], ours[1], int(original[original.size() - 2]),
                                 int(ours[ours.size() - 2]));
                    }
                }
            }
        }
    }
}

DIFF_TEST(SkinFactory_Lifetime, 0xb7bd10)
{
    svcfx::AllocatorScope allocator;
    const uint32_t kIids[] = {cTSSkinEntryFactory::kInterfaceId, 1, cTSSkinEntryFactory::kInterfaceId + 1, 0};
    const auto run = [&](bool ours, uint32_t seed) {
        std::mt19937 r(seed);
        Blob b;
        b.reserve(256);
        AllocationCounter alloc;
        auto *const factory = static_cast<uint8_t *>(NewFactory(ctx, ours));
        b.push_back(uint32_t(alloc.Bytes()));
        b.push_back(vtpair::ToGame(ReadWord(factory, 0)));
        b.push_back(vtpair::ToGame(ReadWord(factory, 4)));
        b.push_back(ReadWord(factory, 8));
        b.push_back(factory[0xc]);
        uint32_t refs = CallSlot<uint32_t>(factory, 1);
        for (unsigned op = r() % 20; op > 0; --op) {
            void *const face = factory + (r() % 2 ? 4 : 0);
            const unsigned what = r() % 4;
            if (what < 2) {
                void *out = factory + 0x100; // left alone when refused
                const uint8_t ok = CallSlot<uint8_t>(face, 0, kIids[r() % 4], &out);
                b.push_back(ok);
                b.push_back(uint32_t(static_cast<uint8_t *>(out) - factory));
                refs += ok;
            } else if (what == 2) {
                b.push_back(refs = CallSlot<uint32_t>(face, 1));
            } else if (refs > 1) {
                b.push_back(refs = CallSlot<uint32_t>(face, 2));
            }
            b.push_back(ReadWord(factory, 8));
        }
        if (seed % 3 == 0) { // the deleting destructor for itself: without and with freeing the block
            auto *const end = static_cast<uint8_t *>(CallSlot<void *>(factory + 4, 3, uint32_t(seed % 2)));
            b.push_back(uint32_t(end - factory));
            b.push_back(uint32_t(alloc.Blocks()));
            if (seed % 2 == 0) ctx.Original<void(__cdecl *)(void *, size_t)>(0x824624)(factory, sizeof(cTSSkinEntryFactory));
        } else {
            while (refs > 0) b.push_back(refs = CallSlot<uint32_t>(factory + (r() % 2 ? 4 : 0), 2));
        }
        b.push_back(uint32_t(alloc.Blocks()));
        b.push_back(uint32_t(alloc.Bytes()));
        return b;
    };
    for (uint32_t seed = 0; seed < 600; ++seed) {
        const Blob original = run(false, seed);
        const Blob ours = run(true, seed);
        ++ctx.cases;
        if (original != ours) ctx.Fail("seed %u: %zu/%zu words", seed, original.size(), ours.size());
        if (ours[0] != sizeof(cTSSkinEntryFactory) || ours[ours.size() - 2] != 0) ctx.Fail("seed %u: a block left", seed);
    }
}

DIFF_TEST(SkinEntryFactory_CreateInstanceByType, 0xb76970)
{
    svcfx::AllocatorScope allocator;

    // 1. All 10 valid skin resource types x base, concrete, cross-type, class, and unknown IIDs.
    for (size_t i = 0; i < std::size(kValidTypes); ++i) {
        const SkinTypeSpec &spec = kValidTypes[i];
        const SkinTypeSpec &other = kValidTypes[(i + 1) % std::size(kValidTypes)];
        const uint32_t iids[] = {
            cTSSkinBase::kUnknownIid,
            cTSSkinBase::kPersistResourceIid,
            cITSSkinEntryBase::kInterfaceId,
            cITSBinableResource::kInterfaceId,
            cTSSkinBase::kSelfDescribingIid,
            spec.ownIid,
            other.ownIid,
            cTSPartBodyOptionEntry::kClassId,
            0x00000000u,
            0xdeadbeefu,
        };
        for (uint32_t iid : iids) {
            const RunSnapshot orig = RunOne(ctx, 0, spec.resourceType, iid);
            const RunSnapshot ours = RunOne(ctx, 1, spec.resourceType, iid);
            ++ctx.cases;
            if (!SameSnapshot(orig, ours)) {
                ctx.Fail("%s type=0x%08x iid=0x%08x: ok=%u/%u outChanged=%d/%d faceOff=%u/%u "
                         "type=0x%08x/0x%08x skinType=%u/%u ref=%u/%u live=(%lld,%lld)/(%lld,%lld) end=(%lld,%lld)/(%lld,%lld)",
                         spec.name, spec.resourceType, iid, orig.ok, ours.ok, int(orig.outChanged),
                         int(ours.outChanged), orig.faceOffset, ours.faceOffset, orig.resourceType, ours.resourceType,
                         orig.skinType, ours.skinType, orig.refAfterPrimaryRelease, ours.refAfterPrimaryRelease,
                         orig.liveBlocks, orig.liveBytes, ours.liveBlocks, ours.liveBytes, orig.endBlocks,
                         orig.endBytes, ours.endBlocks, ours.endBytes);
                return;
            }
            if (ours.endBlocks != 0 || ours.endBytes != 0) {
                ctx.Fail("%s type=0x%08x iid=0x%08x leaked: blocks=%lld bytes=%lld", spec.name, spec.resourceType, iid,
                         ours.endBlocks, ours.endBytes);
                return;
            }
            if (ours.ok) {
                if (ours.resourceType != spec.resourceType || ours.skinType != spec.skinType ||
                    ours.refAfterPrimaryRelease != 1u || ours.refAfterFinalRelease != 0u ||
                    ours.liveBytes != static_cast<long long>(spec.size) ||
                    !vtpair::IsTableOf(ours.primaryVt, vtpair::Side::Ours, spec.primaryVtRva) ||
                    !vtpair::IsTableOf(ours.binableVt, vtpair::Side::Ours, spec.binableVtRva) ||
                    !vtpair::IsTableOf(ours.selfDescVt, vtpair::Side::Ours, spec.selfDescVtRva) ||
                    !vtpair::IsTableOf(ours.ownVt, vtpair::Side::Ours, spec.ownVtRva)) {
                    ctx.Fail("%s type=0x%08x iid=0x%08x invariant mismatch: resType=0x%08x skinType=%u liveBytes=%lld",
                             spec.name, spec.resourceType, iid, ours.resourceType, ours.skinType, ours.liveBytes);
                    return;
                }
            }
        }
    }

    // 2. Invalid, boundary, and out-of-range resource types must return false with no allocation and untouched *out.
    const uint32_t probeIids[] = {cTSSkinBase::kUnknownIid, cITSSkinEntryBase::kInterfaceId, 0xdeadbeefu};
    for (uint32_t badType : kInvalidTypes) {
        for (uint32_t iid : probeIids) {
            const RunSnapshot orig = RunOne(ctx, 0, badType, iid);
            const RunSnapshot ours = RunOne(ctx, 1, badType, iid);
            ++ctx.cases;
            if (!SameSnapshot(orig, ours) || ours.ok != 0 || ours.outChanged || ours.liveBlocks != 0 ||
                ours.endBlocks != 0) {
                ctx.Fail("invalid type=0x%08x iid=0x%08x: ok=%u/%u outChanged=%d/%d liveBlocks=%lld/%lld", badType,
                         iid, orig.ok, ours.ok, int(orig.outChanged), int(ours.outChanged), orig.liveBlocks,
                         ours.liveBlocks);
                return;
            }
        }
    }
}
