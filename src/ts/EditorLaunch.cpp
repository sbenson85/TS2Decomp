#include "ts/EditorLaunch.h"

#include "game/owned.h"
#include "rz/WinApiTables.h"
#include "rz/cRZString.h"

#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <process.h>
#include <string>
#include <windows.h>

namespace editor {

namespace {
constexpr int kMaxWords = 32; // the words SpawnProgram passes on, its terminating null not counted
}

// ---- 0x1b184b

bool __cdecl FindOnPath(const char *name, cRZString *out)
{
    char found[MAX_PATH];
    _searchenv(name, "PATH", found);
    if (found[0] == '\0')
        return false;
    out->mString.assign(found, std::strlen(found));
    return true;
}

// ---- 0x1b18c4

intptr_t __cdecl SpawnProgram(const char *exe, const char *arg0, ...)
{
    if (!exe)
        return -1;

    // The words, each in quotes. The program's own name leads them unless the first argument is that name.
    std::string quoted[kMaxWords];
    const char *words[kMaxWords + 1];
    int count = 0;
    auto quote = [&](const char *text) {
        quoted[count] = std::string("\"") + text + "\"";
        words[count] = quoted[count].c_str();
        ++count;
    };
    if (!arg0 || std::strcmp(exe, arg0) != 0)
        quote(exe);

    va_list rest;
    va_start(rest, arg0);
    const char *next = arg0;
    while (count < kMaxWords) {
        if (!next) {
            words[count] = nullptr;
            break;
        }
        quote(next);
        next = va_arg(rest, const char *);
    }
    va_end(rest);
    words[kMaxWords] = nullptr;
    return _spawnv(_P_DETACH, exe, words);
}

// ---- 0xbc9c00

bool __cdecl OpenInEditor(const char *file, const char *line)
{
    cRZString open;
    open.Sprintf("-open:\"%s\"", file);
    cRZString go;
    go.Sprintf("-goto:%s", line);

    cRZString editor;
    if (!FindOnPath("SciTE.exe", &editor) && !FindOnPath("Sc1.exe", &editor))
        return false;
    return SpawnProgram(editor.Data(), open.Data(), go.Data(), nullptr) == 0;
}

// ---- 0x1b14c5

bool __cdecl ShowFile(const char *path)
{
    using ShellExecuteFn = HINSTANCE(WINAPI *)(HWND, const char *, const char *, const char *, const char *, int);
    std::string target(path);
    auto shellExecute = reinterpret_cast<ShellExecuteFn>(ShellExecuteProc());
    if (!shellExecute)
        return false;
    HINSTANCE result;
    if (target.find("http://", 0) == 0) {
        target.insert(0, "url:", 4);
        result = shellExecute(nullptr, "open", target.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    } else {
        result = shellExecute(nullptr, "open", path, nullptr, nullptr, SW_SHOWNORMAL);
    }
    return reinterpret_cast<intptr_t>(result) > 32;
}

} // namespace editor
