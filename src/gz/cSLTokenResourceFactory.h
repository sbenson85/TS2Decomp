#pragma once
#include "game/owned.h"
#include "gz/cGZPersistResourceFactory.h"

#include <cstdint>

// cSLTokenResourceFactory (vtable 0xe606b4, 0x10 bytes, no fields of its own): the persist resource factory for every
// resource that stores itself as tokens (cIGZPersistTokenResource). The class factories make the resources; this one
// puts a cSLTokenRecord between them and the serial record. RVAs are 1.18.0.187.
class cSLTokenResourceFactory : public cGZPersistResourceFactory {
public:
    static constexpr uint32_t kVTable = 0xe606b4;
    static const void *OwnVTable();

    // 0x9b31e0: the class's creator, which the GZ COM director registers. The factory has no reference yet.
    static cSLTokenResourceFactory *__cdecl Create();

    cSLTokenResourceFactory() = default;           // 0x9b9b60
    ~cSLTokenResourceFactory() override = default; // slot 7, 0x9b9f70

    bool CreateResource(uint32_t type, uint32_t riid, void **out) override;                     // slot 9, 0x9ba640
    bool ReadRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record) override; // slot 10, 0x9bbae0
    bool WriteRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record) override; // slot 11, 0x9bbb80
    // The type id the record starts with (see cSLTokenRecord), 0 when it has none.
    virtual uint32_t ReadTypeId(ifaces::cIGZPersistDBSerialRecord *record); // slot 12, 0x9bb5b0
};
static_assert(sizeof(cSLTokenResourceFactory) == 0x10, "cSLTokenResourceFactory layout");

extern "C" const OwnedVTable ts2_cSLTokenResourceFactory_vftable;
inline const void *cSLTokenResourceFactory::OwnVTable() { return &ts2_cSLTokenResourceFactory_vftable; }

// RVA hook entry points (src/hook/tables/cSLToken.cpp).
struct cSLTokenResourceFactoryAdapters {
    using Self = cSLTokenResourceFactory;

    static Self *__fastcall Construct(void *memory);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall CreateResource(Self *self, void *, uint32_t type, uint32_t riid, void **out);
    static bool __fastcall ReadRecord(Self *self, void *, cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record);
    static bool __fastcall WriteRecord(Self *self, void *, cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record);
    static uint32_t __fastcall ReadTypeId(Self *self, void *, ifaces::cIGZPersistDBSerialRecord *record);
};
