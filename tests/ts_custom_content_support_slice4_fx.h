#pragma once
// Fixture of tests/ts_custom_content_support_slice4.cpp: a lot, what it is built of, its objects, its business and the family who
// lives there, on top of the world of tests/ts_custom_content_support_slice3_fx.h.
// fakes: cITSLotInfo, cITSBusinessInfo, cIEdithObjectModule, cTSObject, cITSFamilyManager, cITSNeighbor, cITSDataTables
//
// The catalogue's answers are products laid out by hand (Product of ts_custom_content_support_slice1_fx.h) with their material
// face where every kind has it, half walls with a fence behind their sixth base. Stood in for on both sides, besides those
// fixtures' functions: slot 16, ExportLotPictures (0x39a2f0, tested by CustomContent_ExportLotPictures), and SaveSnapshot
// (0x39a1d0, tested by CustomContent_Run), and cRZFileName::Init (0x1c8bb8), which only splits the path here.
#include "ts_custom_content_support_slice3_fx.h"

#include "cas/cTSModelMaterialEntry.h"
#include "simantics/cEdithObjectModule.h"
#include "ts/DataTableValue.h"
#include "ts/cTSBusinessInfo.h"
#include "world/cPartitionManager.h"
#include "world/cWorldDB.h"

namespace ccs4_test {

using namespace ccs3_test;

constexpr unsigned kThings = 4, kProducts = 6, kEntries = 3, kMembers = 3;
enum : unsigned {
    lFile = 0, lSimulator, lLotResource, lBusiness, lFamilies, lTables, lWants, lAges, lController,
    lSelector0, lDefinition0 = lSelector0 + kThings, lEntry0 = lDefinition0 + kThings, lMaterial0 = lEntry0 + kEntries,
    kLotObjects = lMaterial0 + kEntries,
};
inline Obj gLotObjects[kLotObjects];
inline Obj &L(unsigned i) { return gLotObjects[i]; }

// An object on the lot: more slots than an Obj has.
struct Thing {
    void **table;
    unsigned id;
    const char *name;
    uint32_t kind;
    bool selector;
    void *slots[128];
};
inline Thing gThings[kThings];
// The catalogue's products: the last two are half walls.
inline Product gBuilt[kProducts];

// The hash map cITSDataTables hands out, as its readers see it: nodes in a ring.
struct TableNode {
    TableNode *next, *previous;
    uint8_t keyKind;
    const char *key;
    uint8_t valueKind;
    uint32_t value;
};
struct TableEntries {
    float load;
    TableNode *head;
    uint32_t count;
    uint32_t rest[5];
};
static_assert(sizeof(TableEntries) == sizeof(DataTableMap) && sizeof(TableNode) == 0x18, "MSVC 14.40 unordered_map");

// What the fakes answer for one case, besides the upload's.
struct Lot {
    bool found = true, business = true, family = true;
    uint32_t lotGroup = 0;
    cRZString name, baseName, familyName, familyBio;
    int32_t width = 0, depth = 0;
    BusinessSummary summary{};
    TableEntries rewards{};
    TableNode nodes[5]{}; // the first is the ring's end
    uint16_t attributes[kPeople][0xe7]{};
    uint32_t memberIds[kMembers]{};
    unsigned exports = 0;
    using ObjectList = cEdithObjectModule::ObjectList;
    using ObjectNode = std::remove_pointer_t<decltype(ObjectList::mHead)>;
    ObjectNode links[kThings + 2]{};
    ObjectList objects{};
};
inline Lot *gLot;

inline const char *const kPersonNames[] = {"Sims - Mary-Sue Pleasant", "Pleasant", "a-", "maker -   ", "", "-x", "x-\t y", " Pleasant"};

// ---- what the lot is built of ----

inline uint32_t BuiltProduct(unsigned first, unsigned count, uint32_t odds)
{
    return Draw(odds) ? P(&gBuilt[first + Draw(count)].own) : 0u;
}
inline uint32_t PatternNames(Obj *, uint32_t *a) // (a set of names)
{
    static const char *const kPatterns[] = {"blue tiles", "brick", "a pattern with a name over fifteen characters"};
    auto *const names = At<nTSWorld::PatternNameSet>(a[0]);
    Ev(uint32_t(names->size()));
    for (uint32_t n = Draw(4); n; --n) names->insert(kPatterns[Draw(3)]);
    return 0x4747;
}
inline uint32_t WallAt(uint32_t out, uint32_t index)
{
    for (uint32_t i = 0; i < 6; ++i) At<uint32_t>(out)[i] = 0x3f800000 + index * 0x10000 + i;
    return out;
}
inline uint32_t WallId(uint32_t wall)
{
    for (uint32_t i = 0; i < 6; ++i) Ev(At<const uint32_t>(wall)[i]);
    return Draw(1000);
}
inline void SetBuilding(std::mt19937 &rng)
{
    for (unsigned i = 0; i < kProducts; ++i) {
        gBuilt[i].Reset(10 + i, kNoProduct, rng);
        gBuilt[i].own.Base(2, &gBuilt[i].content);
        if (i >= 4) gBuilt[i].own.Base(6, &gBuilt[i - 4].own);
        svcfx::AddRange(&gBuilt[i], sizeof(Product), 0x74000000u + (i << 16));
    }
    Obj &world = F(kWorld);
    world.Set(6, "dddd", 0x66u);
    world.Set(9, "pp", 0, [](Obj *, uint32_t *) { return Bool(); });
    world.Set(35, 0, &F(kTerrain));
    world.Set(36, 0, &F(kRoofs));
    world.Set(39, 0, &F(kPartitions));
    world.Set(47, "x", 0, &PatternNames);

    Obj &walls = F(kPartitions);
    walls.Set(53, "x", 0, &PatternNames);
    walls.Set(55, 0, uint32_t(rng() % 4));
    walls.Set(56, "xd", 0, [](Obj *, uint32_t *a) { return WallAt(a[0], a[1]); });
    walls.Set(50, "x", 0, [](Obj *, uint32_t *a) { return WallId(a[0]); });
    walls.Set(66, 0, uint32_t(rng() % 3));
    walls.Set(67, "xd", 0, [](Obj *, uint32_t *a) { return WallAt(a[0], a[1] + 100); });
    walls.Set(74, "x", 0, [](Obj *, uint32_t *a) { return WallId(a[0]); });
    F(kRoofs).Set(38, 0, uint32_t(rng() % 100));

    Obj &terrain = F(kTerrain);
    terrain.Set(20, 0, uint32_t(rng() % 4));
    terrain.Set(19, "xx", 0, [](Obj *, uint32_t *a) { // (a byte, the name)
        Ev(a[0] & 0xff);
        LogString(a[1]);
        return Write(a[1], Pick(kProductNames)), 0x1919u;
    });
    terrain.Set(21, "x", 0, [](Obj *, uint32_t *a) { return LogString(a[0]), Bool(4); });

    Obj &catalog = F(kCatalog);
    catalog.Set(9, "px", 0, [](Obj *, uint32_t *a) { // now and then yes without a package
        return Draw(12) ? Answer(a[1], M(mSource0 + Draw(6)), 4) : 0xab01u;
    });
    catalog.Set(26, "dx", 0, [](Obj *, uint32_t *a) { return Ev(a[1] & 0xff), BuiltProduct(0, 4, 2); });
    catalog.Set(31, "d", 0, [](Obj *, uint32_t *) { return BuiltProduct(4, 2, 4); });
    catalog.Set(34, "dx", 0, [](Obj *, uint32_t *a) { return Ev(a[1] & 0xff), BuiltProduct(0, 4, 4); });
    catalog.Set(42, "dxx", 0, [](Obj *, uint32_t *a) { return LogChars(At<const char>(a[1])), Ev(a[2] & 0xff), BuiltProduct(0, 4, 6); });
    catalog.Set(50, "x", 0, [](Obj *, uint32_t *a) { return LogChars(At<const char>(a[0])), BuiltProduct(0, 4, 6); });
    catalog.Set(67, "dx", 0, [](Obj *, uint32_t *a) { return Ev(a[1] & 0xff), BuiltProduct(0, 4, 6); });
}

// ---- the lot's objects ----

inline void LogThing(const Thing *self, uint32_t slot) { Ev(0x75000000u | self->id << 16 | slot); }
inline Obj *__fastcall ThingSelector(Thing *self, void *)
{
    LogThing(self, 61);
    return self->selector ? &L(lSelector0 + self->id) : nullptr;
}
inline const char *__fastcall ThingName(Thing *self, void *) { return LogThing(self, 92), self->name; }
inline uint32_t __fastcall ThingKind(Thing *self, void *) { return LogThing(self, 98), self->kind; }
inline void __fastcall UnexpectedThingSlot(Thing *self, void *) { LogThing(self, 0xffff); }

inline uint32_t MaterialsOf(Obj *, uint32_t *a) // (list, group, no name, no filters)
{
    auto *const list = At<ServiceRefVector>(a[0]);
    Ev(list->Size());
    for (uint32_t n = Draw(kEntries + 1), i = 0; i < n; ++i) list->PushBack(&L(lEntry0 + i));
    return 0x99;
}
inline void SetThings(std::mt19937 &rng)
{
    Lot::ObjectNode *last = &gLot->links[0];
    gLot->objects.mHead = last;
    auto append = [&, next = 1u](ifaces::cTSObject *object) mutable {
        Lot::ObjectNode *const node = &gLot->links[next++];
        node->mValue = object;
        last->mNext = node;
        last = node;
    };
    const unsigned count = rng() % (kThings + 1), empty = rng() % 12;
    for (unsigned i = 0; i < kThings; ++i) {
        Thing &thing = gThings[i];
        thing = {thing.slots, i, kProductNames[rng() % 4], rng() % 4 ? uint32_t(rng() % 9) : 2u, rng() % 8 != 0, {}};
        for (void *&slot : thing.slots) slot = reinterpret_cast<void *>(&UnexpectedThingSlot);
        thing.slots[61] = reinterpret_cast<void *>(&ThingSelector);
        thing.slots[92] = reinterpret_cast<void *>(&ThingName);
        thing.slots[98] = reinterpret_cast<void *>(&ThingKind);
        if (i == empty) append(nullptr);
        if (i < count) append(static_cast<ifaces::cTSObject *>(static_cast<void *>(&thing)));

        Obj &selector = L(lSelector0 + i);
        selector.Set(4, 0, rng() % 4 ? &L(lDefinition0 + i) : nullptr);
        selector.Set(27, 0, &L(lSelector0 + (i + rng() % 2) % kThings));
        selector.Set(28, 0, 0x28280000u + i);
        selector.Set(76, 0, uint32_t(rng() % 5));
        L(lDefinition0 + i).Set(3, "d", rng() % 4 ? 0u : 1u + uint32_t(rng() % 0x10000));
    }
    last->mNext = gLot->objects.mHead;

    Obj &objects = F(kObjects);
    objects.Set(6, "p", 0, [](Obj *, uint32_t *) { return Draw(8) ? 1u : 0u; });
    objects.Set(8, "d", 0x88u);
    objects.Set(24, 0, 0x24u);
    objects.Set(31, 0, &gLot->objects);
    F(kMaterials).Set(9, "xdppp", 0, &MaterialsOf);
    for (unsigned i = 0; i < kEntries; ++i) {
        L(lEntry0 + i).Set(3, 0, &L(lMaterial0 + i));
        L(lMaterial0 + i).Set(3, "x", 0, [](Obj *self, uint32_t *a) { return PutKey(a[0], {0x5e7, self->id, Draw(6), 0}); });
    }
    L(lController).Set(5, 0, rng() % 2 ? 0xabea28c7u : 0xabea28c8u);
}

// ---- the lot, its business and its family ----

inline uint32_t PersonIds(Obj *, uint32_t *a) // (a vector of half-words)
{
    auto *const ids = At<BusinessPersonIdVector>(a[0]);
    Ev(uint32_t(ids->size()));
    ids->resize(Draw(4));
    return 0x2323;
}
inline void SetRewards(std::mt19937 &rng)
{
    static const char *const kRewards[] = {"a reward", "", "another reward with a long name", "a third"};
    const unsigned count = rng() % 5;
    for (unsigned i = 0; i <= count; ++i) {
        TableNode &node = gLot->nodes[i];
        node.next = &gLot->nodes[(i + 1) % (count + 1)];
        node.keyKind = rng() % 5 ? 4 : uint8_t(rng() % 6);
        node.key = kRewards[rng() % 4];
        node.valueKind = rng() % 5 ? 3 : uint8_t(rng() % 6);
        node.value = rng() % 4 ? 0x5a5a5a01u : 0x5a5a5a00u; // a byte
    }
    gLot->rewards.head = gLot->nodes;
    gLot->rewards.count = count;
    L(lTables).Set(23, "d", rng() % 6 ? &gLot->rewards : nullptr);
}
inline void SetLot(std::mt19937 &rng)
{
    static const char *const kLotNames[] = {"N001_Lot12.package", "a lot.package"};
    static const char *const kBaseNames[] = {"1 Main Street", "", "a lot's name over fifteen characters"};
    Lot &data = *gLot;
    data.found = rng() % 10 != 0;
    data.business = rng() % 3 != 0;
    data.family = rng() % 4 != 0;
    data.name.mString.assign(kLotNames[rng() % 2]);
    data.lotGroup = PathHash(P(&data.name));
    data.baseName.mString.assign(kBaseNames[rng() % 3]);
    data.width = int32_t(rng() % 8), data.depth = int32_t(rng() % 8);

    Obj &lot = M(mLot);
    lot.Set(8, 0, &data.name);
    lot.Set(11, "xx", 0, [](Obj *, uint32_t *a) {
        *At<int32_t>(a[0]) = gLot->width;
        *At<int32_t>(a[1]) = gLot->depth;
        return a[1];
    });
    lot.Set(18, 0, uint32_t(rng() % 500));
    lot.Set(19, 0, &data.baseName);
    lot.Set(25, 0, &L(lLotResource));
    lot.Set(33, 0, uint32_t(rng() % 100));
    M(mBaseLot).Set(8, 0, rng() % 2 ? 8u : uint32_t(rng() % 10));
    M(mBaseLot).Set(31, 0, 0xab00u | uint32_t(rng() % 256)); // a byte
    L(lLotResource).Set(6, 0, uint32_t(rng()));

    Obj &hood = F(kNeighborhood);
    hood.Set(56, "x", 0, [](Obj *, uint32_t *a) { return LogString(a[0]), gLot->found ? P(&M(mLot)) : 0u; });
    hood.Set(23, "dxxxx", 0, [](Obj *, uint32_t *a) { // (lot, value, two bytes out, a byte)
        *At<int32_t>(a[1]) = int32_t(gRng());
        *At<uint8_t>(a[2]) = *At<uint8_t>(a[3]) = 0xff;
        return Ev(a[4] & 0xff), Bool();
    });
    F(kLots).Set(13, "dddp", 0, [](Obj *, uint32_t *) { return Bool(); });

    data.summary.mRank = int32_t(rng() % 11) - 1;
    Obj &business = L(lBusiness);
    business.Set(17, 0, &data.summary);
    business.Set(23, "x", 0, &PersonIds);
    business.Set(29, "x", 0, &PersonIds);
    business.Set(37, "dd", uint32_t(rng()));
    SetRewards(rng);
}
inline void SetFamily(std::mt19937 &rng)
{
    Lot &data = *gLot;
    data.familyName.mString.assign(kTexts[rng() % 3]);
    data.familyBio.mString.assign(kTexts[rng() % 3]);
    for (uint32_t &id : data.memberIds) id = uint32_t(rng() % 1000);
    L(lFamilies).Set(10, "d", data.family ? &U(uFamily) : nullptr);
    Obj &family = U(uFamily);
    family.Set(24, "d", uint32_t(rng() % (kMembers + 1)));
    family.Set(26, "d", 0, [](Obj *, uint32_t *a) { return P(&gLot->memberIds[a[0]]); });
    family.Set(27, "d", 0, [](Obj *, uint32_t *a) { return 0x40000000u + a[0]; });
    family.Set(37, 0, &data.familyName);
    family.Set(39, 0, &data.familyBio);
    for (const unsigned slot : {53u, 57u, 59u, 60u, 61u}) family.Set(slot, 0, uint32_t(rng()));
    family.Set(67, 0, 0xab00u | uint32_t(rng() % 2));
    family.Set(71, 0, 0xab00u | uint32_t(rng() % 2));
    // A member's definition is used unchecked; PackPeople's may be missing.
    F(kDefinitions).Set(14, "d", 0, [](Obj *, uint32_t *a) {
        return a[0] >> 28 == 4 || Draw(8) ? P(&U(uPerson0 + a[0] % kPeople)) : 0u;
    });

    U(uNeighbors).Set(14, "xxp", 0, [](Obj *, uint32_t *a) { // (two half-words, no out word): a half-word
        LogHalf(a[0]), LogHalf(a[1]);
        return 0xab0000u | Draw(3) * 0x7fff;
    });
    U(uNeighbors).Set(17, "d", 0, [](Obj *, uint32_t *a) { return Draw(6) ? P(&U(uNeighbor0 + a[0] % kPeople)) : 0u; });
    for (unsigned i = 0; i < kPeople; ++i) {
        static constexpr uint16_t kAspirations[] = {1, 2, 4, 0x10, 0x20, 0x40, 0x80, 0x100, 0, 3, 8, 0x200, 0xffff};
        uint16_t(&words)[0xe7] = data.attributes[i];
        for (uint16_t &w : words) w = uint16_t(rng() % 4 ? rng() % 10 : rng());
        words[0x2e] = kAspirations[rng() % 13];
        words[0x3a] = uint16_t(rng() % 5 ? rng() % 90 : rng());
        words[0x41] = uint16_t(rng() % 3);
        words[0xaf] = uint16_t(rng() % 3);
        U(uPerson0 + i).Set(8, 0, kPersonNames[rng() % std::size(kPersonNames)]);
        Obj &neighbor = U(uNeighbor0 + i);
        neighbor.value[0] = i;
        neighbor.Set(8, 0, 0xab0000u | uint32_t(rng() % 0x10000)); // a half-word
        neighbor.Set(14, "x", 0, [](Obj *, uint32_t *a) { return Ev(a[0] & 0xff), Draw(6) ? P(&L(lTables)) : 0u; }); // a byte
        neighbor.Set(16, "d", 0, [](Obj *self, uint32_t *a) { return 0xab0000u | gLot->attributes[self->value[0]][a[0]]; });
        neighbor.Set(18, "x", 0, [](Obj *self, uint32_t *a) { return Ev(a[0] & 0xff), P(gLot->attributes[self->value[0]]); }); // a byte
        neighbor.Set(40, "x", 0, [](Obj *, uint32_t *a) { return LogString(a[0]), Write(a[0], Pick(kTexts)), Bool(5); });
        neighbor.Set(43, 0, uint32_t(rng() % 200));
    }
    L(lWants).Set(9, "p", 0, [](Obj *, uint32_t *) { return Draw(6); });
    L(lAges).Set(74, "d", 0, [](Obj *, uint32_t *) { return Draw(6); });
}

// ---- the framework and the persist system ----

inline uint32_t LotClassObject(Obj *self, uint32_t *a) // the lot's file may be refused; the simulator is used unchecked
{
    const bool file = a[0] == 0x0b54e37d, simulator = a[0] == 0x53494d49;
    if (a[0] == 0x0c7e8d17 && Draw(12) == 0) return 0;
    if (!file && !simulator) return UploadClassObject(self, a);
    Ev(a[1]);
    if (file && Draw(8) == 0) return 0;
    return Fill(a[2], L(file ? lFile : lSimulator)), 1;
}
inline uint32_t LoadLotResource(Obj *self, uint32_t *a) // (key, iid, out, 0, 0)
{
    if (a[1] != cITSBusinessInfo::kInterfaceId) return LoadUploadResource(self, a);
    LogKey(a[0]);
    if (gLot->business) return Fill(a[2], L(lBusiness)), 0xab01;
    return 0xab00;
}
inline uint32_t LotSegments(Obj *self, uint32_t *a) // (group, out): the lot's first is used unchecked
{
    if (a[0] != gLot->lotGroup) return SegmentsForGroup(self, a);
    auto *const segments = At<Segments>(a[1]);
    Ev(uint32_t(segments->size()));
    for (uint32_t n = 1 + Draw(2); n; --n) segments->emplace_back(Package(mSource0 + Draw(6)));
    return 0x4848;
}
inline void SetLotServices(std::mt19937 &rng)
{
    F(kFramework).Set(3, "dxx", 0, &LotClassObject);
    F(kPersist).Set(5, "xdxdd", 0, &LoadLotResource);
    F(kPersist).Set(48, "dx", 0, &LotSegments);
    F(kPersist).Set(73, "ppdd", 0x73u);
    // Few keys, and some that differ in one word only.
    F(kRegistry).Set(7, "px", 0, [](Obj *, uint32_t *a) {
        if (Draw(6) == 0) return 0xab00u; // the key as it was
        Key key{0x5e8, 1, 2, 3};
        const uint32_t word = Draw(5);
        (word == 0 ? key.type : word == 1 ? key.group : word == 2 ? key.instance : key.resource) += word < 4;
        return PutKey(a[1], key), 0xab01u;
    });
    F(kRegistry).Set(16, "x", 0, [](Obj *, uint32_t *a) { return LogString(a[0]), Bool(4); });
    L(lFile).Set(6, "xd", 0, [](Obj *, uint32_t *a) { return LogString(a[0]), Bool(); });
    static constexpr uint32_t kSizes[] = {0xab0000, 0xab0020, 0xab0040, 0xabfff0}; // half-words
    L(lSimulator).Set(15, "d", kSizes[rng() % 4]);

    Obj &globals = F(kGlobals);
    globals.Set(4, 0, rng() % 4 ? &L(lWants) : nullptr);
    globals.Set(6, 0, &F(kNeighborhood));
    globals.Set(9, 0, &L(lFamilies));
    globals.Set(16, 0, &F(kCatalog));
    globals.Set(23, 0, &L(lController));
    globals.Set(26, 0, &F(kObjects));
    *GameAddress<void *>(0x10cc290) = &L(lAges);
    *GameAddress<void *>(0x10cc2a8) = rng() % 2 ? &L(lController) : nullptr;
}

// Lays out the case's world, at the start of a body on each side.
class LotScope {
public:
    explicit LotScope(std::mt19937 &rng) : upload((ShowWorld(), rng))
    {
        gLot = &lot;
        for (unsigned i = 0; i < kLotObjects; ++i) {
            L(i).Reset(700 + i);
            CountQuietly(L(i));
            svcfx::AddRange(&L(i), sizeof(Obj), 0x76000000u + (i << 16));
        }
        upload.upload.findsNone = false; // a package said to be found is there
        SetBuilding(rng);
        SetThings(rng);
        SetLot(rng);
        SetFamily(rng);
        SetLotServices(rng);
    }
    ~LotScope() { gLot = nullptr; }
    LotScope(const LotScope &) = delete;
    LotScope &operator=(const LotScope &) = delete;

    // The XML file's calls and every fake's count, once the side is done with them.
    void Log(Blob &b) const
    {
        upload.Log(b);
        for (const Obj &o : gLotObjects) b.push_back(uint32_t(o.refs));
    }

    UploadScope upload;
    Lot lot;

private:
    // The world and its catalogue are used unchecked.
    static void ShowWorld()
    {
        gWorld.worldDb = gWorld.catalog = gWorld.definitions = true;
        SetCells();
    }
};

// ---- stand-ins ----

inline void __fastcall StandLotPictures(void *self, void *)
{
    Ev(0x39a2f0);
    Ev(svcfx::Norm(P(self)));
    auto *const service = reinterpret_cast<Sys *>(static_cast<uint8_t *>(self) - 0x20);
    for (uint32_t n = Draw(3); n; --n) service->mPackageFiles.emplace_back(("lot_" + std::to_string(n) + ".jpg").c_str());
}
inline void __fastcall StandSnapshot(Sys *self, void *, void *source)
{
    Ev(0x39a1d0);
    Ev(svcfx::Norm(P(source)));
    LogString(P(&self->mSnapshotPath.s));
}
// The real one completes a relative path with GetCurrentDirectoryW; this one only splits (as StandFileName).
inline bool __fastcall StandNameInit(cRZFileName *self, void *, const cRZString *path)
{
    Ev(0x1c8bb8);
    LogString(P(path));
    cRZFileName::SplitInto(path, &self->mDrive, &self->mDir, &self->mName, &self->mExt);
    return true;
}
inline void *const *PrimarySlots()
{
    static const uint32_t kFaceOffsets[] = {0, 4, 0x1c, 0x20};
    return shape::Ours<Sys>(kFaceOffsets).face[0];
}

struct LotFixture : UploadFixture {
    shape::StandIn pictures{0x39a2f0, shape::VirtualMemberCode(&cITSCustomContentSupport::ExportLotPictures, ContentSlots()),
                            &StandLotPictures};
    shape::StandIn snapshot{0x39a1d0, shape::VirtualMemberCode(&Sys::SaveSnapshot, PrimarySlots()), &StandSnapshot};
    shape::StandIn nameInit{0x1c8bb8, &cRZFileName::Init, &StandNameInit};
    StaticName lotPackage{0x10d9ed8, "lotSegmentForUpload.sims"};

    explicit LotFixture(difftest::Context &context) : UploadFixture(context)
    {
        globals.SetWord(0x10cc290, 0);
        globals.SetWord(0x10cc2a8, 0);
    }
};

inline ContentByPackage SomeContents(std::mt19937 &rng)
{
    ContentByPackage contents;
    for (unsigned n = rng() % 3; n; --n) {
        ContentRecord record;
        record.mType = 0x40 + n;
        record.mResource.Assign(Package(mSource0 + rng() % 6));
        contents.insert({record.mResource.Get(), record});
    }
    return contents;
}
inline void DumpContents(Blob &b, const ContentByPackage &contents)
{
    b.push_back(uint32_t(contents.size()));
    for (const auto &[package, record] : contents) {
        b.push_back(svcfx::Norm(P(package)));
        DumpRecord(b, record);
    }
}

} // namespace ccs4_test
