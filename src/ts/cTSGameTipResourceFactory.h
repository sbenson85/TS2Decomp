#pragma once
#include "gz/cGZPersistResourceFactory.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZUnknown.h"

#include <cstddef>
#include <cstdint>

namespace ifaces {
class cIGZPersistDBSerialRecord;
} // namespace ifaces

// cTSGameTipResourceFactory (lane KX): the persist resource factory of the game tips (record type 0xb1827a47): creates
// cTSGameTip objects (src/ts/cTSGameTip.h) and has them read / write themselves (cIGZSerializable) on a record's stream.
// RTTI: cGZPersistResourceFactory, cIGZPersistResourceFactory, cIGZUnknown, all at +0 (vtable 0xeb76ac, 12 slots). 0x10
// bytes: vtable, reference count, lock (cGZPersistResourceFactory's layout; the class adds nothing). RVAs 1.18.0.187; /O2.
//
// Standalone shape (docs/standalone-shape.md): derives directly from cGZPersistResourceFactory, matching RTTI and layout.
// The game makes the factory only in cTSGameTipService::Init (0xcb6170: new 0x10, base ctor 0x9b6010 inline-called, then
// our vtable); vtable 0xeb76ac is referenced by nothing else. Slots 0-8 come directly from cGZPersistResourceFactory;
// slots 9-11 override CreateResource, ReadRecord, and WriteRecord.
class cTSGameTipResourceFactory : public cGZPersistResourceFactory {
public:
    static constexpr uint32_t kOriginalVTable = 0xeb76ac;
    static constexpr uint32_t kFactoryId = 0x318277de;  // what the service registers it under
    static constexpr uint32_t kIStreamId = 0x051b11bd;  // cIGZIStream: asked of the serial record by ReadRecord
    static constexpr uint32_t kOStreamId = 0xc51b11cb;  // cIGZOStream: by WriteRecord

    cTSGameTipResourceFactory() = default;
    ~cTSGameTipResourceFactory() override = default; // slot 7: folded 0x9b3010 (the lock)
    cTSGameTipResourceFactory(const cTSGameTipResourceFactory &) = delete;
    cTSGameTipResourceFactory &operator=(const cTSGameTipResourceFactory &) = delete;

    bool CreateResource(uint32_t type, uint32_t riid, void **out) override;                             // slot 9, 0xcb5bb0
    bool ReadRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record) override;         // slot 10, 0xcb6c20
    bool WriteRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record) override;        // slot 11, 0xcb6cf0
};
static_assert(sizeof(cTSGameTipResourceFactory) == 0x10, "new 0x10 in the service's Init");
static_assert(offsetof(cTSGameTipResourceFactory, mRefCount) == 4 && offsetof(cTSGameTipResourceFactory, mLock) == 8,
              "cGZPersistResourceFactory's layout");
