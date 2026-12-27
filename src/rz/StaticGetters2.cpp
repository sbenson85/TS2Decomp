#include "rz/StaticGetters2.h"

#include "game/owned.h"
#include "gz/cIGZFrameWork.h"
#include "sg/cSceneGraphSystem.h" // nGZSceneGraph::cISceneGraphSystem
#include "sg/cStringPool.h"       // nGZSceneGraph::cIStringPool
#include "sg/cTextureManager.h"   // nGZSceneGraph::cTextureManager (the cITextureManager face)
#include "ts/cTSGlobals.h"        // cITSGlobals
#include "rz/Singleton_20ddfb.h"
#include "ui/cTSUIServiceManager.h" // cITSUIServiceManager

// The caches (owned statics).
TS2_OWNED_STATIC(void *, 10cc28c);
TS2_OWNED_STATIC(void *, 10cc290);
TS2_OWNED_STATIC(void *, 10cc2a4);
TS2_OWNED_STATIC(void *, 10cc2a0); // GetUIServiceManager
TS2_OWNED_STATIC(void *, 10cc2a8);
TS2_OWNED_STATIC(void *, 10cc2ac);
TS2_OWNED_STATIC(void *, 10cc2bc); // GetCachedNotificationService
TS2_OWNED_STATIC(void *, 10cc2c0); // GetCachedDialogManager
TS2_OWNED_STATIC(void *, 10cc2c8); // GetCachedSceneGraphSystem
TS2_OWNED_STATIC(void *, 10cc2d0); // GetCachedTextureManager

namespace {

// Identifiers of the framework's GetSystemService for each holder. The original pushes the output
// pointer first, then the second identifier, so the last push is the first argument.
constexpr uint32_t kIdsBFirst = 0xe92db716;
constexpr uint32_t kIdsBSecond = 0x292db38c;
constexpr uint32_t kIdsCFirst = 0xdae3783f;
constexpr uint32_t kIdsCSecond = 0xdae3783e;
constexpr uint32_t kIdsPaintingFirst = 0x1835d96f;
constexpr uint32_t kIdsPaintingSecond = 0x6834ba24;
constexpr uint32_t kIdsUIManagerFirst = 0x0bd09b0b;
constexpr uint32_t kIdsUIManagerSecond = 0xebd09b07;
constexpr uint32_t kIdsObjFirst = 0xe5074b6b;
constexpr uint32_t kIdsObjSecond = 0x25074b4d;

constexpr uint32_t kCellEmpty = 0xffffffff;

// The framework's GetSystemService (slot 5; 0x20dc91, 0x20dcb6, 0x20dd00 and 0xaeb820 all use
// it): the holder receives the object through the output pointer.
void QueryService(ScopedRef *holder, uint32_t first, uint32_t second)
{
    holder->mObject = nullptr;
    if (cIGZFrameWork *framework = RZFramework()) framework->GetSystemService(first, second, &holder->mObject);
}

// The scene graph's string pool (GetCachedObjectB's object), whose handles the cells hold.
__forceinline nGZSceneGraph::cIStringPool *Pool() // a typed name for the call to GetCachedObjectB (0xaeb820)
{
    return static_cast<nGZSceneGraph::cIStringPool *>(GetCachedObjectB());
}

// The cache of a ScopedRef-filled singleton (0x20de51, 0x20df6f): acquire, store, release.
void *CachedAcquired(void **cache, uint32_t first, uint32_t second)
{
    if (*cache == nullptr) {
        ScopedRef ref{nullptr};
        QueryService(&ref, first, second);
        *cache = ref.mObject;
        ref.ReleaseObject();
    }
    return *cache;
}

// Releases the reference when it goes out of scope. The original's frame for 0xaeb820 has one
// unwind action, ScopedRef::ReleaseObject on the holder (0x1cbd79), registered from the call to
// slot 8 on: the same release runs on the normal path after the store, and during unwinding.
struct ReleaseHolder {
    ScopedRef *holder;
    ~ReleaseHolder() { holder->ReleaseObject(); }
};

} // namespace

ScopedRef *ScopedRef::AcquireServiceRefB()
{
    QueryService(this, kIdsBFirst, kIdsBSecond);
    return this;
}

ScopedRef *ScopedRef::AcquireServiceRefC()
{
    QueryService(this, kIdsCFirst, kIdsCSecond);
    return this;
}

ScopedRef *ScopedRef::AcquirePaintingServiceRef()
{
    QueryService(this, kIdsPaintingFirst, kIdsPaintingSecond);
    return this;
}

ScopedRef *ScopedRef::AcquireUIServiceManagerRef()
{
    QueryService(this, kIdsUIManagerFirst, kIdsUIManagerSecond);
    return this;
}

ScopedRef *ScopedRef::AcquireSceneGraphSystemRef()
{
    QueryService(this, kIdsObjFirst, kIdsObjSecond);
    return this;
}

nGZSceneGraph::cISceneGraphSystem *GetCachedSceneGraphSystem()
{
    void **cache = &ts2_rva_10cc2c8;
    if (*cache == nullptr) {
        ScopedRef ref{nullptr};
        *cache = ref.AcquireSceneGraphSystemRef()->mObject;
        ref.ReleaseObject();
    }
    return static_cast<nGZSceneGraph::cISceneGraphSystem *>(*cache);
}

nGZSceneGraph::cITextureManager *GetCachedTextureManager()
{
    void **cache = &ts2_rva_10cc2d0;
    if (*cache == nullptr) *cache = GetCachedSceneGraphSystem()->GetTextureManager();
    return static_cast<nGZSceneGraph::cITextureManager *>(*cache);
}

cITSUIPaintingService *GetCachedPaintingService()
{
    return static_cast<cITSUIPaintingService *>(CachedAcquired(&ts2_rva_10cc2a4, kIdsPaintingFirst, kIdsPaintingSecond));
}

cITSUIServiceManager *GetUIServiceManager()
{
    void **cache = &ts2_rva_10cc2a0;
    if (*cache == nullptr) {
        ScopedRef ref{nullptr};
        *cache = ref.AcquireUIServiceManagerRef()->mObject;
        ref.ReleaseObject();
    }
    return static_cast<cITSUIServiceManager *>(*cache);
}

cITSUINotificationService *GetCachedNotificationService()
{
    void *&cache = ts2_rva_10cc2bc;
    if (!cache) cache = GetUIServiceManager()->GetService0();
    return static_cast<cITSUINotificationService *>(cache);
}

ifaces::cITSUIDialogManager *GetCachedDialogManager()
{
    void *&cache = ts2_rva_10cc2c0;
    if (!cache) cache = GetUIServiceManager()->GetService2();
    return static_cast<ifaces::cITSUIDialogManager *>(cache);
}

void *GetCachedSingletonB()
{
    return CachedAcquired(&ts2_rva_10cc28c, kIdsBFirst, kIdsBSecond);
}

void *GetCachedSingletonC()
{
    return CachedAcquired(&ts2_rva_10cc290, kIdsCFirst, kIdsCSecond);
}

void *GetGameStateController()
{
    void **cache = &ts2_rva_10cc2a8;
    if (*cache == nullptr) {
        *cache = TSGlobals()->GetGameStateController();
    }
    return *cache;
}

void *GetCachedSimulator()
{
    void **cache = &ts2_rva_10cc2ac;
    if (*cache == nullptr) {
        *cache = TSGlobals()->GetSimulator();
    }
    return *cache;
}

void *GetCachedObjectB()
{
    void **cache = &ts2_rva_10f9070;
    if (*cache == nullptr) {
        ScopedRef ref{nullptr};
        // The original's slot-5 call comes before the frame's first state (no release on a throw
        // from it). A null service would crash here as in the original: it is never null in play.
        QueryService(&ref, kIdsObjFirst, kIdsObjSecond);
        ReleaseHolder release{&ref};
        auto *system = static_cast<nGZSceneGraph::cISceneGraphSystem *>(ref.mObject); // service 0xe5074b6b
        *cache = static_cast<nGZSceneGraph::cIStringPool *>(system->GetStringPool());
    }
    return *cache;
}

const char *ServiceCell::GetText() const
{
    return Pool()->GetText(mValue);
}

ServiceCell *ServiceCell::ConstructFrom(uint32_t value)
{
    mValue = value;
    Pool()->AddRefHandle(mValue);
    return this;
}

ServiceCell *ServiceCell::ConstructCopy(const ServiceCell *src)
{
    mValue = src->mValue;
    Pool()->AddRefHandle(mValue);
    return this;
}

ServiceCell *ServiceCell::Open(const char *text, bool caseSensitive)
{
    mValue = Pool()->Intern(text, caseSensitive);
    Pool()->AddRefHandle(mValue);
    return this;
}

ServiceCell *ServiceCell::Assign(const uint32_t *src)
{
    Pool()->AddRefHandle(*src);
    Pool()->ReleaseHandle(mValue);
    mValue = *src;
    return this;
}

void ServiceCell::Reset()
{
    if (mValue != kCellEmpty) {
        Pool()->ReleaseHandle(mValue);
        mValue = kCellEmpty;
    }
}

void ServiceCell::Close() noexcept
{
    Reset();
}
