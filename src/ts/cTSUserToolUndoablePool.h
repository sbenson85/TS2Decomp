#pragma once
// The undo record of the rectangular pools. RVAs are 1.18.0.187.
#include "ts/cTSUserToolUndoable.h"
#include "ts/UserTools.h" // GroundCursorPos

#include <cstddef>
#include <cstdint>
#include <vector>

// cTSUserToolUndoablePool (vtables 0xdec404 +0, 27 slots, and 0xdec474 +4; 0x64 bytes): pools added to the lot, or removed
// from it.
class cTSUserToolUndoablePool : public cTSUserToolUndoable {
public:
    static constexpr uint32_t kClassId = 0x2c912ae1;
    static constexpr uint32_t kVTable = 0xdec404;
    static constexpr uint32_t kMessageVTable = 0xdec474;

    // Where the record's pools are now.
    enum State : uint32_t {
        kNoChange = 0,
        kOnLot = 1,
        kOffLot = 2,
    };
    // What cIWorldPool::AddPool needs to make the pool again.
    struct Pool {
        // 0x6bf211 (ret 0x18)
        Pool(int32_t id, const GroundCursorPos &low, const GroundCursorPos &high, int32_t unidentified18,
             float unidentified1c, float unidentified20);

        int32_t mId;             // +0x00
        GroundCursorPos mLow;    // +0x04
        GroundCursorPos mHigh;   // +0x10
        int32_t mUnidentified18; // +0x1c: these three are nTSWorld::PoolRecord's of the same names
        float mUnidentified1c;   // +0x20
        float mUnidentified20;   // +0x24
    };

    cTSUserToolUndoablePool();           // 0x6bf265
    ~cTSUserToolUndoablePool() override; // 0x6bf292 (deleting 0x6bf2b2)

    static cIGZUnknown *__cdecl Create(); // 0x6bf2d1: the COM director's factory: new, uncounted

    uint32_t UndoSelf() override;   // 21: 0x6bf309
    uint32_t RedoSelf() override;   // 22: 0x6bf309, the same function: each turns the changes round
    uint32_t CommitSelf() override; // 23: 0x6bf311: turns them round and forgets them

    // ---- for the tools ----

    // 25 (0x6bf3db, ret 0x18): a pool between the corners. *outId is its id, -1 (and false) when there can be none.
    virtual bool AddPool(const GroundCursorPos *low, const GroundCursorPos *high, int32_t unidentified18,
                         float unidentified1c, float unidentified20, int32_t *outId);
    // 26 (0x6bf46a, ret 4): false when there is no such pool.
    virtual bool RemovePool(int32_t id);

    // 0x6bf32c: takes the pools away, or puts them back.
    void ReverseAll();

    State mState;             // +0x54
    std::vector<Pool> mPools; // +0x58
};
static_assert(sizeof(cTSUserToolUndoablePool::Pool) == 0x28, "Pool size");
static_assert(offsetof(cTSUserToolUndoablePool, mState) == 0x54, "mState offset");
static_assert(offsetof(cTSUserToolUndoablePool, mPools) == 0x58, "mPools offset");
static_assert(sizeof(cTSUserToolUndoablePool) == 0x64, "cTSUserToolUndoablePool size");
