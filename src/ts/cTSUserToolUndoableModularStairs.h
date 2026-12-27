#pragma once
// The object tool's undo record of a flight of modular stairs: objects that stand, move and are sold together. RVAs are
// 1.18.0.187.
#include "gz/cRZAutoRefCount.h"
#include "ts/cTSUserToolUndoable.h"
#include "ts/cTSUserToolUndoableObject.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ifaces {
class cTSObject;
}

// cTSUserToolUndoableModularStairs (vtables 0xdec23c +0, 29 slots, and 0xdec2b4 +4; 0x70 bytes). Every object has a
// cTSUserToolUndoableObject of its own, a child of this record that is done and undone before it; this one ties them
// together: the steps know their neighbours, all of them are one group of the object table, and Sims' routes go round them.
class cTSUserToolUndoableModularStairs : public cTSUserToolUndoable {
public:
    static constexpr uint32_t kClassId = 0x4c0fe406;
    static constexpr uint32_t kVTable = 0xdec23c;
    static constexpr uint32_t kMessageVTable = 0xdec2b4;
    static constexpr uint32_t kNoGroup = 0xffffffff;

    using ObjectRecords = std::vector<cRZAutoRefCount<cTSUserToolUndoableObject>>;

    enum Mode : uint32_t {
        kModeNone = 0,
        kModeStanding = 1, // the stairs are on the lot
        kModeTaken = 2,    // they were taken off it
    };

    cTSUserToolUndoableModularStairs();                    // 0x6bd4a0
    ~cTSUserToolUndoableModularStairs() noexcept override; // 0x6bd4d6 (deleting 0x6bd4fe)

    static cTSUserToolUndoableModularStairs *__cdecl Create(); // 0x6bd7b4: the COM director's factory: new, uncounted
    static uint32_t __cdecl ClassId();                         // 0x6bd7e6

    // ---- cITSUserToolUndoable ----
    uint32_t DoSelf() override;     // 20: 0x6bd6a4
    uint32_t UndoSelf() override;   // 21: 0x6bd9da
    uint32_t RedoSelf() override;   // 22: 0x6bd9da, the same function: each turns what was done round
    uint32_t CommitSelf() override; // 23: 0x6bdbb4

    // ---- for the tools ----

    // 25 (0x6bd51d, ret 0x20): one more new object, placed at once: a step (`isStep`) or something that goes with the
    // stairs. `attributeD` is set only when `hasAttributeD`. False when the object may not stand there.
    // Attribute 0xd is the wall placement flags: the walls the object needs beside it, or may have. The stair tool
    // (0x79144e) hands it over.
    virtual bool AddObject(uint32_t guid, const GroundCursorPos *position, int32_t *facing, float height, int32_t cost,
                           bool isStep, bool hasAttributeD, uint32_t attributeD);
    // 26 (0x6bd9e2): takes the stairs that are the object table's group off the lot, in place of what the record held.
    virtual void TakeGroup(uint32_t groupIndex);
    // 27 (0x6bd971): one of the steps; null past the last.
    virtual ifaces::cTSObject *GetObjectAt(uint32_t index);
    // 28 (folded 0x6bd993): how many steps there are.
    virtual uint32_t GetObjectCount() { return static_cast<uint32_t>(mStepRecords.size()); }

    // ---- the steps of those ----

    // 0x6bd7ec: tells each step the ids of the one before and the one after it, the way elevators are told.
    void LinkNeighbours();
    // 0x6bd6c4: makes all the objects one new group of the object table.
    void GroupObjects();
    // 0x6bdbf8: has routes go round the steps.
    void UpdateRoutingObstacles();
    // 0x6bdbcf: between standing and taken.
    void Reverse();

    uint32_t mMode;              // +0x54 (Mode)
    ObjectRecords mStepRecords;  // +0x58
    ObjectRecords mOtherRecords; // +0x64
};
static_assert(offsetof(cTSUserToolUndoableModularStairs, mMode) == 0x54, "mMode offset");
static_assert(offsetof(cTSUserToolUndoableModularStairs, mStepRecords) == 0x58, "mStepRecords offset");
static_assert(offsetof(cTSUserToolUndoableModularStairs, mOtherRecords) == 0x64, "mOtherRecords offset");
static_assert(sizeof(cTSUserToolUndoableModularStairs) == 0x70, "cTSUserToolUndoableModularStairs size");

namespace stairsundo {

// 0x6bd99d (__cdecl): what the stairs piece's own tree (event 0x30) answers for its railings: 1 none, 2 and 3 one, 4 two.
// 1 without an object or an answer.
int16_t __cdecl RailingsOf(ifaces::cTSObject *piece);

} // namespace stairsundo

// Hook entry points.
struct cTSUserToolUndoableModularStairsAdapters {
    using Self = cTSUserToolUndoableModularStairs;
    static Self *__fastcall Construct(Self *self, void *);
    static void __fastcall Destruct(Self *self, void *);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static uint32_t __fastcall DoSelf(Self *self, void *);
    static uint32_t __fastcall UndoSelf(Self *self, void *);
    static uint32_t __fastcall CommitSelf(Self *self, void *);
    static bool __fastcall AddObject(Self *self, void *, uint32_t guid, const GroundCursorPos *position, int32_t *facing,
                                     float height, int32_t cost, bool isStep, bool hasAttributeD, uint32_t attributeD);
    static void __fastcall TakeGroup(Self *self, void *, uint32_t groupIndex);
    static ifaces::cTSObject *__fastcall GetObjectAt(Self *self, void *, uint32_t index);
};
