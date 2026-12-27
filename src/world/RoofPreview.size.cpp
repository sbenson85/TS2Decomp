// The roof tool's preview shapes (src/world/RoofPreview.h). Built for size, as the original is.
#include "world/RoofPreview.h"

#include "gz/cGZAny.h"
#include "gz/cIGZPropertySet.h"
#include "rz/Singleton_20ddfb.h" // ScopedRef
#include "sg/cIndexedMeshBuilder.h"
#include "ui/cTSUIServiceManager.h" // AcquireSettingsService
#include "world/RoofMath.h"

#include <algorithm>

namespace roofpreview {

namespace {

// How far above the ground the preview floats.
constexpr float kLift = 0.08f;

// Gives every vertex the height of the ring it is in, counted from the outside. A quarter of the grid is asked for, middle
// lines included, and mirrored.
template <class HeightOfRing>
void FillRings(uint32_t xs, uint32_t ys, std::vector<float> &heights, HeightOfRing heightOfRing)
{
    for (uint32_t y = 0; y <= ys / 2; ++y) {
        const uint32_t row = y * xs;
        const uint32_t mirroredRow = (ys - 1 - y) * xs;
        for (uint32_t x = 0; x <= xs / 2; ++x) {
            const uint32_t mirroredX = xs - 1 - x;
            const float height = heightOfRing(std::min(x, y));
            heights[row + x] = height;
            heights[row + mirroredX] = height;
            heights[mirroredRow + x] = height;
            heights[mirroredRow + mirroredX] = height;
        }
    }
}

// Where the pagoda's curve bends, as fractions of its length; 1 where the settings do not say.
struct PagodaSlope {
    float x = 1.0f;
    float y = 1.0f;
};

PagodaSlope ReadPagodaSlope()
{
    PagodaSlope slope;
    ScopedRef settings{nullptr};
    AcquireSettingsService(&settings);
    if (settings.mObject) {
        const auto read = [&settings](const char *name, float *value) {
            const GZServiceString key(name);
            gz::AnyFloat32 any(*value);
            static_cast<cIGZPropertySetString *>(settings.mObject)->GetPropertyValue(&key, &any);
            *value = any.mValue;
        };
        read("pagodaSlopeControlX", &slope.x);
        read("pagodaSlopeControlY", &slope.y);
        settings.ReleaseObject();
    }
    return slope;
}

} // namespace

void __cdecl BuildHipHeights(uint32_t xs, uint32_t ys, uint32_t, std::vector<float> *heights)
{
    FillRings(xs, ys, *heights, [](uint32_t ring) { return static_cast<float>(ring) + kLift; });
}

void __cdecl BuildHippedPagodaHeights(uint32_t xs, uint32_t ys, uint32_t, std::vector<float> *heights)
{
    const PagodaSlope slope = ReadPagodaSlope();
    const float half = std::min(static_cast<float>(xs) * 0.5f, static_cast<float>(ys) * 0.5f);
    const float curve[6] = {0.0f, 0.0f, slope.x * half, half - slope.y * half, half, half};

    const float step = 1.0f / half;
    std::vector<float> ringHeights(static_cast<size_t>(nTSWorld::roof::CeilCount(half)));
    for (size_t ring = 0; ring < ringHeights.size(); ++ring)
        ringHeights[ring] = nTSWorld::roof::CurveY(curve, static_cast<float>(ring) * step);
    FillRings(xs, ys, *heights, [&ringHeights](uint32_t ring) { return ringHeights[ring]; });
}

void __cdecl BuildHalfHipHeights(uint32_t xs, uint32_t ys, bool alongX, std::vector<float> *heights, bool risesX,
                                 bool risesY)
{
    const uint32_t hipXs = alongX ? xs * 2 - 1 : xs;
    const uint32_t hipYs = alongX ? ys : ys * 2 - 1;
    std::vector<float> hip(hipXs * hipYs);
    BuildHipHeights(hipXs, hipYs, alongX, &hip);

    const uint32_t firstX = alongX && !risesX ? hipXs / 2 : 0;
    const uint32_t firstY = !alongX && !risesY ? hipYs / 2 : 0;
    for (uint32_t y = 0; y < ys; ++y) {
        for (uint32_t x = 0; x < xs; ++x)
            (*heights)[y * xs + x] = hip[(firstY + y) * hipXs + firstX + x] + kLift;
    }
}

void __cdecl AddTextureCorners(nGZSceneGraph::cIIndexedMeshBuilder *mesh)
{
    // Of a texture 512 texels wide; a picture is a fifth of that.
    constexpr float kTexel = 1.0f / 511.0f;
    constexpr int32_t kPictures = 5;
    constexpr float kPictureTexels = 102.0f;

    float edges[2 * kPictures];
    for (int32_t i = 0; i < kPictures; ++i) {
        edges[2 * i] = static_cast<float>(i) * kPictureTexels * kTexel;
        edges[2 * i + 1] = (static_cast<float>(i + 1) * kPictureTexels - 1.0f) * kTexel;
    }
    // The outermost ones are a texel in.
    edges[0] = kTexel;
    edges[2 * kPictures - 1] -= kTexel;

    for (const float v : edges) {
        for (const float u : edges) {
            const float corner[2] = {u, v};
            mesh->AddTexCoord(corner, 0);
        }
    }
}

} // namespace roofpreview
