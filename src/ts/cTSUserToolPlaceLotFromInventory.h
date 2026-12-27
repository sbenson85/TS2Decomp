#pragma once
#include "ts/cITSPlaceNewLot.h"
#include "ts/cTSUserToolPlaceLotBase.h"

#include <cstddef>
#include <cstdint>

class cIGZString;
class cITSBaseLotInfo;
class cITSLotCatalog;
class cITSLotInfo;
class cRZString;

// cTSUserToolPlaceLotFromInventory (vtable 0xdeb0d4 +0 [44 slots], 0xdeb188 +0xe8 [9 slots], 0x12c bytes):
// neighbourhood tool for placing an existing packaged lot (with optional household) from the lot catalog onto the
// terrain grid.
// QueryInterface (0x6ac530), Release stub (0x6ac743 -> 0x60e708), and the +0xe8 adjustor thunks (0x6ac55d, 0x6abf81,
// 0x6ac748, 0x6ace3e, 0x6ad58e, 0x6ad51f) are folded/compiler-emitted and are not hooked.
class cTSUserToolPlaceLotFromInventory : public cTSUserToolPlaceLotBase, public cITSPlaceNewLot {
public:
    static constexpr uint32_t kVTable = 0xdeb0d4;         // 44 slots
    static constexpr uint32_t kPlaceNewVTable = 0xdeb188; // 9 slots at +0xe8
    static constexpr uint32_t kClassId = 0x4c0bf6de;

    cTSUserToolPlaceLotFromInventory();           // 0x6ac8b8
    ~cTSUserToolPlaceLotFromInventory() override; // 0x6ac931 (deleting dtor slot 16: 0x6ac9ab)

    // 0x6acb51 (__cdecl): COM factory allocating 0x12c bytes.
    static cTSUserToolPlaceLotFromInventory *__cdecl Create();

    // cIGZUnknown (folded QI 0x6ac530 + inherited AddRef/Release)
    bool QueryInterface(uint32_t iid, void **out) override; // 0: folded 0x6ac530 (unhooked)
    uint32_t AddRef() override { return cTSNHoodUserToolBase::AddRef(); }
    uint32_t Release() override { return cTSNHoodUserToolBase::Release(); }

    // Overridden cITSUserTool / cTSUserToolPlaceLotBase / cITSPlaceNewLot slots
    bool Init(uint32_t a1) override;                                // +0 slot 4: 0x6acca9 (+0xe8 slot 3 thunk: 0x6ace3e)
    bool Shutdown() override;                                       // +0 slot 5: 0x6ad52a (+0xe8 slot 4 thunk: 0x6ad58e)
    uint32_t UnidentifiedSlot10(uint32_t a1, uint32_t a2) override; // +0 slot 10: 0x6acefa
    void UnidentifiedSlot13() override;                             // +0 slot 13: 0x6ad172
    uint32_t UnidentifiedSlot15() override;                         // +0 slot 15: 0x6acb86
    void OnLeftDown(const float *worldXY) override;                 // +0 slot 29: 0x6acf71
    void OnLeftUp(const float *worldXY) override;                   // +0 slot 30: 0x6ad047
    void OnHoverMove(const float *worldXY) override;                // +0 slot 31: 0x6acfeb
    void OnDragMove(const float *worldXY) override;                 // +0 slot 32: 0x6acf99

    // cITSPlaceNewLot own virtuals (+0xe8 slots 5..8)
    void SetLotOrigin(int32_t tileX, int32_t tileY) override;               // +0xe8 slot 5: 0x6ad4e0
    void SetLotRotation(int32_t rotation) override;                         // +0xe8 slot 6: 0x6ad49d (thunk: 0x6ad51f)
    bool CanPlaceNewLot() override;                                         // +0xe8 slot 7: 0x6ace49
    bool PlaceNewLot(const cIGZString *name, uint32_t lotType) override;    // +0xe8 slot 8: 0x6ad1ab

    // Private helpers
    void CreatePreviewLot();                                // 0x6ac9cd
    bool GenerateUniqueLotName(cRZString *outName);         // 0x6acb8c
    void ComputePlacementRect(int32_t *outRect) const;      // 0x6acc2a
    bool PlaceInventoryLot(const cIGZString *lotName);      // 0x6ad1e1
    void RemovePreviewLot();                                // 0x6ad470
    void UpdatePlacementPreview();                          // 0x6ad599

    bool mPlaceInvInitialized;      // +0xec (cleared in ctor, set in Init)
    int32_t mTileX;                 // +0xf0 (uninitialized in ctor)
    int32_t mTileY;                 // +0xf4 (uninitialized in ctor)
    int32_t mLotWidth;              // +0xf8 (uninitialized in ctor)
    int32_t mLotDepth;              // +0xfc (uninitialized in ctor)
    uint32_t mCatalogIndex;         // +0x100 (uninitialized in ctor)
    bool mPlacementValid;           // +0x104 (cleared in ctor & CreatePreviewLot)
    float mDragStartWorldXY[2];     // +0x108 (uninitialized in ctor)
    bool mDraggingRotation;         // +0x110 (cleared in ctor, Init, OnLeftUp)
    bool mPlacingDelayActive;       // +0x111 (cleared in ctor & slot 13, set in OnLeftUp)
    int32_t mPlacingDelayTicks;     // +0x114 (cleared in ctor & OnLeftUp, incremented in slot 13)
    bool mPlacingLot;               // +0x118 (cleared in ctor)
    bool mPermanentList;            // +0x119 (cleared in ctor, set in Init)
    bool mHasFamily;                // +0x11a (cleared in ctor, set in Init)
    int32_t mRotation;              // +0x11c (uninitialized in ctor)
    cITSBaseLotInfo *mBaseLotInfo;  // +0x120 (counted, cleared in ctor & Shutdown, released in dtor)
    cITSLotCatalog *mLotCatalog;    // +0x124 (counted, cleared in ctor & Shutdown, released in dtor)
    cITSLotInfo *mPreviewLot;       // +0x128 (counted, cleared in ctor & RemovePreviewLot, released in dtor)
};
static_assert(offsetof(cTSUserToolPlaceLotFromInventory, mPlaceInvInitialized) == 0xec, "mPlaceInvInitialized offset");
static_assert(offsetof(cTSUserToolPlaceLotFromInventory, mTileX) == 0xf0, "mTileX offset");
static_assert(offsetof(cTSUserToolPlaceLotFromInventory, mTileY) == 0xf4, "mTileY offset");
static_assert(offsetof(cTSUserToolPlaceLotFromInventory, mLotWidth) == 0xf8, "mLotWidth offset");
static_assert(offsetof(cTSUserToolPlaceLotFromInventory, mLotDepth) == 0xfc, "mLotDepth offset");
static_assert(offsetof(cTSUserToolPlaceLotFromInventory, mCatalogIndex) == 0x100, "mCatalogIndex offset");
static_assert(offsetof(cTSUserToolPlaceLotFromInventory, mPlacementValid) == 0x104, "mPlacementValid offset");
static_assert(offsetof(cTSUserToolPlaceLotFromInventory, mDragStartWorldXY) == 0x108, "mDragStartWorldXY offset");
static_assert(offsetof(cTSUserToolPlaceLotFromInventory, mDraggingRotation) == 0x110, "mDraggingRotation offset");
static_assert(offsetof(cTSUserToolPlaceLotFromInventory, mPlacingDelayActive) == 0x111, "mPlacingDelayActive offset");
static_assert(offsetof(cTSUserToolPlaceLotFromInventory, mPlacingDelayTicks) == 0x114, "mPlacingDelayTicks offset");
static_assert(offsetof(cTSUserToolPlaceLotFromInventory, mPlacingLot) == 0x118, "mPlacingLot offset");
static_assert(offsetof(cTSUserToolPlaceLotFromInventory, mPermanentList) == 0x119, "mPermanentList offset");
static_assert(offsetof(cTSUserToolPlaceLotFromInventory, mHasFamily) == 0x11a, "mHasFamily offset");
static_assert(offsetof(cTSUserToolPlaceLotFromInventory, mRotation) == 0x11c, "mRotation offset");
static_assert(offsetof(cTSUserToolPlaceLotFromInventory, mBaseLotInfo) == 0x120, "mBaseLotInfo offset");
static_assert(offsetof(cTSUserToolPlaceLotFromInventory, mLotCatalog) == 0x124, "mLotCatalog offset");
static_assert(offsetof(cTSUserToolPlaceLotFromInventory, mPreviewLot) == 0x128, "mPreviewLot offset");
static_assert(sizeof(cTSUserToolPlaceLotFromInventory) == 0x12c, "cTSUserToolPlaceLotFromInventory size");

struct cTSUserToolPlaceLotFromInventoryAdapters {
    static cTSUserToolPlaceLotFromInventory *__fastcall Construct(cTSUserToolPlaceLotFromInventory *self, void *);
    static void __fastcall Destruct(cTSUserToolPlaceLotFromInventory *self, void *);
    static cTSUserToolPlaceLotFromInventory *__fastcall DeletingDestructor(cTSUserToolPlaceLotFromInventory *self,
                                                                           void *, uint32_t flags);
    static bool __fastcall Init(cTSUserToolPlaceLotFromInventory *self, void *, uint32_t a1);
    static bool __fastcall Shutdown(cTSUserToolPlaceLotFromInventory *self, void *);
    static uint32_t __fastcall UnidentifiedSlot10(cTSUserToolPlaceLotFromInventory *self, void *, uint32_t a1,
                                                  uint32_t a2);
    static void __fastcall UnidentifiedSlot13(cTSUserToolPlaceLotFromInventory *self, void *);
    static uint32_t __fastcall UnidentifiedSlot15(cTSUserToolPlaceLotFromInventory *self, void *);
    static void __fastcall OnLeftDown(cTSUserToolPlaceLotFromInventory *self, void *, const float *worldXY);
    static void __fastcall OnLeftUp(cTSUserToolPlaceLotFromInventory *self, void *, const float *worldXY);
    static void __fastcall OnHoverMove(cTSUserToolPlaceLotFromInventory *self, void *, const float *worldXY);
    static void __fastcall OnDragMove(cTSUserToolPlaceLotFromInventory *self, void *, const float *worldXY);
    static void __fastcall SetLotOrigin(cITSPlaceNewLot *face, void *, int32_t tileX, int32_t tileY);
    static void __fastcall SetLotRotation(cTSUserToolPlaceLotFromInventory *self, void *, int32_t rotation);
    static bool __fastcall CanPlaceNewLot(cITSPlaceNewLot *face, void *);
    static bool __fastcall PlaceNewLot(cITSPlaceNewLot *face, void *, const cIGZString *name, uint32_t lotType);
    static void __fastcall CreatePreviewLot(cTSUserToolPlaceLotFromInventory *self, void *);
    static bool __fastcall GenerateUniqueLotName(cTSUserToolPlaceLotFromInventory *self, void *, cRZString *outName);
    static void __fastcall ComputePlacementRect(cTSUserToolPlaceLotFromInventory *self, void *, int32_t *outRect);
    static bool __fastcall PlaceInventoryLot(cTSUserToolPlaceLotFromInventory *self, void *,
                                             const cIGZString *lotName);
    static void __fastcall RemovePreviewLot(cTSUserToolPlaceLotFromInventory *self, void *);
    static void __fastcall UpdatePlacementPreview(cTSUserToolPlaceLotFromInventory *self, void *);
};
