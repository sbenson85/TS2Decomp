// Differential test of cWorldDB::RebuildDerived (0xd17090, __cdecl, the database by its primary face): the original
// against ours on the same fake world, object table and objects, seed by seed.
//
// The world face is a recording fake (svcfx) over a model of each tile's object list (an id, or minus the id for a
// footprint entry): CountObjects, GetObjectAt and FindObject read the model, AddObjectAt and RemoveObjectAt change it
// (the whole-object entry on the tile under the point), RemoveObject and AddObjectRects only log. The objects are fakes
// with a full cTSObject vtable (slot 188 is past what an svcfx fake has): the slots RebuildDerived calls log and answer
// from per-object random state (available, linked, the unlisted attribute bit, slot 107, position, facing, footprint,
// category); every other slot traps. The object table finds an object for most ids and none for the rest.
//
// Per seed, each side runs on a fresh copy of the model; the event log (every call with its arguments, tiles and points
// by value, footprints by owner), the model afterwards, every object's reference count and the blocks left allocated
// (none: both sides free their sets and lists) are compared.
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "ts/cTSObjectFootprint.h"
#include "world/cWorldDB.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <random>
#include <utility>
#include <vector>

namespace {

using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;

constexpr unsigned kWorld = 0, kApp = 1, kTable = 2;
constexpr uint32_t evObject = 0x70, evTile = 0x71, evPoint = 0x72, evFootprint = 0x73;

uint32_t Bits(float f)
{
    uint32_t b = 0;
    std::memcpy(&b, &f, 4);
    return b;
}

// ---- the model ----

using TileKey = std::array<int32_t, 3>; // x, y, level
struct Model {
    int32_t minX = 0, minY = 0, maxX = 0, maxY = 0, minLevel = 0, maxLevel = 0;
    std::map<TileKey, std::vector<int32_t>> tiles; // every tile in bounds; capacity reserved (no growth while counting)
};
Model gModel;

std::vector<int32_t> *ListAt(int32_t x, int32_t y, int32_t level)
{
    auto it = gModel.tiles.find({x, y, level});
    return it == gModel.tiles.end() ? nullptr : &it->second;
}

// ---- the objects ----

constexpr unsigned kObjectSlots = 190;
constexpr unsigned kMaxObjects = 10;

struct FakeObject {
    void **vt;
    uint32_t id; // 300 + index, in the log
    int32_t refs;
    bool available, vf107;
    void *linked;
    uint16_t attribute;
    float x, y;
    int32_t level;
    int32_t notch;
    int16_t category;
    FootprintCache footprint;
    float rects[4 * 3];
};
FakeObject gObjects[kMaxObjects];
bool gInTable[kMaxObjects];
unsigned gObjectCount = 0;

void LogObjectCall(const FakeObject *o, unsigned slot)
{
    Ev(evObject);
    Ev(o->id);
    Ev(slot);
}

uint32_t __fastcall ObjAddRef(FakeObject *o, void *)
{
    LogObjectCall(o, 1);
    return uint32_t(++o->refs);
}
uint32_t __fastcall ObjRelease(FakeObject *o, void *)
{
    LogObjectCall(o, 2);
    return uint32_t(--o->refs);
}
uint32_t __fastcall ObjGetAttribute(FakeObject *o, void *, uint32_t index)
{
    LogObjectCall(o, 13);
    Ev(index);
    return index == 0x2a ? o->attribute : 0xffffu; // only 0x2a is asked for (the log shows any other)
}
uint32_t __fastcall ObjGetCategory(FakeObject *o, void *)
{
    LogObjectCall(o, 36);
    return 0xabcd0000u | uint16_t(o->category); // the high half is not the answer's
}
void *__fastcall ObjDefinitionKey(FakeObject *o, void *, uint32_t *out)
{
    LogObjectCall(o, 42);
    out[0] = Bits(o->x);
    out[1] = Bits(o->y);
    out[2] = uint32_t(o->level);
    return out;
}
uint32_t __fastcall ObjFacingNotch(FakeObject *o, void *)
{
    LogObjectCall(o, 43);
    return uint32_t(o->notch);
}
void *__fastcall ObjFootprint(FakeObject *o, void *, const uint32_t *position, const int32_t *notch)
{
    LogObjectCall(o, 65);
    for (int i = 0; i < 3; ++i) Ev(position[i]);
    Ev(uint32_t(*notch));
    return &o->footprint;
}
uint32_t __fastcall ObjLinked(FakeObject *o, void *)
{
    LogObjectCall(o, 71);
    return svcfx::P(o->linked);
}
uint32_t __fastcall ObjVf107(FakeObject *o, void *)
{
    LogObjectCall(o, 107);
    return 0x7f7f7f00u | uint32_t(o->vf107); // only al is the answer
}
uint32_t __fastcall ObjAvailable(FakeObject *o, void *)
{
    LogObjectCall(o, 188);
    return 0x5a5a5a00u | uint32_t(o->available);
}

template <unsigned Slot> void __fastcall ObjTrap(FakeObject *o, void *)
{
    std::fprintf(stderr, "world_db_rebuild: object %u slot %u called (not stood in)\n", o->id, Slot);
    std::abort();
}
template <unsigned... I> void FillTraps(void **vt, std::integer_sequence<unsigned, I...>)
{
    ((vt[I] = reinterpret_cast<void *>(&ObjTrap<I>)), ...);
}
void **ObjectVTable()
{
    static void *vt[kObjectSlots];
    static bool built = false;
    if (built) return vt;
    FillTraps(vt, std::make_integer_sequence<unsigned, kObjectSlots>{});
    vt[1] = reinterpret_cast<void *>(&ObjAddRef);
    vt[2] = reinterpret_cast<void *>(&ObjRelease);
    vt[13] = reinterpret_cast<void *>(&ObjGetAttribute);
    vt[36] = reinterpret_cast<void *>(&ObjGetCategory);
    vt[42] = reinterpret_cast<void *>(&ObjDefinitionKey);
    vt[43] = reinterpret_cast<void *>(&ObjFacingNotch);
    vt[65] = reinterpret_cast<void *>(&ObjFootprint);
    vt[71] = reinterpret_cast<void *>(&ObjLinked);
    vt[107] = reinterpret_cast<void *>(&ObjVf107);
    vt[188] = reinterpret_cast<void *>(&ObjAvailable);
    built = true;
    return vt;
}

// ---- the world face ----

void LogTile(uint32_t at)
{
    const auto *tile = reinterpret_cast<const int32_t *>(uintptr_t(at));
    Ev(evTile);
    for (int i = 0; i < 3; ++i) Ev(uint32_t(tile[i]));
}
void LogPoint(uint32_t at)
{
    const auto *point = reinterpret_cast<const uint32_t *>(uintptr_t(at));
    Ev(evPoint);
    for (int i = 0; i < 3; ++i) Ev(point[i]);
}
std::vector<int32_t> *ListOfTile(uint32_t at)
{
    const auto *tile = reinterpret_cast<const int32_t *>(uintptr_t(at));
    return ListAt(tile[0], tile[1], tile[2]);
}
std::vector<int32_t> *ListUnderPoint(uint32_t at)
{
    const auto *point = reinterpret_cast<const float *>(uintptr_t(at));
    int32_t level = 0;
    std::memcpy(&level, point + 2, 4);
    return ListAt(int32_t(std::floor(point[0])), int32_t(std::floor(point[1])), level);
}

uint32_t CountObjects(Obj *, uint32_t *a)
{
    LogTile(a[0]);
    const auto *list = ListOfTile(a[0]);
    return list ? uint32_t(list->size()) : 0;
}
uint32_t GetObjectAt(Obj *, uint32_t *a)
{
    LogTile(a[1]);
    const auto *list = ListOfTile(a[1]);
    const int32_t index = int32_t(a[0]);
    if (!list || index < 0 || index >= int32_t(list->size())) return 0;
    const int32_t value = (*list)[index];
    return uint32_t(value >= 0 ? value : a[2] & 0xff ? -value : 0);
}
uint32_t FindObject(Obj *, uint32_t *a)
{
    LogTile(a[1]);
    const auto *list = ListOfTile(a[1]);
    if (!list) return uint32_t(-1);
    for (size_t i = 0; i < list->size(); ++i) {
        int32_t value = (*list)[i];
        if (value < 0 && !(a[2] & 0xff)) continue;
        if ((value < 0 ? -value : value) == int32_t(a[0])) return uint32_t(i);
    }
    return uint32_t(-1);
}
uint32_t AddObjectAt(Obj *, uint32_t *a)
{
    LogPoint(a[1]);
    auto *list = ListUnderPoint(a[1]);
    if (list && list->size() < list->capacity()) list->push_back(int32_t(a[0]));
    return 0;
}
uint32_t RemoveObjectAt(Obj *, uint32_t *a)
{
    LogPoint(a[1]);
    auto *list = ListUnderPoint(a[1]);
    if (!list) return 0;
    for (auto it = list->begin(); it != list->end(); ++it)
        if (*it == int32_t(a[0])) {
            list->erase(it);
            break;
        }
    return 0;
}
uint32_t AddObjectRects(Obj *, uint32_t *a)
{
    Ev(evFootprint);
    for (unsigned i = 0; i < gObjectCount; ++i)
        if (a[1] == svcfx::P(&gObjects[i].footprint)) return Ev(gObjects[i].id), 0;
    Ev(svcfx::Norm(a[1]));
    return 0;
}
uint32_t FindInTable(Obj *, uint32_t *a)
{
    const int32_t id = int32_t(a[0]);
    if (id < 1 || id > int32_t(gObjectCount) || !gInTable[id - 1]) return 0;
    return svcfx::P(&gObjects[id - 1]);
}

// ---- building a seed ----

float Coord(std::mt19937 &rng, int32_t lo, int32_t hi)
{
    // Whole numbers half the time (a position on a tile's corner), anywhere a tile around the bounds otherwise.
    const int32_t whole = lo - 1 + int32_t(rng() % uint32_t(hi - lo + 3));
    return rng() % 2 ? float(whole) : float(whole) + float(rng() % 1000) / 1000.0f;
}

void BuildSeed(uint32_t seed)
{
    std::mt19937 rng(seed * 2654435761u + 17);
    gModel = {};
    gModel.minX = int32_t(rng() % 3) - 1;
    gModel.minY = int32_t(rng() % 3) - 1;
    gModel.maxX = gModel.minX + int32_t(rng() % 4);
    gModel.maxY = gModel.minY + int32_t(rng() % 4);
    gModel.minLevel = int32_t(rng() % 2);
    gModel.maxLevel = gModel.minLevel + int32_t(rng() % 3);
    gObjectCount = 1 + rng() % kMaxObjects;
    for (int32_t z = gModel.minLevel; z <= gModel.maxLevel; ++z)
        for (int32_t x = gModel.minX; x <= gModel.maxX; ++x)
            for (int32_t y = gModel.minY; y <= gModel.maxY; ++y) {
                std::vector<int32_t> &list = gModel.tiles[{x, y, z}];
                list.reserve(64);
                for (uint32_t n = rng() % 4; n; --n) {
                    const int32_t id = 1 + int32_t(rng() % (gObjectCount + 1)); // one past: never an object
                    list.push_back(rng() % 2 ? id : -id);
                }
            }
    for (unsigned i = 0; i < gObjectCount; ++i) {
        FakeObject &o = gObjects[i];
        o = {};
        o.vt = ObjectVTable();
        o.id = 300 + i;
        o.refs = 5;
        gInTable[i] = rng() % 6 != 0;
        o.available = rng() % 5 != 0;
        o.linked = rng() % 6 == 0 ? &F(kApp) : nullptr;
        o.attribute = uint16_t(rng() % 5 == 0 ? 0x2000 | rng() : rng() & ~0x2000u);
        o.vf107 = rng() % 2 != 0;
        o.x = Coord(rng, gModel.minX, gModel.maxX);
        o.y = Coord(rng, gModel.minY, gModel.maxY);
        o.level = rng() % 6 == 0 ? gModel.maxLevel + 1 : gModel.minLevel + int32_t(rng() % (gModel.maxLevel - gModel.minLevel + 1));
        o.notch = int32_t(rng() % 8);
        o.category = int16_t(rng() % 5);
        const unsigned rects = rng() % 4;
        for (unsigned r = 0; r < rects; ++r) {
            float *rect = o.rects + 4 * r;
            rect[0] = Coord(rng, gModel.minX, gModel.maxX);
            rect[1] = Coord(rng, gModel.minY, gModel.maxY);
            // Mostly non-empty; sometimes flat or inside out.
            rect[2] = rng() % 6 == 0 ? rect[0] - 0.5f : rect[0] + float(rng() % 3) + (rng() % 2 ? 0.0f : 0.5f);
            rect[3] = rng() % 6 == 0 ? rect[1] : rect[1] + float(1 + rng() % 2);
        }
        o.footprint.mBegin = o.rects;
        o.footprint.mEnd = o.rects + 4 * rects;
        o.footprint.mCapacity = o.footprint.mEnd;
        const bool emptyBox = rng() % 8 == 0;
        o.footprint.mMinX = float(gModel.minX) - float(rng() % 2);
        o.footprint.mMinY = float(gModel.minY) - float(rng() % 2);
        o.footprint.mMaxX = emptyBox ? o.footprint.mMinX : float(gModel.maxX + 1 + int32_t(rng() % 2)) - (rng() % 3 ? 0.0f : 2.5f);
        o.footprint.mMaxY = float(gModel.maxY + 1) - (rng() % 3 ? 0.0f : 2.5f);
    }
}

void BuildFakes()
{
    svcfx::ResetAll();
    Obj &world = F(kWorld);
    world.Set(81, 0, uint32_t(gModel.minX));
    world.Set(82, 0, uint32_t(gModel.minY));
    world.Set(83, 0, uint32_t(gModel.maxX));
    world.Set(84, 0, uint32_t(gModel.maxY));
    world.Set(88, 0, uint32_t(gModel.minLevel));
    world.Set(89, 0, uint32_t(gModel.maxLevel));
    world.Set(65, "x", 0, &CountObjects);
    world.Set(67, "dxd", 0, &GetObjectAt);
    world.Set(66, "dxd", 0, &FindObject);
    world.Set(22, "dx", 0, &AddObjectAt);
    world.Set(25, "dx", 0, &RemoveObjectAt);
    world.Set(23, "d", 0u);
    world.Set(21, "dxd", 0, &AddObjectRects);
    F(kApp).Set(26, 0, &F(kTable));
    F(kTable).Set(29, "d", 0, &FindInTable);
    *GameAddress<void *>(svcfx::kAppCell) = &F(kApp);
}

// The database by its primary face: the world face is 0x1c in (cWorldDB's cIWorldDB base, after cRZSystemService).
void *Database() { return reinterpret_cast<uint8_t *>(&F(kWorld)) - 0x1c; }

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

Blob RunSide(difftest::Context &ctx, int side, uint32_t seed)
{
    BuildSeed(seed);
    BuildFakes();
    svcfx::gEv.reserve(1 << 16);
    long long blocks = 0;
    {
        difftest::AllocationCounter counter;
        if (side == 0) ctx.Original<void(__cdecl *)(void *)>(0xd17090)(Database());
        else nTSWorld::cWorldDB::RebuildDerived(static_cast<nTSWorld::cWorldDB *>(Database()));
        counter.Stop();
        blocks = counter.Blocks();
    }
    Blob out = svcfx::gEv;
    out.push_back(0xb10c0000u | uint32_t(blocks));
    for (const auto &[key, list] : gModel.tiles) {
        out.push_back(uint32_t(list.size()));
        for (int32_t v : list) out.push_back(uint32_t(v));
    }
    for (unsigned i = 0; i < gObjectCount; ++i) out.push_back(uint32_t(gObjects[i].refs));
    for (unsigned f : {kWorld, kApp, kTable}) out.push_back(uint32_t(F(f).refs));
    return out;
}

} // namespace

DIFF_TEST(WorldDB_RebuildDerived, 0xd17090)
{
    static_assert(sizeof(FootprintCache) == 0x1c);
    svcfx::Globals globals;
    globals.SetWord(svcfx::kAppCell, 0);
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    // The database's world face is where the test puts it.
    ++ctx.cases;
    {
        alignas(nTSWorld::cWorldDB) static uint8_t probe[sizeof(nTSWorld::cWorldDB)];
        auto *db = reinterpret_cast<nTSWorld::cWorldDB *>(probe);
        if (reinterpret_cast<uint8_t *>(static_cast<nTSWorld::cIWorldDB *>(db)) != probe + 0x1c)
            ctx.Fail("cWorldDB's world face is not at +0x1c");
    }
    constexpr uint32_t kSeeds = 6000;
    unsigned failures = 0;
    for (uint32_t seed = 1; seed <= kSeeds && failures < 5; ++seed) {
        ++ctx.cases;
        const Blob original = RunSide(ctx, 0, seed);
        const Blob ours = RunSide(ctx, 1, seed);
        if (original == ours) continue;
        ++failures;
        size_t at = 0;
        while (at < original.size() && at < ours.size() && original[at] == ours[at]) ++at;
        char text[200];
        std::snprintf(text, sizeof(text), "seed %u: word %zu of %zu/%zu: original %#x, ours %#x", seed, at, original.size(),
                      ours.size(), at < original.size() ? original[at] : 0u, at < ours.size() ? ours[at] : 0u);
        ctx.Fail(text);
    }
}
