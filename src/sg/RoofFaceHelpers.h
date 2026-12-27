#pragma once
// Helpers the scene roofs' face bodies share (lane 261117p, moved out of src/sg/SquareSnowRoof.cpp; the diagonal roofs'
// files keep their own copies for now): the world database held for a call, its roof manager held while the faces are
// built, and the counts' wrapped sums.

#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "world/cBaseRoofType.h"
#include "world/cWorldDB.h"

#include <cstddef>
#include <cstdint>

namespace nTSSG {
namespace rooffaces {

// The world database for the call's length (no count kept; released by ScopedRef::ReleaseObject 0x1cbd79, also when
// the call unwinds).
struct WorldRef : ScopedRef {
    WorldRef() { AcquireWorldDBRef(this); }
    ~WorldRef() { ReleaseObject(); }
    WorldRef(const WorldRef &) = delete;
    WorldRef &operator=(const WorldRef &) = delete;
    nTSWorld::cIWorldDB *Db() const { return static_cast<nTSWorld::cIWorldDB *>(mObject); }
};

// The world's roof manager (slot 36), counted while held and otherwise unused; released at the end and when the call
// unwinds (the image's frames release it with 0x145d50, RZAutoRef::ReleaseUnguarded: a null test, then slot 2).
struct RoofsRef {
    void *roofs;
    // ORIGINAL-BUG: (0x3dc77a, 0x3dfc11, 0x3dbf59 and the other callers) the world database is asked for its roof manager without a null test (a failed lookup leaves the
    // reference null).
    explicit RoofsRef(const WorldRef &world) : roofs(world.Db()->GetRoofs())
    {
        if (roofs) As<cIGZUnknown>(roofs)->AddRef(); // the roof manager's cIWorldRoof face
    }
    ~RoofsRef()
    {
        if (roofs) As<cIGZUnknown>(roofs)->Release();
    }
    RoofsRef(const RoofsRef &) = delete;
    RoofsRef &operator=(const RoofsRef &) = delete;
};

// The counts' sums as the image's lea forms them: wrapped words.
inline int32_t Plus(int32_t a, int32_t b)
{
    return static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b));
}

} // namespace rooffaces
} // namespace nTSSG
