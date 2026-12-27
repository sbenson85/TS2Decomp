// The framework and COM registry of golden_persist. Every call the tests don't expect ends the program.
#include "fixtures.h"

#include "gz/cGZDBSegmentPackedFile.h"
#include "gz/cGZExpatXmlParser.h"
#include "gz/cGZLua5.h"
#include "gz/cGZXmlWriter.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "rz/RZFrameworkHelpers.h"

#include <cstdio>
#include <cstdlib>

namespace golden::persist {
namespace {

constexpr uint32_t kXmlWriterClass = 0xed50b6acu;
constexpr uint32_t kPackedFileClass = 0x086d4a89u;

[[noreturn]] void Unexpected(const char *what)
{
    std::fprintf(stderr, "golden_persist: an unexpected call: %s\n", what);
    std::abort();
}

// The registry: the interpreter's threads, the XML writer and parser, and package files.
class Registry final : public cIGZCOM {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t GetClassObject(uint32_t classId, uint32_t iid, void **out) override
    {
        if (classId == cGZLua5Thread::kClsid) return cGZLua5Thread::Create(iid, out);
        if (classId == kXmlWriterClass) return cGZXmlWriterAdapters::CreateBufferWriter()->QueryInterface(iid, out);
        if (classId == cGZExpatXmlParser::kClassId) return cGZExpatXmlParserAdapters::Create()->QueryInterface(iid, out);
        if (classId == kPackedFileClass) return (new cGZDBSegmentPackedFile)->QueryInterface(iid, out);
        return false;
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

// The framework: only the root COM director asks it, for the registry.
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
    Registry mCom;
};

} // namespace

Services::Services()
{
    // Lives on: the COM director keeps the registry it got first.
    static Framework framework;
    GlobalFrameworkFace() = UnidentifiedFrameworkReference() = static_cast<cIGZFrameWork *>(&framework);
}

Services::~Services() { GlobalFrameworkFace() = UnidentifiedFrameworkReference() = nullptr; }

} // namespace golden::persist
