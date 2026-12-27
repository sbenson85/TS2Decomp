// The roof cover tests (src/sg/RoofCover.h; lane 261116e, row LT3d of docs/subsystems/scenegraph.md). Built for speed
// (/O2), as the original; the floats in the image's SSE operand order (world/RoofMath.h), the x87 answers of the roof
// manager's slots 30 / 42 and the world database's slot 95 stored as floats before use.
#include "sg/RoofCover.h"
#include "sg/RoofFaces.h"

#include "game/original.h"
#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cIWorldRoof.h"
#include "misc/ClassesRound3.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "sg/cBaseSGRoof.h"
#include "simantics/ServiceRefVector.h"
#include "world/RoofMath.h"
#include "world/cWorldDB.h"

#include <cstdint>
#include <cstring>

namespace nTSSG {

namespace {

using ifaces::cIWorldRoof;
using nTSWorld::cIWorldDB;
using nTSWorld::tRoofObject;
using nTSWorld::roof::AddS;
using nTSWorld::roof::SubS;

constexpr float kHigherMargin = 0.05f; // 0xdaf068: 0x3edd90's slack under this roof's height
constexpr float kCoverMargin = 0.01f;  // 0xda74e8: how far above this roof another must stand
constexpr int32_t kRoofIdsAll = 1;     // the roof manager's slot 26 / 27 third word as the callers pass it
constexpr int32_t kRoofIdsNear = 6;

// 0x7e17e0: whether the roof kind is a diagonal one (10-14, 19-21) is ours, nTSSG::RoofKindIsDiagonal (sg/RoofFaces.h).

// The world database for the call's length: acquired from the framework service, released (no count kept) at the end.
struct WorldRef : ScopedRef {
    WorldRef() { AcquireWorldDBRef(this); }
    ~WorldRef() { ReleaseObject(); }
    cIWorldDB *Db() const { return static_cast<cIWorldDB *>(mObject); }
};

// The roof manager (cIWorldDB slot 36), counted while held. The original calls through it unchecked.
struct RoofsRef {
    explicit RoofsRef(void *roofs) : mRoofs(static_cast<cIWorldRoof *>(roofs))
    {
        if (mRoofs) reinterpret_cast<cIGZUnknown *>(mRoofs)->AddRef(); // receiver: the cIWorldRoof face (a cIGZUnknown)
    }
    ~RoofsRef()
    {
        if (mRoofs) reinterpret_cast<cIGZUnknown *>(mRoofs)->Release(); // receiver: the same face
    }
    RoofsRef(const RoofsRef &) = delete;
    RoofsRef &operator=(const RoofsRef &) = delete;
    cIWorldRoof *operator->() const { return mRoofs; }
    cIWorldRoof *mRoofs;
};

// The level's roof ids (uint32 each), filled by the roof manager in an allocator-service block.
struct IdList : ServiceBlockVector {
    IdList() { mFirst = mLast = mEnd = nullptr; }
    ~IdList() { FreeBlock(); }
    IdList(const IdList &) = delete;
    IdList &operator=(const IdList &) = delete;
};

// What the roof manager's slot 32 reads (x, y), with the level the callers store after them.
struct PointOnLevel {
    float x, y;
    int32_t level;
};

const tRoofObject *Roof(cIWorldRoof *roofs, uint32_t id)
{
    return static_cast<const tRoofObject *>(roofs->GetRoof(id));
}
int32_t LevelOf(const tRoofObject *roof) { return static_cast<int32_t>(roof->mLevel); }
// The roof's height offset (+0x28, a float).
float OffsetOf(const tRoofObject *roof)
{
    float f;
    std::memcpy(&f, &roof->mPitch, 4);
    return f;
}

// A float's bits on one ordered integer line: negatives as 0 minus their magnitude.
int32_t Ordered(float f)
{
    uint32_t bits;
    std::memcpy(&bits, &f, 4);
    return (bits & 0x80000000u) ? static_cast<int32_t>(0u - (bits & 0x7fffffffu)) : static_cast<int32_t>(bits);
}
// Whether a is within -32 .. 31 units in the last place of b (the difference wraps as the original's does).
bool Near(float a, float b)
{
    const int32_t d = static_cast<int32_t>(static_cast<uint32_t>(Ordered(a)) - static_cast<uint32_t>(Ordered(b)));
    return (d >> 5) == (d >> 31);
}

// The level's roof ids start, relative to the world's lowest level (cIWorldDB slot 88), wrapping.
int32_t LevelIndex(cIWorldDB *db, int32_t level)
{
    return static_cast<int32_t>(static_cast<uint32_t>(level) - static_cast<uint32_t>(db->GetMinLevel()));
}

bool InKinds101113(int32_t kind) { return kind == 10 || kind == 11 || kind == 13; }
bool InKinds431(int32_t kind) { return kind == 4 || kind == 3 || kind == 1; }

// 0x3ecf00's footprint test along one axis: this roof's low side beyond the point and matching the other's, or the
// point beyond this roof's high side and that matching the other's.
bool SharesSide(float v, float ownMin, float otherMin, float ownMax, float otherMax)
{
    if (ownMin > v && Near(ownMin, otherMin)) return true;
    if (!(v > ownMax)) return false;
    return Near(ownMax, otherMax);
}

} // namespace

void __cdecl RoofObjectBounds(const tRoofObject *roof, float *minX, float *minY, float *maxX, float *maxY)
{
    // Each output the bits of one corner word: the first unless the comparison (false for a NaN) picks the second.
    const float *x0 = &roof->mX0, *y0 = &roof->mY0, *x1 = &roof->mX1, *y1 = &roof->mY1;
    std::memcpy(minX, *x0 > *x1 ? x1 : x0, 4);
    std::memcpy(minY, *y0 > *y1 ? y1 : y0, 4);
    std::memcpy(maxX, *x1 > *x0 ? x1 : x0, 4);
    std::memcpy(maxY, *y1 > *y0 ? y1 : y0, 4);
}

bool __cdecl IsRoofInnerEdgeOnOtherRoof(uint32_t roofId, const float *point, int32_t level)
{
    WorldRef world;
    RoofsRef roofs(world.Db()->GetRoofs());
    IdList ids;
    roofs->GetRoofIdsNearLevel(&ids, LevelIndex(world.Db(), level), kRoofIdsNear);
    const uint32_t *const end = static_cast<const uint32_t *>(ids.mLast);
    const float at[2] = {point[0], point[1]};
    const float own = roofs->RoofHeightAt(roofId, at[0], at[1], level, 1);
    const float margin = world.Db()->GetWallHeight();
    for (const uint32_t *it = static_cast<const uint32_t *>(ids.mFirst); it != end; ++it) {
        const uint32_t id = *it;
        if (id == roofId) continue;
        const float height = roofs->RoofHeightAt(id, at[0], at[1], level, 1);
        if (!(height > SubS(own, kHigherMargin))) continue;
        float minX, minY, maxX, maxY;
        RoofObjectBounds(Roof(roofs.mRoofs, id), &minX, &minY, &maxX, &maxY);
        // The other roof's footprint drawn in by the margin on every side; its four sides as lines.
        minX = AddS(minX, margin);
        minY = AddS(minY, margin);
        maxX = SubS(maxX, margin);
        maxY = SubS(maxY, margin);
        const RoofEdgeLine low{minX, minY, SubS(maxX, minX), SubS(minY, minY)};
        const RoofEdgeLine high{minX, maxY, SubS(maxX, minX), SubS(maxY, maxY)};
        const RoofEdgeLine left{minX, minY, SubS(minX, minX), SubS(maxY, minY)};
        const RoofEdgeLine right{maxX, minY, SubS(maxX, maxX), SubS(maxY, minY)};
        if (low.IsOnLine(at) || high.IsOnLine(at) || left.IsOnLine(at) || right.IsOnLine(at)) continue;
        return true;
    }
    return false;
}

bool __cdecl IsRoofPointCovered(uint32_t roofId, const float *point, int32_t level, float *height, uint32_t)
{
    WorldRef world;
    RoofsRef roofs(world.Db()->GetRoofs());
    const bool halfGranularity = Near(roofs->GetRoofGranularity(), 0.5f);
    PointOnLevel where{point[0], point[1], level};
    if (!roofs->RoofContainsPoint(roofId, &where.x)) return false;

    IdList ids;
    roofs->GetRoofIdsOnLevel(&ids, LevelIndex(world.Db(), level), kRoofIdsAll);
    const uint32_t *const end = static_cast<const uint32_t *>(ids.mLast);
    const float x = point[0], y = point[1]; // read again after the list
    const float own = roofs->RoofHeightAt(roofId, x, y, level, 1);
    const tRoofObject *const self = Roof(roofs.mRoofs, roofId);
    const bool selfOnEdge = roofs->RoofEdgeAt(roofId, x, y);
    for (const uint32_t *it = static_cast<const uint32_t *>(ids.mFirst); it != end; ++it) {
        const uint32_t id = *it;
        if (id == roofId) continue;
        const tRoofObject *const other = Roof(roofs.mRoofs, id);
        const bool otherOnEdge = roofs->RoofEdgeAt(id, x, y);
        const float otherHeight = roofs->RoofHeightAt(id, x, y, level, 1);
        const int32_t kind = other->mType;
        if (kind == 19 || kind == 20 || kind == 21) continue;
        if (LevelOf(other) > level && otherOnEdge) continue;
        const float rise = RoofKindIsDiagonal(kind) && LevelOf(other) == level && Near(OffsetOf(other), OffsetOf(self))
                               ? otherHeight
                               : SubS(otherHeight, OffsetOf(self));
        if (!(rise > AddS(own, kCoverMargin))) continue;
        if (InKinds101113(other->mType) && LevelOf(self) == LevelOf(other) && otherOnEdge) {
            if (!InKinds101113(self->mType)) continue;
            if (self->mRidgeAlongX != other->mRidgeAlongX) continue;
            if (selfOnEdge) continue;
        }
        if (halfGranularity || LevelOf(self) == LevelOf(other) || rise > AddS(own, OffsetOf(self))) return true;
    }
    *height = own;
    return false;
}

bool __cdecl IsRoofEdgeCovered(uint32_t roofId, const float *point, int32_t level, float *height, uint32_t noHalfTest)
{
    WorldRef world;
    RoofsRef roofs(world.Db()->GetRoofs());
    const bool twice = static_cast<uint8_t>(noHalfTest) != 0;
    bool halfGranularity = false;
    if (!twice) halfGranularity = Near(roofs->GetRoofGranularity(), 0.5f);
    PointOnLevel where{point[0], point[1], level};
    if (!roofs->RoofContainsPoint(roofId, &where.x)) return false;

    IdList ids;
    roofs->GetRoofIdsOnLevel(&ids, LevelIndex(world.Db(), level), kRoofIdsAll);
    const uint32_t *const end = static_cast<const uint32_t *>(ids.mLast);
    const float x = point[0], y = point[1]; // read again after the list
    const float own = roofs->RoofHeightAt(roofId, x, y, level, 1);
    const tRoofObject *const self = Roof(roofs.mRoofs, roofId);
    float selfMinX, selfMinY, selfMaxX, selfMaxY;
    RoofObjectBounds(self, &selfMinX, &selfMinY, &selfMaxX, &selfMaxY);
    roofs->RoofEdgeAt(roofId, x, y); // the answer is not used
    for (const uint32_t *it = static_cast<const uint32_t *>(ids.mFirst); it != end; ++it) {
        const uint32_t id = *it;
        if (id == roofId) continue;
        const tRoofObject *const other = Roof(roofs.mRoofs, id);
        const float otherHeight = roofs->RoofHeightAt(id, x, y, level, 1);
        const int32_t kind = other->mType;
        switch (kind) {
        case 7: case 8: case 9: case 16: case 17: case 18: case 22: continue;
        default: break;
        }
        float rise;
        if (!RoofKindIsDiagonal(kind) && Near(OffsetOf(other), OffsetOf(self))) {
            rise = otherHeight;
        } else {
            if (roofs->RoofEdgeAt(id, x, y)) continue;
            const float offset = OffsetOf(self);
            rise = SubS(otherHeight, offset);
            if (twice) rise = SubS(rise, offset);
        }
        if (!(rise > AddS(own, kCoverMargin))) continue;
        if (InKinds431(other->mType) && LevelOf(self) == LevelOf(other) && roofs->RoofEdgeAt(id, x, y)) {
            const int32_t selfKind = self->mType;
            if (!InKinds431(selfKind) && selfKind != 15) continue;
            if (self->mRidgeAlongX != other->mRidgeAlongX) continue;
            float otherMinX, otherMinY, otherMaxX, otherMaxY;
            RoofObjectBounds(other, &otherMinX, &otherMinY, &otherMaxX, &otherMaxY);
            const bool shares = self->mRidgeAlongX == 0 ? SharesSide(y, selfMinY, otherMinY, selfMaxY, otherMaxY)
                                                   : SharesSide(x, selfMinX, otherMinX, selfMaxX, otherMaxX);
            if (!shares) continue;
        }
        if (halfGranularity || LevelOf(self) == LevelOf(other) || rise > AddS(own, OffsetOf(self))) return true;
    }
    *height = own;
    return false;
}

bool __cdecl IsPagodaPointCovered(uint32_t roofId, const float *point, int32_t level, uint32_t)
{
    WorldRef world;
    RoofsRef roofs(world.Db()->GetRoofs());
    PointOnLevel where{point[0], point[1], level};
    if (!roofs->RoofContainsPoint(roofId, &where.x)) return false;

    IdList ids;
    roofs->GetRoofIdsOnLevel(&ids, LevelIndex(world.Db(), level), kRoofIdsAll);
    const uint32_t *const end = static_cast<const uint32_t *>(ids.mLast);
    const float x = point[0], y = point[1]; // read again after the list
    const float own = roofs->RoofHeightAt(roofId, x, y, level, 1);
    const tRoofObject *const self = Roof(roofs.mRoofs, roofId);
    float minX, minY, maxX, maxY; // not used
    RoofObjectBounds(self, &minX, &minY, &maxX, &maxY);
    roofs->RoofEdgeAt(roofId, x, y); // the answer is not used
    for (const uint32_t *it = static_cast<const uint32_t *>(ids.mFirst); it != end; ++it) {
        const uint32_t id = *it;
        if (id == roofId) continue;
        const tRoofObject *const other = Roof(roofs.mRoofs, id);
        const float otherHeight = roofs->RoofHeightAt(id, x, y, level, 1);
        switch (other->mType) {
        case 7: case 8: case 9: case 22: continue;
        default: break;
        }
        if (!(otherHeight > AddS(own, kCoverMargin))) continue;
        if (roofs->RoofEdgeAt(id, x, y)) continue;
        if (LevelOf(self) < LevelOf(other)) return true;
    }
    return false;
}

} // namespace nTSSG
