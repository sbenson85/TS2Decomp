#pragma once
// The undo record of floor corners raised and lowered. RVAs are 1.18.0.187.
#include "ts/cTSUserToolUndoable.h"
#include "world/cWorldDB.h"

#include <cstddef>
#include <cstdint>
#include <map>

// cTSUserToolUndoableFloorElevation (vtables 0xdebd0c +0, 25 slots, and 0xdebd74 +4; 0x68 bytes). The records of the
// terrain's shape (cTSUserToolUndoableTerrainSculpt) and of water (cTSUserToolUndoableWater) derive from it.
class cTSUserToolUndoableFloorElevation : public cTSUserToolUndoable {
public:
    static constexpr uint32_t kClassId = 0x6c167887;
    static constexpr uint32_t kVTable = 0xdebd0c;
    static constexpr uint32_t kMessageVTable = 0xdebd74;

    using Corner = nTSWorld::WorldCell;
    // 0x6b8385 (ret 8): by level, then x, then y.
    struct CornerLess {
        bool operator()(const Corner &a, const Corner &b) const;
    };
    struct Change {
        Corner mCorner;
        float mBefore;
        float mAfter;
    };
    using Changes = std::map<Corner, Change, CornerLess>;

    cTSUserToolUndoableFloorElevation();           // 0x6b82e6
    ~cTSUserToolUndoableFloorElevation() override; // 0x6b835b (deleting 0x6b83a9)

    static cIGZUnknown *__cdecl Create(); // 0x6b87d1: the COM director's factory: new, uncounted
    static uint32_t __cdecl ClassId();    // 0x6b8803

    uint32_t DoSelf() override;     // 20: 0x6b87c1: only tells the world; the tools have made the changes
    uint32_t UndoSelf() override;   // 21: 0x6b897e
    uint32_t RedoSelf() override;   // 22: 0x6b897e, the same function: each turns the changes round
    uint32_t CommitSelf() override; // 23: 0x6b8999: takes them back and forgets them

    // ---- for the tools ----

    // 0x6b8419 (ret 0x10): the corner gets the elevation, the levels above keep their distance to it as far as they may
    // (`nearStructures`: also next to structures), and the water settles. `cost` is added to the record's.
    void MoveCorner(const nTSWorld::WorldTile *corner, float elevation, bool nearStructures, int32_t cost);
    // 0x6b8480 (ret 0xc): only the corner, and the levels it would come too close to.
    void SetCorner(const nTSWorld::WorldTile *corner, float elevation, int32_t cost);

    // ---- the steps of those ----

    // 0x6b84dc (ret 0x10): MoveCorner without the water.
    void MoveLevels(const nTSWorld::WorldTile *corner, float elevation, bool nearStructures, int32_t cost);
    // 0x6b86fa (ret 0xc): sets the elevation in the world. The first change of a corner is recorded and costs; later ones only
    // replace the new height.
    void ChangeElevation(const nTSWorld::WorldTile *corner, float elevation, int32_t cost);
    // 0x6b8809 (ret 8): the corners above and below that are now closer than a foundation's height are pushed away.
    void PushNeighbours(const nTSWorld::WorldTile *corner, float elevation);
    // 0x6b8ac1 (ret 4): the terrain's water is made level round a corner of the ground; what changed is recorded.
    void SettleWater(const nTSWorld::WorldTile *corner);

    Changes mElevations;       // +0x54
    Changes mWaterHeights;     // +0x5c
    bool mGroundChanged;       // +0x64: a corner of level 0 was set

private:
    void AnnounceElevations();           // inlined in 0x6b87c1 and 0x6b897e
    void ReverseAll();                   // 0x6b8a5d
    void ReverseElevation(Change *change); // 0x6b89b5 (ret 4)
    void ReverseWater(Change *change);   // 0x6b8a02 (ret 4)
};
static_assert(sizeof(cTSUserToolUndoableFloorElevation::Change) == 0x14, "Change size");
static_assert(offsetof(cTSUserToolUndoableFloorElevation, mElevations) == 0x54, "mElevations offset");
static_assert(offsetof(cTSUserToolUndoableFloorElevation, mWaterHeights) == 0x5c, "mWaterHeights offset");
static_assert(offsetof(cTSUserToolUndoableFloorElevation, mGroundChanged) == 0x64, "mGroundChanged offset");
static_assert(sizeof(cTSUserToolUndoableFloorElevation) == 0x68, "cTSUserToolUndoableFloorElevation size");

// Hook entry points.
struct cTSUserToolUndoableFloorElevationAdapters {
    using Self = cTSUserToolUndoableFloorElevation;
    static Self *__fastcall Construct(Self *self, void *);
    static void __fastcall Destruct(Self *self, void *);
    static uint32_t __fastcall DoSelf(Self *self, void *);
};
