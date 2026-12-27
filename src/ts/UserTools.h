#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "ts/EffectsTransform.h"

#include <cstddef>
#include <cstdint>
#include <set>
#include <unordered_map>
#include <vector>

// Read-only / .bss globals referenced by cTSUserToolBuyBuild (owned statics; see standalone/owned_statics.cpp).
TS2_OWNED_STATIC(const char *, 1047b18); // .data: "CT - Apartment - Current Family Apartment Door" (0x78e15f)
TS2_OWNED_STATIC(uint32_t, 10dec68);     // .bss: 0, error tooltip style word (0x78e766)
// Lot placement preview arrow rotation axis (0x7abfed; owned statics; see standalone/owned_statics.cpp).
TS2_OWNED_STATIC(float, 1049ad8);        // .data: 0.0f
TS2_OWNED_STATIC(float, 1049adc);        // .data: 0.0f
TS2_OWNED_STATIC(float, 1049ae0);        // .data: 1.0f

struct cGZRect;
class cIGZString;
class cITSBaseLotInfo;
class cITSLotInfo;
class cTSUserToolPlaceLotBase;
class cITSUserToolUndoable;
class cITSUserToolUndoManager;
class cITSVisualEffect;
class cITSWinSceneGraph;
namespace nGZSceneGraph {
class cICompositionTreeNode;
} // namespace nGZSceneGraph
namespace nTSSG {
class cIObject;
} // namespace nTSSG
namespace nTSWorld {
class cIWorldDB;
struct WorldCell;
} // namespace nTSWorld
namespace worlditer {
using TileCoord = nTSWorld::WorldCell;
} // namespace worlditer

// cITSUserTool (iid 0x06ae4e83): the common 19-slot interface shared by cTSUserToolBase (0xdfde3c) and
// cTSNHoodUserToolBase (0xdfe354). Slots 19..37 diverge completely in signature and ret N between the two hierarchies,
// so each base class declares its own slots 19..37 below.
class cITSUserTool : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x06ae4e83;
    static constexpr uint32_t kMessageTargetIid = 0x452294aa;

    virtual bool UnidentifiedSlot3(uint32_t a1) = 0;                                                  // 3 (0x18a7a0, ret 4)
    virtual bool Init(uint32_t a1) = 0;                                                               // 4 (ret 4)
    virtual bool Shutdown() = 0;                                                                      // 5 (ret 0)
    virtual bool SetSceneGraphWin(cIGZUnknown *win) = 0;                                              // 6 (0x78d9a2, ret 4)
    virtual bool SetActive(uint32_t active) = 0;                                                      // 7 (ret 4)
    virtual uint32_t OnMouseEvent(uint32_t flags, uint32_t eventType, const int32_t *pos,
                                  uint32_t modifiers) = 0;                                            // 8 (ret 0x10)
    virtual uint32_t OnKeyEvent(uint32_t a1, uint32_t eventType, uint32_t key, uint32_t a4) = 0;      // 9 (ret 0x10)
    virtual uint32_t UnidentifiedSlot10(uint32_t a1, uint32_t a2) = 0;                                // 10 (0x1474b0, ret 8)
    virtual void UnidentifiedSlot11(uint32_t a1) = 0;                                                 // 11 (0x300a0, ret 4)
    virtual void UnidentifiedSlot12() = 0;                                                            // 12 (0x140fe0, ret 0)
    virtual void UnidentifiedSlot13() = 0;                                                            // 13 (0x140fe0, ret 0)
    virtual bool UnidentifiedSlot14() = 0;                                                            // 14 (0x147480, ret 0)
    virtual uint32_t UnidentifiedSlot15() = 0;                                                        // 15 (_purecall)
    virtual ~cITSUserTool() = default;                                                                // 16 (deleting dtor, ret 4)
    virtual uint32_t OnMouseEventInternal(uint32_t flags, uint32_t eventType,
                                          const int32_t *pos) = 0;                                    // 17 (ret 0xc)
    virtual uint32_t OnKeyEventInternal(uint32_t a1, uint32_t eventType, uint32_t key) = 0;           // 18 (ret 0xc)
};

// cTSUserToolBase (vtable 0xdfde3c, 38 slots, 0x1c bytes): root base class of Buy/Build user tools.
// Real standalone-shape C++ class. Slot 15 calls _purecall() so the base subobject constructor hook (0x78d57f) and
// vtable-pair probe can construct it directly, matching the game's 0x8261ba (_purecall) vtable entry.
class cTSUserToolBase : public cITSUserTool {
public:
    static constexpr uint32_t kVTable = 0xdfde3c; // 38 slots

    cTSUserToolBase();          // 0x78d57f
    ~cTSUserToolBase() override; // 0x78d5a3 (deleting dtor slot 16: 0x78d5d4)

    // cIGZUnknown (slots 0..2)
    bool QueryInterface(uint32_t iid, void **out) override; // 0: 0x78d8be
    uint32_t AddRef() override;                             // 1: 0x78d60a
    uint32_t Release() override;                            // 2: 0x78d8e9

    // cITSUserTool (slots 3..18)
    bool UnidentifiedSlot3(uint32_t a1) override { (void)a1; return false; }             // 3: shared 0x18a7a0
    bool Init(uint32_t a1) override { (void)a1; return true; }                           // 4: shared 0x148260
    bool Shutdown() override;                                                            // 5: shared 0x78db1c
    bool SetSceneGraphWin(cIGZUnknown *win) override;                                    // 6: shared 0x78d9a2
    bool SetActive(uint32_t active) override;                                            // 7: 0x78d5f3
    uint32_t OnMouseEvent(uint32_t flags, uint32_t eventType, const int32_t *pos,
                          uint32_t modifiers) override;                                  // 8: 0x78d769
    uint32_t OnKeyEvent(uint32_t a1, uint32_t eventType, uint32_t key,
                        uint32_t a4) override;                                           // 9: 0x78d755
    uint32_t UnidentifiedSlot10(uint32_t a1, uint32_t a2) override { (void)a1; (void)a2; return 0; } // 10: shared 0x1474b0
    void UnidentifiedSlot11(uint32_t a1) override { (void)a1; }                          // 11: shared 0x300a0
    void UnidentifiedSlot12() override {}                                                // 12: shared 0x140fe0
    void UnidentifiedSlot13() override {}                                                // 13: shared 0x140fe0
    bool UnidentifiedSlot14() override { return false; }                                 // 14: shared 0x147480
    uint32_t UnidentifiedSlot15() override;                                              // 15: _purecall (0x8261ba)
    uint32_t OnMouseEventInternal(uint32_t flags, uint32_t eventType,
                                  const int32_t *pos) override { (void)flags; (void)eventType; (void)pos; return 0; } // 17: 0x1474a0
    uint32_t OnKeyEventInternal(uint32_t a1, uint32_t eventType,
                                uint32_t key) override { (void)a1; (void)eventType; (void)key; return 0; }            // 18: 0x1474a0

    // cTSUserToolBase own virtuals (slots 19..37)
    virtual void ShowTooltipAt(const cIGZString *text, const float *worldPos, uint32_t unusedDuration,
                               int32_t style, const char *titleStr, uint32_t iconResId); // 19: 0x78d9cb (ret 0x18)
    virtual void ShowTooltipAtLastMouse(const cIGZString *text, int32_t style);          // 20: 0x78dac5 (ret 8)
    virtual void ShowTooltipAtCenter(const cIGZString *text, int32_t style);             // 21: 0x78da03 (ret 8)
    virtual void RemoveAllTooltips();                                                    // 22: 0x78d745 (ret 0)
    virtual void SetCursor(uint32_t cursorId);                                           // 23: 0x78d916 (ret 4, eax-ignored)
    virtual void SpawnOneShotEffect(const char *name, const fx::Vector3 *pos);           // 24: 0x78d854 (ret 8)
    virtual void CreateAndStartEffect(const char *name, cITSVisualEffect **outEffect);   // 25: 0x78d65e (ret 8)
    virtual void SetEffectPosition(const fx::Vector3 *pos, cITSVisualEffect *effect);    // 26: 0x78d80e (ret 8)
    virtual void SetEffectRotation(const float *quat, cITSVisualEffect *effect);         // 27: 0x78d7b8 (ret 8)
    virtual void ReplaceEffect(const char *name, cITSVisualEffect **effectSlot);         // 28: 0x78d925 (ret 8)
    virtual nTSSG::cIObject *PickObject(int32_t x, int32_t y, bool allowStructureNear,
                                        float *outPoint, float *outHitDist);             // 29: 0x78d789 (ret 0x14)
    virtual nGZSceneGraph::cICompositionTreeNode *PickPoint(int32_t x, int32_t y,
                                                            float *outPoint);            // 30: 0x78d64d (ret 0xc)
    virtual bool PickFloorOrTerrain(int32_t x, int32_t y, float *outPoint,
                                    bool includeUnderground);                            // 31: 0x78d6c3 (ret 0x10)
    virtual bool PickFloorAtLevel(int32_t x, int32_t y, int32_t targetLevel,
                                  float *outPoint);                                      // 32: 0x78d6f0 (ret 0x10)
    virtual bool PickCeiling(int32_t x, int32_t y, float *outPoint);                     // 33: 0x78d621 (ret 0xc)
    virtual bool PickWall(int32_t x, int32_t y, void *outSeg,
                          uint32_t *outWallId);                                          // 34: 0x78db93 (ret 0x10)
    virtual bool PickSurfaceOrWall(int32_t x, int32_t y, float *outPoint);               // 35: 0x78d71d (ret 0xc)
    virtual uint32_t PickFloorOrCeiling(int32_t x, int32_t y, float *outPoint);          // 36: 0x78d6b2 (ret 0xc)
    virtual uint32_t PickElement(int32_t x, int32_t y, float *outPoint,
                                 void *outSeg,
                                 worlditer::TileCoord *outAwning,
                                 nTSSG::cIObject **outObj, uint32_t *outWallId,
                                 float *outHitDist);                                     // 37: 0x78d79f (ret 0x20)

    // Private helpers (0x78db29, 0x78db5c)
    void CaptureMouse(); // 0x78db29
    void ReleaseMouse(); // 0x78db5c

    cITSWinSceneGraph *mSceneGraphWin; // +0x04 (counted)
    uint32_t mRefCount;                // +0x08
    uint32_t mUnidentified0C;          // +0x0c (zeroed in ctor)
    bool mMouseCaptured;               // +0x10
    int32_t mLastMouseX;               // +0x14 (initialized to -1 in ctor)
    int32_t mLastMouseY;               // +0x18 (initialized to -1 in ctor)
};
static_assert(offsetof(cTSUserToolBase, mSceneGraphWin) == 0x04, "cTSUserToolBase mSceneGraphWin offset");
static_assert(offsetof(cTSUserToolBase, mRefCount) == 0x08, "cTSUserToolBase mRefCount offset");
static_assert(offsetof(cTSUserToolBase, mUnidentified0C) == 0x0c, "cTSUserToolBase mUnidentified0C offset");
static_assert(offsetof(cTSUserToolBase, mMouseCaptured) == 0x10, "cTSUserToolBase mMouseCaptured offset");
static_assert(offsetof(cTSUserToolBase, mLastMouseX) == 0x14, "cTSUserToolBase mLastMouseX offset");
static_assert(offsetof(cTSUserToolBase, mLastMouseY) == 0x18, "cTSUserToolBase mLastMouseY offset");
static_assert(sizeof(cTSUserToolBase) == 0x1c, "cTSUserToolBase size");

// cTSUserToolOneButton (vtable 0xdfdeec, 50 slots, 0x30 bytes): single-button Buy/Build user tool base.
class cTSUserToolOneButton : public cTSUserToolBase {
public:
    static constexpr uint32_t kVTable = 0xdfdeec; // 50 slots

    cTSUserToolOneButton();           // 0x78dbbc
    ~cTSUserToolOneButton() override; // 0x78dc0d (deleting dtor slot 16: 0x78dc27)

    // Overridden cITSUserTool slots
    bool SetActive(uint32_t active) override;                                       // 7: 0x78dc46
    uint32_t OnMouseEvent(uint32_t flags, uint32_t eventType, const int32_t *pos,
                          uint32_t modifiers) override;                             // 8: 0x78dc91
    uint32_t OnKeyEvent(uint32_t a1, uint32_t eventType, uint32_t key,
                        uint32_t a4) override;                                      // 9: 0x78dc62

    // cTSUserToolOneButton own virtuals (slots 38..49)
    virtual void OnActivateTool() {}                                                // 38: shared 0x140fe0
    virtual void SetButtonMask(uint32_t mask) { mButtonMask = mask; }               // 39: shared 0x458280
    virtual void BlockEvent(int32_t eventType);                                     // 40: 0x78ddc9 (ret 4)
    virtual void SetHandleEvent10(uint32_t allow);                                  // 41: 0x78ddbf (ret 4)
    virtual void OnButtonEvent(uint32_t eventType, const int32_t *pos) { (void)eventType; (void)pos; } // 42: shared 0x1b9a50
    virtual void OnEventDown(const int32_t *pos) { (void)pos; }                     // 43: shared 0x300a0
    virtual void OnEventUp(const int32_t *pos) { (void)pos; }                       // 44: shared 0x300a0
    virtual void OnEventMove(const int32_t *pos) { (void)pos; }                     // 45: shared 0x300a0
    virtual bool OnKeyDown(uint32_t key) { (void)key; return false; }               // 46: shared 0x18a7a0
    virtual bool OnKeyUp(uint32_t key) { (void)key; return false; }                 // 47: shared 0x18a7a0
    virtual void OnEventCancel() {}                                                 // 48: shared 0x140fe0
    virtual void OnDeactivateTool() {}                                              // 49: shared 0x140fe0

    bool mButtonDown;                  // +0x1c
    uint32_t mButtonMask;              // +0x20
    std::set<int32_t> mBlockedEvents;  // +0x24
    bool mHandleEvent10;               // +0x2c
};
static_assert(offsetof(cTSUserToolOneButton, mButtonDown) == 0x1c, "cTSUserToolOneButton mButtonDown offset");
static_assert(offsetof(cTSUserToolOneButton, mButtonMask) == 0x20, "cTSUserToolOneButton mButtonMask offset");
static_assert(offsetof(cTSUserToolOneButton, mBlockedEvents) == 0x24, "cTSUserToolOneButton mBlockedEvents offset");
static_assert(sizeof(std::set<int32_t>) == 0x08, "std::set<int32_t> size");
static_assert(offsetof(cTSUserToolOneButton, mHandleEvent10) == 0x2c, "cTSUserToolOneButton mHandleEvent10 offset");
static_assert(sizeof(cTSUserToolOneButton) == 0x30, "cTSUserToolOneButton size");

// 12-byte cursor position stored by cTSUserToolGroundBased (+0x54).
struct GroundCursorPos {
    float x;
    float y;
    int32_t level;
};
static_assert(sizeof(GroundCursorPos) == 0x0c, "GroundCursorPos size");

// cTSUserToolBuyBuild (vtable 0xdfdffc, 55 slots, 0x50 bytes): base class for Buy/Build tools.
class cTSUserToolBuyBuild : public cTSUserToolOneButton {
public:
    static constexpr uint32_t kVTable = 0xdfdffc; // 55 slots

    cTSUserToolBuyBuild();           // 0x78dfab
    ~cTSUserToolBuyBuild() override; // 0x78dff9 (deleting dtor slot 16: 0x78e102)

    // Overridden cITSUserTool / cTSUserToolOneButton slots
    bool Init(uint32_t a1) override;                              // 4: 0x78e15f
    uint32_t UnidentifiedSlot10(uint32_t a1, uint32_t a2) override; // 10: 0x78e56c (message pointer in a1)
    void OnEventUp(const int32_t *pos) override;                  // 44: 0x78e747

    // cTSUserToolBuyBuild own virtuals (slots 50..54)
    virtual void UnidentifiedSlot50() {}                                                  // 50: shared 0x140fe0
    virtual bool IsUndoCostSuppressed() { return mSuppressUndoCost; }                     // 51: folded 0x78e677 (4 B, unhooked)
    virtual nTSSG::cIObject *PickObjectNear(int32_t x, int32_t y, float *outPoint,
                                            float *outHitDist);                           // 52: 0x78e67b (ret 0x10)
    virtual void PushUndoable(cITSUserToolUndoable *undoable);                            // 53: 0x78e9e6 (ret 4)
    virtual void ShowErrorTooltip(bool atCenter);                                         // 54: 0x78e766 (ret 4)

    std::vector<int32_t> mDisabledObjectIds; // +0x30 (CRT allocator: 0x1441c5 / 0x5d33ae / 0x2e5ad0)
    bool mAptSubLotToolsDisabled;            // +0x3c
    bool mAptBaseLotToolsDisabled;           // +0x3d
    bool mAptToolsDisabled;                  // +0x3e
    uint16_t mAptDoorObjectId;               // +0x40 (0xffff in ctor)
    nTSWorld::cIWorldDB *mWorldDB;           // +0x44 (counted)
    cITSUserToolUndoManager *mUndoManager;   // +0x48 (uncounted; cITSMainToolbar slot 47)
    // Set when the tool is reactivated (message 0x8ca297e2) with the mouse button already down and cleared in OnEventUp;
    // Buy/Build subclasses (Awning, DeckFoundation, FloorPattern, GardenPlot, ModularStairs, Roof, RoofRules) read it to
    // suppress drag/release/build actions until the button is released.
    uint8_t mUnidentified4C;                 // +0x4c
    bool mSuppressUndoCost;                  // +0x4d (returned by slot 51; tested by slot 53)
};
static_assert(offsetof(cTSUserToolBuyBuild, mDisabledObjectIds) == 0x30, "cTSUserToolBuyBuild mDisabledObjectIds offset");
static_assert(offsetof(cTSUserToolBuyBuild, mAptSubLotToolsDisabled) == 0x3c, "cTSUserToolBuyBuild mAptSubLotToolsDisabled offset");
static_assert(offsetof(cTSUserToolBuyBuild, mAptBaseLotToolsDisabled) == 0x3d, "cTSUserToolBuyBuild mAptBaseLotToolsDisabled offset");
static_assert(offsetof(cTSUserToolBuyBuild, mAptToolsDisabled) == 0x3e, "cTSUserToolBuyBuild mAptToolsDisabled offset");
static_assert(offsetof(cTSUserToolBuyBuild, mAptDoorObjectId) == 0x40, "cTSUserToolBuyBuild mAptDoorObjectId offset");
static_assert(offsetof(cTSUserToolBuyBuild, mWorldDB) == 0x44, "cTSUserToolBuyBuild mWorldDB offset");
static_assert(offsetof(cTSUserToolBuyBuild, mUndoManager) == 0x48, "cTSUserToolBuyBuild mUndoManager offset");
static_assert(offsetof(cTSUserToolBuyBuild, mUnidentified4C) == 0x4c, "cTSUserToolBuyBuild mUnidentified4C offset");
static_assert(offsetof(cTSUserToolBuyBuild, mSuppressUndoCost) == 0x4d, "cTSUserToolBuyBuild mSuppressUndoCost offset");
static_assert(sizeof(cTSUserToolBuyBuild) == 0x50, "cTSUserToolBuyBuild size");

// cTSUserToolGroundBased (vtable 0xdfe0ec, 63 slots, 0x64 bytes): ground-plane Buy/Build user tool base.
class cTSUserToolGroundBased : public cTSUserToolBuyBuild {
public:
    static constexpr uint32_t kVTable = 0xdfe0ec; // 63 slots

    cTSUserToolGroundBased();           // 0x78eabd (Ghidra split body at 0x78eac8)
    ~cTSUserToolGroundBased() override; // 0x78eb0e (deleting dtor slot 16: 0x78eb1d)

    // Overridden cTSUserToolOneButton / cTSUserToolBuyBuild slots
    void OnActivateTool() override;                                  // 38: 0x78eb3c (ret 0)
    void OnButtonEvent(uint32_t eventType, const int32_t *pos) override; // 42: 0x78eb62 (ret 8)
    void OnEventDown(const int32_t *pos) override;                   // 43: 0x78ec25 (ret 4)
    void OnEventUp(const int32_t *pos) override;                     // 44: 0x78ec49 (ret 4)
    void OnEventMove(const int32_t *pos) override;                   // 45: 0x78ec75 (ret 4)
    void OnEventCancel() override;                                   // 48: 0x78ec6d (ret 0)
    void OnDeactivateTool() override;                                // 49: 0x78eb4b (ret 0)

    // cTSUserToolGroundBased own virtuals (slots 55..62)
    virtual void UnidentifiedSlot55(GroundCursorPos *pos) { (void)pos; } // 55: shared 0x300a0 (ret 4)
    virtual void UnidentifiedSlot56(GroundCursorPos *pos) { (void)pos; } // 56: shared 0x300a0 (ret 4)
    virtual void UnidentifiedSlot57(void *sub) { (void)sub; }            // 57: shared 0x300a0 (ret 4)
    virtual void UnidentifiedSlot58(GroundCursorPos *pos) { (void)pos; } // 58: shared 0x300a0 (ret 4)
    virtual void UnidentifiedSlot59();                                   // 59: 0x67d331 (ret 0)
    virtual void UnidentifiedSlot60();                                   // 60: 0x67d336 (ret 0)
    virtual void SetCursorPos(const GroundCursorPos *pos);               // 61: 0x67ebca (ret 4)
    virtual void SetLockFloorLevel(uint32_t a1);                         // 62: 0x78eca1 (ret 4)

    uint8_t mCursorOnLot;     // +0x50 (the cursor is on the lot: slot 59 sets it and tools show their preview there, slot 60 clears it)
    GroundCursorPos mCursorPos;  // +0x54 (12 bytes: float x, float y, int32_t level)
    bool mHasValidPos;           // +0x60 (tested by slots 42/43/44/45; set by 42/61; cleared by 49)
    uint8_t mLockFloorLevel;     // +0x61 (raw low byte stored by slot 62; tested nonzero by slot 42)
};
static_assert(offsetof(cTSUserToolGroundBased, mCursorOnLot) == 0x50, "cTSUserToolGroundBased mCursorOnLot offset");
static_assert(offsetof(cTSUserToolGroundBased, mCursorPos) == 0x54, "cTSUserToolGroundBased mCursorPos offset");
static_assert(offsetof(cTSUserToolGroundBased, mHasValidPos) == 0x60, "cTSUserToolGroundBased mHasValidPos offset");
static_assert(offsetof(cTSUserToolGroundBased, mLockFloorLevel) == 0x61, "cTSUserToolGroundBased mLockFloorLevel offset");
static_assert(sizeof(cTSUserToolGroundBased) == 0x64, "cTSUserToolGroundBased size");

// Hook entry points for constructors, destructors, and virtual slots.
struct cTSUserToolBaseAdapters {
    static cTSUserToolBase *__fastcall Construct(cTSUserToolBase *self, void *);
    static void __fastcall Destruct(cTSUserToolBase *self, void *);
    static cTSUserToolBase *__fastcall DeletingDestructor(cTSUserToolBase *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(cTSUserToolBase *self, void *, uint32_t iid, void **out);
    static uint32_t __fastcall AddRef(cTSUserToolBase *self, void *);
    static uint32_t __fastcall Release(cTSUserToolBase *self, void *);
    static bool __fastcall SetActive(cTSUserToolBase *self, void *, uint32_t active);
    static uint32_t __fastcall OnMouseEvent(cTSUserToolBase *self, void *, uint32_t flags, uint32_t eventType,
                                            const int32_t *pos, uint32_t modifiers);
    static uint32_t __fastcall OnKeyEvent(cTSUserToolBase *self, void *, uint32_t a1, uint32_t eventType,
                                          uint32_t key, uint32_t a4);
    static void __fastcall ShowTooltipAt(cTSUserToolBase *self, void *, const cIGZString *text, const float *worldPos,
                                         uint32_t unusedDuration, int32_t style, const char *titleStr,
                                         uint32_t iconResId);
    static void __fastcall ShowTooltipAtLastMouse(cTSUserToolBase *self, void *, const cIGZString *text,
                                                  int32_t style);
    static void __fastcall ShowTooltipAtCenter(cTSUserToolBase *self, void *, const cIGZString *text, int32_t style);
    static void __fastcall RemoveAllTooltips(cTSUserToolBase *self, void *);
    static void __fastcall SetCursor(cTSUserToolBase *self, void *, uint32_t cursorId);
    static void __fastcall SpawnOneShotEffect(cTSUserToolBase *self, void *, const char *name,
                                              const fx::Vector3 *pos);
    static void __fastcall CreateAndStartEffect(cTSUserToolBase *self, void *, const char *name,
                                                cITSVisualEffect **outEffect);
    static void __fastcall SetEffectPosition(cTSUserToolBase *self, void *, const fx::Vector3 *pos,
                                             cITSVisualEffect *effect);
    static void __fastcall SetEffectRotation(cTSUserToolBase *self, void *, const float *quat,
                                             cITSVisualEffect *effect);
    static void __fastcall ReplaceEffect(cTSUserToolBase *self, void *, const char *name,
                                         cITSVisualEffect **effectSlot);
    static nTSSG::cIObject *__fastcall PickObject(cTSUserToolBase *self, void *, int32_t x, int32_t y,
                                                  bool allowStructureNear, float *outPoint, float *outHitDist);
    static nGZSceneGraph::cICompositionTreeNode *__fastcall PickPoint(cTSUserToolBase *self, void *, int32_t x,
                                                                      int32_t y, float *outPoint);
    static bool __fastcall PickFloorOrTerrain(cTSUserToolBase *self, void *, int32_t x, int32_t y,
                                              float *outPoint, bool includeUnderground);
    static bool __fastcall PickFloorAtLevel(cTSUserToolBase *self, void *, int32_t x, int32_t y,
                                            int32_t targetLevel, float *outPoint);
    static bool __fastcall PickCeiling(cTSUserToolBase *self, void *, int32_t x, int32_t y, float *outPoint);
    static bool __fastcall PickWall(cTSUserToolBase *self, void *, int32_t x, int32_t y,
                                    void *outSeg, uint32_t *outWallId);
    static bool __fastcall PickSurfaceOrWall(cTSUserToolBase *self, void *, int32_t x, int32_t y, float *outPoint);
    static uint32_t __fastcall PickFloorOrCeiling(cTSUserToolBase *self, void *, int32_t x, int32_t y,
                                                  float *outPoint);
    static uint32_t __fastcall PickElement(cTSUserToolBase *self, void *, int32_t x, int32_t y, float *outPoint,
                                           void *outSeg, worlditer::TileCoord *outAwning,
                                           nTSSG::cIObject **outObj, uint32_t *outWallId, float *outHitDist);
};

struct cTSUserToolOneButtonAdapters {
    static cTSUserToolOneButton *__fastcall Construct(cTSUserToolOneButton *self, void *);
    static void __fastcall Destruct(cTSUserToolOneButton *self, void *);
    static cTSUserToolOneButton *__fastcall DeletingDestructor(cTSUserToolOneButton *self, void *, uint32_t flags);
    static bool __fastcall SetActive(cTSUserToolOneButton *self, void *, uint32_t active);
    static uint32_t __fastcall OnMouseEvent(cTSUserToolOneButton *self, void *, uint32_t flags, uint32_t eventType,
                                            const int32_t *pos, uint32_t modifiers);
    static uint32_t __fastcall OnKeyEvent(cTSUserToolOneButton *self, void *, uint32_t a1, uint32_t eventType,
                                          uint32_t key, uint32_t a4);
    static void __fastcall BlockEvent(cTSUserToolOneButton *self, void *, int32_t eventType);
    static void __fastcall SetHandleEvent10(cTSUserToolOneButton *self, void *, uint32_t allow);
};

struct cTSUserToolBuyBuildAdapters {
    static cTSUserToolBuyBuild *__fastcall Construct(cTSUserToolBuyBuild *self, void *);
    static void __fastcall Destruct(cTSUserToolBuyBuild *self, void *);
    static cTSUserToolBuyBuild *__fastcall DeletingDestructor(cTSUserToolBuyBuild *self, void *, uint32_t flags);
    static bool __fastcall Init(cTSUserToolBuyBuild *self, void *, uint32_t a1);
    static uint32_t __fastcall UnidentifiedSlot10(cTSUserToolBuyBuild *self, void *, uint32_t a1, uint32_t a2);
    static void __fastcall OnEventUp(cTSUserToolBuyBuild *self, void *, const int32_t *pos);
    static nTSSG::cIObject *__fastcall PickObjectNear(cTSUserToolBuyBuild *self, void *, int32_t x, int32_t y,
                                                      float *outPoint, float *outHitDist);
    static void __fastcall PushUndoable(cTSUserToolBuyBuild *self, void *, cITSUserToolUndoable *undoable);
    static void __fastcall ShowErrorTooltip(cTSUserToolBuyBuild *self, void *, bool atCenter);
};

struct cTSUserToolGroundBasedAdapters {
    static cTSUserToolGroundBased *__fastcall Construct(cTSUserToolGroundBased *self, void *);
    static void __fastcall Destruct(cTSUserToolGroundBased *self, void *);
    static cTSUserToolGroundBased *__fastcall DeletingDestructor(cTSUserToolGroundBased *self, void *, uint32_t flags);
    static void __fastcall OnActivateTool(cTSUserToolGroundBased *self, void *);
    static void __fastcall OnButtonEvent(cTSUserToolGroundBased *self, void *, uint32_t eventType, const int32_t *pos);
    static void __fastcall OnEventDown(cTSUserToolGroundBased *self, void *, const int32_t *pos);
    static void __fastcall OnEventUp(cTSUserToolGroundBased *self, void *, const int32_t *pos);
    static void __fastcall OnEventMove(cTSUserToolGroundBased *self, void *, const int32_t *pos);
    static void __fastcall OnEventCancel(cTSUserToolGroundBased *self, void *);
    static void __fastcall OnDeactivateTool(cTSUserToolGroundBased *self, void *);
    static void __fastcall UnidentifiedSlot59(cTSUserToolGroundBased *self, void *);
    static void __fastcall UnidentifiedSlot60(cTSUserToolGroundBased *self, void *);
    static void __fastcall SetCursorPos(cTSUserToolGroundBased *self, void *, const GroundCursorPos *pos);
    static void __fastcall SetLockFloorLevel(cTSUserToolGroundBased *self, void *, uint32_t a1);
};

using PlaceLotPendingHeightMap = std::unordered_map<uint32_t, float>;

// Non-virtual helpers for cTSUserToolPlaceLotBase and shared rectangle/height utilities
// (implemented in src/ts/UserToolsPlaceLotHelpers.cpp).
struct cTSUserToolPlaceLotHelpers {
    // 0x5c8b6d (__thiscall, ret 8): closed-interval point-in-rectangle check.
    static bool RectContainsPointInclusive(const cGZRect *rect, int32_t x, int32_t y);
    // 0x5cff35 (__thiscall, ret 4): open-interval rectangle overlap check.
    static bool RectsOverlapStrict(const cGZRect *a, const cGZRect *b);
    // 0x7aa2ef (__thiscall, ret 0x14): updates lot and road-edge preview highlights in the scene.
    static void UpdatePreviewScene(cTSUserToolPlaceLotBase *self, const cGZRect *rect, bool valid,
                                   const bool *edgeFlags, bool drawEdges, uint32_t orientation);
    // 0x7aa64e (__thiscall, ret 4): validates road coverage along the 4 lot edges and sets mEdgeEnabled[0..3].
    static bool CheckRoadEdges(cTSUserToolPlaceLotBase *self, const std::vector<uint8_t> *edgeFlags);
    // 0x7aa755 (__thiscall, ret 4): true if any blocking occupant (type mask 0xf, !GetProductFlag) intersects rect.
    static bool HasBlockingOccupant(cTSUserToolPlaceLotBase *self, const int32_t *rect);
    // 0x7aa86d (__stdcall, ret 0xc): computes drag orientation (0..3) once Manhattan distance >= 16.0f.
    static bool __stdcall ComputeDragOrientation(const float *startXY, const float *endXY, uint32_t *outOrientation);
    // 0x7aa961 (__thiscall, ret 0): lazily constructs the lot placement front-edge indicator arrow scene node.
    static void CreatePreviewArrow(cTSUserToolPlaceLotBase *self);
    // 0x7aaebc (__cdecl): records (x << 16) + y -> height in map, or checks equality with an existing entry.
    static bool __cdecl RecordPendingVertexHeight(int32_t x, int32_t y, float height, PlaceLotPendingHeightMap *map);
    // 0x7ab40c (__thiscall, ret 4): returns mEdgeHeights[edge] when mEdgeEnabled[edge] is true, else 0.0f.
    static float GetEdgeHeight(const cTSUserToolPlaceLotBase *self, int32_t edge);
    // 0x7ab54d (__thiscall, ret 8): true if rect overlaps another lot (ignoring ignoreLot on non-road border tiles).
    static bool HasLotOverlap(cTSUserToolPlaceLotBase *self, const int32_t *rect, const cITSLotInfo *ignoreLot);
    // 0x7ab657 (__thiscall, ret 4): true if terrain slope between min/max vertices in rect exceeds ts2_rva_1049aa8.
    static bool IsSlopeTooSteep(cTSUserToolPlaceLotBase *self, const int32_t *rect);
    // 0x7ab7cd (__thiscall, ret 8): checks water level and optional base lot road height against the enabled edge.
    static bool CheckWaterEdge(cTSUserToolPlaceLotBase *self, const int32_t *rect, cITSBaseLotInfo *baseLotInfo);
    // 0x7ab975 (__thiscall, ret 0xc): checks bounds, overlap, occupants, water, slope, roads, and edge alignment.
    static bool CanPlaceLot(cTSUserToolPlaceLotBase *self, const int32_t *rect, cITSLotInfo *existingLot,
                            bool allowWater);
    // 0x7abce5 (__thiscall, ret 8): flattens beach/water edge strip of rect along rotation/edge (0..3).
    static void FlattenBeachEdge(cTSUserToolPlaceLotBase *self, const int32_t *rect, int32_t edge);
    // 0x7abf3f (__stdcall, ret 0xc): sends message 0x6c363981 (data1, pos[0], pos[1], flag).
    static void __stdcall PostLotPlacementMessage(uint32_t data1, const int32_t *pos, bool flag);
    // 0x7abfed (__thiscall, ret 8): rotates and positions the preview arrow along the selected edge of rect.
    static void UpdatePreviewArrow(cTSUserToolPlaceLotBase *self, const int32_t *rect, int32_t orientation);
    // 0x7ac426 (__thiscall, ret 4): removes flora/prop occupants intersecting rect whose product flag (+0x28) is set.
    static void RemoveRemovableOccupants(cTSUserToolPlaceLotBase *self, const int32_t *rect);
    // 0x7ac5cf (__stdcall, ret 0xc): sends message 0x4c4cccec (data1, data2, flag).
    static void __stdcall PostMoveLotMessage(uint32_t data1, uint32_t data2, bool flag);
    // 0x7ac66f (__thiscall, ret 0): marks mCancelled and posts cancel message 0xac4dffc4 (data1 0x89628273).
    static void CancelTool(cTSUserToolPlaceLotBase *self);
    // 0x7ac78f (__thiscall, ret 4): samples terrain type weight along lot edge strip and stores alt name in description.
    static void UpdateLotTerrainType(cTSUserToolPlaceLotBase *self, cITSLotInfo *lot);
    // 0x7ac84a (__thiscall, ret 4): sets rotation cursor {0x1d, 0x1c, 0x1e, 0x1f} for orientation < 4.
    static void SetRotationCursor(cTSUserToolPlaceLotBase *self, uint32_t orientation);
    // 0x7ac862 (__thiscall, ret 4): applies all pending (key -> height) entries to mPlaceTerrain.
    static void ApplyPendingVertexHeights(cTSUserToolPlaceLotBase *self, const PlaceLotPendingHeightMap *map);
    // 0x7ac8f2 (__thiscall, ret 4): snaps roads in rect via mOccupantMgr when non-null.
    static void SnapRoadsInRect(cTSUserToolPlaceLotBase *self, const int32_t *rect);
    // 0x7ac904 (__thiscall, ret 0x18): validates rotated lot terrain height deltas and applies unless dryRun.
    static bool CheckAndApplyLotHeights(cTSUserToolPlaceLotBase *self, int32_t lotId, cITSBaseLotInfo *lotInfo,
                                        int32_t originX, int32_t originY, int32_t rotation, bool dryRun);
};
