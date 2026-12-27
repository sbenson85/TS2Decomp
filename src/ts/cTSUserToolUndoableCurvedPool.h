#pragma once
// The undo record of the curved pool corners. RVAs are 1.18.0.187.
#include "ts/cTSUserToolUndoable.h"
#include "world/cWorldCurvedPool.h" // CurvedPoolRecord

#include <cstddef>
#include <cstdint>
#include <vector>

// cTSUserToolUndoableCurvedPool (vtables 0xdec49c +0, 27 slots, and 0xdec50c +4; 0x64 bytes): curved pools added to the lot,
// or removed from it.
class cTSUserToolUndoableCurvedPool : public cTSUserToolUndoable {
public:
    static constexpr uint32_t kClassId = 0xd16c8884;
    static constexpr uint32_t kVTable = 0xdec49c;
    static constexpr uint32_t kMessageVTable = 0xdec50c;

    // Where the record's pools are now.
    enum State : uint32_t {
        kNoChange = 0,
        kOnLot = 1,
        kOffLot = 2,
    };

    cTSUserToolUndoableCurvedPool();           // 0x6bf5ce
    ~cTSUserToolUndoableCurvedPool() override; // 0x6bf5fb (deleting 0x6bf61b)

    static cIGZUnknown *__cdecl Create(); // 0x6bf63a: the COM director's factory: new, uncounted

    uint32_t UndoSelf() override;   // 21: 0x6bf672
    uint32_t RedoSelf() override;   // 22: 0x6bf672, the same function: each turns the changes round
    uint32_t CommitSelf() override; // 23: 0x6bf67a: turns them round and forgets them

    // ---- for the tools ----

    // 25 (0x6bf71d, ret 0xc): a pool at the tile, turned to the direction. *outId is its id, -1 (and false) when there can
    // be none.
    virtual bool AddPool(const nTSWorld::WorldCell *tile, uint32_t direction, int32_t *outId);
    // 26 (0x6bf786, ret 4): false when there is no such pool.
    virtual bool RemovePool(int32_t id);

    // 0x6bf695: takes the pools away, or puts them back.
    void ReverseAll();

    State mState;                                   // +0x54
    std::vector<nTSWorld::CurvedPoolRecord> mPools; // +0x58
};
static_assert(sizeof(nTSWorld::CurvedPoolRecord) == 0x14, "CurvedPoolRecord size");
static_assert(offsetof(cTSUserToolUndoableCurvedPool, mState) == 0x54, "mState offset");
static_assert(offsetof(cTSUserToolUndoableCurvedPool, mPools) == 0x58, "mPools offset");
static_assert(sizeof(cTSUserToolUndoableCurvedPool) == 0x64, "cTSUserToolUndoableCurvedPool size");
