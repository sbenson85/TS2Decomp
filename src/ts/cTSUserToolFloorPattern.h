#pragma once
// The tool that lays floor patterns and takes them away. RVAs are 1.18.0.187.
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "ts/UserTools.h"
#include "ts/cTSUserToolUndoableFloorPattern.h"
#include "world/SnapState.h"
#include "world/cWorldDB.h"

#include <cstddef>
#include <cstdint>

// The sound of a floor being laid (.data: the key of "ui_build_flooring_plop").
TS2_OWNED_STATIC(uint32_t, 10de600);

// cTSUserToolFloorPattern (vtable 0xde8da8, 64 slots; 0xc0 bytes). What the mouse covers is shown at once by a record that
// only previews: every move takes the last preview back (the record's Commit) and shows the next. Letting go of the
// button hands the record to the undo manager, with the ground levelled under it, and starts a new one.
class cTSUserToolFloorPattern : public cTSUserToolGroundBased {
public:
    static constexpr uint32_t kClassId = 0x897ccf8f;
    static constexpr uint32_t kVTable = 0xde8da8;

    enum Mode : int32_t {
        kLayRectangle = 0,
        kTakeRectangle = 1,
        kFillRoom = 2,
        kClearRoom = 3,
    };
    // What the tool window sends to slot 11 (the low word).
    enum Command : uint16_t {
        kCommandLayRectangle = 1,
        kCommandTakeRectangle = 2,
        kCommandFillRoom = 3,
        kCommandClearRoom = 4,
    };

    cTSUserToolFloorPattern();                    // 0x684d32
    ~cTSUserToolFloorPattern() noexcept override; // 0x684dc5 (deleting 0x684e0c)

    static cIGZUnknown *__cdecl Create(); // 0x684f0a: the COM director's factory: new, uncounted

    // ---- cITSUserTool ----
    bool Init(uint32_t a1) override;                               // 4: 0x684f45: a variant with the pattern's name
    bool Shutdown() override;                                      // 5: folded 0x685938
    uint32_t UnidentifiedSlot10(uint32_t a1, uint32_t a2) override; // 10: 0x684fbe: a message: turn, or quarter tiles
    void UnidentifiedSlot11(uint32_t command) override;            // 11: 0x685954
    void UnidentifiedSlot12() override;                            // 12: 0x685eaa: the world changed under the preview
    uint32_t UnidentifiedSlot15() override;                        // 15: 0x684f3f: the class id

    // ---- cTSUserToolOneButton, cTSUserToolBuyBuild, cTSUserToolGroundBased ----
    void OnButtonEvent(uint32_t eventType, const int32_t *pos) override; // 42: 0x68546e: floors and ceilings are picked
    void OnDeactivateTool() override;                                    // 49: 0x684e4c
    void UnidentifiedSlot50() override;                                  // 50: 0x684e2e
    void UnidentifiedSlot55(GroundCursorPos *pos) override;              // 55: 0x685644: the cursor moves
    void UnidentifiedSlot56(GroundCursorPos *pos) override;              // 56: 0x685551: the button goes down
    void UnidentifiedSlot57(void *pos) override;                         // 57: 0x6856b0: and up
    void UnidentifiedSlot58(GroundCursorPos *pos) override;              // 58: 0x6855c6: the cursor moves with it down

    // 63 (0x685baf): takes the last preview back and shows that of the tiles from the start to the cursor, or of the
    // cursor's room, with its size and its cost.
    virtual void Preview();

private:
    void RenewRecord(); // the original inlines it: a new record, for previews
    void RefreshPreview(); // the original inlines it: the preview from the current tile again
    nTSWorld::WorldTile TileAt(const GroundCursorPos *position);
    void LayRectangle(const nTSWorld::WorldName *pattern);
    void LevelGround();

public:
    cRZAutoRefCount<cTSUserToolUndoableFloorPattern> mRecord; // +0x64
    nTSWorld::WorldName mPattern;                             // +0x68
    nTSWorld::WorldTile mStart;                               // +0x6c: where the button went down
    nTSWorld::WorldTile mCurrent;                             // +0x7c: under the cursor
    Mode mMode;                                               // +0x8c
    Mode mChosenMode;                                         // +0x90: taken over when the button is up
    bool mPushing;                                            // +0x94: the record is just being handed over
    ObjectPlacement::SnapState mFaults;                       // +0x98
    bool mCanLay;                                             // +0xb8
    bool mTooExpensive;                                       // +0xb9
    bool mOnCeiling;                                          // +0xba
    int32_t mCeilingLevel;                                    // +0xbc
};
static_assert(offsetof(cTSUserToolFloorPattern, mRecord) == 0x64, "mRecord offset");
static_assert(offsetof(cTSUserToolFloorPattern, mPattern) == 0x68, "mPattern offset");
static_assert(offsetof(cTSUserToolFloorPattern, mStart) == 0x6c, "mStart offset");
static_assert(offsetof(cTSUserToolFloorPattern, mCurrent) == 0x7c, "mCurrent offset");
static_assert(offsetof(cTSUserToolFloorPattern, mMode) == 0x8c, "mMode offset");
static_assert(offsetof(cTSUserToolFloorPattern, mChosenMode) == 0x90, "mChosenMode offset");
static_assert(offsetof(cTSUserToolFloorPattern, mPushing) == 0x94, "mPushing offset");
static_assert(offsetof(cTSUserToolFloorPattern, mFaults) == 0x98, "mFaults offset");
static_assert(offsetof(cTSUserToolFloorPattern, mCanLay) == 0xb8, "mCanLay offset");
static_assert(offsetof(cTSUserToolFloorPattern, mCeilingLevel) == 0xbc, "mCeilingLevel offset");
static_assert(sizeof(cTSUserToolFloorPattern) == 0xc0, "cTSUserToolFloorPattern size");
