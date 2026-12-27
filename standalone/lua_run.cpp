// lua_run: the script interpreter's standalone program (docs/subsystems/lua-scripting.md): the scripts of lua_run_scenario.h
// run by our cGZLua5 and cGZLua5CommandGenerator on the Lua library we link (ts2lua50), with no game image and no game file.
//
//   lua_run         prints what the scripts wrote; the exit code is 0 when that is what they must write
//
// Built from our sources with no game image, as gmdc_decode is: CMakeLists.txt's gate (tools/noimage.py --check) keeps the exe
// only when no live code reaches an image address. tests/lua_run_acceptance.cpp gives the original's classes the same scripts.
#include "lua_run_scenario.h"

#include "gz/cGZLua5.h"
#include "gz/cGZLua5CommandGenerator.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "rz/RZFrameworkHelpers.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace {

[[noreturn]] void Unexpected(const char *what)
{
    std::fprintf(stderr, "lua_run: an unexpected call: %s\n", what);
    std::abort();
}

// The COM registry: the interpreter asks it for the objects of the threads scripts create.
class ComRegistry final : public cIGZCOM {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t GetClassObject(uint32_t classId, uint32_t iid, void **out) override
    {
        return classId == cGZLua5Thread::kClsid && cGZLua5Thread::Create(iid, out);
    }
    cIGZFrameWork *FrameWork() override { Unexpected("FrameWork"); }
    bool AddLibrary(const cIGZString &) override { Unexpected("AddLibrary"); }
    void FreeUnusedLibraries() override { Unexpected("FreeUnusedLibraries"); }
    bool CreateGuid(uint32_t *) override { Unexpected("CreateGuid"); }
    bool CreateGuids(uint32_t *, uint32_t) override { Unexpected("CreateGuids"); }
    bool RealInit() override { Unexpected("RealInit"); }
    void RealShutdown() override { Unexpected("RealShutdown"); }
    void SetServiceRunning(bool) override { Unexpected("SetServiceRunning"); }
    uint32_t EnumerateLibraries(LibraryCallback, void *) override { Unexpected("EnumerateLibraries"); }
    uint32_t EnumerateLibrariesToArray(void **, uint32_t *) override { Unexpected("EnumerateLibrariesToArray"); }
};

// The framework: the root COM director takes the registry from it when it is built.
class Framework final : public cIGZFrameWork {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool AddSystemService(cIGZSystemService *) override { Unexpected("AddSystemService"); }
    bool RemoveSystemService(cIGZSystemService *) override { Unexpected("RemoveSystemService"); }
    bool GetSystemService(uint32_t, uint32_t, void **) override { Unexpected("GetSystemService"); }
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
    cIGZCOM *GetCOMObject() override { return &mCom; }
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
    ComRegistry mCom;
};

} // namespace

int main()
{
    static Framework framework;
    GlobalFrameworkFace() = UnidentifiedFrameworkReference() = static_cast<cIGZFrameWork *>(&framework);

    const luarun::Result result = luarun::Run({&cGZLua5::Create, &cGZLua5CommandGenerator::Create});
    for (const std::string &line : result.lines) std::printf("%s\n", line.c_str());
    std::printf("%zu steps, %d failures\n", luarun::Steps().size(), result.failures);
    return result.failures == 0 ? 0 : 1;
}
