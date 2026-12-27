// nTSSG::cTerrain's water subsets (lane 261209l): the water builder's dry test 0x295d30, the base name of the lot subsets
// 0x298710, the assignment of a lot triangle to its room's subset 0x297ad0, and the order of the gene set 0x294b90,
// original against ours.
//
// 0x295d30 and 0x297ad0 run on a zeroed sizeof(cTerrain) (0x114) terrain object holding a fake world database (its slot 39 the partitions,
// whose slot 80 answers a room for a position and logs the call), geometry data (only the triangle flags and the height,
// the two words the function reads), a water builder pointer (a token; the builder's IsTriangleDry 0x3b7080 and
// SetTriangleSubset 0x3b9060 are stood in for on both sides and log their arguments), the lot rectangle and an empty set of
// genes (the water layer's, +0xa8). The references are placed without reference counting (the object is never
// constructed or destroyed as a cTerrain). Compared: the result, the log, every word of the object's first 0xb0 bytes (all
// the two functions can reach) but the pointers and the set's head pointer, and the set (its size, then
// each gene in order: both names' text and reference counts, key and flag). Several calls run on one object, so duplicate
// names and the order show.
//
// Narrowings (also on the status rows): the triangle's quarter k is 0-3 (the original reads the quadrant table past its end
// for others, 0xffa038); a triangle inside the lot's rectangle lies inside the geometry data's triangle flags (the
// original reads past them); the world database's partitions are not null (0x297ad0, ORIGINAL-BUG); the allocation of the
// set's nodes and the strings goes to the process allocator on both sides (the game's operator new, 0x824632, patched); the
// strings of 0x298710 and 0x294b90 are ours (both read them through their own vtable).
#include "lotfx.h"
#include "world_terrain_fx.h"

#include "sg/cTerrain.h"

#include <cstring>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace {

using nTSSG::cTerrain;
using nTSSG::cTerrainGeometryData;
using nTSSG::TerrainGene;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using Coord = nTSSG::cWaterGeometryBuilder::TriangleCoord;

constexpr unsigned kParts = terrainfx::kNHood;
constexpr uint32_t kWaterToken = 0x1000;
constexpr uint32_t kHeight = 20;

uint32_t gSeed;

uint32_t RoomAt(svcfx::Obj *, uint32_t *args)
{
    const uint32_t *p = reinterpret_cast<const uint32_t *>(args[0]);
    Ev(0x7a02), Ev(p[0]), Ev(p[1]), Ev(p[2]), Ev(args[1]), Ev(args[2] & 0xff);
    const uint32_t h = (p[0] * 0x9e3779b1u) ^ (p[1] * 0x85ebca6bu) ^ (p[2] * 0xc2b2ae35u) ^ gSeed;
    return (h >> 5) | 0xabcd0000u; // a room in ax (all 16 bits, 0x8000 and up too), junk above
}

bool gDryAnswer;
bool __fastcall StandDry(void *water, void *, uint32_t x, uint32_t y, uint32_t k)
{
    Ev(0x7a03), Ev(reinterpret_cast<uintptr_t>(water) == kWaterToken), Ev(x), Ev(y), Ev(k);
    return gDryAnswer;
}
void __fastcall StandSetSubset(void *water, void *, const Coord *coord, const char *name)
{
    Ev(0x7a04), Ev(reinterpret_cast<uintptr_t>(water) == kWaterToken), Ev(coord->x), Ev(coord->y), Ev(coord->k);
    Ev(terrainfx::Hash(name)), Ev(static_cast<uint32_t>(std::strlen(name)));
}

// One side's terrain object and geometry data.
struct Side {
    alignas(8) uint8_t terrain[sizeof(cTerrain)];
    alignas(8) uint8_t geometry[0x1a0];
    std::vector<uint8_t> *flags;
    Side(std::mt19937 &rng)
    {
        std::memset(terrain, 0, sizeof terrain);
        std::memset(geometry, 0, sizeof geometry);
        flags = ::new (geometry + 0x158) std::vector<uint8_t>(kHeight * kHeight * 4 + 8);
        for (uint8_t &f : *flags) f = static_cast<uint8_t>(rng());
        *reinterpret_cast<uint32_t *>(geometry + 0x188) = kHeight;
        auto *t = reinterpret_cast<cTerrain *>(terrain);
        // Placed, not assigned: the fakes have no reference counts, and nothing releases them.
        *t->mWorld.AsPPVoid() = &F(terrainfx::kWorld);
        *t->mGeometry.AsPPVoid() = geometry;
        *t->mWater.AsPPVoid() = reinterpret_cast<void *>(uintptr_t(kWaterToken));
        t->mLotMinX = 2 + rng() % 4, t->mLotMinY = 2 + rng() % 4;
        t->mLotMaxX = 8 + rng() % 8, t->mLotMaxY = 8 + rng() % 8;
        ::new (&Genes()) std::set<TerrainGene>();
    }
    ~Side()
    {
        Genes().~set();
        flags->~vector();
    }
    cTerrain *T() { return reinterpret_cast<cTerrain *>(terrain); }
    std::set<TerrainGene> &Genes() { return T()->mLayerSubsets[cTerrain::kWaterLayer]; }
};

void DumpStr(Blob &b, const cRZString &s)
{
    b.push_back(terrainfx::Hash(s.mString.c_str()));
    b.push_back(static_cast<uint32_t>(s.mString.size()));
    b.push_back(static_cast<uint32_t>(s.mRefCount));
}

void DumpSide(Blob &b, Side &s)
{
    // The object but its vtable word and the set's head pointer (+0xa8 + 4 on MSVC: the head node).
    uint32_t words[0xb0 / 4];
    std::memcpy(words, s.terrain, sizeof words);
    for (unsigned i = 0; i < 0xb0 / 4; ++i) {
        const bool pointer = i == 0x1c / 4 || i == 0x3c / 4 || i == 0x4c / 4 || i >= 0xa8 / 4;
        if (!pointer) b.push_back(words[i]);
    }
    const auto &genes = s.Genes();
    b.push_back(static_cast<uint32_t>(genes.size()));
    for (const TerrainGene &g : genes) {
        DumpStr(b, g.mName), DumpStr(b, g.mBase);
        b.push_back(static_cast<uint32_t>(g.mWeight)), b.push_back(g.mFlag);
    }
    b.push_back(static_cast<uint32_t>(svcfx::gEv.size()));
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
}

void Wire(uint32_t seed)
{
    terrainfx::Build();
    gSeed = seed;
    F(terrainfx::kWorld).Set(39, 0, &F(kParts));
    F(kParts).Reset(kParts);
    F(kParts).Set(80, "xdd", 0, &RoomAt); // the position is logged by RoomAt itself
}

const char *const kBases[] = {"lot", "waterOnTerrain", "a", "", "lot_0", "x_y_z"};

DIFF_TEST(sg_terrain_water_subsets_assign, 0x297ad0)
{
    lotfx::Scope scope;
    shape::StandIn set{0x3b9060, &nTSSG::cWaterGeometryBuilder::SetTriangleSubset, &StandSetSubset};
    shape::StandIn dry{0x3b7080, &nTSSG::cWaterGeometryBuilder::IsTriangleDry, &StandDry};
    for (uint32_t seed = 1; seed <= 4000; ++seed) {
        Blob blobs[2];
        for (int ours = 0; ours < 2; ++ours) {
            std::mt19937 rng(seed);
            Wire(seed);
            svcfx::gEv.clear();
            Side side(rng);
            Blob &b = blobs[ours];
            const unsigned calls = 1 + rng() % 12;
            for (unsigned i = 0; i < calls; ++i) {
                Coord c;
                const bool inside = rng() % 4 != 0;
                if (inside) c = {2 + rng() % 14, 2 + rng() % 14, rng() % 4};
                else c = {rng() % 3 ? rng() % 24 : 0xfffffff0u + rng() % 16, rng() % 3 ? rng() % 24 : 0xffffff00u + rng() % 255, rng() % 4};
                const char *base = kBases[rng() % 6];
                if (ours) side.T()->AssignLotSubset(&c, base);
                else ctx.Original<void(__thiscall *)(void *, const Coord *, const char *)>(0x297ad0)(side.terrain, &c, base);
            }
            DumpSide(b, side);
        }
        if (!svcfx::Same(ctx, blobs[0], blobs[1], "assign lot subset", seed)) return;
    }
}

DIFF_TEST(sg_terrain_water_subsets_dry, 0x295d30)
{
    lotfx::Scope scope;
    shape::StandIn dry{0x3b7080, &nTSSG::cWaterGeometryBuilder::IsTriangleDry, &StandDry};
    for (uint32_t seed = 1; seed <= 600; ++seed) {
        Blob blobs[2];
        for (int ours = 0; ours < 2; ++ours) {
            std::mt19937 rng(seed);
            Wire(seed);
            svcfx::gEv.clear();
            Side side(rng);
            gDryAnswer = rng() & 1;
            Coord c{rng(), rng(), rng()};
            uint32_t r;
            if (ours) r = side.T()->IsTriangleDry(c);
            else r = ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t)>(0x295d30)(side.terrain, c.x, c.y, c.k);
            blobs[ours].push_back(r & 0xff);
            DumpSide(blobs[ours], side);
        }
        if (!svcfx::Same(ctx, blobs[0], blobs[1], "terrain dry", seed)) return;
    }
}

DIFF_TEST(sg_terrain_water_subsets_base_name, 0x298710)
{
    lotfx::Scope scope;
    static const char *const kPre[] = {"", "x", "a much longer prefilled string that is past the small buffer"};
    for (uint32_t seed = 1; seed <= 12; ++seed) {
        Blob blobs[2];
        for (int ours = 0; ours < 2; ++ours) {
            alignas(8) uint8_t terrain[sizeof(cTerrain)] = {};
            cRZString s(kPre[seed % 3]);
            s.mRefCount = static_cast<int32_t>(seed);
            if (ours) reinterpret_cast<cTerrain *>(terrain)->GetLotSubsetBaseName(&s);
            else ctx.Original<void(__thiscall *)(void *, cRZString *)>(0x298710)(terrain, &s);
            DumpStr(blobs[ours], s);
        }
        if (!svcfx::Same(ctx, blobs[0], blobs[1], "base name", seed)) return;
    }
}

DIFF_TEST(sg_terrain_water_subsets_less, 0x294b90)
{
    lotfx::Scope scope;
    static const char *const kNames[] = {"", "a", "ab", "b", "lot_1_0_0", "lot_1_0_1", "lot_10_0_0", "\x80z", "\xffz", "z\x80", "Z"};
    static const int32_t kWeights[] = {0, 1, 5, 0x7fffffff, int32_t(0x80000000), -1};
    const unsigned n = sizeof kNames / sizeof *kNames, w = sizeof kWeights / sizeof *kWeights;
    for (unsigned a = 0; a < n; ++a)
        for (unsigned b = 0; b < n; ++b)
            for (unsigned wa = 0; wa < w; ++wa)
                for (unsigned wb = 0; wb < w; ++wb) {
                    TerrainGene x, y;
                    x.mName.mString = kNames[a], y.mName.mString = kNames[b];
                    x.mWeight = kWeights[wa], y.mWeight = kWeights[wb];
                    const bool theirs = ctx.Original<uint32_t(__stdcall *)(const TerrainGene *, const TerrainGene *)>(0x294b90)(&x, &y) & 0xff;
                    const bool ours = TerrainGene::Less(&x, &y);
                    if (theirs != ours) {
                        ctx.Fail("TerrainGene::Less differs");
                        return;
                    }
                }
}

} // namespace
