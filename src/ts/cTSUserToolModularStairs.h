#pragma once
// The tool that puts up flights of modular stairs and takes them down. RVAs are 1.18.0.187.
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZCallbackTimer.h"
#include "sg/SGNodeInterfaces.h"
#include "ts/cTSUserToolGroundCursor.h"
#include "ts/cTSUserToolUndoableFloorElevation.h"
#include "ts/cTSUserToolUndoableModularStairs.h"
#include "world/SnapState.h"
#include "world/WorldTileMath.h"
#include "world/cWorldDB.h"

#include <cstddef>
#include <cstdint>

// The keys of the sounds (.bss; the image's static initialisers hash the names into them).
TS2_OWNED_STATIC(uint32_t, 10de618); // ui_build_stair_green
TS2_OWNED_STATIC(uint32_t, 10de61c); // ui_build_stair_plop

// The names of the icons' models and of the demolishing cursor's effects (.data).
TS2_OWNED_STATIC(const char *, 1028d68);
TS2_OWNED_STATIC(const char *, 1028d6c);
TS2_OWNED_STATIC(const char *, 1028d70);
TS2_OWNED_STATIC(const char *, 1028d74);
TS2_OWNED_STATIC(const char *, 1028d78);
TS2_OWNED_STATIC(const char *, 1028d7c);
TS2_OWNED_STATIC(const char *, 1028d80);

// What the icons are turned about: straight up (.data).
TS2_OWNED_STATIC(float, 1028898);
TS2_OWNED_STATIC(float, 102889c);
TS2_OWNED_STATIC(float, 10288a0);

// cTSUserToolModularStairs (vtable 0xdea414, 63 slots; 0x128 bytes). While the cursor rests somewhere the tool shows, after a
// quarter of a second, where a flight from there would end. Pressing the button puts the flight up, dragging shows it going
// to where the cursor is instead, and letting go keeps it. In the other mode a click takes away the flight that was hit.
class cTSUserToolModularStairs : public cTSUserToolGroundCursor {
public:
    static constexpr uint32_t kClassId = 0xcb33f9eb;
    static constexpr uint32_t kVTable = 0xdea414;
    static constexpr uint32_t kNoGroup = 0xffffffff;

    enum Mode : int32_t {
        kPlace = 0,
        kDemolish = 1,
    };
    // What the tool window sends to slot 11 (the low word).
    // UNKNOWN: how the second pair differs from the first; 0x69b11a treats them alike.
    enum Command : uint16_t {
        kCommandPlace = 1,
        kCommandDemolish = 2,
        kCommandUnidentifiedPlace = 3,
        kCommandUnidentifiedDemolish = 4,
    };
    enum Icon : uint32_t {
        kTopGood = 0, // at the top tile: a flight can begin there
        kTopBad = 1,
        kEndGood = 2, // on the tile where it ends
        kEndBad = 3,  // never shown
        kArrow = 4,   // at the top tile, in the direction of the flight
        kIconCount = 5,
    };

    cTSUserToolModularStairs();                    // 0x699d19
    ~cTSUserToolModularStairs() noexcept override; // 0x699e0d (deleting 0x699eed)

    static cIGZUnknown *__cdecl Create(); // 0x69a37e: the COM director's factory: new, uncounted

    // ---- cITSUserTool ----
    bool UnidentifiedSlot3(uint32_t message) override;                   // 3: 0x69a29e: DoMessage: the cursor has come to rest
    bool Init(uint32_t a1) override;                                     // 4: 0x69a4b2
    bool Shutdown() override;                                            // 5: 0x69b0b2
    uint32_t UnidentifiedSlot10(uint32_t message, uint32_t a2) override; // 10: 0x69a773: a key of the build mode
    void UnidentifiedSlot11(uint32_t command) override;                  // 11: 0x69b11a
    void UnidentifiedSlot13() override;                                  // 13: 0x69af8e (thunk 0x69ad52)
    uint32_t UnidentifiedSlot15() override;                              // 15: 0x69a3b3: the class id

    // ---- cTSUserToolOneButton, cTSUserToolBuyBuild, cTSUserToolGroundBased ----
    void OnEventDown(const int32_t *pos) override;          // 43: 0x69a84e
    void OnEventUp(const int32_t *pos) override;            // 44: 0x69a889
    void OnEventMove(const int32_t *pos) override;          // 45: 0x69aada
    void OnDeactivateTool() override;                       // 49: 0x69a269
    void UnidentifiedSlot50() override;                     // 50: 0x699f0f: what was begun is broken off
    void UnidentifiedSlot55(GroundCursorPos *pos) override; // 55: 0x69aab0: the cursor moves
    void UnidentifiedSlot56(GroundCursorPos *pos) override; // 56: 0x69a942: the button goes down
    void UnidentifiedSlot57(void *pos) override;            // 57: 0x69ab77: and up
    void UnidentifiedSlot58(GroundCursorPos *pos) override; // 58: 0x69a9c2: the cursor moves with the button down

    // ---- the steps of those ----

    // 0x699fd1 (ret 4): the flight begins on the position's tile and goes in the direction of the side the position is nearest
    // to, or, where the floor goes on beyond that side, of one where it does not.
    void SetTop(const GroundCursorPos *position);
    // 0x69b293: shows where the flight ends that runs down from the top tile by itself.
    void PreviewToGround();
    // 0x69b401 (ret 0xc): shows the one that goes to the position. The report is not used: the tool's own is.
    void PreviewTo(const GroundCursorPos *position, bool wholeTiles, ObjectPlacement::SnapState *report);
    // 0x699f3d (ret 8): what a flight costs that ends there.
    void PriceFlight(const nTSWorld::WorldPoint *end, bool wholeTiles);
    // 0x69b183: hands the flight that was put up, or taken away, to the undo manager; new records.
    void KeepFlight();
    // 0x69ad57: takes back what the records hold; new ones.
    void RenewRecords();
    // 0x69b23c (ret 8): the flight, as a group of the object table, that is seen at the point of the window; kNoGroup for none.
    uint32_t GroupAt(int32_t x, int32_t y);

    // 0x69b028 and 0x69af73: the icons of a flight that can be, and of one that cannot.
    void ShowGoodIcons();
    void ShowBadIcon();
    // 0x69a3b9: takes all of them away, and the cost.
    void HideIcons();
    // 0x69adff (ret 8; does not use its this): puts the node into the scene on the tile, turned to the quadrant.
    static void PlaceIcon(const worldmath::TileQuadrant *place, nGZSceneGraph::cIRenderableNode *node);
    // 0x78e5a2 (ret 8; does not use its this): the drawn part of a model, to be put into the scene; null when there is none.
    static cRZAutoRefCount<nGZSceneGraph::cIRenderableNode> FindIcon(const char *modelName);

    // 0x69b529 (__cdecl): the timer's callback: posts the message slot 3 waits for.
    static void __cdecl OnCursorRested(void *unused);

    uint32_t mStairsId;                                                  // +0x68: of the catalogue (set by Init)
    cRZAutoRefCount<cTSUserToolUndoableFloorElevation> mPreviewHeights;  // +0x6c: only for asking; never done
    cRZAutoRefCount<cTSUserToolUndoableFloorElevation> mHeights;         // +0x70
    cRZAutoRefCount<cTSUserToolUndoableModularStairs> mStairs;           // +0x74
    cRZAutoRefCount<nGZSceneGraph::cIRenderableNode> mIcons[kIconCount]; // +0x78 (by Icon)
    bool mIconShown[kIconCount]{};                                       // +0x8c
    Mode mMode = kPlace;                                                 // +0x94
    ObjectPlacement::SnapState mReport;                                  // +0x98: why the flight cannot be
    // UNKNOWN: what it was for; the constructor sets it and nothing reads it.
    GroundCursorPos mUnidentifiedB8{-1.0f, -1.0f, 0};                    // +0xb8
    worldmath::TileQuadrant mTop{-1, -1, 0, 0xff};                       // +0xc4: where the flight begins, and its direction
    nTSWorld::WorldCell mEnd{-1, -1, 0};                                 // +0xd4: the tile it ends on
    bool mRevealing = false;                                             // +0xe0: slot 13 shows the steps one by one. Never set
    int32_t mNextStep;                                                   // +0xe4: the one it shows next (never set)
    uint32_t mPickedGroup = kNoGroup;                                    // +0xe8: the flight the button went down on
    nTSWorld::WorldCell mLastEnd{-1, -1, 0};                             // +0xec: the end the sound was last played for
    cRZCallbackTimer mRestTimer;                                         // +0xf8
    int32_t mStepPrice = 0;                                              // +0x120
    int32_t mCost = 0;                                                   // +0x124

private:
    void ShowIcon(Icon icon, const worldmath::TileQuadrant &place);
    void HideIcon(Icon icon, int32_t level);
    void ShowEnd(const nTSWorld::WorldPoint &end);
    void ShowNoFlight();
    void CommitRecords();
};
static_assert(offsetof(cTSUserToolModularStairs, mStairsId) == 0x68, "mStairsId offset");
static_assert(offsetof(cTSUserToolModularStairs, mPreviewHeights) == 0x6c, "mPreviewHeights offset");
static_assert(offsetof(cTSUserToolModularStairs, mHeights) == 0x70, "mHeights offset");
static_assert(offsetof(cTSUserToolModularStairs, mStairs) == 0x74, "mStairs offset");
static_assert(offsetof(cTSUserToolModularStairs, mIcons) == 0x78, "mIcons offset");
static_assert(offsetof(cTSUserToolModularStairs, mIconShown) == 0x8c, "mIconShown offset");
static_assert(offsetof(cTSUserToolModularStairs, mMode) == 0x94, "mMode offset");
static_assert(offsetof(cTSUserToolModularStairs, mReport) == 0x98, "mReport offset");
static_assert(offsetof(cTSUserToolModularStairs, mUnidentifiedB8) == 0xb8, "mUnidentifiedB8 offset");
static_assert(offsetof(cTSUserToolModularStairs, mTop) == 0xc4, "mTop offset");
static_assert(offsetof(cTSUserToolModularStairs, mEnd) == 0xd4, "mEnd offset");
static_assert(offsetof(cTSUserToolModularStairs, mRevealing) == 0xe0, "mRevealing offset");
static_assert(offsetof(cTSUserToolModularStairs, mNextStep) == 0xe4, "mNextStep offset");
static_assert(offsetof(cTSUserToolModularStairs, mPickedGroup) == 0xe8, "mPickedGroup offset");
static_assert(offsetof(cTSUserToolModularStairs, mLastEnd) == 0xec, "mLastEnd offset");
static_assert(offsetof(cTSUserToolModularStairs, mRestTimer) == 0xf8, "mRestTimer offset");
static_assert(offsetof(cTSUserToolModularStairs, mStepPrice) == 0x120, "mStepPrice offset");
static_assert(offsetof(cTSUserToolModularStairs, mCost) == 0x124, "mCost offset");
static_assert(sizeof(cTSUserToolModularStairs) == 0x128, "cTSUserToolModularStairs size");
