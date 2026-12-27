#pragma once
// cTSUserToolSelectSim (vtable 0xde92bc, 38 slots; 0x1c bytes): a click on a Sim has the player control them.
// RVAs are 1.18.0.187.
#include "ts/UserTools.h"

#include <cstdint>

class cTSUserToolSelectSim : public cTSUserToolBase {
public:
    static constexpr uint32_t kClassId = 0x8946cbb1;
    static constexpr uint32_t kVTable = 0xde92bc;

    cTSUserToolSelectSim();                    // 0x68b4b7
    ~cTSUserToolSelectSim() noexcept override; // 0x68b4cf (deleting 0x68b4da)

    static cIGZUnknown *__cdecl Create(); // 0x68b4f9: the COM director's factory: new, uncounted

    uint32_t UnidentifiedSlot15() override; // 15: 0x68b52b: the class id
    // 17: 0x68b531: true when a Sim was clicked, controlled or not.
    uint32_t OnMouseEventInternal(uint32_t flags, uint32_t eventType, const int32_t *pos) override;
};
static_assert(sizeof(cTSUserToolSelectSim) == 0x1c, "cTSUserToolSelectSim size");
