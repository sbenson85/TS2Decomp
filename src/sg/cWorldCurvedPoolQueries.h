#pragma once
// The two calls the curved pool geometry node and manager make on nTSWorld::cWorldCurvedPool (the world DB's slot 38
// object, world/cWorldCurvedPool.h): one pool's record and the list of pool ids. Names ours; the slots before them are not called here.
#include "gz/PadSlots.h"
#include "gz/cIGZPropertySet.h" // GZServiceAllocator

#include <cstdint>
#include <vector>

namespace nTSSG {

struct CurvedPoolRecord {
    int32_t mId;            // +0x00 the pool's id (its key; neither caller reads it)
    int32_t mTile[3];       // +0x04 x, y, level
    uint32_t mDirection;    // +0x10 0, 2, 4 or 6 (the quadrant the curve turns to)
};

using CurvedPoolIds = std::vector<int32_t, GZServiceAllocator<int32_t>>;

namespace curved_pool_queries_detail {
struct NoSlots {};
} // namespace curved_pool_queries_detail

class cIWorldCurvedPoolQueries : public padslots::PadAfter<curved_pool_queries_detail::NoSlots, 10> {
public:
    virtual const CurvedPoolRecord *GetPool(int32_t id) = 0; // 10
    virtual void ListPools(CurvedPoolIds *out) = 0;          // 11
};

} // namespace nTSSG
