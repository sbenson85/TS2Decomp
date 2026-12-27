// Differential test of nTSSG::cTerrainGeometryData and its cSubset (lane 261207i, world-lot WL-4a;
// src/sg/cTerrainGeometryData.h).
//
// Each side has its own object: the original's 0x1e8 bytes from the image's operator new 0x824632 (zeroed) and its
// constructor 0x3b2000, ours with new. The layouts are the same, so both are read through our class; the virtual calls
// on the original object run the original's tables and non-virtual methods run at their RVAs.
//
// fakes (as cTerrain and the placement service answer them): the framework (slot 5, GetSystemService: the world
// database), the world database (slot 35, the terrain painter), the painter (slot 22 subdivisions, 36 / 37 the cliff
// triangle set and cleared), the terrain (slot 13 RedrawRegion), cTerrain's "triangle out of the water" 0x295d30 (a
// function of the triangle and a per-seed salt), the COM director (the geometry library's triangle sets, from its
// factory 0x196560), the allocator service (0x10c95d4) and cRZRandom's clock-seeded constructor.
//
// Random scripts over grids of 1-4 x 1-4 tiles (and an object never set up): Setup (again, other sizes), Clear,
// SetVertexHeight (-0, unchanged and cliff-steep heights), UpdateCliffs (cliff cosines drawn per seed), UpdateCollision
// (rebuild and refit), the collision flag, base and layer subsets by name and by number, the triangle marks, height and
// normal queries, grid, bound and vertex getters, QueryInterface through all faces, and each helper directly. Every
// member is dumped every few steps and at the end, with the fakes' reference counts and the blocks left allocated.
//
// Narrowings: width and height are at least 1; tiles, triangles, vertices and subset numbers are in range (the original
// checks none of them); height and normal queries are inside the grid; SetBaseSubset is called directly only on a
// triangle with no base subset and AddLayerSubset only for a layer it has not got (as their callers do); the
// original's memory is zeroed first (its constructor leaves the tables, rectangles and bound unset; ours zeroes them);
// the generator (seeded from the clock, never drawn from) and the 12 bytes after it are not compared; Setup is
// followed by UpdateCollision before anything reads the bound.
//
// RVAs reached: 0x3b2000, 0x3b2400, 0x3b2650, 0x3b22c0, 0x3b2630, 0x3b4330, 0x3b3140, 0x3b4000, 0x3b34a0, 0x3b3d40,
// 0x3b33e0, 0x3b3290, 0x3b33c0, 0x3b3850, 0x3b4e70, 0x3b5080, 0x3b58c0, 0x3b3420, 0x3b3470, 0x3b3fe0, 0x3b3ff0,
// 0x3b40c0, 0x3b5710, 0x3b53d0, 0x3b3cf0, 0x3b35e0, 0x3b5580, 0x3b31d0, 0x3b3200, 0x3b5030, 0x3b53e0, 0x3b4da0,
// 0x3b2680, 0x3b55f0, 0x3b26b0, 0x3b2970, 0x3b29c0, 0x3b4c30, 0x3b4c80, 0x3b2a20, 0x3b4d60, 0x3b37e0, 0x3b2fa0,
// 0x3b3610, 0x3b3110, 0x3b5360, 0x3b2a80, 0x3b2b00, 0x3b4900, 0x3b4a00, 0x3b3d00, 0x3b2cc0, 0x3b2ce0, 0x3b57c0.
#include "code_patch.h"
#include "difftest.h"
#include "sgfx.h"

#include "compgeom/TriangleSet.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZRandom.h"
#include "rz/cRZString.h"
#include "sg/cGeometryDataContainerClass.h"
#include "sg/cTerrain.h"
#include "sg/cTerrainGeometryData.h"

#include <limits>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

using drawfx::P;
using nGZCompGeom::cITriangleSetShape;
using nGZCompGeom::cTriangleSetData;
using Data = nTSSG::cTerrainGeometryData;
using Coord = Data::TriangleCoord;
using Rect = Data::Rect;
using Vec3 = nGZCompGeom::Vec3;

difftest::Context *gCtx;
bool gOriginal;
Data *gData;
uint32_t gDrySalt;

uint32_t Bits(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}
void Push(drawfx::Call &&c)
{
    difftest::NotCounted quiet;
    drawfx::gLog.push_back(std::move(c));
}
void Note(const char *what, std::initializer_list<uint32_t> words) { drawfx::Note(what, words); }

// ---- the triangle sets a side made, and the director that makes them ----
std::vector<cITriangleSetShape *> gMeshes;

struct FakeCom {
    virtual uint32_t QueryInterface(uint32_t, void **) { return 0; }
    virtual uint32_t AddRef() { return 1; }
    virtual uint32_t Release() { return 1; }
    virtual uint32_t GetClassObject(uint32_t classId, uint32_t iid, void **out)
    {
        Note("COM", {classId, iid});
        cIGZUnknown *u = gCtx->Original<cIGZUnknown *(__cdecl *)()>(0x196560)();
        const bool ok = u->QueryInterface(iid, out);
        auto *mesh = static_cast<cITriangleSetShape *>(*out);
        mesh->AddRef(); // the test's own, so a released mesh can still be read
        difftest::NotCounted quiet;
        gMeshes.push_back(mesh);
        return ok;
    }
};
FakeCom gCom;
void *__cdecl StandDirector() { return &gCom; }

uint32_t MeshIndex(const void *mesh)
{
    if (!mesh) return 0xfffffffeu;
    for (size_t i = 0; i < gMeshes.size(); ++i)
        if (gMeshes[i] == mesh) return uint32_t(i);
    return 0xffffu;
}

void NoteMesh(cITriangleSetShape *mesh)
{
    drawfx::Call c;
    c.note = "mesh";
    c.words.push_back(MeshIndex(mesh));
    if (mesh) {
        const cTriangleSetData *data = mesh->GetTriangleSet();
        c.words.push_back(uint32_t(data->mVertexEnd - data->mVertexBegin));
        c.words.push_back(uint32_t(data->mIndexEnd - data->mIndexBegin));
        for (const auto *v = data->mVertexBegin; v != data->mVertexEnd; ++v)
            c.words.insert(c.words.end(), {Bits(v->x), Bits(v->y), Bits(v->z)});
        for (const uint16_t *i = data->mIndexBegin; i != data->mIndexEnd; ++i) c.words.push_back(*i);
        nGZCompGeom::BoundBox box;
        const nGZCompGeom::BoundBox *b = As<nGZCompGeom::cIBound>(mesh)->GetBoundBox(&box);
        c.words.insert(c.words.end(), {Bits(b->min.x), Bits(b->min.y), Bits(b->min.z), Bits(b->max.x), Bits(b->max.y),
                                       Bits(b->max.z)});
    }
    Push(std::move(c));
}

// ---- the allocator service (the triangle sets' vectors and the refit set) ----
uint32_t __fastcall ServiceNop(void *, void *) { return 0; }
void *__fastcall ServiceAlloc(void *, void *, uint32_t n) { return std::malloc(n ? n : 1); }
void __fastcall ServiceFree(void *, void *, void *p) { std::free(p); }
void *gServiceVTable[5] = {reinterpret_cast<void *>(&ServiceNop), reinterpret_cast<void *>(&ServiceNop),
                           reinterpret_cast<void *>(&ServiceNop), reinterpret_cast<void *>(&ServiceAlloc),
                           reinterpret_cast<void *>(&ServiceFree)};
void *gServiceObject = gServiceVTable;

struct ServiceScope {
    void **cache = gCtx->image.At<void *>(0x10c95d4);
    int32_t *guard = gCtx->image.At<int32_t>(0x10c95d8);
    void *savedCache = *cache;
    int32_t savedGuard = *guard;
    ServiceScope()
    {
        *cache = &gServiceObject;
        *guard = INT32_MIN;
    }
    ~ServiceScope()
    {
        *cache = savedCache;
        *guard = savedGuard;
    }
};

// ---- the terrain, the world database and its terrain painter ----
#define TGD_BAD(who, n) \
    virtual uint32_t Bad##n() { drawfx::Note(who " bad slot", n); return 0; }
#define TGD_UNKNOWN(who)                                                                                      \
    virtual uint32_t QueryInterface(uint32_t, void **) { drawfx::Note(who " query", 0); return 0; }          \
    virtual uint32_t AddRef() { drawfx::Note(who " addref", uint32_t(++refs)); return uint32_t(refs); }      \
    virtual uint32_t Release() { drawfx::Note(who " release", uint32_t(--refs)); return uint32_t(refs); }

struct FakeTerrain {
    TGD_UNKNOWN("terrain")
    TGD_BAD("terrain", 3) TGD_BAD("terrain", 4) TGD_BAD("terrain", 5) TGD_BAD("terrain", 6) TGD_BAD("terrain", 7)
    TGD_BAD("terrain", 8) TGD_BAD("terrain", 9) TGD_BAD("terrain", 10) TGD_BAD("terrain", 11) TGD_BAD("terrain", 12)
    virtual void RedrawRegion(const int32_t *tiles, const int32_t *texels) // 13
    {
        Note("RedrawRegion", {uint32_t(tiles[0]), uint32_t(tiles[1]), uint32_t(tiles[2]), uint32_t(tiles[3]),
                              uint32_t(texels[0]), uint32_t(texels[1]), uint32_t(texels[2]), uint32_t(texels[3])});
    }
    int32_t refs;
};

struct FakePainter {
    TGD_UNKNOWN("painter")
    TGD_BAD("painter", 3) TGD_BAD("painter", 4) TGD_BAD("painter", 5) TGD_BAD("painter", 6) TGD_BAD("painter", 7)
    TGD_BAD("painter", 8) TGD_BAD("painter", 9) TGD_BAD("painter", 10) TGD_BAD("painter", 11)
    TGD_BAD("painter", 12) TGD_BAD("painter", 13) TGD_BAD("painter", 14) TGD_BAD("painter", 15)
    TGD_BAD("painter", 16) TGD_BAD("painter", 17) TGD_BAD("painter", 18) TGD_BAD("painter", 19)
    TGD_BAD("painter", 20) TGD_BAD("painter", 21)
    virtual uint32_t GetSubdivisions() { Note("GetSubdivisions", {subdivisions}); return subdivisions; } // 22
    TGD_BAD("painter", 23) TGD_BAD("painter", 24) TGD_BAD("painter", 25) TGD_BAD("painter", 26)
    TGD_BAD("painter", 27) TGD_BAD("painter", 28) TGD_BAD("painter", 29) TGD_BAD("painter", 30)
    TGD_BAD("painter", 31) TGD_BAD("painter", 32) TGD_BAD("painter", 33) TGD_BAD("painter", 34)
    TGD_BAD("painter", 35)
    virtual void SetCliffTriangle(const Coord *c, const float *plane) // 36
    {
        Note("SetCliffTriangle",
             {c->x, c->y, c->k, Bits(plane[0]), Bits(plane[1]), Bits(plane[2]), Bits(plane[3])});
    }
    virtual void ClearCliffTriangle(const Coord *c) { Note("ClearCliffTriangle", {c->x, c->y, c->k}); } // 37
    int32_t refs;
    uint32_t subdivisions;
};

FakeTerrain gTerrains[2];
FakePainter gPainter;

struct FakeWorld {
    TGD_UNKNOWN("world")
    TGD_BAD("world", 3) TGD_BAD("world", 4) TGD_BAD("world", 5) TGD_BAD("world", 6) TGD_BAD("world", 7)
    TGD_BAD("world", 8) TGD_BAD("world", 9) TGD_BAD("world", 10) TGD_BAD("world", 11) TGD_BAD("world", 12)
    TGD_BAD("world", 13) TGD_BAD("world", 14) TGD_BAD("world", 15) TGD_BAD("world", 16) TGD_BAD("world", 17)
    TGD_BAD("world", 18) TGD_BAD("world", 19) TGD_BAD("world", 20) TGD_BAD("world", 21) TGD_BAD("world", 22)
    TGD_BAD("world", 23) TGD_BAD("world", 24) TGD_BAD("world", 25) TGD_BAD("world", 26) TGD_BAD("world", 27)
    TGD_BAD("world", 28) TGD_BAD("world", 29) TGD_BAD("world", 30) TGD_BAD("world", 31) TGD_BAD("world", 32)
    TGD_BAD("world", 33) TGD_BAD("world", 34)
    virtual void *GetTerrainPainter() { Note("GetTerrainPainter", {0}); return &gPainter; } // 35
    int32_t refs;
};
FakeWorld gWorld;

struct FakeFramework {
    virtual uint32_t QueryInterface(uint32_t, void **) { return 0; } // 0
    virtual uint32_t AddRef() { return 1; }
    virtual uint32_t Release() { return 1; }
    TGD_BAD("framework", 3) TGD_BAD("framework", 4)
    virtual uint32_t GetSystemService(uint32_t service, uint32_t iid, void **out) // 5
    {
        Note("GetSystemService", {service, iid});
        gWorld.AddRef();
        *out = &gWorld;
        return 1;
    }
};
FakeFramework gFramework;
void *__cdecl StandFramework() { return &gFramework; }

#undef TGD_BAD
#undef TGD_UNKNOWN

uint32_t RefId(const void *p)
{
    for (uint32_t i = 0; i < 2; ++i)
        if (p == &gTerrains[i]) return 10 + i;
    if (p == &gPainter) return 20;
    if (p == &gWorld) return 21;
    return p ? 0xffffu : 0;
}

// 0x295d30 (cTerrain, __thiscall, ret 0xc).
uint32_t __fastcall StandIsDry(void *terrain, void *, uint32_t x, uint32_t y, uint32_t k)
{
    Note("is dry", {RefId(terrain), x, y, k});
    return (x * 7 + y * 3 + k + gDrySalt) % 4 != 0;
}

cRZRandom *__fastcall StandRandom(cRZRandom *self, void *, uint32_t seed)
{
    Note("generator", {seed});
    self->mIntegerSeed = 0x2468ace0;
    self->mRealSeed = 0x2468ace0;
    self->mUnknown = 0;
    return self;
}
cRZRandom *__fastcall StandRandomAt(cRZRandom *self, void *, uint32_t seed, uint32_t)
{
    return StandRandom(self, nullptr, seed);
}

// ---- calls on the side's object ----
template <class R, class... A> R Call(uint32_t rva, R (Data::*ours)(A...), std::type_identity_t<A>... args)
{
    if (gOriginal) return gCtx->Original<R(__thiscall *)(Data *, A...)>(rva)(gData, args...);
    return (gData->*ours)(args...);
}

void Dump(bool setUp)
{
    Data *const d = gData;
    Note("flags", {d->mSubsetsChanged[0], d->mSubsetsChanged[1], d->mSubsetsChanged[2], d->mCollisionEnabled,
                   d->mCliffsDirty, d->RefCount()});
    Note("refs", {MeshIndex(d->mShape), RefId(d->mService), RefId(d->mPainter), RefId(d->mTerrain)});
    if (setUp) {
        Note("sizes", {d->mWidth, d->mHeight, Bits(d->mScale), uint32_t(d->mStride), d->mPaintSubdivisions,
                       d->mPaintHalf, d->mSkipPaint, d->mRebuildCollision, uint32_t(d->mBounds.xmin),
                       uint32_t(d->mBounds.ymin), uint32_t(d->mBounds.xmax), uint32_t(d->mBounds.ymax),
                       uint32_t(d->mVertexRect.xmin), uint32_t(d->mVertexRect.ymin), uint32_t(d->mVertexRect.xmax),
                       uint32_t(d->mVertexRect.ymax)});
        Note("dirty rect", {uint32_t(d->mDirtyRect.xmin), uint32_t(d->mDirtyRect.ymin),
                            uint32_t(d->mDirtyRect.xmax), uint32_t(d->mDirtyRect.ymax)});
        Note("bound", {Bits(d->mBound.min.x), Bits(d->mBound.min.y), Bits(d->mBound.min.z), Bits(d->mBound.max.x),
                       Bits(d->mBound.max.y), Bits(d->mBound.max.z)});
        drawfx::Call c;
        c.note = "tables";
        for (int32_t v : d->mCornerTable) c.words.push_back(uint32_t(v));
        for (float v : d->mCornerX) c.words.push_back(Bits(v));
        for (float v : d->mCornerY) c.words.push_back(Bits(v));
        Push(std::move(c));
    }
    {
        drawfx::Call c;
        c.note = "grid";
        c.words = {uint32_t(d->mPositions.size()), uint32_t(d->mNormals.size()), uint32_t(d->mTexCoords.size()),
                   uint32_t(d->mTriangleNormals.size()), uint32_t(d->mTriangleFlags.size()),
                   uint32_t(d->mTriangleSubset.size())};
        for (const Vec3 &v : d->mPositions) c.words.insert(c.words.end(), {Bits(v.x), Bits(v.y), Bits(v.z)});
        for (const Vec3 &v : d->mNormals) c.words.insert(c.words.end(), {Bits(v.x), Bits(v.y), Bits(v.z)});
        for (const auto &t : d->mTexCoords) c.words.insert(c.words.end(), {Bits(t.x), Bits(t.y)});
        for (const Vec3 &v : d->mTriangleNormals) c.words.insert(c.words.end(), {Bits(v.x), Bits(v.y), Bits(v.z)});
        for (uint8_t f : d->mTriangleFlags) c.words.push_back(f);
        for (uint16_t s : d->mTriangleSubset) c.words.push_back(s);
        Push(std::move(c));
    }
    for (int32_t kind = 0; kind < Data::kKinds; ++kind) {
        for (Data::cSubset *s : d->mSubsets[kind]) {
            drawfx::Call c;
            c.note = "subset";
            c.words = {uint32_t(kind), s->RefCount(), uint32_t(s->mTriangles.size())};
            for (uint32_t t : s->mTriangles) c.words.push_back(t);
            c.words.push_back(uint32_t(s->mIndices.size()));
            c.words.push_back(uint32_t(s->mVertices.size()));
            c.text = s->mName.Text();
            Push(std::move(c));
        }
        drawfx::Call c;
        c.note = "subset index";
        c.words = {uint32_t(d->mSubsets[kind].size()), uint32_t(d->mSubsetIndex[kind].size())};
        for (const auto &entry : d->mSubsetIndex[kind]) {
            c.words.push_back(entry.second);
            c.text += entry.first;
            c.text += '\x1f';
        }
        Push(std::move(c));
    }
    {
        drawfx::Call c;
        c.note = "layers and refit";
        c.words.push_back(uint32_t(d->mLayerSubsets.size()));
        for (const auto &e : d->mLayerSubsets) c.words.insert(c.words.end(), {e.first, e.second});
        c.words.push_back(uint32_t(d->mChangedTriangles.size()));
        for (uint32_t t : d->mChangedTriangles) c.words.push_back(t);
        Push(std::move(c));
    }
    NoteMesh(d->mShape);
}

const char *const kNames[] = {"grass", "GRASS", "Dirt", "sand", "", "a_terrain_paint_name_past_sixteen"};
constexpr unsigned kNameCount = sizeof(kNames) / sizeof(kNames[0]);
constexpr uint32_t kMaxTiles = 4;

float Height(std::mt19937 &rng)
{
    switch (rng() % 10) {
    case 0: return -0.0f;
    case 1: return 0.0f;
    case 2: return float(int(rng() % 9) - 4); // steep
    default: return float(int(rng() % 31) - 15) / 20.0f;
    }
}

// A coordinate along an axis of n tiles: inside, on a tile line or near it.
float Inside(std::mt19937 &rng, uint32_t n)
{
    const float whole = float(rng() % n);
    switch (rng() % 4) {
    case 0: return whole;
    case 1: return whole + 0.5f;
    default: return whole + float(rng() % 1000) / 1001.0f;
    }
}
float Anywhere(std::mt19937 &rng, uint32_t n)
{
    switch (rng() % 4) {
    case 0: return float(int(rng() % (n + 5)) - 2);
    case 1: return float(int(rng() % (n + 5)) - 2) - 0.001f;
    default: return float(int(rng() % ((n + 4) * 100)) - 200) / 100.0f;
    }
}

void Setup(std::mt19937 &rng)
{
    const uint32_t w = 1 + rng() % kMaxTiles, h = 1 + rng() % kMaxTiles;
    FakeTerrain *const terrain = &gTerrains[rng() % 2];
    gPainter.subdivisions = 1 + rng() % 5;
    Note("setup", {w, h, RefId(terrain)});
    Call(0x3b3850, &Data::Setup, reinterpret_cast<cIGZUnknown *>(terrain), w, h);
    Call(0x3b5710, &Data::UpdateCollision);
}

void QueryFaces(std::mt19937 &rng)
{
    const uint32_t iids[] = {0, 1, cITSEffectMap::kIid, 0x12345678};
    const uint32_t iid = iids[rng() % 4];
    void *out = nullptr;
    void **const where = rng() % 6 ? &out : nullptr;
    // Through any of the three faces: the other two's slot 0 are the adjustors 0x3b436f (+8) and 0x3b4377 (+0xc).
    const unsigned face = rng() % 3;
    const bool r = face == 0   ? gData->QueryInterface(iid, where)
                   : face == 1 ? static_cast<cITSEffectMap *>(gData)->QueryInterface(iid, where)
                               : static_cast<nTSSG::cITerrainData *>(gData)->QueryInterface(iid, where);
    Note("query", {iid, uint32_t(r), out ? uint32_t(reinterpret_cast<uint8_t *>(out) - reinterpret_cast<uint8_t *>(gData))
                                         : 0xffffffffu});
    if (out) Note("query release", {static_cast<cITSEffectMap *>(gData)->Release()});
}

void Operate(unsigned op, std::mt19937 &rng)
{
    Data *const d = gData;
    const uint32_t w = d->mWidth, h = d->mHeight;
    const Coord coord{rng() % w, rng() % h, rng() % 4};
    const uint32_t triangle = d->TriangleNumber(coord);
    const uint32_t vertex = rng() % uint32_t(d->mPositions.size());
    const int32_t kind = int32_t(rng() % 2);
    const char *const name = kNames[rng() % kNameCount];
    switch (op) {
    case 0:
    case 1:
    case 2:
    case 3: {
        const uint32_t x = rng() % (w + 1), y = rng() % (h + 1);
        float z = Height(rng);
        if (rng() % 8 == 0) z = d->mPositions[d->mStride * x + 2 * y].z;
        Note("set height", {x, y, Bits(z)});
        Note("moved", {uint32_t(Call(0x3b5080, &Data::SetVertexHeight, x, y, z))});
        break;
    }
    case 4: Call(0x3b40c0, &Data::UpdateCliffs); break;
    case 5: Call(0x3b5710, &Data::UpdateCollision); break;
    case 6: Call(0x3b53d0, &Data::SetCollisionEnabled, rng() % 3 != 0); break;
    case 7: Call(0x3b5030, &Data::SetBaseSubsetByName, &coord, name); break;
    case 8: {
        std::vector<cRZString> names;
        for (unsigned i = rng() % 4; i; --i) names.emplace_back(kNames[rng() % kNameCount]);
        Call(0x3b53e0, &Data::SetLayerSubsetsByNames, &coord, &names);
        break;
    }
    case 9: Call(0x3b4da0, &Data::ClearTriangleSubsets, &coord); break;
    case 10: {
        std::vector<uint16_t> out;
        out.reserve(64);
        out.push_back(7);
        Call(0x3b3200, &Data::GetLayerSubsets, &coord, &out);
        drawfx::Call c;
        c.note = "layers of";
        for (uint16_t s : out) c.words.push_back(s);
        Push(std::move(c));
        Note("base of", {Call(0x3b31d0, &Data::GetBaseSubset, &coord)});
        break;
    }
    case 11:
        Call(0x3b3cf0, &Data::ClearSubsetsChanged, int32_t(rng() % 3));
        if (rng() % 2)
            Call(0x3b35e0, &Data::MarkTriangle, &coord);
        else
            Call(0x3b5580, &Data::UnmarkTriangle, &coord);
        break;
    case 12: {
        cITSEffectMap *const map = d;
        float b[4];
        map->GetBounds(&b[0], &b[1], &b[2], &b[3]);
        Note("bounds", {Bits(b[0]), Bits(b[1]), Bits(b[2]), Bits(b[3])});
        for (int i = 0; i < 8; ++i) {
            const float x = Anywhere(rng, w), y = Anywhere(rng, h);
            Note("contains", {Bits(x), Bits(y), uint32_t(map->Contains(x, y))});
        }
        for (int i = 0; i < 8; ++i) {
            const float x = Inside(rng, w), y = Inside(rng, h);
            fx::Vector3 n{};
            fx::Vector3 *const r = map->GetNormal(&n, x, y);
            Note("at", {Bits(x), Bits(y), Bits(map->GetHeight(x, y)), Bits(n.x), Bits(n.y), Bits(n.z),
                        uint32_t(r == &n)});
        }
        Note("scale", {Bits(map->GetScale())});
        break;
    }
    case 13: {
        nTSSG::cITerrainData *const terrain = d;
        const float *vertices = nullptr, *normals = nullptr, *texcoords = nullptr;
        int32_t column = 0, row = 0;
        const bool skip = rng() % 4 == 0;
        terrain->GetGrid(skip ? nullptr : &vertices, skip ? nullptr : &normals, skip ? nullptr : &texcoords, &column,
                         &row);
        Note("grid", {uint32_t(vertices == &d->mPositions[0].x),
                      uint32_t(normals == &d->mNormals[0].x),
                      uint32_t(texcoords == &d->mTexCoords[0].x), uint32_t(column), uint32_t(row)});
        const uint32_t x0 = rng() % (w + 1), y0 = rng() % (h + 1);
        const int32_t cells[4] = {int32_t(x0), int32_t(y0), int32_t(x0 + rng() % (w + 1 - x0)),
                                  int32_t(y0 + rng() % (h + 1 - y0))};
        nGZCompGeom::BoundBox box{};
        terrain->GetCellsBound(cells, &box);
        Note("cells bound", {Bits(box.min.x), Bits(box.min.y), Bits(box.min.z), Bits(box.max.x), Bits(box.max.y),
                             Bits(box.max.z)});
        terrain->GetBound(&box);
        Note("whole bound", {Bits(box.min.z), Bits(box.max.z), Bits(box.max.x)});
        break;
    }
    case 14: {
        {
            // Normals exactly at the tunables (either sign): a corner at the start angle is not a cliff, one at the
            // steepest weighs the full 255 rather than the factor's rounding of it.
            const float at[3] = {*gCtx->image.At<float>(0x10da178), *gCtx->image.At<float>(0x10da174), 1.0f};
            float saved[3];
            for (int c = 0; c < 3; ++c) {
                float &z = d->mNormals[d->CornerIndex(&coord, c)].z;
                saved[c] = z;
                z = (rng() % 2 ? -1.0f : 1.0f) * at[rng() % 3];
            }
            float plane[4] = {};
            Call(0x3b2ce0, &Data::CliffPlane, &coord, plane);
            Note("plane at the tunables", {Bits(plane[0]), Bits(plane[1]), Bits(plane[2]), Bits(plane[3])});
            for (int c = 2; c >= 0; --c) d->mNormals[d->CornerIndex(&coord, c)].z = saved[c];
        }
        {
            // A flat box of zeros of both signs and NaNs: which value GetCellsBound keeps.
            auto zero = [&rng] { return rng() % 2 ? -0.0f : 0.0f; };
            std::vector<float> saved;
            for (Vec3 &p : d->mPositions) {
                saved.push_back(p.z);
                p.z = rng() % 8 ? zero() : std::numeric_limits<float>::quiet_NaN(); // NaN never replaces a bound
            }
            const nGZCompGeom::BoundBox bound = d->mBound;
            d->mBound.min.z = zero();
            d->mBound.max.z = zero();
            const int32_t cells[4] = {0, 0, int32_t(rng() % w), int32_t(rng() % h)};
            nGZCompGeom::BoundBox box{};
            static_cast<nTSSG::cITerrainData *>(d)->GetCellsBound(cells, &box);
            Note("zero box", {Bits(box.min.z), Bits(box.max.z)});
            d->mBound = bound;
            for (size_t i = 0; i < saved.size(); ++i) d->mPositions[i].z = saved[i];
        }
        Data::Vertex v{};
        Call(0x3b3420, &Data::GetVertex, vertex, &v);
        Vec3 p{};
        Call(0x3b3470, &Data::GetPosition, vertex, &p);
        Note("vertex", {Bits(v.position.z), Bits(v.normal.x), Bits(v.normal.z), Bits(v.texCoord.x),
                        Bits(v.texCoord.y), Bits(p.x), Bits(p.y), Bits(p.z),
                        Bits(Call(0x3b58c0, &Data::GetVertexHeight, int32_t(vertex))),
                        Call(0x3b3fe0, &Data::GetWidth), Call(0x3b3ff0, &Data::GetHeightInTiles)});
        break;
    }
    case 15: QueryFaces(rng); break;
    case 16: // the subset helpers
        switch (rng() % 8) {
        case 0: Note("found", {Call(0x3b55f0, &Data::FindOrAddSubset, kind, name)}); break;
        case 1: Call(0x3b26b0, &Data::AddSubset, kind, name); break;
        default: {
            if (d->mSubsets[kind].empty()) break;
            const uint16_t s = uint16_t(rng() % d->mSubsets[kind].size());
            if (kind == 0) {
                const uint16_t current = d->mTriangleSubset[triangle];
                if (current == Data::kNoSubset)
                    Call(0x3b2970, &Data::SetBaseSubset, s, &coord);
                else
                    Call(0x3b4c30, &Data::RemoveBaseSubset, current, &coord);
            } else {
                bool has = false;
                const auto range = d->mLayerSubsets.equal_range(triangle);
                for (auto it = range.first; it != range.second; ++it) has = has || it->second == s;
                if (!has && rng() % 2)
                    Call(0x3b29c0, &Data::AddLayerSubset, s, &coord);
                else
                    Call(0x3b4c80, &Data::RemoveLayerSubset, s, &coord);
            }
            break;
        }
        }
        break;
    case 17: { // a subset's triangle list
        if (d->mSubsets[kind].empty()) break;
        Data::cSubset *const subset = d->mSubsets[kind][rng() % d->mSubsets[kind].size()];
        if (rng() % 2) {
            Call(0x3b2a20, &Data::AddTriangleToSubset, subset, &coord);
        } else {
            const uint32_t t = !subset->mTriangles.empty() && rng() % 3 ? subset->mTriangles[0] : triangle;
            Call(0x3b4d60, &Data::RemoveTriangleFromSubset, subset, t);
        }
        break;
    }
    case 18: { // the vertex helpers
        const Vec3 p{float(rng() % 9) / 2.0f, float(rng() % 9) / 2.0f, Height(rng)};
        switch (rng() % 8) {
        case 0: Call(0x3b37e0, &Data::InitVertex, vertex, &p); break;
        case 1: Call(0x3b5360, &Data::SetVertexZ, vertex, p.z); break;
        case 2: Call(0x3b2a80, &Data::UpdateCentreHeight, coord.x, coord.y); break;
        case 3: Call(0x3b2b00, &Data::ComputeTriangleNormal, &coord); break;
        case 4: Call(0x3b4900, &Data::ComputeCentreNormal, coord.x, coord.y); break;
        case 5: Call(0x3b4a00, &Data::ComputeGridNormal, rng() % (w + 1), rng() % (h + 1)); break;
        case 6:
            Note("corner", {uint32_t(Call(0x3b3d00, &Data::CornerIndex, &coord, int32_t(rng() % 3))),
                            uint32_t(Call(0x3b2cc0, &Data::CentreIndex, int32_t(coord.x), int32_t(coord.y)))});
            break;
        default: Call(0x3b2fa0, &Data::FillCornerTables); break;
        }
        break;
    }
    case 19:
        switch (rng() % 6) {
        case 0: Call(0x3b3610, &Data::BuildCollision); break;
        case 1: Call(0x3b3110, &Data::ResetCollision); break;
        default: {
            float plane[4] = {};
            for (uint32_t k = 0; k < 4; ++k) {
                const Coord c{coord.x, coord.y, k};
                const bool steep = Call(0x3b2ce0, &Data::CliffPlane, &c, plane);
                Note("plane", {uint32_t(steep), steep ? Bits(plane[0]) : 0, steep ? Bits(plane[1]) : 0,
                               steep ? Bits(plane[2]) : 0, steep ? Bits(plane[3]) : 0});
            }
            break;
        }
        }
        break;
    case 20: {
        Rect r;
        r.xmin = int32_t(rng() % (w + 8)) - 4;
        r.ymin = int32_t(rng() % (h + 8)) - 4;
        r.xmax = r.xmin + int32_t(rng() % 4);
        r.ymax = r.ymin + int32_t(rng() % 4);
        Call(0x3b57c0, &Data::RepaintRect, &r);
        const int32_t x = int32_t(rng() % 12) - 6, y = int32_t(rng() % 12) - 6;
        if (gOriginal)
            gCtx->Original<void(__cdecl *)(Rect *, int32_t, int32_t)>(0x3b2680)(&r, x, y);
        else
            Data::GrowRect(&r, x, y);
        Note("grown", {uint32_t(r.xmin), uint32_t(r.ymin), uint32_t(r.xmax), uint32_t(r.ymax)});
        break;
    }
    default: Setup(rng); break;
    }
}

void BuildWorld(uint32_t seed, drawfx::Cells &)
{
    std::mt19937 rng(seed * 104729u + 7u);
    for (FakeTerrain &t : gTerrains) t.refs = 1;
    gPainter.refs = 1;
    gPainter.subdivisions = 1 + rng() % 5;
    gWorld.refs = 1;
    gDrySalt = rng() % 4;
    // The cliff angles' cosines (0x10da174 the steepest, 0x10da178 where cliffs start, 0x10da17c 255 over the gap).
    const float start = 0.5f + float(rng() % 50) / 100.0f;
    const float steepest = start - 0.05f - float(rng() % 40) / 100.0f;
    *gCtx->image.At<float>(0x10da178) = start;
    *gCtx->image.At<float>(0x10da174) = steepest;
    *gCtx->image.At<float>(0x10da17c) = 255.0f / (start - steepest);
    // The flat grid's normal, {0, 0, 1} once the game's initialiser has run: three different words, and a fourth that
    // is none of them, so that each is seen to come from its own.
    for (int i = 0; i < 4; ++i) *gCtx->image.At<float>(0x100cee0 + 4 * i) = float(i + 1) / 4.0f;
}

void Run(difftest::Context &ctx)
{
    gCtx = &ctx;
    ServiceScope service;
    float cosines[3];
    std::memcpy(cosines, ctx.image.At<float>(0x10da174), sizeof cosines);
    float up[4];
    std::memcpy(up, ctx.image.At<float>(0x100cee0), sizeof up);
    shape::StandIn director{0x1ae18d, &GZCOM, &StandDirector};
    shape::StandIn framework{0x14323f, &RZFramework, &StandFramework};
    shape::StandIn random{0x1b8bc8, &cRZRandom::Construct, &StandRandom};
    shape::CodePatch randomAt{shape::CodeOf(&cRZRandom::ConstructAt), shape::CodeOf(&StandRandomAt)};
    shape::StandIn dry{0x295d30, &nTSSG::cTerrain::IsTriangleDry, &StandIsDry};

    sgfx::CheckSides(ctx, "terrain geometry data", 160, BuildWorld, [&](bool original, std::mt19937 &rng) {
        gOriginal = original;
        difftest::AllocationCounter counter;
        {
            difftest::NotCounted quiet;
            gMeshes.clear();
        }
        if (original) {
            void *const memory = ctx.Original<void *(__cdecl *)(size_t)>(0x824632)(sizeof(Data));
            std::memset(memory, 0, sizeof(Data));
            gData = ctx.Original<Data *(__thiscall *)(void *)>(0x3b2000)(memory);
        } else {
            gData = new Data;
        }
        Note("first count", {gData->AddRef()});
        const bool setUp = rng() % 16 != 0;
        if (!setUp) { // never set up
            Call(0x3b40c0, &Data::UpdateCliffs);
            Call(0x3b53d0, &Data::SetCollisionEnabled, false);
            Call(0x3b3cf0, &Data::ClearSubsetsChanged, 1);
            Note("size", {Call(0x3b3fe0, &Data::GetWidth), Call(0x3b3ff0, &Data::GetHeightInTiles)});
            QueryFaces(rng);
            Dump(false);
        } else {
            Setup(rng);
            Dump(true);
            const int steps = 30 + int(rng() % 90);
            for (int k = 0; k < steps; ++k) {
                const unsigned op = rng() % 22;
                if (op == 21 && rng() % 3) continue;
                Note("op", {op});
                char step[32];
                std::snprintf(step, sizeof(step), "step %d, op %u", k, op);
                sgfx::MarkStep(ctx, step);
                Operate(op, rng);
                if (k % 8 == 7) Dump(true);
            }
            Dump(true);
            if (rng() % 2) {
                Call(0x3b4e70, &Data::Clear);
                Dump(false);
            }
        }
        Note("last release", {gData->Release()});
        for (const FakeTerrain &t : gTerrains) Note("terrain refs", {uint32_t(t.refs)});
        Note("held", {uint32_t(gPainter.refs), uint32_t(gWorld.refs)});
        for (cITriangleSetShape *m : gMeshes) Note("triangle set released", {m->Release()});
        {
            difftest::NotCounted quiet;
            gMeshes.clear();
            gMeshes.shrink_to_fit();
        }
        Note("blocks left", {uint32_t(counter.Blocks())});
    });
    std::memcpy(ctx.image.At<float>(0x10da174), cosines, sizeof cosines);
    std::memcpy(ctx.image.At<float>(0x100cee0), up, sizeof up);
}

} // namespace

DIFF_TEST(world_terrain_geometry_data, 0x3b3850) { Run(ctx); }
