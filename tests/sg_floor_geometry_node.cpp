// nTSSG::cFloorGeometryNode (lane 261208q, src/sg/cFloorGeometryNode.cpp, src/sg/cFloorGeometryBuild.cpp) against the
// original. The world is the light snow node's (tests/sg_light_snow_fixture.h: the merged fixture's graphic system,
// device, director, listeners and formats; the world DB, light maps, vertex formats manager, static arrays, the render
// context and its dynamic arrays; WithGroundHeight 0x7dddc0 stood in) with what this node asks besides: the world's
// elevation (slot 62), the ground height 0x7e4680 (stood in on both sides: hashes of the point), and the geometry
// library's triangle sets (factory 0x196560, the original's on both sides) from the director for class 0xfcfe5320.
//
//   SG_Floor_Construct  the factory 0x2eefc0 (constructor 0x2ec310 inside), the constructor on a raw buffer with the
//                       destructor 0x2ec890 or the deleting destructor 0x2ecf10 (every flag shape), over filled members.
//   SG_Floor_Faces      QueryInterface 0x2ef820 through all seven faces and direct, GetTypeInfo 0x2f1b20, Write 0x2f1ee0,
//                       Read (the shared body 0x2ef8a0 on the original side, through each side's own vtable), AddRef /
//                       Release, GetTerrainData 0x2ecf86.
//   SG_Floor_Ops        Initialize 0x2ef160 / InitializeDefault 0x2ef140, SetGrid 0x2f0320, then a random script of
//                       AddTiles 0x2f0220 (AddTile 0x2f0710, DetailCorners 0x2f1d40), RemoveTiles 0x2ef960 (RemoveTile
//                       0x2efa00), SetTileHeight 0x2efc4d, SetThickness 0x2f02cf (BuildThickShape 0x2ee7c0,
//                       CompactSubsets 0x2edff0, RebuildIndices 0x2ee460), Clear 0x2edf60, Update 0x2f1bc0, Rebuild
//                       0x2edb30 (BuildShape 0x2ecfa0, BuildElements 0x2ed3e0, MakeDeviceBuffers 0x2edcb0 with hardware
//                       processing, ValidateIndices 0x2f1c30), MarkTilesChanged 0x2ef410, ClearChanged 0x2edfc6, the
//                       terrain face (GetGrid 0x2ef0d0, GetCellsBound 0x2ef040, GetBound 0x2ef0b0), IsSupported 0x2eeed0,
//                       Render 0x2f17a0 and Begin 0x2eef60; each through the interface or the hook entry, the helpers
//                       direct.
//
// Narrowings (as the game's callers keep them): tiles and corners inside the grid SetGrid made, a lot of 1-4 x 1-4
// tiles at the world's corner 0; Render asked for elements built for a subset, one in six times just after all that
// subset's tiles were removed (the missing-subset path). The helpers called direct only in states their callers leave:
// MakeDeviceBuffers with elements built (both sides end by checking indices against the first element) and
// ValidateIndices likewise, also straight after Rebuild and over elements and indices made to disagree (primitive
// counts, base vertices, indices at the vertex-count edge; put back after); BuildShape only on a floor that is not
// thick (Rebuild's rule; over a thick shape a later SetTileHeight writes the grid's vertices past the plain shape on
// both sides). A static floor drives Begin only: its Render hands the call to cGeometryNode::Render (verified on its
// own), which needs device formats this fixture has none of, as with IsSupported. Create fails for one seed in eight
// per array. IsSupported on a static floor without resources only with the low byte clear: it hands that to
// cGeometryNode::IsSupported (verified on its own), whose device-format walk this fixture has no formats for. The
// format's element offsets (slot 15) are per-seed word-aligned values that keep each field inside the 0x28-byte vertex.
// Bool arguments on the hook path sometimes carry junk above the low byte, as the game's callers leave them;
// GetTerrainData's entry is also called with a nonzero vtordisp word (a derived node mid-construction). SetGrid leaves
// the centre points of the last row and column unset (heap contents on either side); those odd slots (i >= width or j
// >= height) are masked, also after SetTileHeight writes some of them. SG_Floor_Ops runs 600 cases.
#include "sg_light_snow_fixture.h"

#include <algorithm>

#include "compgeom/TriangleSet.h"
#include "sg/cFloorGeometryNode.h"
#include "sg/cGeometryDataContainerClass.h"
#include "world/WorldHeights.h"
#include "vt_pairs.h"

namespace {

using namespace lsfx;
using namespace nGZSceneGraph;
using nGZCompGeom::cITriangleSetShape;
using nTSSG::cFloorGeometryNode;
using nTSSG::cFloorSubset;
using nTSSG::FloorTileMask;
using nTSSG::FloorTriangle;
using Self = cFloorGeometryNode;
using F = nTSSG::cFloorGeometryNodeAdapters;

constexpr uint32_t kFloorFactory = 0x2eefc0;
constexpr uint32_t kFloorSize = Self::kSize;
constexpr uint32_t kFloorFace = 0x194;
constexpr uint32_t kTriangleSetClass = 0xfcfe5320;
const char *const kNames[] = {"floor_wood", "floor_tile", "sfloor_raised", "carpet"};
// The vertex declarations manager (cell 0x10caa28) IsSupported asks for a dynamic floor's declaration: the render
// world's declaration (created), or none for a quarter of the seeds.
Fake gDeclarations;
bool gNoDeclaration = false;
uint32_t GiveDeclaration(Fake &, const uint32_t *a)
{
    if (gNoDeclaration) return 0;
    ++s.declaration.refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = &s.declaration;
    return 1;
}

// The format's element offsets (slot 15) a lifted subset's Render places the fields at: a per-seed word-aligned
// offset for each (usage, index) that leaves the widest field (12 bytes) inside the 0x28-byte vertex.
uint32_t gOffsetSalt = 0;
uint32_t OffsetAny(Fake &, const uint32_t *a) { return Hash(22, {gOffsetSalt, a[0], a[1] & 0xff}) % 8 * 4; }

difftest::Context *gCtx = nullptr;

// ---- the world DB with the elevation ----
constexpr std::array<Slot, 101> MakeFloorWorldSlots()
{
    auto s = MakeWorldSlots();
    s[62] = {1, Ret::Float, true, "GetElevation", "W3"};
    return s;
}
constexpr auto kFloorWorldSlots = MakeFloorWorldSlots();
constexpr drawfx::Iface kFloorWorld{"WorldDB", 101, kFloorWorldSlots.data(), false, drawfx::kTestTable};

uint32_t Elevation(Fake &, const uint32_t *a)
{
    const uint32_t *t = Words(a[0]);
    drawfx::Note("elevation at", {t[0], t[1], t[2]});
    return std::bit_cast<uint32_t>(float(int(Hash(20, {t[0], t[1], t[2]}) % 65) - 16) / 8.0f);
}

double __cdecl StandGroundHeight(const nTSWorld::WorldPoint *point)
{
    const uint32_t *w = reinterpret_cast<const uint32_t *>(point);
    drawfx::Note("ground height at", {w[0], w[1], w[2]});
    return double(int(Hash(21, {w[0], w[1], w[2]}) % 97) - 48) / 16.0;
}

// ---- the triangle sets ----
std::vector<cITriangleSetShape *> gMeshes;
uint32_t MeshIndex(const void *mesh)
{
    if (!mesh) return 0xfffffffeu;
    for (size_t i = 0; i < gMeshes.size(); ++i)
        if (gMeshes[i] == mesh) return uint32_t(i);
    return 0xffffu;
}
uint32_t Director(Fake &self, const uint32_t *a)
{
    if (a[0] != kTriangleSetClass) return GetClassObject(self, a);
    cIGZUnknown *u = gCtx->Original<cIGZUnknown *(__cdecl *)()>(0x196560)();
    void **const out = reinterpret_cast<void **>(uintptr_t(a[2]));
    const bool ok = u->QueryInterface(a[1], out);
    auto *mesh = static_cast<cITriangleSetShape *>(*out);
    mesh->AddRef(); // the test's own, so a released mesh can still be read
    difftest::NotCounted quiet;
    gMeshes.push_back(mesh);
    return ok;
}
void ReleaseMeshes()
{
    for (cITriangleSetShape *m : gMeshes) m->Release();
    difftest::NotCounted quiet;
    gMeshes.clear();
}
void MeshWords(std::vector<uint32_t> &words, cITriangleSetShape *mesh)
{
    words.push_back(MeshIndex(mesh));
    if (!mesh) return;
    const nGZCompGeom::cTriangleSetData *data = mesh->GetTriangleSet();
    words.push_back(uint32_t(data->mVertexEnd - data->mVertexBegin));
    words.push_back(uint32_t(data->mIndexEnd - data->mIndexBegin));
    for (const auto *v = data->mVertexBegin; v != data->mVertexEnd; ++v) mgfx::Bits(words, v, sizeof *v);
    for (const uint16_t *i = data->mIndexBegin; i != data->mIndexEnd; ++i) words.push_back(*i);
}

// ---- the build ----
void FloorBuild(uint32_t seed, drawfx::Cells &cells)
{
    lsfx::Build(seed, cells);
    std::mt19937 rng(seed * 747796405u + 3);
    s.width = 1 + rng() % 4;
    s.height = 1 + rng() % 4;
    s.minX = s.minY = 0;
    s.maxX = s.width - 1;
    s.maxY = s.height - 1;
    s.world.Reset<kFloorWorld>(800);
    s.world.Returns(39, &s.partitions);
    s.world.Returns(100, &s.support);
    s.world.On(57, &ByteTile);
    s.world.On(62, &Elevation);
    for (unsigned slot : {75u, 76u, 77u, 78u, 91u, 92u})
        s.world.Returns(slot, std::bit_cast<uint32_t>(float(int(rng() % 801) - 400) / 4.0f));
    s.world.Returns(81, uint32_t(s.minX));
    s.world.Returns(82, uint32_t(s.minY));
    s.world.Returns(83, uint32_t(s.maxX));
    s.world.Returns(84, uint32_t(s.maxY));
    s.world.Returns(85, uint32_t(s.width));
    s.world.Returns(86, uint32_t(s.height));
    cells.Set(0x10cc298, &s.world); // the other world cache (0x20e0b2: SetGrid)
    gDeclarations.Reset<devfx::kManager>(830);
    gDeclarations.On(3, &GiveDeclaration);
    gNoDeclaration = rng() % 4 == 0;
    s.declaration.On(6, &devfx::IsCreated);
    s.declaration.value[1] = rng() % 4 != 0;
    cells.Set(devfx::kDeclarationsManagerCell, &gDeclarations);
    gOffsetSalt = rng();
    // The static arrays' Create fails for an eighth of the seeds each (MakeDeviceBuffers' two throws).
    for (Fake &f : s.statics) f.value[0] = rng() % 8 != 0;
    for (Fake &f : mgfx::w.formats) f.On(15, &OffsetAny);
    mgfx::w.director.On(3, &Director);
    sgfx::gReader.fake.Settle<23, 1>("u");
    sgfx::gReader.fake.Settle<24, 2>("ua");
    sgfx::gReader.fake.On(24, &sgfx::detail::ReaderRef);
    for (const char *t : kNames) sgfx::gPool.Handle(t);
    difftest::NotCounted quiet;
    gMeshes.clear();
}

struct FloorScope {
    Scope base;
    shape::StandIn groundHeight{0x7e4680u, &worldheights::GroundHeightAt, &StandGroundHeight};
};

// ---- the node ----
inline Self *FloorOf(void *base) { return static_cast<Self *>(NodeOf(base)); }
nTSSG::cIFloorGeometryNode *FloorFace(uint8_t *base)
{
    return reinterpret_cast<nTSSG::cIFloorGeometryNode *>(base + kFloorFace);
}
nTSSG::cITerrainData *TerrainFace(uint8_t *base) { return reinterpret_cast<nTSSG::cITerrainData *>(base + 0x12c); }
cIGeometryRender *Render(uint8_t *base) { return reinterpret_cast<cIGeometryRender *>(base + 0x40); }
cIGZPersistSerializableReferent *Persist(uint8_t *base)
{
    return reinterpret_cast<cIGZPersistSerializableReferent *>(base + 8);
}
cISGResource *Resource(uint8_t *base) { return static_cast<cISGResource *>(NodeOf(base)); }
constexpr uint32_t kFaces[] = {0x00, 0x08, 0x14, 0x40, 0x12c, kFloorFace, 0x19c};
cIGZUnknown *FaceOf(uint8_t *base, unsigned via) { return reinterpret_cast<cIGZUnknown *>(base + kFaces[via % 7]); }

uint32_t FloorRole(uint32_t word)
{
    if (!word) return 0;
    const uint32_t *col = reinterpret_cast<const uint32_t *const *>(uintptr_t(word))[-1];
    const char *name = reinterpret_cast<const char *>(uintptr_t(col[3])) + 8;
    static const char *const kRoles[] = {"cFloorGeometryNode@nTSSG@@", "cGeometryNode@nGZSceneGraph@@",
                                         "cIFloorGeometryNode@nTSSG@@", "cISGResource@nGZSceneGraph@@",
                                         "cITerrainData@nTSSG@@"};
    for (uint32_t i = 0; i < 5; ++i)
        if (std::strlen(name) > 4 && std::strcmp(name + 4, kRoles[i]) == 0) return ((i + 1) << 16) | col[1];
    return 0xffff0000u | col[1];
}

// Each word's kind: the cGeometryNode part as the snow node's, then this class's members.
constexpr char kFloorKinds[] = "xuxauxuu"      // +0x00 .. +0x1c
                               "uuuu"          // +0x20 the part's key
                               "xuah"          // +0x30 vbptr, name, segment, flags
                               "xau"           // +0x40 render face, subsets head, size
                               "uuuvvuuuuuu"   // +0x4c render info
                               "vvvvvv"        // +0x78 elements, +0x84 records
                               "uvua"          // +0x90 .. +0x9c
                               "vvvvvv"        // +0xa0 records24, +0xac bounds
                               "aaaa"          // +0xb8 .. +0xc4
                               "vvvvvv"        // +0xc8 listeners, +0xd4 parts
                               "a"             // +0xe0 container
                               "uuuu"          // +0xe4 key
                               "vvvvvvvvvvvv"  // +0xf4 .. +0x118 vectors
                               "uh"            // +0x124 flags, ready bytes
                               "x"             // +0x12c the terrain face
                               "bu"            // +0x130 raised, level
                               "u"             // +0x138 thick, the three changed flags
                               "a"             // +0x13c format
                               "vu"            // +0x140 subset map
                               "vu"            // +0x148 tiles
                               "m"             // +0x150 shape
                               "vu"            // +0x154 changed triangles
                               "a"             // +0x15c declaration
                               "bu"            // +0x160 dynamic, index base
                               "vvv"           // +0x168 grid
                               "vvv"           // +0x174 texcoords
                               "uuuu"          // +0x180 strides, z range
                               "uxux";         // +0x190 vtordisp, face, vtordisp, face
static_assert(sizeof(kFloorKinds) - 1 == kFloorSize / 4, "a kind per word");

void FloorWords(const char *label, const uint8_t *node)
{
    std::vector<uint32_t> words;
    const uint32_t *word = reinterpret_cast<const uint32_t *>(node);
    for (unsigned k = 0; k < kFloorSize / 4; ++k) {
        switch (kFloorKinds[k]) {
        case 'u': words.push_back(word[k]); break;
        case 'a': words.push_back(Ptr(word[k])); break;
        case 'm': words.push_back(MeshIndex(reinterpret_cast<const void *>(uintptr_t(word[k])))); break;
        case 'h': words.push_back(word[k] & 0xffff); break;
        case 'b': words.push_back(word[k] & 0xff); break;
        case 'v': words.push_back(word[k] != 0); break;
        default: break;
        }
    }
    const int32_t *vbtable = *reinterpret_cast<const int32_t *const *>(node + 0x30);
    words.insert(words.end(), {uint32_t(vbtable[0]), uint32_t(vbtable[1]), uint32_t(vbtable[2])});
    for (uint32_t off : kFaces) words.push_back(FloorRole(*reinterpret_cast<const uint32_t *>(node + off)));
    mgfx::EmitChunks(label, words);
}

// The members through the layout.
void FloorContents(const char *label, uint8_t *node)
{
    Self *const n = FloorOf(node);
    std::vector<uint32_t> words;
    for (const auto &entry : n->mSubsetMap) {
        sgfx::NoteText("subset", entry.first.c_str());
        const cFloorSubset &g = entry.second;
        words.insert(words.end(), {uint32_t(g.mVertices.size()), uint32_t(g.mIndices.size()),
                                   uint32_t(g.mFirstVertex.size()), uint32_t(g.mFree.size()), g.mChanged, g.mLifted,
                                   uint32_t(uint16_t(g.mOrientation))});
        mgfx::Bits(words, g.mVertices.data(), uint32_t(g.mVertices.size() * sizeof(nTSSG::FloorVertex)));
        for (uint16_t i : g.mIndices) words.push_back(i);
        for (const auto &t : g.mFirstVertex) words.insert(words.end(), {uint32_t(t.first.x), uint32_t(t.first.y),
                                                                        uint32_t(t.first.quadrant), t.second});
        words.insert(words.end(), g.mFree.begin(), g.mFree.end());
    }
    words.push_back(0xeeee);
    for (const auto &t : n->mTiles) {
        words.insert(words.end(), {uint32_t(t.first.x), uint32_t(t.first.y), uint32_t(t.first.quadrant)});
        sgfx::NoteText("tile", t.second.c_str());
    }
    words.push_back(0xeeee);
    for (int32_t i : n->mChangedTriangles) words.push_back(uint32_t(i));
    words.push_back(0xeeee);
    // The grid: SetGrid leaves the centre points of the last row and column unset (heap contents on either side).
    for (size_t k = 0; k < n->mGrid.size(); ++k) {
        const int32_t stride = n->mColumnStride > 0 ? n->mColumnStride : 1;
        const int32_t i = int32_t(k) / stride, j = (int32_t(k) % stride) / 2;
        const int32_t width = int32_t(n->mGrid.size()) / stride - 1, height = stride / 2 - 1;
        if (k % 2 && (i >= width || j >= height)) words.push_back(0xdddd);
        else mgfx::Bits(words, &n->mGrid[k], sizeof(nTSSG::FloorGridPoint));
    }
    words.push_back(0xeeee);
    mgfx::Bits(words, n->mTexcoords.data(), uint32_t(n->mTexcoords.size() * sizeof(nTSSG::FloorTexcoord)));
    words.push_back(0xeeee);
    for (const auto &e : n->mElements) {
        for (unsigned k = 0; k < 13; ++k) words.push_back(k == 3 ? Ptr(ElementWords(e)[3]) : ElementWords(e)[k]);
        words.insert(words.end(), {e.mPrepared, e.mGroup, uint32_t(e.mIndices.size()), e.mPrimitiveType, e.mFirstIndex});
        words.insert(words.end(), {e.mBaseVertex, e.mStateBlockBaseVertex, e.mStride0, e.mStride1});
        words.insert(words.end(), e.mIndices.begin(), e.mIndices.end());
        for (const auto &r : e.mRefs) words.push_back(Ptr(r.mPtr));
        NoteCellText("element name", e.mName.mCell.mValue);
    }
    words.push_back(0xeeee);
    for (const auto &entry : n->mSubsets) {
        NoteCellText("subset cell", entry.first.mCell.mValue);
        words.push_back(entry.second);
    }
    words.push_back(0xeeee);
    for (const auto &r : n->mRecords) words.insert(words.end(), {Ptr(r.mRef.mPtr), r.mVertexCount, r.mBaseVertex, r.mStream1Start});
    words.push_back(0xeeee);
    for (const auto &r : n->mBoundingBoxes) mgfx::Bits(words, &r, sizeof r);
    for (const auto &b : n->mBounds) words.push_back(MeshIndex(b.mPtr));
    words.insert(words.end(), InfoWords(n->mRenderInfo), InfoWords(n->mRenderInfo) + 11);
    words.push_back(0xeeee);
    MeshWords(words, n->mShape.mPtr);
    mgfx::EmitChunks(label, words);
}

void FloorRefs(const char *label)
{
    NoteRefs(label);
    drawfx::Note("meshes", uint32_t(gMeshes.size()));
}

using FloorFactory = nTSSG::cIFloorGeometryNode *(__cdecl *)();
uint8_t *FloorMake(difftest::Context &ctx, bool original)
{
    nTSSG::cIFloorGeometryNode *face = original ? ctx.Original<FloorFactory>(kFloorFactory)() : Self::Create();
    uint8_t *const base = reinterpret_cast<uint8_t *>(face) - kFloorFace;
    drawfx::AddRange(base, kFloorSize, sgfx::kNodeTag);
    gNode = base;
    FloorOf(base)->mIndexBase = 0x1b1b1b1b; // the two members the constructor leaves unset
    FloorOf(base)->mLevel = 0x1b1b1b1b;
    drawfx::Note("count", {CountOf(base), face->AddRef()});
    return base;
}
void FloorDrop(uint8_t *base)
{
    difftest::FreeRecorder freed;
    const uint32_t r = FaceOf(base, 5)->Release();
    gNode = nullptr;
    freed.Stop();
    size_t sizes[256];
    const size_t n = freed.SortedSizes(sizes, 256);
    drawfx::Call c;
    c.note = "freed";
    c.words.push_back(r);
    for (size_t i = 0; i < n; ++i) c.words.push_back(uint32_t(sizes[i]));
    drawfx::gLog.push_back(std::move(c));
    FloorRefs("fake refs");
    sgfx::gPool.NoteCounts();
    sgfx::gResources.NoteRefs();
}

// A tile mask in the grid: (x, y), the level, 1-4 quadrant bits (junk in the pad bytes).
FloorTileMask RandomMask(std::mt19937 &rng, int32_t level)
{
    FloorTileMask m{};
    m.x = int32_t(rng() % uint32_t(s.width));
    m.y = int32_t(rng() % uint32_t(s.height));
    m.level = level;
    m.mask = uint8_t(rng() % 3 == 0 ? 0xf : 1u << (rng() % 4));
    if (rng() % 4 == 0) m.mask |= uint8_t(1u << (rng() % 4));
    m.pad[0] = uint8_t(rng());
    return m;
}

// A bool argument as the game's callers pass it: only the low byte set, the rest of the register whatever it held.
template <class Rng> uint32_t HighJunk(Rng &rng) { return rng() % 2 ? uint32_t(rng()) & ~0xffu : 0u; }

// The node set up as the game's floor does: Initialize, SetGrid over the world's lot.
void Setup(uint8_t *base, std::mt19937 &rng, bool original, difftest::Context &ctx)
{
    using InitFn = void(__fastcall *)(void *, void *, uint32_t);
    using GridFn = void(__fastcall *)(void *, void *, int32_t, int32_t, int32_t);
    void *const face = FloorFace(base);
    const bool raised = rng() % 3 == 0;
    if (rng() % 2) (original ? ctx.Original<InitFn>(0x2ef160) : &F::Initialize)(face, nullptr, (raised ? 1u : 0u) | HighJunk(rng));
    else FloorFace(base)->Initialize(raised);
    const int32_t level = int32_t(rng() % 3);
    if (rng() % 2) (original ? ctx.Original<GridFn>(0x2f0320) : &F::SetGrid)(face, nullptr, level, s.width, s.height);
    else FloorFace(base)->SetGrid(level, s.width, s.height);
}

void AddSome(uint8_t *base, std::mt19937 &rng, unsigned count)
{
    for (unsigned k = 0; k < count; ++k) {
        const FloorTileMask m = RandomMask(rng, FloorOf(base)->mLevel);
        FloorFace(base)->AddTiles(&m, kNames[rng() % 4], 1u << (rng() % 4));
    }
}

} // namespace

DIFF_TEST(SG_Floor_Construct, kFloorFactory)
{
    FloorScope scope;
    gCtx = &ctx;
    using Construct = Self *(__fastcall *)(Self *, void *, uint32_t);
    using Destruct = void(__fastcall *)(Self *, void *);
    using Deleting = Self *(__fastcall *)(Self *, void *, uint32_t);
    static constexpr uint32_t kFlags[] = {0, 1, 2, 3, 0x80000000, 0x80000001, 0xfffffffe, 0xffffffff};
    unsigned modes[3] = {};
    sgfx::CheckSides(ctx, "construct", 160, FloorBuild, [&](bool original, std::mt19937 &rng) {
        const unsigned mode = rng() % 3;
        drawfx::Note("mode", mode);
        if (!original) ++modes[mode];
        uint8_t *base = nullptr;
        if (mode == 0) {
            nTSSG::cIFloorGeometryNode *face = original ? ctx.Original<FloorFactory>(kFloorFactory)() : Self::Create();
            base = reinterpret_cast<uint8_t *>(face) - kFloorFace;
            face->AddRef(); // the factory's answer holds no count
        } else {
            base = static_cast<uint8_t *>(std::malloc(kFloorSize));
            std::memset(base, 0, kFloorSize);
            const Construct construct = original ? ctx.Original<Construct>(0x2ec310) : &F::Construct;
            Self *r = construct(reinterpret_cast<Self *>(base), nullptr, 1);
            drawfx::Note("constructed", P(r) - P(base));
        }
        drawfx::AddRange(base, kFloorSize, sgfx::kNodeTag);
        gNode = base;
        FloorOf(base)->mIndexBase = 0x1b1b1b1b; // the two members the constructor leaves unset
        FloorOf(base)->mLevel = 0x1b1b1b1b;
        FloorWords("built", base);
        FloorContents("built", base);
        if (rng() % 2) {
            Setup(base, rng, original, ctx);
            AddSome(base, rng, rng() % 6);
            if (rng() % 2) FloorFace(base)->SetThickness(true);
            if (rng() % 2) NodeOf(base)->Rebuild();
        }
        FloorContents("filled", base);

        drawfx::gLog.reserve(drawfx::gLog.size() + 256);
        shape::DeleteRecorder deletes;
        bool keep = true;
        if (mode == 1) {
            const Destruct destruct = original ? ctx.Original<Destruct>(0x2ec890) : &F::Destruct;
            deletes.Begin();
            destruct(reinterpret_cast<Self *>(base), nullptr);
            deletes.End();
        } else if (mode == 2) {
            uint32_t flags = kFlags[rng() % 8];
            drawfx::Note("flags", flags);
            const Deleting deleting = original ? ctx.Original<Deleting>(0x2ecf10) : &F::DeletingDestruct;
            deletes.Begin();
            Self *r = deleting(reinterpret_cast<Self *>(base), nullptr, flags);
            deletes.End();
            drawfx::Note("deleted", P(r) - P(base));
            keep = !(flags & 1);
        } else {
            deletes.Begin();
            drawfx::Note("release", FaceOf(base, rng() % 7)->Release());
            deletes.End();
            keep = false;
        }
        gNode = nullptr;
        NoteDeletes(deletes, base);
        if (deletes.Overflowed()) ctx.Fail("mode %u: more than %d deletes", mode, shape::DeleteRecorder::kMax);
        if (deletes.Deleted(base) == keep) ctx.Fail("mode %u: the node %s", mode, keep ? "deleted" : "kept");
        if (keep) {
            for (uint32_t off : kFaces) drawfx::Note("role after", FloorRole(*reinterpret_cast<const uint32_t *>(base + off)));
            std::free(base);
        }
        deletes.Release();
        FloorRefs("fake refs");
        ReleaseMeshes();
        sgfx::gPool.NoteCounts();
        sgfx::gResources.NoteRefs();
    });
    mgfx::w.manager.Drop();
    if (modes[0] < 30 || modes[1] < 30 || modes[2] < 30) ctx.Fail("modes %u %u %u", modes[0], modes[1], modes[2]);
}

DIFF_TEST(SG_Floor_Faces, 0x2ef820)
{
    FloorScope scope;
    gCtx = &ctx;
    using QiFn = bool(__fastcall *)(Self *, void *, uint32_t, void **);
    using InfoFn = cPersistTypeInfo *(__fastcall *)(void *, void *, cPersistTypeInfo *);
    using WriteFn = void(__fastcall *)(void *, void *, ifaces::cIGZPersistWriter *);
    using TerrainFn = nTSSG::cITerrainData *(__fastcall *)(void *, void *);
    unsigned ops[7] = {};
    sgfx::CheckSides(ctx, "faces", 120, FloorBuild, [&](bool original, std::mt19937 &rng) {
        uint8_t *const base = FloorMake(ctx, original);
        static constexpr uint32_t kGameTables[] = {0xdb6d50, 0xdb6e20, 0xdb6e40, 0xdb6e78, 0xdb6ea0, 0xdb6ebc, 0xdb6f00};
        for (unsigned k = 0; k < 7; ++k)
            if (!vtpair::IsTableOf(*reinterpret_cast<const uint32_t *>(base + kFaces[k]),
                                   original ? vtpair::Side::Original : vtpair::Side::Ours, kGameTables[k]))
                ctx.Fail("%s side: the face at +0x%x does not store table 0x%x", original ? "original" : "our", kFaces[k],
                         kGameTables[k]);
        NodeOf(base)->mKey.type = 0x1000 + rng() % 0x100;
        ++mgfx::w.container.refs;
        NodeOf(base)->mContainer.mPtr = reinterpret_cast<decltype(NodeOf(base)->mContainer.mPtr)>(&mgfx::w.container);
        if (rng() % 2) Setup(base, rng, original, ctx);
        for (int step = 0; step < 12; ++step) {
            const unsigned op = rng() % 7, via = rng() % 7;
            if (!original) ++ops[op];
            drawfx::Note("op", {op, via});
            char mark[32];
            std::snprintf(mark, sizeof mark, "step %d, op %u", step, op);
            sgfx::MarkStep(ctx, mark);
            switch (op) {
            case 0:
            case 1: { // QueryInterface through a face, or the hook entry
                static constexpr uint32_t kIids[] = {nTSSG::cIFloorGeometryNode::kIid,
                                                     cIGeometryNode::kIid,
                                                     cGeometryNode::kIidRender,
                                                     cGeometryNode::kIidUncounted,
                                                     cIObjectGraphNode::kIid,
                                                     cISGResource::kIid,
                                                     cGZPersistResource::kIid,
                                                     0xb230f328,
                                                     0xb230f32a,
                                                     sgfx::kIidTree,
                                                     1,
                                                     0x12345678,
                                                     0x8bcf8334};
                const uint32_t iid = kIids[rng() % 13];
                const bool noOut = rng() % 8 == 0;
                void *out = nullptr;
                const uint32_t before = CountOf(base);
                bool r;
                if (op == 0) r = FaceOf(base, via)->QueryInterface(iid, noOut ? nullptr : &out);
                else r = (original ? ctx.Original<QiFn>(0x2ef820) : &F::QueryInterface)(FloorOf(base), nullptr, iid,
                                                                                        noOut ? nullptr : &out);
                drawfx::Note("qi", {iid, uint8_t(r), out ? uint32_t(static_cast<uint8_t *>(out) - base) : 0xffffffffu,
                                    CountOf(base) - before});
                if (out && CountOf(base) != before) drawfx::Note("released", static_cast<cIGZUnknown *>(out)->Release());
                break;
            }
            case 2:
                drawfx::Note("addref", FaceOf(base, via)->AddRef());
                drawfx::Note("release", FaceOf(base, via + 1)->Release());
                break;
            case 3: {
                cPersistTypeInfo info;
                if (via % 2) {
                    const InfoFn fn = original ? ctx.Original<InfoFn>(0x2f1b20) : &F::GetTypeInfo;
                    drawfx::Note("type out", uint8_t(fn(Persist(base), nullptr, &info) == &info));
                } else {
                    info = Resource(base)->GetTypeInfo();
                }
                sgfx::NoteTypeInfo("type", &info);
                if (info.mName) info.mName->Release();
                break;
            }
            case 4: {
                drawfx::gLog.reserve(drawfx::gLog.size() + 64);
                shape::DeleteRecorder deletes;
                mgfx::gWriteDeletes = &deletes;
                deletes.Begin();
                auto *writer = reinterpret_cast<ifaces::cIGZPersistWriter *>(&sgfx::gWriter.fake);
                if (via % 3 == 0) Persist(base)->Write(writer);
                else if (via % 3 == 1) Resource(base)->Write(writer);
                else (original ? ctx.Original<WriteFn>(0x2f1ee0) : &F::Write)(Persist(base), nullptr, writer);
                deletes.End();
                mgfx::gWriteDeletes = nullptr;
                NoteDeletes(deletes, base);
                break;
            }
            case 5: { // Read: the floor's type info, then cGeometryNode's record (versions 9-12: no parts)
                sgfx::Reader &r = sgfx::gReader;
                r.versionCount = r.versionAt = r.wordCount = r.wordAt = r.refCount = r.refAt = r.textCount = r.textAt = 0;
                mgfx::w.container.Settle<55, 0>();
                r.Version(rng() % 4);
                r.Version(9 + rng() % 4);
                r.Version(4); // the object-graph part
                r.Word(0);
                r.Text(rng() % 2 ? "alpha" : "");
                r.Version(rng() % 3); // the cSGResource part
                r.Text(rng() % 3 ? "floor_gmnd" : "");
                r.Word(rng() % 2);
                r.Ref(&mgfx::w.container); // the container (read from version 5 on)
                auto *reader = reinterpret_cast<ifaces::cIGZPersistReader *>(&r.fake);
                if (via % 2) Persist(base)->Read(reader);
                else Resource(base)->Read(reader);
                drawfx::Note("read", {r.wordAt, r.refAt, r.textAt, r.versionAt});
                r.NoteNames();
                break;
            }
            default: { // the terrain data, through the face or the hook entry
                nTSSG::cITerrainData *t;
                if (via % 2) t = FloorFace(base)->GetTerrainData();
                else {
                    // A derived node mid-construction has a nonzero vtordisp word before the face; the entry must
                    // adjust by it: pass face + d with d in the word before it (other fields, put back afterwards).
                    uint8_t *face = reinterpret_cast<uint8_t *>(FloorFace(base));
                    int32_t d = rng() % 2 ? -4 * int32_t(1 + rng() % 3) : 0, saved; // d < 0: never over the face itself
                    std::memcpy(&saved, face - 4 + d, 4);
                    int32_t back = d;
                    std::memcpy(face - 4 + d, &back, 4);
                    t = (original ? ctx.Original<TerrainFn>(0x2ecf86) : &F::GetTerrainData)(face + d, nullptr);
                    std::memcpy(face - 4 + d, &saved, 4);
                }
                drawfx::Note("terrain at", uint32_t(reinterpret_cast<uint8_t *>(t) - base));
                break;
            }
            }
        }
        FloorWords("after", base);
        FloorDrop(base);
        ReleaseMeshes();
    });
    mgfx::w.manager.Drop();
    for (unsigned k = 0; k < 7; ++k)
        if (ops[k] < 40) ctx.Fail("op %u hit %u times", k, ops[k]);
}

// ValidateIndices over elements and indices that disagree: each element's triangle count moved by one or its first
// vertex put anywhere, and a few indices set to land just under, at or past the vertex count, half of them at an
// element's first index. The elements and the index lock are put back afterwards on both sides.
template <class Rng, class Check> void MismatchedIndexCheck(nTSSG::cFloorGeometryNode *self, Rng &rng, Check check)
{
    const uint32_t count = (std::min<uint32_t>)(s.statics[1].value[2] / 2, kIndexLockEntries);
    const uint32_t vertexCount = s.statics[0].value[2] / nTSSG::cFloorGeometryNode::kVertexStride;
    std::vector<std::pair<uint32_t, uint32_t>> kept;
    std::vector<uint32_t> starts;
    uint32_t limit = 0;
    for (auto &e : self->mElements) {
        kept.emplace_back(e.mPrimitiveCount, e.mBaseVertex);
        if (rng() % 2) e.mPrimitiveCount = uint32_t((std::max)(0, int(e.mPrimitiveCount) + int(rng() % 3) - 1));
        if (rng() % 2) e.mBaseVertex = vertexCount ? rng() % vertexCount : 0;
        starts.push_back(limit);
        limit += e.mPrimitiveCount * 3;
    }
    const std::vector<uint16_t> lock(s.indexLock, s.indexLock + count);
    for (unsigned n = rng() % 4; count && n--;) {
        uint32_t i = rng() % count;
        if (rng() % 2) {
            const uint32_t start = starts[rng() % starts.size()];
            if (start < count) i = start;
        }
        uint32_t at = 0, base = 0; // the element that index belongs to, stepping as the check does
        for (auto &e : self->mElements) {
            at += e.mPrimitiveCount * 3;
            base = e.mBaseVertex;
            if (i < at) break;
        }
        s.indexLock[i] = uint16_t(vertexCount - base + rng() % 3 - 1);
    }
    try {
        check();
    } catch (const char *e) {
        sgfx::NoteText("mismatch thrown", e);
    }
    std::copy(lock.begin(), lock.end(), s.indexLock);
    for (size_t k = 0; k < kept.size(); ++k) {
        self->mElements[k].mPrimitiveCount = kept[k].first;
        self->mElements[k].mBaseVertex = kept[k].second;
    }
}

// The floor's script. Ops: 0 AddTiles, 1 RemoveTiles, 2 SetTileHeight, 3 SetThickness, 4 Clear, 5 Update, 6 Rebuild,
// 7 MarkTilesChanged, 8 ClearChanged, 9 the terrain face, 10 IsSupported / Render / Begin, 11 a helper direct,
// 12 InitializeDefault / Initialize, 13 SetGrid again.
DIFF_TEST(SG_Floor_Ops, 0x2f0220)
{
    FloorScope scope;
    gCtx = &ctx;
    using FaceFn = void(__fastcall *)(void *, void *);
    using FlagFn = void(__fastcall *)(void *, void *, uint32_t);
    using TilesFn = void(__fastcall *)(void *, void *, const FloorTileMask *, const char *, uint32_t);
    using RemoveFn = void(__fastcall *)(void *, void *, const FloorTileMask *);
    using HeightFn = void(__fastcall *)(void *, void *, const int32_t *, float);
    using MarkFn = void(__fastcall *)(void *, void *, const std::vector<FloorTileMask> *);
    using GridFn = void(__fastcall *)(void *, void *, const float **, const float **, const float **, int32_t *, int32_t *);
    using CellsFn = void(__fastcall *)(void *, void *, const int32_t *, nGZCompGeom::BoundBox *);
    using BoundFn = void(__fastcall *)(void *, void *, nGZCompGeom::BoundBox *);
    using SupportedFn = bool(__fastcall *)(void *, void *, uint32_t);
    using RenderFn = uint32_t(__fastcall *)(void *, void *, uint32_t, cGeometryRenderContext *, uint32_t, uint32_t);
    using BeginFn = void(__fastcall *)(void *, void *, uint32_t, cGeometryRenderContext *, uint32_t);
    using HelperFn = void(__fastcall *)(Self *, void *);
    using CornersFn = void(__fastcall *)(Self *, void *, uint32_t, const FloorTriangle *, nGZCompGeom::Vec3 *);
    using TileFn = void(__fastcall *)(Self *, void *, const FloorTriangle *);
    using AddTileFn = void(__fastcall *)(Self *, void *, const FloorTriangle *, const char *, uint32_t);
    unsigned ops[14][2] = {}, helpers[11] = {}, drawn = 0, missing = 0, mismatched = 0;
    sgfx::CheckSides(ctx, "ops", 600, FloorBuild, [&](bool original, std::mt19937 &rng) {
        uint8_t *const base = FloorMake(ctx, original);
        Self *const self = FloorOf(base);
        void *const face = FloorFace(base);
        void *const terrain = TerrainFace(base);
        if (rng() % 2) NodeOf(base)->AddListener(reinterpret_cast<nGZEvent::cIAbstractBehavior *>(&mgfx::w.listeners[0]));
        ++s.declaration.refs;
        self->mDeclaration.mPtr = reinterpret_cast<nGZGraphic4::cIVertexDeclarationDX *>(&s.declaration);
        Setup(base, rng, original, ctx);
        if (rng() % 2 == 0) self->mDynamic = false; // hardware processing: the device buffers
        AddSome(base, rng, rng() % 8);
        FloorContents("set up", base);
        for (int step = 0; step < 14; ++step) {
            const unsigned op = rng() % 14;
            const bool hook = rng() % 2 != 0;
            if (!original) ++ops[op][hook];
            drawfx::Note("op", {op, hook});
            char mark[32];
            std::snprintf(mark, sizeof mark, "step %d, op %u", step, op);
            sgfx::MarkStep(ctx, mark);
            switch (op) {
            case 0: {
                const FloorTileMask m = RandomMask(rng, self->mLevel);
                const char *name = kNames[rng() % 4];
                const uint32_t orientation = 1u << (rng() % 4);
                if (hook) (original ? ctx.Original<TilesFn>(0x2f0220) : &F::AddTiles)(face, nullptr, &m, name, orientation);
                else FloorFace(base)->AddTiles(&m, name, orientation);
                break;
            }
            case 1: {
                const FloorTileMask m = RandomMask(rng, self->mLevel);
                if (hook) (original ? ctx.Original<RemoveFn>(0x2ef960) : &F::RemoveTiles)(face, nullptr, &m);
                else FloorFace(base)->RemoveTiles(&m);
                break;
            }
            case 2: {
                const int32_t corner[3] = {int32_t(rng() % uint32_t(s.width + 1)), int32_t(rng() % uint32_t(s.height + 1)),
                                           self->mLevel};
                const float height = float(int(rng() % 65) - 16) / 4.0f;
                if (hook) (original ? ctx.Original<HeightFn>(0x2efc4d) : &F::SetTileHeight)(face, nullptr, corner, height);
                else FloorFace(base)->SetTileHeight(corner, height);
                break;
            }
            case 3: {
                const bool thick = rng() % 2 != 0;
                if (hook) (original ? ctx.Original<FlagFn>(0x2f02cf) : &F::SetThickness)(face, nullptr, thick | HighJunk(rng));
                else FloorFace(base)->SetThickness(thick);
                break;
            }
            case 4:
                if (hook) (original ? ctx.Original<FaceFn>(0x2edf60) : &F::Clear)(face, nullptr);
                else FloorFace(base)->Clear();
                break;
            case 5:
                if (hook) (original ? ctx.Original<FaceFn>(0x2f1bc0) : &F::Update)(face, nullptr);
                else FloorFace(base)->Update();
                break;
            case 6:
                if (hook) (original ? ctx.Original<HelperFn>(0x2edb30) : &F::Rebuild)(self, nullptr);
                else NodeOf(base)->Rebuild();
                // The index check over the buffers just made, the elements and indices made to disagree.
                if (!self->mDynamic && !self->mElements.empty() && self->mIndexArray.mPtr && self->mVertexArray.mPtr && rng() % 2) {
                    if (!original) ++mismatched;
                    MismatchedIndexCheck(self, rng, [&] {
                        (original ? ctx.Original<HelperFn>(0x2f1c30) : &F::ValidateIndices)(self, nullptr);
                    });
                }
                break;
            case 7: {
                std::vector<FloorTileMask> tiles;
                for (unsigned k = rng() % 4; k > 0; --k) tiles.push_back(RandomMask(rng, self->mLevel));
                if (hook) (original ? ctx.Original<MarkFn>(0x2ef410) : &F::MarkTilesChanged)(face, nullptr, &tiles);
                else FloorFace(base)->MarkTilesChanged(&tiles);
                break;
            }
            case 8:
                if (hook) (original ? ctx.Original<FaceFn>(0x2edfc6) : &F::ClearChanged)(face, nullptr);
                else FloorFace(base)->ClearChanged();
                break;
            case 9: {
                const unsigned which = rng() % 3;
                drawfx::Note("terrain op", which);
                if (which == 0) {
                    const float *v = nullptr, *tc = nullptr;
                    const float *nrm = reinterpret_cast<const float *>(uintptr_t(0x5a5a5a58)); // GetGrid clears it
                    int32_t cs = 0x5a5a, rs = 0x5a5a;
                    if (hook) (original ? ctx.Original<GridFn>(0x2ef0d0) : &F::GetGrid)(terrain, nullptr, &v, &nrm, &tc, &cs, &rs);
                    else TerrainFace(base)->GetGrid(&v, &nrm, &tc, &cs, &rs);
                    drawfx::Note("grid", {uint32_t(v == reinterpret_cast<const float *>(self->mGrid.data())),
                                          uint32_t(nrm == nullptr), Ptr(P(nrm)),
                                          uint32_t(tc == reinterpret_cast<const float *>(self->mTexcoords.data())),
                                          uint32_t(cs), uint32_t(rs)});
                } else {
                    nGZCompGeom::BoundBox box;
                    std::memset(&box, 0x77, sizeof box);
                    if (which == 1) {
                        const int32_t cells[4] = {int32_t(rng() % uint32_t(s.width)), int32_t(rng() % uint32_t(s.height)),
                                                  int32_t(rng() % uint32_t(s.width + 1)), int32_t(rng() % uint32_t(s.height + 1))};
                        if (hook) (original ? ctx.Original<CellsFn>(0x2ef040) : &F::GetCellsBound)(terrain, nullptr, cells, &box);
                        else TerrainFace(base)->GetCellsBound(cells, &box);
                    } else {
                        if (hook) (original ? ctx.Original<BoundFn>(0x2ef0b0) : &F::GetBound)(terrain, nullptr, &box);
                        else TerrainFace(base)->GetBound(&box);
                    }
                    std::vector<uint32_t> words;
                    mgfx::Bits(words, &box, sizeof box);
                    mgfx::EmitChunks("bound", words);
                }
                break;
            }
            case 10: {
                uint32_t what = rng() % 3 == 0 ? rng() : rng() % 4;
                // A static floor hands this to cGeometryNode::IsSupported (verified on its own), whose device-format walk
                // this fixture has no formats for: only the questions it answers before the walk.
                if (!self->mDynamic && !self->mResourcesReady) what &= ~0xffu;
                const bool r = hook ? (original ? ctx.Original<SupportedFn>(0x2eeed0) : &F::IsSupported)(base + 0x40, nullptr, what)
                                    : Render(base)->IsSupported(what);
                drawfx::Note("supported", {what, uint8_t(r)});
                if (self->mElements.empty()) break;
                if (!self->mDynamic) { // a static floor's draw: cGeometryNode::Begin (verified on its own) only
                    const uint32_t index = rng() % uint32_t(self->mElements.size()), from = rng() % 100;
                    if (hook) (original ? ctx.Original<BeginFn>(0x2eef60) : &F::Begin)(base + 0x40, nullptr, index, Context(), from);
                    else Render(base)->Begin(index, Context(), from);
                    break;
                }
                const uint32_t index = rng() % uint32_t(self->mElements.size());
                // Only an element whose subset is still there (as the game draws it: elements rebuilt with the subsets).
                const int pooled = sgfx::gPool.Index(NodeOf(base)->mElements[index].mName.mCell.mValue);
                const char *name = pooled >= 0 ? sgfx::gPool.texts[pooled].c_str() : "";
                if (self->mSubsetMap.find(name) == self->mSubsetMap.end() && rng() % 4) break;
                // Now and then the element's subset dropped first, its tiles all removed (RemoveTile direct, each side
                // its own) before the elements are rebuilt: Render's answer for a subset that is gone.
                if (rng() % 6 == 0 && self->mSubsetMap.count(name)) {
                    std::vector<FloorTriangle> gone;
                    for (const auto &t : self->mTiles)
                        if (t.second == name) gone.push_back(t.first);
                    for (const FloorTriangle &t : gone) (original ? ctx.Original<TileFn>(0x2efa00) : &F::RemoveTile)(self, nullptr, &t);
                }
                for (Fake &d : s.dynamics) d.value[1] = rng() % 64;
                const uint32_t flag = rng() % 2 ? rng() : 0;
                uint32_t first;
                if (hook) first = (original ? ctx.Original<RenderFn>(0x2f17a0) : &F::Render)(base + 0x40, nullptr, index, Context(), 0, flag);
                else first = Render(base)->Render(index, Context(), 0, flag);
                drawfx::Note("first", first);
                if (!original) ++(first != 0xffffffff ? drawn : missing);
                std::vector<uint32_t> words;
                mgfx::Bits(words, s.dynamicLock[1], 0x400);
                mgfx::Bits(words, s.dynamicLock[3], 0x100);
                mgfx::EmitChunks("drawn", words);
                const uint32_t from = rng() % 2 ? first : rng() % 100;
                if (hook && rng() % 2)
                    (original ? ctx.Original<BeginFn>(0x2eef60) : &F::Begin)(base + 0x40, nullptr, index, Context(), from);
                else Render(base)->Begin(index, Context(), from);
                break;
            }
            case 11: { // a helper direct (each side its own)
                const unsigned which = rng() % 11;
                drawfx::Note("helper", which);
                if (!original) ++helpers[which];
                static constexpr uint32_t kRvas[] = {0x2ecfa0, 0x2ed3e0, 0x2edcb0, 0x2edff0, 0x2ee460, 0x2ee7c0, 0x2f1c30};
                static constexpr HelperFn kOurs[] = {&F::BuildShape,     &F::BuildElements,  &F::MakeDeviceBuffers,
                                                     &F::CompactSubsets, &F::RebuildIndices, &F::BuildThickShape,
                                                     &F::ValidateIndices};
                if (which < 7) {
                    // The device buffers: hardware processing only, and (as Rebuild calls them) with elements built,
                    // since both sides end by checking the indices against the first element.
                    if (which == 2 && (self->mDynamic || self->mElements.empty())) break;
                    // The plain shape only on a floor that is not thick (Rebuild's rule): over a thick floor's shape it
                    // leaves SetTileHeight writing the grid's vertices past the smaller plain shape on both sides.
                    if (which == 0 && self->mThick) break;
                    if (which == 6 && (self->mDynamic || self->mElements.empty() || !self->mIndexArray.mPtr || !self->mVertexArray.mPtr)) break; // after MakeDeviceBuffers
                    try {
                        (original ? ctx.Original<HelperFn>(kRvas[which]) : kOurs[which])(self, nullptr);
                        // The index check on its own over the buffers just made, the elements as they stand (perhaps
                        // older than the subsets): its later elements and both throws.
                        if (which == 2 && self->mIndexArray.mPtr && self->mVertexArray.mPtr)
                            (original ? ctx.Original<HelperFn>(kRvas[6]) : kOurs[6])(self, nullptr);
                    } catch (const char *e) {
                        sgfx::NoteText("thrown", e);
                    }
                    // And once more over elements and indices made to disagree (both restored after): first vertices
                    // anywhere, a triangle more or fewer, and indices at the vertex count's edge (often at an element's
                    // first index), so that both throws and each step to the next element decide the outcome.
                    if (which == 2 && self->mIndexArray.mPtr && self->mVertexArray.mPtr && rng() % 2 && (original || ++mismatched))
                        MismatchedIndexCheck(self, rng, [&] { (original ? ctx.Original<HelperFn>(kRvas[6]) : kOurs[6])(self, nullptr); });
                } else if (which == 7) {
                    const FloorTriangle t{int32_t(rng() % 9) - 2, int32_t(rng() % 9) - 2, int32_t(rng() % 4)};
                    nGZCompGeom::Vec3 out[3];
                    std::memset(out, 0x55, sizeof out);
                    static constexpr uint32_t kOrient[] = {1, 2, 4, 8, 0, 3, 0x10002, 0xffff0008};
                    (original ? ctx.Original<CornersFn>(0x2f1d40) : &F::DetailCorners)(self, nullptr, kOrient[rng() % 8], &t, out);
                    std::vector<uint32_t> words;
                    mgfx::Bits(words, out, sizeof out);
                    mgfx::EmitChunks("corners", words);
                } else {
                    const FloorTriangle t{int32_t(rng() % uint32_t(s.width)), int32_t(rng() % uint32_t(s.height)),
                                          int32_t(rng() % 4)};
                    if (which == 8) (original ? ctx.Original<TileFn>(0x2efa00) : &F::RemoveTile)(self, nullptr, &t);
                    else (original ? ctx.Original<AddTileFn>(0x2f0710) : &F::AddTile)(self, nullptr, &t, kNames[rng() % 4],
                                                                                      1u << (rng() % 4));
                }
                break;
            }
            case 12:
                if (rng() % 2) {
                    if (hook) (original ? ctx.Original<FaceFn>(0x2ef140) : &F::InitializeDefault)(face, nullptr);
                    else FloorFace(base)->InitializeDefault();
                } else {
                    const bool raised = rng() % 2 != 0;
                    if (hook) (original ? ctx.Original<FlagFn>(0x2ef160) : &F::Initialize)(face, nullptr, raised | HighJunk(rng));
                    else FloorFace(base)->Initialize(raised);
                }
                break;
            default: {
                using SetGridFn = void(__fastcall *)(void *, void *, int32_t, int32_t, int32_t);
                const int32_t level = int32_t(rng() % 3);
                if (hook) (original ? ctx.Original<SetGridFn>(0x2f0320) : &F::SetGrid)(face, nullptr, level, s.width, s.height);
                else FloorFace(base)->SetGrid(level, s.width, s.height);
                break;
            }
            }
            FloorWords("step", base);
            FloorContents("step", base);
        }
        FloorRefs("refs");
        FloorDrop(base);
        ReleaseMeshes();
    });
    mgfx::w.manager.Drop();
    for (unsigned k = 0; k < 14; ++k)
        if (ops[k][0] < 30 || ops[k][1] < 30) ctx.Fail("op %u hit %u / %u times", k, ops[k][0], ops[k][1]);
    for (unsigned k = 0; k < 11; ++k)
        if (helpers[k] < 20) ctx.Fail("helper %u hit %u times", k, helpers[k]);
    if (drawn < 40) ctx.Fail("drawn %u", drawn);
    if (missing < 6) ctx.Fail("missing subset drawn %u", missing);
    if (mismatched < 40) ctx.Fail("mismatched index checks %u", mismatched);
}

// Our seven compiler tables, paired with the game's (SG_Floor_Faces checks each face of a node of ours stores its pair).
extern "C" const uint8_t ts2_cFloorGeometryNode_vftable;
extern "C" const uint8_t ts2_cFloorGeometryNode_persist_vftable;
extern "C" const uint8_t ts2_cFloorGeometryNode_resource_vftable;
extern "C" const uint8_t ts2_cFloorGeometryNode_render_vftable;
extern "C" const uint8_t ts2_cFloorGeometryNode_terrain_vftable;
extern "C" const uint8_t ts2_cFloorGeometryNode_floor_vftable;
extern "C" const uint8_t ts2_cFloorGeometryNode_sgresource_vftable;
#pragma comment(linker, "/alternatename:_ts2_cFloorGeometryNode_vftable=??_7cFloorGeometryNode@nTSSG@@6B?$cAbstractBehaviorTypeST@VcIGeometryNode@nGZSceneGraph@@UcGeometryNodeBehaviorTraits@2@@nGZEvent@@@")
#pragma comment(linker, "/alternatename:_ts2_cFloorGeometryNode_persist_vftable=??_7cFloorGeometryNode@nTSSG@@6BcIGZPersistSerializableReferent@@@")
#pragma comment(linker, "/alternatename:_ts2_cFloorGeometryNode_resource_vftable=??_7cFloorGeometryNode@nTSSG@@6BcGZPersistResource@@@")
#pragma comment(linker, "/alternatename:_ts2_cFloorGeometryNode_render_vftable=??_7cFloorGeometryNode@nTSSG@@6BcGeometryNode@nGZSceneGraph@@@")
#pragma comment(linker, "/alternatename:_ts2_cFloorGeometryNode_terrain_vftable=??_7cFloorGeometryNode@nTSSG@@6BcITerrainData@1@@")
#pragma comment(linker, "/alternatename:_ts2_cFloorGeometryNode_floor_vftable=??_7cFloorGeometryNode@nTSSG@@6BcIFloorGeometryNode@1@@")
#pragma comment(linker, "/alternatename:_ts2_cFloorGeometryNode_sgresource_vftable=??_7cFloorGeometryNode@nTSSG@@6BcISGResource@nGZSceneGraph@@@")
namespace {
const vtpair::Entry kFloorPairs[] = {
    {"cFloorGeometryNode", 0xdb6d50, [] { return static_cast<const void *>(&ts2_cFloorGeometryNode_vftable); }},
    {"cFloorGeometryNode_persist", 0xdb6e20, [] { return static_cast<const void *>(&ts2_cFloorGeometryNode_persist_vftable); }},
    {"cFloorGeometryNode_resource", 0xdb6e40, [] { return static_cast<const void *>(&ts2_cFloorGeometryNode_resource_vftable); }},
    {"cFloorGeometryNode_render", 0xdb6e78, [] { return static_cast<const void *>(&ts2_cFloorGeometryNode_render_vftable); }},
    {"cFloorGeometryNode_terrain", 0xdb6ea0, [] { return static_cast<const void *>(&ts2_cFloorGeometryNode_terrain_vftable); }},
    {"cFloorGeometryNode_floor", 0xdb6ebc, [] { return static_cast<const void *>(&ts2_cFloorGeometryNode_floor_vftable); }},
    {"cFloorGeometryNode_sgresource", 0xdb6f00, [] { return static_cast<const void *>(&ts2_cFloorGeometryNode_sgresource_vftable); }},
};
REGISTER_VT_PAIRS(kFloorPairs);
} // namespace
