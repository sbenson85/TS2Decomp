// Differential tests for the catalog accessors of src/world/WorldCatalog.* (lane RY, 0x7ef640-0x7efa00), against the fake
// cITSGlobals / catalog / entry of tests/worldfx.h. Results (the byte the callers read for the flag functions, all four for
// the numbers) and the exact calls made through the fakes' slots are compared.
#include "difftest.h"
#include "worldfx.h"

#include "world/WorldCatalog.h"

#include <cstdint>
#include <random>

namespace {

using Fn = uint32_t(__cdecl *)(const uint32_t *);

struct Accessor {
    uint32_t rva;
    uint32_t (*ours)(const uint32_t *);
    uint32_t mask; // the bits of eax the callers read
    const char *name;
};

// Ours return uint8_t / bool / int32_t: the same words through one adapter type each.
template <class R, R(__cdecl *F)(const uint32_t *)> uint32_t Adapt(const uint32_t *id) { return static_cast<uint32_t>(F(id)); }

using namespace worldcatalog;

const Accessor kAccessors[] = {
    {0x7ef660, &Adapt<uint8_t, DividesRoomKind1>, 0xff, "DividesRoomKind1"},
    {0x7ef680, &Adapt<uint8_t, DividesRoomKind0>, 0xff, "DividesRoomKind0"},
    {0x7ef6a0, &Adapt<uint8_t, IsSolidWall>, 0xff, "IsSolidWall"},
    {0x7ef6c0, &Adapt<uint8_t, DividesRoomKind2>, 0xff, "DividesRoomKind2"},
    {0x7ef6e0, &Adapt<bool, Exists>, 0xff, "Exists"},
    {0x7ef700, &Adapt<bool, IsKind1Or3DividingRooms>, 0xff, "IsKind1Or3DividingRooms"},
    {0x7ef760, &Adapt<bool, IsKind1Or3>, 0xff, "IsKind1Or3"},
    {0x7ef790, &Adapt<bool, IsKind2>, 0xff, "IsKind2"},
    {0x7ef7b0, &Adapt<bool, IsKind3>, 0xff, "IsKind3"},
    {0x7ef7d0, &Adapt<bool, IsUnidentifiedWallId>, 0xff, "IsUnidentifiedWallId"},
    {0x7ef7e0, &Adapt<uint8_t, UsesRoleGraphs>, 0xff, "UsesRoleGraphs"},
    {0x7ef800, &Adapt<bool, IsFenceId>, 0xff, "IsFenceId"},
    {0x7ef810, &Adapt<bool, IsKind0Or3>, 0xff, "IsKind0Or3"},
    {0x7ef840, &Adapt<uint8_t, UnidentifiedQueryD>, 0xff, "UnidentifiedQueryD"},
    {0x7ef860, &Adapt<uint8_t, UnidentifiedQueryE>, 0xff, "UnidentifiedQueryE"},
    {0x7ef8a0, &Adapt<bool, HasGraphRole1>, 0xff, "HasGraphRole1"},
    {0x7ef900, &Adapt<uint8_t, IsSubmersible>, 0xff, "IsSubmersible"},
    {0x7ef8c0, &Adapt<bool, HasGraphRole4>, 0xff, "HasGraphRole4"},
    {0x7ef8e0, &Adapt<bool, HasGraphRole2>, 0xff, "HasGraphRole2"},
    {0x7ef920, &Adapt<uint8_t, UnidentifiedQueryB>, 0xff, "UnidentifiedQueryB"},
    {0x7ef940, &Adapt<uint8_t, UnidentifiedQueryC>, 0xff, "UnidentifiedQueryC"},
    {0x7ef990, &Adapt<uint8_t, UnidentifiedQueryA>, 0xff, "UnidentifiedQueryA"},
    {0x7ef9b0, &Adapt<int32_t, GraphRole>, 0xffffffffu, "GraphRole"},
    {0x7ef9d0, &Adapt<int32_t, Kind>, 0xffffffffu, "Kind"},
};

// The entry values a case programs: small numbers (so the kind and slot-0x80 tests hit), and flag bytes with set high bits.
uint32_t RandomValue(std::mt19937 &r)
{
    switch (r() % 5) {
    case 0: return 0;
    case 1: return r() % 6;
    case 2: return 0xffffffffu;
    case 3: return r() & 0xff;
    default: return r();
    }
}

} // namespace

DIFF_TEST(WorldCatalog_Accessors, 0x7ef640)
{
    worldfx::Scope scope;
    worldfx::Catalog catalog;
    catalog.Plug(scope);
    std::mt19937 r(0x7ef640);

    for (int i = 0; i < 3000; ++i) {
        catalog.Rebuild();
        const uint32_t ids[] = {0x1d, 0x12d, r() % 400, r()};
        for (unsigned e = 0; e < worldfx::Catalog::kEntries; ++e) {
            worldfx::Fake &entry = catalog.Entry(e);
            for (unsigned slot = 24; slot <= 40; ++slot) entry.Set(slot, 0, RandomValue(r));
        }
        for (unsigned k = 0; k < 4; ++k) catalog.Map(ids[k], r() % (worldfx::Catalog::kEntries + 2));
        worldfx::gLog.clear();

        for (const Accessor &a : kAccessors) {
            const uint32_t id = ids[r() % 4];
            const auto original = ctx.Original<Fn>(a.rva);
            worldfx::gLog.clear();
            const uint32_t ra = original(&id) & a.mask;
            const std::vector<uint32_t> logA = worldfx::gLog;
            worldfx::gLog.clear();
            const uint32_t rb = a.ours(&id) & a.mask;
            ++ctx.cases;
            if (ra != rb) ctx.Fail("case %d: %s id %#x: %#x vs %#x", i, a.name, id, ra, rb);
            if (logA != worldfx::gLog) ctx.Fail("case %d: %s id %#x: slot calls differ (%zu vs %zu words)", i, a.name, id, logA.size(), worldfx::gLog.size());
        }
        const uint32_t id = ids[r() % 4];
        worldfx::gLog.clear();
        void *const ea = ctx.Original<void *(__cdecl *)(const uint32_t *)>(0x7ef640)(&id);
        const std::vector<uint32_t> logA = worldfx::gLog;
        worldfx::gLog.clear();
        void *const eb = worldcatalog::Entry(&id);
        ++ctx.cases;
        if (ea != eb || logA != worldfx::gLog) ctx.Fail("case %d: Entry id %#x", i, id);
    }
}

// ---- lane RZ: the wall-product and partition helpers 0x7ef3f0-0x7ef590 ----

namespace {

// The products the catalog's slots 26 / 31 / 27 answer, and the holder slot 31 answers: its +4 is a vbtable pointer whose
// entry 6 (+0x18) is the offset from +4 to the product face.
worldfx::Fake gProductA, gProductB, gProductC;
struct Holder {
    uint32_t head;
    const int32_t *vbtable;
};
Holder gHolder;
int32_t gVbtable[8];
const char kEmptyName[] = "";
const char kName[] = "wall";

// The partitions object (cIWorldDB slot 39) and its records: slot 56 copies record i into the caller's 24 bytes, slot 50
// answers the id of a record. The record pointer differs between the two sides, so both slots replace it in the log with
// what it points at.
worldfx::Fake gPartitions;
uint32_t gPartitionIds[6];

uint32_t CopyRecord(worldfx::Fake *, const uint32_t *args)
{
    uint32_t *const record = reinterpret_cast<uint32_t *>(uintptr_t(args[0]));
    for (unsigned w = 0; w < 6; ++w) record[w] = gPartitionIds[args[1] % 6] + w;
    worldfx::gLog[worldfx::gLog.size() - 2] = 0x5ec0cd00u;
    return 1;
}
uint32_t RecordId(worldfx::Fake *, const uint32_t *args)
{
    const uint32_t *const record = reinterpret_cast<const uint32_t *>(uintptr_t(args[0]));
    worldfx::gLog.back() = record[0];
    for (unsigned w = 1; w < 6; ++w) worldfx::gLog.push_back(record[w]);
    return record[0];
}
float PartitionFloat(worldfx::Fake *, const uint32_t *args) { return static_cast<float>(args[0] % 1000) * 0.25f + 0.5f; }

uint32_t ProductValue(std::mt19937 &r) { return r() % 3 == 0 ? 0 : r() % 2 ? 1 : r(); }

void ProgramProduct(std::mt19937 &r, worldfx::Fake &p, uint32_t id)
{
    p.Reset(id);
    const uint32_t names[] = {0, uint32_t(uintptr_t(kEmptyName)), uint32_t(uintptr_t(kName)), uint32_t(uintptr_t(kName))};
    p.Set(8, 0, names[r() % 4]);
    p.Set(9, 0, ProductValue(r));
    p.Set(10, 0, r() % 2 ? (r() & 0xff) : 0);
    p.Set(11, 0, r() % 2 ? (r() & 0xff) : 0);
}

} // namespace

DIFF_TEST(WorldCatalog_ProductHelpers, 0x7ef510)
{
    worldfx::Scope scope;
    worldfx::Catalog catalog;
    catalog.Plug(scope);
    scope.Set(worldfx::kWorldDbCell, &worldfx::gWorldDb);
    std::mt19937 r(0x7ef510);

    using IntFn = uint32_t(__cdecl *)(const uint32_t *);
    struct IntCase {
        uint32_t rva;
        uint32_t (*ours)(const uint32_t *);
        uint32_t mask;
        const char *name;
    };
    const IntCase kInts[] = {
        {0x7ef3f0, &Adapt<uint8_t, FenceHasNoSunHeight>, 0xff, "FenceHasNoSunHeight"},
        {0x7ef430, &Adapt<uint8_t, FenceDividesRoomKind1>, 0xff, "FenceDividesRoomKind1"},
        {0x7ef510, &Adapt<uint32_t, FenceResource>, 0xffffffffu, "FenceResource"},
        {0x7ef590, &Adapt<bool, AnyWallUses>, 0xff, "AnyWallUses"},
    };

    for (int i = 0; i < 4000; ++i) {
        catalog.Rebuild();
        const uint32_t ids[] = {r() % 400, r() % 400, 0x2d0ea907u, r()};
        for (unsigned e = 0; e < worldfx::Catalog::kEntries; ++e) catalog.Entry(e).Set(24, 0, r() % 3 ? r() % 4 : r());
        for (unsigned k = 0; k < 4; ++k) catalog.Map(ids[k], r() % (worldfx::Catalog::kEntries + 2));

        ProgramProduct(r, gProductA, 400);
        ProgramProduct(r, gProductB, 401);
        ProgramProduct(r, gProductC, 402);
        gHolder.vbtable = gVbtable;
        gVbtable[6] = int32_t(reinterpret_cast<intptr_t>(&gProductB) - reinterpret_cast<intptr_t>(&gHolder.vbtable));
        worldfx::Fake &cat = catalog.CatalogFake();
        cat.Set(26, 2, r() % 2 ? uint32_t(uintptr_t(&gProductA)) : 0);
        cat.Set(31, 1, r() % 2 ? uint32_t(uintptr_t(&gHolder)) : 0);
        cat.Set(27, 0, r() % 2 ? uint32_t(uintptr_t(&gProductC)) : 0);

        gPartitions.Reset(410);
        const unsigned count = r() % 4 ? r() % 6 : 0;
        for (unsigned k = 0; k < 6; ++k) gPartitionIds[k] = r() % 2 ? ids[r() % 4] : r();
        gPartitions.Set(55, 0, count);
        gPartitions.Set(56, 2, 0, &CopyRecord);
        gPartitions.Set(50, 1, 0, &RecordId);
        gPartitions.SetFloatFn(84, 1, &PartitionFloat);
        worldfx::gWorldDb.Reset(420);
        worldfx::gWorldDb.Set(39, 0, r() % 8 ? uint32_t(uintptr_t(&gPartitions)) : 0);

        for (const IntCase &c : kInts) {
            const uint32_t id = ids[r() % 4];
            worldfx::gLog.clear();
            const uint32_t ra = ctx.Original<IntFn>(c.rva)(&id) & c.mask;
            const std::vector<uint32_t> logA = worldfx::gLog;
            worldfx::gLog.clear();
            const uint32_t rb = c.ours(&id) & c.mask;
            ++ctx.cases;
            if (ra != rb) ctx.Fail("case %d: %s id %#x: %#x vs %#x", i, c.name, id, ra, rb);
            if (logA != worldfx::gLog) ctx.Fail("case %d: %s id %#x: slot calls differ (%zu vs %zu words)", i, c.name, id, logA.size(), worldfx::gLog.size());
        }

        // 0x7ef470 needs the partitions object (it calls slot 84 on it unchecked).
        worldfx::gWorldDb.Set(39, 0, uint32_t(uintptr_t(&gPartitions)));
        const uint32_t id = ids[r() % 4];
        worldfx::gLog.clear();
        const float fa = ctx.Original<float(__cdecl *)(const uint32_t *)>(0x7ef470)(&id);
        const std::vector<uint32_t> logA = worldfx::gLog;
        worldfx::gLog.clear();
        const float fb = FenceRegionHeight(&id);
        ++ctx.cases;
        if (std::memcmp(&fa, &fb, sizeof(fa)) != 0) ctx.Fail("case %d: FenceRegionHeight id %#x: %g vs %g", i, id, fa, fb);
        if (logA != worldfx::gLog) ctx.Fail("case %d: FenceRegionHeight id %#x: slot calls differ", i, id);
    }
}

// ---- lane 261209n: the deck-foundation predicates 0x7e1760 and 0x7e24f0 ----

namespace {

// The catalog's slot 39 answers the entry fake registered for the key (slot 12 of it is the deck kind), or none.
uint32_t gDeckEntry[3];
uint32_t FindDeck(worldfx::Fake *, const uint32_t *args) { return gDeckEntry[args[0] % 3]; }

} // namespace

DIFF_TEST(WorldCatalog_DeckFoundation, 0x7e1760)
{
    // Also reached: 0x7e24f0 (kinds 3 and 5 through 0x7e1760) and 0x7e2520 (kind 4 through 0x7e1760).
    worldfx::Scope scope;
    worldfx::Catalog catalog;
    catalog.Plug(scope);
    std::mt19937 r(0x7e1760);

    for (int i = 0; i < 4000; ++i) {
        catalog.Rebuild();
        worldfx::Fake &cat = catalog.CatalogFake();
        cat.Set(39, 1, 0, &FindDeck);
        for (unsigned e = 0; e < 3; ++e) {
            worldfx::Fake &entry = catalog.Entry(e);
            const uint32_t kinds[] = {3, 5, 0, 4, 6, 0xffffffffu, r() % 8, r()};
            entry.Set(12, 0, kinds[r() % 8]);
            gDeckEntry[e] = r() % 4 ? uint32_t(uintptr_t(&entry)) : 0;
        }
        const uint32_t key = r() % 3 ? r() % 3 : r();
        const uint32_t kind = r() % 2 ? (r() % 2 ? 3 : 5) : (r() % 2 ? r() % 8 : r());

        worldfx::gLog.clear();
        const bool ha = ctx.Original<bool(__cdecl *)(const uint32_t *, uint32_t)>(0x7e1760)(&key, kind);
        const std::vector<uint32_t> logHas = worldfx::gLog;
        worldfx::gLog.clear();
        const bool hb = worldcatalog::DeckFoundationHasKind(&key, kind);
        ++ctx.cases;
        if (ha != hb) ctx.Fail("case %d: HasKind key %#x kind %#x: %d vs %d", i, key, kind, ha, hb);
        if (logHas != worldfx::gLog) ctx.Fail("case %d: HasKind key %#x: slot calls differ", i, key);

        worldfx::gLog.clear();
        const bool da = ctx.Original<bool(__cdecl *)(const uint32_t *)>(0x7e24f0)(&key);
        const std::vector<uint32_t> logDeck = worldfx::gLog;
        worldfx::gLog.clear();
        const bool db = worldcatalog::IsDeckFoundation(&key);
        ++ctx.cases;
        if (da != db) ctx.Fail("case %d: IsDeckFoundation key %#x: %d vs %d", i, key, da, db);
        if (logDeck != worldfx::gLog) ctx.Fail("case %d: IsDeckFoundation key %#x: slot calls differ", i, key);

        worldfx::gLog.clear();
        const bool d4a = ctx.Original<bool(__cdecl *)(const uint32_t *)>(0x7e2520)(&key);
        const std::vector<uint32_t> logDeck4 = worldfx::gLog;
        worldfx::gLog.clear();
        const bool d4b = worldcatalog::IsDeckFoundationKind4(&key);
        ++ctx.cases;
        if (d4a != d4b) ctx.Fail("case %d: IsDeckFoundationKind4 key %#x: %d vs %d", i, key, d4a, d4b);
        if (logDeck4 != worldfx::gLog) ctx.Fail("case %d: IsDeckFoundationKind4 key %#x: slot calls differ", i, key);
    }
}
