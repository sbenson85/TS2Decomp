#pragma once
#include "game/owned.h"
#include "gz/cGZPersistResourceFactory.h"

#include <cstddef>
#include <cstdint>

class cIGZPersistDBSerialRecord;

// cIGZCursorResourceFactory (interface id 0x08696779): cursor factory face (+0x10 of cRZCursorResourceFactory,
// vtable 0xe61528, 4 slots). RVAs are 1.18.0.187.
class cIGZCursorResourceFactory : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x08696779;

    virtual bool LoadFromSerialRecord(void **out, cIGZPersistDBSerialRecord *record) = 0; // slot 3, 0x9c4fb0
};

// cRZCursorResourceFactory: persist resource factory for cRZCursorResource (type 0x686aa4b0), 0x14 bytes, /O2.
// Faces in RTTI order: cGZPersistResourceFactory at +0 (vtable 0xe614f4, 12 slots), cIGZCursorResourceFactory at +0x10
// (vtable 0xe61528, 4 slots). No fields of its own.
class cRZCursorResourceFactory : public cGZPersistResourceFactory, public cIGZCursorResourceFactory {
public:
    static constexpr uint32_t kVTable = 0xe614f4;
    static constexpr uint32_t kFactoryFaceVTable = 0xe61528;

    static const void *OwnVTable();
    static const void *OwnFactoryFaceVTable();

    cRZCursorResourceFactory() = default; // 0x9c4980
    ~cRZCursorResourceFactory() override; // slot 7, deleting destructor 0x9c49f0
    static cGZPersistResourceFactory *__cdecl Create(); // 0x9b3480: a new one, not counted (the COM director's class 0xc8696797)

    // cGZPersistResourceFactory (primary face at +0)
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x9c50d0
    uint32_t AddRef() override { return cGZPersistResourceFactory::AddRef(); }
    uint32_t Release() override { return cGZPersistResourceFactory::Release(); }
    bool CreateResource(uint32_t type, uint32_t riid, void **out) override;                              // slot 9, 0x9c4a10
    bool ReadRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record) override;          // slot 10, 0x9c5110

    // cIGZCursorResourceFactory (face at +0x10)
    bool LoadFromSerialRecord(void **out, cIGZPersistDBSerialRecord *record) override; // slot 3, 0x9c4fb0
};

static_assert(sizeof(cRZCursorResourceFactory) == 0x14, "cRZCursorResourceFactory layout");

extern "C" const OwnedVTable ts2_cRZCursorResourceFactory_vftable;
extern "C" const OwnedVTable ts2_cRZCursorResourceFactory_factory_vftable;
inline const void *cRZCursorResourceFactory::OwnVTable() { return &ts2_cRZCursorResourceFactory_vftable; }
inline const void *cRZCursorResourceFactory::OwnFactoryFaceVTable() { return &ts2_cRZCursorResourceFactory_factory_vftable; }

// RVA hook entry points (src/hook/tables/cRZCursorResource.cpp).
struct cRZCursorResourceFactoryAdapters {
    using Self = cRZCursorResourceFactory;
    using Face = cIGZCursorResourceFactory;

    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall CreateResource(Self *self, void *, uint32_t type, uint32_t riid, void **out);
    static bool __fastcall ReadRecord(Self *self, void *, cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record);
    static bool __fastcall LoadFromSerialRecord(Face *face, void *, void **out, cIGZPersistDBSerialRecord *record);
};
