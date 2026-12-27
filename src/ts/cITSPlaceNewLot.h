#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZString;

// cITSPlaceNewLot (iid 0x8c48790e, 9 slots): secondary interface on lot-placement user tools (+0xe8 on
// cTSUserToolPlaceNewLot, vtable 0xdeb054).
class cITSPlaceNewLot : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x8c48790e;

    virtual bool Init(uint32_t a1) = 0;                                         // 3 (thunk -> primary slot 4)
    virtual bool Shutdown() = 0;                                                // 4 (thunk -> primary slot 5)
    virtual void SetLotOrigin(int32_t tileX, int32_t tileY) = 0;                // 5 (0x6ac753, ret 8)
    virtual void SetLotRotation(int32_t rotation) = 0;                          // 6 (0x6ac775, ret 4)
    virtual bool CanPlaceNewLot() = 0;                                          // 7 (0x6ac073, ret 0)
    virtual bool PlaceNewLot(const cIGZString *name, uint32_t lotType) = 0;     // 8 (0x6ac317, ret 8)
};
