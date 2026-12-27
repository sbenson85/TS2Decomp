// Differential tests for SetTriangleGradient (src/gz/TriangleGradient.h) and for the order in which its one user, the zoom
// cone (src/ui/cTSWinZoomConePyramid.h), sets gradients and draws: the draw context is a fake that logs what it gets, bit
// for bit. tests/ui_u10c.cpp has the cone's other tests.
#include "user_tool_made_fx.h"

#include "gz/TriangleGradient.h"
#include "ui/cTSWinZoomConePyramid.h"

#include <cmath>
#include <cstdint>

using namespace madefx;

namespace {

Plain context;

void PlaceContext()
{
    static Table table;
    table
        .On(28, [](Plain *, void *, const float *coefficients, float x, float y) -> void {
            Log("gradient %s at %08x %08x", Words(coefficients, 12).c_str(), Bits(x), Bits(y));
        })
        .On(45, [](Plain *, void *, uint32_t kind, const float *points, int32_t count) -> void {
            Log("draws %d of kind %u: %s", count, kind, Words(points, 6).c_str());
        });
    Place(context, table, "context");
}

} // namespace

DIFF_TEST(GZDraw_SetTriangleGradient, 0x92f060)
{
    uint64_t thin = 0;
    Compare(ctx, 0x92f060, &SetTriangleGradient, 2000, fuzz::SeedCount(6000), [&](Rng &rng, auto call) {
        rng.state += fuzz::SeedOffset() * 2246822519u;
        PlaceContext();
        float points[6];
        const bool isFine = rng.Chance(50);
        for (float &value : points) value = isFine ? float(rng.Below(80000)) / 100.0f - 100.0f : rng.Quarter(-1, 9);
        if (rng.Chance(20)) { // the corners nearly in a line: about the smallest area
            points[2] = points[0] + 1.0f;
            points[3] = points[1];
            points[4] = points[0] + rng.Quarter(-2, 17);
            points[5] = points[1] + (rng.Chance(50) ? 0.1f : -0.1f) * (0.9f + 0.05f * float(rng.Below(5)));
        }
        uint32_t colors[3];
        for (uint32_t &color : colors) color = rng.Next() << 8 ^ rng.Next();
        call(reinterpret_cast<cIGZDrawContext *>(&context), points, colors);
        const float area = (points[5] - points[1]) * (points[2] - points[0]) - (points[4] - points[0]) * (points[3] - points[1]);
        thin += std::fabs(area) <= 0.1f;
    });
    fuzz::RequireOccurred(ctx, "a triangle with next to no area", thin, 300);
}

DIFF_TEST(TSWinZoomConePyramid_DrawOrder, 0x7b5d76)
{
    CompareSeeded(ctx, 50, 100, [&](Rng &rng) {
        PlaceContext();
        Made<cTSWinZoomConePyramid> cone(ctx, 0x7b29ae, 0x7b2b7e);
        cone->mDrawContext = reinterpret_cast<cIGZDrawContext *>(&context);
        cone->mRectLeft = rng.Quarter(0, 100);
        cone->mRectTop = rng.Quarter(0, 100);
        cone->mRectRight = cone->mRectLeft + rng.Quarter(40, 400);
        cone->mRectBottom = cone->mRectTop + rng.Quarter(40, 400);
        cone->mCornerRadius = rng.Quarter(0, 80);
        cone->mApexX = rng.Quarter(-200, 2000);
        cone->mApexY = rng.Quarter(-200, 2000);
        if (rng.Chance(80)) cone->mTag = rng.Next() << 8 ^ rng.Next();
        Log("answers %d", cone.Slot<bool>(101));
        cone->mDrawContext = nullptr;
    });
}
