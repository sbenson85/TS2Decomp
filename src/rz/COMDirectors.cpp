#include "audio/cTSAudioCheats.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "sg/cTSSGSystemHelpers.h"
#include "rz/COMDirectors.h"

#include "game/original.h"
#include "game/owned.h"
#include "game/vtable.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersA.h"
#include "rz/MiscHelpersB.h"
#include "rz/RZAutoRef.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/RZMemory.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "rz/cTSIniFile.h"
#include "gz/cGZAny.h"
#include "gz/cGZRealtimeDebugDisplay.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZSnd.h"
#include "gz/cIGZSystemService.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cGZAllocatorService.h"
#include "sg/cTSSGSystem.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSSimSystem.h"
#include "rz/StaticGetters.h"
#include "ui/cTSUIToolHotKeyFilter.h"

#include <intrin.h>

#include <new>

// Library functions of the thread-safe statics protocol (our toolchain's copies, as the original
// code uses its own). The guard is a plain int.
extern "C" void __cdecl _Init_thread_header(int *target) noexcept;
extern "C" void __cdecl _Init_thread_footer(int *target) noexcept;
extern "C" void __cdecl _Init_thread_abort(int *target) noexcept;
extern "C" __declspec(thread) int _Init_thread_epoch; // our CRT's statics epoch, not the image's TLS block (docs/standalone-shape.md, "Owned statics")

// Owned mutable globals (standalone/owned_statics.cpp).
TS2_OWNED_STATIC(int, 10118ac);         // SimProbe debug-hook word (initialized to 6)
TS2_OWNED_STATIC(const char *, ff5f10); // Audio log channel name pointer (initialized to "TSAudio")
TS2_OWNED_STATIC(comdir::AudioDirectorStorage, 10cc328);
TS2_OWNED_STATIC(int, 10cc3d0);
// 41 COM director statics and their thread-safe-static guards (matching COMDirectorData.cpp).
TS2_OWNED_STATIC(comdir::DirectorStorage<0>, 10fff78);
TS2_OWNED_STATIC(comdir::DirectorStorage<1>, 10c9438); TS2_OWNED_STATIC(int, 10c949c);
TS2_OWNED_STATIC(comdir::DirectorStorage<2>, 10c9650); TS2_OWNED_STATIC(int, 10c96b4);
TS2_OWNED_STATIC(comdir::DirectorStorage<3>, 10caad8); TS2_OWNED_STATIC(int, 10cab3c);
TS2_OWNED_STATIC(comdir::DirectorStorage<4>, 10cad50); TS2_OWNED_STATIC(int, 10cadb4);
TS2_OWNED_STATIC(comdir::DirectorStorage<5>, 10cae30); TS2_OWNED_STATIC(int, 10cae94);
TS2_OWNED_STATIC(comdir::DirectorStorage<6>, 10cb6c0); TS2_OWNED_STATIC(int, 10cb724);
TS2_OWNED_STATIC(comdir::DirectorStorage<7>, 10cc098); TS2_OWNED_STATIC(int, 10cc0fc);
TS2_OWNED_STATIC(comdir::DirectorStorage<8>, 10cc150); TS2_OWNED_STATIC(int, 10cc1b4);
TS2_OWNED_STATIC(comdir::DirectorStorage<9>, 10cc7d0); TS2_OWNED_STATIC(int, 10cc834);
TS2_OWNED_STATIC(comdir::DirectorStorage<10>, 10da750); TS2_OWNED_STATIC(int, 10da7b4);
TS2_OWNED_STATIC(comdir::DirectorStorage<11>, 10dbfe0); TS2_OWNED_STATIC(int, 10dc044);
TS2_OWNED_STATIC(comdir::DirectorStorage<12>, 10df3c8); TS2_OWNED_STATIC(int, 10df42c);
TS2_OWNED_STATIC(comdir::DirectorStorage<13>, 10e67b8); TS2_OWNED_STATIC(int, 10e681c);
TS2_OWNED_STATIC(comdir::DirectorStorage<14>, 10e6828); TS2_OWNED_STATIC(int, 10e688c);
TS2_OWNED_STATIC(comdir::DirectorStorage<15>, 10e68b0); TS2_OWNED_STATIC(int, 10e6914);
TS2_OWNED_STATIC(comdir::DirectorStorage<16>, 10ecc20); TS2_OWNED_STATIC(int, 10ecc84);
TS2_OWNED_STATIC(comdir::DirectorStorage<17>, 10ecc98); TS2_OWNED_STATIC(int, 10eccfc);
TS2_OWNED_STATIC(comdir::DirectorStorage<18>, 10f4d28); TS2_OWNED_STATIC(int, 10f4d8c);
TS2_OWNED_STATIC(comdir::DirectorStorage<19>, 10f4e20); TS2_OWNED_STATIC(int, 10f4e84);
TS2_OWNED_STATIC(comdir::DirectorStorage<20>, 10f4f50); TS2_OWNED_STATIC(int, 10f4fb4);
TS2_OWNED_STATIC(comdir::DirectorStorage<21>, 10f5038); TS2_OWNED_STATIC(int, 10f509c);
TS2_OWNED_STATIC(comdir::DirectorStorage<22>, 10f50a0); TS2_OWNED_STATIC(int, 10f5104);
TS2_OWNED_STATIC(comdir::DirectorStorage<23>, 10f5128); TS2_OWNED_STATIC(int, 10f518c);
TS2_OWNED_STATIC(comdir::DirectorStorage<24>, 10f5a40); TS2_OWNED_STATIC(int, 10f5aa4);
TS2_OWNED_STATIC(comdir::DirectorStorage<25>, 10f5ee8); TS2_OWNED_STATIC(int, 10f5f4c);
TS2_OWNED_STATIC(comdir::DirectorStorage<26>, 10faa78); TS2_OWNED_STATIC(int, 10faadc);
TS2_OWNED_STATIC(comdir::DirectorStorage<27>, 10fab10); TS2_OWNED_STATIC(int, 10fab74);
TS2_OWNED_STATIC(comdir::DirectorStorage<28>, 10fabc8); TS2_OWNED_STATIC(int, 10fac2c);
TS2_OWNED_STATIC(comdir::DirectorStorage<29>, 10faca8); TS2_OWNED_STATIC(int, 10fad0c);
TS2_OWNED_STATIC(comdir::DirectorStorage<30>, 10fad20); TS2_OWNED_STATIC(int, 10fad84);
TS2_OWNED_STATIC(comdir::DirectorStorage<31>, 10fadb0); TS2_OWNED_STATIC(int, 10fae14);
TS2_OWNED_STATIC(comdir::DirectorStorage<32>, 10faef8); TS2_OWNED_STATIC(int, 10faf5c);
TS2_OWNED_STATIC(comdir::DirectorStorage<33>, 10fc770); TS2_OWNED_STATIC(int, 10fc7d4);
TS2_OWNED_STATIC(comdir::DirectorStorage<34>, 10fd4f0); TS2_OWNED_STATIC(int, 10fd554);
TS2_OWNED_STATIC(comdir::DirectorStorage<35>, 10fdf60); TS2_OWNED_STATIC(int, 10fdfc4);
TS2_OWNED_STATIC(comdir::DirectorStorage<36>, 11031e0); TS2_OWNED_STATIC(int, 1103244);
TS2_OWNED_STATIC(comdir::DirectorStorage<37>, 1103260); TS2_OWNED_STATIC(int, 11032c4);
TS2_OWNED_STATIC(comdir::DirectorStorage<38>, 1107528); TS2_OWNED_STATIC(int, 110758c);
TS2_OWNED_STATIC(comdir::DirectorStorage<39>, 1107598); TS2_OWNED_STATIC(int, 11075fc);
TS2_OWNED_STATIC(comdir::DirectorStorage<40>, 1107d78); TS2_OWNED_STATIC(int, 1107ddc);

namespace comdir {

namespace {
using Slot0Args = uint32_t(__thiscall *)(void *);

inline int &SimProbeFlag() { return ts2_rva_10118ac; }
inline const char *&AudioLogChannel() { return ts2_rva_ff5f10; }
inline AudioDirector *AudioDirectorInstance() { return reinterpret_cast<AudioDirector *>(&ts2_rva_10cc328); }
inline int *AudioDirectorGuard() { return &ts2_rva_10cc3d0; }

template <unsigned N> struct DirectorSlot;
#define COMDIR_SLOT_SPEC(N, StaticRva, GuardRva) \
    template <> struct DirectorSlot<N> { \
        static rz::cCOMDirectorT<N> *Object() { return reinterpret_cast<rz::cCOMDirectorT<N> *>(&ts2_rva_##StaticRva); } \
        static int *Guard() { return &ts2_rva_##GuardRva; } \
    };
template <> struct DirectorSlot<0> {
    static rz::cCOMDirectorT<0> *Object() { return reinterpret_cast<rz::cCOMDirectorT<0> *>(&ts2_rva_10fff78); }
    static int *Guard() { return nullptr; }
};
COMDIR_SLOT_SPEC(1, 10c9438, 10c949c)
COMDIR_SLOT_SPEC(2, 10c9650, 10c96b4)
COMDIR_SLOT_SPEC(3, 10caad8, 10cab3c)
COMDIR_SLOT_SPEC(4, 10cad50, 10cadb4)
COMDIR_SLOT_SPEC(5, 10cae30, 10cae94)
COMDIR_SLOT_SPEC(6, 10cb6c0, 10cb724)
COMDIR_SLOT_SPEC(7, 10cc098, 10cc0fc)
COMDIR_SLOT_SPEC(8, 10cc150, 10cc1b4)
COMDIR_SLOT_SPEC(9, 10cc7d0, 10cc834)
COMDIR_SLOT_SPEC(10, 10da750, 10da7b4)
COMDIR_SLOT_SPEC(11, 10dbfe0, 10dc044)
COMDIR_SLOT_SPEC(12, 10df3c8, 10df42c)
COMDIR_SLOT_SPEC(13, 10e67b8, 10e681c)
COMDIR_SLOT_SPEC(14, 10e6828, 10e688c)
COMDIR_SLOT_SPEC(15, 10e68b0, 10e6914)
COMDIR_SLOT_SPEC(16, 10ecc20, 10ecc84)
COMDIR_SLOT_SPEC(17, 10ecc98, 10eccfc)
COMDIR_SLOT_SPEC(18, 10f4d28, 10f4d8c)
COMDIR_SLOT_SPEC(19, 10f4e20, 10f4e84)
COMDIR_SLOT_SPEC(20, 10f4f50, 10f4fb4)
COMDIR_SLOT_SPEC(21, 10f5038, 10f509c)
COMDIR_SLOT_SPEC(22, 10f50a0, 10f5104)
COMDIR_SLOT_SPEC(23, 10f5128, 10f518c)
COMDIR_SLOT_SPEC(24, 10f5a40, 10f5aa4)
COMDIR_SLOT_SPEC(25, 10f5ee8, 10f5f4c)
COMDIR_SLOT_SPEC(26, 10faa78, 10faadc)
COMDIR_SLOT_SPEC(27, 10fab10, 10fab74)
COMDIR_SLOT_SPEC(28, 10fabc8, 10fac2c)
COMDIR_SLOT_SPEC(29, 10faca8, 10fad0c)
COMDIR_SLOT_SPEC(30, 10fad20, 10fad84)
COMDIR_SLOT_SPEC(31, 10fadb0, 10fae14)
COMDIR_SLOT_SPEC(32, 10faef8, 10faf5c)
COMDIR_SLOT_SPEC(33, 10fc770, 10fc7d4)
COMDIR_SLOT_SPEC(34, 10fd4f0, 10fd554)
COMDIR_SLOT_SPEC(35, 10fdf60, 10fdfc4)
COMDIR_SLOT_SPEC(36, 11031e0, 1103244)
COMDIR_SLOT_SPEC(37, 1103260, 11032c4)
COMDIR_SLOT_SPEC(38, 1107528, 110758c)
COMDIR_SLOT_SPEC(39, 1107598, 11075fc)
COMDIR_SLOT_SPEC(40, 1107d78, 1107ddc)
#undef COMDIR_SLOT_SPEC

struct ComDispatch {
    template <typename Fn> static Fn ResolveSlot(const void *target, int slot) { return VirtualSlot<Fn>(target, slot); }
    static void AddRef(void *target) { static_cast<cIGZUnknown *>(target)->AddRef(); }
    static void Release(void *target) { static_cast<cIGZUnknown *>(target)->Release(); }
    static bool Query(void *target, uint32_t iid, void **out) { return static_cast<cIGZUnknown *>(target)->QueryInterface(iid, out); }
    static bool Answer(void *target, int slot) { return static_cast<uint8_t>(ResolveSlot<Slot0Args>(target, slot)(target)) != 0; }
    static void Call(void *target, int slot) { ResolveSlot<Slot0Args>(target, slot)(target); }
};
} // namespace

// ---------------------------------------------------------------------------------------------
// Constructors' helpers

bool SimProbe()
{
    // 0x416530 is an SEH-guarded probe: `if (word at 0x10118ac == 0) call [0x10118b4]`, returning 1
    // normally and 0 when anything is raised. The word holds 6 in the image. The pointer at
    // 0x10118b4 is 0x415a90, which tests the same word and calls the pointer again, so a zero word
    // recurses until the stack overflows and the handler returns 0.
    return SimProbeFlag() != 0;
}

void AddTSSGHelper(rz::cRZCOMDllDirector *director)
{
    // 0x140fe3.
    director->AddDirector(GetDirector(kDir_TSSG));
}

void AddEngineHelper(rz::cRZCOMDllDirector *director)
{
    // 0x140ff3: the engine directors, in this order.
    static constexpr unsigned kOrder[] = {kDir_Event, kDir_CompGeom, kDir_Graphics, kDir_Draw2D, kDir_TSUI,
                                          kDir_TSPersist, kDir_TSSim, kDir_PathPlan, kDir_Expat, kDir_TSWeb};
    for (unsigned index : kOrder) director->AddDirector(GetDirector(index));
}

void StartEngineDirectors(cIGZCOM *com)
{
    // 0x14107c: the engine directors' OnStart with the application director's argument, in this order (TSSG is in the
    // list, unlike AddEngineHelper's, and Draw2D starts Font and Draw itself).
    static constexpr unsigned kOrder[] = {kDir_Event, kDir_CompGeom, kDir_Graphics, kDir_Draw2D, kDir_TSSG, kDir_TSUI,
                                          kDir_TSPersist, kDir_TSSim, kDir_PathPlan, kDir_Expat, kDir_TSWeb};
    for (unsigned index : kOrder) GetDirector(index)->OnStart(com);
}

// ---------------------------------------------------------------------------------------------
// OnStart of the service-registering directors

namespace {

constexpr uint32_t kSystemServiceIid = 0x287fb697;

// The COM object's GetClassObject: creates the service object of class `clsid` for interface `iid` (the answer in al).
bool CreateService(cIGZCOM *com, uint32_t clsid, uint32_t iid, void **out)
{
    return static_cast<uint8_t>(com->GetClassObject(clsid, iid, out)) != 0;
}

// The framework's AddSystemService(service).
void AddService(cIGZFrameWork *framework, cIGZSystemService *service)
{
    framework->AddSystemService(service);
}

void AddService(cIGZSystemService *service) { AddService(RZFramework(), service); }

// The framework's AddHook(the director's hooks face).
void AddHooks(cIGZFrameWork *framework, cIGZFrameWorkHooks *hooks)
{
    framework->AddHook(hooks);
}

// A local reference in a frame that releases it when an exception escapes (the original's unwind
// action is the unguarded release of RZAutoRef, which terminates if Release throws). Release() is the
// explicit release of the normal path, which the original runs in a noexcept region (the unwind map's
// action for that state is terminate()): a Release that throws ends the process there too.
struct LocalRef {
    void *p = nullptr;
    LocalRef() = default;
    LocalRef(const LocalRef &) = delete;
    LocalRef &operator=(const LocalRef &) = delete;
    ~LocalRef() noexcept
    {
        if (p) ComDispatch::Release(p);
    }
    void Release() noexcept
    {
        void *target = p;
        p = nullptr;
        if (target) ComDispatch::Release(target);
    }
};

// The shape of Event and Draw: the COM object creates the service, which is added even when nothing was created.
bool AddAlways(cIGZCOM *com, uint32_t clsid)
{
    void *out = nullptr;
    CreateService(com, clsid, kSystemServiceIid, &out);
    AddService(static_cast<cIGZSystemService *>(out));
    if (out) ComDispatch::Release(out);
    return true;
}

bool AddIfCreated(cIGZCOM *com, uint32_t clsid)
{
    void *out = nullptr;
    CreateService(com, clsid, kSystemServiceIid, &out);
    if (out) {
        AddService(static_cast<cIGZSystemService *>(out));
        ComDispatch::Release(out);
    }
    return true;
}

// SceneDBAnim, SceneGraph, TSWeb: one local reference, added even when nothing was created.
bool AddAlwaysFramed(cIGZCOM *com, uint32_t clsid)
{
    LocalRef out;
    CreateService(com, clsid, kSystemServiceIid, &out.p);
    AddService(static_cast<cIGZSystemService *>(out.p));
    out.Release();
    return true;
}

// The factory a table row registers: ours, or what stands for the game's while the class is still the game's.
void *FactoryOf(void *ours, uint32_t gameRva)
{
    return ours != nullptr ? ours : UnbuiltFactory(gameRva);
}

} // namespace

} // namespace comdir

namespace rz {

using namespace comdir;

// ---------------------------------------------------------------------------------------------
// The constructors' registration steps

void cRZCOMDllDirector::RunSteps(unsigned index)
{
    const DirectorSpec &spec = kDirectorSpecs[index];
    for (unsigned i = 0; i < spec.stepCount; ++i) {
        const Step &step = kSteps[spec.firstStep + i];
        switch (step.op) {
        case kAddCls:
            AddCls(step.a, FactoryOf(step.Factory(), step.b));
            break;
        case kAddClsDirect:
            AddClsDirect(step.a, FactoryOf(step.Factory(), step.b));
            break;
        case kAddDirector:
            AddDirector(GetDirector(step.a));
            break;
        case kAddDirectorIfPresent:
            // The original calls the getter once to test it and again to use it.
            if (GetDirector(step.a) != nullptr) AddDirector(GetDirector(step.a));
            break;
        case kAddClsIfSimProbe:
            if (SimProbe()) AddCls(step.a, FactoryOf(step.Factory(), step.b));
            break;
        case kAddTSSGHelper:
            AddTSSGHelper(this);
            break;
        case kAddEngineHelper:
            AddEngineHelper(this);
            break;
        }
    }
}

// ---------------------------------------------------------------------------------------------
// OnStart

template <> bool cCOMDirectorT<kDir_Event>::OnStart(cIGZCOM *com)
{
    // 0x1a83f5: the argument creates the service.
    return AddAlways(com, 0x3b1e8967);
}

template <> bool cCOMDirectorT<kDir_Draw>::OnStart(cIGZCOM *com)
{
    // 0x8b8030.
    return AddAlways(com, 0xab2ea3aa);
}

template <> bool cCOMDirectorT<kDir_Font>::OnStart(cIGZCOM *)
{
    // 0x90a048: the director's own COM object (slot 12).
    return AddIfCreated(GZCOM(), 0x20673960);
}

template <> bool cCOMDirectorT<kDir_UIScript>::OnStart(cIGZCOM *)
{
    // 0x85b355.
    return AddIfCreated(GZCOM(), 0xfa3562fb);
}

template <> bool cCOMDirectorT<kDir_RZMessage>::OnStart(cIGZCOM *com)
{
    // 0xc6ec41: the service object is fetched first.
    cIGZFrameWork *service = RZFramework();
    void *out = nullptr;
    CreateService(com, 0x252294e9, kSystemServiceIid, &out);
    if (out) {
        AddService(service, static_cast<cIGZSystemService *>(out));
        if (out) ComDispatch::Release(out);
    }
    return true;
}

template <> bool cCOMDirectorT<kDir_ResMan>::OnStart(cIGZCOM *com)
{
    // 0x9b33b0: added with slot 3 and then slot 11 of the service object (fetched again each time).
    void *out = nullptr;
    CreateService(com, 0x656b8f27, kSystemServiceIid, &out);
    if (out) {
        AddService(static_cast<cIGZSystemService *>(out));
        RZFramework()->AddToOnIdle(static_cast<cIGZSystemService *>(out));
        if (out) ComDispatch::Release(out);
    }
    return true;
}

template <> bool cCOMDirectorT<kDir_SceneDBAnim>::OnStart(cIGZCOM *)
{
    // 0x9d11d0.
    return AddAlwaysFramed(GZCOM(), 0x5afeed72);
}

template <> bool cCOMDirectorT<kDir_SceneGraph>::OnStart(cIGZCOM *)
{
    // 0xa34210.
    return AddAlwaysFramed(GZCOM(), 0x65074b5e);
}

template <> bool cCOMDirectorT<kDir_TSWeb>::OnStart(cIGZCOM *)
{
    // 0x1cb910.
    return AddAlwaysFramed(GZCOM(), 0x8bfc2f5c);
}

template <> bool cCOMDirectorT<kDir_SndEa>::OnStart(cIGZCOM *)
{
    // 0xb12c5f: the hooks, then one service; the result tells whether it was created and added.
    AddHooks(RZFramework(), this);
    void *out = nullptr;
    cIGZCOM *com = GZCOM();
    bool created = CreateService(com, 0x499b183a, kSystemServiceIid, &out);
    bool result = false;
    if (created && out) {
        AddService(static_cast<cIGZSystemService *>(out));
        result = true;
    }
    if (out) ComDispatch::Release(out);
    return result;
}

template <> bool cCOMDirectorT<kDir_Win>::OnStart(cIGZCOM *com)
{
    // 0x92f8da: the argument creates; the service object of the first call is used for both.
    cIGZFrameWork *service = RZFramework();
    AddHooks(service, this);
    void *out = nullptr;
    CreateService(com, 0x84174448, kSystemServiceIid, &out);
    if (out) {
        AddService(service, static_cast<cIGZSystemService *>(out));
        ComDispatch::Release(out);
        out = nullptr;
    }
    CreateService(com, 0xc2c2eb0f, kSystemServiceIid, &out);
    if (out) {
        AddService(service, static_cast<cIGZSystemService *>(out));
        ComDispatch::Release(out);
    }
    return true;
}

template <> bool cCOMDirectorT<kDir_HitMan>::OnStart(cIGZCOM *)
{
    // 0xb2a422.
    AddHooks(RZFramework(), this);
    void *out = nullptr;
    CreateService(GZCOM(), 0x7b1bd993, kSystemServiceIid, &out);
    if (out) {
        AddService(static_cast<cIGZSystemService *>(out));
        ComDispatch::Release(out);
        out = nullptr;
    }
    CreateService(GZCOM(), 0x3bc9e6e0, kSystemServiceIid, &out);
    if (out) {
        AddService(static_cast<cIGZSystemService *>(out));
        ComDispatch::Release(out);
    }
    return true;
}

template <> bool cCOMDirectorT<kDir_Sound>::OnStart(cIGZCOM *)
{
    // 0xb22420. The first object is released only when the second is requested.
    AddHooks(RZFramework(), this);
    void *out = nullptr;
    CreateService(GZCOM(), 0xe41ce9fd, kSystemServiceIid, &out);
    if (out) AddService(static_cast<cIGZSystemService *>(out));
    cIGZCOM *com = GZCOM();
    if (out) {
        void *old = out;
        out = nullptr;
        ComDispatch::Release(old);
    }
    CreateService(com, 0x7af85b98, kSystemServiceIid, &out);
    if (out) {
        AddService(static_cast<cIGZSystemService *>(out));
        if (out) ComDispatch::Release(out);
    }
    return true;
}

template <> bool cCOMDirectorT<kDir_Graphics>::OnStart(cIGZCOM *)
{
    // 0x154460: two services, each from a fresh slot 12 call; released in reverse order.
    LocalRef first;
    CreateService(GZCOM(), 0xbb637286, kSystemServiceIid, &first.p);
    AddService(static_cast<cIGZSystemService *>(first.p));
    LocalRef second;
    CreateService(GZCOM(), 0x855227cd, kSystemServiceIid, &second.p);
    AddService(static_cast<cIGZSystemService *>(second.p));
    second.Release();
    first.Release();
    return true;
}

template <> bool cCOMDirectorT<kDir_Draw2D>::OnStart(cIGZCOM *com)
{
    // 0x145f20: three services (the third with interface 0x4c9282f2), then the Font and Draw directors are started
    // with the same argument; the references are released in reverse order.
    LocalRef first;
    CreateService(GZCOM(), 0x20732180, kSystemServiceIid, &first.p);
    AddService(static_cast<cIGZSystemService *>(first.p));
    LocalRef second;
    CreateService(GZCOM(), 0x445fabbb, kSystemServiceIid, &second.p);
    AddService(static_cast<cIGZSystemService *>(second.p));
    LocalRef third;
    CreateService(GZCOM(), 0x4c9282f8, 0x4c9282f2, &third.p);
    AddService(static_cast<cIGZSystemService *>(third.p));
    GetDirector(kDir_Font)->OnStart(com);
    GetDirector(kDir_Draw)->OnStart(com);
    third.Release();
    second.Release();
    first.Release();
    return true;
}

// ---------------------------------------------------------------------------------------------
// OnStart of the directors that build their own services

namespace {

// `new T` of a class that is still the game's: operator new, then its original constructor `construct` (when the memory
// is not null). The original's frame frees the memory (sized delete) when the constructor throws.
template <typename Construct> void *NewGameObject(size_t size, Construct construct)
{
    void *memory = ::operator new(size);
    if (!memory) return nullptr;
    try {
        return construct(memory);
    } catch (...) {
        ::operator delete(memory, size);
        throw;
    }
}

// One service through a class object: the director's COM object creates it (clsid, iid), and when that succeeds the
// class object's QueryInterface gives the system-service face, which is added (null or not) and released. The class
// object is held by the caller's frame (`factory`) until it returns.
void AddThroughFactory(cIGZCOM *com, uint32_t clsid, uint32_t iid, LocalRef &factory)
{
    if (CreateService(com, clsid, iid, &factory.p)) {
        LocalRef service;
        ComDispatch::Query(factory.p, kSystemServiceIid, &service.p);
        AddService(static_cast<cIGZSystemService *>(service.p));
        service.Release();
    }
}

// The service object's slot 5, GetSystemService(id, iid, out), into a fresh reference (null when there is no service
// object): the 37-byte getters 0x20db8e, 0x20db69, 0x212e8c, 0x22b0b2, 0xb29d53, each `ref = 0; if (service)
// service->slot5(id, iid, &ref)` for its own pair.
void *QueryService(uint32_t id, uint32_t iid)
{
    void *out = nullptr;
    if (cIGZFrameWork *framework = RZFramework()) framework->GetSystemService(id, iid, &out);
    return out;
}

} // namespace

template <> bool cCOMDirectorT<kDir_TSPersist>::OnStart(cIGZCOM *)
{
    // 0x1d3e20: the persist system (0x268 bytes, our constructor 0x1d8b90 called through its adapter, which the difftest
    // replaces with its fake constructor), referenced; its +4 face (null for none) is added as a service and passed to the
    // service object's slot 11; then its slot 56 is called (no null check) and the reference released.
    void *system = NewGameObject(0x268, [](void *memory) -> void * { return cTSPersistSystemAdapters::Construct(memory, nullptr); });
    if (system) ComDispatch::AddRef(system);
    LocalRef held;
    held.p = system;
    void *face = system ? static_cast<uint8_t *>(system) + 4 : nullptr;
    AddService(static_cast<cIGZSystemService *>(face));
    RZFramework()->AddToOnIdle(static_cast<cIGZSystemService *>(face));
    ComDispatch::ResolveSlot<Slot0Args>(system, 56)(system);
    held.Release();
    return true;
}

template <> bool cCOMDirectorT<kDir_TSSG>::OnStart(cIGZCOM *com)
{
    // 0x2454c0: the SceneGraph and SceneDBAnim directors are started with the argument; then the scene-graph system
    // (0x3b8 bytes, our constructor of 0x246110 through its adapter) is referenced through its +0xc face and added when
    // there is one; then one service from this director's COM object, added when the creation succeeds.
    GetDirector(kDir_SceneGraph)->OnStart(com);
    GetDirector(kDir_SceneDBAnim)->OnStart(com);
    void *raw = NewGameObject(0x3b8, [](void *memory) -> void * { return nTSSG::cTSSGSystemAdapters::Construct(memory, nullptr); });
    void *face = raw ? static_cast<uint8_t *>(raw) + 0xc : nullptr;
    if (face) ComDispatch::AddRef(face);
    LocalRef held;
    held.p = face;
    if (face) AddService(static_cast<cIGZSystemService *>(face));
    LocalRef out;
    if (CreateService(GZCOM(), 0xec59ab08, kSystemServiceIid, &out.p)) AddService(static_cast<cIGZSystemService *>(out.p));
    out.Release();
    held.Release();
    return true;
}

template <> bool cCOMDirectorT<kDir_TSSim>::OnStart(cIGZCOM *)
{
    // 0x416370: the sim system (0x170 bytes, constructor 0x416810), referenced and added (null or not); then one service
    // through a class object (0x2cf22aa2 for 0x2cf22a9b).
    void *system = NewGameObject(0x170, [](void *memory) -> void * { return cTSSimSystemAdapters::Construct(memory, nullptr); });
    if (system) ComDispatch::AddRef(system);
    LocalRef held;
    held.p = system;
    AddService(static_cast<cIGZSystemService *>(system));
    LocalRef factory;
    AddThroughFactory(GZCOM(), 0x2cf22aa2, 0x2cf22a9b, factory);
    factory.Release();
    held.Release();
    return true;
}

template <> bool cCOMDirectorT<kDir_TSCommon>::OnStart(cIGZCOM *)
{
    // 0xcb5110: four services from this director's COM object, each added when its creation succeeds; the references
    // are held to the end and released in reverse order.
    LocalRef first;
    if (CreateService(GZCOM(), 0x4af76d96, kSystemServiceIid, &first.p)) AddService(static_cast<cIGZSystemService *>(first.p));
    LocalRef second;
    if (CreateService(GZCOM(), 0x2a490dda, kSystemServiceIid, &second.p)) AddService(static_cast<cIGZSystemService *>(second.p));
    LocalRef third;
    if (CreateService(GZCOM(), 0x4c8cc5b8, kSystemServiceIid, &third.p)) AddService(static_cast<cIGZSystemService *>(third.p));
    LocalRef fourth;
    if (CreateService(GZCOM(), 0xcdb467b8, kSystemServiceIid, &fourth.p)) AddService(static_cast<cIGZSystemService *>(fourth.p));
    fourth.Release();
    third.Release();
    second.Release();
    first.Release();
    return true;
}

template <> bool cCOMDirectorT<kDir_TSCAS>::OnStart(cIGZCOM *)
{
    // 0xcb54a0: three services through class objects, held to the end and released in reverse order.
    LocalRef first;
    AddThroughFactory(GZCOM(), 0xeb7d6500, 0xcb7d64f8, first);
    LocalRef second;
    AddThroughFactory(GZCOM(), 0x2c4f295b, 0x2c4f2954, second);
    LocalRef third;
    AddThroughFactory(GZCOM(), 0x0bcf1b60, 0x0bcf1b58, third);
    third.Release();
    second.Release();
    first.Release();
    return true;
}

template <> bool cCOMDirectorT<kDir_TSAppFW>::OnStart(cIGZCOM *com)
{
    // 0xc2beec. The service object is fetched once for most of the adds. One reference (`out`) is reused: the argument
    // creates three services, each added when one came back (the first two released at once, the third held); the
    // engine directors, TSCommon, TSCAS and Lua5 are started; one service from this director's COM object is added
    // (null or not) and released; the MadCow director is started with this director's COM object; the realtime debug
    // display (0x34 bytes, constructor 0x9704bb: ours) is referenced and added; the third service is released, and two more
    // come from the argument (the last one held); then the display and the last reference are released.
    cIGZFrameWork *service = RZFramework();
    LocalRef out;
    CreateService(com, 0xa3024279, kSystemServiceIid, &out.p);
    if (out.p) {
        AddService(service, static_cast<cIGZSystemService *>(out.p));
        out.Release();
    }
    CreateService(com, 0x04063236, kSystemServiceIid, &out.p);
    if (out.p) {
        AddService(service, static_cast<cIGZSystemService *>(out.p));
        out.Release();
    }
    CreateService(com, 0x252294e9, kSystemServiceIid, &out.p);
    if (out.p) AddService(service, static_cast<cIGZSystemService *>(out.p));
    StartEngineDirectors(com);
    GetDirector(kDir_TSCommon)->OnStart(com);
    GetDirector(kDir_TSCAS)->OnStart(com);
    GetDirector(kDir_Lua5)->OnStart(com);
    {
        LocalRef own;
        CreateService(GZCOM(), 0x8c6965a7, kSystemServiceIid, &own.p);
        AddService(static_cast<cIGZSystemService *>(own.p));
        own.Release();
    }
    rz::cRZCOMDllDirector *madCow = GetDirector(kDir_MadCow);
    cIGZCOM *ownCom = GZCOM();
    madCow->OnStart(ownCom);
    void *display = NewGameObject(sizeof(cGZRealtimeDebugDisplay), [](void *memory) -> void * { return cGZRealtimeDebugDisplayAdapters::Construct(memory, nullptr); });
    if (display) ComDispatch::AddRef(display);
    LocalRef held;
    held.p = display;
    if (display) AddService(service, static_cast<cIGZSystemService *>(display));
    out.Release();
    CreateService(com, 0x51814215, kSystemServiceIid, &out.p);
    if (out.p) {
        AddService(service, static_cast<cIGZSystemService *>(out.p));
        out.Release();
    }
    CreateService(com, 0x7181c501, kSystemServiceIid, &out.p);
    if (out.p) AddService(service, static_cast<cIGZSystemService *>(out.p));
    held.Release();
    out.Release();
    return true;
}

// ---------------------------------------------------------------------------------------------
// Hooks-face overrides. None of them has an EH frame: an exception leaves the local references
// unreleased, as in the original (plain holders, released explicitly).

template <> bool cCOMDirectorT<kDir_Sound>::PostAppInit()
{
    // 0xb224d9: the sound service (0x23cecba0, 0x106077d2); without one the result is false. Otherwise its slot 43 gives
    // an object, referenced, sent slot 3 (0xcc3014ee, no null check), released.
    ScopedRef sound{QueryService(0x23cecba0, 0x106077d2)};
    bool result = false;
    if (sound.mObject) {
        void *object = ComDispatch::ResolveSlot<void *(__thiscall *)(void *)>(sound.mObject, 43)(sound.mObject);
        if (object) ComDispatch::AddRef(object);
        // Precondition: sound->slot 43 always returns a valid object for the active sound service (no null check in 0xb224d9).
        ComDispatch::ResolveSlot<void(__thiscall *)(void *, uint32_t)>(object, 3)(object, 0xcc3014ee);
        result = true;
        if (object) ComDispatch::Release(object);
    }
    sound.ReleaseObject();
    return result;
}

template <> bool cCOMDirectorT<kDir_Sound>::PreAppShutdown()
{
    // 0xb2252e: the cached sound service (0x9c5b7e, still the game's), when there is one: its slot 34.
    if (GetCachedSoundProbe()) {
        void *sound = GetCachedSoundProbe();
        ComDispatch::ResolveSlot<Slot0Args>(sound, 34)(sound);
    }
    return true;
}

template <> bool cCOMDirectorT<kDir_HitMan>::PreAppInit()
{
    // 0xb2a4c3: four registrations on the service (0x56b906e, 0x656b8efc) through its slot 20 (no null check), then the
    // object the framework's COM object creates (0x2b2eb869 for 0x3af9866f; null or not) is passed to slot 15 of the
    // service (0x1af85bfb, 0x3af85bb7) and released. The first holder is released as RZAutoRef (exceptions swallowed),
    // the second as ScopedRef.
    RZAutoRef registry{QueryService(0x56b906e, 0x656b8efc)};
    using Register = void(__thiscall *)(void *, uint32_t, uint32_t, uint32_t);
    for (uint32_t id : {0xdb9a4f83u, 0xa3cd96cfu, 0x7b1acfcdu, 0xebfee345u})
        ComDispatch::ResolveSlot<Register>(registry.mObject, 20)(registry.mObject, 0x5b945038, id, 0);
    ScopedRef target{QueryService(0x1af85bfb, 0x3af85bb7)};
    void *created = nullptr;
    CreateService(::GZCOM(), 0x2b2eb869, 0x3af9866f, &created);
    // Precondition: target service (0x1af85bfb) is registered before HitMan::PreAppInit runs (no null check in 0xb2a4c3).
    ComDispatch::ResolveSlot<void(__thiscall *)(void *, void *)>(target.mObject, 15)(target.mObject, created);
    if (created) ComDispatch::Release(created);
    target.ReleaseObject();
    registry.ReleaseObject();
    return true;
}

template <> bool cCOMDirectorT<kDir_HitMan>::PreAppShutdown()
{
    // 0xb2a568: slot 4 of the service (0x1b2ce671, 0xbb1bd9a8) and slot 3 of the service (0xfbc9cd04, 0x7bba0cbd), each
    // when present; the second holder released with the /EHa catch (0x1be5d1), the first as ScopedRef.
    ScopedRef first{QueryService(0x1b2ce671, 0xbb1bd9a8)};
    if (first.mObject) ComDispatch::ResolveSlot<Slot0Args>(first.mObject, 4)(first.mObject);
    AllocatorServiceHolder second{QueryService(0xfbc9cd04, 0x7bba0cbd)};
    if (second.mService) ComDispatch::ResolveSlot<Slot0Args>(second.mService, 3)(second.mService);
    second.Release();
    first.ReleaseObject();
    return true;
}

// TSUI's OnStart and PostAppInit.
namespace {

// 0x5b7b88 (__thiscall, ret 0xc, EH frame; `this` and the third argument, the service's name, are not read): the COM
// object creates `clsid` for the system-service interface and, when it says yes, the object (null or not) is added as
// a system service (the service object's slot 3). The reference is released (also on unwind). Not hooked (a local
// helper of TSUI's OnStart).
void AddCreatedService(cIGZCOM *com, uint32_t clsid)
{
    LocalRef made;
    if (CreateService(com, clsid, kSystemServiceIid, &made.p)) {
        RZFramework()->AddSystemService(static_cast<cIGZSystemService *>(made.p));
    }
    made.Release();
}

} // namespace

template <> bool cCOMDirectorT<kDir_TSUI>::OnStart(cIGZCOM *com)
{
    // 0x5b72e7. The hooks face is added to the service object; WinCOM, Script, UIScript and XmlUtils start with this
    // director's COM object (+0x30); five system services are created with the argument (0x5b7b88). The dead
    // SafeDisc/SecuROM XBreak checks (0x5b68ba..0x5b6b22) and tool-class removals are dropped under the user-approved
    // XBreak drop (notes/decisions.md, 2026-12-21): authentic copies always keep all five tools.
    AddHooks(RZFramework(), this);
    for (unsigned index : {kDir_Win, kDir_Script, kDir_UIScript, kDir_XmlUtils}) GetDirector(index)->OnStart(mCOM);
    for (uint32_t clsid : {0x77aa34e6u, 0x7834ba24u, 0xebd09b02u, 0xac0874d8u, 0x8b0c79d6u}) AddCreatedService(com, clsid);
    return true;
}

template <> bool cCOMDirectorT<kDir_TSUI>::PreFrameWorkInit()
{
    // 0x5b7722. With the window service (0xc2c2eb0f, 0x22c2eb1f): this director's COM object creates 0x6786ddc5 (iid
    // 0x2786ddc5; the result not tested), its QueryInterface (0xa2ed067f, through 0x5b4484; no null check) gives an
    // object passed to the window service's slot 24 when non-null; both released. Then the 25 ids are sent to slot 3 of
    // the service (0x17aa3541, 0x47aa34da) when present, RegisterUIToolHotKeyFilter (0x5b7a9c) runs, and the two holders are
    // released (ScopedRef; the frame releases them too when an exception escapes).
    LocalRef window;
    window.p = QueryService(0xc2c2eb0f, 0x22c2eb1f);
    if (window.p) {
        LocalRef made;
        CreateService(GZCOM(), 0x6786ddc5, 0x2786ddc5, &made.p);
        LocalRef face;
        ComDispatch::Query(made.p, 0xa2ed067f, &face.p);
        if (face.p) ComDispatch::ResolveSlot<void(__thiscall *)(void *, void *)>(window.p, 24)(window.p, face.p);
        face.Release();
        made.Release();
    }
    LocalRef ids;
    ids.p = QueryService(0x17aa3541, 0x47aa34da);
    if (ids.p) {
        static constexpr uint32_t kIds[] = {0x380bff24, 0x2ca3dcdb, 0x17d98e3f, 0x27d98e43, 0x8c75943d, 0x77d98e46, 0x715335af,
                                            0x57aa295e, 0xcb983199, 0x17f5752a, 0x57d98e37, 0x77e17d08, 0xf155d4c0, 0x0c4484b2,
                                            0x47e17d13, 0x37e17d03, 0x47e17d0e, 0x37d5d3d7, 0x0b93f5c6, 0x6b943be0, 0x0ba6a89f,
                                            0xebaffbbd, 0x4c8004f5, 0x0d0cf3f7, 0xb534225f};
        for (uint32_t id : kIds) ComDispatch::ResolveSlot<void(__thiscall *)(void *, uint32_t)>(ids.p, 3)(ids.p, id);
    }
    RegisterUIToolHotKeyFilter();
    ids.Release();
    window.Release();
    return true;
}
namespace {
constexpr uint32_t kSettingsService = 0x0ac1887e; // the settings service (QueryService pair of 0x1cbaf3)
constexpr uint32_t kSettingsIid = 0x4bb0d269;
constexpr const char *kTSUISettingName = "livePIP"; // the setting PostAppInit reads
constexpr uint32_t kTSUISettingMessage = 0xac646794;
} // namespace

template <> bool cCOMDirectorT<kDir_TSUI>::PostAppInit()
{
    // 0x5b763c. The settings service (0x1cbaf3: 0x0ac1887e, 0x4bb0d269) when present reads a boolean setting (slot 9, the
    // name as a service-allocated string) into an AnyBoolean (false otherwise); a standard message (0x2c bytes from
    // RZMemory::Malloc, built as 0x1c033d does; referenced when the allocation worked, then used untested) gets the id
    // 0xac646794 (slot 5) and the value (slot 11) and is posted to the message server (0x9c5a89, still the game's; slot 4,
    // with 0). The message and the service are released; the frame releases them too when an exception escapes.
    LocalRef settings;
    settings.p = QueryService(kSettingsService, kSettingsIid);
    gz::AnyBoolean value(0);
    if (settings.p) {
        GZServiceString name(kTSUISettingName);
        ComDispatch::ResolveSlot<void(__thiscall *)(void *, void *, void *)>(settings.p, 9)(settings.p, &name, &value);
    }
    auto *raw = new cRZMessage2Standard; // RZMemory; null when the allocation failed
    LocalRef message;
    message.p = raw;
    if (message.p) ComDispatch::ResolveSlot<Slot0Args>(message.p, 1)(message.p);
    ComDispatch::ResolveSlot<void(__thiscall *)(void *, uint32_t)>(message.p, 5)(message.p, kTSUISettingMessage);
    ComDispatch::ResolveSlot<void(__thiscall *)(void *, uint32_t)>(message.p, 11)(message.p, value.mValue);
    void *server = GetCachedMessageServer();
    // Precondition: cached message server (0x9c5a89) is initialized before TSUI::PostAppInit runs (no null check in 0x5b763c).
    ComDispatch::ResolveSlot<void(__thiscall *)(void *, void *, uint32_t)>(server, 4)(server, message.p, 0);
    message.Release();
    settings.Release();
    return true;
}

#define RZ_COMDIR_INSTANTIATE(N) template class cCOMDirectorT<N>;
COMDIR_FOR_EACH_DIRECTOR(RZ_COMDIR_INSTANTIATE)
#undef RZ_COMDIR_INSTANTIATE

} // namespace rz

namespace comdir {

// ---------------------------------------------------------------------------------------------
// Getters of the function-local statics

template <unsigned N> void DirectorFns<N>::Destroy()
{
    using Self = rz::cCOMDirectorT<N>;
    DirectorSlot<N>::Object()->Self::~cCOMDirectorT();
}

template <unsigned N> rz::cRZCOMDllDirector *DirectorFns<N>::Get()
{
    // The thread-safe statics protocol, as GetCOMDirector: the guard is not above the thread's epoch (our
    // CRT's) once the static is built. The director is built in place: our class, our vtables.
    const DirectorSpec &spec = kDirectorSpecs[N];
    auto *object = DirectorSlot<N>::Object();
    if constexpr ((N == kDir_MadCow)) {
        return object;
    } else {
        if (spec.flags & kStaticInit) return object;
        int *volatile guardPtr = DirectorSlot<N>::Guard();
        int *guard = guardPtr;
        if (*guard > _Init_thread_epoch) {
            _Init_thread_header(guard);
            if (*guard == -1) {
                if (spec.flags & kGetterUnwinds) {
                    // The getter's EH frame abandons the guard when the constructor throws.
                    try {
                        ::new (object) rz::cCOMDirectorT<N>;
                    } catch (...) {
                        _Init_thread_abort(guard);
                        throw;
                    }
                } else {
                    ::new (object) rz::cCOMDirectorT<N>;
                }
                // The original registers a stub that destroys the static; ours registers Destroy.
                gRegisterExitHandler(&DirectorFns<N>::Destroy);
                _Init_thread_footer(guard);
            }
        }
        return object;
    }
}

#define COMDIR_INSTANTIATE(N) template struct DirectorFns<N>;
COMDIR_FOR_EACH_DIRECTOR(COMDIR_INSTANTIATE)
#undef COMDIR_INSTANTIATE

void InitMadCow()
{
    // 0x1408d0: the director (its four AddCls) built on the global, then atexit of its destructor (the original
    // registers the stub 0xd98a00).
    ::new (DirectorSlot<kDir_MadCow>::Object()) rz::cCOMDirectorT<kDir_MadCow>;
    gRegisterExitHandler(&DirectorFns<kDir_MadCow>::Destroy);
}

rz::cRZCOMDllDirector *GetDirector(unsigned index)
{
    static rz::cRZCOMDllDirector *(*const kGetters[kDirectorCount])() = {
#define COMDIR_GETTER(N) &DirectorFns<N>::Get,
        COMDIR_FOR_EACH_DIRECTOR(COMDIR_GETTER)
#undef COMDIR_GETTER
    };
    return kGetters[index]();
}

// ---------------------------------------------------------------------------------------------
// The audio director

namespace {

constexpr uint32_t kAudioServiceClass = 0x499b183a; // asked of the framework object by OnStart
constexpr uint32_t kAudioServiceIid = 0x899b182d;
constexpr const char *kSourceFileName = "C:\\dev\\sims2remaster\\DL\\TS\\TSAudioD\\source\\TSAudioCOMDirector.cpp";
constexpr const char *kNoSoundHardwareText = "No sound hardware is present.\n";
constexpr const char *kBeginPreAppInitText = "TSAudio: Begin PreAppInit\n";
constexpr const char *kEndPreAppInitText = "TSAudio: End PreAppInit\n";
constexpr const char *kSims2LoadText = "Sims2Load";

// A line for the log: a cRZStd built for (mode 8, source file, line), then its slot 2 called (cdecl,
// this first) with a channel word, a level and the text.
void WriteLog(uint32_t line, const char *channel, int32_t level, const char *text)
{
    cRZStd log(8, const_cast<char *>(kSourceFileName), line);
    cRZStd *const report = &log; // Report through the table, as the original
    report->Report(channel, level, const_cast<char *>(text));
}

} // namespace

// Our tables under C names (AudioDirector::Own*VTable, for the vtable pairs).
#pragma comment(linker, "/alternatename:_ts2_comdir_AudioDirector_vftable=??_7AudioDirector@comdir@@6BcIGZCOMDirector@@@")
#pragma comment(linker, "/alternatename:_ts2_comdir_AudioDirector_hooks_vftable=??_7AudioDirector@comdir@@6BcIGZFrameWorkHooks@@@")
#pragma comment(linker, "/alternatename:_ts2_comdir_AudioDirector_target_vftable=??_7AudioDirector@comdir@@6B@")
extern "C" const OwnedVTable ts2_comdir_AudioDirector_vftable, ts2_comdir_AudioDirector_hooks_vftable,
    ts2_comdir_AudioDirector_target_vftable;

const void *AudioDirector::OwnVTable() { return &ts2_comdir_AudioDirector_vftable; }
const void *AudioDirector::OwnHooksVTable() { return &ts2_comdir_AudioDirector_hooks_vftable; }
const void *AudioDirector::OwnMessageTargetVTable() { return &ts2_comdir_AudioDirector_target_vftable; }

void AssignRef(cIGZUnknown *&field, void *object) { reinterpret_cast<RZUnknownSlot *>(&field)->Assign(object); }

AudioServiceRefs::~AudioServiceRefs()
{
    // Slot 2 of each set reference, from the last (the original does not clear the words).
    for (unsigned i = kCount; i-- > 0;)
        if (refs[i]) refs[i]->Release();
}

AudioDirector::AudioDirector()
{
    // (the original stores a table at +0x64 first, 0xda49bc, and overwrites it before anything else runs)
    for (unsigned i = 0; i < kAudioClassCount; ++i)
        AddCls(kAudioClasses[i].clsid, FactoryOf(kAudioClasses[i].Factory(), kAudioClasses[i].factoryRva));
    // Sound, HitMan, SndEa, Freshness (through the jump at 0xb0e1d0), HitMp3, Speex.
    AddDirector(GetDirector(kDir_Sound));
    AddDirector(GetDirector(kDir_HitMan));
    AddDirector(GetDirector(kDir_SndEa));
    AddDirector(GetDirector(kDir_Freshness));
    AddDirector(GetDirector(kDir_HitMp3));
    AddDirector(GetDirector(kDir_SpeexCodec));
    mMessageIds.insert(0xca);
    mMessageIds.insert(0xcb);
    mMessageIds.insert(0xeded3807);
}

AudioDirector::~AudioDirector() = default;

bool AudioDirector::QueryInterface(uint32_t riid, void **out) { return cRZCOMDllDirector::QueryInterface(riid, out); }
uint32_t AudioDirector::AddRef() { return cRZCOMDllDirector::AddRef(); }
uint32_t AudioDirector::Release() { return cRZCOMDllDirector::Release(); }

namespace {
void DestroyAudioDirector() { AudioDirectorInstance()->AudioDirector::~AudioDirector(); }
} // namespace

AudioDirector *GetAudioDirector()
{
    // The thread-safe statics protocol, as DirectorFns<N>::Get; the getter's EH frame abandons the guard
    // when the constructor throws.
    auto *object = AudioDirectorInstance();
    auto *guard = AudioDirectorGuard();
    if (*guard > _Init_thread_epoch) {
        _Init_thread_header(guard);
        if (*guard == -1) {
            try {
                ::new (static_cast<void *>(object)) AudioDirector;
            } catch (...) {
                _Init_thread_abort(guard);
                throw;
            }
            // The original registers a stub that destroys the static; ours registers DestroyAudioDirector.
            gRegisterExitHandler(&DestroyAudioDirector);
            _Init_thread_footer(guard);
        }
    }
    return object;
}

bool AudioDirector::OnStart(cIGZCOM *com)
{
    // 0x20f454. The framework COM object (GZCOM) creates the audio service object (class 0x499b183a, interface
    // 0x899b182d); the service answers slot 5, and when it says yes the director's hooks are added to the application's
    // service object and `com` is passed to OnStart of Sound, HitMan, SndEa, Freshness and HitMp3, in that order.
    // Otherwise a line is logged. The reference is released on the way out (an exception releases it too; a Release
    // that throws ends the process).
    LocalRef service;
    CreateService(GZCOM(), kAudioServiceClass, kAudioServiceIid, &service.p);
    bool started = false;
    if (service.p && ComDispatch::Answer(service.p, 5)) {
        AddHooks(RZFramework(), this);
        for (unsigned index : {kDir_Sound, kDir_HitMan, kDir_SndEa, kDir_Freshness, kDir_HitMp3}) GetDirector(index)->OnStart(com);
        started = true;
    } else {
        WriteLog(0xbe, AudioLogChannel(), 2, kNoSoundHardwareText);
    }
    service.Release();
    return started;
}

bool AudioDirector::PreAppInit()
{
    // 0x20f571 (the walk comes before both lines).
    mMessageIds.AddNotifications(this, nullptr);
    WriteLog(0xd3, kSims2LoadText, 6, kBeginPreAppInitText);
    WriteLog(0xd4, kSims2LoadText, 6, kEndPreAppInitText);
    return true;
}

bool AudioDirector::PostAppShutdown()
{
    // 0x20f555.
    mMessageIds.RemoveNotifications(this, nullptr);
    return true;
}

// ---------------------------------------------------------------------------------------------
// The audio director's message handler (0x20e7c7)

namespace {

constexpr uint32_t kMessage2Iid = 0x65297976;      // cIGZMessage2, asked of the message
constexpr uint32_t kMsgAppInit = 0xca;             // the message types it was registered for (PreAppInit)
constexpr uint32_t kMsgAppShutdown = 0xcb;
constexpr uint32_t kMsgAudioReset = 0xeded3807;
constexpr uint32_t kStartedIid = 0x89e51472;       // asked of reference 1 (slot 0) before it is used

constexpr const char *kFailResManText = "Failed to initialize resource manager.\n";
constexpr const char *kFailSoundMgrText = "Failed to initialize TSAudioSoundManager.\n";
constexpr const char *kFailStitcherMgrText = "Failed to initialize TSAudioSoundStitcherManager.\n";
constexpr const char *kFailMusicMgrText = "Failed to initialize TSAudioMusicManager.\n";
constexpr const char *kFailAmbienceMgrText = "Failed to initialize TSAudioAmbienceManager.\n";
constexpr const char *kFailEventHandlerText = "Failed to initialize TSAudioEventHandler.\n";
constexpr const char *kFailEventModifierText = "Failed to initialiaze TSAudioEventModifier.\n";

// The director's framework COM object (GZCOM, asked again for every service) creates class `clsid` for `iid`.
void CreateFromFramework(AudioDirector *director, uint32_t clsid, uint32_t iid, LocalRef &out)
{
    cIGZCOM *com = director->GZCOM();
    CreateService(com, clsid, iid, &out.p);
}

void LogFailure(uint32_t line, const char *text) { WriteLog(line, AudioLogChannel(), 2, text); }

// One service of the init message: created, then kept in `field` when it answers `checkSlot`. `logWhenNull`: a missing
// object logs too (only the first service does that); text nullptr logs nothing.
void KeepService(AudioDirector *director, LocalRef &holder, uint32_t clsid, uint32_t iid, cIGZUnknown *&field, uint32_t line, const char *text, bool logWhenNull)
{
    CreateFromFramework(director, clsid, iid, holder);
    if (holder.p && ComDispatch::Answer(holder.p, 3))
        AssignRef(field, holder.p);
    else if (text && (holder.p || logWhenNull))
        LogFailure(line, text);
}

// Message 0xca. The ten references in creation order (the holders are released in reverse at the end).
void StartAudioServices(AudioDirector *director)
{
    AudioServiceRefs &refs = director->mRefs;
    LocalRef r8, r0, r2, r3, r4, r6;
    KeepService(director, r8, 0xcce5d633, 0xcce5d62f, refs[8], 0xf8, kFailResManText, true);
    KeepService(director, r0, 0x6b8d3d09, 0x4b8d3d02, refs[0], 0, nullptr, false);
    CreateFromFramework(director, 0x4a47dc0d, 0x4ba8123a, r2);
    if (r2.p) {
        if (ComDispatch::Answer(r2.p, 15)) {
            AssignRef(refs[2], r2.p);
            cIGZUnknown *&splash = refs[AudioServiceRefs::kSplashSound];
            if (splash && !static_cast<cIGZSnd *>(splash)->IsPlaying()) { // it ended: again
                AssignRef(splash, nullptr);
                director->PlaySplashMusic(director->mSplashMusicKey);
            }
        } else {
            LogFailure(0x113, kFailSoundMgrText);
        }
    }
    KeepService(director, r3, 0xef73718f, 0x0f737196, refs[3], 0x120, kFailStitcherMgrText, false);
    KeepService(director, r4, 0x0bb90bdd, 0xabb90bdb, refs[4], 0x12d, kFailMusicMgrText, false);
    KeepService(director, r6, 0xebb90bd1, 0x8bb90bcc, refs[6], 0x13a, kFailAmbienceMgrText, false);
    LocalRef started; // what reference 1's object answers for kStartedIid (asked without testing the answer)
    LocalRef r5, r1, r7;
    KeepService(director, r5, 0x6c1a7e40, 0x6c1a7e3d, refs[5], 0x14a, kFailAmbienceMgrText, false);
    // Reference 1: the created object (the original uses it untested) is asked for kStartedIid and the object it gives
    // (untested too) answers slot 3.
    CreateFromFramework(director, 0x1c45c26d, 0xbb523bb2, r1);
    started.Release();
    ComDispatch::Query(r1.p, kStartedIid, &started.p);
    // Precondition: r1's kStartedIid query returns a valid started interface (no null check in 0x20e7c7).
    if (!ComDispatch::Answer(started.p, 3))
        LogFailure(0x154, kFailEventHandlerText);
    else
        AssignRef(refs[1], r1.p);
    KeepService(director, r7, 0x0c0d3773, 0xec0d3755, refs[7], 0x162, kFailEventModifierText, false);

    nTSSG::RegisterCheatIfTestingEnabled(new cTSAudioEventCheat);
    nTSSG::RegisterCheatIfTestingEnabled(new cTSAudioEventHandlerCheat);

    // Reference 9 goes to the sound service (0x9c5b7e, still the game's): its slot 13 makes an object whose slot 6
    // object takes the reference (slot 33); the made object is handed back (slot 8) and the reference dropped.
    LocalRef sound;
    sound.p = GetCachedSoundProbe();
    if (sound.p) ComDispatch::AddRef(sound.p);
    if (sound.p && refs[9]) {
        LocalRef made;
        ComDispatch::ResolveSlot<void(__thiscall *)(void *, uint32_t, uint32_t, void **, uint32_t, uint32_t, uint32_t, uint32_t)>(sound.p, 13)(sound.p, 0x2bc250e7, 0x5b523ba4, &made.p, 0, 0,
                                                                                                                                      0, 0);
        // Precondition: sound->slot 13 returns a valid object and its slot 6 returns a valid target (no null checks in 0x20e7c7).
        void *target = ComDispatch::ResolveSlot<void *(__thiscall *)(void *)>(made.p, 6)(made.p);
        ComDispatch::ResolveSlot<void(__thiscall *)(void *, void *)>(target, 33)(target, refs[9]);
        ComDispatch::ResolveSlot<void(__thiscall *)(void *, void *)>(sound.p, 8)(sound.p, made.p);
        AssignRef(refs[9], nullptr);
        made.Release();
    }
    sound.Release();
    r7.Release();
    r1.Release();
    r5.Release();
    started.Release();
    r6.Release();
    r4.Release();
    r3.Release();
    r2.Release();
    r0.Release();
    r8.Release();
}

// Message 0xcb: each reference that is set is shut down (slot 4; reference 2: slot 16; reference 1: slot 4 of what it
// answers for kStartedIid, when it answers) and cleared, in this order. Reference 9 is left alone.
void StopAudioServices(AudioDirector *director)
{
    AudioServiceRefs &refs = director->mRefs;
    if (refs[1]) {
        LocalRef started;
        if (ComDispatch::Query(refs[1], kStartedIid, &started.p)) ComDispatch::ResolveSlot<Slot0Args>(started.p, 4)(started.p);
        AssignRef(refs[1], nullptr);
        started.Release();
    }
    for (unsigned index : {4u, 5u, 6u, 3u, 2u, 0u, 7u, 8u}) {
        if (!refs[index]) continue;
        ComDispatch::Call(refs[index], index == 2 ? 16 : 4);
        AssignRef(refs[index], nullptr);
    }
}

} // namespace

bool AudioDirector::DoMessage(void *message)
{
    // 0x20e7c7.
    if (!message) return false;
    AudioDirector *director = this;
    LocalRef asked; // the message's answer for cIGZMessage2, released on the way out whatever happens
    bool handled = false;
    if (ComDispatch::Query(message, kMessage2Iid, &asked.p)) {
        uint32_t type = ComDispatch::ResolveSlot<Slot0Args>(message, 4)(message);
        if (type == kMsgAppInit) {
            StartAudioServices(director);
            handled = true;
        } else if (type == kMsgAppShutdown) {
            StopAudioServices(director);
        } else if (type == kMsgAudioReset) {
            ApplyDefaultOutputMode();
            StartSplashMusic();
        }
    }
    asked.Release();
    return handled;
}

} // namespace comdir

// ---- the game's RVAs (src/hook/tables/COMDirectors.cpp) ----

namespace comdir {

AudioDirector *__fastcall AudioDirectorAdapters::Construct(void *memory, void *) { return ::new (memory) AudioDirector; }
void __fastcall AudioDirectorAdapters::Destruct(cIGZCOMDirector *face, void *)
{
    [[msvc::forceinline_calls]] static_cast<AudioDirector *>(face)->AudioDirector::~AudioDirector();
}
AudioDirector *__fastcall AudioDirectorAdapters::DeletingDestructor(cIGZCOMDirector *face, void *, uint32_t flags)
{
    auto *self = static_cast<AudioDirector *>(face);
    [[msvc::forceinline_calls]] self->AudioDirector::~AudioDirector();
    if (flags & 1) ::operator delete(self, sizeof(AudioDirector));
    return self;
}
uint32_t __fastcall AudioDirectorAdapters::GetDirectorID(cIGZCOMDirector *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<AudioDirector *>(face)->AudioDirector::GetDirectorID();
}
bool __fastcall AudioDirectorAdapters::OnStart(cIGZCOMDirector *face, void *, cIGZCOM *com)
{
    [[msvc::forceinline_calls]] return static_cast<AudioDirector *>(face)->AudioDirector::OnStart(com);
}
bool __fastcall AudioDirectorAdapters::PreAppInit(cIGZFrameWorkHooks *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<AudioDirector *>(face)->AudioDirector::PreAppInit();
}
bool __fastcall AudioDirectorAdapters::PostAppShutdown(cIGZFrameWorkHooks *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<AudioDirector *>(face)->AudioDirector::PostAppShutdown();
}
bool __fastcall AudioDirectorAdapters::TargetQueryInterface(cIGZMessageTarget2 *face, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return static_cast<AudioDirector *>(face)->AudioDirector::QueryInterface(riid, out);
}
uint32_t __fastcall AudioDirectorAdapters::TargetAddRef(cIGZMessageTarget2 *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<AudioDirector *>(face)->AudioDirector::AddRef();
}
uint32_t __fastcall AudioDirectorAdapters::TargetRelease(cIGZMessageTarget2 *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<AudioDirector *>(face)->AudioDirector::Release();
}
bool __fastcall AudioDirectorAdapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    [[msvc::forceinline_calls]] return static_cast<AudioDirector *>(face)->AudioDirector::DoMessage(message);
}

} // namespace comdir
