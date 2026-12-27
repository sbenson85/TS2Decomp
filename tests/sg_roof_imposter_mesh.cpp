// The lot imposter's plain roof shells (scenegraph row LT2a2d, src/sg/RoofImposterMesh.cpp): the free __cdecl writers
// 0x3fc400 gable, 0x3fc930 half gable, 0x3fe400 hipped, 0x3ff530 mansard, 0x3fc8b0 flat and 0x3fcda0 half hipped,
// called directly on the fixture's roof object and a mesh builder face, and 0x3feac0 DrawFlatBox on drawn corners,
// the original against ours (tests/sg_roof_imposter_fx.h: the fakes, the draws and RunWriter). Their one caller,
// 0x400d60, is tests/sg_roof_imposter_draw.cpp's.
#include "sg_roof_imposter_fx.h"

namespace sgroof {
namespace {

// ======== DrawFlatBox ========

using FlatBoxFn = void(__cdecl *)(Mesh *, float, float, float, float);

// DrawFlatBox called directly with drawn corners: the comparison of the x extent against the y extent planted equal
// (the y corners a copy of the x corners, or shifted by a whole number), one ulp either side of equal, and otherwise
// drawn of any kind; the run's class is taken from the extents as computed (float subtraction).
void RunFlatBox(difftest::Context &ctx)
{
    Cells cells;
    svcfx::gEv.reserve(1 << 12);
    // 0 width > depth, 1 equal, 2 width < depth, 3 a NaN extent, 4 depth one ulp under width, 5 one ulp over.
    uint32_t classes[6] = {}, thrownAt = 0, unthrown = 0, kinds[kKinds] = {};
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginSide();
            SetFaceSlots();
            std::mt19937 g(seed * 2654435761u + 0x3feac0u);
            float x0 = Draw(g, kNice, 40.0f), y0 = Draw(g, kNice, 40.0f);
            float x1 = Draw(g, kNice, 40.0f), y1 = Draw(g, kNice, 40.0f);
            const unsigned plant = g() % 6;
            if (plant == 0 || plant == 1 || plant == 2) { // equal extents, then perhaps one ulp either way
                const float shift = plant == 0 ? 0.0f : float(g() % 64);
                y0 = x0 + shift, y1 = x1 + shift;
                if (y1 - y0 != x1 - x0) y0 = x0, y1 = x1;
                const unsigned step = g() % 3;
                if (step == 1) y1 = std::nextafter(y1, INFINITY);
                if (step == 2) y1 = std::nextafter(y1, -INFINITY);
            }
            const Kind kind = Kind(g() % kKinds);
            if (plant == 3) {
                float *const corners[4] = {&x0, &y0, &x1, &y1};
                *corners[g() % 4] = Draw(g, kind, 40.0f);
            }
            Face *mesh = &gFaces[g() % 4];
            gThrowAt = g() % 3 == 0 ? 1 + g() % 90 : 0;
            gCalls = 0;
            ctx.Mark(side ? "ours" : "original");
            uint32_t thrown = 0;
            try {
                if (side == 0) ctx.Original<FlatBoxFn>(0x3feac0)(reinterpret_cast<Mesh *>(mesh), x0, y0, x1, y1);
                else nTSSG::ImposterRoof::DrawFlatBox(reinterpret_cast<Mesh *>(mesh), x0, y0, x1, y1);
            } catch (int e) {
                thrown = uint32_t(e);
            }
            if (side == 0) {
                const float w = x1 - x0, d = y1 - y0;
                if (std::isnan(w) || std::isnan(d)) ++classes[3];
                else {
                    ++classes[w > d ? 0 : w == d ? 1 : 2];
                    if (std::isfinite(w) && std::isfinite(d) && w != d) {
                        if (std::nextafter(w, -INFINITY) == d) ++classes[4];
                        if (std::nextafter(w, INFINITY) == d) ++classes[5];
                    }
                }
                if (plant == 3) ++kinds[kind];
                if (gThrowAt) ++(thrown ? thrownAt : unthrown);
            }
            Blob out = svcfx::gEv;
            out.push_back(0xeeee), out.push_back(thrown), out.push_back(gCalls);
            svcfx::CaptureFakes(out);
            outcome[side] = out;
        }
        ++ctx.cases;
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "imposter flat box", seed)) return;
    }
    static const char *const kClassNames[6] = {"width over depth", "equal extents", "width under depth", "a NaN extent",
                                               "depth one ulp under width", "depth one ulp over width"};
    for (unsigned i = 0; i < 6; ++i)
        if (classes[i] < 40) ctx.Fail("path: %s hit %u times (under 40)", kClassNames[i], classes[i]);
    for (unsigned k = 0; k < kKinds; ++k)
        if (kinds[k] < 40) ctx.Fail("path: a corner %s hit %u times (under 40)", kKindNames[k], kinds[k]);
    if (thrownAt < 40) ctx.Fail("path: a drawn throw reached %u times (under 40)", thrownAt);
    if (unthrown < 40) ctx.Fail("path: a drawn throw not reached %u times (under 40)", unthrown);
}

} // namespace
} // namespace sgroof

DIFF_TEST(ImposterRoof_DrawGable, 0x3fc400)
{
    static const sgroof::WriterCase kCase = {"imposter gable", 0x3fc400, &nTSSG::ImposterRoof::DrawGable, sgroof::kGable, 64};
    sgroof::RunWriter(ctx, kCase);
}

DIFF_TEST(ImposterRoof_DrawHalfGable, 0x3fc930)
{
    static const sgroof::WriterCase kCase = {"imposter half gable", 0x3fc930, &nTSSG::ImposterRoof::DrawHalfGable, sgroof::kHalfGable, 64};
    sgroof::RunWriter(ctx, kCase);
}

DIFF_TEST(ImposterRoof_DrawHipped, 0x3fe400)
{
    static const sgroof::WriterCase kCase = {"imposter hipped", 0x3fe400, &nTSSG::ImposterRoof::DrawHipped, sgroof::kHipped, 64};
    sgroof::RunWriter(ctx, kCase);
}

DIFF_TEST(ImposterRoof_DrawMansard, 0x3ff530)
{
    static const sgroof::WriterCase kCase = {"imposter mansard", 0x3ff530, &nTSSG::ImposterRoof::DrawMansard, sgroof::kMansard, 64};
    sgroof::RunWriter(ctx, kCase);
}

DIFF_TEST(ImposterRoof_DrawFlatBox, 0x3feac0)
{
    sgroof::RunFlatBox(ctx);
}

DIFF_TEST(ImposterRoof_DrawFlat, 0x3fc8b0)
{
    static const sgroof::WriterCase kCase = {"imposter flat", 0x3fc8b0, &nTSSG::ImposterRoof::DrawFlat, sgroof::kFlat, 90};
    sgroof::RunWriter(ctx, kCase);
}

DIFF_TEST(ImposterRoof_DrawHalfHipped, 0x3fcda0)
{
    static const sgroof::WriterCase kCase = {"imposter half hipped", 0x3fcda0, &nTSSG::ImposterRoof::DrawHalfHipped, sgroof::kHalfHipped, 56};
    sgroof::RunWriter(ctx, kCase);
}
