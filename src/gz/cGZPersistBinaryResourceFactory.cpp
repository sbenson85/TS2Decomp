#include "gz/cGZPersistBinaryResourceFactory.h"

#include "gz/cGZPersistBinaryResource.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cRZAutoRefCount.h"

#include <memory>
#include <new>

namespace {

// Holds the factory's lock for a scope.
class FactoryLock {
public:
    explicit FactoryLock(cRZCriticalSection &lock) : mLock(lock) { mLock.Lock(); }
    ~FactoryLock() { mLock.Unlock(); }
    FactoryLock(const FactoryLock &) = delete;
    FactoryLock &operator=(const FactoryLock &) = delete;

private:
    cRZCriticalSection &mLock;
};

} // namespace

cGZPersistResourceFactory *__cdecl cGZPersistBinaryResourceFactory::Create() { return new cGZPersistBinaryResourceFactory; }

bool cGZPersistBinaryResourceFactory::Read(cIGZUnknown *resource, cIGZUnknown *record)
{
    const FactoryLock lock(mLock);
    cRZAutoRefCount<cIGZPersistBinaryResource> binary;
    if (!resource->QueryInterface(cIGZPersistBinaryResource::kIid, binary.AsPPVoid())) return false;

    auto *const source = static_cast<cIGZPersistDBRecord *>(record);
    const uint32_t size = source->GetSize();
    if (size == 0) return binary->SetData(nullptr, 0);
    // ReadBytes is declared uint32_t, but only the low byte of its answer is looked at, as the original does.
    const std::unique_ptr<uint8_t[]> data(new uint8_t[size]);
    return uint8_t(source->ReadBytes(data.get(), size)) != 0 && binary->SetData(data.get(), size);
}

bool cGZPersistBinaryResourceFactory::Write(cIGZUnknown *resource, cIGZUnknown *record)
{
    const FactoryLock lock(mLock);
    cRZAutoRefCount<cIGZPersistBinaryResource> binary;
    if (!resource->QueryInterface(cIGZPersistBinaryResource::kIid, binary.AsPPVoid())) return false;

    const void *const data = binary->GetData();
    const uint32_t size = binary->GetSize();
    if (data == nullptr || size == 0) return true; // nothing to write
    return uint8_t(static_cast<cIGZPersistDBRecord *>(record)->WriteBytes(data, size)) != 0;
}

bool cGZPersistBinaryResourceFactory::CreateResource(uint32_t, uint32_t riid, void **out)
{
    const cRZAutoRefCount<cGZPersistBinaryResource> resource(new cGZPersistBinaryResource);
    return resource->QueryInterface(riid, out);
}

// ---- the RVA hook's entry point ----

cGZPersistBinaryResourceFactory *__fastcall cGZPersistBinaryResourceFactoryAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cGZPersistBinaryResourceFactory;
}
