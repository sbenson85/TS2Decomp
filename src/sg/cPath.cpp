#include "sg/cPath.h"

#include "rz/StaticGetters.h"
#include "sg/cPathData.h"
#include "sg/cPathStrategy.h"

// The constructor's and destructor's hook entries (sg/cPath.h).
#pragma comment(linker, "/alternatename:_AN_cPath_Constructor=??0cPath@nGZSceneDBAnim@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cPath_Destructor=??1cPath@nGZSceneDBAnim@@UAE@XZ")

namespace nGZSceneDBAnim {

using paths::Add;
using paths::Div;
using paths::Mul;
using paths::Sub;

namespace {

constexpr uint32_t kIidUnknown = 1;
constexpr uint32_t kWayPointClassId = 0xdc1d30cb, kIidWayPoint = 0x3c1d30c7;


} // namespace

// 0x9f5630.
cPath::cPath() = default;

// 0x9f5700. The waypoints removed one by one (this class's RemoveAll, called directly), the strategy cleared before its
// release, then the members destroyed (the strategy's of null).
cPath::~cPath()
{
    cPath::RemoveAll();
    mStrategy.Reset();
}

// 0x9f59a0 (the original null-checks each step, its operator new throws rather than return null).
cIGZUnknown *__cdecl cPath::Create() { return static_cast<cIGZUnknown *>(new cPath); }

// 0x9f5a20.
uint32_t __cdecl cPath::ClassId() { return kClassId; }

// 0x9f6150 (after its vtordisp thunk 0x9f6140, in one function). AddRef'd through the cIGZUnknown.
bool cPath::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == kIidUnknown) *ppv = static_cast<cIGZUnknown *>(this);
    else if (riid == cIPath::kIid) *ppv = static_cast<cIPath *>(this);
    else return false;
    AddRef();
    return true;
}

// 0x9f57f0 (shared).
uint32_t cPath::AddRef() { return ++mRefCount; }

// 0x9f61b0 (shared).
uint32_t cPath::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

// A new waypoint from the director's framework (counted by the local, which a throw unwinds), stored by `store`, then
// told its path, position, kind and word.
template <class Store>
void cPath::MakeWayPoint(const uint32_t *position, uint32_t kind, uint32_t word, Store &&store)
{
    fx::CountedRef<cIWayPoint> local;
    GZCOM()->GetClassObject(kWayPointClassId, kIidWayPoint, local.Address());
    store(local);
    local->SetOwner(static_cast<cIPath *>(this));
    local->SetPosition(position);
    local->SetKind(kind);
    local->SetWord(word);
    mPrepared = false;
}

// 0x9f5800 (behind its vtordisp thunk 0x9f57f8, in one function): appended.
void cPath::AddWayPoint(const uint32_t *position, uint32_t kind, uint32_t word)
{
    MakeWayPoint(position, kind, word, [&](const fx::CountedRef<cIWayPoint> &local) { mWayPoints.push_back(local); });
}

// 0x9f5cc0 (behind its vtordisp thunk 0x9f5ca9): inserted before `index` (not checked).
void cPath::InsertWayPoint(const uint32_t *position, int32_t index, uint32_t kind, uint32_t word)
{
    MakeWayPoint(position, kind, word, [&](const fx::CountedRef<cIWayPoint> &local) {
        mWayPoints.insert(mWayPoints.begin() + index, local);
    });
}

// 0x9f6230 (behind its vtordisp thunk 0x9f6219): the waypoint at `index` (not checked) told it has no path, then
// erased: the later ones move down (counted assignment), the last slot is released.
void cPath::RemoveWayPoint(int32_t index)
{
    mWayPoints[index]->SetOwner(nullptr);
    mWayPoints.erase(mWayPoints.begin() + index);
    mPrepared = false;
}

// 0x9f61e0 (behind its vtordisp thunk 0x9f61c9): from the last, each removed (the count read once).
void cPath::RemoveAll()
{
    for (int32_t i = WayPointCount() - 1; i >= 0; --i)
        RemoveWayPoint(i);
}

// 0x9f6370 (behind its vtordisp thunk 0x9f6365).
void cPath::SetPosition(int32_t index, const uint32_t *position)
{
    mWayPoints[index]->SetPosition(position);
    mPrepared = false;
}

// 0x9f6320 (behind its thunk).
void cPath::SetStrategy(cIPathStrategy *strategy)
{
    mStrategy.Assign(strategy);
    mPrepared = false;
}

// 0x9f63a0 (behind its thunk): once per change, the strategy (if any) told the path.
void cPath::Prepare()
{
    if (mPrepared || !mStrategy.Get()) return;
    mStrategy->Prepare(static_cast<cIPath *>(this));
    mPrepared = true;
}

// 0x9d3e10 (shared, behind its vtordisp thunk 0x9d3e07; slot 8 too).
cIWayPoint *cPath::WayPointAtConst(int32_t index) { return mWayPoints[index].Get(); }
cIWayPoint *cPath::WayPointAt(int32_t index) { return mWayPoints[index].Get(); }

// 0x9f6440 (behind its vtordisp thunk 0x9f642d).
float *cPath::PositionOfWayPoint(float *out, int32_t index)
{
    mWayPoints[index]->GetPosition(out);
    return out;
}

// 0x9f6410 (behind its vtordisp thunk 0x9f6404).
float cPath::StartTime(int32_t index) { return mWayPoints[index]->ItemAt(0)->Start(); }

// 0x9f63f0 (behind its vtordisp thunk 0x9f63da).
double cPath::TimeAt(int32_t index) { return mWayPoints[index]->Time(); }

// 0x9f5a70 (behind its vtordisp thunk 0x9f5a60): the first waypoint (from the last when `backwards`) farther than
// `radius` from `position` (a NaN distance is not), or -1.
int32_t cPath::FindOutside(const float *position, float radius, bool backwards)
{
    const float limit = Mul(radius, radius);
    const int32_t count = WayPointCount();
    const auto outside = [&](int32_t i) {
        float at[3];
        const float *const p = mWayPoints[i]->GetPosition(at);
        const float dy = Sub(p[1], position[1]), dx = Sub(p[0], position[0]), dz = Sub(p[2], position[2]);
        return Add(Add(Mul(dy, dy), Mul(dx, dx)), Mul(dz, dz)) > limit;
    };
    if (backwards) {
        for (int32_t i = count - 1; i >= 0; --i)
            if (outside(i)) return i;
    } else {
        for (int32_t i = 0; i < count; ++i)
            if (outside(i)) return i;
    }
    return -1;
}

// 0x9f5c80 (behind its vtordisp thunk 0x9f5b8a).
int32_t cPath::FindWayPoint(const cIWayPoint *wayPoint)
{
    for (size_t i = 0; i < mWayPoints.size(); ++i)
        if (mWayPoints[i].Get() == wayPoint) return int32_t(i);
    return -1;
}

// 0x9f5c20 (behind its vtordisp thunk 0x9f5b82): from `start`, the index before the first waypoint whose start time is at
// or past `time` (a NaN is not); else the last index.
int32_t cPath::WayPointBefore(float time, int32_t start)
{
    const int32_t count = WayPointCount();
    for (int32_t i = start; i < count; ++i)
        if (StartTime(i) >= time) return i - 1;
    return count - 1;
}

// 0x9f5ba0 (behind its vtordisp thunk 0x9f5b7a): from `start`, the first waypoint at exactly `position` (a NaN equals
// nothing), or -1.
int32_t cPath::FindPosition(const float *position, int32_t start)
{
    const int32_t count = WayPointCount();
    for (int32_t i = start; i < count; ++i) {
        float at[3];
        const float *const p = mWayPoints[i]->GetPosition(at);
        if (p[0] == position[0] && p[1] == position[1] && p[2] == position[2]) return i;
    }
    return -1;
}

// 0x9f5e00 (behind its vtordisp thunk 0x9f5df6): the position at `time` on the segment from the waypoint before it to
// the next: the strategy's position there projected onto the segment, the fraction clamped to [0, 1] (a NaN kept; a
// zero-length or NaN segment the start). With `skipKind1`, waypoints of kind 1 are stepped over, back then forth for the
// start and forth for the end; a start still of kind 1 answers the position of the waypoint before `time` again, an end
// of kind 1 the start's.
float *cPath::PositionAt(float *out, float time, bool skipKind1)
{
    const int32_t last = WayPointCount() - 1;
    int32_t i = WayPointBefore(time, 0);
    cIWayPoint *from = WayPointAtConst(i);
    if (skipKind1) {
        while (i > 0 && from->Kind() == 1)
            from = WayPointAtConst(--i);
        if (from->Kind() == 1) // asked again by the walk forward (the game's waypoints answer it twice)
            while (i < last && from->Kind() == 1)
                from = WayPointAtConst(++i);
        if (from->Kind() == 1) {
            WayPointAtConst(WayPointBefore(time, 0))->GetPosition(out);
            return out;
        }
    }
    int32_t n = i >= last ? i : i + 1;
    cIWayPoint *to = WayPointAtConst(n);
    if (skipKind1) {
        while (n < last && to->Kind() == 1)
            to = WayPointAtConst(++n);
        if (to->Kind() == 1) {
            from->GetPosition(out);
            return out;
        }
    }
    float a[3], b[3];
    const float *const pa = from->GetPosition(a);
    const float *const pb = to->GetPosition(b);
    const float dy = Sub(pb[1], pa[1]), dx = Sub(pb[0], pa[0]), dz = Sub(pb[2], pa[2]);
    const float length2 = Add(Add(Mul(dy, dy), Mul(dx, dx)), Mul(dz, dz));
    float s = 0.0f;
    if (length2 > 0.0f) {
        float at[3];
        const float *const q = StrategyPosition(at, time);
        float along = Add(Mul(Sub(q[0], pa[0]), dx), Mul(Sub(q[1], pa[1]), dy));
        along = Div(Add(along, Mul(Sub(q[2], pa[2]), dz)), length2);
        const float low = 0.0f > along ? 0.0f : along;
        s = 1.0f < low ? 1.0f : low;
    }
    const float x = Add(Mul(s, dx), pa[0]), y = Add(Mul(s, dy), pa[1]), z = Add(Mul(s, dz), pa[2]);
    out[0] = x;
    out[1] = y;
    out[2] = z;
    return out;
}

// 0x9d3fc0 (shared, behind its vtordisp thunk 0x9d3fb0).
int32_t cPath::WayPointCount() { return int32_t(mWayPoints.size()); }

// 0x9f5dc0 (behind its vtordisp thunk 0x9f5db2): the strategy's (not null-checked) position.
float *cPath::StrategyPosition(float *out, float time)
{
    mStrategy->Position(out, static_cast<cIPath *>(this), time);
    return out;
}

// 0x9f5960 (behind its vtordisp thunk 0x9f5950).
float *cPath::StrategyDirection(float *out, float time)
{
    mStrategy->Direction(out, static_cast<cIPath *>(this), time);
    return out;
}

// 0x9f5a30 (behind its vtordisp thunk 0x9f5a26).
float cPath::StrategyHeading(float time) { return mStrategy->Heading(static_cast<cIPath *>(this), time); }

// 0x9f5920 (behind its vtordisp thunk 0x9f590c).
float cPath::TurnAt(float time) { return mStrategy->Curvature(static_cast<cIPath *>(this), time); }

// 0x9f6100 (behind its vtordisp thunk 0x9f60f4): with more than one waypoint the last one's start time (the count asked
// again), else 0.
double cPath::Length()
{
    if (WayPointCount() <= 1) return 0.0;
    return double(StartTime(WayPointCount() - 1));
}

// 0x242060 (shared, behind its vtordisp thunk 0x9d8f1a).
cIPathStrategy *cPath::GetStrategy() { return mStrategy.Get(); }

// 0x9d6880 (shared, behind its vtordisp thunk 0x9d686e).
bool cPath::IsPrepared() { return mPrepared; }

} // namespace nGZSceneDBAnim
