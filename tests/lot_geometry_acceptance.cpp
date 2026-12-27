// Milestone L acceptance, part (a) (lane 261213i; docs/subsystems/world-lot.md, Milestone L): a saved lot's real data,
// read from the game copy's saved neighbourhood (local\userdata-baseline\Neighborhoods\G001, lot 6) and loaded both by
// the original's code and by ours, compared stage by stage, with our side's reach into the original image held to a
// frozen allowlist.
//
// Stage 1, the world database (LotGeometry_WorldDB): nTSWorld::cWorldDB built by the original constructor (0xd0b6c0) or
// ours, then Init, Load (slot 9, 0xd0fb30) from the lot's segment, every query below and Shutdown.
//  - The persist system (cell 0x10faf6c) is the test's: its slot 73 (ReadResourceFromSegment: resource, segment,
//    instance, metadata) finds the record (type the resource's GZCLSID, group 0xffffffff, the instance) in the lot's
//    package with the test's own DBPF reader and decompressor (tests/gmdc_package_fx.h, not the game's or ours) and
//    hands the bytes past the record's 64-byte name header to the resource's own Read (slot 4) through an in-memory
//    cRZIStream; a missing record answers a nonzero status, as the game's does. Every read is logged (type, instance,
//    found, Read's answer, the bytes consumed of how many): on lot 6 every record present is read to its last byte.
//  - The helpers (terrain, roofs, pools, curved pools, partitions, outside support) stay lotfx fakes (tests/lotfx.h):
//    their loads from the segment are logged, not run; no proxy manager is handed out.
//  - The lot info is a fake naming lot 6; its base lot's HasFlags (slot 24) answers for the flags 0x81 (loaded from its
//    segment, edges built), so Load neither paints the lot's terrain nor rebuilds its edges through the terrain fake.
//  - The catalog (slot 42) knows every floor pattern name: one entry fake answers the name looked up last, so the
//    pattern table keeps the names (by content, logged as a hash).
// Compared: Init's and Load's answers, every fake's calls and posted messages, then the loaded world through the
// cIWorldDB face: bounds, levels, tile size, and per tile and level (eight levels, 256 tiles a side at most) the floor
// patterns of both layers by name, the rotations and floor tests per quadrant, visibility, elevation, the byte, deck and
// awning grids and object counts (the walk of standalone/lot_geometry_summary.h). The summary line (world size, levels,
// floored quadrants, a hash of the walk) is standalone/lot_geometry.cpp's world line, from the same header.
//
// Stage 2, the floors (LotGeometry_FloorScene): the floor geometry nodes (nTSSG::cFloorGeometryNode, made by the
// original's factory 0x2eefc0 or ours) over the world each side loaded as in stage 1. A case is one level and layer,
// floor or ceiling: the node is filled from the world through its faces as the game's floors fill theirs (every
// quadrant's pattern and rotation into a subset per pattern and 8 x 8 tile sector, then every corner's elevation),
// rebuilt, and drawn element by element (Render, Begin).
//  - The draw fixture (tests/sg_light_snow_fixture.h) stands in for the graphic system, the device, the dynamic
//    arrays, the vertex formats and the light map manager; its dynamic arrays lock this file's larger buffers. The
//    triangle set behind the collision mesh is each side's own.
//  - The fill is the test's own, not cFloorManager's: the subset names are its own, a ceiling keeps its pattern, and
//    quadrants without a floor are left out, where the game puts an empty material.
// Compared: the subsets (names, every vertex and index, which triangle sits where), the height grid, the elements and
// records, the bounding boxes, the collision mesh, every device and array call, and the bytes written to the arrays.
// The floor line's triangle count and hash (positions, normals and pattern coordinates) are also
// standalone/lot_geometry.cpp's: it prints them as "triangles N hash H" in its "lot geometry floors: nodes ..." line
// (PrintScene, standalone/lot_geometry_summary.h). There the triangles come from the scene graph that cFloorManager
// built and the frame drew, so equal numbers show our exe's cFloorManager triangles match the original node's
// triangles under this test's stand-in FillFromWorld. The original cFloorManager runs in LotGeometry_Managers.
//
// Reach: Init through Shutdown on each side run under the census (tests/reach_census.h); the gauge prints both sides'
// paths. Every original function our side enters, hooked in game or not, must be listed: in kAllowedOriginal (code
// under test still calling the original: frozen, shrink only, empty since its first run) or in kFixtureReach (the
// harness's own objects, with the reason). An entry not listed fails the test, and so does a listed one no longer
// reached (remove it). The difftest harness installs no hooks, so a hooked RVA our side enters runs its original body
// here. Lot 6: the original side's path is 136 functions (21,964 bytes) in stage 1 and 164 (30,217 bytes) in stage 2;
// ours enters the same 4 in both, all in kFixtureReach, all the game's allocator service the harness plants (cell
// 0x10c95d4), which our containers allocate through: its Allocate 0x1be4c7 (never hooked), RZMalloc 0x1be3b0, RZFree
// 0x1be3a1 and its Free 0x1be654 (these three hooked in game). None is code under test.
//
// Not here: the managers, the terrain, walls, fences and roofs, and the scene tree they build over the lot.
// tests/lot_geometry_managers_acceptance.cpp (LotGeometry_Managers) compares those; standalone/lot_geometry.cpp is the
// end-to-end form without the image, gated by tools/noimage.py.
//
// Nothing of the game copy is written; without the saved lot the test says so and compares nothing.
#include "gmdc_package_fx.h"
#include "lotfx.h"
#include "reach_census.h"
#include "sg_light_snow_fixture.h"

#include "compgeom/TriangleSet.h"
#include "gz/cIGZSerializable.h"
#include "rz/cRZIStream.h"
#include "sg/cFloorGeometryNode.h"
#include "sg/cGeometryDataContainerClass.h"
#include "world/cWorldDB.h"

#include "../standalone/lot_geometry_summary.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace lotgeom_test {

using namespace nTSWorld;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using svcfx::P;

constexpr uint32_t kLotNumber = 6;
constexpr uint32_t kRecordGroup = 0xffffffff; // a lot package's records
constexpr uint32_t kBaseLotFlags = 0x81;
constexpr unsigned kPersist = lotfx::kFirstFree;
constexpr unsigned kSegment = lotfx::kFirstFree + 1;
constexpr unsigned kPatternEntry = lotfx::kFirstFree + 2;
constexpr uint32_t evRead = 0x5100;
// The cIWorldDB face's offset in the object (src/world/cWorldDB.h's layout: the original's constructor stores
// cWorldDB::kWorldVTable there).
constexpr size_t kWorldFace = 0x1c;

// The original functions our side's stage 1 may still enter (RVA, what it is). Frozen: remove a row when its replacement
// is called; never add one without a coordinator decision (docs/subsystems/world-lot.md, Milestone L).
constexpr std::array<uint32_t, 0> kAllowedOriginal{};
// The original functions our side enters only through the harness's own objects (RVA, why). The game's allocator
// service the harness plants in its cache cell (0x10c95d4, tests/ts_services_fixture.h AllocatorScope) is the image's
// object, so our containers' allocations (src/rz/GameAllocator.h, GZServiceAllocator) run its original slots; in game
// that cell holds the same object with these bodies hooked to ours (src/hook/tables/RZMemory.cpp), and the standalone
// build has our cGZAllocatorService there.
struct FixtureReach {
    uint32_t rva;
    const char *why;
};
constexpr FixtureReach kFixtureReach[] = {
    {0x1be4c7, "the planted allocator service's Allocate (slot 3; a body shared across unrelated classes, never hooked)"},
    {0x1be3b0, "RZMalloc, called by the planted allocator service's Allocate (slot 3)"},
    {0x1be3a1, "RZFree, called by the planted allocator service's Free (slot 4)"},
    {0x1be654, "the planted allocator service's Free (slot 4)"},
};
// Outside the census: lotfx's stand-ins, whose first bytes are the test's jump (the game's new 0x824632 and delete
// 0x824624, the world helper getter 0x81ea20).
const std::vector<uint32_t> kStandIns = {0x824632, 0x824624, 0x81ea20};

// ---- the saved lot ----

std::wstring LotPackagePath()
{
    std::wstring game = gmdcfx::GameDir(); // ...\local\game
    if (game.empty()) return {};
    const size_t slash = game.find_last_of(L"\\/");
    return game.substr(0, slash) + L"\\userdata-baseline\\Neighborhoods\\G001\\Lots\\G001_Lot" +
           std::to_wstring(kLotNumber) + L".package";
}
gmdcfx::Package gLot;

// ---- an input stream over a record's bytes ----

class RecordStream : public cRZIStream {
public:
    // A lot record's data follows its 64-byte name header (cTSPersistDBRecord's GetHeaderSize(); the stream the
    // persist system hands a resource starts past it).
    static constexpr size_t kHeaderSize = 0x40;
    RecordStream(const std::vector<uint8_t> &bytes) : cRZIStream(1), bytes_(bytes), at_(kHeaderSize) {}
    ~RecordStream() noexcept(false) override = default;
    uint32_t Skip(uint32_t count) override { return Take(nullptr, count); }
    uint32_t GetVoid(void *data, uint32_t size) override { return Take(data, size); }
    uint32_t GetError() override { return failed_ ? 1u : 0u; }
    size_t Consumed() const { return at_ - kHeaderSize; }

private:
    uint32_t Take(void *data, uint32_t size)
    {
        if (bytes_.size() < at_ || bytes_.size() - at_ < size) {
            failed_ = true;
            return 0;
        }
        if (data) std::memcpy(data, bytes_.data() + at_, size);
        at_ += size;
        return 1;
    }
    const std::vector<uint8_t> &bytes_;
    size_t at_;
    bool failed_ = false;
};

// The persist system's slot 73: the record found in the lot's package, read by the resource itself.
uint32_t ReadResourceFromSegment(Obj *, uint32_t *a)
{
    auto *const resource = reinterpret_cast<cIGZSerializable *>(uintptr_t(a[0]));
    const uint32_t type = resource->GetGZCLSID();
    Ev(evRead);
    Ev(svcfx::Norm(a[1]));
    Ev(type);
    Ev(a[2]);
    Ev(a[3]);
    std::vector<uint8_t> bytes;
    bool found;
    {
        difftest::NotCounted bookkeeping;
        found = gLot.Find(type, kRecordGroup, a[2], 0, bytes);
    }
    Ev(found);
    if (!found) return 0xffffffffu; // the record's open status
    RecordStream stream(bytes);
    const bool ok = static_cast<uint8_t>(resource->Read(reinterpret_cast<ifaces::cIGZIStream *>(static_cast<cIGZIStream *>(&stream)))) != 0;
    Ev(ok);
    Ev(uint32_t(stream.Consumed()));
    Ev(uint32_t(bytes.size()));
    return ok ? 0u : 0xffffffa5u;
}

// The catalog's pattern lookup (slot 42: table key, name, create): every name is known, answered by one entry whose
// GetName (slot 7) gives the test's copy of the name looked up last (the pattern table keeps that string).
std::set<std::string> gNames;
const char *gLastName = nullptr;
uint32_t CatalogFind(Obj *, uint32_t *a)
{
    const char *const name = reinterpret_cast<const char *>(uintptr_t(a[1]));
    Ev(lotgeom::NameWord(name));
    {
        difftest::NotCounted bookkeeping;
        gLastName = gNames.insert(name ? name : "").first->c_str();
    }
    return svcfx::P(&F(kPatternEntry));
}
uint32_t EntryName(Obj *, uint32_t *) { return uint32_t(uintptr_t(gLastName)); }

// ---- the cast ----

void Wire()
{
    lotfx::Build();
    lotfx::World::Wire();
    using namespace lotfx;
    F(kPersist).Set(73, "xxdd", 0, &ReadResourceFromSegment);
    // The lot info (kLotLink) names lot 6; its base lot info (kLot) answers the flags.
    F(kLotLink).Set(18, 0u, kLotNumber);
    // The base lot's flags (slot 24 HasFlags, every bit of the mask): 0x81, as a saved lot loads (0x80 from its segment)
    // with its edge terrain built (no 0x100), so Load neither paints the lot's terrain nor rebuilds its edges (the
    // terrain helper is a fake in stage 1).
    F(kLot).Set(24, "d", 0, [](Obj *, uint32_t *a) { return uint32_t((a[0] & kBaseLotFlags) == a[0]); });
    F(kCatalog).Set(42, "dxd", 0, &CatalogFind);
    F(kPatternEntry).Set(7, 0u, 0u, &EntryName);
    // Load's helpers: the framework's layers load from the segment (logged, not run).
    F(kTerrain).Set(6, "pp", 1);
    F(kTerrain).Set(39, "p", 1);
    for (unsigned k : {kRoofs, kPools, kCurved}) F(k).Set(6, "p", 1);
    F(kPartitions).Set(8, "p", 1);
    F(kPartitions).Set(10, 0, 1);
    F(kOutside).Set(6, 0, 1);
}

// The loaded world through the face (the same slots on either side's object): bounds, levels and tile size, then the
// summary walk (standalone/lot_geometry_summary.h), every word into the blob.
void DumpWorld(Blob &b, cIWorldDB *world, lotgeom::WorldSummary &summary)
{
    for (int32_t v : {world->GetMinX(), world->GetMinY(), world->GetMaxX(), world->GetMaxY(), world->GetMinLevel(),
                      world->GetMaxLevel(), world->GetLevelCount(), world->GetWidth(), world->GetHeight()})
        b.push_back(uint32_t(v));
    b.push_back(lotgeom::FloatBits(world->GetTileSize()));
    summary = lotgeom::WalkWorld(world, [&](uint32_t w) { b.push_back(w); });
}

// One side's world database: made by the original's constructor or ours, initialised, and loaded from the lot. The
// answers and every fake's calls go to `b`. Null (and the test failed) when the cIWorldDB face is not where expected.
struct LoadedWorld {
    cWorldDB *object = nullptr;
    cIWorldDB *world = nullptr;

    bool Make(difftest::Context &ctx, bool ours)
    {
        void *const memory = ::operator new(cWorldDB::kSize);
        std::memset(memory, 0xc5, cWorldDB::kSize);
        object = ours ? cWorldDBAdapters::Construct(memory, nullptr)
                      : ctx.Original<cWorldDB *(__thiscall *)(void *)>(0xd0b6c0)(memory);
        svcfx::AddRange(memory, cWorldDB::kSize, lotfx::World::kWorldTag);
        // The cIWorldDB face: ours by its base; the original's at the same offset, checked by its vtable word.
        auto *const bytes = static_cast<uint8_t *>(memory);
        if (ours) {
            if (reinterpret_cast<uint8_t *>(static_cast<cIWorldDB *>(object)) != bytes + kWorldFace) {
                ctx.Fail("our cIWorldDB face is not at kWorldFace");
                return false;
            }
        } else {
            void *faceVTable = nullptr;
            std::memcpy(&faceVTable, bytes + kWorldFace, sizeof faceVTable);
            if (faceVTable != GameAddress<void>(cWorldDB::kWorldVTable)) {
                ctx.Fail("the original's cIWorldDB face is not at kWorldFace");
                return false;
            }
        }
        world = reinterpret_cast<cIWorldDB *>(bytes + kWorldFace);
        return true;
    }
    void Load(Blob &b, svcfx::Globals &globals)
    {
        object->AddRef();
        b.push_back(object->Init());
        globals.Set(worldsvc::kWorldDbCell, world);
        TakeEvents(b);
        b.push_back(world->Load(&F(kSegment), reinterpret_cast<cITSLotInfo *>(&F(lotfx::kLotLink))));
        TakeEvents(b);
    }
    void Close(svcfx::Globals &globals)
    {
        globals.SetWord(worldsvc::kWorldDbCell, 0);
        object->Shutdown();
        object->Release();
    }
    static void TakeEvents(Blob &b)
    {
        b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
        svcfx::gEv.clear();
    }
};

// A stage's reach: every function our side entered (hooked in game or not: the harness installs no hooks, so here each
// ran its original body) must be listed, in kAllowedOriginal or kFixtureReach; a listed fixture entry no longer reached
// is stale and fails too.
bool CheckReach(difftest::Context &ctx, const census::Db &db, const census::Hits &hits, unsigned stage)
{
    std::vector<uint32_t> reached(hits.begin(), hits.end());
    std::sort(reached.begin(), reached.end());
    bool ok = true;
    unsigned allowed = 0, fixture = 0;
    char text[200];
    for (uint32_t rva : reached) {
        const bool hooked = db.hooked.count(rva) != 0;
        if (std::find(kAllowedOriginal.begin(), kAllowedOriginal.end(), rva) != kAllowedOriginal.end()) {
            ++allowed;
            continue;
        }
        const auto listed = std::find_if(std::begin(kFixtureReach), std::end(kFixtureReach),
                                         [rva](const FixtureReach &f) { return f.rva == rva; });
        if (listed != std::end(kFixtureReach)) {
            ++fixture;
            std::printf("  lot geometry stage %u: fixture reach 0x%x (%s, %u B%s): %s\n", stage, rva,
                        db.NameOf(rva), db.SizeOf(rva), hooked ? ", hooked in game" : "", listed->why);
            continue;
        }
        std::snprintf(text, sizeof text, "stage %u: our side entered original 0x%x (%s, %u B%s), not listed", stage,
                      rva, db.NameOf(rva), db.SizeOf(rva), hooked ? ", hooked in game, unhooked in the test" : "");
        ctx.Fail(text);
        ok = false;
    }
    for (const FixtureReach &f : kFixtureReach)
        if (!std::binary_search(reached.begin(), reached.end(), f.rva)) {
            std::snprintf(text, sizeof text, "stage %u: kFixtureReach lists 0x%x, no longer reached (remove it)", stage,
                          f.rva);
            ctx.Fail(text);
            ok = false;
        }
    std::printf("  lot geometry stage %u: our side entered %u original function(s): %u allowlisted, %u fixture, %u not "
                "listed\n",
                stage, unsigned(reached.size()), allowed, fixture, unsigned(reached.size()) - allowed - fixture);
    return ok;
}

} // namespace lotgeom_test

// ---- stage 2: the floors' geometry nodes over the loaded world ----
namespace lotfloor {

using nGZCompGeom::cITriangleSetShape;
using nTSSG::cFloorGeometryNode;
using nTSSG::cIFloorGeometryNode;
using nTSSG::FloorTileMask;
using nTSWorld::cIWorldDB;
using nTSWorld::WorldTile;

constexpr uint32_t kFloorFactory = 0x2eefc0;
constexpr uint32_t kFloorFace = 0x194; // the cIFloorGeometryNode face in the node
constexpr uint32_t kRenderFace = 0x40;
constexpr uint32_t kTriangleSetFactory = 0x196560;
constexpr uint32_t kTriangleSetClass = 0xfcfe5320;
constexpr uint32_t kOtherWorldCell = 0x10cc298; // GetWorldDB's own cache of the world database (SetGrid reads it)
constexpr uint32_t kUnsetMember = 0x1b1b1b1b;
constexpr int32_t kSectorShift = 3; // the game's floors split a pattern's triangles by 8 x 8 tiles
constexpr unsigned kNothingDrawn = 0xffffffff;
// The first bytes of these are the draw fixture's stand-ins (mgfx::Stands), so the census leaves them out too.
constexpr uint32_t kDrawStandIns[] = {0x3bba30, 0x3f4550, 0x3f4620, 0x3f47d0, 0xa419e0, 0xa42f30};

enum class Layer { kFloor, kCeiling };

struct NodeTotals {
    unsigned nodes = 0, subsets = 0, elements = 0, vertices = 0, indices = 0, triangles = 0, draws = 0;
    uint32_t hash = 2166136261u;
    lotgeom::FloorSummary floors;
};

// The dynamic arrays' locks: a whole sector of one pattern is 8 x 8 tiles x 4 triangles x 3 vertices (0x7800 bytes),
// more than the draw fixture's own buffers hold.
constexpr unsigned kLockBytes = 0x8000;
alignas(16) uint8_t gLocks[4][kLockBytes];
uint32_t LockDynamic(drawfx::Fake &self, const uint32_t *) { return drawfx::P(gLocks[&self - lsfx::s.dynamics]); }

// A vertex format's element offsets (slot 15: usage, index), word-aligned and inside the 0x28-byte floor vertex.
uint32_t ElementOffset(drawfx::Fake &, const uint32_t *a) { return (a[0] * 3 + (a[1] & 0xff) * 2) % 8 * 4; }

drawfx::Fake gDeclarations;
uint32_t GiveDeclaration(drawfx::Fake &, const uint32_t *a)
{
    ++lsfx::s.declaration.refs;
    *static_cast<void **>(reinterpret_cast<void *>(uintptr_t(a[2]))) = &lsfx::s.declaration;
    return 1;
}

// The director's GetClassObject (slot 3): a triangle set is made by the side's own factory.
difftest::Context *gCtx = nullptr;
bool gOriginalSide = false;
uint32_t GetClassObject(drawfx::Fake &self, const uint32_t *a)
{
    if (a[0] != kTriangleSetClass) return lsfx::GetClassObject(self, a);
    void **const out = static_cast<void **>(reinterpret_cast<void *>(uintptr_t(a[2])));
    if (gOriginalSide)
        return gCtx->Original<nGZCompGeom::cTriangleSetShape *(__cdecl *)()>(kTriangleSetFactory)()
            ->QueryInterface(a[1], out);
    return nGZCompGeom::cTriangleSetShape::Create()->QueryInterface(a[1], out);
}

void BuildDrawWorld(uint32_t seed, drawfx::Cells &cells)
{
    using lsfx::s;
    lsfx::Build(seed, cells);
    for (drawfx::Fake &f : s.dynamics) f.On(15, &LockDynamic);
    for (drawfx::Fake &f : s.statics) f.value[0] = 1;
    for (drawfx::Fake &f : mgfx::w.formats) f.On(15, &ElementOffset);
    gDeclarations.Reset<devfx::kManager>(830);
    gDeclarations.On(3, &GiveDeclaration);
    s.declaration.On(6, &devfx::IsCreated);
    s.declaration.value[1] = 1;
    cells.Set(devfx::kDeclarationsManagerCell, &gDeclarations);
    mgfx::w.director.On(3, &GetClassObject);
    std::memset(gLocks, 0xcd, sizeof gLocks);
}

// The pattern a quadrant of the level shows on a layer, or null: the floor where the world has one, the ceiling where
// the second layer names a pattern other than the empty one.
const char *PatternAt(cIWorldDB *world, const WorldTile &tile, Layer layer)
{
    if (layer == Layer::kFloor)
        return world->HasFloor(&tile, tile.segments, false) ? world->GetFloorPatternName(&tile).text : nullptr;
    const char *const name = world->GetFloorPatternNameB(&tile).text;
    const char *const empty = world->GetEmptyPatternName().text;
    return name && *name && !(empty && std::strcmp(name, empty) == 0) ? name : nullptr;
}

// The node filled from the loaded world as the game's floors fill theirs (cFloor::SetTile, cFloorManager's rebuild of a
// level): each quadrant's pattern in its sector's subset with its rotation, then every corner's elevation.
void FillFromWorld(cIFloorGeometryNode *floor, cIWorldDB *world, int32_t level, Layer layer)
{
    floor->Initialize(layer == Layer::kCeiling);
    floor->SetGrid(level, world->GetWidth(), world->GetHeight());
    for (int32_t x = world->GetMinX(); x <= world->GetMaxX(); ++x)
        for (int32_t y = world->GetMinY(); y <= world->GetMaxY(); ++y)
            for (int quadrant = 0; quadrant < 4; ++quadrant) {
                const auto bit = int8_t(1 << quadrant);
                const WorldTile tile{x, y, level, bit, {}};
                const char *const pattern = PatternAt(world, tile, layer);
                if (!pattern) continue;
                char subset[256];
                std::snprintf(subset, sizeof subset, "%sTile_%s_sector_%d_%d",
                              layer == Layer::kFloor ? "floor" : "ceiling", pattern, int(x >> kSectorShift),
                              int(y >> kSectorShift));
                const FloorTileMask mask{x, y, level, uint8_t(bit), {}};
                const uint32_t rotation =
                    layer == Layer::kFloor ? world->GetFloorRotation(&tile) : world->GetFloorRotationB(&tile);
                floor->AddTiles(&mask, subset, uint16_t(rotation));
            }
    for (int32_t x = world->GetMinX(); x <= world->GetMaxX() + 1; ++x)
        for (int32_t y = world->GetMinY(); y <= world->GetMaxY() + 1; ++y) {
            const WorldTile corner{x, y, level, 0, {}};
            const int32_t at[3] = {x, y, level};
            floor->SetTileHeight(at, world->GetElevation(&corner));
        }
}

// Everything the node holds, through the layout: the subsets, grid, elements, bounds and collision mesh.
void NoteNode(cFloorGeometryNode *node, NodeTotals &totals)
{
    std::vector<uint32_t> words;
    for (const auto &[name, subset] : node->mSubsetMap) {
        sgfx::NoteText("subset", name.c_str());
        ++totals.subsets;
        totals.vertices += unsigned(subset.mVertices.size());
        totals.indices += unsigned(subset.mIndices.size());
        words.insert(words.end(), {uint32_t(subset.mVertices.size()), uint32_t(subset.mIndices.size()),
                                   uint32_t(subset.mFirstVertex.size()), uint32_t(subset.mFree.size()), subset.mLifted,
                                   uint32_t(uint16_t(subset.mOrientation))});
        mgfx::Bits(words, subset.mVertices.data(), uint32_t(subset.mVertices.size() * sizeof(nTSSG::FloorVertex)));
        words.insert(words.end(), subset.mIndices.begin(), subset.mIndices.end());
        for (const auto &[triangle, first] : subset.mFirstVertex)
            words.insert(words.end(), {uint32_t(triangle.x), uint32_t(triangle.y), uint32_t(triangle.quadrant), first});
    }
    mgfx::EmitChunks("subsets", words);

    words.clear();
    // SetGrid leaves the centre points of the last row and column unset (heap contents on either side).
    const int32_t stride = (std::max)(node->mColumnStride, 1);
    const int32_t width = int32_t(node->mGrid.size()) / stride - 1, height = stride / 2 - 1;
    for (int32_t k = 0; k < int32_t(node->mGrid.size()); ++k) {
        const bool centre = k % 2 != 0;
        if (centre && (k / stride >= width || k % stride / 2 >= height)) continue;
        mgfx::Bits(words, &node->mGrid[size_t(k)], sizeof(nTSSG::FloorGridPoint));
    }
    mgfx::EmitChunks("grid", words);

    words.clear();
    for (const auto &element : node->mElements) {
        ++totals.elements;
        lsfx::NoteCellText("element", element.mName.mCell.mValue);
        words.insert(words.end(), {element.mPrepared, element.mGroup, element.mPrimitiveType, element.mFirstIndex,
                                   element.mBaseVertex, element.mStateBlockBaseVertex, element.mStride0,
                                   element.mStride1, element.mPrimitiveCount, uint32_t(element.mIndices.size())});
        words.insert(words.end(), element.mIndices.begin(), element.mIndices.end());
    }
    for (const auto &entry : node->mSubsets) {
        lsfx::NoteCellText("element subset", entry.first.mCell.mValue);
        words.push_back(entry.second);
    }
    for (const auto &record : node->mRecords)
        words.insert(words.end(), {record.mVertexCount, record.mBaseVertex, record.mStream1Start});
    mgfx::EmitChunks("elements", words);

    words.clear();
    words.push_back(uint32_t(node->mBoundingBoxes.size()));
    words.push_back(uint32_t(node->mBounds.size()));
    for (const auto &box : node->mBoundingBoxes) mgfx::Bits(words, &box, sizeof box);
    mgfx::EmitChunks("bounding boxes", words);

    words.clear();
    if (cITriangleSetShape *const mesh = node->mShape.mPtr) {
        const nGZCompGeom::cTriangleSetData *const data = mesh->GetTriangleSet();
        words.push_back(uint32_t(data->mVertexEnd - data->mVertexBegin));
        words.push_back(uint32_t(data->mIndexEnd - data->mIndexBegin));
        totals.triangles += words.back() / 3;
        for (const auto *v = data->mVertexBegin; v != data->mVertexEnd; ++v) mgfx::Bits(words, v, sizeof *v);
        words.insert(words.end(), data->mIndexBegin, data->mIndexEnd);
    }
    mgfx::EmitChunks("collision mesh", words);
}

// Every element drawn as the render context draws it: Render fills the dynamic arrays, Begin sets the device's streams
// (each device and array call is in the fixture's log), and the vertices and indices written follow.
void DrawNode(cFloorGeometryNode *node, nGZSceneGraph::cIGeometryRender *render, NodeTotals &totals)
{
    for (uint32_t i = 0; i < uint32_t(node->mElements.size()); ++i) {
        std::memset(gLocks, 0xcd, sizeof gLocks);
        for (drawfx::Fake &array : lsfx::s.dynamics) array.value[1] = 0;
        const uint32_t first = render->Render(i, lsfx::Context(), 0, 0);
        drawfx::Note("first index", first);
        if (first == kNothingDrawn) continue;
        ++totals.draws;
        render->Begin(i, lsfx::Context(), first);
        std::vector<uint32_t> words;
        mgfx::Bits(words, gLocks, sizeof gLocks);
        while (!words.empty() && words.back() == 0xcdcdcdcd) words.pop_back();
        mgfx::EmitChunks("drawn", words);
    }
}

} // namespace lotfloor

using namespace lotgeom_test;

DIFF_TEST(LotGeometry_WorldDB, 0xd0fb30)
{
    // Also reached: the constructor 0xd0b6c0, Init 0xd0e6b0 and Shutdown 0xd133c0 on the original side.
    const std::wstring path = LotPackagePath();
    if (path.empty() || !gLot.Load(path)) {
        std::printf("  lot geometry: no saved lot (local\\userdata-baseline G001 lot %u): skipped\n", unsigned(kLotNumber));
        return;
    }
    lotfx::Scope scope;
    const census::Db &db = census::Load();
    Blob results[2];
    lotgeom::WorldSummary summary[2];
    census::Hits hits[2];
    for (int side = 0; side < 2; ++side) {
        const bool ours = side == 1;
        Wire();
        scope.globals.Set(svcfx::kPersistCell, &F(kPersist));
        Blob &b = results[side];
        LoadedWorld loaded;
        if (!loaded.Make(ctx, ours)) return;
        // Init, Load, the world's queries and Shutdown under the census, less lotfx's stand-ins (kStandIns).
        std::optional<census::Armed> armed;
        armed.emplace(db, uintptr_t(GameAddress<void>(0)), hits[side], kStandIns);
        loaded.Load(b, scope.globals);
        DumpWorld(b, loaded.world, summary[side]);
        LoadedWorld::TakeEvents(b);
        loaded.Close(scope.globals);
        armed.reset();
        svcfx::gRanges.clear();
    }
    ++ctx.cases;
    if (results[0] != results[1]) {
        size_t at = 0;
        while (at < results[0].size() && at < results[1].size() && results[0][at] == results[1][at]) ++at;
        char text[160];
        std::snprintf(text, sizeof text, "stage 1: world database load differs at word %u of %u / %u (%#x vs %#x)",
                      unsigned(at), unsigned(results[0].size()), unsigned(results[1].size()),
                      at < results[0].size() ? results[0][at] : 0u, at < results[1].size() ? results[1][at] : 0u);
        ctx.Fail(text);
    }
    census::Print("lot geometry stage 1 (world database)", census::Measure(db, hits[0], hits[1]), db, 0);
    CheckReach(ctx, db, hits[1], 1);
    const lotgeom::WorldSummary &s = summary[1];
    std::printf("  lot geometry summary: lot %u world %ux%u levels %u floors %u hash %08x (original %08x)\n",
                unsigned(kLotNumber), s.width, s.height, s.levels, s.floors, s.hash, summary[0].hash);
}

DIFF_TEST(LotGeometry_FloorScene, lotfloor::kFloorFactory)
{
    using namespace lotfloor;
    // Also reached on the original side, through the node's faces: AddTiles and AddTile 0x2f0710, SetTileHeight
    // 0x2efc4d, Render 0x2f17a0.
    const std::wstring path = LotPackagePath();
    if (path.empty() || !gLot.Load(path)) {
        std::printf("  lot geometry: no saved lot (local\\userdata-baseline G001 lot %u): skipped\n", unsigned(kLotNumber));
        return;
    }
    lotfx::Scope scope;
    const census::Db &db = census::Load();
    std::vector<uint32_t> skip = kStandIns;
    skip.insert(skip.end(), std::begin(kDrawStandIns), std::end(kDrawStandIns));

    // Each side's own world, loaded as in stage 1 (whose test compares the load).
    Wire();
    scope.globals.Set(svcfx::kPersistCell, &F(kPersist));
    LoadedWorld worlds[2];
    for (int side = 0; side < 2; ++side) {
        Blob ignored;
        if (!worlds[side].Make(ctx, side == 1)) return;
        worlds[side].Load(ignored, scope.globals);
    }
    const int32_t lowest = worlds[1].world->GetMinLevel();
    const int32_t levels = worlds[1].world->GetMaxLevel() - lowest;

    census::Hits hits[2];
    NodeTotals totals[2];
    {
        mgfx::Scope drawing;
        gCtx = &ctx;
        drawfx::Cells worldCells;
        // A case per level and layer.
        sgfx::CheckSides(
            ctx, "lot floors", unsigned(levels) * 2,
            [](uint32_t seed, drawfx::Cells &cells) { BuildDrawWorld(seed, cells); },
            [&](bool original, std::mt19937 &) {
                const int side = original ? 0 : 1;
                const unsigned at = totals[side].nodes++;
                const int32_t level = lowest + int32_t(at / 2);
                const Layer layer = at % 2 ? Layer::kCeiling : Layer::kFloor;
                cIWorldDB *const world = worlds[side].world;
                worldCells.Set(worldsvc::kWorldDbCell, world);
                worldCells.Set(kOtherWorldCell, world);
                gOriginalSide = original;
                svcfx::gEv.clear();

                census::Armed armed(db, uintptr_t(GameAddress<void>(0)), hits[side], skip);
                cIFloorGeometryNode *const floor =
                    original ? ctx.Original<cIFloorGeometryNode *(__cdecl *)()>(kFloorFactory)()
                             : cFloorGeometryNode::Create();
                uint8_t *const base = reinterpret_cast<uint8_t *>(floor) - kFloorFace;
                drawfx::AddRange(base, cFloorGeometryNode::kSize, sgfx::kNodeTag);
                auto *const node = static_cast<cFloorGeometryNode *>(lsfx::NodeOf(base));
                node->mIndexBase = kUnsetMember; // the two members the constructor leaves unset
                node->mLevel = kUnsetMember;
                floor->AddRef();

                FillFromWorld(floor, world, level, layer);
                lsfx::NodeOf(base)->Rebuild();
                NoteNode(node, totals[side]);
                lotgeom::AddFloor(*node, totals[side].floors);
                DrawNode(node, reinterpret_cast<nGZSceneGraph::cIGeometryRender *>(base + kRenderFace), totals[side]);
                floor->Release();

                // What the node asked the world's helpers (stage 1's fakes).
                mgfx::EmitChunks("world helpers", svcfx::gEv);
                svcfx::gEv.clear();
                if (sgfx::gPool.size == sgfx::Pool::kMax) ctx.Fail("the string pool fake is full");
                for (const drawfx::Call &call : drawfx::gLog)
                    for (uint32_t word : call.words) totals[side].hash = (totals[side].hash ^ word) * 16777619u;
            });
        mgfx::w.manager.Drop();
    }
    for (LoadedWorld &w : worlds) w.Close(scope.globals);
    svcfx::gRanges.clear();

    census::Print("lot geometry stage 2 (floor geometry)", census::Measure(db, hits[0], hits[1]), db, 0);
    CheckReach(ctx, db, hits[1], 2);
    const NodeTotals &t = totals[1];
    if (!t.subsets || !t.vertices || !t.triangles || !t.draws) ctx.Fail("stage 2: an empty floor scene");
    std::printf("  lot geometry floors: lot %u geometry nodes %u subsets %u elements %u vertices %u indices %u mesh "
                "triangles %u draws %u hash %08x (original %08x)\n",
                unsigned(kLotNumber), t.nodes, t.subsets, t.elements, t.vertices, t.indices, t.triangles, t.draws,
                t.hash, totals[0].hash);
    std::printf("  lot geometry floors: triangles %u hash %08x (original %u, %08x)\n", t.floors.triangles, t.floors.hash,
                totals[0].floors.triangles, totals[0].floors.hash);
}
