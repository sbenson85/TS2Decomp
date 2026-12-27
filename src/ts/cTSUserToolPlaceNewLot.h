#pragma once
#include "game/owned.h"
#include "ts/cITSPlaceNewLot.h"
#include "ts/cTSUserToolPlaceLotBase.h"

#include <cstddef>
#include <cstdint>

struct cGZRect;

// SmoothingUnderNewLot globals owned by cTSUserToolPlaceNewLot (see standalone/owned_statics.cpp).
TS2_OWNED_STATIC(bool, 10dd190);     // .bss: false — SmoothingUnderNewLot loaded flag (0x6abfdc / 0x6ac568)
TS2_OWNED_STATIC(float, 102a558);    // .data: 2.0f — SmoothingTalusAngle (0x6ac568 / 0x6ac317)
TS2_OWNED_STATIC(uint32_t, 102a55c); // .data: 8u — NumberOfSmoothingPasses (0x6ac568 / 0x6ac317)

// cTSUserToolPlaceNewLot (vtable 0xdeafa0 +0 [44 slots], 0xdeb054 +0xe8 [9 slots], 0x130 bytes):
// neighbourhood tool for placing a new empty or beach lot onto the terrain grid.
// QueryInterface (0x6ac530) and the +0xe8 adjustor thunks (0x6ac55d, 0x6abf81, 0x6ac748, 0x6ac068, 0x6ac7d2) plus
// Release stub (0x6ac743) are folded/compiler-emitted and are not hooked. GetPlacementRect (0x6abfc7) is folded with
// cGZWinOutline::vf15 in the original binary and is likewise not hooked.
class cTSUserToolPlaceNewLot : public cTSUserToolPlaceLotBase, public cITSPlaceNewLot {
public:
    static constexpr uint32_t kVTable = 0xdeafa0;         // 44 slots
    static constexpr uint32_t kPlaceNewVTable = 0xdeb054; // 9 slots at +0xe8
    static constexpr uint32_t kClassId = 0x4be71e86;

    cTSUserToolPlaceNewLot();           // 0x6abee3
    ~cTSUserToolPlaceNewLot() override; // 0x6abf3f (deleting dtor slot 16: 0x6abf5f)

    // 0x6abf8c (__cdecl): COM factory allocating 0x130 bytes.
    static cTSUserToolPlaceNewLot *__cdecl Create();

    // cIGZUnknown (folded QI 0x6ac530 + inherited AddRef/Release)
    bool QueryInterface(uint32_t iid, void **out) override; // 0: folded 0x6ac530 (unhooked)
    uint32_t AddRef() override { return cTSNHoodUserToolBase::AddRef(); }
    uint32_t Release() override { return cTSNHoodUserToolBase::Release(); }

    // Overridden cITSUserTool / cTSUserToolPlaceLotBase / cITSPlaceNewLot slots
    bool Init(uint32_t a1) override;                              // +0 slot 4: 0x6abfdc (+0xe8 slot 3 thunk: 0x6ac068)
    bool Shutdown() override;                                     // +0 slot 5: 0x6ac795 (+0xe8 slot 4 thunk: 0x6ac7d2)
    uint32_t UnidentifiedSlot10(uint32_t a1, uint32_t a2) override; // +0 slot 10: 0x6ac10d
    uint32_t UnidentifiedSlot15() override;                       // +0 slot 15: 0x6abfc1
    void OnLeftDown(const float *worldXY) override;               // +0 slot 29: 0x6ac182
    void OnLeftUp(const float *worldXY) override;                 // +0 slot 30: 0x6ac238
    void OnHoverMove(const float *worldXY) override;              // +0 slot 31: 0x6ac1ee
    void OnDragMove(const float *worldXY) override;               // +0 slot 32: 0x6ac1a1

    // cITSPlaceNewLot own virtuals (+0xe8 slots 5..8)
    void SetLotOrigin(int32_t tileX, int32_t tileY) override;               // +0xe8 slot 5: 0x6ac753
    void SetLotRotation(int32_t rotation) override;                         // +0xe8 slot 6: 0x6ac775
    bool CanPlaceNewLot() override;                                         // +0xe8 slot 7: 0x6ac073
    bool PlaceNewLot(const cIGZString *name, uint32_t lotType) override;    // +0xe8 slot 8: 0x6ac317

    // Helpers
    static void __cdecl LoadSmoothingTunables();    // 0x6ac568
    void UpdatePlacementPreview();                  // 0x6ac7dd
    void GetPlacementRect(cGZRect *outRect) const;  // folded 0x6abfc7 (cGZWinOutline::vf15, unhooked)

    bool mPlaceNewInitialized;      // +0xec (cleared in ctor, set in Init)
    int32_t mLotWidth;              // +0xf0 (uninitialized in ctor)
    int32_t mLotDepth;              // +0xf4 (uninitialized in ctor)
    int32_t mTileX;                 // +0xf8 (uninitialized in ctor)
    int32_t mTileY;                 // +0xfc (uninitialized in ctor)
    int32_t mRotation;              // +0x100 (cleared in ctor & Init)
    int32_t mLotRect[4];            // +0x104 (uninitialized in ctor)
    int32_t mPlacementRect[4];      // +0x114 (cleared in ctor)
    float mDragStartWorldXY[2];     // +0x124 (uninitialized in ctor)
    bool mDraggingRotation;         // +0x12c (cleared in ctor & Init)
    bool mPlacingLot;               // +0x12d (cleared in ctor)
    bool mBeachLot;                 // +0x12e (set in Init for preset 16..19)
};
static_assert(offsetof(cTSUserToolPlaceNewLot, mPlaceNewInitialized) == 0xec, "mPlaceNewInitialized offset");
static_assert(offsetof(cTSUserToolPlaceNewLot, mLotWidth) == 0xf0, "mLotWidth offset");
static_assert(offsetof(cTSUserToolPlaceNewLot, mLotDepth) == 0xf4, "mLotDepth offset");
static_assert(offsetof(cTSUserToolPlaceNewLot, mTileX) == 0xf8, "mTileX offset");
static_assert(offsetof(cTSUserToolPlaceNewLot, mTileY) == 0xfc, "mTileY offset");
static_assert(offsetof(cTSUserToolPlaceNewLot, mRotation) == 0x100, "mRotation offset");
static_assert(offsetof(cTSUserToolPlaceNewLot, mLotRect) == 0x104, "mLotRect offset");
static_assert(offsetof(cTSUserToolPlaceNewLot, mPlacementRect) == 0x114, "mPlacementRect offset");
static_assert(offsetof(cTSUserToolPlaceNewLot, mDragStartWorldXY) == 0x124, "mDragStartWorldXY offset");
static_assert(offsetof(cTSUserToolPlaceNewLot, mDraggingRotation) == 0x12c, "mDraggingRotation offset");
static_assert(offsetof(cTSUserToolPlaceNewLot, mPlacingLot) == 0x12d, "mPlacingLot offset");
static_assert(offsetof(cTSUserToolPlaceNewLot, mBeachLot) == 0x12e, "mBeachLot offset");
static_assert(sizeof(cTSUserToolPlaceNewLot) == 0x130, "cTSUserToolPlaceNewLot size");

struct cTSUserToolPlaceNewLotAdapters {
    static cTSUserToolPlaceNewLot *__fastcall Construct(cTSUserToolPlaceNewLot *self, void *);
    static void __fastcall Destruct(cTSUserToolPlaceNewLot *self, void *);
    static cTSUserToolPlaceNewLot *__fastcall DeletingDestructor(cTSUserToolPlaceNewLot *self, void *, uint32_t flags);
    static bool __fastcall Init(cTSUserToolPlaceNewLot *self, void *, uint32_t a1);
    static bool __fastcall Shutdown(cTSUserToolPlaceNewLot *self, void *);
    static uint32_t __fastcall UnidentifiedSlot10(cTSUserToolPlaceNewLot *self, void *, uint32_t a1, uint32_t a2);
    static uint32_t __fastcall UnidentifiedSlot15(cTSUserToolPlaceNewLot *self, void *);
    static void __fastcall OnLeftDown(cTSUserToolPlaceNewLot *self, void *, const float *worldXY);
    static void __fastcall OnLeftUp(cTSUserToolPlaceNewLot *self, void *, const float *worldXY);
    static void __fastcall OnHoverMove(cTSUserToolPlaceNewLot *self, void *, const float *worldXY);
    static void __fastcall OnDragMove(cTSUserToolPlaceNewLot *self, void *, const float *worldXY);
    static void __fastcall SetLotOrigin(cITSPlaceNewLot *face, void *, int32_t tileX, int32_t tileY);
    static void __fastcall SetLotRotation(cITSPlaceNewLot *face, void *, int32_t rotation);
    static bool __fastcall CanPlaceNewLot(cITSPlaceNewLot *face, void *);
    static bool __fastcall PlaceNewLot(cITSPlaceNewLot *face, void *, const cIGZString *name, uint32_t lotType);
    static void __fastcall UpdatePlacementPreview(cTSUserToolPlaceNewLot *self, void *);
};
