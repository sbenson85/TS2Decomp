#include "gz/GZBufferShapes.h"

#include "gz/cIGZBuffer.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace {

constexpr uint32_t kLockFill = 0x8001;
constexpr int32_t kMaxCoordinate = 0x1000; // DrawCircle draws nothing past it, either way

// The midpoint circle algorithm: from the top of a circle around the origin clockwise to the diagonal, one column a step.
class CircleWalk {
public:
    explicit CircleWalk(int32_t radius) : mY(radius), mDecision(1 - radius), mDiagonalStep(5 - 2 * radius) {}

    // The next column; whether the circle went down a row there.
    bool Step()
    {
        const bool down = mDecision >= 0;
        if (down) {
            mDecision += mDiagonalStep;
            mDiagonalStep += 4;
            --mY;
        } else {
            mDecision += mStraightStep;
            mDiagonalStep += 2;
        }
        mStraightStep += 2;
        ++mX;
        return down;
    }
    int32_t X() const { return mX; }
    int32_t Y() const { return mY; }

private:
    int32_t mX = 0;
    int32_t mY;
    int32_t mDecision;
    int32_t mStraightStep = 3;
    int32_t mDiagonalStep;
};

// The pixels of a locked 16-bit buffer, drawn on in one colour. What lies outside the buffer is left out.
class PixelPen {
public:
    PixelPen(cIGZBuffer *buffer, int32_t width, int32_t height, uint32_t color)
        : mWidth(width), mHeight(height), mStride(int32_t(buffer->GetColorSurfaceStride()) / int32_t(sizeof(uint16_t))),
          mPixels(static_cast<uint16_t *>(buffer->GetColorSurfaceBits())), mColor(uint16_t(color))
    {
    }
    void Plot(int32_t x, int32_t y) const
    {
        if (x >= 0 && x < mWidth && y >= 0 && y < mHeight) mPixels[y * mStride + x] = mColor;
    }
    // The pixels of a row from `first` to `last`, both included.
    void DrawRow(int32_t y, int32_t first, int32_t last) const
    {
        for (int32_t x = first; x <= last; ++x) Plot(x, y);
    }

private:
    int32_t mWidth;
    int32_t mHeight;
    int32_t mStride; // in pixels
    uint16_t *mPixels;
    uint16_t mColor;
};

void DrawThinCircle(const PixelPen &pen, int32_t centerX, int32_t centerY, int32_t radius)
{
    pen.Plot(centerX, centerY - radius);
    pen.Plot(centerX, centerY + radius);
    pen.Plot(centerX - radius, centerY);
    pen.Plot(centerX + radius, centerY);
    for (CircleWalk walk(radius); walk.X() < walk.Y();) {
        walk.Step();
        for (const int32_t x : {walk.X(), -walk.X()}) {
            for (const int32_t y : {walk.Y(), -walk.Y()}) {
                pen.Plot(centerX + x, centerY + y);
                pen.Plot(centerX + y, centerY + x);
            }
        }
    }
}

// How far a ring reaches from its centre in each row (0: the centre's): out to the last pixel of its outer circle.
std::vector<int32_t> OuterReach(int32_t radius)
{
    std::vector<int32_t> reach(radius + 1);
    std::iota(reach.begin(), reach.end(), 0); // where the walk ends between two rows, the diagonal
    reach[0] = radius;
    reach[radius] = 0;
    int32_t row = 0;
    for (CircleWalk walk(radius); walk.X() + 1 < walk.Y();) {
        if (!walk.Step()) continue;
        reach[walk.Y()] = walk.X();
        while (row < walk.X()) reach[++row] = walk.Y();
    }
    return reach;
}

// The same for the first pixel of its inner circle.
std::vector<int32_t> InnerReach(int32_t radius)
{
    std::vector<int32_t> reach(radius + 1, radius);
    reach[radius] = 0;
    for (CircleWalk walk(radius); walk.X() + 1 < walk.Y();) {
        if (!walk.Step()) continue;
        reach[walk.Y()] = walk.X();
        std::fill(reach.begin() + walk.X(), reach.begin() + walk.Y(), walk.Y());
    }
    return reach;
}

void DrawRing(const PixelPen &pen, int32_t centerX, int32_t centerY, int32_t radius, int32_t thickness)
{
    const int32_t innerRadius = radius - thickness;
    const std::vector<int32_t> outer = OuterReach(radius), inner = InnerReach(innerRadius);
    for (int32_t row = -radius; row <= radius; ++row) {
        const int32_t distance = std::abs(row);
        const int32_t first = distance <= innerRadius ? inner[distance] : 0;
        const int32_t last = outer[distance];
        pen.DrawRow(centerY + row, centerX - last, centerX - first);
        pen.DrawRow(centerY + row, centerX + first, centerX + last);
    }
}

bool IsDrawable(int32_t coordinate) { return coordinate >= -kMaxCoordinate && coordinate <= kMaxCoordinate; }

} // namespace

void ScanConvertEllipse(std::vector<PolygonSpan> *spans, float left, float top, float right, float bottom)
{
    // A pixel's centre is half a pixel into it.
    const int32_t firstRow = int32_t(float(std::ceil(double(top - 0.5f))));
    const int32_t lastRow = int32_t(float(std::ceil(double(bottom - 0.5f))));
    spans->clear();
    if (firstRow > lastRow) return;

    const float height = bottom - top;
    const double centerX = double(left + right) * 0.5 - 0.5;
    const double centerY = double(top + bottom) * 0.5 - 0.5;
    const double radiusSquared = double(height) * height * 0.25;
    const double aspect = (right - left) / height;
    spans->reserve(uint32_t(bottom + 1.0f - top));

    for (int32_t row = firstRow; row <= lastRow; ++row) {
        const double dy = row - centerY;
        const double chordSquared = radiusSquared - dy * dy;
        if (!(chordSquared > 0.0)) continue;
        const double halfWidth = std::sqrt(chordSquared) * aspect;
        const int32_t first = int32_t(std::ceil(centerX - halfWidth));
        const int32_t end = int32_t(std::ceil(halfWidth + centerX));
        if (first < end) spans->push_back({row, int16_t(first), int16_t(end)});
    }
}

void FillSpans(const std::vector<PolygonSpan> &spans, cIGZBuffer *buffer, uint32_t color)
{
    const cGZRect bounds = *buffer->GetBoundsPtr();
    // The spans go down the buffer: from the first one in it to the first one below it.
    auto span = std::find_if(spans.begin(), spans.end(), [&](const PolygonSpan &s) { return s.y >= bounds.top; });
    if (!buffer->Lock(kLockFill)) return;
    for (; span != spans.end() && span->y < bounds.bottom; ++span) {
        const int32_t first = std::max<int32_t>(span->x0, bounds.left);
        const int32_t end = std::min<int32_t>(span->x1, bounds.right);
        if (first < end) buffer->FillCoords(color, first, span->y, end, span->y + 1, nullptr);
    }
    buffer->Unlock(kLockFill);
}

void FillEllipse(cIGZBuffer *buffer, int32_t left, int32_t top, int32_t right, int32_t bottom, uint32_t color)
{
    if (!buffer->Lock(kLockFill)) return;
    std::vector<PolygonSpan> spans;
    ScanConvertEllipse(&spans, float(left), float(top), float(right + 1), float(bottom + 1));
    FillSpans(spans, buffer, color);
    buffer->Unlock(kLockFill);
}

bool DrawCircle(cIGZBuffer *buffer, int32_t left, int32_t top, int32_t right, int32_t, uint32_t color, uint32_t thickness)
{
    const int32_t width = int32_t(buffer->GetWidth());
    const int32_t height = int32_t(buffer->GetHeight());
    const int32_t bottom = top + (right - left);
    if (thickness >= uint32_t(right - left) / 2) {
        FillEllipse(buffer, left, top, right, bottom, color);
        return true;
    }
    if (thickness == 0 || right < left) return false;
    if (!IsDrawable(left) || !IsDrawable(top) || !IsDrawable(right) || !IsDrawable(bottom)) return false;

    const int32_t radius = (right - left) / 2;
    const int32_t centerX = (left + right) / 2;
    const int32_t centerY = top + radius;
    const PixelPen pen(buffer, width, height, color);
    if (thickness == 1) DrawThinCircle(pen, centerX, centerY, radius);
    else DrawRing(pen, centerX, centerY, radius, int32_t(thickness));
    return true;
}

void __fastcall GZBufferShapesAdapters::ScanConvertEllipse(std::vector<PolygonSpan> *spans, void *, float left, float top,
                                                           float right, float bottom)
{
    ::ScanConvertEllipse(spans, left, top, right, bottom);
}

void __fastcall GZBufferShapesAdapters::FillSpans(const std::vector<PolygonSpan> *spans, void *, cIGZBuffer *buffer,
                                                  uint32_t color)
{
    ::FillSpans(*spans, buffer, color);
}
