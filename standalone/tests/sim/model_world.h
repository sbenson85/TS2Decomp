#pragma once
// The services the neighbourhood's classes ask for: a framework whose COM object makes the classes registered with our
// COM director, and the game's globals (our cTSGlobals) with no lot loaded. Everything else is refused: a service or
// class the tests do not expect answers false, and a slot nobody should call throws.
#include "game/owned.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/RZCOMDllDirectorShape.h"
#include "rz/StaticGetters.h"
#include "ts/cTSGlobals.h"

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>

// Statics of the engine (standalone/owned_statics.cpp).
TS2_OWNED_STATIC(void *, 10cc288);   // the cache of TSGlobals
TS2_OWNED_STATIC(uint32_t, 10faf94); // the cache of the installed options' bits (app/AppInit.h)

namespace golden {

[[noreturn]] inline void Unexpected(const char *slot)
{
    throw std::logic_error(std::string("unexpected call of ") + slot);
}

// The one COM object of the program: the director keeps it once it has seen it.
class ModelCom final : public cIGZCOM {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t GetClassObject(uint32_t classId, uint32_t iid, void **out) override
    {
        return GetCOMDirector()->GetClassObject(classId, iid, out);
    }
    // Ids that are the same in every run.
    bool CreateGuid(uint32_t *out) override
    {
        *out = kGuid;
        return true;
    }
    static constexpr uint32_t kGuid = 0x5e000001;

    cIGZFrameWork *FrameWork() override { Unexpected("COM FrameWork"); }
    bool AddLibrary(const cIGZString &) override { Unexpected("COM AddLibrary"); }
    void FreeUnusedLibraries() override { Unexpected("COM FreeUnusedLibraries"); }
    bool CreateGuids(uint32_t *, uint32_t) override { Unexpected("COM CreateGuids"); }
    bool RealInit() override { Unexpected("COM RealInit"); }
    void RealShutdown() override { Unexpected("COM RealShutdown"); }
    void SetServiceRunning(bool) override { Unexpected("COM SetServiceRunning"); }
    uint32_t EnumerateLibraries(LibraryCallback, void *) override { Unexpected("COM EnumerateLibraries"); }
    uint32_t EnumerateLibrariesToArray(void **, uint32_t *) override { Unexpected("COM EnumerateLibrariesToArray"); }
};
inline ModelCom gModelCom;

// The game's own globals, whose fields are set by the test rather than fetched from the services at start-up.
class ModelGlobals final : public cTSGlobals {
public:
    bool Init() override { return true; }
    bool Shutdown() override { return true; }
};

class ModelFramework final : public cIGZFrameWork {
public:
    explicit ModelFramework(cTSGlobals &globals) : mGlobals(globals) {}

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    cIGZCOM *GetCOMObject() override { return &gModelCom; }
    bool GetSystemService(uint32_t serviceId, uint32_t iid, void **out) override
    {
        return serviceId == cTSGlobals::kServiceId && mGlobals.QueryInterface(iid, out);
    }

    bool AddSystemService(cIGZSystemService *) override { Unexpected("AddSystemService"); }
    bool RemoveSystemService(cIGZSystemService *) override { Unexpected("RemoveSystemService"); }
    bool EnumSystemServices(cIGZUnknownEnumerator *, uint32_t, uint32_t) override { Unexpected("EnumSystemServices"); }
    bool AddHook(cIGZFrameWorkHooks *) override { Unexpected("AddHook"); }
    bool RemoveHook(cIGZFrameWorkHooks *) override { Unexpected("RemoveHook"); }
    bool AddToTick(cIGZSystemService *) override { Unexpected("AddToTick"); }
    bool RemoveFromTick(cIGZSystemService *) override { Unexpected("RemoveFromTick"); }
    bool AddToOnIdle(cIGZSystemService *) override { Unexpected("AddToOnIdle"); }
    bool RemoveFromOnIdle(cIGZSystemService *) override { Unexpected("RemoveFromOnIdle"); }
    uint32_t GetOnIdleInterval() override { Unexpected("GetOnIdleInterval"); }
    void SetOnIdleInterval(int32_t) override { Unexpected("SetOnIdleInterval"); }
    void OnTick(uint32_t) override { Unexpected("OnTick"); }
    void OnIdle() override { Unexpected("OnIdle"); }
    uint8_t IsTickEnabled() override { Unexpected("IsTickEnabled"); }
    void ToggleTick(uint32_t) override { Unexpected("ToggleTick"); }
    void Quit(int32_t) override { Unexpected("Quit"); }
    void AbortiveQuit(int32_t) override { Unexpected("AbortiveQuit"); }
    cIGZCmdLine *CommandLine() override { Unexpected("CommandLine"); }
    uint8_t IsInstall() override { Unexpected("IsInstall"); }
    uint32_t GetState() override { Unexpected("GetState"); }
    void *GetDebugStream() override { Unexpected("GetDebugStream"); }
    void *DefaultDebugStream() override { Unexpected("DefaultDebugStream"); }
    void *DebugStream() override { Unexpected("DebugStream"); }
    void SetDebugStream(void *) override { Unexpected("SetDebugStream"); }
    bool SetDebugLevel(int32_t) override { Unexpected("SetDebugLevel"); }
    int32_t GetDebugLevel() override { Unexpected("GetDebugLevel"); }
    void *StdOut() override { Unexpected("StdOut"); }
    void *StdErr() override { Unexpected("StdErr"); }
    void *StdIn() override { Unexpected("StdIn"); }
    bool GetStream(uint32_t, uint32_t, void **) override { Unexpected("GetStream"); }
    bool SetStream(uint32_t, void *) override { Unexpected("SetStream"); }
    void SetApplication(cIGZApp *) override { Unexpected("SetApplication"); }
    cIGZApp *Application() override { Unexpected("Application"); }
    void ReportException(const char *) override { Unexpected("ReportException"); }
    void *ExceptionNotificationObj() override { Unexpected("ExceptionNotificationObj"); }

private:
    cTSGlobals &mGlobals;
};

// Installs the services for the length of a test.
class ModelWorld {
public:
    ModelWorld() : mFramework(mGlobals)
    {
        mGlobals.AddRef(); // ours: the engine's references come and go
        GlobalFrameworkFace() = UnidentifiedFrameworkReference() = static_cast<cIGZFrameWork *>(&mFramework);
        SetOptions(0);
    }
    ~ModelWorld()
    {
        GlobalFrameworkFace() = UnidentifiedFrameworkReference() = nullptr;
        ts2_rva_10cc288 = nullptr;
        ts2_rva_10faf94 = 0;
    }
    ModelWorld(const ModelWorld &) = delete;
    ModelWorld &operator=(const ModelWorld &) = delete;

    // Objects of the class are made by `create`, from now on.
    template <class T> void AddClass(uint32_t classId, T *(*create)())
    {
        GetCOMDirector()->AddCls(classId, reinterpret_cast<void *>(create));
    }
    // What appinit::HasOptionBits answers from. The game asks its settings once and always sets the bit 0x1000.
    void SetOptions(uint32_t bits) { ts2_rva_10faf94 = bits | 0x1000; }
    cTSGlobals &Globals() { return mGlobals; }

private:
    ModelGlobals mGlobals;
    ModelFramework mFramework;
};

// A reference to one of the engine's counted objects, given back at the end of the scope.
struct ReleaseObject {
    template <class T> void operator()(T *object) const { object->Release(); }
};
template <class T> using Counted = std::unique_ptr<T, ReleaseObject>;

// Takes a reference to what a class's Create answers.
template <class T> Counted<T> Hold(T *object)
{
    object->AddRef();
    return Counted<T>(object);
}

} // namespace golden
