// Differential tests of the terrain's overlay geometry (lane 261113b, scenegraph row LTO2; src/sg/cTerrainOverlayGeometry.h),
// on the shared fixture of tests/sg_overlay_geometry_fakes.h. Each side builds its own geometry (the image's constructor
// on a block of 0xc0 bytes filled with 0xa5, or ours through the hook's adapter) and calls the image's functions by RVA or
// our hooked entry points with the same raw words.
//
// Compared after every operation: the result, every call the code made (in order; the world's tile arguments by their
// words, the mask argument by its byte, the vertex and index buffers word for word), the object's words (pointers as
// records; the message-id set's keys in order; each mask vector as its presence, size, capacity and words), the fakes'
// counts.
//
//   OverlayGeometry_TerrainConstruct           0x3ae5d0, the object it leaves (the five message ids), then the deleting
//                                              destructor 0x3aebb0 with flags 0
//   OverlayGeometry_TerrainDeletingDestructor  0x3aebb0, flags 0-3 with garbage high bits, masks empty or not, helper /
//                                              declaration / format held or not: the deletes in order with their sizes
//   OverlayGeometry_TerrainBuildMasks          DoMessage 0x3af130 (on the message face) and BuildMasks 0x3b1a40: worlds of
//                                              0-40 x 0-40 tiles (0 x n too), masks of any earlier size, tile lists with
//                                              tiles on and off the level, outside the world on every side (negative
//                                              words), segments with the high bit set, the world's answers with garbage
//                                              high bytes
//   OverlayGeometry_TerrainRender              Render 0x3b0b30 (both settings answers, the snow byte 0 / 1 / 0x80 / 0xff)
//                                              and RenderSnow 0x3b1150 called directly: missing helper / node / empty
//                                              mask, inactive entries, empty and reversed cells, layer bit 0, masks and
//                                              strides at random, grids with NaN, infinities, -0 and denormals
//
// Lane 261113c (rows LTO3, LTO4): the floor's geometry (the image's side built as cFloor 0x291a60 does: the terrain's
// constructor, then vtables 0xdb2b58 / 0xdb2b98) and the neighbourhood terrain's (0x29ed20: the base's constructor, then
// 0xdb308c / 0xdb30cc); ours as their own classes.
//   OverlayGeometry_FloorDestructors          0x291740 alone and 0x291990 with flags 0-3 and garbage high bits: masks
//                                             empty or not (a deck mask over 0x1000 bytes too), held members logged at
//                                             each Release, the deletes in order with their sizes
//   OverlayGeometry_FloorCreateVertexFormat   0x3af070 once or twice, a format held or not: the manager's calls and
//                                             arguments, the members each call and Release sees
//   OverlayGeometry_FloorRender               0x3b0020: every way out counted (40+ each): missing helper / node / mask,
//                                             inactive, empty or reversed cells, null texture coordinates, null grid, no
//                                             triangles, drawn; texture offsets over the position's words; NaN payloads
//   OverlayGeometry_NHoodRender               0x3b0880: missing helper / node, inactive, empty cells, drawn, both spans
//                                             reversed (drawn with nothing written), 40+ each
#include "sg_overlay_geometry_fakes.h"

#include <set>

namespace {

using nTSSG::cTerrainOverlayGeometry;

void *__cdecl Partitions() { return &gPartitions; }

// The terrain geometry's words but the vtables: pointers as records, the message ids in order, each mask as its presence,
// sizes and words, the rest as data.
void NoteTerrain(const char *label, const uint8_t *mem)
{
    difftest::NotCounted bookkeeping;
    drawfx::Call c;
    c.note = label;
    const uint32_t *const w = reinterpret_cast<const uint32_t *>(mem);
    for (unsigned at = 8; at < cTerrainOverlayGeometry::kSize; at += 4) {
        const uint32_t v = w[at / 4];
        switch (at) {
        case 0x44: case 0x4c: case 0x70: case 0x74: case 0x8c: case 0x90:
            c.words.push_back(drawfx::PointerAt(v, [at] { return "terrain geometry word " + std::to_string(at); }));
            break;
        case 0x94: { // the set (MSVC layout, as the image's): its keys in order, then its size
            const auto &ids = *reinterpret_cast<const std::set<uint32_t> *>(mem + 0x94);
            c.words.push_back(v != 0);
            for (const uint32_t id : ids) c.words.push_back(id);
            c.words.push_back(0xfeed);
            break;
        }
        case 0x9c: case 0xa8: {
            const uint32_t *const begin = reinterpret_cast<const uint32_t *>(uintptr_t(w[at / 4]));
            const uint32_t *const end = reinterpret_cast<const uint32_t *>(uintptr_t(w[at / 4 + 1]));
            const uint32_t *const cap = reinterpret_cast<const uint32_t *>(uintptr_t(w[at / 4 + 2]));
            c.words.push_back(begin != nullptr);
            c.words.push_back(uint32_t(end - begin));
            c.words.push_back(uint32_t(cap - begin));
            for (const uint32_t *p = begin; p != end; ++p) c.words.push_back(*p);
            break;
        }
        case 0xa0: case 0xa4: case 0xac: case 0xb0: break;
        default: c.words.push_back(v); break;
        }
    }
    drawfx::gLog.push_back(std::move(c));
}

void NoteTerrainRefs()
{
    drawfx::Note("terrain refs", {uint32_t(gFormat.refs), uint32_t(gDeclPre.refs), uint32_t(gTerrain.refs),
                                  uint32_t(gNode.refs), uint32_t(gSettings.refs), uint32_t(gFramework.refs),
                                  uint32_t(gSnow.refs), uint32_t(gTexture.refs)});
}

cTerrainOverlayGeometry *AsTerrain(uint8_t *mem) { return reinterpret_cast<cTerrainOverlayGeometry *>(mem); }

// The constructor's allocations in order, on both sides: the image's operator new (0x824632) and our ::operator new jump
// here for the recorder's life (inside GameHeap's patch, restored first; blocks from std::malloc, freed by the usual
// deletes). The blocks are read after the constructor, before anything is freed: a set node (0x14 bytes, std::_Tree_node<uint32_t>) shows which id it was made for, so swapping
// two inserts shows even where the tree's shape and colours come out the same.
struct NewRecorder {
    static constexpr int kMax = 16;
    struct Block {
        void *at;
        uint32_t size;
    };
    static inline Block sBlocks[kMax];
    static inline int sCount = 0;
    static inline DWORD sThread = 0;
    static void *__cdecl Take(size_t size)
    {
        void *const block = std::malloc(size ? size : 1);
        if (GetCurrentThreadId() == sThread && sCount < kMax) sBlocks[sCount] = {block, uint32_t(size)};
        if (GetCurrentThreadId() == sThread) ++sCount;
        return block;
    }
    shape::CodePatch image{0x824632u, reinterpret_cast<const void *>(&Take)};
    shape::CodePatch ours{reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                          reinterpret_cast<const void *>(&Take)};
    NewRecorder()
    {
        sCount = 0;
        sThread = GetCurrentThreadId();
    }
    ~NewRecorder() { sThread = 0; }
    // Each allocation's size, then for a set node its nil byte and its key (the header's key is garbage: not read).
    static void Note(const char *label)
    {
        difftest::NotCounted bookkeeping;
        drawfx::Call c;
        c.note = label;
        c.words.push_back(uint32_t(sCount));
        for (int i = 0; i < sCount && i < kMax; ++i) {
            const uint8_t *const b = static_cast<const uint8_t *>(sBlocks[i].at);
            c.words.push_back(sBlocks[i].size);
            if (sBlocks[i].size == 0x14) {
                c.words.push_back(b[0xd]); // _Isnil
                if (!b[0xd]) c.words.push_back(*reinterpret_cast<const uint32_t *>(b + 0x10));
            }
        }
        drawfx::gLog.push_back(std::move(c));
    }
};

void *ConstructTerrain(difftest::Context &ctx, bool original, uint8_t *mem)
{
    return Pick2<CtorFn>(ctx, original, 0x3ae5d0, Code(&Adapters::ConstructTerrain))(mem, nullptr);
}
void DeleteTerrain(difftest::Context &ctx, bool original, void *geometry, uint32_t flags)
{
    Pick2<Fn1>(ctx, original, 0x3aebb0, Code(&Adapters::DeletingDestructorTerrain))(geometry, nullptr, flags);
}

// Masks of `words` words (bits at random, sometimes all or none), the same size both (Render reads both unchecked).
void PokeMasks(uint8_t *mem, std::mt19937 &rng, size_t words)
{
    cTerrainOverlayGeometry *const g = AsTerrain(mem);
    g->mFloorMask.assign(words, 0);
    g->mDeckMask.assign(words, 0);
    const unsigned style = rng() % 6;
    for (size_t i = 0; i < words; ++i) {
        g->mFloorMask[i] = style == 0 ? 0xffffffffu : style == 1 ? 0 : rng();
        g->mDeckMask[i] = style == 2 ? 0xffffffffu : style == 3 ? 0 : rng();
    }
}

// Holds `fake` in the object's word at `at` (counted).
void Hold(uint8_t *mem, uint32_t at, Fake &fake)
{
    At<void *>(P(mem) + at) = &fake;
    ++fake.refs;
}

// --- the floor's and the neighbourhood terrain's (lane 261113c) ---

using nTSSG::cFloorOverlayGeometry;
using nTSSG::cNHoodTerrainOverlayGeometry;

// The floor as cFloor 0x291a60 makes it: the terrain's constructor, then the floor's vtables (the image's on the original
// side); ours as its own class.
void *ConstructFloor(difftest::Context &ctx, bool original, uint8_t *mem)
{
    if (!original) return ::new (mem) cFloorOverlayGeometry;
    void *const geometry = ConstructTerrain(ctx, true, mem);
    At<uint32_t>(P(mem)) = P(GameAddress<void>(0xdb2b58));
    At<uint32_t>(P(mem) + 4) = P(GameAddress<void>(0xdb2b98));
    return geometry;
}
void DeleteFloor(difftest::Context &ctx, bool original, void *geometry, uint32_t flags)
{
    Pick2<Fn1>(ctx, original, 0x291990, Code(&Adapters::DeletingDestructorFloor))(geometry, nullptr, flags);
}

// The neighbourhood terrain's as 0x29ed20 makes it: the base's constructor, then its vtables; ours as its own class.
// Cleaned up by the base's destructor 0x3aea20 (its deleting form is the base's shared one).
void *ConstructNHood(difftest::Context &ctx, bool original, uint8_t *mem)
{
    if (!original) return ::new (mem) cNHoodTerrainOverlayGeometry;
    void *const geometry = ctx.Original<CtorFn>(0x3ae6d0)(mem, nullptr);
    At<uint32_t>(P(mem)) = P(GameAddress<void>(0xdb308c));
    At<uint32_t>(P(mem) + 4) = P(GameAddress<void>(0xdb30cc));
    return geometry;
}
void DestructNHood(difftest::Context &ctx, bool original, void *geometry)
{
    Pick2<Fn0>(ctx, original, 0x3aea20, Code(&Adapters::DestructBase))(geometry, nullptr);
}

// The floor's world: texture coordinates for every grid point (NaNs with payloads, infinities, -0, denormals), the
// texture offset inside the stride (sometimes over the position: the stores' order shows), the data's outs.
void BuildFloor(uint32_t seed, drawfx::Cells &cells)
{
    Build(seed, cells);
    std::mt19937 rng(seed * 2246822519u + 7u);
    for (float &v : gTerrainTexcoords)
        v = rng() % 12 ? Wild(rng)
                       : std::bit_cast<float>(Pick(rng, std::array<uint32_t, 6>{0x7fc00000u, 0x7fa5a5a5u, 0xffc12345u,
                                                                                0x7f800000u, 0x80000000u, 0x00000001u}
                                                              .data(),
                                                   6));
    drawfx::AddRange(gTerrainTexcoords, sizeof gTerrainTexcoords, kTexcoordsTag);
    const uint32_t stride = gFormat.value[kStride];
    gFormat.value[kTexcoordOffset] = rng() % 4 ? 4 * (rng() % ((stride - 8) / 4 + 1)) : gFormat.value[kPosition] + 4 * (rng() % 2);
    if (gFormat.value[kTexcoordOffset] + 8 > stride) gFormat.value[kTexcoordOffset] = stride - 8;
    gTerrain.value[4] = rng() % 5 ? 1 : 2; // the texture coordinates, or null
    gTerrain.value[5] = rng() % 3 == 0;
}

// Render's way out, from what it was handed (the drawn ones told by mPrimitiveCount, set to a sentinel first).
enum FloorPath : unsigned { kMissing, kInactive, kEmpty, kNoTexcoords, kNoGrid, kNoTriangles, kDrawn, kFloorPaths };
const char *const kFloorPathNames[] = {"missing", "inactive", "empty", "no texcoords", "no grid", "no triangles", "drawn"};
constexpr uint32_t kSentinel = 0x5e5e5e5e;

} // namespace

DIFF_TEST(OverlayGeometry_TerrainConstruct, 0x3ae5d0)
{
    GameHeap heap;
    sgfx::CheckSides(ctx, "construct terrain", 16, Build, [&](bool original, std::mt19937 &) {
        uint8_t *const mem = NewBlock(cTerrainOverlayGeometry::kSize);
        void *geometry;
        {
            NewRecorder news;
            geometry = ConstructTerrain(ctx, original, mem);
        }
        NewRecorder::Note("the constructor's allocations");
        drawfx::Note("returned", drawfx::Ptr(geometry));
        NoteTerrain("object", mem);
        DeleteTerrain(ctx, original, geometry, 0);
        NoteTerrainRefs();
        ::operator delete(mem);
        gTable.reset();
    });
}

DIFF_TEST(OverlayGeometry_TerrainDeletingDestructor, 0x3aebb0)
{
    shape::CodePatch gameNew(0x824632, reinterpret_cast<const void *>(&GameNew));
    sgfx::CheckSides(ctx, "deleting terrain", 48, Build, [&](bool original, std::mt19937 &rng) {
        uint8_t *const mem = NewBlock(cTerrainOverlayGeometry::kSize);
        void *const geometry = ConstructTerrain(ctx, original, mem);
        cTerrainOverlayGeometry *const g = AsTerrain(mem);
        if (rng() % 4) g->mFloorMask.assign(1 + rng() % 9, rng());
        if (rng() % 4) g->mDeckMask.assign(1 + rng() % 9, rng());
        if (rng() % 2) Hold(mem, 0x8c, gTerrain);
        if (rng() % 2) Hold(mem, 0x74, gDeclPre);
        if (rng() % 2) Hold(mem, 0x70, gFormat);
        const void *const floor = g->mFloorMask.data();
        const void *const deck = g->mDeckMask.data();
        const uint32_t flags = rng() % 4 | (rng() % 2 ? 0 : rng() & ~3u);
        void *result;
        {
            shape::DeleteRecorder deletes;
            deletes.Begin();
            result = reinterpret_cast<void *>(uintptr_t(
                Pick2<Fn1>(ctx, original, 0x3aebb0, Code(&Adapters::DeletingDestructorTerrain))(geometry, nullptr, flags)));
            deletes.End();
            // Each delete in order: which block (the deck mask, the floor mask, the object, other) and its size.
            drawfx::Call c;
            c.note = "deletes";
            for (int i = 0; i < deletes.Count(); ++i) {
                const void *const block = deletes.At(i).block;
                c.words.push_back(block == deck ? 1 : block == floor ? 2 : block == mem ? 3 : 4);
                c.words.push_back(deletes.At(i).size);
            }
            drawfx::gLog.push_back(std::move(c));
            const bool freed = deletes.Deleted(mem);
            if (!freed) {
                NoteTerrain("object after", mem); // the masks' pointers cleared
                ::operator delete(mem);
            }
        }
        drawfx::Note("returned", drawfx::Ptr(result));
        NoteTerrainRefs();
        gTable.reset();
    });
}

DIFF_TEST(OverlayGeometry_TerrainBuildMasks, 0x3b1a40)
{
    GameHeap heap;
    shape::StandIn world{0x20e0b2u, &GetWorldDB, &WorldDB};
    shape::StandIn partitions{0x20de97u, &GetWallPartitions, &Partitions};
    shape::StandIn freeTiles{0x195720u, MemberAddress(&ServiceBlockVector::FreeBlock), &FreeTiles};
    sgfx::CheckSides(ctx, "build masks", 400, Build, [&](bool original, std::mt19937 &rng) {
        uint8_t *const mem = NewBlock(cTerrainOverlayGeometry::kSize);
        void *const geometry = ConstructTerrain(ctx, original, mem);
        cTerrainOverlayGeometry *const g = AsTerrain(mem);
        static const int32_t levels[] = {0, 1, 2, -1, 0x7fffffff};
        g->mLevel = Pick(rng, levels, 5);
        const unsigned calls = 1 + rng() % 3;
        for (unsigned k = 0; k < calls; ++k) {
            sgfx::MarkStep(ctx, k == 0 ? "call 0" : k == 1 ? "call 1" : "call 2");
            // The world: its size (sometimes 0 either way), its corner, its tiles.
            const int32_t width = rng() % 8 ? int32_t(rng() % 41) : 0;
            const int32_t height = rng() % 8 ? int32_t(rng() % 41) : 0;
            const int32_t minX = int32_t(rng() % 101) - 50, minY = int32_t(rng() % 101) - 50;
            gWorld.Returns(85, uint32_t(width));
            gWorld.Returns(86, uint32_t(height));
            gWorld.Returns(81, uint32_t(minX));
            gWorld.Returns(82, uint32_t(minY));
            gWorld.value[0] = rng();
            gTiles.clear();
            const unsigned tiles = rng() % 6 ? rng() % 60 : 0;
            for (unsigned t = 0; t < tiles; ++t) {
                nTSWorld::WorldTile tile;
                tile.x = minX + int32_t(rng() % uint32_t(width + 5)) - 2;
                tile.y = minY + int32_t(rng() % uint32_t(height + 5)) - 2;
                if (rng() % 16 == 0) tile.x = minX - 1000 + int32_t(rng() % 3000); // far off, either side
                tile.level = rng() % 4 ? g->mLevel : int32_t(uint32_t(Pick(rng, levels, 5)) + rng() % 3);
                static const uint8_t segments[] = {0xf, 0x1, 0x2, 0x4, 0x8, 0x5, 0x0, 0x8f, 0xff, 0x80, 0x7f, 0x3c};
                tile.segments = int8_t(rng() % 4 ? Pick(rng, segments, 12) : uint8_t(rng()));
                for (uint8_t &b : tile.pad) b = uint8_t(rng());
                gTiles.push_back(tile);
            }
            if (k == 0 && rng() % 3 == 0) { // masks left from before, of another size
                g->mFloorMask.assign(rng() % 70, rng());
                g->mDeckMask.assign(rng() % 70, rng());
            }
            uint32_t r = 0;
            if (rng() % 2)
                r = Pick2<Fn1>(ctx, original, 0x3af130, Code(&Adapters::TerrainDoMessage))(mem + 4, nullptr, rng()) & 0xff;
            else
                Pick2<Fn0>(ctx, original, 0x3b1a40, MemberAddress<&cTerrainOverlayGeometry::BuildMasks>())(geometry, nullptr);
            drawfx::Note("result", r);
            NoteTerrain("object", mem);
        }
        DeleteTerrain(ctx, original, geometry, 0);
        NoteTerrainRefs();
        ::operator delete(mem);
        gTable.reset();
    });
}

DIFF_TEST(OverlayGeometry_TerrainRender, 0x3b0b30)
{
    GameHeap heap;
    shape::StandIn world{0x20e0b2u, &GetWorldDB, &WorldDB};
    sgfx::CheckSides(ctx, "render terrain", 400, Build, [&](bool original, std::mt19937 &rng) {
        const uint32_t records = uint32_t(gTable->mRecords.size());
        if (!records) {
            gTable.reset();
            return;
        }
        uint8_t *const mem = NewBlock(cTerrainOverlayGeometry::kSize);
        void *const geometry = ConstructTerrain(ctx, original, mem);
        cTerrainOverlayGeometry *const g = AsTerrain(mem);
        // What Render needs, each sometimes missing: the helper, the node, the masks; the format always (Attach's).
        Hold(mem, 0x70, gFormat);
        if (rng() % 8) Hold(mem, 0x8c, gTerrain);
        if (rng() % 8) At<void *>(P(mem) + 0x90) = &gNode;
        if (rng() % 3) Hold(mem, 0x74, gDeclPre);
        static const int32_t zStrides[] = {4, 4, 4, 1, 8};
        g->mStrideZ = Pick(rng, zStrides, 5);
        g->mStrideX = rng() % 4 ? 4 * (gGridDepth + int32_t(rng() % 3)) : g->mStrideZ * int32_t(1 + rng() % 20);
        const size_t words = size_t(kMaxGrid * (g->mStrideX + g->mStrideZ) + 64) / 32;
        if (rng() % 10) PokeMasks(mem, rng, words);
        const unsigned calls = 1 + rng() % 4;
        for (unsigned k = 0; k < calls; ++k) {
            char step[32];
            std::snprintf(step, sizeof step, "render %u", k);
            sgfx::MarkStep(ctx, step);
            const uint32_t index = rng() % 6 ? rng() % records : rng() % 3;
            static const uint32_t flags[] = {0, 1, 1, 0, 0x100, 0xffffff01u, 0x80};
            const uint32_t flag = Pick(rng, flags, 7);
            static const uint8_t snowBytes[] = {0, 0, 1, 0x80, 0xff};
            gSettings.value[0] = Pick(rng, snowBytes, 5);
            gNode.value[2] = rng() % 2;
            uint32_t r;
            if (rng() % 4)
                r = Pick2<Fn4>(ctx, original, 0x3b0b30, Code(&Adapters::TerrainRender))(geometry, nullptr, index,
                                                                                        P(&gContext), flag, rng());
            else
                r = Pick2<Fn4>(ctx, original, 0x3b1150, MemberAddress<&cTerrainOverlayGeometry::RenderSnow>())(
                    geometry, nullptr, index, P(&gContext), flag, rng());
            drawfx::Note("result", r);
            NoteTerrain("object", mem);
            NoteTerrainRefs();
        }
        DeleteTerrain(ctx, original, geometry, 0);
        NoteTerrainRefs();
        ::operator delete(mem);
        gTable.reset();
    });
}

DIFF_TEST(OverlayGeometry_FloorDestructors, 0x291990)
{
    shape::CodePatch gameNew(0x824632, reinterpret_cast<const void *>(&GameNew));
    unsigned plain = 0, freed = 0, kept = 0;
    sgfx::CheckSides(ctx, "floor destructors", 160, BuildFloor, [&](bool original, std::mt19937 &rng) {
        uint8_t *const mem = NewBlock(cFloorOverlayGeometry::kSize);
        void *const geometry = ConstructFloor(ctx, original, mem);
        cFloorOverlayGeometry *const g = reinterpret_cast<cFloorOverlayGeometry *>(mem);
        if (rng() % 4) g->mFloorMask.assign(1 + rng() % 9, rng());
        if (rng() % 4) g->mDeckMask.assign(1 + rng() % (rng() % 4 ? 9 : 0x500), rng()); // over 0x1000 bytes: aligned
        if (rng() % 2) Hold(mem, 0x8c, gTerrain);
        if (rng() % 2) Hold(mem, 0x74, gDeclPre);
        if (rng() % 2) Hold(mem, 0x70, gFormat);
        // Each held object's Release logs the members as they are then.
        gHolder = mem;
        const void *const floor = g->mFloorMask.data();
        const void *const deck = g->mDeckMask.data();
        const bool direct = rng() % 3 == 0;
        const uint32_t flags = rng() % 4 | (rng() % 2 ? 0 : rng() & ~3u);
        uint32_t result = 0;
        {
            shape::DeleteRecorder deletes;
            deletes.Begin();
            if (direct)
                Pick2<Fn0>(ctx, original, 0x291740, Code(&Adapters::DestructFloor))(geometry, nullptr);
            else
                result = Pick2<Fn1>(ctx, original, 0x291990, Code(&Adapters::DeletingDestructorFloor))(geometry, nullptr,
                                                                                                        flags);
            deletes.End();
            gHolder = nullptr;
            // Each delete in order: which block (the deck mask, the floor mask, the object, other) and its size.
            drawfx::Call c;
            c.note = "deletes";
            for (int i = 0; i < deletes.Count(); ++i) {
                const void *const block = deletes.At(i).block;
                c.words.push_back(block == deck ? 1 : block == floor ? 2 : block == mem ? 3 : 4);
                c.words.push_back(deletes.At(i).size);
            }
            drawfx::gLog.push_back(std::move(c));
            if (!deletes.Deleted(mem)) {
                NoteTerrain("object after", mem); // the masks' pointers cleared
                ::operator delete(mem);
                if (original) ++(direct ? plain : kept);
            } else if (original) {
                ++freed;
            }
        }
        if (!direct) drawfx::Note("returned", drawfx::Ptr(result));
        NoteTerrainRefs();
        gTable.reset();
    });
    if (plain < 40 || freed < 40 || kept < 40) ctx.Fail("paths: plain %u, freed %u, kept %u", plain, freed, kept);
}

DIFF_TEST(OverlayGeometry_FloorCreateVertexFormat, 0x3af070)
{
    GameHeap heap;
    sgfx::CheckSides(ctx, "floor format", 48, BuildFloor, [&](bool original, std::mt19937 &rng) {
        uint8_t *const mem = NewBlock(cFloorOverlayGeometry::kSize);
        void *const geometry = ConstructFloor(ctx, original, mem);
        if (rng() % 2) Hold(mem, 0x70, gFormat); // the format before: released after the manager is asked for
        gHolder = mem; // the formats manager's Begin / End and the Release log the members then
        const unsigned calls = 1 + rng() % 2;
        for (unsigned k = 0; k < calls; ++k) {
            sgfx::MarkStep(ctx, k ? "call 1" : "call 0");
            Pick2<Fn0>(ctx, original, 0x3af070, Code(&Adapters::FloorCreateVertexFormat))(geometry, nullptr);
            NoteTerrain("object", mem);
            NoteTerrainRefs();
        }
        gHolder = nullptr;
        DeleteFloor(ctx, original, geometry, 0);
        NoteTerrainRefs();
        ::operator delete(mem);
        gTable.reset();
    });
}

DIFF_TEST(OverlayGeometry_FloorRender, 0x3b0020)
{
    GameHeap heap;
    unsigned paths[kFloorPaths] = {};
    sgfx::CheckSides(ctx, "render floor", 800, BuildFloor, [&](bool original, std::mt19937 &rng) {
        const uint32_t records = uint32_t(gTable->mRecords.size());
        if (!records) {
            gTable.reset();
            return;
        }
        uint8_t *const mem = NewBlock(cFloorOverlayGeometry::kSize);
        void *const geometry = ConstructFloor(ctx, original, mem);
        cFloorOverlayGeometry *const g = reinterpret_cast<cFloorOverlayGeometry *>(mem);
        // What Render needs, each sometimes missing: the helper, the node, the masks; the format always (Attach's).
        Hold(mem, 0x70, gFormat);
        if (rng() % 10) Hold(mem, 0x8c, gTerrain);
        if (rng() % 10) At<void *>(P(mem) + 0x90) = &gNode;
        if (rng() % 3) Hold(mem, 0x74, gDeclPre);
        static const int32_t zStrides[] = {4, 4, 4, 1, 8};
        g->mStrideZ = Pick(rng, zStrides, 5);
        g->mStrideX = rng() % 4 ? 4 * (gGridDepth + int32_t(rng() % 3)) : g->mStrideZ * int32_t(1 + rng() % 20);
        const size_t words = size_t(kMaxGrid * (g->mStrideX + g->mStrideZ) + 64) / 32;
        if (rng() % 12) PokeMasks(mem, rng, words);
        const unsigned calls = 1 + rng() % 4;
        for (unsigned k = 0; k < calls; ++k) {
            char step[32];
            std::snprintf(step, sizeof step, "render %u", k);
            sgfx::MarkStep(ctx, step);
            const uint32_t index = rng() % 6 ? rng() % records : rng() % 3;
            static const uint32_t flags[] = {0, 1, 1, 0, 0x100, 0xffffff01u, 0x80};
            const uint32_t flag = Pick(rng, flags, 7);
            gNode.value[2] = rng() % 2;
            if (k && rng() % 3 == 0) gTerrain.value[4] = rng() % 3 ? 1 : 2;
            if (k && rng() % 3 == 0) gTerrain.value[5] = rng() % 3 == 0;
            // The way out this call should take (the original side's, counted).
            const cTSOverlayRecord &entry = gTable->mRecords[index % records];
            const int32_t width = entry.mCells[2] - entry.mCells[0], depth = entry.mCells[3] - entry.mCells[1];
            const FloorPath expected = !At<void *>(P(mem) + 0x8c) || !At<void *>(P(mem) + 0x90) || g->mFloorMask.empty()
                                           ? kMissing
                                       : !entry.mActive          ? kInactive
                                       : width * depth <= 0      ? kEmpty
                                       : gTerrain.value[4] == 2  ? kNoTexcoords
                                       : gTerrain.value[5] == 1  ? kNoGrid
                                                                 : kNoTriangles;
            g->mPrimitiveCount = kSentinel;
            const uint32_t r = Pick2<Fn4>(ctx, original, 0x3b0020, Code(&Adapters::FloorRender))(geometry, nullptr, index,
                                                                                                P(&gContext), flag, rng());
            if (original) ++paths[expected == kNoTriangles && g->mPrimitiveCount != kSentinel ? kDrawn : expected];
            drawfx::Note("result", r);
            NoteTerrain("object", mem);
            NoteTerrainRefs();
        }
        DeleteFloor(ctx, original, geometry, 0);
        NoteTerrainRefs();
        ::operator delete(mem);
        gTable.reset();
    });
    for (unsigned p = 0; p < kFloorPaths; ++p)
        if (paths[p] < 40) ctx.Fail("path '%s' taken %u times (under 40)", kFloorPathNames[p], paths[p]);
}

DIFF_TEST(OverlayGeometry_NHoodRender, 0x3b0880)
{
    GameHeap heap;
    enum : unsigned { kNMissing, kNInactive, kNEmpty, kNDrawn, kNReversed, kNPaths };
    static const char *const names[] = {"missing", "inactive", "empty", "drawn", "both spans reversed"};
    unsigned paths[kNPaths] = {};
    sgfx::CheckSides(ctx, "render nhood", 400, Build, [&](bool original, std::mt19937 &rng) {
        const uint32_t records = uint32_t(gTable->mRecords.size());
        if (!records) {
            gTable.reset();
            return;
        }
        uint8_t *const mem = NewBlock(cNHoodTerrainOverlayGeometry::kSize);
        void *const geometry = ConstructNHood(ctx, original, mem);
        Hold(mem, 0x70, gFormat);
        if (rng() % 8) Hold(mem, 0x8c, gTerrain);
        if (rng() % 8) At<void *>(P(mem) + 0x90) = &gNode;
        if (rng() % 3) Hold(mem, 0x74, gDeclPre);
        gTerrain.value[4] = rng() % 2 ? 1 : 0; // never asked for: either way
        const unsigned calls = 1 + rng() % 4;
        for (unsigned k = 0; k < calls; ++k) {
            char step[32];
            std::snprintf(step, sizeof step, "render %u", k);
            sgfx::MarkStep(ctx, step);
            const uint32_t index = rng() % 6 ? rng() % records : rng() % 3;
            static const uint32_t flags[] = {0, 1, 1, 0, 0x100, 0xffffff01u, 0x80};
            const uint32_t flag = Pick(rng, flags, 7);
            gNode.value[2] = rng() % 2;
            if (rng() % 6 == 0) { // both spans turned round (the table's own rarely are)
                int32_t *const cells = gTable->mRecords[index % records].mCells;
                if (cells[2] > cells[0] && cells[3] > cells[1]) {
                    std::swap(cells[0], cells[2]);
                    std::swap(cells[1], cells[3]);
                }
            }
            const cTSOverlayRecord &entry = gTable->mRecords[index % records];
            const int32_t width = entry.mCells[2] - entry.mCells[0], depth = entry.mCells[3] - entry.mCells[1];
            const unsigned expected = !At<void *>(P(mem) + 0x8c) || !At<void *>(P(mem) + 0x90) ? kNMissing
                                      : !entry.mActive                                         ? kNInactive
                                      : width * depth <= 0                                     ? kNEmpty
                                      : width < 0                                              ? kNReversed
                                                                                               : kNDrawn;
            if (original) ++paths[expected];
            const uint32_t r = Pick2<Fn4>(ctx, original, 0x3b0880, Code(&Adapters::NHoodRender))(geometry, nullptr, index,
                                                                                                P(&gContext), flag, rng());
            drawfx::Note("result", r);
            NoteObject("object", mem, cNHoodTerrainOverlayGeometry::kSize);
            NoteTerrainRefs();
        }
        DestructNHood(ctx, original, geometry);
        NoteTerrainRefs();
        ::operator delete(mem);
        gTable.reset();
    });
    for (unsigned p = 0; p < kNPaths; ++p)
        if (paths[p] < 40) ctx.Fail("path '%s' taken %u times (under 40)", names[p], paths[p]);
}
