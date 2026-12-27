// Adding and removing curved pools with undo (src/ts/cTSUserToolUndoableCurvedPool.h). Built for size, as the original is.
#include "ts/cTSUserToolUndoableCurvedPool.h"

#include "rz/StaticGetters.h" // GetWorldDB
#include "world/WorldService.h"
#include "world/cWorldDB.h"

using nTSWorld::cIWorldCurvedPool;
using nTSWorld::cIWorldDB;
using nTSWorld::CurvedPoolRecord;

namespace {

constexpr int32_t kNoPool = -1;

cIWorldCurvedPool *PoolsOf(cIWorldDB *world) { return static_cast<cIWorldCurvedPool *>(world->GetCurvedPools()); }

} // namespace

// 0x6bf5ce
cTSUserToolUndoableCurvedPool::cTSUserToolUndoableCurvedPool() : mState(kNoChange) {}

// 0x6bf5fb
cTSUserToolUndoableCurvedPool::~cTSUserToolUndoableCurvedPool() = default;

// 0x6bf63a
cIGZUnknown *__cdecl cTSUserToolUndoableCurvedPool::Create()
{
    return static_cast<cITSUserToolUndoable *>(new cTSUserToolUndoableCurvedPool);
}

// 0x6bf672
uint32_t cTSUserToolUndoableCurvedPool::UndoSelf()
{
    ReverseAll();
    return 0;
}

uint32_t cTSUserToolUndoableCurvedPool::RedoSelf()
{
    ReverseAll();
    return 0;
}

// 0x6bf67a
uint32_t cTSUserToolUndoableCurvedPool::CommitSelf()
{
    ReverseAll();
    mPools.clear();
    mState = kNoChange;
    return 0;
}

// 0x6bf71d
bool cTSUserToolUndoableCurvedPool::AddPool(const nTSWorld::WorldCell *tile, uint32_t direction, int32_t *outId)
{
    const int32_t id = PoolsOf(static_cast<cIWorldDB *>(::GetWorldDB()))->AddPool(&tile->x, direction, kNoPool);
    *outId = id;
    if (id == kNoPool) return false;
    mPools.push_back({id, {tile->x, tile->y, tile->level}, direction});
    mState = kOnLot;
    return true;
}

// 0x6bf786
bool cTSUserToolUndoableCurvedPool::RemovePool(int32_t id)
{
    cIWorldCurvedPool *const pools = PoolsOf(static_cast<cIWorldDB *>(::GetWorldDB()));
    const CurvedPoolRecord *const record = pools->GetPool(id);
    if (!record) return false;
    const CurvedPoolRecord pool = *record; // gone with the pool
    if (!pools->RemovePool(pool.mId)) return false;
    mPools.push_back(pool);
    mState = kOffLot;
    return true;
}

// 0x6bf695
void cTSUserToolUndoableCurvedPool::ReverseAll()
{
    cIWorldCurvedPool *const pools = PoolsOf(worldsvc::GetWorldDB());
    bool done = true;
    for (const CurvedPoolRecord &pool : mPools) {
        if (mState == kOnLot) {
            done &= pools->RemovePool(pool.mId);
        } else {
            done &= pools->AddPool(pool.mTile, pool.mDirection, pool.mId) != kNoPool;
        }
    }
    if (done) mState = mState == kOnLot ? kOffLot : kOnLot;
}
