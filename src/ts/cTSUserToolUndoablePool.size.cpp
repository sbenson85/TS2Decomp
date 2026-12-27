// Adding and removing pools with undo (src/ts/cTSUserToolUndoablePool.h). Built for size, as the original is.
#include "ts/cTSUserToolUndoablePool.h"

#include "rz/StaticGetters.h" // GetWorldDB
#include "world/WorldService.h"
#include "world/cWorldDB.h"
#include "world/cWorldPool.h"

using nTSWorld::cIWorldDB;
using nTSWorld::cIWorldPool;

namespace {

constexpr int32_t kNoPool = -1;

cIWorldPool *PoolsOf(cIWorldDB *world) { return static_cast<cIWorldPool *>(world->GetPools()); }

} // namespace

// 0x6bf211
cTSUserToolUndoablePool::Pool::Pool(int32_t id, const GroundCursorPos &low, const GroundCursorPos &high,
                                    int32_t unidentified18, float unidentified1c, float unidentified20)
    : mId(id),
      mLow(low),
      mHigh(high),
      mUnidentified18(unidentified18),
      mUnidentified1c(unidentified1c),
      mUnidentified20(unidentified20)
{
}

// 0x6bf265
cTSUserToolUndoablePool::cTSUserToolUndoablePool() : mState(kNoChange) {}

// 0x6bf292
cTSUserToolUndoablePool::~cTSUserToolUndoablePool() = default;

// 0x6bf2d1
cIGZUnknown *__cdecl cTSUserToolUndoablePool::Create()
{
    return static_cast<cITSUserToolUndoable *>(new cTSUserToolUndoablePool);
}

// 0x6bf309
uint32_t cTSUserToolUndoablePool::UndoSelf()
{
    ReverseAll();
    return 0;
}

uint32_t cTSUserToolUndoablePool::RedoSelf()
{
    ReverseAll();
    return 0;
}

// 0x6bf311
uint32_t cTSUserToolUndoablePool::CommitSelf()
{
    ReverseAll();
    mPools.clear();
    mState = kNoChange;
    return 0;
}

// 0x6bf3db
bool cTSUserToolUndoablePool::AddPool(const GroundCursorPos *low, const GroundCursorPos *high, int32_t unidentified18,
                                      float unidentified1c, float unidentified20, int32_t *outId)
{
    cIWorldPool *const pools = PoolsOf(static_cast<cIWorldDB *>(::GetWorldDB()));
    const int32_t id = pools->AddPool(&low->x, &high->x, unidentified18, unidentified1c, unidentified20, kNoPool);
    *outId = id;
    if (id == kNoPool) return false;
    mPools.push_back(Pool(id, *low, *high, unidentified18, unidentified1c, unidentified20));
    mState = kOnLot;
    return true;
}

// 0x6bf46a
bool cTSUserToolUndoablePool::RemovePool(int32_t id)
{
    cIWorldPool *const pools = PoolsOf(static_cast<cIWorldDB *>(::GetWorldDB()));
    const nTSWorld::PoolRecord *const record = pools->GetPool(id);
    if (!record) return false;
    const GroundCursorPos low{record->mX, record->mY, record->mLevel};
    const GroundCursorPos high{static_cast<float>(record->mWidth) + low.x, static_cast<float>(record->mHeight) + low.y,
                               low.level};
    const Pool pool(record->mId, low, high, record->mUnidentified18, record->mUnidentified1c, record->mUnidentified20);
    if (!pools->RemovePool(pool.mId)) return false;
    mPools.push_back(pool);
    mState = kOffLot;
    return true;
}

// 0x6bf32c
void cTSUserToolUndoablePool::ReverseAll()
{
    cIWorldPool *const pools = PoolsOf(worldsvc::GetWorldDB());
    bool done = true;
    for (const Pool &pool : mPools) {
        if (mState == kOnLot) {
            done &= pools->RemovePool(pool.mId);
        } else {
            done &= pools->AddPool(&pool.mLow.x, &pool.mHigh.x, pool.mUnidentified18, pool.mUnidentified1c,
                                   pool.mUnidentified20, pool.mId) != kNoPool;
        }
    }
    if (done) mState = mState == kOnLot ? kOffLot : kOnLot;
}
