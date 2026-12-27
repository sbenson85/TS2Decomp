#include "app/AppBase.h"

#include "app/ExceptionReporter.h"
#include "game/import_slots.h"

#define NOMINMAX
#include <windows.h>

#include <cstring>
#include <new>

namespace appbase {
namespace {

constexpr IatSlot kIatSetUnhandledExceptionFilter = &ts2_rva_d9a1b4;
constexpr IatSlot kIatLoadLibraryA = &ts2_rva_d9a128, kIatGetProcAddress = &ts2_rva_d9a124,
                  kIatFreeLibrary = &ts2_rva_d9a120;

// The kernel32 name and the function looked up in it (the image's own strings, same text).
constexpr char kKernelName[] = "kernel32.dll";
constexpr char kDebuggerFunctionName[] = "IsDebuggerPresent";

} // namespace

// ---- 0x1c3cb0 / 0x1c02fb / 0x1c04a4 ----

uint8_t __fastcall AppBaseAdapters::StringEqualsCString(const std::string *self, void *, const char *text)
{
    return *self == text;
}

std::set<uint32_t> *__fastcall AppBaseAdapters::ConstructIdSet(std::set<uint32_t> *self, void *)
{
    return new (self) std::set<uint32_t>();
}

uint8_t __fastcall AppBaseAdapters::InsertId(std::set<uint32_t> *self, void *, uint32_t id)
{
    return self->insert(id).second;
}

// ---- the exception reporter's small members ----

uint8_t ExceptionReporterObject::SetEnabled(uint32_t enable)
{
    using SetFilter = void *(__stdcall *)(void *);
    // Only the low byte of the argument is tested.
    if (static_cast<uint8_t>(enable) != 0) {
        if (mEnabled == 0) {
            mEnabled = 1;
            mPreviousFilter = ImportSlot<SetFilter, kIatSetUnhandledExceptionFilter>()(FilterStub());
        }
    } else if (mEnabled != 0) {
        void *const previous = mPreviousFilter;
        mEnabled = 0;
        ImportSlot<SetFilter, kIatSetUnhandledExceptionFilter>()(previous);
        mPreviousFilter = nullptr;
    }
    return 1;
}

void ExceptionReporterObject::SetNames(const cRZString *report, const cRZString *dump)
{
    mReportName.mString = report->mString;
    mDumpName.mString = dump->mString;
}

void ExceptionReporterObject::SetExecuteHandler(uint8_t value)
{
    mExecuteHandler = value;
}

void ExceptionReporterObject::SetLevel(uint32_t index, uint8_t value)
{
    mLevels[index] = value;
}

uint8_t __fastcall ExceptionReporterAdapters::SetEnabled(ExceptionReporterObject *self, void *, uint32_t enable)
{
    return self->ExceptionReporterObject::SetEnabled(enable);
}

void __fastcall ExceptionReporterAdapters::SetNames(ExceptionReporterObject *self, void *, const cRZString *report, const cRZString *dump)
{
    self->ExceptionReporterObject::SetNames(report, dump);
}

void __fastcall ExceptionReporterAdapters::SetExecuteHandler(ExceptionReporterObject *self, void *, uint8_t value)
{
    self->ExceptionReporterObject::SetExecuteHandler(value);
}

void __fastcall ExceptionReporterAdapters::SetLevel(ExceptionReporterObject *self, void *, uint32_t index, uint8_t value)
{
    self->ExceptionReporterObject::SetLevel(index, value);
}

// ---- 0x1bd019 ----

uint8_t __cdecl DebuggerPresentCached()
{
    void *&debuggerFunction = ts2_rva_10cb074;
    uint8_t &debuggerPresent = ts2_rva_10cb078;
    if (debuggerFunction == nullptr) {
        HMODULE module = ImportSlot<HMODULE(__stdcall *)(const char *), kIatLoadLibraryA>()(kKernelName);
        if (module) {
            debuggerFunction = ImportSlot<void *(__stdcall *)(HMODULE, const char *), kIatGetProcAddress>()(
                module, kDebuggerFunctionName);
            if (debuggerFunction) {
                if (reinterpret_cast<uint32_t(__stdcall *)()>(debuggerFunction)()) debuggerPresent = 1;
            }
            ImportSlot<BOOL(__stdcall *)(HMODULE), kIatFreeLibrary>()(module);
        }
    }
    return debuggerPresent;
}

} // namespace appbase
