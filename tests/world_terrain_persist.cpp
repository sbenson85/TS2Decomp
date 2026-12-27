// nTSWorld::cWorldTerrain persistence and lifecycle (lane 261207d), differentially. The fixture and its narrowings:
// tests/world_terrain_fx.h. Fakes here: the persist system (reads fill what they are asked for or fail), the catalog's
// terrain paints, the lot (its base lot gives a random rotation 0-3), the neighbourhood terrain, the water ini file; the
// paint fitter (0x81e800, 0x81f670, 0x801530) runs for real on both sides, over the planted world.
//
// 0x8010f0 the constructor, 0x801750 / 0x8015c0 the destructor, 0x801f90 Create, 0x804ea0 Write and 0x8034d0 Read of the
// serializable face, 0x802760 Init, 0x8037a0 ReadWaterParameters, 0x804130 Write of a segment, 0x804f30 WritePaint,
// 0x802d10 Load, 0x8036b0 ReadPaint, 0x802ac0 CreateForLot, 0x802980 CreateFromSegment, 0x802e40 PaintLotTerrain,
// 0x804870 ResolveBasePaint, 0x804980 DropMissingPaint.
//
// Narrowing: a catalog that counts paints but hands out none (ORIGINAL-BUG: ResolveBasePaint uses the null product) is
// not run. Create runs on a zeroing operator new, for the members the original constructor leaves as allocated.
#include "world_terrain_fx.h"

#include "sg_terrain_ini_fakes.h"
#include "world_grid_fx.h"

#include "ts/cTSNHoodTerrain.h"

#include <cstdlib>

namespace {
using namespace terrainfx;
namespace ini = terrainini_test;

constexpr uint32_t kReadVersionGlobal = 0x10df504;
constexpr uint32_t kCliffNameGlobal = 0x104ee68;
constexpr uint32_t kPersistServiceId = 0x56b906e;
constexpr uint32_t kWorldServiceId = 0x4a037ee3;
void *const kSegment = reinterpret_cast<void *>(0x1234);

// ---- the catalog's paints ----

class Product : public virtual cIGZUnknown {
public:
    virtual void Unidentified0() {}
    virtual void Unidentified1() {}
    virtual void Unidentified2() {}
    virtual void Unidentified3() {}
    virtual const char *GetName()
    {
        Ev(0x7e10);
        return name;
    }
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        Ev(0x7e11);
        return uint32_t(++refs);
    }
    uint32_t Release() override
    {
        Ev(0x7e12);
        return uint32_t(--refs);
    }
    const char *name = "";
    int32_t refs = 1;
};

const char *const kCatalogNames[] = {"terrain-cliff", "lottexture-a",       "grass",
                                     "LotTexture-b",  "sand",               "lottexture-test-01",
                                     "a paint name long enough to leave the small buffer"};

struct Fakes {
    Product found, first;
    uint32_t present = 0; // bit per kCatalogNames
    uint32_t paintCount = 0;
    // The persist system.
    Side *side = nullptr;
    uint32_t reads = 0, failing = 0; // bit n: read n fails
    uint32_t seed = 0;
    // The lot.
    int32_t lotNumber = 0;
    uint32_t typeCount = 0;
} g;

uint32_t __fastcall PaintCount(svcfx::Obj *, void *)
{
    Ev(0x7e13);
    return g.paintCount;
}
void *__fastcall PaintAt(svcfx::Obj *, void *, uint32_t index)
{
    Ev(0x7e14), Ev(index);
    return &g.first;
}
void *__fastcall FindPaint(svcfx::Obj *, void *, const char *name)
{
    Ev(0x7e15), Ev(Hash(name));
    for (uint32_t i = 0; i < 7; ++i)
        if (!_stricmp(name, kCatalogNames[i])) return (g.present >> i & 1) ? &g.found : nullptr;
    return nullptr;
}

// ---- the persist system ----

// A resource as where it lives in the object.
void LogResource(const void *resource)
{
    const cWorldTerrain *const t = g.side->t;
    const auto offset = static_cast<uint32_t>(reinterpret_cast<const uint8_t *>(resource) - reinterpret_cast<const uint8_t *>(t));
    if (resource == t->mHeights.Get()) return Ev(0x100000);
    for (uint32_t i = 0; i < t->mLayers.size(); ++i)
        if (resource == &t->mLayers[i].mWeights) return Ev(0x200000 + i);
    Ev(offset < cWorldTerrain::kSize ? offset : 0xbad);
}

uint32_t __fastcall PersistWrite(svcfx::Obj *, void *, const void *resource, const void *ref, uint32_t instance)
{
    Ev(0x7e20), LogResource(resource), Ev(ref == kSegment), Ev(instance);
    return 0;
}

// A successful read fills its target from the seed; the object's own record changes what Load goes on to use.
uint32_t __fastcall PersistRead(svcfx::Obj *, void *, void *resource, const void *segment, uint32_t instance, uint32_t meta)
{
    Ev(0x7e21), LogResource(resource), Ev(segment == kSegment), Ev(instance), Ev(meta);
    if (g.failing >> (g.reads++ & 31) & 1) return 0x80004005;
    cWorldTerrain *const t = g.side->t;
    std::mt19937 rng(g.seed * 31 + instance);
    if (instance == 0) {
        t->mVersion = 4 + rng() % 4;
        t->mDropLotTexturePaint = rng() % 2 != 0;
        SetSizeFields(t, gLotWidth, gLotHeight);
        const uint32_t layers = rng() % 6, start = rng() % 6;
        for (uint32_t i = 0; i < layers; ++i) g.side->Face()->GetPaintLayer(cRZString(kNames[(start + i) % 6]));
        t->mBasePaintName = kNames[rng() % 6];
    } else if (resource == t->mHeights.Get()) {
        t->mHeights->Resize(t->mWidth + 1, t->mHeight + 1);
        for (float &h : t->mHeights->mData) h = float(int(rng() % 13) - 8) * 0.25f;
    } else if (resource == &t->mPaint) {
        PlantPaint(t, rng);
    }
    return 0;
}

// ---- the lot and the neighbourhood ----

void __fastcall EdgeStrip(svcfx::Obj *, void *, int32_t *rect)
{
    Ev(0x7e30);
    for (int i = 0; i < 4; ++i) rect[i] = int32_t(g.seed + i);
}
int32_t __fastcall LotNumber(svcfx::Obj *, void *)
{
    Ev(0x7e31);
    return g.lotNumber;
}
void __fastcall RectTypes(svcfx::Obj *, void *, const uint32_t *rect, TerrainTypeIdVector *out, uint32_t count)
{
    Ev(0x7e32), Ev(rect[0]), Ev(rect[1]), Ev(rect[2]), Ev(rect[3]), Ev(uint32_t(out->size())), Ev(count);
    for (uint32_t i = 0; i < g.typeCount; ++i) out->push_back(uint8_t(g.seed + i));
}
uint32_t __fastcall AltName(svcfx::Obj *, void *, uint32_t type, cIGZString *out)
{
    Ev(0x7e33), Ev(type & 0xff);
    *static_cast<cRZString *>(out) = kNames[g.seed % 6];
    return 1;
}

// ---- one run ----

// The globals and code patches a whole test runs under.
struct Scope {
    lotfx::Scope lot;
    Water water;
    shape::StandIn paths{0x1d0c60, &appinit::GetAppOptionList, &ini::StandPaths};
    shape::StandIn exists{0x1c1242, &cRZFile::PathExists, &ini::StandExists};
    shape::StandIn get{0x9c679f, shape::OurVirtualBody<cRZIniFile>(&cRZIniFile::GetString), &ini::StandGet};
    uint32_t theirVersion = *GameAddress<uint32_t>(kReadVersionGlobal);
    uint32_t ourVersion = nTSWorld::gTerrainReadVersion;
    // The original's static "terrain-cliff" string, which its static initialiser (never run here) builds.
    alignas(cRZString) uint8_t cliff[sizeof(cRZString)];
    Scope()
    {
        std::memcpy(cliff, GameAddress<uint8_t>(kCliffNameGlobal), sizeof cliff);
        ::new (GameAddress<uint8_t>(kCliffNameGlobal)) cRZString("terrain-cliff");
    }
    Scope(const Scope &) = delete;
    ~Scope()
    {
        std::memcpy(GameAddress<uint8_t>(kCliffNameGlobal), cliff, sizeof cliff);
        *GameAddress<uint32_t>(kReadVersionGlobal) = theirVersion;
        nTSWorld::gTerrainReadVersion = ourVersion;
    }
};

void Wire(uint32_t seed, std::mt19937 &rng)
{
    Build();
    g.seed = seed;
    g.found = Product();
    g.first = Product();
    g.first.name = kCatalogNames[rng() % 7];
    g.present = rng() % 4 == 0 ? 0 : rng() % 4 == 0 ? 0x7f : rng() & 0x7f;
    g.paintCount = rng() % 3;
    g.reads = 0;
    g.failing = rng() % 3 == 0 ? rng() : 0;
    g.lotNumber = int32_t(rng() % 3);
    g.typeCount = rng() % 3;

    lotfx::ProvideService(kPersistServiceId, kPersist);
    F(kPersist).table[72] = reinterpret_cast<void *>(&PersistWrite);
    F(kPersist).table[73] = reinterpret_cast<void *>(&PersistRead);
    F(lotfx::kCatalog).table[48] = reinterpret_cast<void *>(&PaintCount);
    F(lotfx::kCatalog).table[49] = reinterpret_cast<void *>(&PaintAt);
    F(lotfx::kCatalog).table[50] = reinterpret_cast<void *>(&FindPaint);
    F(lotfx::kLotLink).table[14] = reinterpret_cast<void *>(&EdgeStrip);
    F(lotfx::kLotLink).table[18] = reinterpret_cast<void *>(&LotNumber);
    F(lotfx::kLot).Set(23, "d", 1);
    F(lotfx::kLot).Set(10, 0, static_cast<uint32_t>(rng() % 4)); // the base lot's rotation, for the lot-edge helper
    F(lotfx::kApp).Set(11, 0, seed % 7 == 0 ? nullptr : &F(kNHood));
    F(kNHood).table[28] = reinterpret_cast<void *>(&RectTypes);
    F(kNHood).table[32] = reinterpret_cast<void *>(&AltName);
}

// The ini world for a seed: some directories, some of them there, some keys found.
void PlantIni(std::mt19937 &rng)
{
    static const char *const kValues[] = {"0.5", "1.25", "-2", "", "words", "3.5e1"};
    ini::gW.count = rng() % 5;
    for (uint32_t i = 0; i < 6; ++i) ini::gW.paths[i] = ini::kPaths[rng() % 5];
    ini::gW.exists = rng() % 4 == 0 ? 0 : rng();
    for (uint32_t i = 0; i < ini::kCalls; ++i) {
        ini::gW.found[i] = rng() % 3 != 0;
        ini::gW.values[i] = kValues[rng() % 6];
    }
    ini::gExistsCall = ini::gGetCall = 0;
}

using Op = void (*)(difftest::Context &, Side &, std::mt19937 &, const Shape &, Blob &);

// Runs `op` on both sides for `count` seeds, on a planted terrain.
void Compare(difftest::Context &ctx, const char *what, uint32_t count, Op op)
{
    Scope scope;
    for (uint32_t seed = 1; seed <= count; ++seed) {
        Blob blobs[2];
        for (int ours = 0; ours < 2; ++ours) {
            std::mt19937 rng(seed);
            const Shape shape = ShapeFor(rng);
            PlantGround(seed, shape);
            Wire(seed, rng);
            Water::Set(0.25f, seed % 5 == 0 ? 2.0f : 1.0f, true);
            *GameAddress<uint32_t>(kReadVersionGlobal) = nTSWorld::gTerrainReadVersion = 0xdead;
            Blob &b = blobs[ours];
            {
                Side side(ctx, ours != 0);
                g.side = &side;
                Plant(side, seed, shape);
                svcfx::gEv.clear();
                op(ctx, side, rng, shape, b);
                Finish(b, side);
            }
            b.insert(b.end(), {uint32_t(F(kWorld).refs), uint32_t(F(kPersist).refs), uint32_t(F(kBase).refs),
                               uint32_t(g.found.refs),
                               uint32_t(g.first.refs),
                               ours ? nTSWorld::gTerrainReadVersion : *GameAddress<uint32_t>(kReadVersionGlobal)});
        }
        if (!svcfx::Same(ctx, blobs[0], blobs[1], what, seed)) return;
    }
}

template <class R, class... A> R Own(difftest::Context &ctx, Side &side, uint32_t rva, R (cWorldTerrain::*ours)(A...), A... a)
{
    if (side.ours) return (side.t->*ours)(a...);
    return ctx.Original<R(__thiscall *)(cWorldTerrain *, A...)>(rva)(side.t, a...);
}

void Log(Blob &b)
{
    b.push_back(uint32_t(gridfx::gLog.size()));
    b.insert(b.end(), gridfx::gLog.begin(), gridfx::gLog.end());
}

void StreamWrite(difftest::Context &, Side &side, std::mt19937 &, const Shape &, Blob &b)
{
    gridfx::Begin({}, -1);
    b.push_back(static_cast<cIGZSerializable *>(side.t)->Write(gridfx::OutStream()));
    Log(b);
}

void StreamRead(difftest::Context &, Side &side, std::mt19937 &rng, const Shape &, Blob &b)
{
    if (rng() % 2) side.t->Clear();
    std::vector<gridfx::Item> script;
    script.push_back(gridfx::U(rng() % 8 ? uint32_t(cWorldTerrain::kClassId) : cWorldTerrain::kClassId + 1));
    const uint32_t version = rng() % 10;
    script.push_back(gridfx::U(version));
    if (version > 1) script.push_back(gridfx::U(1 + rng() % 6)), script.push_back(gridfx::U(1 + rng() % 6));
    if (version == 1 || version == 2) {
        script.push_back(gridfx::U(rng()));
    } else {
        script.push_back(gridfx::S(kNames[rng() % 6]));
        const uint32_t names = rng() % 5;
        script.push_back(gridfx::U(names));
        for (uint32_t i = 0; i < names; ++i) script.push_back(gridfx::S(kNames[rng() % 6]));
    }
    if (rng() % 5 == 0) script.resize(rng() % script.size()); // the stream runs out
    gridfx::Begin(script, -1);
    b.push_back(static_cast<cIGZSerializable *>(side.t)->Read(gridfx::InStream()));
    Log(b);
}

void SegmentWrite(difftest::Context &ctx, Side &side, std::mt19937 &, const Shape &, Blob &b)
{
    b.push_back(side.Face()->Write(kSegment));
    Own(ctx, side, 0x804f30, &cWorldTerrain::WritePaint, kSegment);
}

cITSLotInfo *Lot() { return reinterpret_cast<cITSLotInfo *>(&F(lotfx::kLotLink)); }

void Load(difftest::Context &, Side &side, std::mt19937 &rng, const Shape &, Blob &b)
{
    b.push_back(side.Face()->Load(kSegment, rng() % 4 ? Lot() : nullptr));
}

void ReadPaint(difftest::Context &ctx, Side &side, std::mt19937 &, const Shape &, Blob &)
{
    Own(ctx, side, 0x8036b0, &cWorldTerrain::ReadPaint, kSegment);
}

void ForLot(difftest::Context &, Side &side, std::mt19937 &rng, const Shape &, Blob &b)
{
    b.push_back(side.Face()->CreateForLot(int32_t(rng() % 100), kSegment));
}

void FromSegment(difftest::Context &, Side &side, std::mt19937 &rng, const Shape &, Blob &b)
{
    b.push_back(side.Face()->CreateFromSegment(int32_t(rng() % 100), kSegment));
}

void BasePaint(difftest::Context &ctx, Side &side, std::mt19937 &rng, const Shape &, Blob &)
{
    side.Face()->PaintLotTerrain(Lot());
    Own(ctx, side, 0x804870, &cWorldTerrain::ResolveBasePaint);
    if (rng() % 3 == 0) g.present = 0x7f;
    Own(ctx, side, 0x804980, &cWorldTerrain::DropMissingPaint);
}

} // namespace

DIFF_TEST(world_terrain_stream_write, 0x804ea0) { Compare(ctx, "stream write", 60, StreamWrite); }
DIFF_TEST(world_terrain_stream_read, 0x8034d0) { Compare(ctx, "stream read", 500, StreamRead); }
DIFF_TEST(world_terrain_segment_write, 0x804130) { Compare(ctx, "segment write", 60, SegmentWrite); }
DIFF_TEST(world_terrain_load, 0x802d10) { Compare(ctx, "load", 500, Load); }
DIFF_TEST(world_terrain_read_paint, 0x8036b0) { Compare(ctx, "read paint", 100, ReadPaint); }
DIFF_TEST(world_terrain_create_for_lot, 0x802ac0) { Compare(ctx, "create for lot", 150, ForLot); }
DIFF_TEST(world_terrain_create_from_segment, 0x802980) { Compare(ctx, "create from segment", 200, FromSegment); }
DIFF_TEST(world_terrain_base_paint, 0x804870) { Compare(ctx, "base paint", 300, BasePaint); }

namespace {
void *__cdecl ZeroNew(size_t n)
{
    void *const p = ::operator new(n);
    std::memset(p, 0, n);
    return p;
}
} // namespace

// 0x801750 with both flags: 1 frees the object, 0 leaves the memory to the caller. Ours is the compiler's deleting
// destructor, so flag 0 is the destructor alone.
bool DeletingDestructor(difftest::Context &ctx)
{
    for (const uint32_t flags : {0u, 1u}) {
        uint32_t refs[2][2];
        for (int ours = 0; ours < 2; ++ours) {
            std::mt19937 rng(1);
            Wire(1, rng);
            lotfx::ProvideService(kWorldServiceId, kWorld);
            shape::StandIn random(0x1b8bc8, &cRZRandom::Construct, &StandRandom);
            auto *const face =
                ours ? cWorldTerrain::Create() : ctx.Original<nTSWorld::cIWorldTerrain *(__cdecl *)()>(0x801f90)();
            auto *const t = static_cast<cWorldTerrain *>(face);
            face->Init();
            refs[ours][0] = uint32_t(F(kWorld).refs);
            if (!ours) ctx.Original<void *(__thiscall *)(void *, uint32_t)>(kDeletingDtor)(t, flags);
            else if (flags) delete t;
            else t->~cWorldTerrain();
            if (!flags) ::operator delete(t);
            refs[ours][1] = uint32_t(F(kWorld).refs);
        }
        if (refs[0][0] != refs[1][0] || refs[0][1] != refs[1][1]) {
            ctx.Fail("deleting destructor, flags %u: world references %u/%u ours %u/%u", flags, refs[0][0], refs[0][1],
                     refs[1][0], refs[1][1]);
            return false;
        }
        ++ctx.cases;
    }
    return true;
}

// The constructor, Create, Init and the destructors, from nothing.
DIFF_TEST(world_terrain_lifecycle, 0x801f90)
{
    Scope scope;
    shape::CodePatch zeroing{0x824632u, shape::CodeOf(&ZeroNew)};
    if (!DeletingDestructor(ctx)) return;
    for (uint32_t seed = 1; seed <= 12; ++seed) {
        Blob blobs[2];
        for (int ours = 0; ours < 2; ++ours) {
            std::mt19937 rng(seed);
            const Shape shape = ShapeFor(rng);
            PlantGround(seed, shape);
            Wire(seed, rng);
            if (seed % 3) lotfx::ProvideService(kWorldServiceId, kWorld);
            Water::Set(0.25f, 1.0f, true);
            svcfx::gEv.clear();
            Blob &b = blobs[ours];
            {
                shape::StandIn random(0x1b8bc8, &cRZRandom::Construct, &StandRandom);
                nTSWorld::cIWorldTerrain *const face =
                    ours ? cWorldTerrain::Create() : ctx.Original<nTSWorld::cIWorldTerrain *(__cdecl *)()>(0x801f90)();
                auto *const t = static_cast<cWorldTerrain *>(face);
                b.push_back(reinterpret_cast<uint8_t *>(face) - reinterpret_cast<uint8_t *>(t));
                b.push_back(t->mRefCount);
                Dump(b, t);
                b.push_back(face->AddRef());
                // QueryInterface from every face: 0x8032e0, and the adjustor thunks 0x80332b (+8) and 0x803333 (+0xc).
                cIGZUnknown *const faces[] = {face, static_cast<cIGZSerializable *>(t)};
                for (cIGZUnknown *const from : faces)
                    for (const uint32_t riid : {1u, 0xe4fda3d4u, 0xeb589762u, 0x12345678u}) {
                        void *out = nullptr;
                        b.push_back(from->QueryInterface(riid, &out));
                        b.push_back(out ? uint32_t(static_cast<uint8_t *>(out) - reinterpret_cast<uint8_t *>(t)) : ~0u);
                        b.push_back(t->mRefCount);
                        if (out) from->Release();
                        b.push_back(from->QueryInterface(riid, nullptr));
                    }
                b.push_back(face->Init());
                Dump(b, t);
                b.push_back(face->Shutdown());
                Dump(b, t);
                if (seed % 2) face->Init(), face->Shutdown(), face->Init(); // a second world service reference
                b.push_back(face->Release()); // the AddRef above: this deletes it
            }
            b.push_back(uint32_t(svcfx::gEv.size()));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            b.push_back(uint32_t(F(kWorld).refs));
        }
        if (!svcfx::Same(ctx, blobs[0], blobs[1], "lifecycle", seed)) return;
        ++ctx.cases;
    }
}

DIFF_TEST(world_terrain_water_parameters, 0x8037a0)
{
    Scope scope;
    for (uint32_t seed = 1; seed <= 300; ++seed) {
        Blob blobs[2];
        for (int ours = 0; ours < 2; ++ours) {
            std::mt19937 rng(seed);
            Build();
            PlantIni(rng);
            Water::Set(7.0f, 9.0f, seed % 9 == 0);
            svcfx::gEv.clear();
            Blob &b = blobs[ours];
            if (ours) cWorldTerrain::ReadWaterParameters();
            else ctx.Original<void(__cdecl *)()>(0x8037a0)();
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            if (ours)
                b.insert(b.end(), {Bits(cWorldTerrain::sWaterDepthThreshold), Bits(cWorldTerrain::sWaterSurfaceOffset),
                                   uint32_t(cWorldTerrain::sWaterParametersRead)});
            else
                b.insert(b.end(), {Bits(*GameAddress<float>(kThresholdGlobal)), Bits(*GameAddress<float>(kOffsetGlobal)),
                                   uint32_t(*GameAddress<uint8_t>(kReadFlagGlobal))});
        }
        if (!svcfx::Same(ctx, blobs[0], blobs[1], "water parameters", seed)) return;
    }
}
