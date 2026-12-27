// The half pagoda's roof cover test (src/sg/RoofCoverHalfPagoda.h; lane 261117i, scenegraph row LT3j6). Built for speed
// (/O2), as the original; floats in the image's SSE operand order (world/RoofMath.h), the x87 answer of the roof
// manager's slot 30 stored as a float before use. The world / roof manager / id list holders are those of
// sg/RoofCover.cpp (file-local there).
#include "sg/RoofCoverHalfPagoda.h"
#include "sg/RoofFaces.h"

#include "gz/cIGZUnknown.h"
#include "ifaces/cIWorldRoof.h"
#include "misc/ClassesRound3.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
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

constexpr float kCoverMargin = 0.01f; // 0xda74e8: how far above this roof another must stand
constexpr int32_t kRoofIdsAll = 1;    // the roof manager's slot 26 third word

// The world database for the call's length (the framework service), released at the end.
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

// The level's roof ids (uint32 each) in an allocator-service block, freed by ServiceBlockVector::FreeBlock.
struct IdList : ServiceBlockVector {
    IdList() { mFirst = mLast = mEnd = nullptr; }
    ~IdList() { FreeBlock(); }
    IdList(const IdList &) = delete;
    IdList &operator=(const IdList &) = delete;
};

// What slot 32 reads (x, y), with the level stored after them.
struct PointOnLevel {
    float x, y;
    int32_t level;
};

const tRoofObject *Roof(cIWorldRoof *roofs, uint32_t id) { return static_cast<const tRoofObject *>(roofs->GetRoof(id)); }
int32_t LevelOf(const tRoofObject *roof) { return static_cast<int32_t>(roof->mLevel); }
float OffsetOf(const tRoofObject *roof) // +0x28, a float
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
// Whether a is within -32 .. 31 units in the last place of b (the difference wraps).
bool Near(float a, float b)
{
    const int32_t d = static_cast<int32_t>(static_cast<uint32_t>(Ordered(a)) - static_cast<uint32_t>(Ordered(b)));
    return (d >> 5) == (d >> 31);
}

bool InKinds101113(int32_t kind) { return kind == 10 || kind == 11 || kind == 13; }

} // namespace

bool __cdecl IsHalfPagodaPointCovered(uint32_t roofId, const float *point, int32_t level, uint32_t)
{
    WorldRef world;
    RoofsRef roofs(world.Db()->GetRoofs());
    PointOnLevel where{point[0], point[1], level};
    if (!roofs->RoofContainsPoint(roofId, &where.x)) return false;

    IdList ids;
    roofs->GetRoofIdsOnLevel(&ids, static_cast<int32_t>(static_cast<uint32_t>(level) -
                                                         static_cast<uint32_t>(world.Db()->GetMinLevel())),
                             kRoofIdsAll);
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
        if (LevelOf(other) > level && otherOnEdge) continue;
        const float rise = RoofKindIsDiagonal(other->mType) && LevelOf(other) == level &&
                                   Near(OffsetOf(other), OffsetOf(self))
                               ? otherHeight
                               : SubS(otherHeight, OffsetOf(self));
        if (!(rise > AddS(own, kCoverMargin))) continue;
        if (InKinds101113(other->mType)) {
            if (!InKinds101113(self->mType)) continue;
            if (self->mRidgeAlongX != other->mRidgeAlongX) continue;
            if (selfOnEdge && otherOnEdge) continue;
        }
        if (roofs->RoofEdgeAt(id, x, y)) continue;
        if (LevelOf(self) < LevelOf(other)) return true;
    }
    return false;
}

} // namespace nTSSG
