// nTSWorld::cWorldTerrain heights, water and paint (lane 261207d), differentially. The fixture and its narrowings:
// tests/world_terrain_fx.h. Each case plants the same terrain in an original and a new object, makes one call and
// compares the result, the fakes' log and every member.
//
// Public slots through the +8 face: 0x8045d0 SetSize, 0x8045f0 SetHeight, 0x804b60 GetHeightAt, 0x804b20 GetHeight,
// 0x802cc0 IsAboveGround, 0x802c70 IsWater, 0x804d30 / 0x804d20 the water settings, 0x8046e0 UpdateWater, 0x802520
// GetPaintLayer, 0x803120 GetPaintLayerName, 0x803100 GetPaintLayerCount, 0x802c00 UsesPaint, 0x801780 AddPaint, 0x804470 SetPaint, 0x801dc0
// ReducePaint, 0x803e00 ClearPaint, 0x803f30 RemovePaint, 0x803fc0 RemovePaintLayer, 0x802f90 NormalizePaint, 0x802040
// GetPaintWeight, 0x8022a0 GetPaintTotal, 0x8020d0 GetVertexLayers, 0x802130 GetTileLayers, 0x802000 GetPaintWeights,
// 0x8024e0 VertexHasPaint, 0x8042f0 FadePaintByPlane, 0x803e60 ClearTileQuarterPaint, 0x802090 GetVertexPosition,
// 0x802070 GetBasePaintName, 0x804640 Shutdown.
// The class's own, called directly: 0x804000 Clear, 0x804410 SetBounds, 0x802b80 ResetHeights, 0x802870
// MakeWaterFlags, 0x8024b0 HasWaterFlag, 0x803eb0 DropOldLotTexturePaint, 0x802340 FindWaterVertex, 0x804670
// RefreshWaterFlag, 0x802f00 DigFlattened, 0x801e80 GrowWater, 0x801960 GrowWaterRing, 0x801b50 LevelWaterBody,
// 0x801a50 SettleDryVertices, 0x8041e0 PostHeightChange.
// Reached inside those calls: 0x803150 the tile-quarter walk and its callbacks 0x804370 (FadePaintByPlane) and
// 0x803e80 (ClearTileQuarterPaint).
#include "world_terrain_fx.h"

namespace {
using namespace terrainfx;
using nTSWorld::TerrainList;
using nTSWorld::TerrainPlane;
using nTSWorld::TerrainPoint;
using nTSWorld::TerrainRect;
using nTSWorld::TerrainTileQuarter;
using Op = void (*)(difftest::Context &, Side &, std::mt19937 &, const Shape &, Blob &);

// Runs `op` on both sides for `count` seeds.
void Compare(difftest::Context &ctx, const char *what, uint32_t count, Op op)
{
    lotfx::Scope scope;
    Water water;
    for (uint32_t seed = 1; seed <= count; ++seed) {
        Blob blobs[2];
        for (int ours = 0; ours < 2; ++ours) {
            std::mt19937 rng(seed);
            const Shape shape = ShapeFor(rng);
            Build();
            Water::Set(seed % 3 == 0 ? 0.5f : 0.25f, seed % 5 == 0 ? 2.0f : 1.0f, true);
            PlantGround(seed, shape);
            Build();
            {
                Side side(ctx, ours != 0);
                Plant(side, seed, shape);
                svcfx::gEv.clear();
                op(ctx, side, rng, shape, blobs[ours]);
                Finish(blobs[ours], side);
            }
            blobs[ours].push_back(uint32_t(F(kWorld).refs));
        }
        if (!svcfx::Same(ctx, blobs[0], blobs[1], what, seed)) return;
    }
}

// A helper of the class called with its own address on the original side.
template <class R, class... A> R Own(difftest::Context &ctx, Side &side, uint32_t rva, R (cWorldTerrain::*ours)(A...), A... a)
{
    if (side.ours) return (side.t->*ours)(a...);
    return ctx.Original<R(__thiscall *)(cWorldTerrain *, A...)>(rva)(side.t, a...);
}

template <class R, class... A>
R Own(difftest::Context &ctx, Side &side, uint32_t rva, R (cWorldTerrain::*ours)(A...) const, A... a)
{
    if (side.ours) return (side.t->*ours)(a...);
    return ctx.Original<R(__thiscall *)(cWorldTerrain *, A...)>(rva)(side.t, a...);
}

// Coordinates from one outside the corners to one past them.
int32_t Around(std::mt19937 &rng, int32_t max) { return int32_t(rng() % (max + 3)) - 1; }
int32_t Within(std::mt19937 &rng, int32_t max) { return int32_t(rng() % (max + 1)); }

TerrainList<TerrainPoint> Points(std::mt19937 &rng, const Shape &s)
{
    TerrainList<TerrainPoint> points;
    for (uint32_t i = rng() % 6; i; --i) points.push_back({Within(rng, s.width), Within(rng, s.height)});
    return points;
}

// A height change on some corners, then water vertices for some of them, as UpdateWater has them part way.
void PlantWaterWork(difftest::Context &ctx, Side &side, std::mt19937 &rng, const Shape &s)
{
    const uint32_t count = 1 + rng() % 8;
    for (uint32_t i = 0; i < count; ++i) {
        const int32_t x = Within(rng, s.width), y = Within(rng, s.height);
        const int32_t index = Own(ctx, side, 0x802340, &cWorldTerrain::FindWaterVertex, x, y, true);
        side.t->mWaterVertices[index].flags = rng() % 4;
        if (rng() % 2) side.t->mWaterVertices[index].current = float(int(rng() % 9) - 4) * 0.25f;
    }
}

void Heights(difftest::Context &ctx, Side &side, std::mt19937 &rng, const Shape &s, Blob &b)
{
    auto *const f = side.Face();
    for (int i = 0; i < 12; ++i) {
        const int32_t x = Around(rng, s.width), y = Around(rng, s.height);
        if (i % 3 == 0) f->SetHeight(x, y, float(int(rng() % 17) - 8) * 0.125f);
        b.push_back(Bits(f->GetHeight(x, y)));
        // Positions on corners, on the diagonal, inside both triangles and outside the lot.
        const float fx = float(int(rng() % (s.width * 8 + 5)) - 2) * 0.125f;
        const float fy = float(int(rng() % (s.height * 8 + 5)) - 2) * 0.125f;
        b.push_back(Bits(f->GetHeightAt(fx, fy)));
        b.push_back(Bits(f->GetHeightAt(fx, fx)));
        // Heights that do not add exactly, so which triangle answers on the diagonal shows in the last bit.
        for (int32_t k = 0; k < 4; ++k)
            f->SetHeight(k & 1, k >> 1, float(rng() % 100000) / 997.0f);
        const float along = float(rng() % 997) / 997.0f;
        b.push_back(Bits(f->GetHeightAt(along, along)));
        const int32_t ix = Within(rng, s.width), iy = Within(rng, s.height);
        b.push_back(f->IsAboveGround(ix, iy));
        b.push_back(f->IsWater(ix, iy));
        gGround[iy][ix] = side.t->mHeights->mData[side.t->mHeights->mWidth * iy + ix]; // level with the ground
        b.push_back(f->IsAboveGround(ix, iy));
        b.push_back(Own(ctx, side, 0x8024b0, &cWorldTerrain::HasWaterFlag, ix, iy, uint8_t(1 + rng() % 3)));
    }
    b.push_back(Bits(f->GetWaterSurfaceOffset()));
    b.push_back(Bits(f->GetWaterDepthThreshold()));
    f->SetSize(int32_t(rng() % 9), int32_t(rng() % 9));
}

void Rebuild(difftest::Context &ctx, Side &side, std::mt19937 &rng, const Shape &s, Blob &)
{
    SetSizeFields(side.t, 1 + int32_t(rng() % 6), 1 + int32_t(rng() % 6));
    side.t->mMinX = side.t->mMinY = 7; // SetBounds puts them back
    side.t->mCornerCount = side.t->mPaintCount = side.t->mPaintMaxX = -1;
    Own(ctx, side, 0x804410, &cWorldTerrain::SetBounds);
    Own(ctx, side, 0x802b80, &cWorldTerrain::ResetHeights);
    Own(ctx, side, 0x802870, &cWorldTerrain::MakeWaterFlags);
    (void)s;
}

void Update(difftest::Context &, Side &side, std::mt19937 &rng, const Shape &s, Blob &b)
{
    TerrainList<nTSWorld::TerrainHeightChange> changes{{9, 9, 9.0f, 9.0f}};
    for (int round = 0; round < 3; ++round) {
        side.Face()->UpdateWater(Points(rng, s), rng() % 2 != 0, changes);
        b.push_back(uint32_t(changes.size()));
        for (const auto &c : changes)
            b.insert(b.end(), {uint32_t(c.x), uint32_t(c.y), Bits(c.previous), Bits(c.current)});
    }
}

void WaterSteps(difftest::Context &ctx, Side &side, std::mt19937 &rng, const Shape &s, Blob &b)
{
    PlantWaterWork(ctx, side, rng, s);
    switch (rng() % 7) {
    case 0: Own(ctx, side, 0x802f00, &cWorldTerrain::DigFlattened); break;
    case 1: Own(ctx, side, 0x801e80, &cWorldTerrain::GrowWater); break;
    case 2: {
        const TerrainList<TerrainPoint> from = Points(rng, s);
        TerrainList<TerrainPoint> added{{9, 9}};
        Own<void, const TerrainList<TerrainPoint> &, TerrainList<TerrainPoint> &>(
            ctx, side, 0x801960, &cWorldTerrain::GrowWaterRing, from, added);
        for (const TerrainPoint &p : added) b.insert(b.end(), {uint32_t(p.x), uint32_t(p.y)});
        break;
    }
    case 3:
        Own<void, cWorldTerrain::WaterVertex &>(ctx, side, 0x801b50, &cWorldTerrain::LevelWaterBody,
                                                side.t->mWaterVertices[rng() % side.t->mWaterVertices.size()]);
        break;
    case 4: Own(ctx, side, 0x801a50, &cWorldTerrain::SettleDryVertices); break;
    case 5:
        for (int i = 0; i < 6; ++i)
            Own(ctx, side, 0x804670, &cWorldTerrain::RefreshWaterFlag, Within(rng, s.width), Within(rng, s.height));
        break;
    default:
        for (int i = 0; i < 8; ++i) {
            const int32_t x = Within(rng, s.width), y = Within(rng, s.height);
            b.push_back(uint32_t(Own(ctx, side, 0x802340, &cWorldTerrain::FindWaterVertex, x, y, i % 3 == 0)));
        }
        Own(ctx, side, 0x8041e0, &cWorldTerrain::PostHeightChange, int32_t(rng()), int32_t(rng()), 1.5f);
        break;
    }
}

void LayerNames(difftest::Context &, Side &side, std::mt19937 &rng, const Shape &s, Blob &b)
{
    auto *const f = side.Face();
    for (int i = 0; i < 5; ++i) {
        const cRZString name(kNames[rng() % 6]);
        if (i % 2) b.push_back(f->UsesPaint(name));
        else b.push_back(f->GetPaintLayer(name));
        b.push_back(f->GetPaintLayerCount());
        cRZString out("before");
        f->GetPaintLayerName(uint8_t(rng() % f->GetPaintLayerCount()), &out);
        b.push_back(Hash(out.ToChar()));
    }
    // A layer in a vertex's last slot only, and one in no vertex.
    for (auto &v : side.t->mPaint.mData) v = tVertPaintInfo{};
    side.t->mPaint.mData.back().mPaint[2] = 0;
    b.push_back(f->UsesPaint(cRZString(kNames[0])));
    side.t->mPaint.mData.back().mPaint[2] = 0xff;
    side.t->mPaint.mData.front().mPaint[1] = 0;
    b.push_back(f->UsesPaint(cRZString(kNames[0])));
    b.push_back(f->UsesPaint(cRZString("unused")));
    cRZString base("before");
    f->GetBasePaintName(base);
    b.push_back(Hash(base.ToChar()));
    b.push_back(uint32_t(f->GetVerticesPerTile()));
    (void)s;
}

void PaintEdits(difftest::Context &, Side &side, std::mt19937 &rng, const Shape &s, Blob &b)
{
    auto *const f = side.Face();
    const uint32_t layers = f->GetPaintLayerCount();
    const int32_t mx = s.width * 4, my = s.height * 4;
    const auto amount = [&] {
        return uint8_t(rng() % 3 ? rng() : std::initializer_list<int>{0, 1, 128, 254, 255}.begin()[rng() % 5]);
    };
    for (int i = 0; i < 60; ++i) {
        const uint8_t layer = uint8_t(rng() % layers);
        const int32_t x = i % 4 == 0 ? mx : Within(rng, mx), y = i % 5 == 0 ? my : Within(rng, my);
        auto &vertex = side.t->PaintOf(x, y);
        switch (rng() % 5) {
        case 0: {
            const uint8_t add = amount(), reduce = amount();
            f->AddPaint(layer, x, y, add, reduce);
            break;
        }
        case 1: f->SetPaint(layer, x, y, amount()); break;
        case 2: {
            // Often exactly the weight of one of the vertex's layers.
            const uint8_t named = vertex.mPaint[0];
            f->ReducePaint(x, y, named != 0xff && rng() % 2 ? side.t->WeightOf(named, x, y) : amount());
            break;
        }
        case 3: f->RemovePaint(layer, x, y, rng() % 2 ? side.t->WeightOf(layer, x, y) : amount()); break;
        default:
            if (rng() % 3 == 0) f->ClearPaint(x, y);
            else f->AddPaint(layer, x, y, amount(), 0);
            break;
        }
        b.push_back(f->GetPaintWeight(layer, x, y));
        b.push_back(f->GetPaintTotal(x, y));
        b.push_back(f->VertexHasPaint(layer, x, y));
        b.push_back(f->VertexHasPaint(0xff, x, y));
        TerrainList<uint8_t> named{9, 9};
        f->GetVertexLayers(x, y, named);
        b.push_back(uint32_t(named.size()));
        b.insert(b.end(), named.begin(), named.end());
    }
    // Weakest-slot ties on a full vertex.
    if (layers >= 4) {
        for (int i = 0; i < 27; ++i) {
            const int32_t x = i % (mx + 1), y = i / (mx + 1) % (my + 1);
            side.t->PaintOf(x, y) = {{0, 1, 2}, 1};
            side.t->WeightOf(0, x, y) = uint8_t(10 + i % 3);
            side.t->WeightOf(1, x, y) = uint8_t(10 + i / 3 % 3);
            side.t->WeightOf(2, x, y) = uint8_t(10 + i / 9 % 3);
            if (i % 2) f->AddPaint(3, x, y, 7, 0);
            else f->SetPaint(3, x, y, 7);
        }
    }
    // Reading outside the paint.
    for (int32_t x : {-1, 0, mx, mx + 1})
        for (int32_t y : {-1, 0, my, my + 1}) b.push_back(f->GetPaintTotal(x, y));
}

void WholePaint(difftest::Context &, Side &side, std::mt19937 &rng, const Shape &s, Blob &b)
{
    auto *const f = side.Face();
    const uint32_t layers = f->GetPaintLayerCount();
    const int32_t mx = s.width * 4, my = s.height * 4;
    // Vertices whose weights sum around 255, with and without the base layer.
    for (auto &w : side.t->mLayers)
        for (uint8_t &v : w.mWeights.mData)
            if (rng() % 2) v = uint8_t(std::initializer_list<int>{0, 1, 85, 127, 128, 255}.begin()[rng() % 6]);
    for (int i = 0; i < 8; ++i) {
        const int32_t x = Within(rng, mx), y = Within(rng, my);
        b.push_back(f->GetPaintTotal(x, y));
    }
    TerrainRect rect{Within(rng, mx), Within(rng, my), 0, 0};
    rect.x1 = rect.x0 + Within(rng, mx - rect.x0);
    rect.y1 = rect.y0 + Within(rng, my - rect.y0);
    f->NormalizePaint(rect);
    f->NormalizePaint({0, 0, mx, my});
    for (uint32_t layer = 0; layer <= layers; ++layer) {
        uint8_t *const weights = f->GetPaintWeights(uint8_t(layer));
        b.push_back(layer < layers ? weights == side.t->mLayers[layer].mWeights.mData.data() : weights == nullptr);
    }
    for (int i = 0; i < 6; ++i) {
        // One layer painted in one vertex only, at the edges of the tile's neighbourhood.
        const uint8_t layer = uint8_t(rng() % layers);
        auto &weights = side.t->mLayers[layer].mWeights.mData;
        const std::vector<uint8_t> saved = weights;
        std::fill(weights.begin(), weights.end(), uint8_t(0));
        const TerrainPoint tile{Around(rng, s.width), Around(rng, s.height)};
        const int32_t x = std::clamp(tile.x * 4 + std::initializer_list<int>{-5, -4, 0, 4, 5}.begin()[rng() % 5], 0, mx);
        const int32_t y = std::clamp(tile.y * 4 + std::initializer_list<int>{-5, -4, 0, 4, 5}.begin()[rng() % 5], 0, my);
        side.t->WeightOf(layer, x, y) = 1;
        TerrainList<uint8_t> found{9};
        f->GetTileLayers(tile, found);
        b.push_back(uint32_t(found.size()));
        b.insert(b.end(), found.begin(), found.end());
        weights = saved;
    }
    float px = 0, py = 0;
    side.t->mPaintSpacing = rng() % 2 ? 0.25f : 0.5f;
    f->GetVertexPosition(int32_t(rng() % 100) - 50, int32_t(rng() % 100) - 50, &px, &py);
    b.insert(b.end(), {Bits(px), Bits(py)});
    f->RemovePaintLayer(uint8_t(rng() % layers));
}

void Quarters(difftest::Context &, Side &side, std::mt19937 &rng, const Shape &s, Blob &)
{
    auto *const f = side.Face();
    for (int i = 0; i < 5; ++i) {
        const TerrainTileQuarter quarter{Within(rng, s.width - 1), Within(rng, s.height - 1),
                                         rng() % 4};
        // Planes whose heights run from below 0 to above 255 over the tile, and vertical ones.
        const auto value = [&](float step) { return float(int(rng() % 41) - 20) * step; };
        TerrainPlane plane{value(16.0f), value(16.0f), rng() % 6 == 0 ? 0.0f : rng() % 2 ? -1.0f : 0.5f, value(8.0f)};
        if (rng() % 8 == 0) plane = {0, 0, -1.0f, rng() % 2 ? 255.0f : 0.5f};
        if (rng() % 8 == 0) plane.c = -0.000001f; // the scale that stands for a vertical plane
        if (i % 2) f->ClearTileQuarterPaint(quarter);
        else f->FadePaintByPlane(quarter, plane);
    }
}

void Teardown(difftest::Context &ctx, Side &side, std::mt19937 &rng, const Shape &, Blob &b)
{
    const bool loaded = rng() % 2 != 0;
    side.t->mLoaded = loaded;
    // Paint layers named for old lot textures are dropped once.
    if (rng() % 2) Own(ctx, side, 0x803eb0, &cWorldTerrain::DropOldLotTexturePaint);
    Dump(b, side.t);
    if (rng() % 2) Own(ctx, side, 0x804000, &cWorldTerrain::Clear);
    else b.push_back(side.Face()->Shutdown());
}

} // namespace

DIFF_TEST(world_terrain_heights, 0x804b60) { Compare(ctx, "heights", 200, &Heights); }
DIFF_TEST(world_terrain_rebuild, 0x802b80) { Compare(ctx, "rebuild", 60, &Rebuild); }
DIFF_TEST(world_terrain_update_water, 0x8046e0) { Compare(ctx, "update water", 600, &Update); }
DIFF_TEST(world_terrain_water_steps, 0x801b50) { Compare(ctx, "water steps", 700, &WaterSteps); }
DIFF_TEST(world_terrain_layer_names, 0x802520) { Compare(ctx, "layer names", 60, &LayerNames); }
DIFF_TEST(world_terrain_paint_edits, 0x801780) { Compare(ctx, "paint edits", 200, &PaintEdits); }
DIFF_TEST(world_terrain_whole_paint, 0x802f90) { Compare(ctx, "whole paint", 150, &WholePaint); }
DIFF_TEST(world_terrain_quarters, 0x8042f0) { Compare(ctx, "tile quarters", 250, &Quarters); }
DIFF_TEST(world_terrain_teardown, 0x804000) { Compare(ctx, "teardown", 80, &Teardown); }
