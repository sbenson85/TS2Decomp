#pragma once
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZRefCount.h"
#include "ts/BusinessLotQueries.h"
#include "ts/cTSBusinessInfo.h"
#include "ui/cITSBusinessObject.h"

#include <cstddef>
#include <cstdint>

// cTSBusinessObject (0x20 bytes, the game's vtables 0xdca448 at +0 and 0xdca464 at +8): the business of one lot, for the
// windows and objects that show it: whose it is, who works there and its record (cTSBusinessInfo). COM class 0xf0985fc6, made
// only by the factory Create. Lane 261226g. RVAs are 1.18.0.187.
class cTSBusinessObject : public cRZUnknown, public cITSBusinessObject {
public:
    static constexpr uint32_t kVTable = 0xdca448; // the game's
    static constexpr uint32_t kBusinessVTable = 0xdca464;

    static cITSBusinessObject *__cdecl Create(); // 0x47db40: the COM factory, a new one, not counted

    cTSBusinessObject() = default;
    ~cTSBusinessObject() noexcept override = default; // +0 slot 3, 0x47daa0 (the scalar deleting destructor)

    bool QueryInterface(uint32_t riid, void **out) override;      // slot 0, 0x47dce0 (+8 thunk 0x47dd1f)
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }   // slot 1, folded
    uint32_t Release() override { return cRZUnknown::Release(); } // slot 2, folded

    // cITSBusinessObject (face at +8)
    bool IsLoaded() override { return static_cast<bool>(mInfo); }          // slot 3, folded 0x17da80
    int32_t GetLotNumber() override { return mLotNumber; }                 // slot 4, folded 0x147a30
    int32_t GetOwnerId() override;                                         // slot 5, 0x47dbe0
    cITSBusinessInfo *GetBusinessInfo() override { return mInfo.Get(); }   // slot 6, folded 0x46390
    bool IsEmployee(ifaces::cITSPerson *person) override;                  // slot 7, 0x47dca0
    bool IsNeighborEmployee(cITSNeighbor *neighbor) override;              // slot 8, 0x47dc60
    bool Load(int32_t lotNumber) override;                                 // slot 9, 0x47dbf0
    void Unload() override;                                                // slot 10, 0x47db20

    int32_t mLotNumber = 0;                  // +0x0c
    cRZAutoRefCount<cITSBusinessInfo> mInfo; // +0x10
    WageFactors mWageFactors;                // +0x14: read with the business; nothing in the class uses them
};
static_assert(offsetof(cTSBusinessObject, mLotNumber) == 0x0c);
static_assert(offsetof(cTSBusinessObject, mInfo) == 0x10);
static_assert(offsetof(cTSBusinessObject, mWageFactors) == 0x14);
static_assert(sizeof(cTSBusinessObject) == 0x20);
