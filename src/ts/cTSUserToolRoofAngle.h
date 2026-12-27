#pragma once
// The tool that gives a roof another slope. RVAs are 1.18.0.187.
#include "gz/cRZAutoRefCount.h"
#include "ts/cTSUserToolEyedropper.h"
#include "ts/cTSUserToolUndoableRoofAngle.h"

#include <cstddef>
#include <cstdint>

// The style of the tooltip that tells why a roof cannot have the slope.
TS2_OWNED_STATIC(int32_t, 10dd3d4);

// cTSUserToolRoofAngle (vtable 0xdeba2c, 61 slots; 0xc4 bytes): an eyedropper that takes roofs only. A click gives the roof the
// slope the tool was chosen with, unless its type does not go so steep, or so flat.
class cTSUserToolRoofAngle : public cTSUserToolEyedropper {
public:
    static constexpr uint32_t kClassId = 0x95bfcd91;
    static constexpr uint32_t kVTable = 0xdeba2c;

    cTSUserToolRoofAngle();                    // 0x6b532f
    ~cTSUserToolRoofAngle() noexcept override; // 0x6b537a (deleting 0x6b53c6)

    static cIGZUnknown *__cdecl Create(); // 0x6b53f8: the COM director's factory: new, uncounted

    // 4 (0x6b5437): `a1` is a cIGZVariant with the slope, rise over run. False without one.
    bool Init(uint32_t a1) override;
    bool Shutdown() override;                                                         // 5: 0x6b55ce
    uint32_t UnidentifiedSlot15() override;                                           // 15: 0x6b542d: the class id
    void OnActivateTool() override;                                                   // 38: 0x6b53e8
    void OnEventUp(const int32_t *pos) override;                                      // 44: 0x6b546f
    void OnDeactivateTool() override;                                                 // 49: 0x6b53f0
    void UpdateTarget(int32_t x, int32_t y) override;                                 // 55: 0x6b55ed: nothing is highlighted
    void ShowTargetName() override {}                                                 // 56: folded 0x140fe0
    bool TakesUnlistedPatterns() override { return true; }                            // 57: folded 0x144910
    bool PickOther(const int32_t *point, float distance, uint32_t *kind) override;    // 58: 0x6b560b
    uint32_t ToolCursor() override { return kRoofAngleCursor; }                       // 59: 0x6b5433 (4 bytes)
    bool TakesUnsoldObjects() override { return true; }                               // 60: folded 0x144910

    // ---- the steps of those ----

    // 0x6b55bd (ret 4)
    void SetSlope(float slope);
    // 0x6b5830: gives the roof the slope, on an undo record.
    void ChangeRoof();
    // 0x6b5765 (ret 8): the tooltip that the type has no other slope, or only one steeper or flatter than `degrees`.
    void ShowRefusal(uint32_t text, int32_t degrees);

private:
    static constexpr uint32_t kRoofAngleCursor = 0x3d;

public:
    float mSlope;                                          // +0xa8
    int32_t mRoofId;                                       // +0xac: the target's
    cRZAutoRefCount<cTSUserToolUndoableRoofAngle> mRecord; // +0xb0
    nTSWorld::WorldPoint mRoofPoint;                       // +0xb4: where the mouse is on it
    int32_t mUnidentifiedC0;                               // +0xc0 UNKNOWN: 0x6b532f sets it to -1, nothing reads it
};
static_assert(offsetof(cTSUserToolRoofAngle, mSlope) == 0xa8, "mSlope offset");
static_assert(offsetof(cTSUserToolRoofAngle, mRoofId) == 0xac, "mRoofId offset");
static_assert(offsetof(cTSUserToolRoofAngle, mRecord) == 0xb0, "mRecord offset");
static_assert(offsetof(cTSUserToolRoofAngle, mRoofPoint) == 0xb4, "mRoofPoint offset");
static_assert(offsetof(cTSUserToolRoofAngle, mUnidentifiedC0) == 0xc0, "mUnidentifiedC0 offset");
static_assert(sizeof(cTSUserToolRoofAngle) == 0xc4, "cTSUserToolRoofAngle size");
