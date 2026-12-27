// Differential tests for the undo record of the roofs (src/ts/cTSUserToolUndoableRoof.h, vtables 0xdec2dc +0 and 0xdec34c
// +4).
//
// Records are built, called through their own tables and destroyed by their own side's code. The lot remembers its roofs and
// refuses some, the objects below hang from ceilings that follow from the place, and the records made for those are real
// (tests/user_tool_sale_fx.h).
//
// Narrowings (docs/verification.md):
// 0x6be7c3 narrowed: the tiles of a roof set diagonally are whole numbers within some hundreds, which its way there and back
//   through a position on the tile (0x6be8b1 to 0x6be8f0) does not change.
#include "user_tool_sale_fx.h"

#include "misc/ClassesRound3.h" // tRoofObject
#include "rz/StaticGetters.h"   // AcquireWorldDBRef
#include "ts/cTSUserToolUndoableRoof.h"

#include <cstdint>
#include <map>
#include <vector>

using namespace salefx;

namespace {

using RoofUndo = cTSUserToolUndoableRoof;
using Corner = RoofUndo::Corner;
using Roof = RoofUndo::Roof;
using nTSWorld::tRoofObject;
using nTSWorld::WorldTile;

constexpr uint32_t kTrials = 3000;

const vtpair::Entry kPairs[] = {
    {"cTSUserToolUndoableRoof", RoofUndo::kVTable, &OwnVTable<RoofUndo, 0>},
    {"cTSUserToolUndoableRoof+4", RoofUndo::kMessageVTable, &OwnVTable<RoofUndo, 4>},
};
REGISTER_VT_PAIRS(kPairs);

// ---- the lot's roofs and the catalogue ----

constexpr int kProducts = 5;

struct RoofWorld {
    Plain roofs, catalog;
    // A roof as the catalogue gives it: its own table, the table of its virtual bases, and the face with the price.
    struct Product {
        void **vt;
        const int32_t *bases;
        Plain face;
    } product[kProducts];
    int32_t price[kProducts];
    uint32_t noProduct; // bit (the catalogue id)
    float valueScale;
    std::map<int32_t, tRoofObject> roof;
    int32_t nextId;
    uint32_t refuses; // bit (how many changes there were): the lot does not make this one
    uint32_t changes;
    uint32_t openSky; // bit (hash of the place): there is no roof above
    float minX, minY;
    uint64_t added, removed, failed; // for RequireOccurred, over the whole test
};
RoofWorld gRoofs;

bool Agrees()
{
    const bool agrees = !Bit(gRoofs.refuses, gRoofs.changes++);
    if (!agrees) ++gRoofs.failed;
    return agrees;
}
int32_t NewRoof(const char *how, const Corner *a, const Corner *b, int32_t type, float pitch, uint32_t word, int32_t id)
{
    Log("%s type %d from %s to %s, pitch %08x, %#x, as %d", how, type, Words(a, 3).c_str(), Words(b, 3).c_str(), Bits(pitch),
        word, id);
    if (!Agrees()) return -1;
    ++gRoofs.added;
    const int32_t made = id != -1 ? id : gRoofs.nextId++;
    tRoofObject &roof = gRoofs.roof[made];
    roof.mRoofId = uint32_t(made);
    roof.mX0 = a->x, roof.mY0 = a->y, roof.mLevel = a->level;
    roof.mX1 = b->x, roof.mY1 = b->y, roof.mLevel1 = b->level;
    roof.mType = type;
    roof.mPitch = pitch;
    roof.mUnidentified2c = word;
    return made;
}
uint32_t DropRoof(const char *how, int32_t id)
{
    Log("%s %d", how, id);
    const bool done = Agrees() && gRoofs.roof.erase(id) != 0;
    if (done) ++gRoofs.removed;
    return fuzz::DirtyBool(done);
}
float StoreyAt(const WorldPoint &at)
{
    const WorldPoint above{at.x, at.y, at.level + 1};
    return float(Stands::GroundHeightAt(&above));
}
float CeilingAt(const WorldPoint &at)
{
    return Bit(gRoofs.openSky, PointHash(&at.x)) ? StoreyAt(at) : float(PointHash(&at.x) % 7) * 0.25f + 8.0f;
}
WorldPoint PlaceOf(const FakeObject &object)
{
    return {float(object.fixed[0]) + 0.5f, float(object.fixed[1]) + 0.5f, object.level};
}

struct RoofTables {
    Table database = T().worldDb, globals = T().globals, catalog, face, roofs;
    ObjectTable objects;

    RoofTables()
    {
        database.On(36, [](Plain *, void *) -> void * { return &gRoofs.roofs; })
            .On(75, [](Plain *, void *) -> float { return gRoofs.minX; })
            .On(76, [](Plain *, void *) -> float { return gRoofs.minY; })
            .On(65, [](Plain *, void *, const WorldTile *tile) -> int32_t {
                Log("objects at %d %d %d", tile->x, tile->y, tile->level);
                return W().tileObjects;
            });
        globals.On(16, [](Plain *, void *) -> void * { return &gRoofs.catalog; });
        catalog
            .On(64, [](Plain *, void *, uint32_t key) -> void * {
                Log("roof %d of the catalogue", int32_t(key));
                return key > 0x20 || Bit(gRoofs.noProduct, key) ? nullptr : &gRoofs.product[key % kProducts];
            })
            .On(79, [](Plain *, void *) -> float { return gRoofs.valueScale; });
        face.On(20, [](Plain *self, void *) -> int32_t { return gRoofs.price[self->index]; });
        Refs(roofs)
            .On(9, [](Plain *, void *, const Corner *a, const Corner *b, int32_t type, float pitch, uint32_t word,
                      int32_t id) -> int32_t { return NewRoof("roof", a, b, type, pitch, word, id); })
            .On(10, [](Plain *, void *, const Corner *a, const Corner *b, int32_t type, uint32_t word, int32_t id) -> int32_t {
                return NewRoof("quiet roof", a, b, type, 0.5f, word, id);
            })
            .On(11, [](Plain *, void *) -> void { Log("roofs refreshed"); })
            .On(12, [](Plain *, void *, int32_t id) -> uint32_t { return DropRoof("no roof", id); })
            .On(13, [](Plain *, void *, int32_t id) -> uint32_t { return DropRoof("quietly no roof", id); })
            .On(23, [](Plain *, void *, const WorldPoint *at) -> float { return CeilingAt(*at); })
            .On(25, [](Plain *, void *, int32_t id) -> void * {
                const auto found = gRoofs.roof.find(id);
                return found == gRoofs.roof.end() ? nullptr : &found->second;
            });
        objects.On(41, [](FakeObject *self, void *, float *out) -> float * {
            const WorldPoint at = PlaceOf(*self);
            std::memcpy(out, &at, sizeof(at));
            return out;
        });
    }
};

void *__fastcall StandAcquireWorld(ScopedRef *holder)
{
    W().worldDb.count.Add();
    holder->mObject = &W().worldDb;
    return holder;
}

int32_t AnyType(Rng &rng) { return rng.Chance(20) ? (rng.Chance(50) ? 9 : 22) : int32_t(rng.Below(25)) - 1; }
uint32_t AnyWord(Rng &rng) { return rng.Chance(40) ? 0x12 + rng.Below(14) : rng.Below(0x22); }
Corner AnyCorner(Rng &rng, int32_t level)
{
    return {float(rng.Below(6)) + 3.0f + (rng.Chance(20) ? 0.5f : 0.0f), float(rng.Below(6)) + 3.0f, uint32_t(level)};
}

struct RoofServices {
    SaleServices sale;
    shape::StandIn acquire{0x20dd6f, &AcquireWorldDBRef, &StandAcquireWorld};

    RoofServices() { gRoofs.added = gRoofs.removed = gRoofs.failed = 0; }

    void Reset(Rng &rng)
    {
        sale.Reset(rng);
        static RoofTables tables;
        W().worldDb.vt = tables.database.Slots();
        W().globals.vt = tables.globals.Slots();
        Place(gRoofs.roofs, tables.roofs, "roofs");
        Place(gRoofs.catalog, tables.catalog, "catalogue");
        static const int32_t bases[] = {-4, 0x7000, int32_t(offsetof(RoofWorld::Product, face)) - 4, 0x7000};
        for (int i = 0; i < kProducts; ++i) {
            gRoofs.product[i].vt = nullptr;
            gRoofs.product[i].bases = bases;
            Place(gRoofs.product[i].face, tables.face, "roof product", i);
            gRoofs.price[i] = int32_t(rng.Below(300));
        }
        gRoofs.noProduct = rng.Next() & rng.Next() & rng.Next();
        gRoofs.valueScale = float(rng.Below(17)) / 16.0f;
        gRoofs.refuses = rng.Chance(60) ? 0 : rng.Next() & rng.Next();
        gRoofs.changes = 0;
        gRoofs.openSky = rng.Next() | (rng.Next() << 12);
        gRoofs.minX = float(rng.Below(5));
        gRoofs.minY = float(rng.Below(5));
        gRoofs.nextId = 5;
        W().tileObjects = rng.Chance(30) ? 0 : int32_t(rng.Below(5));

        tables.objects.Use();
        for (FakeObject &object : W().object) {
            object.attribute[0x52] = uint16_t((rng.Next() & ~4u) | (rng.Chance(70) ? 4 : 0));
            const WorldPoint at = PlaceOf(object);
            const float ceiling = CeilingAt(at) - float(Stands::GroundHeightAt(&at));
            object.standing = rng.Chance(25) ? ceiling : rng.Quarter(0, 12);
        }
        gRoofs.roof.clear();
        for (int32_t id = 1; id <= 4; ++id) {
            const int32_t level = int32_t(rng.Below(3));
            const Corner a = AnyCorner(rng, level), b = AnyCorner(rng, level);
            tRoofObject &roof = gRoofs.roof[id];
            roof.mRoofId = uint32_t(id);
            roof.mX0 = a.x, roof.mY0 = a.y, roof.mLevel = a.level;
            roof.mX1 = b.x, roof.mY1 = b.y, roof.mLevel1 = b.level;
            roof.mType = AnyType(rng);
            roof.mPitch = rng.Quarter(0, 9);
            roof.mUnidentified2c = AnyWord(rng);
        }
    }
};

// ---- the record ----

void LogRoof(const Roof &roof)
{
    Log("  roof %d type %d %s, %s pitch %08x, announced %d, %#x", roof.mId, roof.mType, Words(&roof.mCorner0, 3).c_str(),
        Words(&roof.mCorner1, 3).c_str(), Bits(roof.mPitch), roof.mAnnounced, roof.mUnidentified2c);
}
void LogRecord(RoofUndo *record)
{
    LogBase(record);
    Log("state %u, %zu roofs", record->mState, record->mRoofs.size());
    for (const Roof &roof : record->mRoofs) LogRoof(roof);
    LogRecordAndChildren(record);
}
struct MadeRoofs : MadeRecord<RoofUndo> {
    explicit MadeRoofs(difftest::Context &ctx) : MadeRecord(ctx, 0x6bde9b, 0x6bdec8) {}

    void AddRoof(Rng &rng)
    {
        const int32_t level = int32_t(rng.Below(3));
        const Corner a = AnyCorner(rng, level), b = AnyCorner(rng, level);
        int32_t id = 77;
        const int32_t type = AnyType(rng);
        const uint32_t word = AnyWord(rng);
        const float pitch = rng.Quarter(0, 9);
        const uint32_t announced = fuzz::DirtyBool(rng.Chance(60), rng.Next());
        const bool done = Slot<bool>(25, &a, &b, type, &id, pitch, word, announced);
        Log("add answers %d, roof %d", done, id);
    }
    void RemoveRoof(Rng &rng)
    {
        const int32_t id = int32_t(rng.Below(7));
        Log("remove answers %d", Slot<bool>(26, id, fuzz::DirtyBool(rng.Chance(60), rng.Next())));
    }
};

// Up to three changes of one kind (a record is made for one), then `turns(record)`.
template <class Turns> void CompareChanges(difftest::Context &ctx, uint32_t addedPercent, Turns turns)
{
    RoofServices services;
    CompareSeeded(ctx, 500, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        MadeRoofs record(ctx);
        const bool add = rng.Chance(addedPercent);
        for (uint32_t n = rng.Below(4); n; --n) {
            if (add) record.AddRoof(rng);
            else record.RemoveRoof(rng);
            LogRecord(record.Get());
        }
        turns(record);
    });
    if (addedPercent != 0) fuzz::RequireOccurred(ctx, "a roof was added", gRoofs.added, 200);
    fuzz::RequireOccurred(ctx, "a roof was removed", gRoofs.removed, 200);
    fuzz::RequireOccurred(ctx, "the lot refused", gRoofs.failed, 100);
}
void CompareSlots(difftest::Context &ctx, const std::vector<int> &slots, uint32_t addedPercent = 50)
{
    CompareChanges(ctx, addedPercent, [&](MadeRoofs &record) {
        for (const int slot : slots) {
            Log("slot %d answers %u", slot, record.Slot<uint32_t>(slot));
            LogRecord(record.Get());
        }
    });
}

// One of the steps, on a record without changes.
template <class Body> void CompareStep(difftest::Context &ctx, size_t outcomes, Body body)
{
    RoofServices services;
    CompareSeeded(ctx, outcomes, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        MadeRoofs record(ctx);
        body(record, rng);
        LogRecord(record.Get());
    });
}

Roof AnyRoof(Rng &rng)
{
    const int32_t level = int32_t(rng.Below(3));
    return Roof(1, AnyCorner(rng, level), AnyCorner(rng, level), AnyType(rng), rng.Chance(50), rng.Quarter(0, 9), AnyWord(rng));
}

} // namespace

DIFF_TEST(RoofRecord_Roof, 0x6bde45)
{
    const auto original =
        ctx.Original<Roof *(__thiscall *)(void *, int32_t, const Corner *, const Corner *, int32_t, uint32_t, float, uint32_t)>(
            0x6bde45);
    CompareSides(ctx, 50, 100, [&](Rng &rng) {
        alignas(Roof) uint8_t bytes[sizeof(Roof)];
        const Corner a = AnyCorner(rng, 1), b = AnyCorner(rng, 2);
        const int32_t id = int32_t(rng.Next()), type = int32_t(rng.Next());
        const bool announced = rng.Chance(50);
        const float pitch = rng.Quarter(0, 9);
        const uint32_t word = rng.Next();
        if (gSide) new (bytes) Roof(id, a, b, type, announced, pitch, word);
        else original(bytes, id, &a, &b, type, fuzz::DirtyBool(announced), pitch, word);
        LogRoof(*reinterpret_cast<Roof *>(bytes));
    });
}
DIFF_TEST(RoofRecord_Constructor, 0x6bde9b)
{
    CompareSides(ctx, 1, 4, [&](Rng &) { LogRecord(MadeRoofs(ctx).Get()); });
}
DIFF_TEST(RoofRecord_Destructor, 0x6bdec8)
{
    CompareSides(ctx, 4, 100, [&](Rng &rng) {
        const difftest::AllocationCounter allocations;
        {
            MadeRoofs record(ctx);
            for (uint32_t n = rng.Below(4); n; --n) record->mRoofs.push_back(AnyRoof(rng));
            Log("%zu roofs", record->mRoofs.size());
        }
        LogLeft(allocations);
    });
}
DIFF_TEST(RoofRecord_Create, 0x6be237)
{
    CompareCreateAndDelete<RoofUndo>(ctx, 0x6be237, 18, cTSUserToolUndoable::kVTable,
                                     [](RoofUndo *record, Rng &) { LogRecord(record); });
}
DIFF_TEST(RoofRecord_DeletingDestructor, 0x6bdee8)
{
    CompareCreateAndDelete<RoofUndo>(ctx, 0x6be237, 18, cTSUserToolUndoable::kVTable, [](RoofUndo *record, Rng &rng) {
        for (uint32_t n = rng.Below(4); n; --n) record->mRoofs.push_back(AnyRoof(rng));
    });
}

// ==== for the tools ====

DIFF_TEST(RoofRecord_AddRoof, 0x6be4a7) { CompareSlots(ctx, {21}, 100); }
DIFF_TEST(RoofRecord_RemoveRoof, 0x6be5f4) { CompareSlots(ctx, {21}, 0); }
// Slots 21 and 22 are one function in the game, two here.
DIFF_TEST(RoofRecord_UndoAndRedo, 0x6be347) { CompareSlots(ctx, {21, 22, 21}); }
DIFF_TEST(RoofRecord_CommitSelf, 0x6be34f) { CompareSlots(ctx, {23, 21, 23}); }

// ==== the steps of those ====

DIFF_TEST(RoofRecord_ReverseAll, 0x6be36a)
{
    const auto original = ctx.Original<void(__thiscall *)(RoofUndo *)>(0x6be36a);
    CompareChanges(ctx, 50, [&](MadeRoofs &record) {
        for (int turn = 0; turn < 3; ++turn) {
            if (gSide) record->ReverseAll();
            else original(record.Get());
            LogRecord(record.Get());
        }
    });
}
DIFF_TEST(RoofRecord_PriceOf, 0x6be303)
{
    const auto original = ctx.Original<int32_t(__cdecl *)(int32_t)>(0x6be303);
    CompareStep(ctx, 50, [&](MadeRoofs &, Rng &rng) {
        Log("price %d", (gSide ? &RoofUndo::PriceOf : original)(AnyType(rng)));
    });
}
DIFF_TEST(RoofRecord_CatalogIdOf, 0x800340)
{
    const auto original = ctx.Original<uint32_t(__cdecl *)(int32_t)>(0x800340);
    for (int32_t type = -2; type < 40; ++type) {
        ++ctx.cases;
        const uint32_t expected = original(type), answer = RoofUndo::CatalogIdOf(type);
        if (expected != answer) ctx.Fail("type %d: %#x / %#x", type, expected, answer);
    }
}
DIFF_TEST(RoofRecord_RehangObjects, 0x6be7c3)
{
    const auto original = ctx.Original<void(__thiscall *)(RoofUndo *, const Roof *)>(0x6be7c3);
    CompareStep(ctx, 500, [&](MadeRoofs &record, Rng &rng) {
        const Roof roof = AnyRoof(rng);
        if (gSide) record->RehangObjects(&roof);
        else original(record.Get(), &roof);
    });
}
DIFF_TEST(RoofRecord_RehangObjectsOnTile, 0x6bea55)
{
    const auto original = ctx.Original<void(__thiscall *)(RoofUndo *, const WorldTile *)>(0x6bea55);
    uint64_t moved = 0, sold = 0;
    CompareStep(ctx, 500, [&](MadeRoofs &record, Rng &rng) {
        const WorldTile tile{int32_t(rng.Below(9)), int32_t(rng.Below(9)), int32_t(rng.Below(3)), 0xf};
        if (gSide) record->RehangObjectsOnTile(&tile);
        else original(record.Get(), &tile);
        for (const auto &child : record->mPreChildren) {
            ++(static_cast<ObjectRecord *>(static_cast<cTSUserToolUndoable *>(child.Get()))->mMode == ObjectRecord::kModeMove ? moved
                                                                                                                       : sold);
        }
    });
    fuzz::RequireOccurred(ctx, "an object was moved", moved, 200);
    fuzz::RequireOccurred(ctx, "an object was sold", sold, 200);
}
DIFF_TEST(RoofRecord_MoveObject, 0x6be26f)
{
    using Fn = void(__thiscall *)(RoofUndo *, ifaces::cTSObject *, const WorldPoint *, float);
    const auto original = ctx.Original<Fn>(0x6be26f);
    CompareStep(ctx, 500, [&](MadeRoofs &record, Rng &rng) {
        FakeObject *const object = rng.Chance(5) ? nullptr : AnyObject(rng);
        const WorldPoint at{rng.Quarter(3, 24), rng.Quarter(3, 24), int32_t(rng.Below(3))};
        const float height = rng.Quarter(0, 12);
        if (gSide) record->MoveObject(object, &at, height);
        else original(record.Get(), object, &at, height);
    });
}
DIFF_TEST(RoofRecord_SellObject, 0x6bdf65)
{
    const auto original = ctx.Original<void(__thiscall *)(RoofUndo *, ifaces::cTSObject *)>(0x6bdf65);
    CompareStep(ctx, 500, [&](MadeRoofs &record, Rng &rng) {
        if (gSide) record->SellObject(AnyObject(rng));
        else original(record.Get(), AnyObject(rng));
    });
}
