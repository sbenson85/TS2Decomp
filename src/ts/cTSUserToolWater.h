#pragma once
// The tool that digs ponds: the ground under its brush goes down and fills with water. RVAs are 1.18.0.187.
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "ts/cTSUserToolGroundCursor.h"
#include "ts/cTSUserToolTerrainBrush.h"
#include "ts/cTSUserToolUndoableWater.h"
#include "world/SnapState.h"
#include "world/cWorldDB.h"

#include <cstddef>
#include <cstdint>

class cIGZTimerService;

// cTSUserToolWater (vtables 0xde99fc, the brush's 8 slots, and 0xde9a20 at +0x64, the tool's 63; 0x13c bytes). While the
// button is down the brush is stamped at the cursor ten times a second, on one undo record. The sculpt tool's
// (cTSUserToolTerrainSculpt) near twin.
class cTSUserToolWater : public cTSUserToolTerrainBrush, public cTSUserToolGroundCursor {
public:
    static constexpr uint32_t kClassId = 0x8b71a04c;
    static constexpr uint32_t kVTable = 0xde99fc;
    static constexpr uint32_t kToolVTable = 0xde9a20;

    cTSUserToolWater();                    // 0x690f31
    ~cTSUserToolWater() noexcept override; // 0x690ff8 (deleting 0x6910dc)

    static cIGZUnknown *__cdecl Create(); // 0x691286: the COM director's factory: new, uncounted
    // 0x6917fe: every water tool's brush mask, with the first of them (ReleaseWaterStatics lets it go). Always true.
    static bool __cdecl LoadStatics();

    // ---- cTSUserToolTerrainBrush ----
    bool DigVertex(int32_t x, int32_t y, Brush *brush) override; // 4: 0x6918dc: true when the corner was moved
    void SetPosition(const Point *point) override;               // 7: 0x69148b

    // ---- cITSUserTool ----
    bool UnidentifiedSlot3(uint32_t message) override; // 3: 0x691204: a message (cIGZMessage2 *): the brush's size
    bool Init(uint32_t argument) override;             // 4: 0x69132c
    bool Shutdown() override;                          // 5: 0x69175d
    void UnidentifiedSlot13() override;                // 13: 0x691699: on every tick
    uint32_t UnidentifiedSlot15() override;            // 15: 0x6912c6: the class id

    // ---- cTSUserToolOneButton, cTSUserToolGroundBased ----
    void OnDeactivateTool() override;                       // 49: folded 0x68f14f, with the sculpt tool's
    void UnidentifiedSlot55(GroundCursorPos *pos) override; // 55: 0x691627: the cursor moves
    void UnidentifiedSlot56(GroundCursorPos *pos) override; // 56: 0x6914d4: the button goes down
    void UnidentifiedSlot57(void *pos) override;            // 57: 0x69162f: and up
    void UnidentifiedSlot58(GroundCursorPos *pos) override; // 58: 0x6915d0: the cursor moves with the button down

    static constexpr uint32_t kBrushSizes = 3;

    bool mInitialized;                                    // +0xcc
    bool mDigging;                                        // +0xcd
    uint32_t mNextTime;                                   // +0xd0: of the next stamp, in the timer's milliseconds
    nTSWorld::TerrainRect mInnerCorners;                  // +0xd4: the lot's corners without its border
    float mLevelHeight;                                   // +0xe4: heights are multiples of it
    uint32_t mBrushSize;                                  // +0xe8: 0 to 2
    bool mCanDig;                                         // +0xec: false once the family cannot pay
    bool mShowsError;                                     // +0xed: the cursor does
    GroundCursorPos mLastPos;                             // +0xf0
    cRZAutoRefCount<nTSWorld::cIWorldDB> mWorld;          // +0xfc
    cRZAutoRefCount<nTSWorld::cIWorldTerrain> mTerrain;   // +0x100: only held
    cRZAutoRefCount<nTSSG::cITerrain> mSceneTerrain;      // +0x104: only held
    cRZAutoRefCount<nTSSG::cIFloorManager> mFloorManager; // +0x108: only held
    cRZAutoRefCount<cTSUserToolUndoableWater> mRecord;    // +0x10c: while the button is down
    cRZAutoRefCount<cIGZTimerService> mTimer;             // +0x110
    MessageIdSet mMessageIds;                             // +0x114
    ObjectPlacement::SnapState mErrors;                   // +0x11c: why the last stamp could not

private:
    // A tool starts with the slots of a message target.
    cIGZMessageTarget2 *MessageTarget()
    {
        return reinterpret_cast<cIGZMessageTarget2 *>(static_cast<cITSUserTool *>(this));
    }
    // Folded 0x68f3c9 (ret 8), with the sculpt tool's, which keeps its rectangle at the same place.
    bool IsInnerCorner(int32_t x, int32_t y) const;
    void Dig(const GroundCursorPos *pos);               // 0x6910fe (ret 4): one stamp, while the button is down
    float RoundDownToLevel(float height) const;         // 0x6912cc (ret 4)
    void MoveCursorEffect(const GroundCursorPos *pos);  // 0x6916af (ret 4): to the nearest corner
    void SetBrushSize(uint32_t size);                   // 0x6916d7 (ret 4)
    void ShowError(bool show);                          // 0x691743 (ret 4): on the cursor
    void UpdateCursorEffect();                          // 0x691844
};
static_assert(offsetof(cTSUserToolWater, mInitialized) == 0xcc, "mInitialized offset");
static_assert(offsetof(cTSUserToolWater, mInnerCorners) == 0xd4, "mInnerCorners offset");
static_assert(offsetof(cTSUserToolWater, mCanDig) == 0xec, "mCanDig offset");
static_assert(offsetof(cTSUserToolWater, mLastPos) == 0xf0, "mLastPos offset");
static_assert(offsetof(cTSUserToolWater, mWorld) == 0xfc, "mWorld offset");
static_assert(offsetof(cTSUserToolWater, mRecord) == 0x10c, "mRecord offset");
static_assert(offsetof(cTSUserToolWater, mMessageIds) == 0x114, "mMessageIds offset");
static_assert(offsetof(cTSUserToolWater, mErrors) == 0x11c, "mErrors offset");
static_assert(sizeof(cTSUserToolWater) == 0x13c, "cTSUserToolWater size");
