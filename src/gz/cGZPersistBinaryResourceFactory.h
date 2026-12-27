#pragma once
#include "gz/cGZPersistResourceFactory.h"

#include <cstdint>

// cGZPersistBinaryResourceFactory: the persist factory of records kept as raw bytes (cGZPersistBinaryResource), 0x10 bytes:
// cGZPersistResourceFactory with no members of its own. Vtable 0xe60e4c (12 slots): it replaces 5 Read, 6 Write, 7 the
// deleting destructor and 9 CreateResource; the rest are the base's. The record is read and written as one block, so the
// base's serial-record slots 10 / 11 stay unused. Lane 261217h (standalone shape). RVAs 1.18.0.187.
//
// Its one builder is Create (0x9b3050, cGZResManCOMDirector's class table), hooked as the constructor is: every factory in the
// game carries our vtable.
class cGZPersistBinaryResourceFactory : public cGZPersistResourceFactory {
public:
    static constexpr uint32_t kVTable = 0xe60e4c; // the game's
    static const void *OwnVTable();               // ours: the word our constructor stores

    cGZPersistBinaryResourceFactory() = default;           // 0x9beb30
    ~cGZPersistBinaryResourceFactory() override = default; // slot 7, 0x9bebb0 (the scalar deleting destructor)
    static cGZPersistResourceFactory *__cdecl Create(); // 0x9b3050: a new one, not counted (the COM director's class 0x0a63df8c)

    bool Read(cIGZUnknown *resource, cIGZUnknown *record) override;         // slot 5, 0x9bed20
    bool Write(cIGZUnknown *resource, cIGZUnknown *record) override;        // slot 6, 0x9bee70
    bool CreateResource(uint32_t type, uint32_t riid, void **out) override; // slot 9, 0x9bebe0: the same for every type
};
static_assert(sizeof(cGZPersistBinaryResourceFactory) == 0x10);

// The compiler's vtable of the class, as a plain symbol.
extern "C" const uint8_t ts2_cGZPersistBinaryResourceFactory_vftable;
#pragma comment(linker, "/alternatename:_ts2_cGZPersistBinaryResourceFactory_vftable=??_7cGZPersistBinaryResourceFactory@@6B@")
inline const void *cGZPersistBinaryResourceFactory::OwnVTable() { return &ts2_cGZPersistBinaryResourceFactory_vftable; }

// The RVA hook's entry point (src/hook/tables/cGZPersistBinaryResourceFactory.cpp): the constructor's calling convention.
struct cGZPersistBinaryResourceFactoryAdapters {
    static cGZPersistBinaryResourceFactory *__fastcall Construct(void *memory, void *); // 0x9beb30
};
