// The brush of the terrain tools (src/ts/cTSUserToolTerrainBrush.h). Built for size, as the original is.
#include "ts/cTSUserToolTerrainBrush.h"

#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZPersistBufferResource.h"
#include "gz/cIGZPersistResourceManager.h"
#include "rz/ServiceGetters.h"
#include "ts/TerrainToolMath.h"

#include <climits>
#include <cmath>
#include <new>

namespace {

constexpr uint32_t kLockPixels = 0x8040;
constexpr uint32_t kUnlockPixels = 0x8010;

constexpr uint32_t kImageResourceType = 0x856ddbac;
constexpr uint32_t kBrushImageGroup = 0x4b72da28;

float Cosine(float angle) { return static_cast<float>(std::cos(static_cast<double>(angle))); }
float Sine(float angle) { return static_cast<float>(std::sin(static_cast<double>(angle))); }

} // namespace

// 0x79bc7c
cTSUserToolTerrainBrush::cTSUserToolTerrainBrush()
    : mBrushInitialized(false), mVerticesPerTile(1), mTilesPerVertex(1.0f), mVerticesPerTileReal(1.0f)
{
}

// 0x79bcb0
cTSUserToolTerrainBrush::~cTSUserToolTerrainBrush() { ShutdownBrush(); }

bool cTSUserToolTerrainBrush::RaiseVertex(int32_t, int32_t, Brush *) { return false; }
bool cTSUserToolTerrainBrush::LowerVertex(int32_t, int32_t, Brush *) { return false; }
bool cTSUserToolTerrainBrush::SmoothVertex(int32_t, int32_t, Brush *) { return false; }
bool cTSUserToolTerrainBrush::DigVertex(int32_t, int32_t, Brush *) { return false; }
bool cTSUserToolTerrainBrush::AddPaint(int32_t, int32_t, Brush *) { return false; }
bool cTSUserToolTerrainBrush::RemovePaint(int32_t, int32_t, Brush *) { return false; }

// 0x79c51d
void cTSUserToolTerrainBrush::SetPosition(const Point *point)
{
    mBrush.mPosition = *point;
    mBrush.mLastPosition = mBrush.mPosition;
}

// 0x79c45b (it also asks the world for its terrain, and does nothing with it)
bool cTSUserToolTerrainBrush::InitBrush(uint32_t verticesPerTile, int32_t minX, int32_t minY, int32_t maxX,
                                        int32_t maxY)
{
    if (mBrushInitialized) return true;
    const auto scale = static_cast<int32_t>(verticesPerTile);
    mVerticesPerTile = verticesPerTile;
    mTilesPerVertex = 1.0f / static_cast<float>(verticesPerTile);
    mVerticesPerTileReal = 1.0f / mTilesPerVertex;
    mBrush.mAction = nullptr;
    mMinVertexX = minX * scale;
    mMinVertexY = minY * scale;
    mMaxVertexX = maxX * scale;
    mMaxVertexY = maxY * scale;
    mBrush.mMask = nullptr;
    mBrush.mAngle = 0.0f;
    mBrush.mPosition = {0.0f, 0.0f};
    mBrush.mThreshold = 0;
    mBrush.mStrength = 1.0f;
    mBrush.mSize = 6.0f;
    mBrush.mLastPosition = mBrush.mPosition;
    mBrushInitialized = true;
    return true;
}

// 0x79c53b
bool cTSUserToolTerrainBrush::ShutdownBrush()
{
    if (mBrushInitialized) mBrushInitialized = false;
    return true;
}

// 0x79bd09
void cTSUserToolTerrainBrush::ApplyAt(const Point *position)
{
    mBrush.mLastPosition = mBrush.mPosition;
    mBrush.mPosition = *position;
    mBrush.mTouched = {INT_MAX, INT_MAX, INT_MIN, INT_MIN};
    const auto scale = static_cast<float>(mVerticesPerTile);
    Stamp(terraintools::RoundToNearest(scale * position->x), terraintools::RoundToNearest(scale * position->y), &mBrush);
}

// 0x79bd99
void cTSUserToolTerrainBrush::Stamp(int32_t centreX, int32_t centreY, Brush *brush)
{
    const uint32_t width = brush->mMask->GetWidth();
    const uint32_t height = brush->mMask->GetHeight();
    const float tilesPerPixel = brush->mSize / static_cast<float>(width);
    const float pixelsPerVertex = mTilesPerVertex / tilesPerPixel;
    const float cosine = Cosine(brush->mAngle);
    const float sine = Sine(brush->mAngle);
    const VertexAction action = brush->mAction;
    if (!brush->mMask->Lock(kLockPixels)) return;
    const auto *const pixels = static_cast<const uint8_t *>(brush->mMask->GetColorSurfaceBits());
    brush->mMask->Unlock(kUnlockPixels);

    Point corners[4];
    TurnedCorners(corners, static_cast<float>(centreX) * mTilesPerVertex, static_cast<float>(centreY) * mTilesPerVertex,
                  brush->mSize, static_cast<float>(height) * tilesPerPixel, brush->mAngle);
    int32_t left[kMaxRows];
    int32_t right[kMaxRows];
    int32_t top;
    int32_t bottom;
    FindSpans(corners, left, right, &top, &bottom);

    const float columnStep = cosine * pixelsPerVertex;
    const float lineStep = -pixelsPerVertex * sine;
    for (int32_t y = top; y <= bottom; ++y) {
        const int32_t row = y - top;
        const float down = static_cast<float>(y - centreY) * pixelsPerVertex;
        const float across = static_cast<float>(left[row] - centreX) * pixelsPerVertex;
        float line = down * cosine - across * sine + static_cast<float>(height) * 0.5f;
        float column = down * sine + across * cosine + static_cast<float>(width) * 0.5f;
        for (int32_t x = left[row]; x <= right[row]; ++x) {
            const auto pixelX = static_cast<uint32_t>(static_cast<int32_t>(column));
            const auto pixelY = static_cast<uint32_t>(static_cast<int32_t>(line));
            if (pixelX < width && pixelY < height) {
                brush->mSample = pixels[pixelY * width + pixelX];
                if ((this->*action)(x, y, brush)) {
                    nTSWorld::TerrainRect &touched = brush->mTouched;
                    if (x < touched.x0) touched.x0 = x;
                    if (x > touched.x1) touched.x1 = x;
                    if (y < touched.y0) touched.y0 = y;
                    if (y > touched.y1) touched.y1 = y;
                }
            }
            column += columnStep;
            line += lineStep;
        }
    }
}

// 0x79c1a8
void cTSUserToolTerrainBrush::TurnedCorners(Point (&corners)[4], float centreX, float centreY, float width,
                                            float height, float angle)
{
    const float halfWidth = width * 0.5f;
    const float halfHeight = height * 0.5f;
    const Point flat[4] = {
        {-halfWidth, -halfHeight}, {-halfWidth, halfHeight}, {halfWidth, halfHeight}, {halfWidth, -halfHeight}};
    const float cosine = Cosine(angle);
    const float sine = Sine(angle);
    for (int i = 0; i < 4; ++i) {
        corners[i].x = flat[i].x * cosine - flat[i].y * sine + centreX;
        corners[i].y = flat[i].y * cosine + flat[i].x * sine + centreY;
    }
}

// 0x79c2ad
void cTSUserToolTerrainBrush::FindSpans(const Point (&corners)[4], int32_t *left, int32_t *right, int32_t *top,
                                        int32_t *bottom)
{
    *top = INT_MAX;
    *bottom = INT_MIN;
    for (const Point &corner : corners) {
        const auto y = static_cast<int32_t>(mVerticesPerTileReal * corner.y);
        if (y > *bottom) *bottom = y;
        if (y < *top) *top = y;
    }
    if (*top < mMinVertexY) *top = mMinVertexY;
    if (*bottom > mMaxVertexY) *bottom = mMaxVertexY;

    for (int32_t y = *top; y <= *bottom; ++y) {
        const int32_t row = y - *top;
        left[row] = INT_MAX;
        right[row] = INT_MIN;
        const float line = static_cast<float>(y) * mTilesPerVertex;
        for (int i = 0; i < 4; ++i) {
            const Point &from = corners[i];
            const Point &to = corners[(i + 1) % 4];
            const bool crossed = (line >= from.y && line < to.y) || (line >= to.y && line < from.y);
            if (!crossed) continue;
            float x = from.x;
            // ORIGINAL-BUG: the crossing is cut to a whole tile before it is scaled to vertices (0x79c3de)
            if (from.x != to.x) {
                x = static_cast<float>(
                    static_cast<int32_t>((to.x - from.x) / (to.y - from.y) * (line - from.y) + from.x));
            }
            const auto vertex = static_cast<int32_t>(x * mVerticesPerTileReal);
            if (vertex < left[row]) left[row] = vertex;
            if (vertex > right[row]) right[row] = vertex;
        }
        if (left[row] < mMinVertexX) left[row] = mMinVertexX;
        ++right[row];
        if (right[row] > mMaxVertexX) right[row] = mMaxVertexX;
    }
}

// 0x79c548
bool __cdecl LoadBrushImage(uint32_t instance, cIGZBuffer **image, uint32_t flags)
{
    const cGZPersistResourceKey key{kImageResourceType, kBrushImageGroup, instance, 0};
    cRZAutoRefCount<cIGZPersistBufferResource> resource;
    auto *const manager = static_cast<cIGZPersistResourceManager *>(GetCachedPersistResourceManager());
    if (!static_cast<uint8_t>(manager->GetResource(key, cIGZPersistBufferResource::kIid, resource.AsPPVoid(), flags, 0))) {
        return false;
    }
    if (cIGZBuffer *const old = *image) {
        *image = nullptr;
        old->Release();
    }
    void *buffer = nullptr;
    if (!resource->QueryBuffer(cIGZBuffer::kIid, &buffer)) return false;
    *image = static_cast<cIGZBuffer *>(buffer);
    return true;
}

// ---- Adapters ----

cTSUserToolTerrainBrush *__fastcall cTSUserToolTerrainBrushAdapters::Construct(cTSUserToolTerrainBrush *self, void *)
{
    return new (self) cTSUserToolTerrainBrush;
}

void __fastcall cTSUserToolTerrainBrushAdapters::Destruct(cTSUserToolTerrainBrush *self, void *)
{
    self->cTSUserToolTerrainBrush::~cTSUserToolTerrainBrush();
}

cTSUserToolTerrainBrush *__fastcall cTSUserToolTerrainBrushAdapters::DeletingDestructor(cTSUserToolTerrainBrush *self,
                                                                                       void *, uint32_t flags)
{
    self->cTSUserToolTerrainBrush::~cTSUserToolTerrainBrush();
    if (flags & 1) ::operator delete(self, sizeof(cTSUserToolTerrainBrush));
    return self;
}

void __fastcall cTSUserToolTerrainBrushAdapters::SetPosition(cTSUserToolTerrainBrush *self, void *,
                                                             const cTSUserToolTerrainBrush::Point *point)
{
    self->cTSUserToolTerrainBrush::SetPosition(point);
}
