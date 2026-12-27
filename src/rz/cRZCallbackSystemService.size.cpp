#include "rz/cRZCallbackSystemService.h"

#include "game/vtable.h"
#include "rz/cRZThread.h"

#include <new>
#include "ifaces/cIGZCallbackThread.h"

cRZCallbackSystemService::cRZCallbackSystemService() : rz::cRZSystemService(kServiceId, kPriority), mCallbackThread(nullptr)
{
    cRZCallbackThread *thread = new cRZCallbackThread;
    mCallbackThread = thread;
    thread->SetOwnedByCaller(1); // the service owns the thread's reference (no null test)
    As<ifaces::cIGZCallbackThread>(thread)->AddRef();
}

cRZCallbackSystemService::~cRZCallbackSystemService()
{
    cRZCallbackThread *thread = mCallbackThread;
    // The ownership byte (read before any null test) says how the thread goes: set, it is released (slot
    // 2); clear, a non-null thread is deleted through slot 8 with flags 1.
    if (thread->IsOwnedByCaller()) {
        As<ifaces::cIGZCallbackThread>(thread)->Release();
    } else if (thread) {
        As<ifaces::cIGZCallbackThread>(thread)->DeletingDestruct(1);
    }
    mCallbackThread = nullptr;
}

bool cRZCallbackSystemService::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == 1 || riid == kInterfaceId) {
        *ppv = static_cast<cIGZCallbackSystemService *>(this);
    } else if (riid == kSystemServiceId) {
        *ppv = static_cast<cIGZSystemService *>(this);
    } else {
        return false;
    }
    AddRef();
    return true;
}

uint32_t cRZCallbackSystemService::AddRef() { return rz::cRZSystemService::AddRef(); }
uint32_t cRZCallbackSystemService::Release() { return rz::cRZSystemService::Release(); }

cRZCallbackThread *cRZCallbackSystemService::GetCallbackThread() { return mCallbackThread; }

// ---- adapters --------------------------------------------------------------------------------------------------------

cRZCallbackSystemService *__fastcall cRZCallbackSystemServiceAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cRZCallbackSystemService;
}
