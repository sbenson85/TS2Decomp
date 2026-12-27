// cTSUIBitmapManager (src/ui/cTSUIBitmapManager.h) and the two service-reference helpers its UI script classes share. The
// game built this code with /O1 (the 0x72* UI objects); so does ours.
#include "ui/cTSUIBitmapManager.h"

#include "gz/cGZUIScriptService.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZDrawContextEngine.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cGZBuffer.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/cRZVariant.h"
#include "ts/cTSPersistSystem.h"
#include "ui/cTSUIScriptDelayedBufferLoader.h"
#include "ui/cTSUIScriptServiceRefs.h"

#include <new>

namespace {
constexpr uint32_t kTransientBufferClassId = cGZTransientBuffer::kClassId;
constexpr uint32_t kStringResourceIid = 0x089b7dc8;   // cIGZString (cRZString::kGZIID_cIGZString)
constexpr uint32_t kPersistSizeGroup = 0x8d1a8bf2;    // the persist system's cache group for an image's size
constexpr uint32_t kPlaceholderSize = 16;             // the size to draw an image of that nobody knows the size of
constexpr uint32_t kProbeLock = 0x40;                 // locked and let go once, to learn the size of a not yet loaded image

cIGZPersistResourceManager *ResourceManager()
{
    return static_cast<cIGZPersistResourceManager *>(GetCachedPersistResourceManager());
}

// The same four words as one rectangle: how the original compares keys (cGZRect::operator==, 0x2144da).
bool SameKey(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b)
{
    return reinterpret_cast<const cGZRect &>(a) == reinterpret_cast<const cGZRect &>(b);
}
} // namespace

// ---- the service references ----

ScopedRef *AcquireUIScriptService(ScopedRef *ref)
{
    ref->mObject = nullptr;
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(cGZUIScriptService::kServiceId, cIGZUIScriptService::kIID, &ref->mObject);
    return ref;
}

ScopedRef *AcquireDrawSystem(ScopedRef *ref)
{
    ref->mObject = nullptr;
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(cIGZDrawSystem::kServiceId, cIGZDrawSystem::kIid, &ref->mObject);
    return ref;
}

ScopedRef *__fastcall cTSUIScriptServiceRefsAdapters::AcquireUIScriptService(ScopedRef *ref, void *)
{
    return ::AcquireUIScriptService(ref);
}

ScopedRef *__fastcall cTSUIScriptServiceRefsAdapters::AcquireDrawSystem(ScopedRef *ref, void *)
{
    return ::AcquireDrawSystem(ref);
}

// ---- cTSUIBitmapManager ----

cTSUIBitmapManager::cTSUIBitmapManager() = default;

cTSUIBitmapManager::~cTSUIBitmapManager() = default;

bool cTSUIBitmapManager::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid == cIGZUIScriptServiceResourceFactory::kIid) {
        *out = static_cast<cIGZUIScriptServiceResourceFactory *>(this);
        AddRef();
        return true;
    }
    return cTSUIService::QueryInterface(riid, out);
}

bool cTSUIBitmapManager::Init()
{
    ScopedRef ref;
    AcquireUIScriptService(&ref);
    if (auto *const service = static_cast<cIGZUIScriptService *>(ref.mObject))
        service->SetContext(static_cast<cIGZUIScriptServiceResourceFactory *>(this));
    ref.ReleaseObject();
    return true;
}

bool cTSUIBitmapManager::Shutdown()
{
    // Each loader is told first (its buffers are about to go), then the buffers are let go.
    for (const Entry &entry : mBuffers)
        static_cast<cTSUIScriptDelayedBufferLoader *>(entry.mBuffer->GetTarget())->MarkShutDown();
    for (const Entry &entry : mBuffers) entry.mBuffer->Release();
    mBuffers.clear();

    ScopedRef ref;
    AcquireUIScriptService(&ref);
    if (auto *const service = static_cast<cIGZUIScriptService *>(ref.mObject)) service->SetContext(nullptr);
    ref.ReleaseObject();
    return true;
}

bool cTSUIBitmapManager::OnTick(uint32_t tick)
{
    if (tick % 10 == 0) {
        // Dropping the list's count shows whether anyone else holds the buffer: if not it is gone, if so the count is restored.
        for (auto it = mBuffers.begin(); it != mBuffers.end();) {
            cIGZTransientBuffer *const buffer = it->mBuffer;
            if (buffer->Release() == 0) {
                it = mBuffers.erase(it);
            } else {
                buffer->AddRef();
                ++it;
            }
        }
    }
    return true;
}

cIGZBuffer *cTSUIBitmapManager::GetBuffer(const cGZPersistResourceKey *key)
{
    for (const Entry &entry : mBuffers) {
        if (SameKey(entry.mKey, *key)) {
            entry.mBuffer->AddRef();
            return entry.mBuffer->GetBuffer();
        }
    }

    // Only an image some segment holds gets a buffer.
    cIGZPersistDBSegment *segment = nullptr;
    const bool known = ResourceManager()->FindSegmentWithKey(*key, &segment);
    if (segment) segment->Release();
    if (!known) return nullptr;

    auto *const loader = new cTSUIScriptDelayedBufferLoader(*key);
    loader->AddRef();

    cIGZTransientBuffer *transient = nullptr;
    GZCOM()->GetClassObject(kTransientBufferClassId, cIGZTransientBuffer::kIid, &transient);
    if (transient) {
        transient->SetTarget(loader);
        // ORIGINAL-BUG: the reference the class object handed over is cleared, never released; with this one the
        // transient buffer keeps one reference more than the list holds, so it is never freed.
        transient->AddRef();
        mBuffers.push_back(Entry{*key, transient});
    }

    cIGZBuffer *buffer = nullptr;
    if (transient) {
        buffer = transient->GetBuffer();
        auto *const persist = static_cast<cITSPersistSystem *>(
            CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
        // The persist system remembers each image's size across runs, so the buffer reports it before the image is read.
        void *rememberedObject = nullptr;
        const uint32_t *const keyWords = reinterpret_cast<const uint32_t *>(key);
        const bool hasRemembered = persist->GetCachedResource(kPersistSizeGroup, keyWords, &rememberedObject);
        cIGZVariant *const remembered = static_cast<cIGZVariant *>(rememberedObject);
        if (hasRemembered) {
            const int32_t *const size = remembered->GetSint32Array();
            const int32_t width = size[0];
            const int32_t height = size[1];
            transient->SetMemory(nullptr, 0, width, height, 9, nullptr);
            loader->SetSize(width, height);
        } else {
            loader->SetSize(kPlaceholderSize, kPlaceholderSize);
            if (buffer->Lock(kProbeLock)) buffer->Unlock(kProbeLock);
            const int32_t width = buffer->GetWidth();
            const int32_t height = buffer->GetHeight();
            const int32_t size[2] = {width, height};
            cRZVariant value;
            value.SetSint32Array(size, 2);
            persist->NoteResourceChange(kPersistSizeGroup, key, &value); // which keeps a copy
        }
        if (remembered) remembered->Release();
    }
    loader->Release();
    return buffer;
}

bool cTSUIBitmapManager::GetString(const cGZPersistResourceKey *key, cIGZString *destination)
{
    void *object = nullptr;
    const bool found = ResourceManager()->GetPrivateResource(*key, kStringResourceIid, &object, 0, 0);
    cIGZString *const resource = static_cast<cIGZString *>(object);
    if (found) *destination = *resource;
    if (resource) resource->Release();
    return found;
}

cIGZString *cTSUIBitmapManager::GetStringResource(const cGZPersistResourceKey *key)
{
    void *object = nullptr;
    ResourceManager()->GetPrivateResource(*key, kStringResourceIid, &object, 0, 0);
    return static_cast<cIGZString *>(object);
}

cTSUIBitmapManager *cTSUIBitmapManagerAdapters::Create() { return new (std::nothrow) cTSUIBitmapManager(); }
