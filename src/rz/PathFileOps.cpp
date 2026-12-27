// cRZFile's path statics: file times and deletion (lane QK), temporary file names (QN), path parts (261203q). See
// PathFileOps.h.
#include "rz/PathFileOps.h"

#include "app/AppServices2.h"
#include "app/SplitPath.h"
#include "game/game.h"
#include "game/import.h"
#include "gz/GZCOM.h"
#include "rz/DirectoryScan.h"
#include "rz/RZTextChars.h"
#include "rz/cRZFile.h"
#include "rz/RZTextConvert.h"
#include "rz/WinApiTables.h"
#include "rz/cRZString.h"

#define NOMINMAX
#include <windows.h>

#include <sys/stat.h>
#include <sys/utime.h>

#include <cstring>
#include <ctime>
#include <string>

namespace {

using DeleteFileWFn = BOOL(WINAPI *)(LPCWSTR);
using DeleteFileAFn = BOOL(WINAPI *)(LPCSTR);
using GetTempPathWFn = DWORD(WINAPI *)(DWORD, LPWSTR);
using GetTempPathAFn = DWORD(WINAPI *)(DWORD, LPSTR);
using GetLongPathNameWFn = DWORD(WINAPI *)(LPCWSTR, LPWSTR, DWORD);
using GetLongPathNameAFn = DWORD(WINAPI *)(LPCSTR, LPSTR, DWORD);

// The path's text on the system code page, in a local cRZString (0x144f5b, RZText::ConvertStringToString).
struct AnsiText {
    cRZString text;
    explicit AnsiText(const cIGZString &path)
    {
        text.Construct();
        RZText::ConvertStringToString(path, *text.AsInterface(), RZText::kSystemCodePage);
    }
    ~AnsiText() { text.Destruct(); }
    AnsiText(const AnsiText &) = delete;
    AnsiText &operator=(const AnsiText &) = delete;
};

} // namespace

uint32_t __cdecl PathFileTime(const cIGZString *path, int32_t which)
{
    AnsiText ansi(*path);
    struct _stat64i32 info;
    if (_stat64i32(ansi.text.mString.c_str(), &info) != 0) return 0;
    switch (which) {
    case 1: return static_cast<uint32_t>(info.st_ctime);
    case 2: return static_cast<uint32_t>(info.st_mtime);
    case 3: return static_cast<uint32_t>(info.st_atime);
    default: return 0;
    }
}

bool __cdecl PathSetTime(const cIGZString *path, int32_t which, int32_t seconds)
{
    const AnsiText ansi(*path);
    __utimbuf64 times;
    switch (which) {
    case 2:
        times.actime = static_cast<int32_t>(PathFileTime(path, 3));
        times.modtime = seconds;
        break;
    case 3:
        times.actime = seconds;
        times.modtime = static_cast<int32_t>(PathFileTime(path, 2));
        break;
    default: return false;
    }
    return _utime64(ansi.text.mString.c_str(), &times) == 0;
}

bool __cdecl PathDelete(const cIGZString *path)
{
    if (auto deleteFile = reinterpret_cast<DeleteFileWFn>(ts2_rva_10cb5e0.deleteFile)) {
        const std::u16string wide = RZText::ToUtf16(*path);
        return deleteFile(reinterpret_cast<const wchar_t *>(wide.c_str())) != 0;
    }
    AnsiText ansi(*path);
    return reinterpret_cast<DeleteFileAFn>(ts2_rva_d9a1f0)(ansi.text.mString.c_str()) != 0;
}

// ---- Temporary file names ---------------------------------------------------------------------------------------------------

bool __cdecl GetTempDirectory(cIGZString *out)
{
    auto tempPathW = reinterpret_cast<GetTempPathWFn>(ts2_rva_10cb5e0.getTempPath);
    auto longPathW = reinterpret_cast<GetLongPathNameWFn>(ts2_rva_10cb5e0.getLongPathName);
    if (tempPathW && longPathW) {
        wchar_t buffer[0x104];
        DWORD length = tempPathW(0x104, buffer);
        if (length == 0) return false;
        length = longPathW(buffer, buffer, 0x104);
        ConvertBytesToString(buffer, length, RZText::kUtf16, out);
        return true;
    }
    char buffer[0x104];
    DWORD length = reinterpret_cast<GetTempPathAFn>(ts2_rva_d9a21c)(0x104, buffer);
    if (length == 0) return false;
    if (auto longPathA = reinterpret_cast<GetLongPathNameAFn>(ts2_rva_10cb5e0.getLongPathNameA)) {
        length = longPathA(buffer, buffer, 0x104);
    }
    cRZString text;
    text.FromChar(buffer, length);
    as2::ConvertStringFrom(text.AsInterface(), RZText::kSystemCodePage, out);
    return true;
}

void __cdecl TrimToByteLength(cRZString *text, uint32_t maxBytes)
{
    std::string &bytes = text->mString;
    const uint32_t size = static_cast<uint32_t>(bytes.size());
    uint32_t kept = 0;
    if (size != 0) {
        do {
            const uint32_t step = RZText::CharLength(bytes.data() + kept, size - kept, RZText::kDefault);
            if (step == 0 || kept + step > maxBytes) break;
            kept += step;
        } while (kept < size);
        if (kept < size) bytes.erase(kept);
    }
}

namespace {

// The loop both name makers share. `directoryText` yields the directory's text (called once for each name tried; the first
// maker reads it through its string's ToChar slot, the second from its local string), `prefix` is the cut-down copy of the
// caller's text, `suffix` the text after the time.
template <typename DirectoryText>
bool TryTempNames(DirectoryText directoryText, cIGZString *name, cRZString &prefix, cRZString &suffix, int32_t seconds)
{
    cRZString path;
    bool made = false;
    for (int attempt = 0; attempt < 10000; ++attempt) {
        cRZString unused; // the original builds a second, never-used string for each name
        unused.Construct();
        path.Sprintf("%s%s%d%s", directoryText(), prefix.mString.c_str(), seconds, suffix.mString.c_str());
        bool opened;
        {
            cRZFile file(*path.AsInterface());
            opened = file.Open(3, 0, 0);
            if (opened) {
                file.Close();
                name->FromChar(path.mString.c_str(), static_cast<uint32_t>(path.mString.size()));
            }
        }
        unused.Destruct();
        if (opened) {
            made = true;
            break;
        }
        --seconds;
    }
    return made;
}

// The longest prefix a temporary name keeps, in bytes.
constexpr uint32_t kMaxPrefixBytes = 244;

// The prefix and suffix texts of a name: the caller's text cut to 244 bytes ("RZ_" when nothing is left), the suffix text or ".tmp".
void BuildNameParts(const cIGZString *name, const cIGZString *suffixText, cRZString &prefix, cRZString &suffix)
{
    prefix.Construct(*name);
    suffix.Construct();
    if (suffixText) {
        suffix = *suffixText;
    } else {
        suffix.FromChar(".tmp", 4);
    }
    TrimToByteLength(&prefix, kMaxPrefixBytes);
    if (prefix.mString.empty()) prefix.FromChar("RZ_", 3);
}

} // namespace

bool __cdecl MakeTempFileIn(const cIGZString *directory, cIGZString *name, const cIGZString *suffixText)
{
    const int32_t seconds = static_cast<int32_t>(_time64(nullptr));
    cRZString prefix, suffix;
    BuildNameParts(name, suffixText, prefix, suffix);
    const bool made = TryTempNames([directory] { return directory->ToChar(); }, name, prefix, suffix, seconds);
    suffix.Destruct();
    prefix.Destruct();
    return made;
}

bool __cdecl MakeTempFile(cIGZString *name, const cIGZString *suffixText)
{
    const int32_t seconds = static_cast<int32_t>(_time64(nullptr));
    cRZString directory;
    GetTempDirectory(directory.AsInterface());
    cRZString prefix, suffix;
    BuildNameParts(name, suffixText, prefix, suffix);
    const bool made = TryTempNames([&directory] { return directory.mString.c_str(); }, name, prefix, suffix, seconds);
    suffix.Destruct();
    prefix.Destruct();
    return made;
}

// ---- Path parts -------------------------------------------------------------------------------------------------------------

namespace {

// A path split by appbase::SplitPath into the game's fixed buffers (each part is cut at 255 characters).
struct PathParts {
    char drive[3] = {};
    char directory[256] = {};
    char name[256] = {};
    char extension[256] = {};

    explicit PathParts(const char *path) { appbase::SplitPath(path, drive, directory, name, extension); }
};

const char *TextOf(const cRZString *text)
{
    return text ? text->mString.c_str() : "";
}

} // namespace

bool __cdecl ExtensionOf(const cIGZString *path, cIGZString *out)
{
    const PathParts parts(path->ToChar());
    const uint32_t length = static_cast<uint32_t>(std::strlen(parts.extension));
    out->FromChar(parts.extension, length);
    return length != 0;
}

bool __cdecl FileNameOf(const cIGZString *path, cIGZString *out, bool withExtension)
{
    const PathParts parts(path->ToChar());
    std::string fileName(parts.name);
    if (withExtension) fileName.append(parts.extension);
    out->FromChar(fileName.c_str(), static_cast<uint32_t>(fileName.size()));
    return !fileName.empty();
}

void __cdecl MakePathText(char *out, const char *drive, const char *directory, const char *name, const char *extension)
{
    // Only the drive's first character is kept, and ':' always follows it ("dz" gives "d:", "C:" gives "C:").
    if (drive && *drive) {
        *out++ = *drive;
        *out++ = ':';
    }
    if (directory && *directory) {
        char last = '\0';
        while (*directory) *out++ = last = *directory++;
        if (last != '\\' && last != '/') *out++ = '\\';
    }
    if (name) {
        while (*name) *out++ = *name++;
    }
    if (!extension) {
        *out = '\0';
        return;
    }
    if (*extension && *extension != '.') *out++ = '.';
    while ((*out++ = *extension++) != '\0') {
    }
}

void __cdecl JoinPath(cRZString *out, const cRZString *drive, const cRZString *directory, const cRZString *name,
                      const cRZString *extension)
{
    const char *driveText = TextOf(drive), *directoryText = TextOf(directory), *nameText = TextOf(name),
               *extensionText = TextOf(extension);
    // ORIGINAL-BUG: the original joins into a 264-byte stack buffer, which a long directory overruns (the downloads
    // folder under a 255-character directory needs 270 bytes). Ours sizes the room from the parts: drive letter and
    // ':', the directory and a separator, the name, a '.', the extension and the terminator.
    std::string joined(2 + std::strlen(directoryText) + 1 + std::strlen(nameText) + 1 + std::strlen(extensionText) + 1,
                       '\0');
    MakePathText(joined.data(), driveText, directoryText, nameText, extensionText);
    out->mString.assign(joined.c_str());
}

// ---- Directory removal (lane 261213n) ---------------------------------------------------------------------------------------

namespace {

using RemoveDirectoryWFn = BOOL(WINAPI *)(LPCWSTR);
using RemoveDirectoryAFn = BOOL(WINAPI *)(LPCSTR);
using GetLastErrorFn = DWORD(WINAPI *)();

bool RemoveDirectoryOnce(const cRZString &dir, cRZString &ansiDir, bool &ansiReady)
{
    if (auto removeW = reinterpret_cast<RemoveDirectoryWFn>(ts2_rva_10cb614.removeDirectory)) {
        alignas(std::u16string) unsigned char storage[sizeof(std::u16string)];
        std::u16string *wide = as2::StringToUtf16(storage, dir.AsInterface());
        const bool ok = removeW(reinterpret_cast<const wchar_t *>(wide->c_str())) != 0;
        wide->~basic_string();
        return ok;
    }
    if (!ansiReady) {
        RZText::ConvertStringToString(*dir.AsInterface(), *ansiDir.AsInterface(), RZText::kSystemCodePage);
        ansiReady = true;
    }
    return reinterpret_cast<RemoveDirectoryAFn>(ts2_rva_d9a240)(ansiDir.mString.c_str()) != 0;
}

} // namespace

// 0x1c5fa0 (__cdecl)
bool __cdecl RemoveDirectoryPath(const cRZString *path, bool recursive)
{
    cRZString dir(*path);
    if (dir.mString.empty() || (dir.mString.back() != '\\' && dir.mString.back() != '/')) {
        dir.mString.push_back('\\');
    }

    cRZString ansiDir;
    bool ansiReady = false;
    bool removed = RemoveDirectoryOnce(dir, ansiDir, ansiReady);
    if (!removed && recursive) {
        const DWORD err = reinterpret_cast<GetLastErrorFn>(ts2_rva_d9a118)();
        if (err != ERROR_FILE_NOT_FOUND && err != ERROR_PATH_NOT_FOUND && as2::DirectoryExists(&dir) &&
            err != ERROR_WRITE_PROTECT) {
            DirectoryScan scan(&dir, false, false, false);
            bool ok = true;
            {
                dscan::PathList folders;
                if (scan.ListFolders(&folders, 0)) {
                    for (const dscan::Path &entry : folders) {
                        cRZString child;
                        child.mString = dir.mString + entry.s.mString;
                        ok = RemoveDirectoryPath(&child, true);
                        if (!ok) break;
                    }
                }
            }
            if (ok) {
                dscan::PathList files;
                if (scan.ListFiles(&files)) {
                    for (const dscan::Path &entry : files) {
                        cRZString child;
                        child.mString = dir.mString + entry.s.mString;
                        ok = PathDelete(child.AsInterface());
                        if (!ok) break;
                    }
                }
                if (ok) {
                    removed = RemoveDirectoryOnce(dir, ansiDir, ansiReady);
                }
            }
        }
    }
    return removed;
}
