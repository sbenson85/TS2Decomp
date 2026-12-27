// gz::cCTGFramework in the standalone shape (lane EX, startup item F3): the game's framework subclass (the live object),
// its constructor and destructor (formerly fw_lifecycle), OnTick, the six band loops, MainLoop and DoMessage as members of
// the class, their adapters, and the free functions GZFrameWork_Run / GZFrameWork_Shutdown / ReleaseFrameworkGlobals on
// g_Framework. Built for size (/O1), as the game's framework module.
#include "gz/Framework.h"
#include "gz/FrameworkShape.h"
#include "gz/cGZMessageServer2.h" // cIGZMessageServer2
#include "gz/cIGZApp.h"
#include "gz/cIGZMessage2Standard.h"

#include "game/import_slots.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersB.h"
#include "rz/RZAutoRef.h"
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"
#include "rz/cRZMessage2Standard.h"
#include "ts/cTSAppFW.h" // the application the message hook calls (its cITSAppFW face)

#include <windows.h>

#include <new>
#include <vector>

namespace {

// The message pump's imports, read from the game's import address table (as the base's other imports in
// GZFramework.size.cpp), so the tests can script the queue on both sides with one patch.
constexpr IatSlot kIatWaitMessage = &ts2_rva_d9a574, kIatPeekMessageA = &ts2_rva_d9a578,
                  kIatDispatchMessageA = &ts2_rva_d9a57c, kIatTranslateMessage = &ts2_rva_d9a580;

// Service priorities that bound the three bands (the application is the only service in the middle one; the engine's
// high-priority services are above, the CAS/catalog systems below).
constexpr int32_t kAppBandTop = -2000000;
constexpr int32_t kAppBandBottom = -2999999;

constexpr uint32_t kIidSystemService = 0x287fb697; // cIGZSystemService
constexpr uint32_t kIidApp = 0x66;                 // cIGZApp
constexpr uint32_t kIidMessage2 = 0x65297976;      // cIGZMessage2
constexpr uint32_t kServiceIdPersistManager = 0x056b906e;
constexpr uint32_t kMessageIdPersistReady = 0xce1505fd;

// The services whose running flag the start/stop messages drive, in the order the constructor adds them (the original
// reads some from constants in .rdata: 0xe99594, 0xe995ac, 0xe995a4, 0xe995a8, 0xe995bc, 0xe99598, 0xe9959c, 0xe995a0).
constexpr uint32_t kManualServiceIds[] = {0x6baa8ba3, 0xeb7d6513, 0x2b33d319, 0x9b3798f7, 0x4a037ee3, 0xdae3783f, 0x7a3e667d, 0x9a353ce8,
                                          0x056b906e, 0x8af76dc8, 0xe92db716, 0x1835d96f, 0x0bd09b0b, 0x67780399, 0x6778039a};

// The lock is the cIGZCriticalSection at +0xf4, called through its interface as the original does.
void Lock(cIGZCriticalSection &lock)
{
    lock.Lock();
}
void Unlock(cIGZCriticalSection &lock)
{
    lock.Unlock();
}

// The cached message server (0x9c5a89, rz/RZMessageServer.h).
cIGZMessageServer2 *CachedMessageServer()
{
    return static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
}

// The application WinMain records for the message hook (g_AppForMsgHook, written by WinMain).
ts::cTSAppFW *AppForMessageHook()
{
    return static_cast<ts::cTSAppFW *>(GlobalAppForMessageHook());
}

gz::cGZFramework *GlobalFramework()
{
    return static_cast<gz::cGZFramework *>(static_cast<cIGZFrameWork *>(GlobalFrameworkFace()));
}



} // namespace

FwRef::FwRef(void *object) : RZUnknownSlot{object}
{
    if (mObject) Get()->AddRef();
}

FwRef::FwRef(const FwRef &other) : RZUnknownSlot{other.mObject}
{
    if (mObject) Get()->AddRef();
}

FwRef::~FwRef() noexcept
{
    if (mObject) Get()->Release();
}

namespace gz {

// ---------------------------------------------------------------------------------------------
// Construction

cCTGFramework::cCTGFramework()
{
    mMessageIds.insert(kMessageServiceStart);
    mMessageIds.insert(kMessageServiceStop);
    for (uint32_t id : kManualServiceIds) mManualServiceIds.insert(id);
}

// The id sets go (the members, in reverse order), then the base.
cCTGFramework::~cCTGFramework() = default;

// ---------------------------------------------------------------------------------------------
// cIGZUnknown: two bases declare the slots, so the class has its own, which are the base's.

bool cCTGFramework::QueryInterface(uint32_t riid, void **out)
{
    return cGZFramework::QueryInterface(riid, out);
}
uint32_t cCTGFramework::AddRef()
{
    return cGZFramework::AddRef();
}
uint32_t cCTGFramework::Release()
{
    return cGZFramework::Release();
}

// ---------------------------------------------------------------------------------------------
// OnTick: as the base's, but only the running services tick

void(__cdecl *cCTGFramework::sTickObserver)() = nullptr;

void cCTGFramework::OnTick(uint32_t counter)
{
    if (sTickObserver) sTickObserver();
    Lock(mLock);
    ++mTickNesting;
    std::vector<cIGZSystemService *> services;
    mTickBusy = 1;
    for (FwRef &service : mTickList) services.push_back(service.Get<cIGZSystemService>());
    mTickBusy = 0;
    Unlock(mLock);
    for (cIGZSystemService *service : services) {
        if (service->IsServiceRunning()) service->OnTick(counter);
    }
    if (mTickNesting == 1) mTickRemoved.clear();
    --mTickNesting;
}

// ---------------------------------------------------------------------------------------------
// cIGZMessageTarget2

bool cCTGFramework::DoMessage(void *message)
{
    if (!message) return false;
    bool result = false;
    // The message is asked for its cIGZMessage2 face, but the type is read through the pointer given.
    auto *given = static_cast<cIGZMessage2 *>(message);
    void *typed = nullptr;
    if (given->QueryInterface(kIidMessage2, &typed)) {
        uint32_t id = given->GetType();
        if (id == kMessageServiceStart || id == kMessageServiceStop) {
            bool start = id == kMessageServiceStart;
            std::list<FwRef> services;
            BuildServiceList(services, start ? FwWalk::Ascending : FwWalk::Descending);
            for (FwRef &service : services) {
                uint32_t serviceId = service.Get<cIGZSystemService>()->GetServiceID();
                if (mManualServiceIds.find(serviceId) != mManualServiceIds.end()) {
                    service.Get<cIGZSystemService>()->SetServiceRunning(start);
                }
            }
            result = true;
        }
    }
    if (typed) static_cast<cIGZMessage2 *>(typed)->Release();
    return result;
}

// ---------------------------------------------------------------------------------------------
// The service bands. A service whose id is in mManualServiceIds is initialised but not started (the start/stop
// messages drive it); the base's bands (GZFramework.size.cpp) start every one.

bool cCTGFramework::InitAppBandServices()
{
    std::list<FwRef> services;
    BuildServiceList(services, FwWalk::Descending);
    bool result = true;
    for (FwRef &holder : services) {
        cIGZSystemService *service = holder.Get<cIGZSystemService>();
        int32_t priority = service->GetServicePriority();
        if (priority > kAppBandTop) continue;
        if (priority < kAppBandBottom) break;
        if (service->Init()) {
            uint32_t id = service->GetServiceID();
            if (mManualServiceIds.find(id) == mManualServiceIds.end()) {
                service->SetServiceRunning(true);
            }
        } else {
            // A failed Init only aborts startup when the service is the application itself.
            void *app = nullptr;
            if (service->QueryInterface(kIidApp, &app)) {
                static_cast<cIGZApp *>(app)->Release();
                result = false;
                break;
            }
        }
    }
    return result;
}

bool cCTGFramework::ShutdownAppBandServices()
{
    std::list<FwRef> services;
    BuildServiceList(services, FwWalk::Ascending);
    bool result = true;
    for (FwRef &holder : services) {
        cIGZSystemService *service = holder.Get<cIGZSystemService>();
        int32_t priority = service->GetServicePriority();
        if (priority < kAppBandBottom) continue;
        if (priority > kAppBandTop) break;
        if (service->Shutdown()) {
            uint32_t id = service->GetServiceID();
            if (mManualServiceIds.find(id) == mManualServiceIds.end()) {
                service->SetServiceRunning(false);
            }
        } else {
            result = false;
        }
    }
    return result;
}

bool cCTGFramework::InitLowPriorityServices()
{
    std::list<FwRef> services;
    BuildServiceList(services, FwWalk::Descending);
    for (FwRef &holder : services) {
        cIGZSystemService *service = holder.Get<cIGZSystemService>();
        if (service->GetServicePriority() >= kAppBandBottom) continue;
        if (service->Init()) {
            uint32_t id = service->GetServiceID();
            if (mManualServiceIds.find(id) == mManualServiceIds.end()) {
                service->SetServiceRunning(true);
            }
        }
    }
    return true;
}

bool cCTGFramework::ShutdownLowPriorityServices()
{
    std::list<FwRef> services;
    BuildServiceList(services, FwWalk::Ascending);
    bool result = true;
    for (FwRef &holder : services) {
        cIGZSystemService *service = holder.Get<cIGZSystemService>();
        if (service->GetServicePriority() >= kAppBandBottom) break; // ascending: the rest are higher still
        if (service->Shutdown()) {
            uint32_t id = service->GetServiceID();
            if (mManualServiceIds.find(id) == mManualServiceIds.end()) {
                service->SetServiceRunning(false);
            }
        } else {
            result = false;
        }
    }
    return result;
}

bool cCTGFramework::InitHighPriorityServices()
{
    // The application registers itself as a service first (its cIGZSystemService face).
    void *appService = nullptr;
    cIGZApp *app = Application();
    app->QueryInterface(kIidSystemService, &appService);
    AddSystemService(static_cast<cIGZSystemService *>(appService));

    {
        std::list<FwRef> services;
        BuildServiceList(services, FwWalk::Descending);
        for (FwRef &holder : services) {
            cIGZSystemService *service = holder.Get<cIGZSystemService>();
            if (service->GetServicePriority() <= kAppBandTop) break;
            if (!service->Init()) continue;
            uint32_t id = service->GetServiceID();
            if (mManualServiceIds.find(id) == mManualServiceIds.end()) {
                service->SetServiceRunning(true);
            }
            if (service->GetServiceID() == kServiceIdPersistManager) {
                // Once the persist resource manager is up, tell everyone.
                cIGZMessage2 *message = new cRZMessage2Standard; // RZMemory
                // A null allocation result would be called through (it never happens: the allocator throws).
                message->AddRef();
                message->SetType(kMessageIdPersistReady);
                CachedMessageServer()->MessageSend(message);
                message->Release();
            }
        }

        // Subscribe to the start/stop messages, then start the message server service.
        mMessageIds.AddNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
        cIGZMessageServer2 *server = CachedMessageServer();
        void *serverService = nullptr;
        if (server->QueryInterface(kIidSystemService, &serverService)) {
            static_cast<cIGZSystemService *>(serverService)->SetServiceRunning(true);
        }
        if (serverService) static_cast<cIGZSystemService *>(serverService)->Release();
    } // the service list is destroyed before the application's reference goes
    if (appService) static_cast<cIGZSystemService *>(appService)->Release();
    return true;
}

bool cCTGFramework::ShutdownHighPriorityServices()
{
    // Stop the message server service first and drop the subscriptions.
    cIGZMessageServer2 *server = CachedMessageServer();
    void *serverService = nullptr;
    if (server->QueryInterface(kIidSystemService, &serverService)) {
        static_cast<cIGZSystemService *>(serverService)->SetServiceRunning(false);
    }
    mMessageIds.RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);

    bool result = true;
    {
        std::list<FwRef> services;
        BuildServiceList(services, FwWalk::Ascending);
        for (FwRef &holder : services) {
            cIGZSystemService *service = holder.Get<cIGZSystemService>();
            if (service->GetServicePriority() <= kAppBandTop) continue;
            if (service->Shutdown()) {
                uint32_t id = service->GetServiceID();
                if (mManualServiceIds.find(id) == mManualServiceIds.end()) {
                    service->SetServiceRunning(false);
                }
            } else {
                result = false;
            }
        }
    } // the list is destroyed before the message server's service face is released
    if (serverService) static_cast<cIGZSystemService *>(serverService)->Release();
    return result;
}

// ---------------------------------------------------------------------------------------------
// The main loop: the tick flag through the vtable, the application's message hook, an idle pass per empty queue.

uint32_t cCTGFramework::MainLoop()
{
    MSG msg;
    for (;;) {
        if (!IsTickEnabled()) ImportSlot<BOOL(WINAPI *)(), kIatWaitMessage>()();
        for (;;) {
            using PeekMessageFn = BOOL(WINAPI *)(MSG *, HWND, UINT, UINT, UINT);
            if (!ImportSlot<PeekMessageFn, kIatPeekMessageA>()(&msg, nullptr, 0, 0, PM_REMOVE)) break;
            if (msg.message == WM_QUIT) {
                GlobalExitCode() = static_cast<int32_t>(msg.wParam);
                return static_cast<uint32_t>(msg.wParam);
            }
            // The application's message hook (its cITSAppFW face): a true result means it consumed the message.
            ts::cTSAppFW *app = AppForMessageHook();
            if (app && static_cast<cITSAppFW *>(app)->PreTranslateMessage(&msg)) continue;
            ImportSlot<BOOL(WINAPI *)(const MSG *), kIatTranslateMessage>()(&msg);
            ImportSlot<LRESULT(WINAPI *)(const MSG *), kIatDispatchMessageA>()(&msg);
        }
        // No message waiting: the hook gets an idle call (null message), then a frame runs.
        // The original does not check the application pointer here.
        static_cast<cITSAppFW *>(AppForMessageHook())->PreTranslateMessage(nullptr);
        if (IsTickEnabled()) OnIdle();
    }
}

// ---------------------------------------------------------------------------------------------
// Adapters (one statement each; the constructor and the deleting destructor as standalone-shape.md step 6)

cCTGFramework *__fastcall cCTGFrameworkAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cCTGFramework;
}
void __fastcall cCTGFrameworkAdapters::Destruct(cCTGFramework *self, void *)
{
    [[msvc::forceinline_calls]] self->cCTGFramework::~cCTGFramework();
}
cCTGFramework *__fastcall cCTGFrameworkAdapters::DeletingDestructor(cIGZFrameWork *face, void *, uint32_t flags)
{
    cCTGFramework *self = static_cast<cCTGFramework *>(face);
    [[msvc::forceinline_calls]] self->cCTGFramework::~cCTGFramework();
    if (flags & 1) ::operator delete(self, sizeof(cCTGFramework));
    return self;
}
void __fastcall cCTGFrameworkAdapters::OnTick(cIGZFrameWork *self, void *, uint32_t counter)
{
    [[msvc::forceinline_calls]] return static_cast<cCTGFramework *>(self)->cCTGFramework::OnTick(counter);
}
bool __fastcall cCTGFrameworkAdapters::InitHighPriorityServices(cIGZFrameWork *self, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cCTGFramework *>(self)->cCTGFramework::InitHighPriorityServices();
}
bool __fastcall cCTGFrameworkAdapters::InitAppBandServices(cIGZFrameWork *self, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cCTGFramework *>(self)->cCTGFramework::InitAppBandServices();
}
bool __fastcall cCTGFrameworkAdapters::InitLowPriorityServices(cIGZFrameWork *self, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cCTGFramework *>(self)->cCTGFramework::InitLowPriorityServices();
}
bool __fastcall cCTGFrameworkAdapters::ShutdownLowPriorityServices(cIGZFrameWork *self, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cCTGFramework *>(self)->cCTGFramework::ShutdownLowPriorityServices();
}
bool __fastcall cCTGFrameworkAdapters::ShutdownAppBandServices(cIGZFrameWork *self, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cCTGFramework *>(self)->cCTGFramework::ShutdownAppBandServices();
}
bool __fastcall cCTGFrameworkAdapters::ShutdownHighPriorityServices(cIGZFrameWork *self, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cCTGFramework *>(self)->cCTGFramework::ShutdownHighPriorityServices();
}
uint32_t __fastcall cCTGFrameworkAdapters::MainLoop(cIGZFrameWork *self, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cCTGFramework *>(self)->cCTGFramework::MainLoop();
}
bool __fastcall cCTGFrameworkAdapters::DoMessage(cIGZMessageTarget2 *self, void *, void *message)
{
    [[msvc::forceinline_calls]] return static_cast<cCTGFramework *>(self)->cCTGFramework::DoMessage(message);
}

} // namespace gz

// ---------------------------------------------------------------------------------------------
// Run and shutdown (free functions; g_Framework is read again at every step, as the original does)

bool __cdecl GZFrameWork_Run()
{
    cIGZApp *app = GlobalFramework()->Application();
    GlobalFramework()->mState = 7;
    if (!app->GZRun()) GlobalFramework()->MainLoop();
    return GlobalExitCode() == 0;
}

void __cdecl ReleaseFrameworkGlobals()
{
    if (GlobalApplication()) {
        GlobalApplication()->Release();
        GlobalApplication() = nullptr;
    }
    // The two framework words hold the cIGZFrameWork face.
    for (void **framework : {&GlobalFrameworkFace(), &GlobalFrameworkSecondRef()}) {
        if (*framework) {
            static_cast<cIGZFrameWork *>(*framework)->Release();
            *framework = nullptr;
        }
    }
}

bool __cdecl GZFrameWork_Shutdown()
{
    cIGZApp *app = GlobalFramework()->Application();
    GlobalFramework()->mState = 8;
    GlobalFramework()->mState = 9;
    GlobalFramework()->mState = 10;
    GlobalFramework()->RunPreAppShutdownHooks();
    app->PreFrameworkShutdown();
    GlobalFramework()->ShutdownLowPriorityServices();
    GlobalFramework()->mState = 11;
    GlobalFramework()->ShutdownAppBandServices();
    GlobalFramework()->RunPostAppShutdownHooks();
    GlobalFramework()->mState = 12;
    GlobalFramework()->ShutdownHighPriorityServices();
    GlobalFramework()->ToggleTick(0);
    GlobalFramework()->RunPostSystemServiceShutdownHooks();
    GlobalFramework()->ClearServiceContainers();
    GlobalFramework()->ClearHooks();
    GlobalFramework()->ShutdownCOMObject();
    GlobalFramework()->mState = 13;
    GlobalFramework()->mState = 14;
    ReleaseFrameworkGlobals();
    return GlobalExitCode() == 0;
}
