// Differential test for nTSWorld::cWorldOutsideSupport (lane 261207f, src/world/cWorldOutsideSupport.h).
//
// WorldOutsideSupport_Run: a support object from the original factory (0x81d980, game vtables 0xe05270 / 0xe0528c)
// against one from ours, each driven through its own vtables by the same random operations: Init, Shutdown, Rebuild,
// Clear, SetShownLevel, SetRoofsShown, the four tile queries and their position forms, the two point cursors,
// SetSurfacePositions, QueryInterface and the references; the steps of Rebuild (0x81e490, 0x81e540, 0x81d480,
// 0x81d830, 0x81d6d0) are also called directly. The world database, terrain, partition manager, globals, weather,
// object table, objects, the two height queries and the tile tests (stood in on both sides) are stand-ins whose answers depend on
// their arguments; every call goes into a running hash. Compared after every operation: the result, that hash, and the
// object's whole state (reference counts, the grid, the three vectors, the cursors and flags).
//
// Narrowings: queried tiles stay inside the grid's storage. InGrid (0x81dd20, 0x81dc60) lets x == size x and
// y == size y through (ORIGINAL-BUG in the source), so one-past tiles are asked, but only where the cell index is still
// inside: past the storage the original reads whatever the heap holds, which differs between the two objects.
// Preconditions no caller breaks: the surface cursor is only asked once the surface points exist; MarkOpenRoom only
// runs on a sized grid; the partition manager lists tiles and levels of the lot.
// The original leaves new surface points as its memory was (their type's constructor does nothing; 0x3b58f0 only moves
// the end when the capacity suffices), and ours starts them at zero: the vector's storage (large allocations, and what
// Shutdown leaves behind) is zeroed on both sides. The object itself is filled with 0xc5. Likewise the point
// 0x81d6d0 scatters from is not initialised until the tile pick first writes it (ours starts it at zero), so the
// stand-in zeroes it at the first pick of a scatter.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "gz/cIGZPropertySet.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZRandom.h"
#include "world/ObjectPlacementChecks.h"
#include "world/WorldHeights.h"
#include "world/WorldLotQueries.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldService.h"
#include "world/cWorldOutsideSupport.h"

#include <array>
#include <cmath>
#include <cstring>
#include <new>
#include <random>
#include <set>
#include <vector>

namespace outside_test {

using namespace nTSWorld;
using Log = std::vector<uint32_t>;

// x, y, then the level's bits.
const WorldPoint *AsPoint(const float *position) { return reinterpret_cast<const WorldPoint *>(position); }

std::mt19937 gRng;
uint32_t Draw(uint32_t n) { return uint32_t(gRng() % n); }
uint32_t P(const void *p) { return uint32_t(reinterpret_cast<uintptr_t>(p)); }
const void *V(const void *f) { return f; }

uint32_t gSeed;
uint32_t gTrace;
uint32_t gBasementCalls;
bool gFirstPick;
int32_t gWidth, gHeight, gTop, gBottom;

void Trace(uint32_t w) { gTrace = (gTrace ^ w) * 0x01000193u; }
uint32_t Mix(uint32_t a, uint32_t b, uint32_t c = 0, uint32_t d = 0, uint32_t e = 0)
{
    uint32_t h = gSeed * 0x9e3779b1u;
    for (uint32_t w : {a, b, c, d, e}) {
        h = (h ^ w) * 0x85ebca6bu;
        h ^= h >> 13;
    }
    return h;
}
uint32_t Bits(float f)
{
    uint32_t w;
    std::memcpy(&w, &f, 4);
    return w;
}
uint32_t TileHash(uint32_t what, const WorldTile *t)
{
    const uint32_t h = Mix(what, t->x, t->y, t->level, uint8_t(t->segments));
    Trace(what);
    Trace(h);
    return h;
}

// ---- heights: a few levels apart, or a few representable values apart ----
float Height(uint32_t h)
{
    float v = float(int((h >> 3) % 3) - 1);
    const uint32_t kind = (h >> 8) % 12;
    static const int kSteps[] = {1, 31, 32, 33};
    if (kind < 8)
        for (int i = kSteps[kind % 4]; i > 0; --i) v = std::nextafter(v, kind < 4 ? -100.0f : 100.0f);
    if (kind == 8) v += 0.001f;
    if (kind == 9) v += 0.0011f;
    return v;
}
// Mostly one value per column, so that the floor and the surface often agree.
float NearHeight(uint32_t column, uint32_t h)
{
    float v = float(int(column % 3) - 1);
    const uint32_t kind = h % 16;
    // Kinds 0 to 7: 1, 31, 32 or 33 floats below or above the column's value (nextafter is slow; the 24 values are made once).
    static const std::array<std::array<float, 8>, 3> kNear = [] {
        static const int kSteps[] = {1, 31, 32, 33};
        std::array<std::array<float, 8>, 3> table{};
        for (int c = 0; c < 3; ++c)
            for (int k = 0; k < 8; ++k) {
                float &value = table[c][k] = float(c - 1);
                for (int i = kSteps[k % 4]; i > 0; --i) value = std::nextafter(value, k < 4 ? -100.0f : 100.0f);
            }
        return table;
    }();
    if (kind < 8) v = kNear[column % 3][kind];
    if (kind == 8) v += 0.001f;
    if (kind == 9) v += 0.0011f;
    if (kind == 10) v = Height(h);
    return v;
}
double __cdecl Ground(const WorldPoint *p)
{
    const uint32_t h = Mix(1, Bits(p->x), Bits(p->y), p->level);
    Trace(h);
    return NearHeight(Mix(2, Bits(p->x), Bits(p->y), p->level), h);
}
double __cdecl Highest(float x, float y, uint32_t roofArg, bool *onRoof, int32_t *level, bool *sunken)
{
    const int32_t at = roofArg ? 0 : 1;
    const uint32_t h = Mix(3, Bits(x), Bits(y), roofArg);
    Trace(h);
    Trace(P(sunken));
    if (onRoof) *onRoof = (h & 3) == 0;
    if (level) *level = int32_t((h >> 2) % 5);
    // The column of the ground query for the same place: the level is not known here, so use level 0's.
    return NearHeight(Mix(2, Bits(x), Bits(y), 0), h >> (4 + at));
}

bool __cdecl TakesTerrain(const WorldTile *t) { return TileHash(0x2400, t) % 3 == 0; }
bool __cdecl Test7dff80(const WorldTile *t) { return TileHash(0xff80, t) % 4 == 0; }
bool __cdecl Test7e0430(const WorldTile *t) { return TileHash(0x0430, t) % 4 == 0; }
bool __cdecl Test7dee60(const WorldTile *t) { return TileHash(0xee60, t) % 3 == 0; }
// The three flags are bool (worldstructure::IsPositionSupported): only their low bytes are read.
bool __cdecl Test7e0800(const WorldPoint *p, bool a, bool b, bool c)
{
    const uint32_t h = Mix(4, Bits(p->x), Bits(p->y), p->level);
    Trace(h);
    Trace(uint32_t(a) + 3 * uint32_t(b) + 5 * uint32_t(c));
    return h % 3 == 0;
}
bool __cdecl BasementTile(SamplePoint *p)
{
    const uint32_t h = Mix(5, gBasementCalls++);
    if (gFirstPick) *p = {};
    gFirstPick = false;
    Trace(Bits(p->x));
    Trace(Bits(p->y));
    Trace(Bits(p->z));
    if (h % 3 == 0) return false; // the point is left as it was
    *p = {float(h >> 4 & 7), float(h >> 8 & 7), float(h >> 12 & 3)};
    return true;
}
bool __cdecl BasementShown(const WorldPoint *p)
{
    Trace(Bits(p->x));
    Trace(Bits(p->y));
    Trace(p->level);
    return Mix(6, Bits(p->x), Bits(p->y)) % 2 == 0;
}

// ---- fakes ----
struct Fake {
    const void *const *vt;
};
const void *gWorldVt[100], *gTerrainVt[12], *gRoomsVt[83], *gGlobalsVt[34], *gWeatherVt[32], *gTableVt[30],
    *gObjectVt[152];
Fake gWorld{gWorldVt}, gTerrain{gTerrainVt}, gRooms{gRoomsVt}, gGlobals{gGlobalsVt}, gWeather{gWeatherVt},
    gTable{gTableVt};
struct Object {
    const void *const *vt;
    uint32_t id;
} gObject{gObjectVt, 0};

void *__fastcall Terrain(Fake *, void *)
{
    Trace(35);
    return Mix(7, 35) % 5 ? &gTerrain : nullptr;
}
void *__fastcall Roofs(Fake *, void *)
{
    Trace(36);
    return nullptr;
}
void *__fastcall Partitions(Fake *, void *)
{
    Trace(39);
    return &gRooms;
}
bool __fastcall ByteTile(Fake *, void *, const WorldTile *t) { return TileHash(57, t) % 3 == 0; }
uint32_t __fastcall Awning(Fake *, void *, const WorldTile *t) { return TileHash(59, t) % 8 ? 0xffffffffu : 4u; }
int32_t __fastcall CountObjects(Fake *, void *, const WorldTile *t) { return int32_t(TileHash(65, t) % 4); }
int32_t __fastcall ObjectAt(Fake *, void *, int32_t i, const WorldTile *t, bool footprints)
{
    Trace(i);
    Trace(footprints);
    return int32_t(TileHash(67, t) % 97) + i;
}
bool __fastcall Inside(Fake *, void *, const WorldTile *t) { return TileHash(71, t) % 4 != 0; }
bool __fastcall InWorld(Fake *, void *, float x, float y)
{
    const uint32_t h = Mix(72, Bits(x), Bits(y));
    Trace(h);
    return h % 5 != 0;
}
float __fastcall MaxXF(Fake *, void *)
{
    Trace(77);
    return float(gWidth) + 0.5f;
}
float __fastcall MaxYF(Fake *, void *)
{
    Trace(78);
    return float(gHeight) + 0.5f;
}
int32_t __fastcall MinX(Fake *, void *) { return 0; }
int32_t __fastcall MinY(Fake *, void *) { return 0; }
int32_t __fastcall MaxX(Fake *, void *) { return gWidth - 1; }
int32_t __fastcall MaxY(Fake *, void *) { return gHeight - 1; }
int32_t __fastcall MinLevel(Fake *, void *)
{
    Trace(88);
    gFirstPick = true;
    return gBottom;
}
int32_t __fastcall MaxLevel(Fake *, void *)
{
    Trace(89);
    return gTop;
}

float __fastcall TerrainHeight(Fake *, void *, float x, float y)
{
    const uint32_t h = Mix(11, Bits(x), Bits(y));
    Trace(h);
    return NearHeight(Mix(2, Bits(x), Bits(y), 0), h);
}

using Tiles = std::vector<WorldTile, GZServiceAllocator<WorldTile>>;
using Rooms = std::set<uint16_t, std::less<uint16_t>, GZServiceAllocator<uint16_t>>;
void __fastcall RoomTiles(Fake *, void *, uint32_t room, Tiles *tiles, uint32_t kind)
{
    Trace(room);
    Trace(kind);
    const uint32_t count = Mix(76, room) % 5;
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t h = Mix(76, room, i + 1);
        tiles->push_back({int32_t(h % gWidth), int32_t((h >> 4) % gHeight), int32_t((h >> 8) % (gTop + 1)),
                          int8_t((h >> 12) % 16), {}});
    }
}
uint32_t RoomOf(uint32_t h) { return h % 3 == 0 ? 7u : h % 3 == 1 ? 0u : 0x30000u; }
uint32_t __fastcall RoomAtTile(Fake *, void *, const WorldTile *t, uint32_t kind, uint32_t flag)
{
    Trace(kind + 3 * flag);
    return RoomOf(TileHash(79, t));
}
uint32_t __fastcall RoomAtPosition(Fake *, void *, const WorldPoint *p, uint32_t kind, uint32_t flag)
{
    const uint32_t h = Mix(80, Bits(p->x), Bits(p->y), p->level);
    Trace(h);
    Trace(kind + 3 * flag);
    return RoomOf(h);
}
void __fastcall LevelRooms(Fake *, void *, int32_t level, uint32_t kind, Rooms *rooms)
{
    Trace(level);
    Trace(kind);
    const uint32_t count = Mix(82, level) % 4;
    for (uint32_t i = 0; i < count; ++i) rooms->insert(uint16_t(Mix(82, level, i + 1) % 50));
}

uint32_t gWeatherThere, gKind, gIntensity;
void *__fastcall WeatherInfo(Fake *, void *)
{
    Trace(33);
    return gWeatherThere ? &gWeather : nullptr;
}
void *__fastcall ObjectTable(Fake *, void *)
{
    Trace(26);
    return &gTable;
}
uint32_t __fastcall Intensity(Fake *, void *) { return gIntensity; }
uint32_t __fastcall Kind(Fake *, void *) { return gKind; }
void *__fastcall FindObject(Fake *, void *, int32_t id)
{
    Trace(id);
    gObject.id = uint32_t(id);
    return Mix(29, id) % 4 ? &gObject : nullptr;
}
uint32_t __fastcall ObjectAddRef(Object *o, void *)
{
    Trace(0xadd0 + o->id);
    return 2;
}
uint32_t __fastcall ObjectRelease(Object *o, void *)
{
    Trace(0xde10 + o->id);
    return 1;
}
bool __fastcall Cover150(Object *o, void *)
{
    Trace(150);
    return Mix(150, o->id) % 8 == 0;
}
bool __fastcall Cover151(Object *o, void *)
{
    Trace(151);
    return Mix(151, o->id) % 8 == 0;
}

void BuildTables()
{
    auto set = [](const void **vt, int slot, auto *f) { vt[slot] = reinterpret_cast<const void *>(f); };
    set(gWorldVt, 35, &Terrain);
    set(gWorldVt, 36, &Roofs);
    set(gWorldVt, 39, &Partitions);
    set(gWorldVt, 57, &ByteTile);
    set(gWorldVt, 59, &Awning);
    set(gWorldVt, 65, &CountObjects);
    set(gWorldVt, 67, &ObjectAt);
    set(gWorldVt, 71, &Inside);
    set(gWorldVt, 72, &InWorld);
    set(gWorldVt, 77, &MaxXF);
    set(gWorldVt, 78, &MaxYF);
    set(gWorldVt, 81, &MinX);
    set(gWorldVt, 82, &MinY);
    set(gWorldVt, 83, &MaxX);
    set(gWorldVt, 84, &MaxY);
    set(gWorldVt, 88, &MinLevel);
    set(gWorldVt, 89, &MaxLevel);
    set(gTerrainVt, 11, &TerrainHeight);
    set(gRoomsVt, 76, &RoomTiles);
    set(gRoomsVt, 79, &RoomAtTile);
    set(gRoomsVt, 80, &RoomAtPosition);
    set(gRoomsVt, 82, &LevelRooms);
    set(gGlobalsVt, 26, &ObjectTable);
    set(gGlobalsVt, 33, &WeatherInfo);
    set(gWeatherVt, 29, &Intensity);
    set(gWeatherVt, 31, &Kind);
    set(gTableVt, 29, &FindObject);
    set(gObjectVt, 1, &ObjectAddRef);
    set(gObjectVt, 2, &ObjectRelease);
    set(gObjectVt, 150, &Cover150);
    set(gObjectVt, 151, &Cover151);
}

void *__cdecl GameNew(size_t n)
{
    void *const p = ::operator new(n);
    std::memset(p, n < 0x1000 ? 0xc5 : 0, n);
    return p;
}
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }
// The original's seeding constructor (0x1b8bc8; its clock seed is fixed, as ours is by the seed control).
constexpr uint32_t kClockSeed = 0x5eed1234;
cRZRandom *__fastcall StandRandom(cRZRandom *self, void *, uint32_t seed)
{
    return self->ConstructAt(seed == 0xffffffffu ? kClockSeed : seed, 0);
}
uint32_t ClockSeed(int, uint32_t) { return kClockSeed; }

// ---- state ----
uint32_t Word(const uint8_t *at)
{
    uint32_t w;
    std::memcpy(&w, at, 4);
    return w;
}
const uint8_t *At(uint32_t address) { return reinterpret_cast<const uint8_t *>(uintptr_t(address)); }

void DumpVector(const uint8_t *object, uint32_t offset, Log &out)
{
    const uint32_t begin = Word(object + offset), end = Word(object + offset + 4);
    uint32_t h = 0x811c9dc5u, at = begin;
    for (; at + 4 <= end; at += 4) h = (h ^ Word(At(at))) * 0x01000193u;
    for (; at < end; ++at) h = (h ^ *At(at)) * 0x01000193u;
    out.push_back(end - begin);
    out.push_back(h);
}
void DumpState(const uint8_t *object, Log &out)
{
    for (uint32_t offset : {0x04, 0x10, 0x14, 0x18, 0x1c, 0x50, 0x54, 0x58}) out.push_back(Word(object + offset));
    out.push_back(object[0x5c]);
    DumpVector(object, 0x20, out);
    DumpVector(object, 0x2c, out);
    DumpVector(object, 0x38, out);
    DumpVector(object, 0x44, out);
    out.push_back(gTrace);
}

// ---- operations ----
template <class Fn> Fn Image(uint32_t rva) { return reinterpret_cast<Fn>(GameAddress<void>(rva)); }

// A tile the grid can be asked about without leaving its storage.
bool Askable(const uint8_t *object, const WorldTile &t)
{
    const int32_t sx = int32_t(Word(object + 0x14)), sy = int32_t(Word(object + 0x18));
    const int32_t sz = int32_t(Word(object + 0x1c));
    if (t.level < 0 || t.x > sx || t.y > sy || t.level >= sz) return true; // refused before the grid is read
    return (sx * t.level + t.x) * sy + t.y < sx * sy * sz;
}

void Step(int side, cIWorldOutsideSupport *face, uint8_t *object, Log &out)
{
    auto *const ours = reinterpret_cast<cWorldOutsideSupport *>(object);
    gWeatherThere = Draw(6);
    gKind = Draw(3);
    gIntensity = Draw(4);
    WorldTile tile{int32_t(Draw(gWidth + 2)), int32_t(Draw(gHeight + 2)), int32_t(Draw(gTop + 3)) - 1,
                   int8_t(1 << Draw(4)), {}};
    if (Draw(2)) tile.level = 0;
    if (!Askable(object, tile)) tile.x = tile.y = 0;
    const float position[3] = {float(Draw(gWidth * 4)) * 0.25f + 0.1f, float(Draw(gHeight * 4)) * 0.25f + 0.05f,
                               float(Draw(gTop + 1))};
    bool blocked = Draw(2) != 0;
    const bool sized = Word(object + 0x14) != 0;
    const bool surfaces = Word(object + 0x2c) != Word(object + 0x30);
    const uint32_t op = Draw(24);
    out.push_back(op);
    switch (op) {
    case 0: face->Rebuild(); break;
    case 1:
        if (Draw(3) == 0) face->Clear();
        else if (Draw(3) == 0) {
            out.push_back(face->Shutdown());
            const uint32_t begin = Word(object + 0x2c), capacity = Word(object + 0x34);
            if (begin) std::memset(reinterpret_cast<void *>(uintptr_t(begin)), 0, capacity - begin);
        } else out.push_back(face->Init());
        break;
    case 2: face->SetShownLevel(int32_t(Draw(6)) - 1); break;
    case 3: face->SetRoofsShown(Draw(2) != 0); break;
    case 4: out.push_back(face->IsOutside(&tile)); break;
    case 5:
        out.push_back(face->IsOpenFloor(&tile, Draw(4) ? &blocked : nullptr));
        out.push_back(blocked);
        break;
    case 6: out.push_back(face->IsSnowedOn(&tile)); break;
    case 7: case 8:
        if (Draw(2)) gKind = 1, gIntensity = 2, tile.level = 0;
        if (!Askable(object, tile)) tile.x = tile.y = 0;
        out.push_back(face->Snow(&tile));
        break;
    case 9: out.push_back(face->IsOutsideAt(AsPoint(position))); break;
    case 10:
        out.push_back(face->IsOpenFloorAt(AsPoint(position), &blocked));
        out.push_back(blocked);
        break;
    case 11: out.push_back(face->IsSnowedOnAt(AsPoint(position))); break;
    case 12: out.push_back(face->SnowAt(AsPoint(position))); break;
    case 13: case 14: {
        if (!surfaces) break;
        if (Draw(3) == 0) {
            const uint32_t next = 19998 + Draw(4);
            std::memcpy(object + 0x50, &next, 4);
        }
        SamplePoint point{1.0f, 2.0f, 3.0f};
        face->NextSurfacePoint(&point);
        out.insert(out.end(), {Bits(point.x), Bits(point.y), Bits(point.z)});
        break;
    }
    case 15: {
        if (Draw(3) == 0) {
            const uint32_t next = 998 + Draw(4);
            std::memcpy(object + 0x54, &next, 4);
        }
        SamplePoint point{1.0f, 2.0f, 3.0f};
        face->NextBasementPoint(&point);
        out.insert(out.end(), {Bits(point.x), Bits(point.y), Bits(point.z)});
        break;
    }
    case 16: {
        SamplePoints positions(Draw(4) ? Draw(50) : 20000);
        for (size_t i = 0; i < positions.size(); ++i)
            positions[i] = {float((i + Draw(3)) % 7), float(i % 5), float(i % 3)};
        face->SetSurfacePositions(&positions);
        break;
    }
    case 17:
        if (side) ours->SizeGrid();
        else Image<void(__fastcall *)(void *)>(0x81e490)(object);
        break;
    case 18: {
        const int32_t level = int32_t(Draw(gTop + 2));
        if (side) ours->MarkOpenRooms(level);
        else Image<void(__fastcall *)(void *, void *, int32_t)>(0x81e540)(object, nullptr, level);
        break;
    }
    case 19: {
        const uint32_t room = Draw(50);
        const int32_t level = int32_t(Draw(gTop + 1));
        if (!sized) break;
        if (side) ours->MarkOpenRoom(room, level);
        else Image<void(__fastcall *)(void *, void *, uint32_t, int32_t)>(0x81d480)(object, nullptr, room, level);
        break;
    }
    case 20:
        if (side) ours->FindSurfaceHeights();
        else Image<void(__fastcall *)(void *)>(0x81d830)(object);
        break;
    case 21:
        gBasementCalls = Draw(100);
        if (side) ours->ScatterBasementPoints();
        else Image<void(__fastcall *)(void *)>(0x81d6d0)(object);
        break;
    case 22: {
        static const uint32_t kIds[] = {cWorldOutsideSupport::kIID, 1, 0x1234};
        const uint32_t riid = kIds[Draw(3)];
        void *unknown = nullptr;
        face->QueryInterface(1, &unknown);
        for (void *from : {static_cast<void *>(face), unknown}) {
            void *got = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
            out.push_back(static_cast<cIGZUnknown *>(from)->QueryInterface(riid, &got));
            const bool answered = P(got) != 0x5e5e5e5e;
            out.push_back(answered ? P(got) - P(object) : 1);
            if (answered) out.push_back(static_cast<cIGZUnknown *>(got)->Release());
            out.push_back(static_cast<cIGZUnknown *>(from)->QueryInterface(riid, nullptr));
        }
        static_cast<cIGZUnknown *>(unknown)->Release();
        break;
    }
    default:
        out.push_back(face->AddRef());
        out.push_back(face->Release());
        break;
    }
}

} // namespace outside_test

DIFF_TEST(WorldOutsideSupport_Run, 0x81d980)
{
    // Also reached: 0x81d230, 0x81d350, 0x81d3f0, 0x81d410, 0x81d480, 0x81d6c0, 0x81d6d0, 0x81d830, 0x81d9f0,
    // 0x81dc30, 0x81dc60, 0x81dcf0, 0x81dd20, 0x81dd90, 0x81ddc0, 0x81de10, 0x81de40, 0x81dea0, 0x81df10, 0x81e0e0,
    // 0x81e110, 0x81e490, 0x81e540, 0x6b7da0.
    using namespace outside_test;
    svcfx::AllocatorScope allocator; // the room set and tile list
    BuildTables();
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::StandIn ground(0x7e4680, &worldheights::GroundHeightAt, &Ground);
    shape::StandIn highest(0x7e4ce0, &worldheights::HighestSurfaceAt, &Highest);
    shape::StandIn takesTerrain(0x7e2400, &worldheights::AnyCornerAboveGround, &TakesTerrain);
    shape::StandIn test0800(0x7e0800, &worldstructure::IsPositionSupported, &Test7e0800);
    shape::StandIn testff80(0x7dff80, &worldobjects::TileHasSkyExemptObject, &Test7dff80);
    shape::StandIn test0430(0x7e0430, &worldheights::IsLevelBelowDeckFoundation, &Test7e0430);
    shape::StandIn testee60(0x7dee60, &worldobjects::TileHasCoveringObject, &Test7dee60);
    shape::StandIn basementTile(0x7e3f70, &worldlot::RandomDeckPoint, &BasementTile);
    shape::StandIn basementShown(0x7e1da0, &ObjectPlacement::IsDeckFoundationInsideCurvedPool, &BasementShown);
    shape::CodePatch random(0x1b8bc8, reinterpret_cast<const void *>(&StandRandom));
    const auto savedClock = gRZRandomClockSeedOverride;
    gRZRandomClockSeedOverride = &ClockSeed;

    void **const cells[] = {GameAddress<void *>(0x10cc45c), reinterpret_cast<void **>(&ts2_rva_10cc45c),
                            GameAddress<void *>(0x10cc288), GameAddress<void *>(0x10cc288)}; // ours shares this one
    void *saved[4];
    for (int i = 0; i < 4; ++i) saved[i] = *cells[i];
    *cells[0] = *cells[1] = &gWorld;
    *cells[2] = *cells[3] = &gGlobals;

    for (uint32_t seed = 1; seed <= 400; ++seed) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            gRng.seed(seed);
            gSeed = seed;
            gTrace = 0;
            gBasementCalls = 0;
            gWidth = 1 + int32_t(Draw(4));
            gHeight = 1 + int32_t(Draw(4));
            gTop = int32_t(Draw(4));
            gBottom = Draw(2) ? -1 : 0;
            cIWorldOutsideSupport *const face = side
                ? cWorldOutsideSupportAdapters::Create()
                : Image<cIWorldOutsideSupport *(__cdecl *)()>(0x81d980)();
            uint8_t *const object = reinterpret_cast<uint8_t *>(face) - 8;
            Log &out = logs[side];
            DumpState(object, out);
            face->AddRef();
            if (Draw(2)) face->Rebuild();
            const uint32_t steps = 10 + Draw(30);
            for (uint32_t i = 0; i < steps; ++i) {
                Step(side, face, object, out);
                DumpState(object, out);
            }
            out.push_back(face->Release());
        }
        ++ctx.cases;
        if (logs[0] != logs[1]) {
            size_t at = 0;
            while (at < logs[0].size() && at < logs[1].size() && logs[0][at] == logs[1][at]) ++at;
            ctx.Fail("seed %u: logs differ at %zu (%zu / %zu words): %#x / %#x", seed, at, logs[0].size(),
                     logs[1].size(), at < logs[0].size() ? logs[0][at] : 0, at < logs[1].size() ? logs[1][at] : 0);
            break;
        }
    }
    for (int i = 0; i < 4; ++i) *cells[i] = saved[i];
    gRZRandomClockSeedOverride = savedClock;
}
