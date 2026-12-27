// Differential tests for cTSModelMaterialEntryFactory (src/cas/cTSModelMaterialEntryFactory.cpp), every slot of both its
// tables. The game has no constructor of its own for it (cTSMaterialCatalog::Init builds it inline): the original's side is
// a block with the game's two tables and a count of 0, called through them; ours is `new` of the class.
//
//   ModelMaterialFactory_RoundTrip   real entries, sets, serializers, XML writer and XML parser over a byte-stream fake: an
//                                    entry made by type (slot 4) is filled, written (slot 6) and made again from what was
//                                    written (slot 3, which reads it by slot 5). Compared: the answers, every stream call,
//                                    the XML itself, and everything the new entry saves
//   ModelMaterialFactory_Read, _Write the real set and serializer around a fake record, resource and entry (its load and
//                                    save slots log the set, the save also fills it), with each of them missing in turn,
//                                    streams that end early or fail, and unknown types. Compared: the answer, every fake
//                                    call in order, reference counts, the bytes written, the blocks left allocated (none
//                                    but the text of the game's XML writer, which its own Release loses)
//   ModelMaterialFactory_Lifetime    random QueryInterface / AddRef / Release calls through both tables, then the last
//                                    Release or the deleting destructor called for itself
#include "cas/cTSModelMaterialEntry.h"
#include "cas/cTSModelMaterialEntryFactory.h"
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

#include <cstdint>
#include <cstring>
#include <iterator>
#include <random>
#include <string>
#include <vector>

namespace {

using difftest::AllocationCounter;
using psfake::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using Factory = cTSModelMaterialEntryFactory;

constexpr uint32_t kFactoryVTable = 0xebabf4, kUnknownVTable = 0xebac14;
constexpr uint32_t kType = cTSModelMaterialEntry::kResourceType;
constexpr uint32_t kPersistResourceIid = 0x456b8f1d;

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
    {"cTSModelMaterialEntryFactory", kFactoryVTable, &FactoryTable<0>},
    {"cTSModelMaterialEntryFactory+4", kUnknownVTable, &FactoryTable<4>},
};
REGISTER_VT_PAIRS(kPairs);

// A new factory of either side, its count 0: the original's as cTSMaterialCatalog::Init leaves it.
cIGZPersistResourceFactory *NewFactory(difftest::Context &ctx, bool ours)
{
    if (ours) return new Factory;
    void *const block = ctx.Original<void *(__cdecl *)(size_t)>(0x824632)(sizeof(Factory));
    const void *const tables[2] = {GameAddress<void>(kFactoryVTable), GameAddress<void>(kUnknownVTable)};
    std::memset(block, 0, sizeof(Factory));
    std::memcpy(block, tables, sizeof(tables));
    return static_cast<cIGZPersistResourceFactory *>(block);
}

// ---- the fakes ----

enum : unsigned { kRecord = 8, kResource, kFramework };
constexpr svcfx::ValueKinds kValueKinds[] = {{kRecord, "dd"}, {kResource, "dd"}, {kFramework, "d"}};
constexpr uint32_t kInputStreamIid = 0x051b11bd, kOutputStreamIid = 0xc51b11cb;
constexpr uint32_t kXmlWriterClass = 0xed50b6ac, kXmlParserClass = 0x6b6b01d1;

uint32_t gKey[4]; // the record's
difftest::Context *gCtx = nullptr;

// Writes an out-parameter given as a logged argument word.
void HandOut(uint32_t at, void *object) { std::memcpy(reinterpret_cast<void *>(uintptr_t(at)), &object, sizeof(object)); }
uint32_t Said(uint32_t yes) { return 0x5a00u | (yes ? 1u : 0u); } // a bool with noise above al

// The record: value 0 the stream interface it has, 1 whether it answers.
uint32_t RecordQI(Obj *self, uint32_t *args)
{
    if (args[0] != self->value[0] || !self->value[1]) return Said(0);
    HandOut(args[1], &psfake::gStream);
    return Said(1);
}
void SetUpRecord(uint32_t type, uint32_t streamIid, bool hasStream)
{
    const uint32_t key[4] = {type, 0x4c8cc5c0, 0x55, 0x66};
    std::memcpy(gKey, key, sizeof(gKey));
    Obj &record = F(kRecord);
    record.value[0] = streamIid;
    record.value[1] = hasStream;
    record.Set(0, "dx", 0, &RecordQI);
    record.Set(3, "", gKey);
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

// ---- RoundTrip ----

const char *const kWords[] = {"", "a", "subset <&> \"name\"", "fifteen letters", "a text too long for the string's own buffer"};

void FillEntry(cTSModelMaterialEntry &entry, std::mt19937 &rng)
{
    entry.mName = kWords[rng() % std::size(kWords)];
    entry.SetCreator({uint32_t(rng()), uint32_t(rng()), uint32_t(rng()), uint32_t(rng())});
    entry.SetFlags(rng());
    entry.SetObjectGuid(rng());
    entry.SetModelName(kWords[rng() % std::size(kWords)]);
    entry.SetSubsetName(kWords[rng() % std::size(kWords)]);
    entry.SetDefaultMaterial(rng() % 2);
    entry.SetMaterialStateFlags(rng());
    entry.SetObjectStateIndex(int32_t(rng()));
    entry.SetFamily({uint32_t(rng()), uint32_t(rng()), uint32_t(rng()), uint32_t(rng())});
}

void LogEntry(cITSModelMaterialEntryBase *entry)
{
    propfx::LoggingPropertySet saved; // logs what it is given
    entry->SaveToPropertySet(&saved);
    Ev(entry->GetType());
    Ev(entry->GetRefCount());
}

Blob RunRoundTrip(difftest::Context &ctx, bool ours, uint32_t seed, uint32_t &succeeded)
{
    std::mt19937 rng(seed);
    svcfx::ResetAll();
    svcfx::Globals globals;
    propfx::KeyServices::Install(globals, rng, rng());
    svcfx::gFrameworkIndex = 0;
    F(0).value[0] = 1;
    F(0).Values("d");
    F(0).Set(3, "ddx", 0, &MakeObject);

    cRZAutoRefCount<cIGZPersistResourceFactory> factory(NewFactory(ctx, ours));
    cRZAutoRefCount<cITSModelMaterialEntryBase> entry;
    Ev(factory->CreateInstanceByType(kType, cITSModelMaterialEntryBase::kIid, entry.AsPPVoid(), 0, 0));
    LogEntry(entry.Get());
    // Both sides' entries have the one layout (its own test: cas_model_material_entry.cpp).
    FillEntry(*static_cast<cTSModelMaterialEntry *>(static_cast<cTSMaterialBase *>(entry.Get())), rng);
    LogEntry(entry.Get());

    auto *const record = reinterpret_cast<cIGZUnknown *>(&F(kRecord));
    SetUpRecord(kType, kOutputStreamIid, true);
    psfake::Begin(false, {}, -1, true);
    const bool written = factory->Write(entry.Get(), record);
    Ev(written);
    LogStream();

    const std::vector<uint8_t> xml = psfake::g.out;
    SetUpRecord(kType, kInputStreamIid, true);
    psfake::Begin(true, xml, -1, true);
    const uint32_t iids[] = {1, kPersistResourceIid, cITSModelMaterialEntryBase::kIid, cITSModelMaterialEntry::kIid};
    cRZAutoRefCount<cIGZUnknown> made;
    const bool created = factory->CreateInstance(reinterpret_cast<ifaces::cIGZPersistDBRecord *>(record),
                                                 iids[rng() % std::size(iids)], made.AsPPVoid(), 1, 2);
    Ev(created);
    LogStream();
    if (created) {
        cRZAutoRefCount<cITSModelMaterialEntryBase> again;
        Ev(made->QueryInterface(cITSModelMaterialEntryBase::kIid, again.AsPPVoid()));
        Ev(ReadWord(again.Get(), 0) - ReadWord(entry.Get(), 0)); // the same class
        Ev(svcfx::P(made.Get()) - svcfx::P(again.Get()));        // the face that was asked for
        LogEntry(again.Get());
    }
    succeeded += written && created;

    // A record without a stream (the entry is made, but its Read refuses), and one of another type.
    for (const bool hasStream : {false, true}) {
        SetUpRecord(hasStream ? kType + 1 : kType, kInputStreamIid, hasStream);
        cRZAutoRefCount<cIGZUnknown> refused;
        Ev(factory->CreateInstance(reinterpret_cast<ifaces::cIGZPersistDBRecord *>(record), 1, refused.AsPPVoid(), 1, 2));
        Ev(refused.Get() != nullptr);
    }
    svcfx::CaptureFakes(svcfx::gEv, kValueKinds);
    return svcfx::gEv;
}

// ---- Read / Write ----

// What a run's fakes answer.
enum : uint32_t {
    kHasStream = 1,    // the record answers its stream
    kHasEntry = 2,     // the resource answers the entry's interface
    kHasWriter = 4,    // Write: the framework has an XML writer
    kSavesNothing = 8, // Write: the entry leaves the set empty
};

void *gEntryTable[20];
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
    Ev(0x910);
    LogSet(set);
    if (gSavesNothing) return;
    InlineAny any{GameAddress<const void>(gzany::kUint32VTable), 0x1234u};
    GZServiceString key("cost");
    VirtualSlot<uint8_t(__thiscall *)(void *, void *, void *)>(set, 3)(set, &key, &any);
}
void __fastcall EntryLoad(FakeEntry *, void *, void *set)
{
    Ev(0x90d);
    LogSet(set);
}
// The resource: value 0 whether it answers, 1 the interface of the entry it has (loading and saving ask for two).
uint32_t ResourceQI(Obj *self, uint32_t *args)
{
    if (args[0] != self->value[1] || !self->value[0]) return Said(0);
    HandOut(args[1], &gEntry);
    return Said(1);
}

void SetUpFakes(uint32_t type, bool read, uint32_t mask)
{
    svcfx::ResetAll();
    gEntryTable[2] = reinterpret_cast<void *>(&EntryRelease);
    gEntryTable[13] = reinterpret_cast<void *>(&EntryLoad); // cITSModelMaterialEntry's
    gEntryTable[16] = reinterpret_cast<void *>(&EntrySave); // cITSModelMaterialEntryBase's
    SetUpRecord(type, read ? kInputStreamIid : kOutputStreamIid, mask & kHasStream);
    F(kResource).value[0] = mask & kHasEntry;
    F(kResource).value[1] = read ? cITSModelMaterialEntry::kIid : cITSModelMaterialEntryBase::kIid;
    F(kResource).Set(0, "dx", 0, &ResourceQI);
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
    svcfx::gEv.reserve(4096);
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
    // The XML writer that was used loses its text when that is a block (its Release frees the object as its base:
    // gz/cGZXmlWriter.h); nothing else is left. Compare has checked that the original leaves the same.
    const bool writes = !read && type == kType && (mask & 7) == (kHasStream | kHasEntry | kHasWriter);
    if (ours.back() > uint32_t(writes)) ctx.Fail("type %08x mask %02x: %d blocks left", type, mask, int(ours.back()));
}

const uint32_t kOtherTypes[] = {0, 0xffffffffu, kType + 1, kType - 1, 0xcca8e925u};

} // namespace

DIFF_TEST(ModelMaterialFactory_RoundTrip, 0xd07560)
{
    gCtx = &ctx;
    svcfx::AllocatorScope allocator;
    propfx::ImageHeap heap;
    constexpr uint32_t kSeeds = 200;
    uint32_t succeeded[2] = {};
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
        const Blob original = RunRoundTrip(ctx, false, seed, succeeded[0]);
        Compare(ctx, original, RunRoundTrip(ctx, true, seed, succeeded[1]), "round trip", kType, seed);
    }
    if (succeeded[0] != kSeeds || succeeded[1] != kSeeds)
        ctx.Fail("%u and %u of %u round trips worked", succeeded[0], succeeded[1], kSeeds);
}

DIFF_TEST(ModelMaterialFactory_Read, 0xd07560)
{
    gCtx = &ctx;
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    const std::vector<uint8_t> whole = BinaryRecord();
    const std::vector<uint8_t> cut(whole.begin(), whole.end() - 3);
    uint32_t succeeded = 0;
    const auto run = [&](uint32_t type) {
        for (uint32_t mask = 0; mask < 4; ++mask) {
            CompareIo(ctx, true, type, mask, whole, -1, succeeded);
            CompareIo(ctx, true, type, mask, cut, -1, succeeded);
            CompareIo(ctx, true, type, mask, whole, 0, succeeded);
        }
    };
    run(kType);
    if (succeeded != 1) ctx.Fail("%u reads succeeded", succeeded);
    for (const uint32_t type : kOtherTypes) run(type);
    if (succeeded != 1) ctx.Fail("a read of an unknown type succeeded");
}

DIFF_TEST(ModelMaterialFactory_Write, 0xd07f00)
{
    gCtx = &ctx;
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    uint32_t succeeded = 0;
    const auto run = [&](uint32_t type) {
        for (uint32_t mask = 0; mask < 16; ++mask)
            for (int failAt = -1; failAt < 2; ++failAt) CompareIo(ctx, false, type, mask, {}, failAt, succeeded);
    };
    run(kType);
    const uint32_t known = succeeded;
    if (known == 0) ctx.Fail("no write succeeded");
    for (const uint32_t type : kOtherTypes) run(type);
    if (succeeded != known) ctx.Fail("a write of an unknown type succeeded");
}

DIFF_TEST(ModelMaterialFactory_Lifetime, 0xb7bd10)
{
    // The game's tables: the folded cIGZUnknown slots and their thunks, the two creators, Read and Write, the deleting
    // destructor's thunk.
    const struct {
        uint32_t table;
        unsigned slot;
        uint32_t function;
    } kSlots[] = {{kFactoryVTable, 0, 0xb7bd10}, {kFactoryVTable, 1, 0x1dab20}, {kFactoryVTable, 2, 0x1e3970},
                  {kFactoryVTable, 3, 0x5522d0}, {kFactoryVTable, 4, 0xd05df0}, {kFactoryVTable, 5, 0xd07560},
                  {kFactoryVTable, 6, 0xd07f00}, {kUnknownVTable, 0, 0xb7bd37}, {kUnknownVTable, 3, 0xb87779}};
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
