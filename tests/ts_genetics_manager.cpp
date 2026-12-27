// Differential tests for nTSGenetics::cTSGeneticsManager (src/ts/cTSGeneticsManager.cpp, cTSGeneticsInheritance.cpp; lane
// 261222zn), every function of the class and its helpers:
//   0x4f8f50 Create, 0x4f5e10 the deleting destructor, 0x4fb670 QueryInterface, 0x4fb6d0 Release, 0x4f6f40 CreateDNA,
//   0x4f9f60 GetDNA, 0x4fb710 RemoveDNA, 0x4fd580 SetDNA, 0x4fda10 RandomizePersonality, 0x4fd5c0 RandomizeFacialFeatures,
//   0x4f90a0 GetExpressedHairTone, 0x4f8640 Breed; 0x4f7b80 InheritGenes, 0x4fa6f0 InheritGene, 0x4f5ea0 MixMarkings,
//   0x4f7030 InheritFace, 0x4fa540 PickAllele; 0x4f5de0 SameKey, 0x4f5b00 the marking's constructor, 0xb5f0f0 BaseCoatKey,
//   0xc0c184 AspirationOf, 0xc0c280 PetTraitsOf, 0xc0c31a NearestTo, 0xc0c56b StoreTraits.
//
// Three runs per case: the game's manager through the game's vtable, ours through our vtable, ours through the hook adapters.
// Everything around the manager is a fake that keeps state (genes, Person Data, catalogue entries); a run is what it answers,
// its calls that change something, in order, the state it leaves, the random generator's included, and the blocks it leaks.
//
// Not compared, because no caller can see it:
// - how often a getter is asked (0x4f8640, 0x4fda10, 0x4fa6f0, 0x4f7030 ask some twice), and the order in which Person Data
//   words are stored (0x4f8640, 0x4fda10): the words left are;
// - the second, unused generator of 0x4f8f50 (the clock's seed is a stand-in's on both sides);
// - a DNA object 0x4f9f60 makes and drops when the table has no data for the neighbour;
// - a neighbour without person data and without DNA: 0x4f9f60 (and so 0x4fd5c0 and 0x4f8640) crashes on one, ours answers
//   false. Every neighbour the game makes has person data;
// - the manager's +0x14..0x1f, which 0x4f8f50 leaves as the heap had them.
#include "sided_object.h"
#include "ts_services_fixture.h"

#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSHairToneEntry.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "gz/cGZTimerService.h"
#include "ifaces/GscObjectTableStub.h"
#include "ifaces/NbrOwnerInfoStub.h"
#include "ifaces/NbrPersonDataStub.h"
#include "ifaces/cIGZCOMStub.h"
#include "ifaces/cIGZFrameWorkStub.h"
#include "ifaces/cIGZPropertySetStringStub.h"
#include "ifaces/cITSCASBodyPartSystemStub.h"
#include "ifaces/cITSGlobalsStub.h"
#include "ifaces/cITSNeighborGeneticDataTableStub.h"
#include "ifaces/cITSNeighborManagerStub.h"
#include "ifaces/cITSNeighborStub.h"
#include "ifaces/cITSPersistSystemStub.h"
#include "ifaces/cITSPersonStub.h"
#include "ifaces/cITSSimOutfitDataStub.h"
#include "ifaces/cITSSkinCatalogStub.h"
#include "ifaces/cITSSkinEntryBaseStub.h"
#include "ts/cTSGeneticsManager.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <map>
#include <random>
#include <string>
#include <vector>

namespace {

using namespace sided;
using namespace nTSGenetics;
using Manager = cTSGeneticsManager;

const void *OwnVTable()
{
    alignas(8) static uint8_t memory[sizeof(Manager)]; // never destroyed: its destructor does nothing
    static const void *const manager = ::new (memory) Manager;
    return *static_cast<const void *const *>(manager);
}
const vtpair::Entry kVtPairs[] = {{"cTSGeneticsManager", Manager::kOriginalVTable, &OwnVTable}};
REGISTER_VT_PAIRS(kVtPairs);

// ---- the record of a run ----

using Lines = std::vector<std::string>;
Lines gLog;

void Log(const char *format, ...)
{
    difftest::NotCounted bookkeeping;
    char text[600];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    gLog.push_back(text);
}

#define UNASKED                                                                                                          \
    [[noreturn]] void Unasked(const char *iface, const char *slot) const                                                 \
    {                                                                                                                    \
        std::fprintf(stderr, "not expected: %s::%s\n", iface, slot);                                                     \
        std::abort();                                                                                                    \
    }

template <class T> struct Cell {
    T *const cell;
    const T saved;
    Cell(uint32_t rva, T value) : cell(GameAddress<T>(rva)), saved(*cell) { *cell = value; }
    ~Cell() { *cell = saved; }
    Cell(const Cell &) = delete;
    Cell &operator=(const Cell &) = delete;
};

// ---- the catalogue ----

struct FakeProperties : ifaces::cITSSkinEntryBaseStub<FakeProperties> {
    float genetic = 0;
    UNASKED
    float GetGenetic() override { return genetic; }
};

// Skin tones and hair tones: the slots the manager uses are the same.
struct FakeTone : nTSCASCore::cITSHairToneEntry {
    FakeProperties properties;
    cGZPersistResourceKey family{};
    bool QueryInterface(uint32_t, void **) override { std::abort(); }
    uint32_t AddRef() override { std::abort(); }
    uint32_t Release() override { std::abort(); }
    nTSCASCore::cITSSkinEntryBase *GetSkinEntryBase() override
    {
        return reinterpret_cast<nTSCASCore::cITSSkinEntryBase *>(&properties);
    }
    const cGZPersistResourceKey *GetFamily() override { return &family; }
    const cGZPersistResourceKey *GetProxy() override { std::abort(); }
    const char *GetPreview() override { std::abort(); }
};
struct FakeOverlay : nTSCASCore::cITSTextureOverlayEntry {
    FakeProperties properties;
    cGZPersistResourceKey family{};
    uint32_t subtype = 3;
    bool QueryInterface(uint32_t, void **) override { std::abort(); }
    uint32_t AddRef() override { std::abort(); }
    uint32_t Release() override { std::abort(); }
    nTSCASCore::cITSSkinEntryBase *GetSkinEntryBase() override
    {
        return reinterpret_cast<nTSCASCore::cITSSkinEntryBase *>(&properties);
    }
    uint32_t GetSubtype() override { return subtype; }
    const cGZPersistResourceKey *GetFamily() override { return &family; }
    uint32_t GetLayer() override { std::abort(); }
    uint32_t GetBin() override { std::abort(); }
    const cGZPersistResourceKey *GetSkinTone() override { std::abort(); }
    const cGZPersistResourceKey *GetHairTone() override { std::abort(); }
    uint32_t GetCoatColor() override { std::abort(); }
    cGZPersistResourceKey GetMaterialKey() override { std::abort(); }
    cGZPersistResourceKey GetMaskMaterialKey() override { std::abort(); }
    uint16_t GetCategory() override { std::abort(); }
};

constexpr unsigned kEntries = 7;
FakeTone gTones[kEntries];
FakeOverlay gOverlays[kEntries];

struct FakeCatalog : ifaces::cITSSkinCatalogStub<FakeCatalog> {
    unsigned count = 0; // of the entries it has
    UNASKED
    void FindType2(void *out, uint8_t ages, uint8_t genders, uint8_t species, uint32_t flags, void *creator) override
    {
        Log("FindType2 %x %x %x %x %p", ages, genders, species, flags, creator);
        for (unsigned i = 0; i < count; ++i) static_cast<nTSCASCore::SkinPtrVector *>(out)->push_back(&gTones[i]);
    }
    void FindType3(void *out, uint8_t ages, uint8_t genders, uint8_t species, uint32_t flags, void *creator) override
    {
        Log("FindType3 %x %x %x %x %p", ages, genders, species, flags, creator);
        for (unsigned i = 0; i < count; ++i) static_cast<nTSCASCore::SkinPtrVector *>(out)->push_back(&gTones[i]);
    }
    void FindType4(void *out, uint8_t ages, uint8_t genders, uint8_t species, void *skinTone, void *hairTone, void *family,
                   uint16_t parts, uint16_t category) override
    {
        Log("FindType4 %x %x %x %p %p %p %x %x", ages, genders, species, skinTone, hairTone, family, parts, category);
        for (unsigned i = 0; i < count; ++i) static_cast<nTSCASCore::SkinPtrVector *>(out)->push_back(&gOverlays[i]);
    }
} gCatalog;

// ---- DNA ----

using Allele = std::pair<std::string, std::string>;
struct Marking {
    std::string name, value;
    int32_t weight;
};

// The property set behind a DNA: its genes.
struct FakeStore : ifaces::cIGZPropertySetStringStub<FakeStore> {
    int id = 0;
    int refs = 0;
    std::map<uint32_t, Allele> genes;
    std::vector<Marking> markings[2];
    std::vector<std::string> strings[2];
    UNASKED
    uint32_t AddRef() override { return uint32_t(++refs); }
    uint32_t Release() override { return uint32_t(--refs); }
    void Reset(int newId)
    {
        id = newId, refs = 0;
        genes.clear();
        for (auto &list : markings) list.clear();
        for (auto &list : strings) list.clear();
    }
};

FakeStore *StoreAt(const void *p);
int StoreId(const void *p) { return p ? StoreAt(p)->id : -1; }

struct FakeDNA final : cITSSimDNA {
    int refs = 0;
    FakeStore *store = nullptr;

    bool QueryInterface(uint32_t, void **) override { std::abort(); }
    uint32_t AddRef() override { return uint32_t(++refs); }
    uint32_t Release() override { return uint32_t(--refs); }
    uint8_t CopyFrom(cITSSimDNA *) override { std::abort(); }
    uint8_t SetGene(uint32_t gene, const DNAStringPair *values) override
    {
        Log("store %d gene %x = '%s' '%s'%s", store->id, gene, values->first->ToChar(), values->second->ToChar(),
            values->first == values->second ? " (one string)" : "");
        difftest::NotCounted bookkeeping;
        store->genes[gene] = {values->first->ToChar(), values->second->ToChar()};
        return 0;
    }
    uint8_t HasGene(uint32_t gene) override { return store->genes.count(gene) ? 0x80 : 0; }
    DNAStringPair *GetGene(DNAStringPair *out, uint32_t gene) override
    {
        const auto found = store->genes.find(gene);
        out->first = new cRZString(found == store->genes.end() ? "" : found->second.first.c_str());
        out->second = new cRZString(found == store->genes.end() ? "" : found->second.second.c_str());
        out->first->AddRef();
        out->second->AddRef();
        return out;
    }
    void SetPropertyStore(void *newStore) override
    {
        store = StoreAt(newStore);
        Log("a DNA of store %d", store->id);
    }
    void *GetPropertyStore() override { return static_cast<ifaces::cIGZPropertySetString *>(store); }
    uint8_t GetWeightedGenes(DNAWeightedVector *out, uint8_t second) override
    {
        for (const Marking &marking : store->markings[second != 0]) {
            DNAWeightedGene gene;
            gene.name.mString = marking.name;
            gene.value.mString = marking.value;
            gene.weight = marking.weight;
            if (out->end == out->capacity) out->InsertReallocate(out->end, &gene);
            else ::new (out->end++) DNAWeightedGene(gene);
        }
        return 1;
    }
    uint8_t SetWeightedGenes(const DNAWeightedVector *, uint8_t) override { std::abort(); }
    uint8_t GetStringGenes(DNAStringVector *out) override { return Strings(out, 0); }
    uint8_t SetStringGenes(const DNAStringVector *values, uint8_t both) override { return SetStrings(values, both, 0); }
    uint8_t GetAdditionalStringGenes(DNAStringVector *out) override { return Strings(out, 1); }
    uint8_t SetAdditionalStringGenes(const DNAStringVector *values, uint8_t both) override
    {
        return SetStrings(values, both, 1);
    }
    void CaptureAppearance(void *, uint32_t) override { std::abort(); }
    void ApplyAppearance(void *) override { std::abort(); }

private:
    uint8_t Strings(DNAStringVector *out, int list)
    {
        for (const std::string &text : store->strings[list]) out->push_back(cRZString(text));
        return 1;
    }
    uint8_t SetStrings(const DNAStringVector *values, uint8_t both, int list)
    {
        Log("store %d strings %d: %u, both %u", store->id, list, unsigned(values->size()), both);
        for (const cRZString &text : *values) Log("  '%s'", text.ToChar());
        return 1;
    }
};

constexpr int kIds = 4;                                    // neighbours: two parents, a child, one more
constexpr int16_t kNeighborIds[kIds] = {7, -3, 0x1234, 0}; // (the ids are signed words)
FakeStore gStores[kIds + 6];                               // one per neighbour, then new ones
FakeDNA gDNAs[12];
int gStoresUsed, gDNAsUsed;

FakeStore *StoreAt(const void *p)
{
    for (FakeStore &store : gStores)
        if (static_cast<ifaces::cIGZPropertySetString *>(&store) == p) return &store;
    std::abort();
}
FakeStore &NewStore()
{
    if (gStoresUsed == int(std::size(gStores))) std::abort();
    return gStores[gStoresUsed++];
}

int IndexOf(uint32_t id)
{
    for (int i = 0; i < kIds; ++i)
        if (id == uint32_t(int32_t(kNeighborIds[i]))) return i;
    std::fprintf(stderr, "neighbour id %08x\n", id);
    std::abort();
}

struct FakeTable : ifaces::cITSNeighborGeneticDataTableStub<FakeTable> {
    FakeStore *data[kIds];
    bool canCreate;
    UNASKED
    uint8_t Set(uint32_t id, void *store) override
    {
        Log("table: %d is store %d", IndexOf(id), StoreId(store));
        data[IndexOf(id)] = StoreAt(store);
        return IndexOf(id) != 1;
    }
    uint8_t Remove(uint32_t id) override
    {
        FakeStore *const old = data[IndexOf(id)];
        data[IndexOf(id)] = nullptr;
        Log("table: %d removed", IndexOf(id));
        return old ? 1 : 0;
    }
    void *Get(uint32_t id) override { return Face(data[IndexOf(id)]); }
    void *CreateData() override { return canCreate ? Face(&NewStore()) : nullptr; }
    void *LoadOrCreate(uint32_t id) override
    {
        Log("table: %d loaded", IndexOf(id));
        return canCreate ? Face(data[IndexOf(id)] = &NewStore()) : nullptr;
    }
    static void *Face(FakeStore *store) { return static_cast<ifaces::cIGZPropertySetString *>(store); }
} gTable;

// ---- neighbours and persons ----

constexpr int32_t kDataWords = 0xe7;
int32_t Checked(int32_t index)
{
    if (index < 0 || index >= kDataWords) std::abort();
    return index;
}

struct FakeOwnerInfo : ifaces::NbrOwnerInfoStub<FakeOwnerInfo> {
    uint32_t value;
    UNASKED
    uint32_t GetValue() override { return value; }
};
struct FakePersonData : ifaces::NbrPersonDataStub<FakePersonData> {
    FakeOwnerInfo owner;
    UNASKED
    ifaces::NbrOwnerInfo *GetOwnerInfo() override { return &owner; }
};
constexpr unsigned kNeighborSlots = 54;
struct FakeNeighbor : ifaces::cITSNeighborStub<FakeNeighbor> {
    FakePersonData personData;
    bool hasPersonData;
    uint8_t human;
    uint32_t personDataId;
    uint16_t data[kDataWords];
    UNASKED
    ifaces::NbrPersonData *GetPersonData() override { return hasPersonData ? &personData : nullptr; }
    uint32_t GetPersonDataId() override { return personDataId; }
    uint16_t GetAttribute(int32_t index) override { return data[Checked(index)]; }
    void SetAttribute(int32_t index, uint16_t value) override { data[Checked(index)] = value; }
    uint16_t *GetAttributeBlock(uint8_t keepClean) override
    {
        Log("attributes, keep clean %u", keepClean);
        return data;
    }
    // Slot 22, IsHuman: the generated interface has no result for it, so it is put into a copy of the vtable.
    FakeNeighbor()
    {
        static void *table[kNeighborSlots];
        std::memcpy(table, shape::VTableAt(this, 0), sizeof(table));
        table[22] = reinterpret_cast<void *>(static_cast<uint8_t(__fastcall *)(FakeNeighbor *)>(
            [](FakeNeighbor *self) { return self->human; }));
        shape::VTableAt(this, 0) = table;
    }
};
struct FakePerson : ifaces::cITSPersonStub<FakePerson> {
    bool here;
    uint16_t data[kDataWords];
    UNASKED
    uint16_t GetPersonData(uint32_t field, uint32_t flag) override
    {
        if (flag != 1) std::abort();
        return data[Checked(int32_t(field))];
    }
    void SetPersonData(uint32_t field, uint32_t value, uint32_t flag) override
    {
        if (flag != 1) std::abort();
        data[Checked(int32_t(field))] = uint16_t(value);
    }
};
FakeNeighbor gNeighbors[kIds];
FakePerson gPersons[kIds];
bool gNeighborHere[kIds];

struct FakeNeighborManager : ifaces::cITSNeighborManagerStub<FakeNeighborManager> {
    UNASKED
    ifaces::cITSNeighbor *GetNeighbor(int32_t id, uint8_t includeAll) override
    {
        if (includeAll != 1) std::abort();
        const int index = IndexOf(uint32_t(id));
        return gNeighborHere[index] ? &gNeighbors[index] : nullptr;
    }
} gNeighborManager;
struct FakeObjectTable : ifaces::GscObjectTableStub<FakeObjectTable> {
    UNASKED
    void *FindObjectByHandle(uint32_t handle) override
    {
        for (int i = 0; i < kIds; ++i)
            if (gNeighbors[i].personDataId == handle)
                return gPersons[i].here ? static_cast<ifaces::cITSPerson *>(&gPersons[i]) : nullptr;
        std::abort();
    }
} gObjectTable;

struct FakeGlobals : ifaces::cITSGlobalsStub<FakeGlobals> {
    bool hasNeighbors, hasObjects, hasTable;
    UNASKED
    ifaces::cITSNeighborManager *GetNeighborManager() override { return hasNeighbors ? &gNeighborManager : nullptr; }
    ifaces::GscObjectTable *GetObjectTable() override { return hasObjects ? &gObjectTable : nullptr; }
    void *GetNeighborGeneticDataTable() override
    {
        return hasTable ? static_cast<ifaces::cITSNeighborGeneticDataTable *>(&gTable) : nullptr;
    }
} gGlobals;

// ---- character files and the CAS system ----

struct FakeResource : cIGZUnknown {
    int id = 0;
    int refs = 0;
    bool QueryInterface(uint32_t, void **) override { std::abort(); }
    uint32_t AddRef() override { return uint32_t(++refs); }
    uint32_t Release() override { return uint32_t(--refs); }
};
FakeResource gBodies[kIds + 1]; // the character files', then a new one
int BodyId(const void *p)
{
    for (const FakeResource &body : gBodies)
        if (static_cast<const cIGZUnknown *>(&body) == p) return body.id;
    return p ? -2 : -1;
}

struct FakeOutfit : ifaces::cITSSimOutfitDataStub<FakeOutfit> {
    int refs = 0;
    cGZPersistResourceKey skinTone, hairTone, eyeColor;
    UNASKED
    uint32_t Release() override { return uint32_t(--refs); }
    const cGZPersistResourceKey *GetSkinTone() override { return &skinTone; }
    const cGZPersistResourceKey *GetHairTone() override { return &hairTone; }
    void *vf30_cITSSimOutfitData() override { return &eyeColor; }
} gOutfit;

struct FakePersist : ifaces::cITSPersistSystemStub<FakePersist> {
    bool hasOutfit, hasBody[kIds];
    UNASKED
    uint8_t GetResource(const Key16 *key, uint32_t iid, void **out, uint32_t a, uint32_t b) override
    {
        const auto *const words = reinterpret_cast<const uint32_t *>(key);
        Log("resource %08x %08x %08x %08x as %08x, %u %u", words[0], words[1], words[2], words[3], iid, a, b);
        if (*out) std::abort();
        if (words[0] == 0xac598eac) {
            if (!hasOutfit) return 0;
            ++gOutfit.refs;
            *out = static_cast<ifaces::cITSSimOutfitData *>(&gOutfit);
            return 0x40;
        }
        const uint32_t index = words[1] - 0x1000;
        if (words[0] != 0xcccef852 || index >= kIds) std::abort();
        if (!hasBody[index]) return 0;
        ++gBodies[index].refs;
        *out = static_cast<cIGZUnknown *>(&gBodies[index]);
        return 1;
    }
} gPersist;

struct FakeParts : ifaces::cITSCASBodyPartSystemStub<FakeParts> {
    UNASKED
    void ImportPartData(void *source, char *name) override { Log("parts: import %d as '%s'", BodyId(source), name); }
    void EraseAgeName(char *name) override { Log("parts: erase '%s'", name); }
    void vf16_cITSCASBodyPartSystem() override { Log("parts: clear stacks"); }
    uint8_t ApplyToAllParts(void *target) override
    {
        Log("parts: apply to %d", BodyId(target));
        return 1;
    }
    void CheckRegionPairs(void *bodyA, void *bodyB, void *regions, void *out) override
    {
        Log("parts: blend %d %d", BodyId(bodyA), BodyId(bodyB));
        for (const auto &region : *static_cast<const nTSCASCore::ServiceStringVector *>(regions))
            Log("  '%s'", region.c_str());
        static_cast<nTSCASCore::ServiceStringVector *>(out)->emplace_back("a result long enough to be on the heap");
    }
} gParts;

struct FakeCOM : ifaces::cIGZCOMStub<FakeCOM> {
    bool hasDNAClass, hasBodyClass;
    UNASKED
    uint32_t GetClassObject(uint32_t classId, uint32_t iid, void *out) override
    {
        auto *const slot = static_cast<void **>(out);
        if (*slot) std::abort();
        if (classId == 0x2c7aad3f && iid == 0x0c7aad39) {
            if (!hasDNAClass) return 0;
            if (gDNAsUsed == int(std::size(gDNAs))) std::abort();
            FakeDNA &dna = gDNAs[gDNAsUsed++];
            ++dna.refs;
            *slot = static_cast<cITSSimDNA *>(&dna);
            return 1;
        }
        if (classId != 0xcccef852 || iid != 0xaccef84c) std::abort();
        if (!hasBodyClass) return 0;
        ++gBodies[kIds].refs;
        *slot = static_cast<cIGZUnknown *>(&gBodies[kIds]);
        return 1;
    }
} gCOM;

struct FakeTimer : cIGZTimerService {
    int refs = 0;
    uint32_t time = 0;
    bool QueryInterface(uint32_t, void **) override { std::abort(); }
    uint32_t AddRef() override { return uint32_t(++refs); }
    uint32_t Release() override { return uint32_t(--refs); }
    uint32_t GetTime() override { return time; }
    uint32_t GetDelta() override { std::abort(); }
    uint32_t GetTickCount() override { std::abort(); }
    void SetMaxDelta(uint32_t) override { std::abort(); }
} gTimer;
struct FakeFramework : ifaces::cIGZFrameWorkStub<FakeFramework> {
    bool hasTimer = true;
    UNASKED
    bool GetSystemService(uint32_t serviceId, uint32_t iid, void **out) override
    {
        if (serviceId != 0x68e9565a || iid != 0x48e9562e || *out) std::abort();
        if (!hasTimer) return false;
        ++gTimer.refs;
        *out = static_cast<cIGZTimerService *>(&gTimer);
        return true;
    }
} gFramework;

void *__fastcall DirectorCOM(void *, void *) { return static_cast<ifaces::cIGZCOM *>(&gCOM); }
void *gDirectorTable[16] = {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                            nullptr, nullptr, nullptr, nullptr, reinterpret_cast<void *>(&DirectorCOM)};

// The game's cells, for the scope of a test. (The director is a static object: its first word is its vtable.)
struct Cells {
    svcfx::AllocatorScope allocator;
    Cell<void *> globals{0x10cc288, static_cast<ifaces::cITSGlobals *>(&gGlobals)};
    Cell<void *> persist{0x10faf6c, static_cast<ifaces::cITSPersistSystem *>(&gPersist)};
    Cell<void *> parts{0x10faf70, static_cast<ifaces::cITSCASBodyPartSystem *>(&gParts)};
    Cell<void *> catalog{0x10faf74, static_cast<ifaces::cITSSkinCatalog *>(&gCatalog)};
    Cell<void *> director{0x10c9390, static_cast<void *>(gDirectorTable)};
    Cell<int32_t> directorGuard{0x10c93f4, INT32_MIN};
    Cell<void *> framework{0x10c9378, static_cast<ifaces::cIGZFrameWork *>(&gFramework)};
};

// ---- what the fakes hold ----

std::string KeyText(uint32_t i) // catalogue families 0..kEntries - 1; more are not in it
{
    char text[40];
    std::snprintf(text, sizeof(text), "%08x-0000-%04x-0000-0000000000%02x", i + 1, i * 7, i);
    return text;
}
cGZPersistResourceKey Key(const std::string &text) { return ParseKey(text.c_str()); }

std::string PickKeyText(std::mt19937 &rng)
{
    if (rng() % 12 == 0) return rng() % 2 ? "" : KeyText(kEntries + 1);
    return KeyText(rng() % kEntries);
}
std::string PickFeatures(std::mt19937 &rng)
{
    static const char *const kNames[] = {"nose",       "Brow", "mouth", "cheek",
                                         "cheekbones", "eyes", "JAW",   "ears", "a long list of nothing"};
    std::string text;
    for (const char *name : kNames)
        if (rng() % 2) text.append(name).append(",");
    return text;
}

std::vector<Marking> PickMarkings(std::mt19937 &rng)
{
    static const char *const kValues[] = {"red",
                                          "Red",
                                          "",
                                          "white",
                                          "a value that is not in the string object",
                                          "f2007fbf-8615-455b-af0c-1ba00faed85b", // the coat's own colour: dogs, cats, others
                                          "304f2db9-7e31-4acb-ad7b-a20183a970f0",
                                          "00000000-0000-0000-0000-000000000000"};
    std::vector<Marking> markings(rng() % 4 == 0 ? 0 : rng() % 7);
    for (Marking &marking : markings) {
        char name[60];
        std::snprintf(name, sizeof(name), rng() % 2 ? "marking %u" : "a marking with a long name %u", unsigned(rng() % 1000));
        marking = {name, kValues[rng() % std::size(kValues)], int32_t(rng() % 3 ? rng() % 256 : rng())};
    }
    return markings;
}

void FillGenes(FakeStore &store, std::mt19937 &rng)
{
    for (uint32_t gene = 1; gene <= 15; ++gene) {
        if (rng() % 5 == 0) continue;
        Allele allele{"gene " + std::to_string(gene) + "a" + std::to_string(rng() % 50),
                      "gene " + std::to_string(gene) + "b" + std::to_string(rng() % 50)};
        if (gene == 1 || gene == 2 || gene == 3 || gene == 6) {
            allele = {PickKeyText(rng), PickKeyText(rng)};
            if (rng() % 3 == 0) allele.second = allele.first;
        }
        if (gene == 5) allele = {PickFeatures(rng), "second"};
        store.genes[gene] = allele;
    }
    // Genes that are there twice, once, or not at all (PickAllele).
    for (const uint32_t gene : {0u, 0x400u, 0x401u, 0x800u, 0xc00u, 0xfffu, 0x3ffu, 0x1000u}) {
        const auto pick = [&] { return rng() % 2 ? "allele " + std::to_string(rng() % 100) : std::string(); };
        store.genes[gene] = {pick(), pick()};
    }
    for (auto &list : store.markings) list = PickMarkings(rng);
    for (auto &list : store.strings) {
        list.resize(rng() % 4);
        for (std::string &text : list) text = "string " + std::string(rng() % 30, 'x');
    }
}

uint16_t PickTrait(std::mt19937 &rng)
{
    switch (rng() % 8) {
    case 0: return 0;
    case 1: return 1000;
    case 2: return uint16_t(400 + rng() % 3 * 100);
    case 3: return uint16_t(rng() % 5);
    default: return uint16_t(rng() % 1001);
    }
}

// A seed's world, the same for every run. A thing that can be missing is, one time in `missing`.
void Build(uint32_t seed, unsigned missing)
{
    std::mt19937 rng(seed);
    const auto have = [&] { return rng() % missing != 0; };
    gLog.clear();
    static constexpr float kGenetics[] = {0.0f, 0.0f, 0.1f, 0.3f, 0.3f, 0.5f, 0.9f, 1.0f, -0.2f};
    for (unsigned i = 0; i < kEntries; ++i) {
        gTones[i].family = gOverlays[i].family = Key(KeyText(rng() % 8 ? i : rng() % kEntries));
        gTones[i].properties.genetic = kGenetics[seed % 3 ? 2 + rng() % 7 : rng() % 9];
        gOverlays[i].properties.genetic = kGenetics[rng() % 9];
        gOverlays[i].subtype = rng() % 6 ? 3 : rng() % 5;
    }
    gCatalog.count = rng() % 10 ? kEntries : rng() % kEntries;

    int id = 0;
    for (FakeStore &store : gStores) store.Reset(id++);
    for (FakeDNA &dna : gDNAs) dna.refs = 0, dna.store = nullptr;
    gStoresUsed = kIds, gDNAsUsed = 0;
    gTable.canCreate = have();
    for (int i = 0; i < kIds; ++i) {
        FillGenes(gStores[i], rng);
        const bool filed = rng() % 3 != 0 || seed % 4 == 0;
        gTable.data[i] = filed ? &gStores[i] : nullptr;

        FakeNeighbor &neighbor = gNeighbors[i];
        gNeighborHere[i] = have();
        neighbor.hasPersonData = have();
        neighbor.personData.owner.value = 0x1000 + i;
        neighbor.human = rng() % 2 ? 0x80 : 0;
        neighbor.personDataId = 0x50000 * (i + 1) + rng() % 0x10000;
        gPersons[i].here = rng() % 2 != 0;
        for (uint16_t *const data : {neighbor.data, gPersons[i].data}) {
            for (int word = 0; word < kDataWords; ++word) data[word] = uint16_t(rng());
            for (const int trait : {2, 3, 5, 6, 7}) data[trait] = PickTrait(rng);
            data[0x3a] = rng() % 2 ? uint16_t(14 + rng() % 4) : uint16_t(rng());
            data[0x41] = uint16_t(rng() % 5 ? rng() % 2 : rng());
        }
        gPersist.hasBody[i] = have();
        gBodies[i].id = i, gBodies[i].refs = 0;
    }
    gBodies[kIds].id = 99, gBodies[kIds].refs = 0;
    gGlobals.hasNeighbors = have(), gGlobals.hasObjects = have(), gGlobals.hasTable = have();
    gPersist.hasOutfit = have();
    gCOM.hasDNAClass = have(), gCOM.hasBodyClass = have();
    gOutfit.refs = 0;
    for (cGZPersistResourceKey *const key : {&gOutfit.skinTone, &gOutfit.hairTone, &gOutfit.eyeColor}) {
        *key = {};
        if (rng() % 4) *key = Key(PickKeyText(rng));
        else if (rng() % 2) (&key->type)[rng() % 4] = 1; // not the zero key
    }
}

// The state the fakes are left in.
void LogState()
{
    for (int i = 0; i < kIds; ++i) {
        for (const uint16_t *const data : {gNeighbors[i].data, gPersons[i].data}) {
            uint32_t hash = 2166136261u;
            for (int word = 0; word < kDataWords; ++word) hash = (hash ^ data[word]) * 16777619u;
            Log("%s %d: traits %d %d %d %d %d copies %d %d %d %d %d aspiration %x sign %d id %x pet %x, all %08x",
                data == gNeighbors[i].data ? "neighbour" : "person", i, data[6], data[2], data[5], data[7], data[3], data[0x2f],
                data[0x30], data[0x31], data[0x32], data[0x33], data[0x2e], data[0x46], data[0x58], data[0xc7], hash);
        }
        Log("  table store %d, body refs %d", gTable.data[i] ? gTable.data[i]->id : -1, gBodies[i].refs);
    }
    for (const FakeStore &store : gStores)
        if (store.refs) Log("store %d refs %d", store.id, store.refs);
    for (int i = 0; i < gDNAsUsed; ++i)
        if (gDNAs[i].refs || gDNAs[i].store) Log("a DNA, refs %d store %d", gDNAs[i].refs, StoreId(gDNAs[i].GetPropertyStore()));
    Log("outfit refs %d, new body refs %d", gOutfit.refs, gBodies[kIds].refs);
}

// ---- the runs ----

enum Run { kOriginal, kOurs, kAdapters, kRuns };
const char *const kRunNames[] = {"original", "ours", "adapters"};

// The clock's seed, the same on both sides: the original's is taken by cRZRandom's constructor 0x1b8bc8, ours by ConstructAt.
constexpr uint32_t kClockSeed = 0xc10c;
cRZRandom *__fastcall StandClockSeeded(cRZRandom *self, void *, uint32_t seed)
{
    if (seed != UINT32_MAX) std::abort();
    *self = {kClockSeed, int32_t(kClockSeed), 0};
    return self;
}
uint32_t ClockSeed(int kind, uint32_t site)
{
    if (kind != 0 || site != 0x4f8f9e) std::abort();
    return kClockSeed;
}

void *CreateManager(int run)
{
    const shape::CodePatch clock(0x1b8bc8, reinterpret_cast<const void *>(&StandClockSeeded));
    gRZRandomClockSeedOverride = &ClockSeed;
    void *const manager =
        run == kOriginal ? Game<void *(__cdecl *)()>(0x4f8f50)() : static_cast<void *>(Manager::Create());
    gRZRandomClockSeedOverride = nullptr;
    return manager;
}

// The blocks taken while one is alive and not given back, the allocator service's among them: AllocationCounter does not see
// those, the general allocator behind the service has its own cores. (The log's growth is not reported when it is taken.)
class LiveBlocks {
public:
    LiveBlocks()
    {
        sCount = 0;
        difftest::WatchHeap(&kWatcher);
    }
    ~LiveBlocks() { Stop(); }
    LiveBlocks(const LiveBlocks &) = delete;
    LiveBlocks &operator=(const LiveBlocks &) = delete;
    void Stop() { difftest::WatchHeap(nullptr); }
    unsigned Count() const { return sCount; }

private:
    static void Taken(void *p, size_t)
    {
        if (!p) return;
        if (sCount == std::size(sBlocks)) std::abort();
        sBlocks[sCount++] = p;
    }
    static void Resized(void *, size_t) {}
    static void Freed(void *p)
    {
        for (unsigned i = sCount; i-- > 0;) {
            if (sBlocks[i] != p) continue;
            sBlocks[i] = sBlocks[--sCount];
            return;
        }
    }
    static inline void *sBlocks[0x1000];
    static inline unsigned sCount;
    static constexpr difftest::HeapWatcher kWatcher{&Taken, &Resized, &Freed};
};

// Runs `call(run, manager, seed)` in the world of each seed on every route and compares the records.
template <class Call> void Compare(difftest::Context &ctx, uint32_t seeds, unsigned missing, Call &&call)
{
    void *managers[kRuns];
    for (int run = 0; run < kRuns; ++run) managers[run] = CreateManager(run);
    for (uint32_t seed = 1; seed <= seeds; ++seed) {
        Lines runs[kRuns];
        for (int run = 0; run < kRuns; ++run) {
            Build(seed, missing);
            auto *const manager = static_cast<Manager *>(managers[run]);
            auto &random = *reinterpret_cast<cRZRandom *>(At(manager, 8));
            random.Construct(seed * 7919);
            LiveBlocks live;
            difftest::AllocationCounter heap;
            call(run, manager, seed);
            heap.Stop();
            live.Stop();
            Log("blocks %d, left %u", int(heap.Blocks()), live.Count());
            Log("random %08x %08x, refs %u", random.mIntegerSeed, uint32_t(random.mRealSeed), vtpair::WordAt(manager, 4));
            LogState();
            runs[run] = gLog;
        }
        ++ctx.cases;
        for (int run = kOurs; run < kRuns; ++run) {
            if (runs[run] == runs[kOriginal]) continue;
            size_t i = 0;
            while (i < runs[0].size() && i < runs[run].size() && runs[0][i] == runs[run][i]) ++i;
            ctx.Fail("seed %u, %s, line %u: '%s' for '%s'", seed, kRunNames[run], unsigned(i),
                     i < runs[run].size() ? runs[run][i].c_str() : "(end)", i < runs[0].size() ? runs[0][i].c_str() : "(end)");
        }
    }
    for (void *manager : managers) CallSlot<void *>(manager, 11, 1u);
}

// A neighbour id as callers push it: the high half is whatever the register had.
uint32_t Pushed(int index, uint32_t seed) { return (seed * 0x9e37u) << 16 | uint16_t(kNeighborIds[index]); }

// GetDNA 0x4f9f60 takes a neighbour's person data for granted.
void GivePersonData()
{
    for (FakeNeighbor &neighbor : gNeighbors) neighbor.hasPersonData = true;
}

// A DNA over a neighbour's store, held by the test.
FakeDNA &DNAOf(int index)
{
    FakeDNA &dna = gDNAs[gDNAsUsed++];
    dna.refs = 1;
    dna.store = &gStores[index];
    return dna;
}

template <class Fn, class Ours> Fn Route(int run, uint32_t rva, Ours ours)
{
    if (run == kOriginal) return Game<Fn>(rva);
    return reinterpret_cast<Fn>(shape::MemberCode(ours));
}

} // namespace

// ---- lifetime ----

DIFF_TEST(GeneticsManager_Create, 0x4f8f50)
{
    Cells cells;
    for (const uint32_t time : {0u, 1u, 12345u, 0x7fffffffu, 0xfffffffeu}) {
        for (const int timer : {0, 1, 2}) { // no timer service, one, no framework
            gFramework.hasTimer = timer == 1;
            gTimer.time = time;
            gTimer.refs = 0;
            const Cell<void *> framework(0x10c9378, timer == 2 ? nullptr : static_cast<ifaces::cIGZFrameWork *>(&gFramework));
            Blob runs[2];
            for (int side = 0; side < 2; ++side) {
                difftest::AllocationCounter heap;
                void *const object = CreateManager(side);
                heap.Stop();
                Blob &b = runs[side];
                b.insert(b.end(), {uint32_t(heap.Blocks()), uint32_t(heap.Bytes()), uint32_t(gTimer.refs)});
                TableWord(b, side, object, {0, Manager::kOriginalVTable});
                b.push_back(vtpair::WordAt(object, 4));
                for (const uint32_t at : {8u, 0xcu, 0x10u}) b.push_back(vtpair::WordAt(object, at)); // the generator
                if (b.back() != 0 || b[b.size() - 3] != (timer == 1 ? time : kClockSeed)) ctx.Fail("time %08x, timer %d: seed", time, timer);
                CallSlot<uint32_t>(object, 2);
            }
            ++ctx.cases;
            if (runs[0] != runs[1]) ctx.Fail("time %08x, timer %d: a new manager differs", time, timer);
        }
    }
    gFramework.hasTimer = true;
}

DIFF_TEST(GeneticsManager_UnknownSlots, 0x4fb670)
{
    Cells cells;
    const Face face{0, Manager::kOriginalVTable};
    UnknownSlots(ctx, {sizeof(Manager), 4, {face}, {0, 0}, 11, {0, 1, 2, Manager::kIid, Manager::kIid + 1, Manager::kClassId},
                       &CreateManager});
    for (int side = 0; side < 2; ++side) {
        void *const object = CreateManager(side);
        if (CallSlot<uint8_t>(object, 0, 1u, static_cast<void **>(nullptr)) != 0) ctx.Fail("side %d: a null out", side);
        CallSlot<uint32_t>(object, 2);
    }
    // The adapters, on our object.
    using A = cTSGeneticsManagerAdapters;
    auto *const manager = Manager::Create();
    void *out = nullptr;
    if (!A::QueryInterface(manager, nullptr, Manager::kIid, &out) || out != manager) ctx.Fail("QueryInterface adapter");
    manager->AddRef();
    if (A::Release(manager, nullptr) != 1) ctx.Fail("Release adapter");
    if (A::DeletingDestructor(manager, nullptr, 0) != manager) ctx.Fail("DeletingDestructor adapter, kept");
    difftest::FreeRecorder rec;
    A::DeletingDestructor(manager, nullptr, 1);
    rec.Stop();
    if (!rec.Freed(manager)) ctx.Fail("DeletingDestructor adapter, freed");
}

// ---- the neighbours' DNA ----

DIFF_TEST(GeneticsManager_CreateDNA, 0x4f6f40)
{
    Cells cells;
    Compare(ctx, 200, 5, [](int run, Manager *manager, uint32_t) {
        cITSSimDNA *out = nullptr;
        const bool ok = run == kAdapters ? cTSGeneticsManagerAdapters::CreateDNA(manager, nullptr, &out)
                                         : CallSlot<bool>(manager, 3, &out);
        Log("%d, out %d", ok, out != nullptr);
    });
}

DIFF_TEST(GeneticsManager_GetDNA, 0x4f9f60)
{
    Cells cells;
    Compare(ctx, 3000, 12, [](int run, Manager *manager, uint32_t seed) {
        GivePersonData();
        cITSSimDNA *out = nullptr;
        const uint32_t id = Pushed(seed % kIds, seed);
        const bool ok = run == kAdapters ? cTSGeneticsManagerAdapters::GetDNA(manager, nullptr, int16_t(id), &out)
                                         : CallSlot<bool>(manager, 4, id, &out);
        Log("%d, out %d", ok, out != nullptr);
    });
}

DIFF_TEST(GeneticsManager_RemoveAndSetDNA, 0x4fd580)
{
    Cells cells;
    Compare(ctx, 300, 5, [](int run, Manager *manager, uint32_t seed) {
        using A = cTSGeneticsManagerAdapters;
        const uint32_t id = Pushed(seed % kIds, seed);
        FakeDNA &dna = DNAOf(seed % 3);
        if (seed % 5 == 0) dna.store = nullptr;
        cITSSimDNA *const given = seed % 7 ? &dna : nullptr;
        Log("set %d", run == kAdapters ? A::SetDNA(manager, nullptr, int16_t(id), given) : CallSlot<bool>(manager, 6, id, given));
        for (int i = 0; i < 2; ++i)
            Log("remove %d", run == kAdapters ? A::RemoveDNA(manager, nullptr, int16_t(id)) : CallSlot<bool>(manager, 5, id));
    });
}

// The hair tone someone can wear is asked of ValidateOrPickSkinKey 0xb5e590, stood in for on both sides: each key is worn, or
// another one is, by the seed.
namespace {
uint32_t gWorn;
DNAResourceKey *__cdecl StandWearable(DNAResourceKey *out, uint32_t ages, uint32_t genders, const DNAResourceKey *key)
{
    Log("wearable %08x-%08x-%08x-%08x, ages %x genders %x", key->words[0], key->words[1], key->words[2], key->words[3], ages,
        genders);
    *out = *key;
    if (gWorn & 1) out->words[gWorn >> 1 & 3] ^= 0x10;
    gWorn >>= 3;
    return out;
}
} // namespace

DIFF_TEST(GeneticsManager_GetExpressedHairTone, 0x4f90a0)
{
    Cells cells;
    const shape::StandIn wearable(0xb5e590, &ValidateOrPickSkinKey, &StandWearable);
    Compare(ctx, 600, 100, [](int run, Manager *manager, uint32_t seed) {
        gWorn = seed;
        FakeDNA &dna = DNAOf(seed % kIds);
        cITSSimDNA *const given = seed % 11 ? &dna : nullptr;
        cIGZString *out = nullptr;
        cIGZString **const to = seed % 13 ? &out : nullptr;
        const uint32_t gender = seed * 0x100 | (seed >> 6) % 3;
        const bool ok = run == kAdapters
                            ? cTSGeneticsManagerAdapters::GetExpressedHairTone(manager, nullptr, uint8_t(gender), given, to)
                            : CallSlot<bool>(manager, 9, gender, given, to);
        Log("%d '%s'", ok, out ? out->ToChar() : "(none)");
        if (!out) return;
        Log("refs %u", out->AddRef()); // the caller's and this one: a string without references dies on Release all the same
        const uint32_t left = out->Release();
        Log("refs left %u, %u", left, out->Release());
    });
}

// ---- made-up sims ----

DIFF_TEST(GeneticsManager_RandomizePersonality, 0x4fda10)
{
    Cells cells;
    Compare(ctx, 1500, 12, [](int run, Manager *manager, uint32_t seed) {
        const uint32_t id = Pushed(seed % kIds, seed);
        Log("%d", run == kAdapters ? cTSGeneticsManagerAdapters::RandomizePersonality(manager, nullptr, int16_t(id))
                                   : CallSlot<bool>(manager, 7, id));
    });
}

DIFF_TEST(GeneticsManager_RandomizeFacialFeatures, 0x4fd5c0)
{
    Cells cells;
    Compare(ctx, 4000, 12, [](int run, Manager *manager, uint32_t seed) {
        GivePersonData();
        const uint32_t id = Pushed(seed % kIds, seed);
        Log("%d", run == kAdapters ? cTSGeneticsManagerAdapters::RandomizeFacialFeatures(manager, nullptr, int16_t(id))
                                   : CallSlot<bool>(manager, 8, id));
    });
}

// ---- breeding ----

namespace {
constexpr uint32_t kSpecies[] = {1, 2, 4, 8, 1, 16};
const char *const kArchetypes[] = {"an archetype", nullptr, "", "an archetype whose name is on the heap"};
} // namespace

DIFF_TEST(GeneticsManager_Breed, 0x4f8640)
{
    Cells cells;
    Compare(ctx, 6000, 40, [](int run, Manager *manager, uint32_t seed) {
        GivePersonData();
        const uint32_t species = kSpecies[seed % 6];
        const uint32_t a = Pushed(0, seed), b = Pushed(1, seed * 3), child = Pushed(2, seed * 5);
        const char *const name = kArchetypes[seed / 6 % 4];
        const uint32_t strong = seed / 24 % 2 ? seed << 8 | 2 : seed << 8;
        const bool ok = run == kAdapters
                            ? cTSGeneticsManagerAdapters::Breed(manager, nullptr, int32_t(species), int16_t(a), int16_t(b),
                                                                int16_t(child), name, uint8_t(strong))
                            : CallSlot<bool>(manager, 10, species, a, b, child, name, strong);
        Log("%d", ok);
    });
}

DIFF_TEST(GeneticsManager_InheritGenes, 0x4f7b80)
{
    Cells cells;
    Compare(ctx, 6000, 30, [](int run, Manager *manager, uint32_t seed) {
        gGlobals.hasNeighbors = true; // its caller has checked
        using Fn = bool(__thiscall *)(void *, uint32_t, cITSSimDNA *, cITSSimDNA *, uint32_t, uint32_t, cITSSimDNA *,
                                      const char *, uint32_t);
        const auto call = Route<Fn>(run, 0x4f7b80, &Manager::InheritGenes);
        cITSSimDNA *dnas[3] = {&DNAOf(0), &DNAOf(1), &DNAOf(2)};
        if (seed % 64 < 3) dnas[seed % 64] = nullptr;
        Log("%d", call(manager, kSpecies[seed % 6], dnas[0], dnas[1], Pushed(0, seed), Pushed(1, seed), dnas[2],
                       kArchetypes[seed / 6 % 4], seed / 24 % 2 ? 0xff00u | seed % 3 : 0xff00u));
    });
}

DIFF_TEST(GeneticsManager_InheritGene, 0x4fa6f0)
{
    Cells cells;
    Compare(ctx, 12000, 30, [](int run, Manager *manager, uint32_t seed) {
        static constexpr uint32_t kGenes[] = {1, 2, 3, 2, 1, 3, 2, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 0, 0x3ff, 0x400,
                                              0x401, 0x800, 0xc00, 0xfff, 0x1000, 0x400, 0x800, 0x401, 0xc00, 2, 1};
        using Fn = bool(__thiscall *)(void *, uint32_t, cITSSimDNA *, cITSSimDNA *, GenePair *, cITSSimDNA *);
        const auto call = Route<Fn>(run, 0x4fa6f0, &Manager::InheritGene);
        cITSSimDNA *dnas[3] = {&DNAOf(0), &DNAOf(1), &DNAOf(2)};
        if (seed % 128 < 3) dnas[seed % 128] = nullptr;
        GenePair out;
        const bool ok = call(manager, kGenes[seed % std::size(kGenes)], dnas[0], dnas[1], &out, dnas[2]);
        Log("%d '%s' '%s'", ok, out.First() ? out.First()->ToChar() : "(none)", out.Second() ? out.Second()->ToChar() : "(none)");
    });
}

DIFF_TEST(GeneticsManager_MixMarkings, 0x4f5ea0)
{
    Cells cells;
    Compare(ctx, 4000, 100, [](int run, Manager *manager, uint32_t seed) {
        using Fn = void(__thiscall *)(void *, uint32_t, const DNAWeightedVector *, const DNAWeightedVector *, DNAWeightedVector *);
        const auto call = Route<Fn>(run, 0x4f5ea0, &Manager::MixMarkings);
        DNAWeightedVector a{}, b{}, out{};
        DNAOf(0).GetWeightedGenes(&a, 0);
        DNAOf(1).GetWeightedGenes(&b, 0);
        DNAOf(2).GetWeightedGenes(&out, 0); // to be emptied
        call(manager, kSpecies[seed % 6], &a, &b, &out);
        for (uint32_t i = 0; i < out.Size(); ++i)
            Log("'%s' '%s' %d", out.begin[i].name.ToChar(), out.begin[i].value.ToChar(), out.begin[i].weight);
        Log("%u, room for %u", out.Size(), out.begin ? uint32_t(out.capacity - out.begin) : 0);
        a.Clear(), b.Clear(), out.Clear();
    });
}

DIFF_TEST(GeneticsManager_InheritFace, 0x4f7030)
{
    Cells cells;
    Compare(ctx, 3000, 12, [](int run, Manager *manager, uint32_t seed) {
        using Fn = bool(__thiscall *)(void *, cIGZUnknown *, cIGZUnknown *, cITSSimDNA *, cITSSimDNA *, cITSSimDNA *,
                                      const char *, uint32_t);
        const auto call = Route<Fn>(run, 0x4f7030, &Manager::InheritFace);
        cITSSimDNA *dnas[3] = {&DNAOf(0), &DNAOf(1), &DNAOf(2)};
        if (seed % 32 < 3) dnas[seed % 32] = nullptr;
        cIGZUnknown *const bodyA = seed % 41 ? &gBodies[0] : nullptr, *const bodyB = seed % 43 ? &gBodies[1] : nullptr;
        Log("%d", call(manager, bodyA, bodyB, dnas[0], dnas[1], dnas[2], kArchetypes[seed % 4],
                       seed / 4 % 2 ? 0xff00u | 1u << seed % 8 : 0xff00u));
    });
}

DIFF_TEST(GeneticsManager_PickAllele, 0x4fa540)
{
    Cells cells;
    Compare(ctx, 200, 100, [](int run, Manager *manager, uint32_t seed) {
        using Fn = cIGZString *(__thiscall *)(void *, const DNAStringPair *);
        const auto call = Route<Fn>(run, 0x4fa540, &Manager::PickAllele);
        cRZString texts[2] = {cRZString(seed & 1 ? "first" : ""), cRZString(seed & 2 ? "second" : "")};
        const DNAStringPair pair{seed & 12 ? &texts[0] : nullptr, seed & 48 ? &texts[1] : nullptr};
        const cIGZString *const picked = call(manager, &pair);
        Log("%d", picked == nullptr ? -1 : int(picked == &texts[1]));
    });
}

// ---- the small helpers ----

DIFF_TEST(GeneticsManager_Keys, 0x4f5de0)
{
    const auto same = Game<bool(__thiscall *)(const cGZPersistResourceKey *, const cGZPersistResourceKey *)>(0x4f5de0);
    for (uint32_t mask = 0; mask < 16; ++mask) {
        const cGZPersistResourceKey a{0x12345678, 0x80000001, 7, 0xffffffff};
        cGZPersistResourceKey b = a;
        for (int i = 0; i < 4; ++i)
            if (mask >> i & 1) (&b.type)[i] ^= 1u << (mask * 7 + i) % 32;
        ++ctx.cases;
        if (same(&a, &b) != cTSGeneticsManagerAdapters::SameKey(&a, nullptr, &b)) ctx.Fail("mask %x: SameKey differs", mask);
    }

    // 0xb5f0f0: through the hidden result pointer, which it returns.
    using Fn = cGZPersistResourceKey *(__cdecl *)(cGZPersistResourceKey *, uint32_t);
    const Fn coats[2] = {Game<Fn>(0xb5f0f0), reinterpret_cast<Fn>(&BaseCoatKey)};
    for (const uint32_t species : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 12u, 16u, 0x80000002u, 0xffffffffu}) {
        cGZPersistResourceKey keys[2];
        std::memset(keys, 0x5a, sizeof(keys));
        for (int side = 0; side < 2; ++side)
            if (coats[side](&keys[side], species) != &keys[side]) ctx.Fail("species %x, side %d: not the result", species, side);
        ++ctx.cases;
        if (std::memcmp(&keys[0], &keys[1], sizeof(keys[0])) != 0) ctx.Fail("species %x: BaseCoatKey differs", species);
    }
}

DIFF_TEST(GeneticsManager_ConstructMarking, 0x4f5b00)
{
    alignas(8) uint8_t memory[2][sizeof(DNAWeightedGene)];
    std::memset(memory, 0x5a, sizeof(memory));
    void *const results[2] = {Game<void *(__thiscall *)(void *)>(0x4f5b00)(memory[0]),
                              cTSGeneticsManagerAdapters::ConstructMarking(memory[1], nullptr)};
    for (int side = 0; side < 2; ++side) {
        if (results[side] != memory[side]) ctx.Fail("side %d: not the object", side);
        const auto *const marking = reinterpret_cast<const DNAWeightedGene *>(memory[side]);
        for (const cRZString *text : {&marking->name, &marking->value}) {
            if (!vtpair::IsTableOf(vtpair::WordAt(text, 0), SideOf(side), cRZString::kVTable))
                ctx.Fail("side %d: a string's table", side);
            if (!text->mString.empty() || text->mString.capacity() != 15 || vtpair::WordAt(text, 0x1c) != 0)
                ctx.Fail("side %d: a string", side);
        }
        if (marking->weight != 0xff) ctx.Fail("side %d: weight %d", side, marking->weight);
    }
    ++ctx.cases;
}

DIFF_TEST(GeneticsManager_StarSigns, 0xc0c31a)
{
    const auto aspiration = Game<uint16_t(__cdecl *)(uint32_t)>(0xc0c184);
    const auto ourAspiration = reinterpret_cast<uint16_t(__cdecl *)(uint32_t)>(&zodiac::AspirationOf);
    const auto pet = Game<uint32_t(__cdecl *)(uint32_t)>(0xc0c280);
    const auto ourPet = reinterpret_cast<uint32_t(__cdecl *)(uint32_t)>(&zodiac::PetTraitsOf);
    const auto store = Game<void(__cdecl *)(uint16_t *, uint32_t)>(0xc0c56b);
    const auto ourStore = reinterpret_cast<void(__cdecl *)(uint16_t *, uint32_t)>(&zodiac::StoreTraits);
    for (const int sign : {-0x8000, -100, -2, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 100, 0x7fff}) {
        const uint32_t pushed = 0xabc50000u | uint16_t(sign);
        uint16_t data[2][kDataWords];
        std::memset(data, 0x5a, sizeof(data));
        store(data[0], pushed);
        ourStore(data[1], pushed);
        ++ctx.cases;
        if (aspiration(pushed) != ourAspiration(pushed)) ctx.Fail("sign %d: the aspiration differs", sign);
        if (pet(pushed) != ourPet(pushed)) ctx.Fail("sign %d: the pet traits differ", sign);
        if (std::memcmp(data[0], data[1], sizeof(data[0])) != 0) ctx.Fail("sign %d: the traits differ", sign);
    }

    const auto nearest = Game<uint16_t(__cdecl *)(const uint16_t *)>(0xc0c31a);
    std::mt19937 rng(0xc0c31a);
    for (int i = 0; i < 20000; ++i) {
        uint16_t data[kDataWords];
        for (uint16_t &word : data) word = uint16_t(rng());
        for (const int trait : {2, 3, 5, 6, 7}) data[trait] = i % 16 ? PickTrait(rng) : uint16_t(rng());
        if (i % 4 == 0) ourStore(data, rng() % 13); // on a sign's own place, or a little off it
        if (i % 8 == 0) data[2 + rng() % 6] += uint16_t(rng() % 300);
        ++ctx.cases;
        const uint16_t original = nearest(data), ours = uint16_t(zodiac::NearestTo(data));
        if (original != ours) ctx.Fail("case %d: sign %u for %u", i, ours, original);
    }
}
