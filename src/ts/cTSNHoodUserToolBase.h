#pragma once
#include "ts/UserTools.h"

#include <cstddef>
#include <cstdint>
#include <map>

class cIGZString;
class cITSNeighborhood;
class cITSNHoodTerrain;
class cITSWinSceneGraph;
class cRZString;

// cTSNHoodUserToolBase (vtable 0xdfe354, 38 slots, 0x78 bytes): root base class of Neighbourhood user tools.
// Real standalone-shape C++ class deriving from cITSUserTool (slots 0..18), adding its own slots 19..37.
// Slot 15 calls _purecall() so the base subobject constructor hook (0x7999ad) and vtable-pair probe can construct it
// directly, matching the game's 0x8261ba (_purecall) vtable entry.
class cTSNHoodUserToolBase : public cITSUserTool {
public:
    static constexpr uint32_t kVTable = 0xdfe354; // 38 slots

    cTSNHoodUserToolBase();           // 0x7999ad
    ~cTSNHoodUserToolBase() override; // 0x799a18 (deleting dtor slot 16: 0x799a94)

    // cIGZUnknown (slots 0..2)
    bool QueryInterface(uint32_t iid, void **out) override; // 0: 0x79aa1d (accepts kIid and kMessageTargetIid only)
    uint32_t AddRef() override;                             // 1: shared 0x145260
    uint32_t Release() override;                            // 2: shared 0x60e708

    // cITSUserTool (slots 3..18)
    bool UnidentifiedSlot3(uint32_t a1) override { (void)a1; return false; }             // 3: shared 0x18a7a0
    bool Init(uint32_t a1) override;                                                     // 4: 0x799ebb
    bool Shutdown() override;                                                            // 5: 0x79ac49
    bool SetSceneGraphWin(cIGZUnknown *win) override;                                    // 6: shared 0x78d9a2
    bool SetActive(uint32_t active) override;                                            // 7: 0x799ab3
    uint32_t OnMouseEvent(uint32_t flags, uint32_t eventType, const int32_t *pos,
                          uint32_t modifiers) override;                                  // 8: 0x79a1d5
    uint32_t OnKeyEvent(uint32_t a1, uint32_t eventType, uint32_t key,
                        uint32_t a4) override;                                           // 9: 0x799f69
    uint32_t UnidentifiedSlot10(uint32_t a1, uint32_t a2) override { (void)a1; (void)a2; return 0; } // 10: shared 0x1474b0
    void UnidentifiedSlot11(uint32_t a1) override { (void)a1; }                          // 11: shared 0x300a0
    void UnidentifiedSlot12() override {}                                                // 12: shared 0x140fe0
    void UnidentifiedSlot13() override {}                                                // 13: shared 0x140fe0
    bool UnidentifiedSlot14() override { return false; }                                 // 14: shared 0x147480
    uint32_t UnidentifiedSlot15() override;                                              // 15: _purecall (0x8261ba)
    uint32_t OnMouseEventInternal(uint32_t flags, uint32_t eventType,
                                  const int32_t *pos) override;                          // 17: 0x79a0d0
    uint32_t OnKeyEventInternal(uint32_t a1, uint32_t eventType,
                                uint32_t key) override { (void)a1; (void)eventType; (void)key; return 0; } // 18: 0x1474a0

    // cTSNHoodUserToolBase own virtuals (slots 19..37)
    virtual void ExpandAndClampRect(int32_t *rect, int32_t delta);                       // 19: 0x799caf (ret 8)
    virtual void WorldToTile(const float *worldPos, int32_t *outX, int32_t *outY);       // 20: 0x799b91 (ret 0xc)
    virtual bool IsValidTile(uint32_t tileX, uint32_t tileY);                            // 21: 0x799f4e (ret 8)
    virtual void ClampVertex(int32_t *vx, int32_t *vy);                                  // 22: 0x799b62 (ret 8)
    virtual bool PickLot(const int32_t *screenPos, int32_t *outLotId);                   // 23: 0x79a553 (ret 8)
    virtual bool PickLotWithName(const int32_t *screenPos, int32_t *outLotId,
                                 cIGZString *outName);                                   // 24: 0x79a5a4 (ret 0xc)
    virtual bool PickOccupant(const int32_t *screenPos, cIGZUnknown **outOccupant);      // 25: 0x79a7d5 (ret 8)
    virtual void ShowTooltip(cIGZString *text, const int32_t *area, uint32_t flags);     // 26: 0x799c28 (ret 0xc)
    virtual void HideTooltip();                                                          // 27: 0x79a006 (ret 0)
    virtual bool PickGround(int32_t screenX, int32_t screenY, float *outWorldXY);        // 28: 0x799cfc (ret 0xc)
    virtual void OnLeftDown(const float *worldXY) { (void)worldXY; }                     // 29: shared 0x300a0 (ret 4)
    virtual void OnLeftUp(const float *worldXY) { (void)worldXY; }                       // 30: shared 0x300a0 (ret 4)
    virtual void OnHoverMove(const float *worldXY) { (void)worldXY; }                    // 31: shared 0x300a0 (ret 4)
    virtual void OnDragMove(const float *worldXY) { (void)worldXY; }                     // 32: shared 0x300a0 (ret 4)
    virtual void SetSelectionHighlight(const int32_t *rect, float heightOffset,
                                       const cRZString *styleName);                      // 33: 0x799b01 (ret 0xc)
    virtual void ClearSelectionHighlight();                                              // 34: 0x79ab49 (ret 0)
    virtual void AddLotHighlight(int32_t lotId, const cRZString *styleName);             // 35: 0x799e0b (ret 8)
    virtual void RemoveLotHighlight(int32_t lotId);                                      // 36: 0x79ab12 (ret 4)
    virtual void ClearAllLotHighlights();                                                // 37: 0x79aad4 (ret 0)

    // Private helpers (0x79a255, 0x79a3fb, 0x79a54c, 0x79a041, 0x79aa45, 0x79acd4, 0x79ad69, 0x79ab67)
    void BeginLotDrag(const int32_t *screenPos);                                         // 0x79a255
    void UpdateLotDrag(const int32_t *screenPos);                                        // 0x79a3fb
    void EndLotDrag(const int32_t *screenPos);                                           // 0x79a54c
    void FlattenLotRect(const int32_t *rect, float height);                              // 0x79a041
    void RaiseLotRect(const int32_t *rect, float delta);                                 // 0x79aa45
    void SlopeLotRect(const int32_t *rect);                                              // 0x79acd4
    bool IsLotRectBlocked(const int32_t *rect);                                          // 0x79ad69
    void SetLotToolDisabled(bool disabled);                                              // 0x799c83
    void HandleLotDragFlag(bool dragging);                                               // 0x79ab67: message 0xdf

    cITSWinSceneGraph *mSceneGraphWin;              // +0x04 (counted)
    uint32_t mRefCount;                             // +0x08
    bool mShowCursor;                               // +0x0c (initialized to 1 in ctor)
    uint32_t mMaxTileX;                             // +0x10 (Init: width - 1)
    uint32_t mMaxTileY;                             // +0x14 (Init: height - 1)
    uint32_t mVertexWidth;                          // +0x18 (Init: width)
    uint32_t mVertexHeight;                         // +0x1c (Init: height)
    float mTileSize;                                // +0x20 (Init: neighborhood cell size)
    bool mInitialized;                              // +0x24
    uint32_t mSelectionHighlightHandle;             // +0x28
    bool mCursorLocked;                             // +0x2c
    bool mHasWorldPos;                              // +0x2d
    float mLastWorldPos[2];                         // +0x30
    uint32_t mTooltipId;                            // +0x38
    cITSNeighborhood *mNeighborhood;                // +0x3c (counted)
    cIGZUnknown *mSGNHoodTerrain;                   // +0x40 (counted; cITSSGSystem::GetNHoodTerrain)
    cITSNHoodTerrain *mTerrain;                     // +0x44 (counted)
    std::map<int32_t, uint32_t> mLotHighlights;     // +0x48
    bool mLotDragActive;                            // +0x50
    bool mLotToolDisabled;                          // +0x51
    bool mLotDragStarted;                           // +0x52
    bool mLotRectBlocked;                           // +0x53
    int32_t mLotRect[4];                            // +0x54
    int32_t mDragStart[2];                          // +0x64
    int32_t mDragEnd[2];                            // +0x6c
    float mDragStartHeight;                         // +0x74
};
static_assert(offsetof(cTSNHoodUserToolBase, mSceneGraphWin) == 0x04, "mSceneGraphWin offset");
static_assert(offsetof(cTSNHoodUserToolBase, mRefCount) == 0x08, "mRefCount offset");
static_assert(offsetof(cTSNHoodUserToolBase, mShowCursor) == 0x0c, "mShowCursor offset");
static_assert(offsetof(cTSNHoodUserToolBase, mMaxTileX) == 0x10, "mMaxTileX offset");
static_assert(offsetof(cTSNHoodUserToolBase, mMaxTileY) == 0x14, "mMaxTileY offset");
static_assert(offsetof(cTSNHoodUserToolBase, mVertexWidth) == 0x18, "mVertexWidth offset");
static_assert(offsetof(cTSNHoodUserToolBase, mVertexHeight) == 0x1c, "mVertexHeight offset");
static_assert(offsetof(cTSNHoodUserToolBase, mTileSize) == 0x20, "mTileSize offset");
static_assert(offsetof(cTSNHoodUserToolBase, mInitialized) == 0x24, "mInitialized offset");
static_assert(offsetof(cTSNHoodUserToolBase, mSelectionHighlightHandle) == 0x28, "mSelectionHighlightHandle offset");
static_assert(offsetof(cTSNHoodUserToolBase, mCursorLocked) == 0x2c, "mCursorLocked offset");
static_assert(offsetof(cTSNHoodUserToolBase, mHasWorldPos) == 0x2d, "mHasWorldPos offset");
static_assert(offsetof(cTSNHoodUserToolBase, mLastWorldPos) == 0x30, "mLastWorldPos offset");
static_assert(offsetof(cTSNHoodUserToolBase, mTooltipId) == 0x38, "mTooltipId offset");
static_assert(offsetof(cTSNHoodUserToolBase, mNeighborhood) == 0x3c, "mNeighborhood offset");
static_assert(offsetof(cTSNHoodUserToolBase, mSGNHoodTerrain) == 0x40, "mSGNHoodTerrain offset");
static_assert(offsetof(cTSNHoodUserToolBase, mTerrain) == 0x44, "mTerrain offset");
static_assert(offsetof(cTSNHoodUserToolBase, mLotHighlights) == 0x48, "mLotHighlights offset");
static_assert(sizeof(std::map<int32_t, uint32_t>) == 0x08, "std::map<int32_t, uint32_t> size");
static_assert(offsetof(cTSNHoodUserToolBase, mLotDragActive) == 0x50, "mLotDragActive offset");
static_assert(offsetof(cTSNHoodUserToolBase, mLotToolDisabled) == 0x51, "mLotToolDisabled offset");
static_assert(offsetof(cTSNHoodUserToolBase, mLotDragStarted) == 0x52, "mLotDragStarted offset");
static_assert(offsetof(cTSNHoodUserToolBase, mLotRectBlocked) == 0x53, "mLotRectBlocked offset");
static_assert(offsetof(cTSNHoodUserToolBase, mLotRect) == 0x54, "mLotRect offset");
static_assert(offsetof(cTSNHoodUserToolBase, mDragStart) == 0x64, "mDragStart offset");
static_assert(offsetof(cTSNHoodUserToolBase, mDragEnd) == 0x6c, "mDragEnd offset");
static_assert(offsetof(cTSNHoodUserToolBase, mDragStartHeight) == 0x74, "mDragStartHeight offset");
static_assert(sizeof(cTSNHoodUserToolBase) == 0x78, "cTSNHoodUserToolBase size");

struct cTSNHoodUserToolBaseAdapters {
    static cTSNHoodUserToolBase *__fastcall Construct(cTSNHoodUserToolBase *self, void *);
    static void __fastcall Destruct(cTSNHoodUserToolBase *self, void *);
    static cTSNHoodUserToolBase *__fastcall DeletingDestructor(cTSNHoodUserToolBase *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(cTSNHoodUserToolBase *self, void *, uint32_t iid, void **out);
    static bool __fastcall Init(cTSNHoodUserToolBase *self, void *, uint32_t a1);
    static bool __fastcall Shutdown(cTSNHoodUserToolBase *self, void *);
    static bool __fastcall SetActive(cTSNHoodUserToolBase *self, void *, uint32_t active);
    static uint32_t __fastcall OnMouseEvent(cTSNHoodUserToolBase *self, void *, uint32_t flags, uint32_t eventType,
                                            const int32_t *pos, uint32_t modifiers);
    static uint32_t __fastcall OnKeyEvent(cTSNHoodUserToolBase *self, void *, uint32_t a1, uint32_t eventType,
                                          uint32_t key, uint32_t a4);
    static uint32_t __fastcall OnMouseEventInternal(cTSNHoodUserToolBase *self, void *, uint32_t flags,
                                                    uint32_t eventType, const int32_t *pos);
    static void __fastcall ExpandAndClampRect(cTSNHoodUserToolBase *self, void *, int32_t *rect, int32_t delta);
    static void __fastcall WorldToTile(cTSNHoodUserToolBase *self, void *, const float *worldPos, int32_t *outX,
                                       int32_t *outY);
    static bool __fastcall IsValidTile(cTSNHoodUserToolBase *self, void *, uint32_t tileX, uint32_t tileY);
    static void __fastcall ClampVertex(cTSNHoodUserToolBase *self, void *, int32_t *vx, int32_t *vy);
    static bool __fastcall PickLot(cTSNHoodUserToolBase *self, void *, const int32_t *screenPos, int32_t *outLotId);
    static bool __fastcall PickLotWithName(cTSNHoodUserToolBase *self, void *, const int32_t *screenPos,
                                           int32_t *outLotId, cIGZString *outName);
    static bool __fastcall PickOccupant(cTSNHoodUserToolBase *self, void *, const int32_t *screenPos,
                                        cIGZUnknown **outOccupant);
    static void __fastcall ShowTooltip(cTSNHoodUserToolBase *self, void *, cIGZString *text, const int32_t *area,
                                       uint32_t flags);
    static void __fastcall HideTooltip(cTSNHoodUserToolBase *self, void *);
    static bool __fastcall PickGround(cTSNHoodUserToolBase *self, void *, int32_t screenX, int32_t screenY,
                                      float *outWorldXY);
    static void __fastcall SetSelectionHighlight(cTSNHoodUserToolBase *self, void *, const int32_t *rect,
                                                 float heightOffset, const cRZString *styleName);
    static void __fastcall ClearSelectionHighlight(cTSNHoodUserToolBase *self, void *);
    static void __fastcall AddLotHighlight(cTSNHoodUserToolBase *self, void *, int32_t lotId,
                                           const cRZString *styleName);
    static void __fastcall RemoveLotHighlight(cTSNHoodUserToolBase *self, void *, int32_t lotId);
    static void __fastcall ClearAllLotHighlights(cTSNHoodUserToolBase *self, void *);
};
