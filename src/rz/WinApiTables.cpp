// The speed-profile member of src/rz/WinApiTables.h (0x1c4830; lane HQ).
#include "rz/WinApiTables.h"

#include "game/import_slots.h"

#include <windows.h>

namespace rz {

namespace {
// The import slots the lookups call through (game/import_slots.h).
constexpr IatSlot kIatGetModuleHandleA = &ts2_rva_d9a114;
constexpr IatSlot kIatGetVersion = &ts2_rva_d9a11c;
constexpr IatSlot kIatGetProcAddress = &ts2_rva_d9a124;
} // namespace

WideDirectoryFunctions *WideDirectoryFunctions::Construct()
{
    using GetModuleHandleAFn = HMODULE(WINAPI *)(const char *);
    using GetProcAddressFn = Proc(WINAPI *)(HMODULE, const char *);
    const bool nt = static_cast<int32_t>(ImportSlot<DWORD(WINAPI *)(), kIatGetVersion>()()) >= 0;
    if (nt) {
        auto moduleHandle = ImportSlot<GetModuleHandleAFn, kIatGetModuleHandleA>();
        HMODULE kernel = moduleHandle("kernel32.dll");
        HMODULE shell = moduleHandle("shell32.dll");
        auto lookup = ImportSlot<GetProcAddressFn, kIatGetProcAddress>();
        moveFileEx = lookup(kernel, "MoveFileExW");
        findFirstFile = lookup(kernel, "FindFirstFileW");
        findNextFile = lookup(kernel, "FindNextFileW");
        createDirectory = lookup(kernel, "CreateDirectoryW");
        removeDirectory = lookup(kernel, "RemoveDirectoryW");
        getWindowsDirectory = lookup(kernel, "GetWindowsDirectoryW");
        shGetFolderPath = lookup(shell, "SHGetFolderPathW");
    } else {
        moveFileEx = findFirstFile = findNextFile = createDirectory = removeDirectory = getWindowsDirectory = nullptr;
        shGetFolderPath = nullptr;
    }
    wide = nt;
    return this;
}

} // namespace rz
