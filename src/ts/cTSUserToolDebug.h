#pragma once
// cTSUserToolDebug (vtable 0xde8acc, 50 slots; 0x30 bytes): a developers' tool: a tooltip with all about the tile or the wall
// under the mouse. RVAs are 1.18.0.187.
#include "ts/UserTools.h"

#include <cstdint>

namespace worldstructure {
struct WallSegment;
}

class cTSUserToolDebug : public cTSUserToolOneButton {
public:
    static constexpr uint32_t kClassId = 0xc94fe367;
    static constexpr uint32_t kVTable = 0xde8acc;

    cTSUserToolDebug();                    // 0x6845f4
    ~cTSUserToolDebug() noexcept override; // 0x68462c (deleting 0x684637)

    static cIGZUnknown *__cdecl Create(); // 0x68465b: the COM director's factory: new, uncounted

    uint32_t UnidentifiedSlot15() override;        // 15: 0x68468d: the class id
    void OnEventMove(const int32_t *pos) override; // 45: 0x684693
    void OnDeactivateTool() override;              // 49: 0x684656

    // 0x6847a6 (ret 4) and 0x684c40 (ret 4)
    void DescribeTileAt(const GroundCursorPos &position);
    void DescribeWall(const worldstructure::WallSegment &wall);
};
static_assert(sizeof(cTSUserToolDebug) == 0x30, "cTSUserToolDebug size");
