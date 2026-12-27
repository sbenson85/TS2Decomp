#pragma once
#include "gz/cIGZPersistResource.h"
#include "gz/cGZPersistResourceFactory.h"
#include "gz/cIGZUnknown.h"
#include "rz/cRZCriticalSection.h"

#include <cstddef>
#include <cstdint>

namespace ifaces {
class cIGZPersistDBRecord;
} // namespace ifaces

// cTSEffectsResourceFactory: the persist resource factory of the effects resource (record type 0xea5118b0, lane IT). RTTI:
// cGZPersistResourceFactory, cIGZPersistResourceFactory, cIGZUnknown, all at +0 (vtable 0xe8e3e8, 12 slots). 0x10 bytes:
// vtable, reference count, lock (cGZPersistResourceFactory's layout). Created by Create 0xbd2ff0 (cdecl; registered by the
// cTSEffectsCOMDirector constructor 0xbb4710) and inline by cTSEffectsManager::Init (0xbc8fa0: new 0x10, then the
// constructor 0xbd2c50). RVAs 1.18.0.187; all /O2.
//
// Standalone shape (docs/standalone-shape.md): with Create and the constructor hooked, every factory carries our vtable
class cTSEffectsResourceFactory : public cGZPersistResourceFactory {
public:
    static constexpr uint32_t kOriginalVTable = 0xe8e3e8;
    static constexpr uint32_t kIStreamId = 0x051b11bd; // cIGZIStream: asked of the serial record by ReadRecord
    static constexpr uint32_t kOStreamId = 0xc51b11cb; // cIGZOStream: by WriteRecord

    cTSEffectsResourceFactory();          // 0xbd2c50: count 0, the lock built
    ~cTSEffectsResourceFactory() override; // 0xbd2e30: the lock destroyed; slot 7 the scalar deleting destructor 0xbd2e80
    cTSEffectsResourceFactory(const cTSEffectsResourceFactory &) = delete;
    cTSEffectsResourceFactory &operator=(const cTSEffectsResourceFactory &) = delete;
    static cTSEffectsResourceFactory *Create(); // 0xbd2ff0 (cdecl): new 0x10, null on failure

    bool CreateResource(uint32_t type, uint32_t riid, void **out) override;
    bool ReadRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record) override;
    bool WriteRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record) override;
};
static_assert(sizeof(cTSEffectsResourceFactory) == 0x10, "new 0x10 in 0xbd2ff0");
static_assert(offsetof(cTSEffectsResourceFactory, mRefCount) == 4 && offsetof(cTSEffectsResourceFactory, mLock) == 8,
              "cGZPersistResourceFactory's layout");

struct cTSEffectsResourceFactoryAdapters {
    using Self = cTSEffectsResourceFactory;
    static Self *__fastcall Construct(void *memory, void *);
    static void __fastcall Destruct(Self *self, void *);
};
