#include "rz/cGZAllocatorService.h"

#include "rz/RZMemory.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/RZFrameworkHelpers.h"

#include <windows.h>

#include <cstdlib>
#include <new>

// The thread-safe-statics helpers of our CRT (vcruntime; the compiler declares _Init_thread_header,
// _footer and _abort itself), used on the game's guard variable.
extern "C" __declspec(thread) int _Init_thread_epoch;

namespace {

// The exit handler the original registers (0xd90731): releases the static instance.
void __cdecl ReleaseStaticInstance()
{
    auto *instance = static_cast<cIGZAllocatorService *>(StaticAllocatorService());
    if (instance) instance->Release();
}

// Release, swallowing any exception: the original's catch(...) is built /EHa, so it
// also catches SEH exceptions. (__except doesn't destroy a C++ exception object as catch(...) would;
// Release isn't expected to throw objects that own anything.)
void ReleaseCatchingAll(cIGZUnknown *service)
{
    __try {
        service->Release();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

} // namespace

bool cGZAllocatorService::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != kInterfaceId) return rz::cRZSystemService::QueryInterface(riid, ppv);
    // No null check (callers must pass ppv).
    *ppv = static_cast<cIGZAllocatorService *>(this);
    AddRef();
    return true;
}

uint32_t cGZAllocatorService::AddRef() { return rz::cRZSystemService::AddRef(); }
uint32_t cGZAllocatorService::Release() { return rz::cRZSystemService::Release(); }

void *cGZAllocatorService::Allocate(uint32_t bytes) { return RZMemory::Malloc(bytes); }
void cGZAllocatorService::Free(void *mem) { RZMemory::Free(mem); }
void *cGZAllocatorService::Reallocate(void *mem, uint32_t bytes) { return RZMemory::Realloc(mem, bytes); }

cGZAllocatorService *__fastcall cGZAllocatorServiceAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cGZAllocatorService;
}

AllocatorServiceHolder *AllocatorServiceHolder::Acquire()
{
    mService = nullptr;
    if (cIGZFrameWork *framework = RZFramework()) {
        framework->GetSystemService(cGZAllocatorService::kServiceId, cGZAllocatorService::kInterfaceId, &mService);
    }
    return this;
}

void AllocatorServiceHolder::Release()
{
    if (mService) ReleaseCatchingAll(static_cast<cIGZUnknown *>(mService));
}

void *__cdecl GetAllocatorService()
{
    AllocatorServiceHolder holder;
    holder.Acquire();
    void *service = holder.mService;
    if (!service) {
        int *guard = &StaticAllocatorServiceGuard();
        void **instance = &StaticAllocatorService();
        if (*guard > _Init_thread_epoch) {
            _Init_thread_header(guard);
            if (*guard == -1) {
                // The original's operator new (library, 0x824632) throws, so its null branch is dead.
                auto *created = new cGZAllocatorService;
                *instance = static_cast<cIGZAllocatorService *>(created);
                created->AddRef();
                atexit(&ReleaseStaticInstance);
                _Init_thread_footer(guard);
            }
        }
        service = *instance;
    }
    holder.Release();
    return service;
}

namespace {

// The service the allocation helpers (0x197100, 0x1d0903, 0x1d4b10) cache in a function-local static: fetched from
// GetAllocatorService on first use; a throwing fetch leaves the static to be tried again.
cIGZAllocatorService *HelpersAllocatorService()
{
    int *guard = &HelpersCachedAllocatorServiceGuard();
    void **service = &HelpersCachedAllocatorService();
    if (*guard > _Init_thread_epoch) {
        _Init_thread_header(guard);
        if (*guard == -1) {
            try {
                *service = GetAllocatorService();
            } catch (...) {
                _Init_thread_abort(guard);
                throw;
            }
            _Init_thread_footer(guard);
        }
    }
    return static_cast<cIGZAllocatorService *>(*service);
}

} // namespace

void __stdcall FreeThroughAllocatorService(void *mem, uint32_t /*unused*/) { HelpersAllocatorService()->Free(mem); }

void *AllocateThroughAllocatorService(uint32_t bytes) { return HelpersAllocatorService()->Allocate(bytes); }

// The same body as 0x197100 (the original is a second copy of it, a __thiscall member).
void GZServiceAllocatorBase::Deallocate(void *mem, uint32_t count)
{
    FreeThroughAllocatorService(mem, count);
}

void *__cdecl GZServiceAllocatorBase::AllocateWords(const GZServiceAllocatorBase & /*allocator*/, const uint32_t &count)
{
    return HelpersAllocatorService()->Allocate(count * 4);
}

void *__cdecl GZServiceAllocatorBase::AllocateShorts(const GZServiceAllocatorBase & /*allocator*/, const uint32_t &count)
{
    return HelpersAllocatorService()->Allocate(count * 2);
}
