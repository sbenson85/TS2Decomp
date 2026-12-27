// cTSWinZoomConePyramid (src/ui/cTSWinZoomConePyramid.h). Built /O1 as the game's.
#include "ui/cTSWinZoomConePyramid.h"

#include "compgeom/Dot2.h"
#include "gz/TriangleGradient.h"
#include "gz/cGZDrawContext.h"

#include <cmath>
#include <new>

#pragma comment(linker, "/alternatename:_ts2_cTSWinZoomConePyramid_vftable=??_7cTSWinZoomConePyramid@@6B@")

namespace {

struct Point2F {
    float x;
    float y;
};

constexpr uint32_t kCornerCount = 4;
constexpr uint32_t kCornerSamples = 16;
constexpr uint32_t kContourCount = kCornerCount * kCornerSamples; // 64
constexpr uint32_t kDrawKindTriangles = 6;
constexpr float kCornerPadding = 6.0f;
constexpr float kAngleStep = 0.10471967f; // 0x3dd67744 (pi / 30)
constexpr float kNormalEpsilon = 1e-5f;
constexpr float kMiterBias = 0.001f;
constexpr float kGlowWidth = 24.0f;
constexpr uint32_t kDefaultTagColor = 0xff000000u;

} // namespace

cTSWinZoomConePyramid::cTSWinZoomConePyramid() = default;

cTSWinZoomConePyramid::~cTSWinZoomConePyramid() = default;

bool cTSWinZoomConePyramid::QueryInterface(uint32_t riid, void **out)
{
    if (riid == kIid) {
        *out = this;
        AddRef();
        return true;
    }
    return cGZWin::QueryInterface(riid, out);
}

bool cTSWinZoomConePyramid::Draw()
{
    const float width = mRectRight - mRectLeft;
    const float height = mRectBottom - mRectTop;
    const float minDim = (height < width) ? height : width;
    const float halfDim = minDim * 0.5f;
    const float radius = (halfDim < mCornerRadius) ? halfDim : mCornerRadius;
    const float inset = radius + kCornerPadding;

    Point2F contour[kContourCount];
    float angle = 0.0f;
    uint32_t outIndex = 0;
    for (uint32_t corner = 0; corner < kCornerCount; ++corner) {
        const float cx = (corner == 0 || corner == 3) ? (mRectRight - inset) : (mRectLeft + inset);
        const float cy = ((corner & 2) == 0) ? (mRectTop + inset) : (mRectBottom - inset);
        for (uint32_t sample = 0; sample < kCornerSamples; ++sample) {
            if (sample != 0) {
                angle += kAngleStep;
            }
            const float ca = static_cast<float>(std::cos(static_cast<double>(angle)));
            const float sa = static_cast<float>(std::sin(static_cast<double>(angle)));
            contour[outIndex].x = ca * radius + cx;
            contour[outIndex].y = cy - sa * radius;
            ++outIndex;
        }
    }

    // Triangulate the rounded rectangle as a fan from contour[0], then add apex-facing hull triangles.
    Point2F triangles[(kContourCount - 2 + kContourCount) * 3];
    uint32_t triVertCount = 0;
    for (uint32_t i = 1; i < kContourCount - 1; ++i) {
        triangles[triVertCount++] = contour[0];
        triangles[triVertCount++] = contour[i];
        triangles[triVertCount++] = contour[i + 1];
    }

    bool contourVisible[kContourCount];
    for (uint32_t i = 0; i < kContourCount; ++i) {
        const uint32_t prev = (i == 0) ? (kContourCount - 1) : (i - 1);
        contourVisible[prev] = true;
        const float lhs = (mApexX - contour[prev].x) * (mApexY - contour[i].y);
        const float rhs = (mApexY - contour[prev].y) * (mApexX - contour[i].x);
        if (lhs > rhs) {
            triangles[triVertCount++] = {mApexX, mApexY};
            triangles[triVertCount++] = contour[prev];
            triangles[triVertCount++] = contour[i];
            contourVisible[prev] = false;
        }
    }

    mDrawContext->DrawPrimitives(kDrawKindTriangles, &triangles[0].x, static_cast<int32_t>(triVertCount));

    // Build the outer silhouette polygon (contour + apex at transitions from visible to occluded).
    Point2F hull[kContourCount * 2];
    int32_t hullCount = 0;
    for (uint32_t i = 0; i < kContourCount; ++i) {
        if (contourVisible[i]) {
            hull[hullCount++] = contour[i];
        } else {
            const uint32_t prev = (i == 0) ? (kContourCount - 1) : (i - 1);
            if (contourVisible[prev]) {
                hull[hullCount++] = contour[i];
                hull[hullCount++] = {mApexX, mApexY};
            }
        }
    }

    uint32_t tagColor = kDefaultTagColor;
    GetTag(&tagColor);
    const uint32_t transparentColor = tagColor & 0x00ffffffu;
    const uint32_t triColors0[3] = {transparentColor, tagColor, tagColor};
    const uint32_t triColors1[3] = {tagColor, transparentColor, transparentColor};

    for (int32_t i = 0; i < hullCount; ++i) {
        const Point2F &pPrev = hull[i];
        const Point2F &pCur = hull[(i + 1) % hullCount];
        const Point2F &pNext = hull[(i + 2) % hullCount];
        const Point2F &pAfter = hull[(i + 3) % hullCount];

        float n0[2] = {pPrev.y - pCur.y, pCur.x - pPrev.x};
        float n1[2] = {pCur.y - pNext.y, pNext.x - pCur.x};
        float n2[2] = {pNext.y - pAfter.y, pAfter.x - pNext.x};

        const float len0 = static_cast<float>(std::sqrt(static_cast<double>(n0[0] * n0[0] + n0[1] * n0[1])));
        const float len1 = static_cast<float>(std::sqrt(static_cast<double>(n1[0] * n1[0] + n1[1] * n1[1])));
        const float len2 = static_cast<float>(std::sqrt(static_cast<double>(n2[0] * n2[0] + n2[1] * n2[1])));

        if (len0 > kNormalEpsilon) {
            n0[0] /= len0;
            n0[1] /= len0;
        }
        if (len1 > kNormalEpsilon) {
            n1[0] /= len1;
            n1[1] /= len1;
        }
        if (len2 > kNormalEpsilon) {
            n2[0] /= len2;
            n2[1] /= len2;
        }

        const float onePlusDot0 = static_cast<float>(1.0 + nGZCompGeom::Dot2X87(n0, n1));
        const float denom0 = static_cast<float>(std::sqrt(static_cast<double>((onePlusDot0 + onePlusDot0) + kMiterBias)));
        const float onePlusDot1 = static_cast<float>(1.0 + nGZCompGeom::Dot2X87(n1, n2));
        const float denom1 = static_cast<float>(std::sqrt(static_cast<double>((onePlusDot1 + onePlusDot1) + kMiterBias)));

        const Point2F outerCur = {
            pCur.x + ((n0[0] + n1[0]) * kGlowWidth) / denom0,
            pCur.y + ((n0[1] + n1[1]) * kGlowWidth) / denom0,
        };
        const Point2F outerNext = {
            pNext.x + ((n1[0] + n2[0]) * kGlowWidth) / denom1,
            pNext.y + ((n1[1] + n2[1]) * kGlowWidth) / denom1,
        };

        const float quad[10] = {
            outerCur.x,  outerCur.y,
            pCur.x,      pCur.y,
            pNext.x,     pNext.y,
            outerNext.x, outerNext.y,
            outerCur.x,  outerCur.y,
        };

        SetTriangleGradient(mDrawContext, quad, triColors0);
        mDrawContext->DrawPrimitives(kDrawKindTriangles, quad, 3);
        SetTriangleGradient(mDrawContext, quad + 4, triColors1);
        mDrawContext->DrawPrimitives(kDrawKindTriangles, quad + 4, 3);
    }

    return true;
}

cTSWinZoomConePyramid *__fastcall cTSWinZoomConePyramidAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSWinZoomConePyramid();
}

void __fastcall cTSWinZoomConePyramidAdapters::Destruct(Self *self, void *)
{
    self->cTSWinZoomConePyramid::~cTSWinZoomConePyramid();
}

cTSWinZoomConePyramid *__fastcall cTSWinZoomConePyramidAdapters::DeletingDestruct(Self *self, void *, uint32_t flags)
{
    self->cTSWinZoomConePyramid::~cTSWinZoomConePyramid();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall cTSWinZoomConePyramidAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->cTSWinZoomConePyramid::QueryInterface(riid, out);
}

bool __fastcall cTSWinZoomConePyramidAdapters::Draw(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->cTSWinZoomConePyramid::Draw();
}
