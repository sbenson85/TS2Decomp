// The size-profile members of src/rz/WinApiTables.h (0x1af60a, 0x1afb32, 0x1c0d9b; lane HQ).
#include "rz/WinApiTables.h"

#include "game/import_slots.h"
#include "rz/cRZCriticalSection.h"

#include <windows.h>

// The loaders' cells (owned statics): TryEnterCriticalSectionLoader's module, ShellExecuteLoader's module and procedure.
TS2_OWNED_STATIC(HMODULE, 10caea4);
TS2_OWNED_STATIC(HMODULE, 10caeb0);

namespace rz {

namespace {
using GetModuleHandleAFn = HMODULE(WINAPI *)(const char *);
using GetVersionFn = DWORD(WINAPI *)();
using FreeLibraryFn = BOOL(WINAPI *)(HMODULE);
using GetProcAddressFn = Proc(WINAPI *)(HMODULE, const char *);
using LoadLibraryAFn = HMODULE(WINAPI *)(const char *);

// The import slots the lookups call through (game/import_slots.h; tests bind them by kIat*).
constexpr IatSlot kIatGetModuleHandleA = &ts2_rva_d9a114;
constexpr IatSlot kIatGetVersion = &ts2_rva_d9a11c;
constexpr IatSlot kIatFreeLibrary = &ts2_rva_d9a120;
constexpr IatSlot kIatGetProcAddress = &ts2_rva_d9a124;
constexpr IatSlot kIatLoadLibraryA = &ts2_rva_d9a128;

Proc Lookup(HMODULE module, const char *name)
{
    return ImportSlot<GetProcAddressFn, kIatGetProcAddress>()(module, name);
}
} // namespace

WideFileFunctions *WideFileFunctions::Construct()
{
    HMODULE kernel = ImportSlot<GetModuleHandleAFn, kIatGetModuleHandleA>()("kernel32.dll");
    getLongPathNameA = Lookup(kernel, "GetLongPathNameA");
    getDiskFreeSpaceExA = Lookup(kernel, "GetDiskFreeSpaceExA");
    const bool nt = static_cast<int32_t>(ImportSlot<GetVersionFn, kIatGetVersion>()()) >= 0;
    if (nt) {
        createFile = Lookup(kernel, "CreateFileW");
        copyFile = Lookup(kernel, "CopyFileW");
        moveFileEx = Lookup(kernel, "MoveFileExW");
        findFirstFile = Lookup(kernel, "FindFirstFileW");
        deleteFile = Lookup(kernel, "DeleteFileW");
        getFileAttributes = Lookup(kernel, "GetFileAttributesW");
        setFileAttributes = Lookup(kernel, "SetFileAttributesW");
        getLongPathName = Lookup(kernel, "GetLongPathNameW");
        getTempPath = Lookup(kernel, "GetTempPathW");
        getDiskFreeSpaceEx = Lookup(kernel, "GetDiskFreeSpaceExW");
    } else {
        createFile = copyFile = moveFileEx = findFirstFile = deleteFile = nullptr;
        getFileAttributes = setFileAttributes = getLongPathName = getTempPath = getDiskFreeSpaceEx = nullptr;
    }
    wide = nt;
    return this;
}

TryEnterCriticalSectionLoader *TryEnterCriticalSectionLoader::Construct()
{
    const DWORD version = ImportSlot<GetVersionFn, kIatGetVersion>()();
    const bool windows95 = version >= 0x80000000u && static_cast<uint8_t>(version) <= 4 && static_cast<uint8_t>(version >> 8) == 0;
    if (!windows95) {
        HMODULE module = ImportSlot<LoadLibraryAFn, kIatLoadLibraryA>()("Kernel32.dll");
        ts2_rva_10caea4 = module;
        if (module) ts2_rva_10caea0 = reinterpret_cast<cRZCriticalSection::TryEnterFn>(Lookup(module, "TryEnterCriticalSection"));
    }
    return this;
}

void TryEnterCriticalSectionLoader::Unload()
{
    if (HMODULE module = ts2_rva_10caea4) ImportSlot<FreeLibraryFn, kIatFreeLibrary>()(module);
}

ShellExecuteLoader *ShellExecuteLoader::Construct()
{
    HMODULE module = ImportSlot<LoadLibraryAFn, kIatLoadLibraryA>()("shell32.dll");
    ts2_rva_10caeb0 = module;
    if (module) ts2_rva_10caeac = Lookup(module, "ShellExecuteA");
    return this;
}

void ShellExecuteLoader::Unload()
{
    if (HMODULE module = ts2_rva_10caeb0) ImportSlot<FreeLibraryFn, kIatFreeLibrary>()(module);
}

} // namespace rz
