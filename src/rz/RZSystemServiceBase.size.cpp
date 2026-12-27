#include "rz/RZSystemServiceBase.h"

#include <new>

// rz::cRZSystemService in the standalone shape (lane EI; its base cRZUnknownMT is in cRZUnknownMT.size.cpp). The game
// built these with /O1 (size); the cRZSystemService QueryInterface (speed) is in RZSystemServiceBase.cpp.
namespace rz {

// ---- cRZSystemService (vtables 0xda3058 at +0, 0xda3090 at +4)

// 0x1b9584: the tick priority starts as the priority.
cRZSystemService::cRZSystemService(uint32_t id, int32_t priority)
    : mServiceId(id), mPriority(priority), mTickPriority(priority), mRunning(false)
{
}

// 0x1b95bf
cRZSystemService::cRZSystemService(uint32_t id, int32_t priority, int32_t tickPriority)
    : mServiceId(id), mPriority(priority), mTickPriority(tickPriority), mRunning(false)
{
}

// 0x1b95fe (the vtable stores, then cRZUnknownMT's 0x1b90ab); deleting 0x1b961a, reached through the +4 thunk 0x1b9612.
cRZSystemService::~cRZSystemService() = default;

// Folded 0x1b9640 (add ecx, 4; jmp 0x1b914d); the +4 face's thunk is the folded 0x1b9648.
uint32_t cRZSystemService::AddRef()
{
    return cRZUnknownMT::AddRef();
}

// 0x1b967a (add ecx, 4; jmp 0x1b9517); the +4 face's thunk 0x1b9682.
uint32_t cRZSystemService::Release()
{
    return cRZUnknownMT::Release();
}

uint32_t cRZSystemService::GetServiceID() { return mServiceId; }              // folded 0x145770
void cRZSystemService::SetServiceID(uint32_t id) { mServiceId = id; }         // folded 0x149c60
int32_t cRZSystemService::GetServicePriority() { return mPriority; }          // folded 0x149cf0
bool cRZSystemService::IsServiceRunning() { return mRunning; }                // folded 0x156110
void cRZSystemService::SetServiceRunning(bool running) { mRunning = running; } // folded 0x1b9690
bool cRZSystemService::Init() { return true; }                                // folded 0x144910
bool cRZSystemService::Shutdown() { return true; }                            // folded 0x144910
bool cRZSystemService::OnTick(uint32_t) { return true; }                      // folded 0x148260
bool cRZSystemService::OnIdle(uint32_t) { return true; }                      // folded 0x148260
int32_t cRZSystemService::GetServiceTickPriority() { return mTickPriority; }  // folded 0x149d00

// ---- adapters

cRZSystemService *__fastcall cRZSystemServiceAdapters::Construct(void *memory, void *, uint32_t id, int32_t priority)
{
    return ::new (memory) cRZSystemService(id, priority);
}
cRZSystemService *__fastcall cRZSystemServiceAdapters::ConstructWithTickPriority(void *memory, void *, uint32_t id,
                                                                                 int32_t priority, int32_t tickPriority)
{
    return ::new (memory) cRZSystemService(id, priority, tickPriority);
}
void __fastcall cRZSystemServiceAdapters::Destruct(cRZSystemService *self, void *)
{
    [[msvc::forceinline_calls]] self->cRZSystemService::~cRZSystemService();
}
cRZSystemService *__fastcall cRZSystemServiceAdapters::DeletingDestructor(cRZSystemService *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cRZSystemService::~cRZSystemService();
    if (flags & 1) ::operator delete(self, sizeof(cRZSystemService));
    return self;
}

} // namespace rz
