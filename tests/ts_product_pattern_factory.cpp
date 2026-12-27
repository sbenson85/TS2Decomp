// Differential tests for cTSProductPatternFactory (src/cas/cTSProductPatternFactory.cpp), every slot of both its tables.
// Each side's factory comes from its own constructor and is called through its own vtables.
//
//   PatternFactory_RoundTrip      real entries, sets, serializers, XML writer and XML parser, over a byte-stream fake: an
//                                 entry made by type (slot 4) is filled from random properties, written (slot 6) and made
//                                 again from what was written (slot 3, which reads it by slot 5). Compared: the answers,
//                                 every stream call, the XML itself, and all the new entry saves
//   PatternFactory_Read, _Write   the real set and serializer around a fake record, resource and entry (its load and save
//                                 slots log the set, the save also fills it), with every one of them missing in turn, streams
//                                 that end early or fail, and unknown types. Compared: the answer, every fake call in
//                                 order, reference counts, the bytes written, the blocks left allocated
//                                 (none but the text of the game's XML writer, which its own Release loses)
//   PatternFactory_CreateByType   the five types and others, by every interface: the answer, which face is handed out, the
//                                 object's size, tables, type and count, what is left after its release
//   PatternFactory_Lifetime       random QueryInterface / AddRef / Release calls through both tables, then the last
//                                 Release or the deleting destructor (0xc0ed0e, 0xc0edaa) called for itself
//
// Narrowing:
//   0xc0fdd2: the memory of a new entry is zeroed on both sides: the original leaves three numbers of a new cTSCANHEntry as
//     the memory was (its constructor writes the numbers from +0xb0 to +0xb8 only, 0xc9f816).
#include "cas/cTSProductPatternFactory.h"
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "game/vtable.h"
#include "gz/cRZAutoRefCount.h"
#include "gz_property_set_serializer.h"
#include "inline_any.h"
#include "logging_property_set.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"
#include "world/cTSCANHEntry.h"
#include "world/cTSFenceEntry.h"
#include "world/cTSProductPatternEntry.h"
#include "world/cTSRoofPatternEntry.h"
#include "world/cTSTerrainPaintEntry.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <random>
#include <vector>

namespace {

using difftest::AllocationCounter;
using propfx::KeyServices;
using psfake::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using Factory = cTSProductPatternFactory;

uint32_t ReadWord(const void *p, size_t offset)
{
    uint32_t word = 0;
    std::memcpy(&word, static_cast<const uint8_t *>(p) + offset, sizeof(word));
    return word;
}

template <size_t Offset> const void *FactoryTable()
{
    static const Factory probe;
    return reinterpret_cast<const void *>(uintptr_t(ReadWord(&probe, Offset)));
}
const vtpair::Entry kPairs[] = {
    {"cTSProductPatternFactory", 0xe91d0c, &FactoryTable<0>},
    {"cTSProductPatternFactory+4", 0xe91d2c, &FactoryTable<4>},
};
REGISTER_VT_PAIRS(kPairs);

struct EntryType {
    uint32_t type, ownIid;
    size_t size;
    uint32_t vtable, faceVTable;
};
const EntryType kTypes[] = {
    {Factory::kCoveringType, cITSProductPatternEntry::kIid, sizeof(cTSProductPatternEntry), 0xeb4e84, 0xeb4ef8},
    {Factory::kRoofType, cITSRoofPatternEntry::kIid, sizeof(cTSRoofPatternEntry), 0xeb4f24, 0xeb4f98},
    {Factory::kFenceType, cITSFenceEntry::kIid, sizeof(cTSFenceEntry), 0xeb4fc4, 0xeb5038},
    {Factory::kNeighborhoodObjectType, cITSCANHEntry::kIid, sizeof(cTSCANHEntry), 0xeb5074, 0xeb50e8},
    {Factory::kTerrainPaintType, cITSTerrainPaintEntry::kIid, sizeof(cTSTerrainPaintEntry), cTSTerrainPaintEntry::kVTable,
     cTSTerrainPaintEntry::kPaintFaceVTable},
};
const uint32_t kOtherTypes[] = {0, 0xffffffffu, Factory::kCoveringType + 1, Factory::kRoofType - 1, Factory::kFenceType + 1,
                                Factory::kNeighborhoodObjectType - 1, Factory::kTerrainPaintType + 1, 0x12345678};
constexpr uint32_t kPersistResourceIid = 0x456b8f1d;

// A new factory of either side: in a block of the side's own operator new, from the side's own constructor.
Factory *NewFactory(difftest::Context &ctx, bool ours)
{
    if (ours) return new Factory;
    void *const block = ctx.Original<void *(__cdecl *)(size_t)>(0x824632)(sizeof(Factory));
    std::memset(block, 0xcd, sizeof(Factory));
    return ctx.Original<Factory *(__thiscall *)(void *)>(0xc0e8c8)(block);
}

// ---- the fakes ----

enum : unsigned { kRecord = 8, kResource, kChildSegment, kFoundSegment, kPersist, kManager, kFramework };
constexpr svcfx::ValueKinds kValueKinds[] = {{kRecord, "ddd"}, {kResource, "d"}, {kManager, "dd"}, {kFramework, "d"}};
constexpr uint32_t kInputStreamIid = 0x051b11bd, kOutputStreamIid = 0xc51b11cb;
constexpr uint32_t kXmlWriterClass = 0xed50b6ac, kXmlParserClass = 0x6b6b01d1;
constexpr uint32_t kRecordGroup = 0x4c8cc5c0;

uint32_t gKey[4]; // the record's
difftest::Context *gCtx = nullptr;

// Writes an out-parameter given as a logged argument word.
void HandOut(uint32_t at, void *object) { std::memcpy(reinterpret_cast<void *>(uintptr_t(at)), &object, sizeof(object)); }
uint32_t Said(uint32_t yes) { return 0x5a00u | (yes ? 1u : 0u); } // a bool with noise above al
void LogKeyAt(uint32_t at)
{
    for (int i = 0; i < 4; ++i) Ev(reinterpret_cast<const uint32_t *>(uintptr_t(at))[i]);
}

// The record: value 0 the stream interface it has, 1 whether it answers, 2 whether it knows its segment.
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
void SetUpRecord(uint32_t type, uint32_t streamIid, bool hasStream, bool hasChild)
{
    const uint32_t key[4] = {type, kRecordGroup, 0x55, 0x66};
    std::memcpy(gKey, key, sizeof(gKey));
    Obj &record = F(kRecord);
    record.value[0] = streamIid;
    record.value[1] = hasStream;
    record.value[2] = hasChild;
    record.Set(0, "dx", 0, &RecordQI);
    record.Set(3, "", gKey);
    record.Set(15, "dx", 0, &RecordChild);
}

// The framework's class objects: the game's own XML writer and parser (value 0: whether it has them).
uint32_t MakeObject(Obj *self, uint32_t *args)
{
    if (!self->value[0]) return Said(0);
    if (args[0] != kXmlWriterClass && args[0] != kXmlParserClass) std::abort();
    void *const made = gCtx->Original<void *(__cdecl *)()>(args[0] == kXmlWriterClass ? 0x9c5261 : 0x1ab2a4)();
    void *face = nullptr;
    const bool ok = static_cast<cIGZUnknown *>(made)->QueryInterface(args[1], &face);
    HandOut(args[2], face);
    return ok;
}

void LogStream()
{
    svcfx::gEv.insert(svcfx::gEv.end(), psfake::g.log.begin(), psfake::g.log.end());
    Ev(uint32_t(psfake::g.out.size()));
    for (const uint8_t byte : psfake::g.out) Ev(byte);
    Ev(uint32_t(psfake::gStream.refs));
    Ev(uint32_t(psfake::gRecord.refs));
}

bool Compare(difftest::Context &ctx, const Blob &original, const Blob &ours, const char *what, uint32_t type, uint32_t which)
{
    ++ctx.cases;
    if (original == ours) return true;
    size_t i = 0;
    while (i < original.size() && i < ours.size() && original[i] == ours[i]) ++i;
    ctx.Fail("%s of type %08x, case %x: word %zu of %zu/%zu: %08x/%08x", what, type, which, i, original.size(), ours.size(),
             i < original.size() ? original[i] : 0, i < ours.size() ? ours[i] : 0);
    return false;
}

// The image's operator new, with zeroed blocks (the header's narrowing), and its deletes.
void *__cdecl ZeroNew(size_t size)
{
    void *const block = ::operator new(size);
    std::memset(block, 0, size);
    return block;
}
struct ZeroHeap {
    shape::CodePatch allocate{0x824632u, shape::CodeOf(&ZeroNew)};
    shape::CodePatch freeSized{0x824624u, shape::CodeOf(&propfx::DeleteForImage)};
    shape::CodePatch freeUnsized{0x82540fu, shape::CodeOf(&propfx::DeleteForImage)};
};

// ---- RoundTrip ----

const char *const kWords[] = {"", "a", "sort <&> \"name\"", "fifteen letters", "a text too long for the string's own buffer"};

// Every property the five classes read, most of them there.
void FillSet(propfx::LoggingPropertySet &set, std::mt19937 &rng)
{
    for (const char *name :
         {"name", "description", "modelname", "sort", "rail", "diagrail", "post", "texturetop", "texturetopbump",
          "textureunder", "textureedges", "texturetrim", "material", "surfacetype", "subsort", "filename", "texturetname", "soundsuffix"})
        if (rng() % 6) set.Put(name, std::string(kWords[rng() % std::size(kWords)]));
    for (const char *name :
         {"guid", "cost", "version", "deprecated", "showincatalog", "placementSurface", "allowedinlot", "removeonlotplop",
          "allowedonroad", "thumbnailgroupid", "thumbnailinstanceid", "maywalkover", "posttilespacing", "ishalfwall",
          "bearsload", "noshadow", "isgreenhouse", "mayusebump", "brightness", "brushwidth", "stringsetgroupid", "stringsetid"})
        if (rng() % 6) set.Put(name, rng() % 2 ? uint32_t(rng() % 3) : uint32_t(rng()));
    for (const char *name : {"nicenessmultiplier", "crapscore", "height", "routingcost"})
        if (rng() % 6) set.Put(name, float(int32_t(rng() % 4001) - 2000) / 16.0f);
    if (rng() % 6) set.Put("type", std::string(rng() % 2 ? "floor" : "wall"));
}

// The manager's slot 34: the segment of the record's key is a fake database segment (or not known); any other key is
// KeyServices' to answer.
svcfx::Custom gFindSegment;
bool gFindsRecord;
uint32_t FindRecordSegment(Obj *self, uint32_t *args)
{
    if (reinterpret_cast<const uint32_t *>(uintptr_t(args[0]))[1] != kRecordGroup) return gFindSegment(self, args);
    LogKeyAt(args[0]);
    if (!gFindsRecord) return Said(0);
    HandOut(args[1], KeyServices::Segment());
    ++F(3).refs;
    return Said(1);
}

void LogEntry(cITSPatternEntryBase *entry)
{
    propfx::LoggingPropertySet saved; // logs what it is given
    entry->SaveToPropertySet(&saved);
    Ev(entry->GetType());
    Ev(entry->GetRefCount());
}

Blob RunRoundTrip(difftest::Context &ctx, bool ours, const EntryType &type, uint32_t seed, uint32_t &succeeded)
{
    std::mt19937 rng(seed);
    svcfx::ResetAll();
    svcfx::Globals globals;
    KeyServices::Install(globals, rng, rng());
    svcfx::gFrameworkIndex = 0;
    F(0).value[0] = 1;
    F(0).Values("d");
    F(0).Set(3, "ddx", 0, &MakeObject);
    gFindSegment = KeyServices::Manager().custom[34];
    gFindsRecord = rng() % 2;
    KeyServices::Manager().Set(34, "xx", 0, &FindRecordSegment);

    cRZAutoRefCount<cIGZPersistResourceFactory> factory(NewFactory(ctx, ours));
    cRZAutoRefCount<cITSPatternEntryBase> entry;
    Ev(factory->CreateInstanceByType(type.type, cITSPatternEntryBase::kIid, entry.AsPPVoid(), 0, 0));
    LogEntry(entry.Get());
    {
        propfx::LoggingPropertySet properties;
        FillSet(properties, rng);
        entry->LoadFromPropertySet(&properties, KeyServices::Segment());
    }
    LogEntry(entry.Get());

    auto *const record = reinterpret_cast<cIGZUnknown *>(&F(kRecord));
    SetUpRecord(type.type, kOutputStreamIid, true, false);
    psfake::Begin(false, {}, -1, true);
    const bool written = factory->Write(entry.Get(), record);
    Ev(written);
    LogStream();

    const std::vector<uint8_t> xml = psfake::g.out;
    SetUpRecord(type.type, kInputStreamIid, true, rng() % 2);
    F(kChildSegment).Set(0, "dx", Said(0)); // it is no database segment
    psfake::Begin(true, xml, -1, true);
    const uint32_t iids[] = {1, kPersistResourceIid, cITSPatternEntryBase::kIid, type.ownIid};
    cRZAutoRefCount<cIGZUnknown> made;
    const bool created = factory->CreateInstance(reinterpret_cast<ifaces::cIGZPersistDBRecord *>(record),
                                                 iids[rng() % std::size(iids)], made.AsPPVoid(), 1, 2);
    Ev(created);
    LogStream();
    if (created) {
        cRZAutoRefCount<cITSPatternEntryBase> again;
        Ev(made->QueryInterface(cITSPatternEntryBase::kIid, again.AsPPVoid()));
        Ev(ReadWord(again.Get(), 0) - ReadWord(entry.Get(), 0)); // the same class
        Ev(svcfx::P(made.Get()) - svcfx::P(again.Get()));        // the face that was asked for
        LogEntry(again.Get());
    }
    succeeded += written && created;

    // A record without a stream: the entry is made, but its Read refuses.
    SetUpRecord(type.type, kInputStreamIid, false, false);
    cRZAutoRefCount<cIGZUnknown> refused;
    Ev(factory->CreateInstance(reinterpret_cast<ifaces::cIGZPersistDBRecord *>(record), type.ownIid, refused.AsPPVoid(), 1, 2));
    Ev(refused.Get() != nullptr);
    svcfx::CaptureFakes(svcfx::gEv, kValueKinds);
    return svcfx::gEv;
}

// ---- Read / Write ----

// What a run's fakes answer.
enum : uint32_t {
    kHasStream = 1,    // the record answers its stream
    kHasEntry = 2,     // the resource answers cITSPatternEntryBase
    kGivesFound = 4,   // Read: the manager fills the segment
    kFindSays = 8,     // ... and says so
    kHasChild = 0x10,  // Read: the record answers its segment
    kHasWriter = 4,    // Write: the framework has an XML writer
    kSavesNothing = 8, // Write: the entry leaves the set empty
    kMasks = 0x20,
};

void *gEntryTable[28];
struct FakeEntry {
    void **table;
} gEntry{gEntryTable};
bool gSavesNothing;

void LogSet(void *set)
{
    const Blob dump = psfake::DumpSet(set);
    Ev(uint32_t(dump.size()));
    for (const uint32_t word : dump) Ev(word);
}
uint32_t __fastcall EntryRelease(FakeEntry *, void *)
{
    Ev(0x902);
    return 0;
}
void __fastcall EntrySave(FakeEntry *, void *, void *set)
{
    Ev(0x917);
    LogSet(set);
    if (gSavesNothing) return;
    InlineAny any{GameAddress<const void>(gzany::kUint32VTable), 0x1234u};
    GZServiceString key("cost");
    VirtualSlot<uint8_t(__thiscall *)(void *, void *, void *)>(set, 3)(set, &key, &any);
}
void __fastcall EntryLoad(FakeEntry *, void *, void *set, void *segment)
{
    Ev(0x918);
    LogSet(set);
    Ev(svcfx::Norm(svcfx::P(segment)));
}
uint32_t ResourceQI(Obj *self, uint32_t *args)
{
    if (args[0] != cITSPatternEntryBase::kIid || !self->value[0]) return Said(0);
    HandOut(args[1], &gEntry);
    return Said(1);
}
uint32_t FindSegment(Obj *self, uint32_t *args)
{
    LogKeyAt(args[0]);
    if (self->value[0]) HandOut(args[1], &F(kFoundSegment));
    return Said(self->value[1]);
}

void SetUpFakes(uint32_t type, bool read, uint32_t mask)
{
    svcfx::ResetAll();
    gEntryTable[2] = reinterpret_cast<void *>(&EntryRelease);
    gEntryTable[23] = reinterpret_cast<void *>(&EntrySave);
    gEntryTable[24] = reinterpret_cast<void *>(&EntryLoad);
    SetUpRecord(type, read ? kInputStreamIid : kOutputStreamIid, mask & kHasStream, mask & kHasChild);
    F(kResource).value[0] = mask & kHasEntry;
    F(kResource).Set(0, "dx", 0, &ResourceQI);
    F(kPersist).Set(3, "", &F(kManager));
    F(kManager).value[0] = mask & kGivesFound;
    F(kManager).value[1] = mask & kFindSays;
    F(kManager).Set(34, "xx", 0, &FindSegment);
    F(kFramework).value[0] = mask & kHasWriter;
    F(kFramework).Set(3, "ddx", 0, &MakeObject);
    svcfx::gFrameworkIndex = kFramework;
    gSavesNothing = mask & kSavesNothing;
}

std::vector<uint8_t> BinaryRecord()
{
    psfake::Bytes record;
    record.U32(gzpropser::kBinaryMagic);
    record.U16(2);
    record.U32(2);
    record.U32(gzany::kTypeUint32);
    record.Text("cost");
    record.U32(7);
    record.U32(gzany::kTypeString);
    record.Text("name");
    record.Text("a name longer than the small buffer");
    return record.b;
}

// One Read or Write on one side; the last word is the blocks left allocated.
Blob RunIo(difftest::Context &ctx, bool ours, bool read, uint32_t type, uint32_t mask, const std::vector<uint8_t> &data,
           int failAt)
{
    SetUpFakes(type, read, mask);
    psfake::Begin(read, data, failAt, true);
    psfake::g.log.reserve(4096); // the fakes' own growth is not the factory's
    psfake::g.out.reserve(4096);
    cIGZPersistResourceFactory *const factory = NewFactory(ctx, ours);
    factory->AddRef();
    auto *const resource = reinterpret_cast<cIGZUnknown *>(&F(kResource));
    auto *const record = reinterpret_cast<cIGZUnknown *>(&F(kRecord));

    AllocationCounter alloc;
    const bool ok = read ? factory->Read(resource, record) : factory->Write(resource, record);
    alloc.Stop();
    factory->Release();

    svcfx::gEv.insert(svcfx::gEv.begin(), ok);
    svcfx::CaptureFakes(svcfx::gEv, kValueKinds);
    LogStream();
    Ev(uint32_t(alloc.Bytes()));
    Ev(uint32_t(alloc.Blocks()));
    return svcfx::gEv;
}

void CompareIo(difftest::Context &ctx, bool read, uint32_t type, uint32_t mask, const std::vector<uint8_t> &data, int failAt,
               uint32_t &succeeded)
{
    const Blob original = RunIo(ctx, false, read, type, mask, data, failAt);
    const Blob ours = RunIo(ctx, true, read, type, mask, data, failAt);
    succeeded += original[0];
    Compare(ctx, original, ours, read ? "Read" : "Write", type, mask | uint32_t(failAt + 1) << 8 | uint32_t(data.size()) << 16);
    // The XML writer that was used loses its text (its Release frees the object as its base: gz/cGZXmlWriter.h).
    const bool known = std::any_of(std::begin(kTypes), std::end(kTypes),
                                   [&](const EntryType &entry) { return entry.type == type; });
    const bool writes = !read && known && (mask & 0xf) == (kHasStream | kHasEntry | kHasWriter);
    if (ours.back() != uint32_t(writes)) ctx.Fail("type %08x mask %02x: %d blocks left", type, mask, int(ours.back()));
}

} // namespace

DIFF_TEST(PatternFactory_RoundTrip, 0xc0fd52)
{
    gCtx = &ctx;
    svcfx::AllocatorScope allocator;
    ZeroHeap heap;
    constexpr uint32_t kSeeds = 100;
    for (const EntryType &type : kTypes) {
        uint32_t succeeded[2] = {};
        for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
            const Blob original = RunRoundTrip(ctx, false, type, seed, succeeded[0]);
            Compare(ctx, original, RunRoundTrip(ctx, true, type, seed, succeeded[1]), "round trip", type.type, seed);
        }
        if (succeeded[0] != kSeeds || succeeded[1] != kSeeds)
            ctx.Fail("type %08x: %u and %u of %u round trips worked", type.type, succeeded[0], succeeded[1], kSeeds);
    }
}

DIFF_TEST(PatternFactory_Read, 0xc14452)
{
    gCtx = &ctx;
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    globals.Set(svcfx::kPersistCell, &F(kPersist));
    const std::vector<uint8_t> whole = BinaryRecord();
    const std::vector<uint8_t> cut(whole.begin(), whole.end() - 3);
    uint32_t succeeded = 0;
    const auto run = [&](uint32_t type) {
        for (uint32_t mask = 0; mask < kMasks; ++mask) {
            CompareIo(ctx, true, type, mask, whole, -1, succeeded);
            CompareIo(ctx, true, type, mask, cut, -1, succeeded);
            CompareIo(ctx, true, type, mask, whole, 0, succeeded);
        }
    };
    for (const EntryType &type : kTypes) run(type.type);
    // Every type, with its stream and entry, reads whatever else is missing.
    if (succeeded != std::size(kTypes) * (kMasks / 4)) ctx.Fail("%u reads succeeded", succeeded);
    for (const uint32_t type : kOtherTypes) run(type);
    if (succeeded != std::size(kTypes) * (kMasks / 4)) ctx.Fail("a read of an unknown type succeeded");
}

DIFF_TEST(PatternFactory_Write, 0xc1497a)
{
    gCtx = &ctx;
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    uint32_t succeeded = 0;
    const auto run = [&](uint32_t type) {
        for (uint32_t mask = 0; mask < kHasChild; ++mask)
            for (int failAt = -1; failAt < 2; ++failAt) CompareIo(ctx, false, type, mask, {}, failAt, succeeded);
    };
    for (const EntryType &type : kTypes) run(type.type);
    const uint32_t known = succeeded;
    if (known < std::size(kTypes)) ctx.Fail("only %u writes succeeded", known);
    for (const uint32_t type : kOtherTypes) run(type);
    if (succeeded != known) ctx.Fail("a write of an unknown type succeeded");
}

DIFF_TEST(PatternFactory_CreateByType, 0xc0fdd2)
{
    svcfx::AllocatorScope allocator;
    const auto run = [&](bool ours, uint32_t type, uint32_t iid) {
        void *const untouched = &ctx;
        void *out = untouched;
        Blob b;
        b.reserve(64); // the test's own growth is not the factory's
        cIGZPersistResourceFactory *const factory = NewFactory(ctx, ours);
        factory->AddRef();
        AllocationCounter alloc;
        const bool ok = factory->CreateInstanceByType(type, iid, &out, 1, 2);
        b.push_back(ok);
        b.push_back(out == untouched);
        b.push_back(uint32_t(alloc.Blocks()));
        b.push_back(uint32_t(alloc.Bytes()));
        if (ok) {
            void *base = nullptr;
            b.push_back(static_cast<cIGZUnknown *>(out)->QueryInterface(cITSPatternEntryBase::kIid, &base));
            auto *const entry = static_cast<cITSPatternEntryBase *>(base);
            b.push_back(uint32_t(static_cast<uint8_t *>(out) - static_cast<uint8_t *>(base)));
            b.push_back(vtpair::ToGame(ReadWord(base, 0)));
            b.push_back(vtpair::ToGame(ReadWord(base, 0x78)));
            b.push_back(entry->GetType());
            b.push_back(entry->GetPatternKind());
            b.push_back(entry->GetRefCount());
            b.push_back(entry->Release());
            b.push_back(static_cast<cIGZUnknown *>(out)->Release());
        }
        alloc.Stop();
        b.push_back(uint32_t(alloc.Bytes()));
        b.push_back(uint32_t(alloc.Blocks()));
        factory->Release();
        return b;
    };
    for (const EntryType &type : kTypes) {
        for (const uint32_t iid : {1u, kPersistResourceIid, uint32_t(cITSPatternEntryBase::kIid), type.ownIid,
                                   type.ownIid + 1, 0u, Factory::kInterfaceId}) {
            const Blob original = run(false, type.type, iid);
            const Blob ours = run(true, type.type, iid);
            Compare(ctx, original, ours, "CreateInstanceByType", type.type, iid);
            const bool known =
                iid == 1 || iid == kPersistResourceIid || iid == cITSPatternEntryBase::kIid || iid == type.ownIid;
            if (ours[0] != uint32_t(known) || ours.back() != 0) ctx.Fail("type %08x as %08x: made %u", type.type, iid, ours[0]);
            if (known && (ours[3] != type.size || ours[6] != svcfx::P(GameAddress<void>(type.vtable)) ||
                          ours[7] != svcfx::P(GameAddress<void>(type.faceVTable))))
                ctx.Fail("type %08x: not the class expected", type.type);
        }
    }
    for (const uint32_t type : kOtherTypes) {
        const Blob ours = run(true, type, cITSPatternEntryBase::kIid);
        Compare(ctx, run(false, type, cITSPatternEntryBase::kIid), ours, "CreateInstanceByType", type, 0);
        if (ours[0] || !ours[1] || ours[2]) ctx.Fail("type %08x made something", type);
    }
}

DIFF_TEST(PatternFactory_Lifetime, 0xc14428)
{
    // The game's tables: QueryInterface and its thunk, the two creators, Read and Write, the deleting destructor's thunk.
    const struct {
        uint32_t table;
        unsigned slot;
        uint32_t function;
    } kSlots[] = {{0xe91d0c, 0, 0xc14428}, {0xe91d0c, 1, 0x1dab20}, {0xe91d0c, 2, 0x1e3970}, {0xe91d0c, 3, 0xc0fd52},
                  {0xe91d0c, 4, 0xc0fdd2}, {0xe91d0c, 5, 0xc14452}, {0xe91d0c, 6, 0xc1497a}, {0xe91d2c, 0, 0xc1444a},
                  {0xe91d2c, 3, 0xc0ed0e}};
    for (const auto &slot : kSlots) {
        ++ctx.cases;
        if (shape::GameVTable(slot.table)[slot.slot] != GameAddress<void>(slot.function))
            ctx.Fail("slot %u of the game's table %#x is not %#x", slot.slot, slot.table, slot.function);
    }

    svcfx::AllocatorScope allocator;
    const uint32_t kIids[] = {Factory::kInterfaceId, 1, Factory::kInterfaceId + 1, 0};
    const auto run = [&](bool ours, uint32_t seed) {
        std::mt19937 rng(seed);
        Blob b;
        b.reserve(256);
        AllocationCounter alloc;
        auto *const factory = reinterpret_cast<uint8_t *>(NewFactory(ctx, ours));
        b.push_back(uint32_t(alloc.Bytes()));
        b.push_back(vtpair::ToGame(ReadWord(factory, 0)));
        b.push_back(vtpair::ToGame(ReadWord(factory, 4)));
        b.push_back(ReadWord(factory, 8));
        uint32_t refs = reinterpret_cast<cIGZUnknown *>(factory)->AddRef();
        for (unsigned op = rng() % 20; op > 0; --op) {
            auto *const face = reinterpret_cast<cIGZUnknown *>(factory + (rng() % 2 ? 4 : 0));
            const unsigned what = rng() % 4;
            if (what < 2) {
                void *out = factory + 0x100; // left alone when refused
                const bool ok = face->QueryInterface(kIids[rng() % 4], &out);
                b.push_back(ok);
                b.push_back(uint32_t(static_cast<uint8_t *>(out) - factory));
                refs += ok;
            } else if (what == 2) {
                b.push_back(refs = face->AddRef());
            } else if (refs > 1) {
                b.push_back(refs = face->Release());
            }
            b.push_back(ReadWord(factory, 8));
        }
        if (seed % 3 == 0) { // the deleting destructor for itself: without and with freeing the block
            void *const unknown = factory + 4;
            const auto destroy = VirtualSlot<uint8_t *(__thiscall *)(void *, uint32_t)>(unknown, 3);
            b.push_back(uint32_t(destroy(unknown, seed % 2) - factory));
            b.push_back(uint32_t(alloc.Blocks()));
            if (seed % 2 == 0) ctx.Original<void(__cdecl *)(void *, size_t)>(0x824624)(factory, sizeof(Factory));
        } else {
            while (refs > 0) b.push_back(refs = reinterpret_cast<cIGZUnknown *>(factory + (rng() % 2 ? 4 : 0))->Release());
        }
        b.push_back(uint32_t(alloc.Bytes()));
        b.push_back(uint32_t(alloc.Blocks()));
        return b;
    };
    for (uint32_t seed = 0; seed < 600; ++seed) {
        const Blob ours = run(true, seed);
        Compare(ctx, run(false, seed), ours, "lifetime", 0, seed);
        if (ours[0] != sizeof(Factory) || ours.back() != 0) ctx.Fail("seed %u: a block left", seed);
    }
}
