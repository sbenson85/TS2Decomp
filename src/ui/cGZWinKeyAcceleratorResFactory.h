#pragma once
#include "game/owned.h"
#include "gz/cGZPersistResourceFactory.h"

#include <cstddef>
#include <cstdint>

// cGZWinKeyAcceleratorResFactory (RVAs 1.18.0.187, COM class 0x42e411c2): the persist resource factory of the key
// accelerator tables (record type 0xa2e3d533): makes cRZWinKeyAcceleratorRes objects and has them read or write their
// record. 0x10 bytes (cGZPersistResourceFactory's layout, no fields of its own), vtable 0xe60010, 12 slots. The factory is
// the only code that builds one. Slot 7 is the folded deleting destructor 0x9b3010, ours only in our table.
class cGZWinKeyAcceleratorResFactory : public cGZPersistResourceFactory {
public:
    static constexpr uint32_t kVTable = 0xe60010;
    static constexpr uint32_t kResourceType = 0xa2e3d533;
    static const void *OwnVTable();

    cGZWinKeyAcceleratorResFactory() = default;
    ~cGZWinKeyAcceleratorResFactory() override; // slot 7, folded 0x9b3010

    static cGZWinKeyAcceleratorResFactory *__cdecl Create(); // 0x9b3190: the COM director's factory

    // Slot 9, 0x9bd3c0: a new resource, asked for `riid`; null and false for any other type.
    bool CreateResource(uint32_t type, uint32_t riid, void **out) override;
    // Slots 10 and 11, 0x9bd6f0 and 0x9beb10: `resource` is a cRZWinKeyAcceleratorRes, by its resource face.
    bool ReadRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record) override;
    bool WriteRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record) override;
};
static_assert(sizeof(cGZWinKeyAcceleratorResFactory) == 0x10, "new 0x10 in the factory");

extern "C" const OwnedVTable ts2_cGZWinKeyAcceleratorResFactory_vftable;
inline const void *cGZWinKeyAcceleratorResFactory::OwnVTable() { return &ts2_cGZWinKeyAcceleratorResFactory_vftable; }
