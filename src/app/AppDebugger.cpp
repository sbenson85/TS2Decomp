#include "app/AppDebugger.h"
#include "rz/nGZLog.h"

#include "app/AppBase.h"
#include "app/AppInit.h"
#include "app/cTSWinCheatConsole.h"
#include "game/game.h"
#include "game/vtable.h"
#include "rz/RZAutoRef.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/RZFileStreams.h"
#include "rz/cGZAllocatorService.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZFile.h"
#include "gz/cIGZSystemService.h"

#define NOMINMAX
#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include "ifaces/cIGZOStream.h"

// The thread-safe-statics helpers of our CRT, used on the game's guard variable (as in rz/cGZAllocatorService.cpp).
extern "C" __declspec(thread) int _Init_thread_epoch;

namespace appdebugger {

namespace {

// The cached allocator service of 0x1e7190, 0x152b80 and 0x197100 (the game statics 0x10c95d4 / guard 0x10c95d8): from
// GetAllocatorService on first use.
cIGZAllocatorService *CachedAllocatorService()
{
    int *guard = &HelpersCachedAllocatorServiceGuard();
    void *&service = HelpersCachedAllocatorService();
    if (*guard > _Init_thread_epoch) {
        _Init_thread_header(guard);
        if (*guard == -1) {
            try {
                service = GetAllocatorService();
            } catch (...) {
                _Init_thread_abort(guard);
                throw;
            }
            _Init_thread_footer(guard);
        }
    }
    return static_cast<cIGZAllocatorService *>(service);
}

// A node of the std::list<std::string> the application's paths come in (0x20 bytes).
struct StringListNode {
    StringListNode *mNext;
    StringListNode *mPrev;
    std::string mText; // +0x08
};
static_assert(sizeof(StringListNode) == 0x20, "StringListNode layout");

// The std::string (MSVC 14.40, x86) as raw words: the buffer (inline up to 15 chars, else a pointer in its
// first word), the size and the capacity.
struct RawString {
    union {
        char mBuffer[16];
        char *mPointer;
    };
    uint32_t mSize;
    uint32_t mCapacity;
};
static_assert(sizeof(RawString) == 0x18, "RawString layout");
static_assert(sizeof(std::string) == sizeof(RawString), "RawString views a std::string");

// 0x1d5ea0 empties each node's string in place, through the allocator service rather than the string's own destructor,
// so the words of the std::string are written directly.
void EmptyThroughAllocatorService(std::string &string)
{
    RawString &text = reinterpret_cast<RawString &>(string);
    if (text.mCapacity > 0xf) FreeStringBuffer(&string, text.mPointer, text.mCapacity);
    text.mSize = 0;
    text.mCapacity = 0xf;
    text.mBuffer[0] = 0;
}

const char *CStr(const cRZString &s)
{
    return s.mString.c_str();
}

// 0x1be5d1's body: the service released inside catch(...) (the game is built /EHa, so a fault in the release is
// swallowed too).
void ReleaseCatchingAll(cIGZUnknown *service)
{
    __try {
        service->Release();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

} // namespace

// ---- 0x1bf8fb ----

LogServiceHolder *LogServiceHolder::Acquire()
{
    void *service = nullptr;
    if (cIGZFrameWork *framework = RZFramework()) framework->GetSystemService(kServiceId, kInterfaceId, &service);
    mService = static_cast<nGZLog::cIService *>(service);
    return this;
}

void LogServiceHolder::Release()
{
    if (mService) ReleaseCatchingAll(mService);
}

void __cdecl StoreCurrentThreadId(uint32_t *out)
{
    *out = GetCurrentThreadId();
}

// ---- the allocator service helpers ----

void *__stdcall AllocateListNodes(uint32_t count, uint32_t /*unused*/)
{
    return CachedAllocatorService()->Allocate(count << 5);
}

void __cdecl FreeStringBuffer(void * /*unusedA*/, void *mem, uint32_t /*unusedC*/)
{
    CachedAllocatorService()->Free(mem);
}

void __cdecl DestroyStringListNodes(ListHeader * /*list*/, void *sentinel)
{
    auto *head = static_cast<StringListNode *>(sentinel);
    head->mPrev->mNext = nullptr;
    StringListNode *node = head->mNext;
    while (node) {
        StringListNode *next = node->mNext;
        EmptyThroughAllocatorService(node->mText);
        FreeThroughAllocatorService(node, 1);
        node = next;
    }
}

// ---- the log-settings cheat files ----

} // namespace appdebugger

// The log parser's methods the cheat loading uses (gz/cGZLogParser.h).
namespace nGZCommandParser {

using appdebugger::LogServiceHolder;

void cGZLogParser::SetLogService(nGZLog::cIService *service)
{
    mState->mLogService = service;
}

void cGZLogParser::SetWindowService(cILogWindowService *service)
{
    mState->mWindowService = service;
}

void cGZLogParser::SetName(const char *name)
{
    mState->mName.assign(name, std::strlen(name));
}

void cGZLogParser::LoadServices()
{
    RZAutoRef windows{};
    if (cIGZFrameWork *framework = RZFramework())
        framework->GetSystemService(kWindowServiceId, cILogWindowService::kIid, &windows.mObject);
    LogServiceHolder logService;
    logService.Acquire();
    SetLogService(logService.mService);
    SetWindowService(static_cast<cILogWindowService *>(windows.mObject));
    logService.Release();
    windows.ReleaseObject();
}

void cGZLogParser::RunFile(const char *name)
{
    static_cast<cIBaseParser *>(mParser)->RunFile(name, 0);
}

} // namespace nGZCommandParser

namespace appdebugger {

void __cdecl PrepareCheatGlobal()
{
    nGZCommandParser::cGZLogParser &global = CheatGlobal();
    cRZString option;
    appinit::GetAppOptionText(0x4d4896ba, &option, 1, 0, 0xffffffffu);
    global.SetName(CStr(option));
    global.LoadServices();
}

void __cdecl LoadCheatFile(const cRZString *path)
{
    if (cRZFile::PathExists(*path->AsInterface())) {
        PrepareCheatGlobal();
        CheatGlobal().RunFile(CStr(*path));
    }
}

void __cdecl LoadLogSettingsCheats()
{
    ListHeader list{nullptr, 0};
    auto *sentinel = static_cast<StringListNode *>(AllocateListNodes(1, 0));
    sentinel->mNext = sentinel;
    sentinel->mPrev = sentinel;
    list.mHead = sentinel;
    appinit::GetAppOptionList(0xcc9f7591, &list, 1, 0, 0xffffffffu);

    // Each file name is tried in every directory in the list; the first directory that has it loads it
    // and ends that pass.
    struct Pass {
        const char *mFile;
        size_t mLength;
    };
    const Pass passes[2] = {{"LogSettings.cheat", 0x11}, {"UserLogSettings.cheat", 0x15}};
    for (const Pass &pass : passes) {
        for (auto *node = static_cast<StringListNode *>(list.mHead)->mNext; node != list.mHead; node = node->mNext) {
            cRZString path(node->mText.c_str());
            path.mString.append(pass.mFile, pass.mLength);
            bool found = cRZFile::PathExists(*path.AsInterface());
            if (found) LoadCheatFile(&path);
            if (found) break;
        }
    }

    DestroyStringListNodes(&list, list.mHead);
    FreeThroughAllocatorService(list.mHead, 1);
}

// ---- 0xc29d5a ----

void __cdecl SetupLogging()
{
    cIGZFrameWork *framework = RZFramework();
    cIGZCmdLine *commandLine = framework->CommandLine();

    // The debug level switch: "-gzdebuglevel:N" with N 0, 1 or 2 is passed on to the framework.
    cRZString levelText;
    levelText.Construct();
    {
        cRZString name;
        name.Construct("gzdebuglevel");
        bool present = commandLine->IsSwitchPresent(*name.AsInterface(), *levelText.AsInterface(), true);
        name.Destruct();
        if (present) {
            int32_t level = 2;
            if (std::sscanf(CStr(levelText), "%d", &level) == 1 && (level == 0 || level == 1 || level == 2))
                framework->SetDebugLevel(level);
        }
    }

    LogServiceHolder logService;
    logService.Acquire();
    nGZLog::cIService *log = logService.mService;

    // The two standard-handle adapters go to the framework as its streams 0 and 1, each AddRef'd first.
    // (The original tests each new result for null before the constructor, AddRef and the call; ours throws instead.)
    auto *stdOut = new nGZLog::cRZStdAdapter(0, "StdOut");
    stdOut->AddRef();
    framework->SetStream(0, stdOut);
    auto *stdErr = new nGZLog::cRZStdAdapter(1, "StdErr");
    stdErr->AddRef();
    framework->SetStream(1, stdErr);

    // The AppDebugger group.
    log->SetOutputGroupLevel("AppDebugger", "NoGroup", 5);
    log->SetFormatterFormat("AppDebugger", 7, "OldTimestampOff");

    // The caption back end "AppTitleBar" (not AddRef'd here: the log service keeps it).
    auto *caption = new nGZLog::cW32CaptionOutputBackEnd("AppTitleBar");
    log->AddOutput("AppTitleBar", caption);
    log->SetOutputEnabled("AppTitleBar", 0);

    // The cheat console service: counted, hidden, its stream face made the "AppConsole" output and its system service
    // face added to the framework.
    cITSWinCheatConsole *console = new cTSWinCheatConsole();
    console->AddRef();
    console->SetVisible(false);
    void *consoleStream = nullptr;
    if (console->QueryInterface(cTSWinCheatConsole::kQueryIdA, &consoleStream)) {
        log->AddStreamOutput("AppConsole", static_cast<cIGZOStream *>(consoleStream));
        log->SetOutputGroupLevel("AppConsole", "NoGroup", 4);
        log->SetFormatterFormat("AppConsole", 7, "OldTimestampOff");
        log->SetFormatterFormat("AppConsole", 2, "NoPreset");
        log->SetFormatterFormat("AppConsole", 3, "NoPreset");
    }
    void *consoleServiceRaw = nullptr;
    const bool gotService = console->QueryInterface(cTSWinCheatConsole::kQueryIdB, &consoleServiceRaw);
    auto *consoleService = static_cast<cIGZSystemService *>(consoleServiceRaw);
    if (gotService) framework->AddSystemService(consoleService);

    LoadLogSettingsCheats();

    // "-logServiceLevel:name" selects a level by name (-1: unknown, ignored).
    cRZString levelName;
    levelName.Construct();
    {
        cRZString name;
        name.Construct("logServiceLevel");
        bool present = commandLine->IsSwitchPresent(*name.AsInterface(), *levelName.AsInterface(), true);
        name.Destruct();
        if (present) {
            int32_t level = log->ParseLevelName(CStr(levelName));
            if (level != -1) log->SetLevelLimit(static_cast<uint32_t>(level));
        }
    }
    {
        cRZString name;
        name.Construct("loadLog");
        bool present = commandLine->IsSwitchPresent(*name.AsInterface());
        name.Destruct();
        if (present) log->SetOutputEnabled("AppLoadLog", 1);
    }
    {
        cRZString name;
        name.Construct("sessionLog");
        bool present = commandLine->IsSwitchPresent(*name.AsInterface());
        name.Destruct();
        if (present) {
            log->SetOutputEnabled("AppSessionLoadLog", 1);
            log->SetOutputEnabled("AppSessionSaveLog", 1);
            log->SetOutputEnabled("AppSessionAllLog", 1);
        }
    }

    levelName.Destruct();
    if (consoleStream) As<ifaces::cIGZOStream>(consoleStream)->Release();
    console->Release();
    stdErr->Release();
    stdOut->Release();
    logService.Release();
    levelText.Destruct();
    if (consoleService) consoleService->Release();
}

} // namespace appdebugger
