#pragma once
// The tool that builds walls, fences and rooms of them, and takes them down. RVAs are 1.18.0.187.
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ts/cTSUserToolGroundCursor.h"
#include "ts/cTSUserToolUndoableAwning.h"
#include "ts/cTSUserToolUndoableFloorElevation.h"
#include "ts/cTSUserToolUndoableWall.h"
#include "world/WallPlacement.h"

#include <cstddef>
#include <cstdint>

// The tool's sounds (.bss; the static initialisers hash their names).
TS2_OWNED_STATIC(uint32_t, 10de638); // ui_build_walldelete_mdown
TS2_OWNED_STATIC(uint32_t, 10de63c); // ui_build_walldelete_section
TS2_OWNED_STATIC(uint32_t, 10de640); // ui_build_wall_mdown
TS2_OWNED_STATIC(uint32_t, 10de644); // ui_build_wall_mup
TS2_OWNED_STATIC(uint32_t, 10de648); // ui_build_wall_section

// cTSUserToolWall (vtable 0xde9cb8, 63 slots; 0x128 bytes). While the button is down the walls from where it went down to
// the cursor stand in the world, by three records: every move takes them back (the records' Commit) and builds them
// anew. Letting go of the button hands the walls' record to the undo manager, with the ground's and the awnings' as its
// children, and starts new ones.
class cTSUserToolWall : public cTSUserToolGroundCursor {
public:
    static constexpr uint32_t kClassId = 0xa9e3b32b;
    static constexpr uint32_t kVTable = 0xde9cb8;

    enum Mode : int32_t {
        kRun = 0,
        kDemolish = 1,
        kRoom = 2,
        kDiagonalRoom = 3,
        kOctagon = 4,
    };
    // What the tool window sends to slot 11 (the low word).
    enum Command : uint16_t {
        kCommandBuild = 1,
        kCommandDemolish = 2,
        kCommandRoom = 3,
        kCommandUnidentifiedDemolish = 4, // UNKNOWN: how it differs from kCommandDemolish; 0x692b00 treats them alike
        kCommandDiagonalRoom = 5,
        kCommandOctagon = 6,
    };

    cTSUserToolWall();                    // 0x691995
    ~cTSUserToolWall() noexcept override; // 0x691a53 (deleting 0x691b00)

    static cIGZUnknown *__cdecl Create(); // 0x691f0a: the COM director's factory: new, uncounted

    // ---- cITSUserTool ----
    bool Init(uint32_t a1) override;                                // 4: 0x691f45: a variant with the wall part's id
    bool Shutdown() override;                                       // 5: 0x692aae
    uint32_t UnidentifiedSlot10(uint32_t a1, uint32_t a2) override; // 10: 0x692097: a message: a shape, or the octagon's
    void UnidentifiedSlot11(uint32_t command) override;             // 11: 0x692b00
    uint32_t UnidentifiedSlot15() override;                         // 15: 0x691f3f: the class id

    // ---- cTSUserToolOneButton, cTSUserToolBuyBuild, cTSUserToolGroundBased ----
    void OnDeactivateTool() override;                       // 49: 0x691e3c
    void UnidentifiedSlot50() override;                     // 50: 0x691b22
    void UnidentifiedSlot55(GroundCursorPos *pos) override; // 55: 0x6925e0: the cursor moves
    void UnidentifiedSlot56(GroundCursorPos *pos) override; // 56: 0x6921e6: the button goes down
    void UnidentifiedSlot57(void *pos) override;            // 57: 0x6926ae: and up
    void UnidentifiedSlot58(GroundCursorPos *pos) override; // 58: 0x69232c: the cursor moves with it down

    // ---- its steps ----

    // 0x691b64 (ret 8): builds or takes down what lies between the start and the position, and shows its size, its cost and
    // its worst fault. `lastMode`: as the last time, whatever the mode is now.
    void Preview(const nTSWorld::LayerVertex *position, bool lastMode);
    // 0x69298e (ret 4): the cursor's effects for this kind of wall.
    void ChooseEffects(uint32_t wallId);
    // 0x692967 (ret 4; does not use its this)
    static wallplacement::WallShape ShapeOf(Mode mode);
    // 0x691e77 (__cdecl): a wall of kind 1 or 3 ends at the vertex.
    static bool __cdecl HasFenceAt(const nTSWorld::LayerVertex *vertex);

private:
    // The original inlines these.
    void CommitRecords(); // takes back what the last preview built
    void ClearPreview();  // that, and what was shown for it
    void PushRecords();
    void OctagonCorners(nTSWorld::LayerVertex *from, nTSWorld::LayerVertex *to) const;
    const char *EffectFor(Mode mode, bool active); // the cursor's; `active`: with the button down

public:
    cRZAutoRefCount<cTSUserToolUndoableWall> mWalls;            // +0x68
    cRZAutoRefCount<cTSUserToolUndoableFloorElevation> mGround; // +0x6c
    cRZAutoRefCount<cTSUserToolUndoableAwning> mAwnings;        // +0x70
    uint32_t mWallId;                                           // +0x74
    Mode mMode;                                                 // +0x78
    Mode mBuildMode;                                            // +0x7c: the mode when it is not kDemolish
    Mode mLastMode;                                             // +0x80: of the last preview
    nTSWorld::LayerVertex mStart;                               // +0x84: where the button went down, on a corner
    cRZString mCreateEffect;                                    // +0x90
    cRZString mDemolishEffect;                                  // +0xb0
    cRZString mCreateActiveEffect;                              // +0xd0: with the button down
    cRZString mDemolishActiveEffect;                            // +0xf0
    nTSWorld::LayerVertex mLast;                                // +0x110: where the last preview went to
    bool mCanBuild;                                             // +0x11c
    bool mTooExpensive;                                         // +0x11d
    int32_t mOctagonSize;                                       // +0x120
    int32_t mOctagonFacing;                                     // +0x124: in eighths of a turn
};
static_assert(offsetof(cTSUserToolWall, mWalls) == 0x68, "mWalls offset");
static_assert(offsetof(cTSUserToolWall, mGround) == 0x6c, "mGround offset");
static_assert(offsetof(cTSUserToolWall, mAwnings) == 0x70, "mAwnings offset");
static_assert(offsetof(cTSUserToolWall, mWallId) == 0x74, "mWallId offset");
static_assert(offsetof(cTSUserToolWall, mStart) == 0x84, "mStart offset");
static_assert(offsetof(cTSUserToolWall, mCreateEffect) == 0x90, "mCreateEffect offset");
static_assert(offsetof(cTSUserToolWall, mDemolishActiveEffect) == 0xf0, "mDemolishActiveEffect offset");
static_assert(offsetof(cTSUserToolWall, mLast) == 0x110, "mLast offset");
static_assert(offsetof(cTSUserToolWall, mCanBuild) == 0x11c, "mCanBuild offset");
static_assert(offsetof(cTSUserToolWall, mOctagonSize) == 0x120, "mOctagonSize offset");
static_assert(sizeof(cTSUserToolWall) == 0x128, "cTSUserToolWall size");
