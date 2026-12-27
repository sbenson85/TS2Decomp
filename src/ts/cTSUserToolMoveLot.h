#pragma once
#include "rz/cRZString.h"
#include "ts/cTSUserToolPlaceLotBase.h"

#include <cstddef>
#include <cstdint>

class cITSLotInfo;

// cTSUserToolMoveLot (vtable 0xdeb1d4, 44 slots, 0x12c bytes): neighbourhood tool for moving and rotating an existing lot.
class cTSUserToolMoveLot : public cTSUserToolPlaceLotBase {
public:
    static constexpr uint32_t kVTable = 0xdeb1d4; // 44 slots
    static constexpr uint32_t kClassId = 0x8c152f90;

    cTSUserToolMoveLot();           // 0x6ad636
    ~cTSUserToolMoveLot() override; // 0x6ad685 (deleting dtor slot 16: 0x6ad6de)

    // 0x6adc40 (__cdecl): COM factory allocating 0x12c bytes.
    static cTSUserToolMoveLot *__cdecl Create();

    // Overridden cITSUserTool / cTSUserToolPlaceLotBase slots
    bool Init(uint32_t a1) override;                                     // 4: 0x6adcfd
    bool Shutdown() override;                                            // 5: 0x6adff4
    uint32_t UnidentifiedSlot10(uint32_t a1, uint32_t a2) override;      // 10: 0x6ade02
    uint32_t UnidentifiedSlot15() override;                              // 15: 0x6adc75
    uint32_t OnMouseEventInternal(uint32_t flags, uint32_t eventType,
                                  const int32_t *pos) override;          // 17: 0x6adec8

    // Private helpers
    void OnLeftDown(const int32_t *pos);                                 // 0x6ad700
    void OnMouseMove(const int32_t *pos);                                // 0x6ad759
    void OnLeftUp(const int32_t *pos);                                   // 0x6ad86a
    void RefreshPreview();                                               // 0x6adb89
    void ComputeTargetRect(int32_t *outRect) const;                      // 0x6adc7b
    bool CanPlaceRotatedLot(const int32_t *rect);                        // 0x6add16
    bool IsLotMovable(int32_t lotId) const;                              // 0x6adddd
    void PostCurrentLotState() const;                                    // 0x6adf03
    void UpdateRotationDrag(const int32_t *pos);                         // 0x6adf57

    bool mMoveInitialized;          // +0xe8 (cleared in ctor, set in Init)
    bool mMovingLot;                // +0xe9
    bool mRotatingLot;              // +0xea
    bool mHoverLotMovable;          // +0xeb
    bool mPlacementValid;           // +0xec
    cRZString mHoveredLotName;      // +0xf0 (0x20 bytes)
    int32_t mLotId;                 // +0x110 (uninitialized in ctor)
    cITSLotInfo *mSelectedLot;      // +0x114 (counted; released in dtor if non-null)
    int32_t mTargetOrigin[2];       // +0x118 (uninitialized in ctor)
    int32_t mTargetRotation;        // +0x120 (uninitialized in ctor)
    float mRotateStartWorldXY[2];   // +0x124 (uninitialized in ctor)
};
static_assert(offsetof(cTSUserToolMoveLot, mMoveInitialized) == 0xe8, "mMoveInitialized offset");
static_assert(offsetof(cTSUserToolMoveLot, mMovingLot) == 0xe9, "mMovingLot offset");
static_assert(offsetof(cTSUserToolMoveLot, mRotatingLot) == 0xea, "mRotatingLot offset");
static_assert(offsetof(cTSUserToolMoveLot, mHoverLotMovable) == 0xeb, "mHoverLotMovable offset");
static_assert(offsetof(cTSUserToolMoveLot, mPlacementValid) == 0xec, "mPlacementValid offset");
static_assert(offsetof(cTSUserToolMoveLot, mHoveredLotName) == 0xf0, "mHoveredLotName offset");
static_assert(offsetof(cTSUserToolMoveLot, mLotId) == 0x110, "mLotId offset");
static_assert(offsetof(cTSUserToolMoveLot, mSelectedLot) == 0x114, "mSelectedLot offset");
static_assert(offsetof(cTSUserToolMoveLot, mTargetOrigin) == 0x118, "mTargetOrigin offset");
static_assert(offsetof(cTSUserToolMoveLot, mTargetRotation) == 0x120, "mTargetRotation offset");
static_assert(offsetof(cTSUserToolMoveLot, mRotateStartWorldXY) == 0x124, "mRotateStartWorldXY offset");
static_assert(sizeof(cTSUserToolMoveLot) == 0x12c, "cTSUserToolMoveLot size");

struct cTSUserToolMoveLotAdapters {
    static cTSUserToolMoveLot *__fastcall Construct(cTSUserToolMoveLot *self, void *);
    static void __fastcall Destruct(cTSUserToolMoveLot *self, void *);
    static cTSUserToolMoveLot *__fastcall DeletingDestructor(cTSUserToolMoveLot *self, void *, uint32_t flags);
    static bool __fastcall Init(cTSUserToolMoveLot *self, void *, uint32_t a1);
    static bool __fastcall Shutdown(cTSUserToolMoveLot *self, void *);
    static uint32_t __fastcall UnidentifiedSlot10(cTSUserToolMoveLot *self, void *, uint32_t a1, uint32_t a2);
    static uint32_t __fastcall UnidentifiedSlot15(cTSUserToolMoveLot *self, void *);
    static uint32_t __fastcall OnMouseEventInternal(cTSUserToolMoveLot *self, void *, uint32_t flags,
                                                    uint32_t eventType, const int32_t *pos);
    static void __fastcall OnLeftDown(cTSUserToolMoveLot *self, void *, const int32_t *pos);
    static void __fastcall OnMouseMove(cTSUserToolMoveLot *self, void *, const int32_t *pos);
    static void __fastcall OnLeftUp(cTSUserToolMoveLot *self, void *, const int32_t *pos);
    static void __fastcall RefreshPreview(cTSUserToolMoveLot *self, void *);
    static void __fastcall ComputeTargetRect(cTSUserToolMoveLot *self, void *, int32_t *outRect);
    static bool __fastcall CanPlaceRotatedLot(cTSUserToolMoveLot *self, void *, const int32_t *rect);
    static bool __fastcall IsLotMovable(cTSUserToolMoveLot *self, void *, int32_t lotId);
    static void __fastcall PostCurrentLotState(cTSUserToolMoveLot *self, void *);
    static void __fastcall UpdateRotationDrag(cTSUserToolMoveLot *self, void *, const int32_t *pos);
};
