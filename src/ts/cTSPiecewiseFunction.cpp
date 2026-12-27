#include "ts/cTSPiecewiseFunction.h"

#include <cstdio>
#include <cstring>
#include <new>

cTSPiecewiseFunction::cTSPiecewiseFunction() : mRefCount(0), mPoints(), mInvDx(), mMaxPoints(-1) {}

cTSPiecewiseFunction::cTSPiecewiseFunction(const cTSPiecewiseFunction &other)
    : mRefCount(other.mRefCount), mPoints(other.mPoints), mInvDx(other.mInvDx), mMaxPoints(other.mMaxPoints)
{
}

cTSPiecewiseFunction::~cTSPiecewiseFunction() = default;

bool cTSPiecewiseFunction::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSPiecewiseFunction::AddRef()
{
    return ++mRefCount;
}

uint32_t cTSPiecewiseFunction::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

void cTSPiecewiseFunction::Clear()
{
    mPoints.clear();
    mInvDx.clear();
}

void cTSPiecewiseFunction::Reset(int32_t capacity)
{
    Clear();
    mMaxPoints = capacity;
    if (capacity > 0) {
        mPoints.reserve(static_cast<size_t>(capacity));
        mInvDx.reserve(static_cast<size_t>(capacity - 1));
    }
}

void cTSPiecewiseFunction::AddPoint(void *point)
{
    AddPointSorted(static_cast<const Point *>(point), true);
}

void cTSPiecewiseFunction::ParsePoints(const char *text)
{
    const char *cursor = text;
    for (;;) {
        while (*cursor != '\0' && *cursor != '(') ++cursor;
        if (*cursor == '\0') break;
        size_t len = 0;
        while (cursor[len] != '\0' && cursor[len] != ')') ++len;
        if (len == 0 || cursor[len] == '\0') break;
        const size_t span = len + 1;
        char token[256];
        // ORIGINAL-BUG: 0x54ba80 copies `span` bytes into a fixed 256-byte stack buffer without bounds checking.
        // Skip overlong tokens instead of overflowing the stack.
        if (span >= sizeof(token)) {
            cursor += span;
            continue;
        }
        std::memcpy(token, cursor, span);
        token[span] = '\0';
        Point pt{};
        if (std::sscanf(token, "(%f;%f)", &pt.x, &pt.y) == 2) AddPointSorted(&pt, false);
        cursor += span;
    }
    RecomputeInvDx();
    Simplify();
}

int32_t cTSPiecewiseFunction::GetMonotonicity()
{
    const int32_t count = static_cast<int32_t>(mPoints.size());
    if (count == 0) return kEmpty;
    if (count == 1) return kConstant;
    int32_t state = kConstant;
    for (int32_t i = 0; i < count - 1; ++i) {
        const float y0 = mPoints[static_cast<size_t>(i)].y;
        const float y1 = mPoints[static_cast<size_t>(i + 1)].y;
        if (y1 > y0) {
            if (state == kNonIncreasing) return kNonMonotonic;
            state = kNonDecreasing;
        } else if (y0 > y1) {
            if (state == kNonDecreasing) return kNonMonotonic;
            state = kNonIncreasing;
        }
    }
    return state;
}

float cTSPiecewiseFunction::Evaluate(float x)
{
    if (mPoints.empty()) return 0.0f;
    const int32_t last = static_cast<int32_t>(mPoints.size()) - 1;
    int32_t idx = last;
    float dx = 0.0f;
    while (idx >= 0) {
        dx = x - mPoints[static_cast<size_t>(idx)].x;
        if (dx > 0.0f) break;
        --idx;
    }
    if (idx == last) return mPoints[static_cast<size_t>(last)].y;
    if (idx == -1) return mPoints[0].y;
    const Point &p0 = mPoints[static_cast<size_t>(idx)];
    const Point &p1 = mPoints[static_cast<size_t>(idx + 1)];
    return (dx * mInvDx[static_cast<size_t>(idx)]) * (p1.y - p0.y) + p0.y;
}

int32_t cTSPiecewiseFunction::GetPointCount()
{
    return static_cast<int32_t>(mPoints.size());
}

void *cTSPiecewiseFunction::GetPoint(void *out, int32_t index)
{
    auto *dst = static_cast<Point *>(out);
    if (static_cast<uint32_t>(index) >= mPoints.size()) {
        dst->x = 0.0f;
        dst->y = 0.0f;
        return out;
    }
    *dst = mPoints[static_cast<size_t>(index)];
    return out;
}

float *cTSPiecewiseFunction::GetXRange(float *out)
{
    if (mPoints.empty()) {
        out[0] = 1.0f;
        out[1] = 0.0f;
        return out;
    }
    const float firstX = mPoints.front().x;
    const float lastX = mPoints.back().x;
    out[0] = (firstX < lastX) ? firstX : lastX;
    out[1] = (lastX > firstX) ? lastX : firstX;
    return out;
}

float *cTSPiecewiseFunction::GetYRangeInXInterval(float *out, const float *x)
{
    if (mPoints.empty()) {
        out[0] = 1.0f;
        out[1] = 0.0f;
        return out;
    }
    const float y0 = Evaluate(x[0]);
    const float y1 = Evaluate(x[1]);
    float minY = y0;
    float maxY = y0;
    if (minY > y1) {
        minY = y1;
    } else if (y1 > maxY) {
        maxY = y1;
    }

    const int32_t count = static_cast<int32_t>(mPoints.size());
    int32_t start = count;
    for (int32_t i = 0; i < count; ++i) {
        if (mPoints[static_cast<size_t>(i)].x > x[0]) {
            start = i;
            break;
        }
    }
    int32_t end = count - 1;
    for (int32_t i = 0; i < count; ++i) {
        if (mPoints[static_cast<size_t>(i)].x > x[1]) {
            end = i - 1;
            break;
        }
    }
    for (int32_t i = start; i <= end; ++i) {
        const float y = mPoints[static_cast<size_t>(i)].y;
        if (minY > maxY) {
            minY = y;
            maxY = y;
        } else if (minY > y) {
            minY = y;
        } else if (y > maxY) {
            maxY = y;
        }
    }
    out[0] = minY;
    out[1] = maxY;
    return out;
}

float *cTSPiecewiseFunction::GetYRange(float *out)
{
    float minY = 1.0f;
    float maxY = 0.0f;
    for (const Point &pt : mPoints) {
        if (minY > maxY) {
            minY = pt.y;
            maxY = pt.y;
        } else if (minY > pt.y) {
            minY = pt.y;
        } else if (pt.y > maxY) {
            maxY = pt.y;
        }
    }
    out[0] = minY;
    out[1] = maxY;
    return out;
}

uint32_t cTSPiecewiseFunction::ReleaseNoDelete()
{
    if (mRefCount <= 1) return 0;
    return --mRefCount;
}

void cTSPiecewiseFunction::AddPointSorted(const Point *point, bool recomputeInvDx)
{
    const int32_t count = static_cast<int32_t>(mPoints.size());
    if (mMaxPoints >= 0 && count == mMaxPoints) return;

    int32_t insertAt = 0;
    for (int32_t i = 0; i < count; ++i) {
        const float existingX = mPoints[static_cast<size_t>(i)].x;
        if (existingX == point->x) return;
        if (existingX > point->x) {
            insertAt = i;
            break;
        }
        insertAt = i + 1;
    }

    mPoints.push_back(*point);
    for (int32_t i = count; i >= insertAt + 1; --i)
        mPoints[static_cast<size_t>(i)] = mPoints[static_cast<size_t>(i - 1)];
    mPoints[static_cast<size_t>(insertAt)] = *point;

    if (recomputeInvDx) RecomputeInvDx();
}

void cTSPiecewiseFunction::RecomputeInvDx()
{
    const int32_t segCount = static_cast<int32_t>(mPoints.size()) - 1;
    // ORIGINAL-BUG: ParsePoints("") / empty tuning can reach RecomputeInvDx with 0 points; 0x54c314 compares
    // mInvDx.size() against unsigned (mPoints.size() - 1) and throws std::length_error. Ours returns silently.
    if (segCount <= 0) return;
    const size_t needed = static_cast<size_t>(segCount);
    if (mInvDx.size() < needed) mInvDx.resize(needed, 0.0f);
    for (int32_t i = 0; i < segCount; ++i) {
        const float dx = mPoints[static_cast<size_t>(i + 1)].x - mPoints[static_cast<size_t>(i)].x;
        mInvDx[static_cast<size_t>(i)] = 1.0f / dx;
    }
}

void cTSPiecewiseFunction::Simplify()
{
    const int32_t count = static_cast<int32_t>(mPoints.size());
    if (count <= 1) return;

    bool hasRedundant =
        (mPoints[0].y == mPoints[1].y) || (mPoints[static_cast<size_t>(count - 1)].y == mPoints[static_cast<size_t>(count - 2)].y);
    if (!hasRedundant) {
        for (int32_t i = 1; i <= count - 2; ++i) {
            const float y = mPoints[static_cast<size_t>(i)].y;
            if (y == mPoints[static_cast<size_t>(i - 1)].y && y == mPoints[static_cast<size_t>(i + 1)].y) {
                hasRedundant = true;
                break;
            }
        }
    }
    if (!hasRedundant) return;

    std::vector<Point> copy(mPoints);
    mPoints.clear();

    const int32_t lastIdx = count - 1;
    int32_t first = 0;
    const float firstY = copy[0].y;
    while (first < lastIdx && copy[static_cast<size_t>(first + 1)].y == firstY) ++first;
    AddPointSorted(&copy[static_cast<size_t>(first)], false);

    if (first < lastIdx) {
        int32_t last = lastIdx;
        const float lastY = copy[static_cast<size_t>(lastIdx)].y;
        while (last > 0 && copy[static_cast<size_t>(last - 1)].y == lastY) --last;
        AddPointSorted(&copy[static_cast<size_t>(last)], false);

        float prevY = copy[static_cast<size_t>(first)].y;
        for (int32_t i = first + 1; i < last; ++i) {
            const float y = copy[static_cast<size_t>(i)].y;
            const float nextY = copy[static_cast<size_t>(i + 1)].y;
            if (y != prevY || nextY != prevY) {
                AddPointSorted(&copy[static_cast<size_t>(i)], false);
                prevY = y;
            }
        }
    }
    RecomputeInvDx();
}

cTSPiecewiseFunction *__fastcall cTSPiecewiseFunctionAdapters::Construct(Self *self, void *)
{
    return ::new (self) cTSPiecewiseFunction();
}

cTSPiecewiseFunction *__fastcall cTSPiecewiseFunctionAdapters::CopyConstruct(Self *self, void *, const Self *other)
{
    return ::new (self) cTSPiecewiseFunction(*other);
}

void __fastcall cTSPiecewiseFunctionAdapters::Destruct(Self *self, void *)
{
    self->cTSPiecewiseFunction::~cTSPiecewiseFunction();
}

cTSPiecewiseFunction *__fastcall cTSPiecewiseFunctionAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSPiecewiseFunction::~cTSPiecewiseFunction();
    if (flags & 1u) ::operator delete(self, sizeof(cTSPiecewiseFunction));
    return self;
}

bool __fastcall cTSPiecewiseFunctionAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    return self->cTSPiecewiseFunction::QueryInterface(riid, out);
}

void __fastcall cTSPiecewiseFunctionAdapters::Clear(Self *self, void *)
{
    self->cTSPiecewiseFunction::Clear();
}

void __fastcall cTSPiecewiseFunctionAdapters::Reset(Self *self, void *, int32_t capacity)
{
    self->cTSPiecewiseFunction::Reset(capacity);
}

void __fastcall cTSPiecewiseFunctionAdapters::AddPoint(Self *self, void *, void *point)
{
    self->cTSPiecewiseFunction::AddPoint(point);
}

void __fastcall cTSPiecewiseFunctionAdapters::ParsePoints(Self *self, void *, const char *text)
{
    self->cTSPiecewiseFunction::ParsePoints(text);
}

int32_t __fastcall cTSPiecewiseFunctionAdapters::GetMonotonicity(Self *self, void *)
{
    return self->cTSPiecewiseFunction::GetMonotonicity();
}

float __fastcall cTSPiecewiseFunctionAdapters::Evaluate(Self *self, void *, float x)
{
    return self->cTSPiecewiseFunction::Evaluate(x);
}

int32_t __fastcall cTSPiecewiseFunctionAdapters::GetPointCount(Self *self, void *)
{
    return self->cTSPiecewiseFunction::GetPointCount();
}

void *__fastcall cTSPiecewiseFunctionAdapters::GetPoint(Self *self, void *, void *out, int32_t index)
{
    return self->cTSPiecewiseFunction::GetPoint(out, index);
}

float *__fastcall cTSPiecewiseFunctionAdapters::GetXRange(Self *self, void *, float *out)
{
    return self->cTSPiecewiseFunction::GetXRange(out);
}

float *__fastcall cTSPiecewiseFunctionAdapters::GetYRangeInXInterval(Self *self, void *, float *out, const float *x)
{
    return self->cTSPiecewiseFunction::GetYRangeInXInterval(out, x);
}

float *__fastcall cTSPiecewiseFunctionAdapters::GetYRange(Self *self, void *, float *out)
{
    return self->cTSPiecewiseFunction::GetYRange(out);
}

uint32_t __fastcall cTSPiecewiseFunctionAdapters::ReleaseNoDelete(Self *self, void *)
{
    return self->cTSPiecewiseFunction::ReleaseNoDelete();
}

void __fastcall cTSPiecewiseFunctionAdapters::AddPointSorted(Self *self, void *, const Self::Point *point,
                                                              uint8_t recomputeInvDx)
{
    self->cTSPiecewiseFunction::AddPointSorted(point, recomputeInvDx != 0);
}

void __fastcall cTSPiecewiseFunctionAdapters::RecomputeInvDx(Self *self, void *)
{
    self->cTSPiecewiseFunction::RecomputeInvDx();
}

void __fastcall cTSPiecewiseFunctionAdapters::Simplify(Self *self, void *)
{
    self->cTSPiecewiseFunction::Simplify();
}
