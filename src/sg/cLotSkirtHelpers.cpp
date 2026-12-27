// nTSSG::cLotSkirt's helpers (lane 261112o, row LT1a1): the height sample, the blend weights, the geometry range
// transform and the world lot's buffer clear. See sg/cLotSkirt.h.
#include "sg/cLotSkirt.h"

#include "game/vtable.h"
#include "gz/cGZEventReflector.h" // ReleaseIteratorRange 0x146670
#include "sg/cLotImposterDisplay.h" // nTSSG::SourcedRef (0x2b1fb0)
#include "sg/cLotSkirtFloat.h"
#include "world/cWorldDB.h"

#include <cmath>
#include "ifaces/cILotSkirt.h"

namespace nTSSG {

namespace {

constexpr uint32_t kPositionUsage = 0x5b830781;
constexpr uint32_t kNormalUsage = 0x3b83078b;

constexpr int kLotToWorldSlot = 14;    // cILotSkirt vf8_14 0x2fc310: (x, z, &wx, &wz)

constexpr float kWorldScale = 10.0f;   // 0xda8658
constexpr float kDeepOffset = 20.0f;   // 0xdad394
constexpr float kDeepRange = 15.0f;    // 0xdb35a8
constexpr float kShallowRange = 2.0f;  // 0xd9c69c
constexpr float kShallowScale = 0.5f;  // 0xd9c694

using skirt_float::Add; // NaN-first-operand order (sg/cLotSkirtFloat.h)
using skirt_float::Mul;

// The range's cursor brought back to begin (the workers' first step; SourcedRef::Sync's steps).
void Rewind(SkirtVector3Range &r)
{
    reinterpret_cast<SourcedRef *>(&r)->Sync();
}

} // namespace

SkirtRangeArg::SkirtRangeArg(const SkirtRangeArg &other)
{
    r.mCurrent = other.r.mCurrent->Clone();
    if (r.mCurrent) r.mCurrent->AddRef();
    r.mBegin = other.r.mBegin;
    if (r.mBegin) r.mBegin->AddRef();
    r.mEnd = other.r.mEnd;
    if (r.mEnd) r.mEnd->AddRef();
}

SkirtRangeArg::~SkirtRangeArg()
{
    nGZEvent::ReleaseIteratorRange(reinterpret_cast<cIGZUnknown *const *>(&r));
}

// 0x2f55f0.
void __cdecl AppendTransformedRange(SkirtRangeArg range, std::vector<SkirtVector3> *out, uint32_t usage,
                                    const SkirtMatrix4 *positions, const SkirtMatrix3 *normals)
{
    if (usage == kNormalUsage)
        AppendTransformedNormals(range, out, *normals);
    else if (usage == kPositionUsage)
        AppendProjectedPositions(range, out, *positions);
}

// 0x2f5970.
void __cdecl AppendProjectedPositions(SkirtRangeArg range, std::vector<SkirtVector3> *out, SkirtMatrix4 m)
{
    SkirtVector3Range &r = range.r;
    Rewind(r);
    while (!r.mCurrent->IsEqual(r.mEnd)) {
        const SkirtVector3 p = r.mCurrent->Get();
        const float x = p.v[0], y = p.v[1], z = p.v[2];
        // In the original's operand order, through Add / Mul.
        auto row = [&](int i) {
            return Add(Add(Add(Mul(m.m[i + 1], y), Mul(m.m[i], x)), Mul(m.m[i + 2], z)), m.m[i + 3]);
        };
        const float w = 1.0f / row(12);
        SkirtVector3 q;
        q.v[0] = Mul(row(0), w);
        q.v[1] = Mul(row(4), w);
        q.v[2] = Mul(row(8), w);
        out->push_back(q);
        r.mCurrent->Next();
    }
}

// 0x2f5760.
void __cdecl AppendTransformedNormals(SkirtRangeArg range, std::vector<SkirtVector3> *out, SkirtMatrix3 m)
{
    SkirtVector3Range &r = range.r;
    Rewind(r);
    while (!r.mCurrent->IsEqual(r.mEnd)) {
        const SkirtVector3 p = r.mCurrent->Get();
        const float x = p.v[0], y = p.v[1], z = p.v[2];
        // In the original's operand order, through Add / Mul (see there).
        const float tx = Add(Add(Mul(x, m.m[0]), Mul(y, m.m[1])), Mul(z, m.m[2]));
        const float ty = Add(Add(Mul(m.m[3], x), Mul(m.m[4], y)), Mul(m.m[5], z));
        const float tz = Add(Add(Mul(m.m[6], x), Mul(m.m[7], y)), Mul(m.m[8], z));
        const float squared = Add(Add(Mul(tx, tx), Mul(ty, ty)), Mul(tz, tz));
        const float length = static_cast<float>(std::sqrt(static_cast<double>(squared)));
        const float scale = 1.0f / length;
        SkirtVector3 q;
        q.v[0] = Mul(scale, tx);
        q.v[1] = Mul(scale, ty);
        q.v[2] = Mul(tz, scale);
        out->push_back(q);
        r.mCurrent->Next();
    }
}

// 0x3bc7e0.
void LotGeometryBuffers::Clear()
{
    for (SkirtVectorSpan &v : mVectors)
        if (v.mBegin != v.mEnd) v.mEnd = v.mBegin;
    mCount = 0;
}

// 0x2fb310.
void cLotSkirt::Sample(int32_t x, int32_t z, float out[3])
{
    if (mLotTerrain == nullptr) return;
    int32_t wx = 0, wz = 0;
    As<ifaces::cILotSkirt>(static_cast<cILotSkirt *>(this))->LotToWorldTile(x, z, &wx, &wz);
    const int32_t sx = static_cast<int32_t>(static_cast<float>(wx) * kWorldScale);
    const int32_t sz = static_cast<int32_t>(static_cast<float>(wz) * kWorldScale);
    out[0] = static_cast<float>(sx);
    out[1] = static_cast<float>(sz);
    const bool onEdge = sx == 0 || sz == 0 || sx == mLotWidth || sz == mLotDepth;
    const bool withinLot = sx >= 0 && sz >= 0 && sx <= mLotWidth && sz <= mLotDepth;
    if (onEdge && withinLot) {
        out[2] = mTerrain->GetGroundElevation(sx, sz);
        return;
    }
    const int32_t index = (wz - mMinZ) * (mMaxX - mMinX + 1) - mMinX + wx;
    const uint32_t count = static_cast<uint32_t>(mHeightsEnd - mHeightsBegin);
    out[2] = index >= 0 && static_cast<uint32_t>(index) < count ? mHeightsBegin[index] : 0.0f;
}

// 0x2fb930.
bool cLotSkirt::AnySampleAtOrBelowLevel(int32_t x, int32_t z)
{
    for (int32_t i = x - 2; i <= x + 2; ++i) {
        for (int32_t j = z - 2; j <= z + 2; ++j) {
            // ORIGINAL-BUG: without a lot terrain Sample writes nothing and the height compared is whatever the stack
            // held (the build only runs with one).
            float sample[3];
            Sample(i, j, sample);
            if (mLevel >= sample[2]) return true;
        }
    }
    return false;
}

// 0x2fae90.
void cLotSkirt::DeepWeights(Position position, float out[2], int32_t x, int32_t z)
{
    const float distance = position.z - (mLevel - kDeepOffset);
    const bool nearLevel = AnySampleAtOrBelowLevel(x, z);
    float weight;
    if (0.0f > distance)
        weight = 0.0f;
    else if (kDeepRange > distance && nearLevel)
        weight = distance / kDeepRange;
    else
        weight = 1.0f;
    out[0] = weight;
    out[1] = weight;
}

// 0x2fb440.
void cLotSkirt::ShallowWeights(Position position, float out[2], int32_t x, int32_t z)
{
    const float distance = position.z - mLevel;
    const bool nearLevel = AnySampleAtOrBelowLevel(x, z);
    float weight;
    if (0.0f > distance)
        weight = 0.0f;
    else if (kShallowRange > distance && nearLevel)
        weight = distance * kShallowScale;
    else
        weight = 1.0f;
    out[0] = weight;
    out[1] = weight;
}

} // namespace nTSSG
