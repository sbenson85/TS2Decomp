#pragma once
#include "game/owned.h"
#include "gz/cGZPersistResourceFactory.h"

#include <cstddef>
#include <cstdint>

// cRZStringResourceFactory: persist resource factory for cRZStringResource, 0x10 bytes, /O2.
// Primary vtable 0xe5ffdc (12 slots), derives directly from cGZPersistResourceFactory. No fields of its own.
// Slot 7 (0x9b3010, shared_vf_9b3010) is a cross-family folded deleting destructor differing from base 0x9b6080;
// overridden natively in our vtable (unhooked).
class cRZStringResourceFactory : public cGZPersistResourceFactory {
public:
    static constexpr uint32_t kVTable = 0xe5ffdc;
    static constexpr uint32_t kStringIid = 0x089b7dc8;

    static const void *OwnVTable();

    cRZStringResourceFactory() = default;
    ~cRZStringResourceFactory() override; // slot 7, folded 0x9b3010 (unhooked)
    static cGZPersistResourceFactory *__cdecl Create(); // 0x9b3140: a new one, not counted (the COM director's class 0x00436eb4)

    bool CreateResource(uint32_t type, uint32_t riid, void **out) override;                     // slot 9, 0x9b6330
    bool ReadRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record) override; // slot 10, 0x9b6400
    bool WriteRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record) override; // slot 11, 0x9b6450
};

static_assert(sizeof(cRZStringResourceFactory) == 0x10, "cRZStringResourceFactory layout");

extern "C" const OwnedVTable ts2_cRZStringResourceFactory_vftable;
inline const void *cRZStringResourceFactory::OwnVTable() { return &ts2_cRZStringResourceFactory_vftable; }

// RVA hook entry points (src/hook/tables/cRZStringResourceFactory.cpp).
struct cRZStringResourceFactoryAdapters {
    using Self = cRZStringResourceFactory;

    static bool __fastcall CreateResource(Self *self, void *, uint32_t type, uint32_t riid, void **out);
    static bool __fastcall ReadRecord(Self *self, void *, cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record);
    static bool __fastcall WriteRecord(Self *self, void *, cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record);
};
