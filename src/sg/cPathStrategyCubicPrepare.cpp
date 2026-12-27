// cPathStrategyCubic's Prepare (0x9f4400, behind the thunk 0x9f43ea; lane 261119i, row AN-4f). Read from the
// disassembly; the steps are in the original's order, each SSE scalar operation with the original's operand order
// (paths::Add etc. keep the first operand's NaN), the lengths through sqrtsd and cvtsd2ss (MXCSR's rounding), the
// final rescale on the x87 (its precision and rounding).
#include "sg/cPathStrategyCubic.h"
#include "sg/cPath.h"
#include "sg/cPathData.h"
#include "sg/cWayPoint.h"

#include "game/vtable.h"
#include "rz/StaticGetters.h"
#include "sg/cChannelUberSampling.h" // uber::X87Rounding, X87Result, X87Div, BothNaN (and fenv_access on)

#include <cstring>
#include <emmintrin.h>
#include "gz/cIGZCOM.h"

namespace nGZSceneDBAnim {

using paths::Add;
using paths::Bytes;
using paths::Div;
using paths::Mul;
using paths::Sub;
using paths::ThroughVbTable;

namespace {

constexpr uint32_t kWayPointClassId = 0xdc1d30cb, kIidWayPoint = 0x3c1d30c7;
constexpr uint32_t kDataClassId = 0x5c38d2d4, kIidPathDataCubic = 0xbc38d2c6;
constexpr float kStep = 0.03f;      // 0xe62ca4: the chord length per sample
constexpr float kNear = 0.005f;     // 0xdba3e8: a sample this far from the last is too far (the step halved)
constexpr float kSpacing = 0.01f;   // 0xda74e8: the arc-length table's spacing
constexpr float kSixth = 0x1.555556p-3f; // 0xe64720 (four lanes of 0x3e2aaaab)
// The uniform cubic B-spline's basis by power of t (0xe64660 down to 0xe64630, 16 bytes apart): row j's weights of
// the four control points.
constexpr float kBasis[4][4] = {{1.0f, 4.0f, 1.0f, 0.0f}, {-3.0f, 0.0f, 3.0f, 0.0f}, {3.0f, -6.0f, 3.0f, 0.0f},
                                {-1.0f, 3.0f, -3.0f, 1.0f}};

void Copy(float *to, const float *from) { std::memcpy(to, from, 12); }

// The original's length: the float sum of squares widened (exact), sqrtsd, narrowed by cvtsd2ss (MXCSR's rounding).
// The library branch (taken for 0 > value) is not reachable for a sum of squares.
float Root(float v)
{
    const __m128d wide = _mm_cvtss_sd(_mm_setzero_pd(), _mm_set_ss(v));
    return _mm_cvtss_f32(_mm_cvtsd_ss(_mm_setzero_ps(), _mm_sqrt_sd(_mm_setzero_pd(), wide)));
}
// |to - from| as the original sums it: (dy^2 + dx^2) + dz^2.
float Distance(const float *to, const float *from)
{
    const float dx = Sub(to[0], from[0]), dy = Sub(to[1], from[1]), dz = Sub(to[2], from[2]);
    return Root(Add(Add(Mul(dy, dy), Mul(dx, dx)), Mul(dz, dz)));
}

// The x87's fstp to a float: an explicit cvtsd2ss under X87Rounding.
float Narrow(double v)
{
    uber::X87Rounding rounding;
    return _mm_cvtss_f32(_mm_cvtsd_ss(_mm_setzero_ps(), _mm_set_sd(v)));
}
double X87Mul(double st, double m)
{
    return uber::BothNaN(st, m) ? nGZCompGeom::convex::X87Pick(st, m) : uber::X87Result(st * m);
}
// fld (the time in st0), fmul m32 total, fdiv m32 chord, fstp m32.
float Rescaled(double time, float total, float chord)
{
    double v;
    {
        uber::X87Rounding rounding;
        v = uber::X87Div(X87Mul(time, total), chord);
    }
    return Narrow(v);
}

// minss 1.0f, s: s when either is a NaN.
float AtMostOne(float s) { return _mm_cvtss_f32(_mm_min_ss(_mm_set_ss(1.0f), _mm_set_ss(s))); }

// The data's cIPathData face: its interface's vbptr (at +4), word 2. Not checked for null (the original's add-point
// and start calls; the item handed to Position and the waypoint is checked, ItemOf).
cIPathData *DataFace(cIPathDataCubic *data)
{
    return reinterpret_cast<cIPathData *>(ThroughVbTable(Bytes(data) + 4, 2));
}
cIPathData *ItemOf(cIPathDataCubic *data) { return data ? DataFace(data) : nullptr; }

} // namespace

template <class T> void cPathStrategyCubicPrepare::Ref<T>::Release()
{
    if (mPointer) paths::ReleaseThrough(mPointer);
}

template <class T> void **cPathStrategyCubicPrepare::Ref<T>::Out()
{
    if (void *const old = mPointer) {
        mPointer = nullptr;
        paths::ReleaseThrough(old);
    }
    return &mPointer;
}

template <class T> void cPathStrategyCubicPrepare::Ref<T>::Assign(T *pointer)
{
    if (pointer == mPointer) return;
    void *const old = mPointer;
    if (pointer) paths::AddRefThrough(pointer);
    mPointer = pointer;
    if (old) paths::ReleaseThrough(old);
}

cPathStrategyCubicPrepare::cPathStrategyCubicPrepare(cPathStrategyCubic &strategy, cIPath *path)
    : mStrategy(strategy), mPath(path), mWayPoints(strategy.mWayPoints)
{
}

bool cPathStrategyCubicPrepare::HasWork()
{
    if (!mPath) return false;
    if (mPath->IsPrepared()) return false;
    return mPath->WayPointCount() != 0; // a negative count goes on
}

void cPathStrategyCubicPrepare::ClearWayPoints()
{
    if (!mWayPoints.empty()) mWayPoints.clear();
}

void cPathStrategyCubicPrepare::MakeWayPoint(const float *position)
{
    cIGZCOM *const framework = GZCOM();
    framework->GetClassObject(kWayPointClassId, kIidWayPoint, mWayPoint.Out());
    mWayPoint.Get()->SetPosition(position);
    mWayPoints.emplace_back(mWayPoint.Get());
}

void cPathStrategyCubicPrepare::MakeEndWayPoints(const float *position)
{
    for (int k = 0; k < 3; ++k) MakeWayPoint(position);
}

void cPathStrategyCubicPrepare::MakeInnerWayPoint(int32_t index)
{
    cIGZCOM *const framework = GZCOM();
    framework->GetClassObject(kWayPointClassId, kIidWayPoint, mWayPoint.Out());
    cIWayPoint *const wayPoint = mWayPoint.Get();
    // Evaluate PositionOfWayPoint inside the SetPosition call: MSVC loads wayPoint's vptr before the argument
    // (verified by CubicPrepare_Prepare's swapVt cases).
    wayPoint->SetPosition(mPath->PositionOfWayPoint(mScratch, index));
    mWayPoints.emplace_back(mWayPoint.Get());
}

void cPathStrategyCubicPrepare::RemoveItems()
{
    for (int32_t i = 0; i < mCount; ++i)
        while (mPath->WayPointAt(i)->Count() != 0)
            mPath->WayPointAt(i)->RemoveItem(0);
}

void cPathStrategyCubicPrepare::Coefficients(cIWayPoint *const *points, cIPathDataCubic *data)
{
    for (int32_t axis = 0; axis < 3; ++axis) {
        float c[4];
        for (int j = 0; j < 4; ++j) {
            float b0[3], b1[3], b2[3], b3[3];
            const float *const p0 = points[0]->GetPosition(b0);
            const float *const p1 = points[1]->GetPosition(b1);
            const float *const p2 = points[2]->GetPosition(b2);
            const float *const p3 = points[3]->GetPosition(b3);
            const float *const w = kBasis[j];
            c[j] = Add(Add(Add(Mul(w[1], p1[axis]), Mul(w[0], p0[axis])), Mul(w[2], p2[axis])), Mul(w[3], p3[axis]));
        }
        for (float &v : c) v = Mul(v, kSixth); // mulps, the record first
        uint32_t words[4];
        std::memcpy(words, c, sizeof(words));
        data->SetControl(axis, words);
    }
}

float cPathStrategyCubicPrepare::ChordLength(cIWayPoint *const *points)
{
    float d[3][3];
    for (int k = 0; k < 3; ++k) {
        float from[3], to[3];
        const float *const a = points[k]->GetPosition(from);
        const float *const b = points[k + 1]->GetPosition(to);
        for (int axis = 0; axis < 3; ++axis) d[k][axis] = Sub(b[axis], a[axis]);
    }
    float length[3];
    for (int k = 0; k < 3; ++k)
        length[k] = Root(Add(Add(Mul(d[k][1], d[k][1]), Mul(d[k][0], d[k][0])), Mul(d[k][2], d[k][2])));
    return Add(Add(length[0], length[1]), length[2]);
}

float cPathStrategyCubicPrepare::SampleArc(cIWayPoint *const *points, cIPathDataCubic *data, int32_t steps)
{
    mStrategy.ItemPosition(ItemOf(data), 0.0f, mLast); // the face's slot 5, a virtual call as the image's
    DataFace(data)->Append(0.0f, 0.0f);
    if (steps <= 0) {
        float from[3], to[3];
        const float *const a = points[1]->GetPosition(from);
        const float *const b = points[2]->GetPosition(to);
        return Distance(b, a);
    }
    float arc = 0.0f, mark = kSpacing, t = 0.0f;
    const float first = Div(1.0f, _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(), steps)));
    float dt = first;
    do {
        const float next = AtMostOne(Add(dt, t));
        float current[3];
        mStrategy.ItemPosition(ItemOf(data), next, current);
        const float d = Distance(current, mLast);
        if (d >= kNear) {
            dt = Mul(dt, 0.5f);
            continue;
        }
        const float reached = Add(d, arc);
        if (reached >= mark) {
            do {
                const float along = Add(Mul(Div(Sub(mark, arc), d), dt), t);
                if (1.0f > along) DataFace(data)->Append(mark, along);
                mark = Add(mark, kSpacing);
            } while (reached >= mark);
        }
        Copy(mLast, current);
        t = next;
        arc = reached;
        dt = first;
    } while (1.0f > t);
    return arc;
}

void cPathStrategyCubicPrepare::AttachSegment(int32_t s, cIPathDataCubic *data, float arc)
{
    DataFace(data)->Append(arc, 1.0f);
    mArcTotal = Add(arc, mArcTotal);
    mWayPoint.Assign(mPath->WayPointAt(uint32_t(s) < 4 ? 0 : s - 3));
    mWayPoint.Get()->AddItem(ItemOf(data));
    mWayPoint.Get()->GetPosition(mScratch); // return not read
    mChordTotal = Add(Distance(mScratch, mPrevious), mChordTotal);
    mWayPoint.Get()->SetTime(mChordTotal);
    Copy(mPrevious, mScratch);
}

void cPathStrategyCubicPrepare::Segment(int32_t s)
{
    cIWayPoint *points[4];
    for (int k = 0; k < 4; ++k) points[k] = static_cast<cIWayPoint *>(mWayPoints[size_t(s) + k].Get());
    Ref<cIPathDataCubic> data;
    cIGZCOM *const framework = GZCOM();
    framework->GetClassObject(kDataClassId, kIidPathDataCubic, data.Out());
    Coefficients(points, data.Get());
    DataFace(data.Get())->SetStart(mArcTotal);
    DataFace(data.Get())->Clear();
    const float length = ChordLength(points);
    const int32_t steps = _mm_cvttss_si32(_mm_set_ss(Div(length, kStep)));
    const float arc = SampleArc(points, data.Get(), steps);
    AttachSegment(s, data.Get(), arc);
}

void cPathStrategyCubicPrepare::Retime()
{
    mPath->WayPointAt(0)->SetTime(0.0f);
    mPath->WayPointAt(Last())->SetTime(mArcTotal);
    for (int32_t i = 1; i < Last(); ++i) {
        mWayPoint.Assign(mPath->WayPointAt(i));
        const double time = mWayPoint.Get()->Time(); // st0
        mWayPoint.Get()->SetTime(Rescaled(time, mArcTotal, mChordTotal));
    }
}

void cPathStrategyCubicPrepare::Run()
{
    if (!HasWork()) return;
    ClearWayPoints();
    mPath->PositionOfWayPoint(mFirst, 0); // return not read
    MakeEndWayPoints(mFirst);
    mCount = mPath->WayPointCount();
    for (int32_t i = 0; i < mCount; ++i) MakeInnerWayPoint(i);
    Copy(mFirst, mPath->PositionOfWayPoint(mScratch, Last()));
    MakeEndWayPoints(mFirst);
    RemoveItems();
    mPath->WayPointAt(0)->GetPosition(mPrevious); // return not read
    const int32_t segments = int32_t(mWayPoints.size()) - 3;
    for (int32_t s = 0; s < segments; ++s) Segment(s);
    ClearWayPoints();
    Retime();
}

void cPathStrategyCubic::Prepare(void *path)
{
    cPathStrategyCubicPrepare frame(*this, static_cast<cIPath *>(path));
    frame.Run();
}

} // namespace nGZSceneDBAnim
