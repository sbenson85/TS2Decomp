#pragma once
// The tool that raises, lowers and smooths the terrain. RVAs are 1.18.0.187.
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "ts/cITSProductPatternTerrain.h"
#include "ts/cTSUserToolGroundCursor.h"
#include "ts/cTSUserToolTerrainBrush.h"
#include "ts/cTSUserToolUndoableTerrainSculpt.h"
#include "world/SnapState.h"
#include "world/cWorldDB.h"

#include <cstddef>
#include <cstdint>

class cIGZTimerService;

// cTSUserToolTerrainSculpt (vtables 0xde9690, the brush's 8 slots, and 0xde96b4 at +0x64, the tool's 63; 0x14c bytes). While
// the button is down the brush is stamped at the cursor ten times a second, on one undo record.
class cTSUserToolTerrainSculpt : public cTSUserToolTerrainBrush, public cTSUserToolGroundCursor {
public:
    static constexpr uint32_t kClassId = 0x2b96e8ed;
    static constexpr uint32_t kVTable = 0xde9690;
    static constexpr uint32_t kToolVTable = 0xde96b4;

    enum Mode : uint32_t {
        kNoMode = 0,
        kRaise = 1,
        kLower = 2,
        kSmooth = 3,
    };
    // What the tool window sends to slot 11 (the low word).
    enum Command : uint16_t {
        kCommandNormal = 1,
        kCommandInvert = 3, // raises instead of lowers and the other way round
    };

    cTSUserToolTerrainSculpt();                    // 0x68ee18
    ~cTSUserToolTerrainSculpt() noexcept override; // 0x68ef01 (deleting 0x68effa)

    static cIGZUnknown *__cdecl Create(); // 0x68f1e1: the COM director's factory: new, uncounted

    // ---- cTSUserToolTerrainBrush: true when the corner was moved, or for Smooth, looked at ----
    bool RaiseVertex(int32_t x, int32_t y, Brush *brush) override;  // 1: 0x68f74e
    bool LowerVertex(int32_t x, int32_t y, Brush *brush) override;  // 2: 0x68f3fa
    bool SmoothVertex(int32_t x, int32_t y, Brush *brush) override; // 3: 0x68fb0a
    void SetPosition(const Point *point) override;                  // 7: 0x68f3a4

    // ---- cITSUserTool ----
    bool UnidentifiedSlot3(uint32_t message) override;  // 3: 0x68f15f: a message (cIGZMessage2 *): the brush's size
    bool Init(uint32_t argument) override;              // 4: 0x68f227: a cIGZVariant * that names the mode
    bool Shutdown() override;                           // 5: 0x68fa7e
    void UnidentifiedSlot11(uint32_t command) override; // 11: 0x68fd17
    void UnidentifiedSlot13() override;                 // 13: 0x68f6ce: on every tick
    uint32_t UnidentifiedSlot15() override;             // 15: 0x68f221: the class id

    // ---- cTSUserToolOneButton, cTSUserToolGroundBased ----
    void OnDeactivateTool() override;                       // 49: 0x68f14f
    void UnidentifiedSlot55(GroundCursorPos *pos) override; // 55: 0x68f6e4: the cursor moves
    void UnidentifiedSlot56(GroundCursorPos *pos) override; // 56: 0x68f4cf: the button goes down
    void UnidentifiedSlot57(void *pos) override;            // 57: 0x68f65b: and up
    void UnidentifiedSlot58(GroundCursorPos *pos) override; // 58: 0x68f604: the cursor moves with the button down

    static constexpr uint32_t kBrushSizes = 3;

    bool mInitialized;                                          // +0xcc
    bool mSculpting;                                            // +0xcd
    uint32_t mNextTime;                                         // +0xd0: of the next stamp, in the timer's milliseconds
    nTSWorld::TerrainRect mInnerCorners;                        // +0xd4: the lot's corners without its border
    float mLevelHeight;                                         // +0xe4: heights are multiples of it
    uint32_t mBrushSize;                                        // +0xe8: 0 to 2
    bool mCanSculpt;                                            // +0xec: false once the family cannot pay
    bool mShowsError;                                           // +0xed: the cursor does
    uint32_t mInverted;                                         // +0xf0: 0 or 1
    uint32_t mBaseMode;                                         // +0xf4: a Mode, as if it were not inverted
    uint32_t mMode;                                             // +0xf8: a Mode
    cRZAutoRefCount<cITSProductTerrainSculptBrush> mProduct;    // +0xfc: the mode's
    cRZAutoRefCount<nTSWorld::cIWorldDB> mWorld;                // +0x100
    cRZAutoRefCount<nTSWorld::cIWorldTerrain> mTerrain;         // +0x104
    cRZAutoRefCount<nTSSG::cITerrain> mSceneTerrain;            // +0x108: only held
    cRZAutoRefCount<nTSSG::cIFloorManager> mFloorManager;       // +0x10c: only held
    cRZAutoRefCount<cTSUserToolUndoableTerrainSculpt> mRecord;  // +0x110: while the button is down
    cRZAutoRefCount<cIGZTimerService> mTimer;                   // +0x114
    MessageIdSet mMessageIds;                                   // +0x118
    GroundCursorPos mLastPos;                                   // +0x120
    ObjectPlacement::SnapState mErrors;                         // +0x12c: why the last stamp could not

    // 0x68f3c9 (ret 8); the water tool, which keeps such a rectangle at the same place, uses it too.
    bool IsInnerCorner(int32_t x, int32_t y) const;

private:
    // A tool starts with the slots of a message target.
    cIGZMessageTarget2 *MessageTarget()
    {
        return reinterpret_cast<cIGZMessageTarget2 *>(static_cast<cITSUserTool *>(this));
    }
    void Sculpt(const GroundCursorPos *pos);           // 0x68f01c (ret 4): one stamp, when it is time
    void PostTouched();                                // 0x68fe30: tells the world what the stamp moved
    void SetBrushSize(uint32_t size);                  // 0x68f853 (ret 4)
    void SetMode(uint32_t mode);                       // 0x68f8bf (ret 4)
    void SetInverted(uint32_t inverted);               // 0x68f9a6 (ret 4)
    void FindMode(const char *name);                   // 0x68f9df (ret 4): the base mode; an unknown name raises
    VertexAction ActionForMode() const;                // 0x68f81f (ret 4: a hidden result pointer)
    void ShowError(bool show);                         // 0x68fa64 (ret 4): on the cursor
    void UpdateCursorEffect();                         // 0x68fd38
};
static_assert(offsetof(cTSUserToolTerrainSculpt, mInitialized) == 0xcc, "mInitialized offset");
static_assert(offsetof(cTSUserToolTerrainSculpt, mInnerCorners) == 0xd4, "mInnerCorners offset");
static_assert(offsetof(cTSUserToolTerrainSculpt, mCanSculpt) == 0xec, "mCanSculpt offset");
static_assert(offsetof(cTSUserToolTerrainSculpt, mProduct) == 0xfc, "mProduct offset");
static_assert(offsetof(cTSUserToolTerrainSculpt, mRecord) == 0x110, "mRecord offset");
static_assert(offsetof(cTSUserToolTerrainSculpt, mMessageIds) == 0x118, "mMessageIds offset");
static_assert(offsetof(cTSUserToolTerrainSculpt, mLastPos) == 0x120, "mLastPos offset");
static_assert(offsetof(cTSUserToolTerrainSculpt, mErrors) == 0x12c, "mErrors offset");
static_assert(sizeof(cTSUserToolTerrainSculpt) == 0x14c, "cTSUserToolTerrainSculpt size");
