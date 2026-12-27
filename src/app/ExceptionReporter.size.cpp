#include "app/ExceptionReporter.h"

#include "game/import_slots.h"
#include "gz/GZCOM.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/RZMemory.h"
#include "rz/cRZMessage2Standard.h"

#define NOMINMAX
#include <windows.h>

#include <cstring>
#include <new>

namespace appbase {
namespace {

// The two names the constructor gives the report and the dump, and their file extensions.
constexpr const char kReportName[] = "Exception Report";
constexpr const char kDumpName[] = "Minidump";
constexpr const char kReportExtension[] = ".txt";
constexpr const char kDumpExtension[] = ".mdmp";

// The extra-data section of the report file: its header, its "label: value" line and its end line.
constexpr const char kExtraHeader[] = "\r\nExtra Exception Data:\r\n";
constexpr const char kExtraFormat[] = "%s: %s";
constexpr const char kExtraFooter[] = "Extra Exception Data End:\r\n";
static_assert(sizeof(kExtraHeader) - 1 == 0x19 && sizeof(kExtraFooter) - 1 == 0x1b, "the lengths the original writes");

constexpr IatSlot kIatSetUnhandledExceptionFilter = &ts2_rva_d9a1b4, kIatGetCurrentProcess = &ts2_rva_d9a1b8,
                  kIatTerminateProcess = &ts2_rva_d9a1c0;

} // namespace

// ---- 0x1c1c8c ----

uint8_t __cdecl GetModuleDirectory(cIGZString *path, cIGZString *out)
{
    char drive[3] = {};
    char dir[0x100] = {};
    char name[0x100] = {};
    char ext[0x100] = {};
    const char *text = path->ToChar();
    SplitPath(text, drive, dir, name, ext);
    std::string joined;
    joined.assign(drive, std::strlen(drive));
    joined.append(dir, std::strlen(dir));
    out->FromChar(joined.c_str(), static_cast<uint32_t>(joined.size()));
    return joined.empty() ? 0 : 1;
}

// ---- 0x1bd001 ----

void __cdecl RemoveFilterAndTerminate()
{
    ImportSlot<void *(WINAPI *)(void *), kIatSetUnhandledExceptionFilter>()(nullptr);
    HANDLE process = ImportSlot<HANDLE(WINAPI *)(), kIatGetCurrentProcess>()();
    ImportSlot<BOOL(WINAPI *)(HANDLE, UINT), kIatTerminateProcess>()(process, 0xffffffffu);
}

// ---- 0x1bd42a, 0x1bac86, 0x1bac12, 0x1bb00a ----

void ExceptionReporterObject::SetDirectory(const cRZString *directory)
{
    reinterpret_cast<RZStringSlot *>(&mDirectory.mString)->Assign(directory->mString);
    // The last character is read at data()[size - 1] without a size check, as in the original.
    char last = mDirectory.mString.data()[mDirectory.mString.size() - 1];
    if (last != '\\' && last != '/') mDirectory.mString.push_back('\\');
}

void ExceptionReporterObject::AddListener(cIGZUnknown *listener)
{
    if (listener) listener->AddRef();
    // The list's node holds a counted reference (its element is an auto-reference type: the node's
    // copy takes one), so one reference stays after the Release below. ORIGINAL-BUG: the reporter's
    // destructor frees the nodes with the plain list cleanup and never releases them (a leak at exit).
    if (listener) listener->AddRef();
    mListeners.push_back(listener);
    if (listener) listener->Release();
}

void ExceptionReporterObject::AddExtraData(const char *label, const char *value, uint32_t)
{
    if (!mExtraStarted) {
        mExtraStarted = 1;
        mLog.WriteLine(kExtraHeader, sizeof(kExtraHeader) - 1);
    }
    cRZString text;
    text.Sprintf(kExtraFormat, label, value);
    mLog.WriteLine(text.mString.c_str(), static_cast<uint32_t>(text.mString.size()));
}

void ExceptionReporterObject::WriteExtraDataEnd()
{
    if (mExtraStarted) mLog.WriteLine(kExtraFooter, sizeof(kExtraFooter) - 1);
}

// ---- 0x1bd39f, 0x1bd339 ----

namespace {
// No C++ objects in a function with __try.
uint32_t CallListener(cIGZUnknown *listener, void *message)
{
    __try {
        return static_cast<ExceptionListener *>(listener)->DoMessage(message);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0; // unspecified in the original (whatever eax held)
    }
}
} // namespace

uint32_t ExceptionReporterObject::NotifyListener(cIGZUnknown *listener, void *message)
{
    return CallListener(listener, message);
}

void ExceptionReporterObject::Broadcast(uint32_t id)
{
    auto *message = new cRZMessage2Standard; // RZMemory; null when the allocation failed
    if (message) message->AddRef();
    // A failed allocation crashes here, as in the original (a call through a null object).
    message->SetType(id);
    for (auto it = mListeners.begin(); it != mListeners.end(); ++it) NotifyListener(static_cast<cIGZUnknown *>(*it), message);
    if (message) message->Release();
}

// ---- 0x1bd687 ----

void *ExceptionReporterObject::FilterStub()
{
    return const_cast<uint8_t *>(ts2_rva_1bd687);
}

// ---- 0x1ba914 ----

ExceptionReporterObject *ExceptionReporterObject::Construct()
{
    mDirectory.Construct();
    mReportName.Construct(kReportName);
    mDumpName.Construct(kDumpName);
    mReportFile.Construct();
    mDumpFile.Construct();
    ::new (&mLog) cRZTextFile();
    std::memset(mLevels, 0, sizeof(mLevels));
    mExecuteHandler = 0;
    mEnabled = 0;
    new (&mListeners) std::list<uint32_t>();
    for (uint32_t level = 0; level < 6; ++level) SetLevel(level, 1);

    cRZString module;
    GetModulePath(module.AsInterface());
    GetModuleDirectory(module.AsInterface(), mDirectory.AsInterface());

    // The file names: the report and dump names plus their extensions (the original's concatenation 0x1ba0fb is
    // std::string's operator+, library code).
    reinterpret_cast<RZStringSlot *>(&mReportFile.mString)->Assign(mReportName.mString + kReportExtension);
    reinterpret_cast<RZStringSlot *>(&mDumpFile.mString)->Assign(mDumpName.mString + kDumpExtension);

    ts2_rva_10caff0 = this;
    SetEnabled(1);
    return this;
}

// ---- 0x1baae3 ----

void ExceptionReporterObject::Destruct()
{
    SetEnabled(0);
    ts2_rva_10caff0 = nullptr;
    mListeners.~list();
    mLog.~cRZTextFile();
    mDumpFile.Destruct();
    mReportFile.Destruct();
    mDumpName.Destruct();
    mReportName.Destruct();
    mDirectory.Destruct();
}

} // namespace appbase
