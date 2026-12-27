#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cITSBusinessInfo;
class cITSNeighbor;
namespace ifaces {
class cITSPerson;
} // namespace ifaces

// The business of one lot (iid 0xf0985fbf, 11 slots; COM class 0xf0985fc6, cTSBusinessObject, whose RVAs these are). It
// has no lot at first.
class cITSBusinessObject : public cIGZUnknown {
public:
    static constexpr uint32_t kClassId = 0xf0985fc6;
    static constexpr uint32_t kIid = 0xf0985fbf;

    virtual bool IsLoaded() = 0;                                 // slot 3, folded 0x17da80: it has a business
    virtual int32_t GetLotNumber() = 0;                          // slot 4, folded 0x147a30
    virtual int32_t GetOwnerId() = 0;                            // slot 5, 0x47dbe0: the neighbour who owns the lot; 0 without one
    virtual cITSBusinessInfo *GetBusinessInfo() = 0;             // slot 6, folded 0x46390: not counted
    virtual bool IsEmployee(ifaces::cITSPerson *person) = 0;     // slot 7, 0x47dca0
    virtual bool IsNeighborEmployee(cITSNeighbor *neighbor) = 0; // slot 8, 0x47dc60
    virtual bool Load(int32_t lotNumber) = 0;                    // slot 9, 0x47dbf0: false when the lot has no business
    virtual void Unload() = 0;                                   // slot 10, 0x47db20
};
