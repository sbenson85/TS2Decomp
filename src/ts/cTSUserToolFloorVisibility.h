#pragma once
// The tool that shows and hides floors tile by tile. RVAs are 1.18.0.187.
#include "gz/cRZAutoRefCount.h"
#include "ts/UserTools.h"
#include "ts/cTSUserToolUndoableFloorVisibility.h"
#include "world/cWorldDB.h"

#include <cstddef>
#include <cstdint>

// cTSUserToolFloorVisibility (vtable 0xdea274, 64 slots; 0x78 bytes). The tile under the cursor changes at once, as a
// preview: the next tile takes it back (the record's Commit), and letting go of the button hands the record to the undo
// manager instead and starts a new one.
class cTSUserToolFloorVisibility : public cTSUserToolGroundBased {
public:
    static constexpr uint32_t kClassId = 0xeb33a662;
    static constexpr uint32_t kVTable = 0xdea274;

    enum Mode : int32_t {
        kShowFloor = 0,
        kHideFloor = 1,
    };
    // What the tool window sends to slot 11 (the low word).
    // UNKNOWN: how the second pair differs from the first; 0x699ccc treats them alike.
    enum Command : uint16_t {
        kCommandShow = 1,
        kCommandHide = 2,
        kCommandUnidentifiedShow = 3,
        kCommandUnidentifiedHide = 4,
    };

    cTSUserToolFloorVisibility();                    // 0x699a55
    ~cTSUserToolFloorVisibility() noexcept override; // 0x699a91 (deleting 0x699ad9)

    static cIGZUnknown *__cdecl Create(); // 0x699b49: the COM director's factory: new, uncounted

    // ---- cITSUserTool ----
    bool Init(uint32_t a1) override;                    // 4: 0x699b81
    bool Shutdown() override;                           // 5: folded 0x685938
    void UnidentifiedSlot11(uint32_t command) override; // 11: 0x699ccc
    void UnidentifiedSlot12() override {}               // 12: 0x699d0d (it calls an empty function with a record)
    uint32_t UnidentifiedSlot15() override;             // 15: 0x699b7b: the class id

    // ---- cTSUserToolOneButton, cTSUserToolGroundBased ----
    void OnDeactivateTool() override;                       // 49: 0x699b33
    void UnidentifiedSlot55(GroundCursorPos *pos) override; // 55: 0x699c1b: the cursor moves
    void UnidentifiedSlot56(GroundCursorPos *pos) override; // 56: 0x699bc1: the button goes down
    void UnidentifiedSlot57(void *pos) override;            // 57: 0x699c65: and up
    void UnidentifiedSlot58(GroundCursorPos *pos) override; // 58: 0x699c13: the cursor moves with the button down

    // 63 (0x699cf5): takes the last preview back and shows that of the tile under the cursor.
    virtual void PreviewTile();

    // 0x699af8 (ret 4): shows or hides the tile's floor, on the record.
    void ApplyToTile(const nTSWorld::WorldCell *tile);

    cRZAutoRefCount<cTSUserToolUndoableFloorVisibility> mRecord; // +0x64
    Mode mMode;                                                  // +0x68
    nTSWorld::WorldCell mTile;                                   // +0x6c: under the cursor
};
static_assert(offsetof(cTSUserToolFloorVisibility, mRecord) == 0x64, "mRecord offset");
static_assert(offsetof(cTSUserToolFloorVisibility, mMode) == 0x68, "mMode offset");
static_assert(offsetof(cTSUserToolFloorVisibility, mTile) == 0x6c, "mTile offset");
static_assert(sizeof(cTSUserToolFloorVisibility) == 0x78, "cTSUserToolFloorVisibility size");
