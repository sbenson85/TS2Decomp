// Size-optimised (/O1) cRZFile path statics (lane 261213n). See PathFileOps.h.
#include "rz/PathFileOps.h"

#include "app/SpecialFolders.h"
#include "app/SplitPath.h"
#include "game/import_slots.h"
#include "rz/DirectoryScan.h"
#include "rz/RZTextConvert.h"
#include "rz/WinApiTables.h"
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "rz/cRZString.h"

#define NOMINMAX
#include <windows.h>

#include <cctype>
#include <cstring>
#include <string>

namespace {

using CreateFileWFn = HANDLE(WINAPI *)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
using CreateFileAFn = HANDLE(WINAPI *)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
using SetFilePointerFn = DWORD(WINAPI *)(HANDLE, LONG, PLONG, DWORD);
using SetEndOfFileFn = BOOL(WINAPI *)(HANDLE);
using CloseHandleFn = BOOL(WINAPI *)(HANDLE);
using GetDiskFreeSpaceExWFn = BOOL(WINAPI *)(LPCWSTR, PULARGE_INTEGER, PULARGE_INTEGER, PULARGE_INTEGER);
using GetDiskFreeSpaceExAFn = BOOL(WINAPI *)(LPCSTR, PULARGE_INTEGER, PULARGE_INTEGER, PULARGE_INTEGER);
using GetDiskFreeSpaceAFn = BOOL(WINAPI *)(LPCSTR, LPDWORD, LPDWORD, LPDWORD, LPDWORD);
using GetFileAttributesWFn = DWORD(WINAPI *)(LPCWSTR);
using GetFileAttributesAFn = DWORD(WINAPI *)(LPCSTR);
using SetFileAttributesWFn = BOOL(WINAPI *)(LPCWSTR, DWORD);
using SetFileAttributesAFn = BOOL(WINAPI *)(LPCSTR, DWORD);

} // namespace

// 0x1c116e (__cdecl)
bool __cdecl PathCreateOrTouch(const cIGZString *path, bool truncate)
{
    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(SECURITY_ATTRIBUTES);
    sa.lpSecurityDescriptor = nullptr;
    sa.bInheritHandle = FALSE;

    HANDLE handle;
    if (auto createW = reinterpret_cast<CreateFileWFn>(ts2_rva_10cb5e0.createFile)) {
        const std::u16string wide = RZText::ToUtf16(*path);
        handle = createW(reinterpret_cast<const wchar_t *>(wide.c_str()), GENERIC_READ,
                         FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    } else {
        cRZString ansi;
        RZText::ConvertStringToString(*path, *ansi.AsInterface(), RZText::kSystemCodePage);
        handle = reinterpret_cast<CreateFileAFn>(ts2_rva_d9a1ac)(ansi.ToChar(), GENERIC_READ,
                                                                 FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_ALWAYS,
                                                                 FILE_ATTRIBUTE_NORMAL, nullptr);
    }

    if (handle == INVALID_HANDLE_VALUE) return false;
    if (truncate) {
        reinterpret_cast<SetFilePointerFn>(ts2_rva_d9a1b0)(handle, 0, nullptr, FILE_BEGIN);
        reinterpret_cast<SetEndOfFileFn>(ts2_rva_d9a210)(handle);
    }
    reinterpret_cast<CloseHandleFn>(ts2_rva_d9a17c)(handle);
    return true;
}

// 0x1c1a65 (__cdecl)
uint64_t __cdecl PathFreeDiskSpace(const cIGZString *path)
{
    char drive[8]{};
    char dir[260]{};
    char name[260]{};
    char ext[260]{};
    appbase::SplitPath(path->ToChar(), drive, dir, name, ext);
    const size_t driveLen = std::strlen(drive);
    drive[driveLen] = '\\';
    drive[driveLen + 1] = '\0';

    ULARGE_INTEGER freeBytesAvailable{};
    ULARGE_INTEGER totalBytes{};
    ULARGE_INTEGER totalFreeBytes{};

    if (auto getFreeW = reinterpret_cast<GetDiskFreeSpaceExWFn>(ts2_rva_10cb5e0.getDiskFreeSpaceEx)) {
        cRZString driveStr(drive);
        const std::u16string wide = RZText::ToUtf16(*driveStr.AsInterface());
        if (!getFreeW(reinterpret_cast<const wchar_t *>(wide.c_str()), &freeBytesAvailable, &totalBytes, &totalFreeBytes))
            return 0;
        return freeBytesAvailable.QuadPart;
    }

    if (auto getFreeA = reinterpret_cast<GetDiskFreeSpaceExAFn>(ts2_rva_10cb5e0.getDiskFreeSpaceExA)) {
        if (!getFreeA(drive, &freeBytesAvailable, &totalBytes, &totalFreeBytes)) return 0;
        return freeBytesAvailable.QuadPart;
    }

    DWORD sectorsPerCluster = 0;
    DWORD bytesPerSector = 0;
    DWORD freeClusters = 0;
    DWORD totalClusters = 0;
    if (!reinterpret_cast<GetDiskFreeSpaceAFn>(ts2_rva_d9a200)(drive, &sectorsPerCluster, &bytesPerSector, &freeClusters,
                                                               &totalClusters)) {
        return 0;
    }
    return static_cast<uint32_t>(sectorsPerCluster * bytesPerSector * freeClusters);
}

// 0x1c2182 (__cdecl)
bool __cdecl PathIsWritable(const cIGZString *path)
{
    if (cRZFile::PathExists(*path)) {
        cRZFile file(*path);
        const bool opened = file.Open(2, 2, 1);
        if (opened) file.Close();
        return opened;
    }
    if (!PathCreateOrTouch(path, false)) return false;
    PathDelete(path);
    return true;
}

// 0x1c2269 (__cdecl)
bool __cdecl PathIsSubpath(const char *prefix, const char *path)
{
    if (*prefix == '\0') return true;
    const char *last = prefix;
    do {
        const char p = *path;
        if (p == '\0') return false;
        const char c = *prefix;
        if (c == '\\' || c == '/') {
            if (p != '\\' && p != '/') return false;
        } else {
            if (std::tolower(static_cast<unsigned char>(c)) != std::tolower(static_cast<unsigned char>(p))) return false;
        }
        last = prefix;
        ++prefix;
        ++path;
    } while (*prefix != '\0');
    if (*last != '\\' && *last != '/' && *path != '\0' && *path != '\\' && *path != '/') return false;
    return true;
}

// 0x1c3505 (__cdecl)
bool __cdecl PathSetAttributes(const cIGZString *path, uint32_t mask, bool enable)
{
    cRZString ansiPath;
    auto getAttrW = reinterpret_cast<GetFileAttributesWFn>(ts2_rva_10cb5e0.getFileAttributes);
    auto setAttrW = reinterpret_cast<SetFileAttributesWFn>(ts2_rva_10cb5e0.setFileAttributes);

    DWORD current;
    if (getAttrW && setAttrW) {
        const std::u16string wide = RZText::ToUtf16(*path);
        current = getAttrW(reinterpret_cast<const wchar_t *>(wide.c_str()));
    } else {
        RZText::ConvertStringToString(*path, *ansiPath.AsInterface(), RZText::kSystemCodePage);
        current = reinterpret_cast<GetFileAttributesAFn>(ts2_rva_d9a204)(ansiPath.mString.c_str());
    }

    DWORD updated = current;
    if (mask & 0x2u) {
        if (enable)
            updated &= ~FILE_ATTRIBUTE_READONLY;
        else
            updated |= FILE_ATTRIBUTE_READONLY;
    }
    if (mask & 0x18u) return false;
    if (mask & 0x20u) {
        if (enable)
            updated |= FILE_ATTRIBUTE_ARCHIVE;
        else
            updated &= ~FILE_ATTRIBUTE_ARCHIVE;
    }
    if (mask & 0x40u) {
        if (enable)
            updated |= FILE_ATTRIBUTE_HIDDEN;
        else
            updated &= ~FILE_ATTRIBUTE_HIDDEN;
    }
    if (mask & 0x80u) {
        if (enable)
            updated |= FILE_ATTRIBUTE_SYSTEM;
        else
            updated &= ~FILE_ATTRIBUTE_SYSTEM;
    }
    if (mask & 0x1000u) {
        if (enable)
            updated |= FILE_ATTRIBUTE_READONLY;
        else
            updated &= ~FILE_ATTRIBUTE_READONLY;
    }

    if (updated == current) return true;
    if (setAttrW) {
        const std::u16string wide = RZText::ToUtf16(*path);
        return setAttrW(reinterpret_cast<const wchar_t *>(wide.c_str()), updated) != 0;
    }
    return reinterpret_cast<SetFileAttributesAFn>(ts2_rva_d9a214)(ansiPath.mString.c_str(), updated) != 0;
}

// 0x1c628f (__cdecl)
bool __cdecl PrepareTreeForDelete(const cRZString *path, uint32_t mask, bool enable)
{
    cRZString dir(*path, 0, 0xffffffffu);
    cRZFileName::NormaliseSeparators(&dir, '\\');
    bool ok = true;
    DirectoryScan scan(&dir, true, false, false);
    const uint32_t count = scan.mCount;
    for (uint32_t i = 0; i < count; ++i) {
        dscan::Entry *entry = scan.EntryAt(i);
        bool itemOk;
        if (entry->mKind == dscan::kFolder) {
            cRZString sub;
            sub.mString = dir.mString + entry->mName.mString;
            itemOk = PrepareTreeForDelete(&sub, mask, enable);
        } else {
            cRZString full;
            entry->FullPath(&full);
            itemOk = PathSetAttributes(full.AsInterface(), mask, enable);
        }
        ok = ok && itemOk;
    }
    return ok;
}

// 0x1c4a73 (__cdecl)
bool __cdecl CopyDirectoryTree(const cRZString *from, const cRZString *to, bool overwrite)
{
    cRZString source(*from);
    cRZString target(*to);
    cRZFileName::NormaliseSeparators(&source, '\\');
    cRZFileName::NormaliseSeparators(&target, '\\');

    DirectoryScan scan(&source, true, false, false);
    const uint32_t count = scan.mCount;
    if (count != 0) folders::EnsureDirectory(&target);

    bool ok = true;
    for (uint32_t i = 0; i < count; ++i) {
        const dscan::Entry *entry = scan.EntryAt(i);
        const cRZString entrySource(source.mString + entry->mName.mString);
        const cRZString entryTarget(target.mString + entry->mName.mString);
        const bool copied = entry->mKind == dscan::kFolder ? CopyDirectoryTree(&entrySource, &entryTarget, overwrite)
                                                           : cRZFile::CopyPath(entrySource, entryTarget, overwrite);
        ok = copied && ok;
    }
    return ok;
}
