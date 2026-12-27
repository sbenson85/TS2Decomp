// Differential tests for the editor launch helpers (lane 261219am, src/ts/EditorLaunch.*): OpenInEditor 0xbc9c00 and the
// helpers under it, ShowFile 0x1b14c5, FindOnPath 0x1b184b, SpawnProgram 0x1b18c4.
//
// Nothing here starts a program or the shell: the CRT's _searchenv (0x837310) and _spawnv (0x837b52) are logging
// stand-ins on both sides (the image's copy and ours), and the ShellExecuteA cell (0x10caeac) holds a logging fake while a
// test runs. Compared: each function's result and the log of every call it made with its arguments.
#define NOMINMAX
#include "code_patch.h"
#include "difftest.h"
#include "game/game.h"
#include "rz/RZMemory.h"
#include "rz/WinApiTables.h"
#include "rz/cRZString.h"
#include "ts/EditorLaunch.h"

#include <windows.h>
#include <process.h>

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

constexpr uint32_t kOpenInEditor = 0xbc9c00;
constexpr uint32_t kShowFile = 0x1b14c5;
constexpr uint32_t kFindOnPath = 0x1b184b;
constexpr uint32_t kSpawnProgram = 0x1b18c4;
constexpr uint32_t kSearchEnv = 0x837310;
constexpr uint32_t kSpawnv = 0x837b52;

std::string gLog;
void Log(const char *fmt, ...)
{
    char buf[600];
    va_list a;
    va_start(a, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, a);
    va_end(a);
    gLog += buf;
    gLog += "; ";
}

// What the fakes answer.
struct Script {
    const char *found[2] = {"", ""}; // _searchenv's result for SciTE.exe and for Sc1.exe
    intptr_t spawnResult = 0;
    intptr_t shellResult = 33;
} gScript;

void __cdecl FakeSearchEnv(const char *file, const char *var, char *out)
{
    Log("_searchenv(%s, %s)", file ? file : "null", var ? var : "null");
    const char *answer = "";
    if (file && std::strcmp(file, "SciTE.exe") == 0) answer = gScript.found[0];
    else if (file && std::strcmp(file, "Sc1.exe") == 0) answer = gScript.found[1];
    else if (file && std::strcmp(file, "tool.exe") == 0) answer = gScript.found[0];
    std::strcpy(out, answer);
}

intptr_t __cdecl FakeSpawnv(int mode, const char *path, const char *const *argv)
{
    std::string line = "_spawnv(" + std::to_string(mode) + ", " + (path ? path : "null");
    int n = 0;
    for (; n < 40 && argv && argv[n]; ++n) line += std::string(", ") + argv[n];
    line += n == 40 ? ", ...)" : ")";
    Log("%s", line.c_str());
    return gScript.spawnResult;
}

HINSTANCE WINAPI FakeShellExecute(HWND window, const char *verb, const char *file, const char *params, const char *dir, int show)
{
    Log("ShellExecuteA(%p, %s, %s, %s, %s, %d)", static_cast<void *>(window), verb ? verb : "null", file ? file : "null",
        params ? params : "null", dir ? dir : "null", show);
    return reinterpret_cast<HINSTANCE>(gScript.shellResult);
}

void *__cdecl GameNew(size_t n)
{
    return ::operator new(n);
}
void __cdecl GameDelete(void *p, size_t)
{
    ::operator delete(p);
}
void __cdecl GameDeleteUnsized(void *p)
{
    ::operator delete(p);
}
void *__cdecl TestRzMalloc(uint32_t bytes)
{
    return std::malloc(bytes ? bytes : 1);
}
void __cdecl TestRzFree(void *p)
{
    std::free(p);
}

// The image's functions allocate with the game's allocator: both are the process heap here.
struct Env {
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameDeleteUnsized{0x82540fu, shape::CodeOf(&GameDeleteUnsized)};
    shape::StandIn rzMalloc{0x1be3b0u, &RZMemory::Malloc, &TestRzMalloc};
    shape::StandIn rzFree{0x1be3a1u, &RZMemory::Free, &TestRzFree};
    shape::StandIn searchEnv{kSearchEnv, &_searchenv, &FakeSearchEnv};
    shape::StandIn spawn{kSpawnv, &_spawnv, &FakeSpawnv};
};

// The shell's cell: the fake for the test's length (null when the script says shell32 has none).
struct ShellCell {
    rz::Proc saved = ShellExecuteProc();
    explicit ShellCell(bool present) { ShellExecuteProc() = present ? reinterpret_cast<rz::Proc>(&FakeShellExecute) : nullptr; }
    ~ShellCell() { ShellExecuteProc() = saved; }
};

void Compare(difftest::Context &ctx, const char *what, const std::string &input, const std::string (&results)[2])
{
    ++ctx.cases;
    if (results[0] != results[1])
        ctx.Fail("%s(%s):\n    original: %s\n    ours:     %s", what, input.c_str(), results[0].c_str(), results[1].c_str());
}

const char *const kPaths[] = {"C:\\Program Files\\SciTE\\SciTE.exe", "D:\\x y\\Sc1.exe", "sc1", "a"};

} // namespace

DIFF_TEST(EditorLaunch_FindOnPath, kFindOnPath)
{
    Env env;
    using Fn = bool(__cdecl *)(const char *, cRZString *);
    auto original = ctx.Original<Fn>(kFindOnPath);
    for (const char *name : {"SciTE.exe", "Sc1.exe", "tool.exe", "", "x"}) {
        for (const char *answer : {"", "C:\\bin\\tool.exe", "relative\\tool.exe", "a"}) {
            gScript.found[0] = gScript.found[1] = answer;
            std::string results[2];
            for (int side = 0; side < 2; ++side) {
                gLog.clear();
                cRZString out;
                out.mString = "untouched";
                const bool r = (side == 0 ? original : &editor::FindOnPath)(name, &out);
                results[side] = std::string(r ? "true " : "false ") + out.mString + " " + std::to_string(out.mString.size()) + " | " + gLog;
            }
            Compare(ctx, "FindOnPath", std::string(name) + "/" + answer, results);
        }
    }
}

DIFF_TEST(EditorLaunch_SpawnProgram, kSpawnProgram)
{
    Env env;
    using Fn = intptr_t(__cdecl *)(const char *, const char *, ...);
    auto original = ctx.Original<Fn>(kSpawnProgram);
    // The words after the program: a null ends them (the call always passes forty, the callee reads what it needs).
    static const char *const kWords[] = {"-open:\"C:\\f.txt\"", "-goto:12", "a b", "", "x", "y", "z", "w"};
    auto call = [](Fn f, const char *exe, const char *const *w) {
        return f(exe, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15],
                 w[16], w[17], w[18], w[19], w[20], w[21], w[22], w[23], w[24], w[25], w[26], w[27], w[28], w[29], w[30], w[31],
                 w[32], w[33], w[34], w[35], w[36], w[37], w[38], w[39]);
    };
    const char *const exes[] = {"C:\\Program Files\\SciTE\\SciTE.exe", "tool.exe", "", nullptr};
    for (const char *exe : exes) {
        for (int first = 0; first < 3; ++first) { // the program's name leads / the first word is the program's / none
            for (int count : {0, 1, 2, 3, 8, 30, 31, 32, 33, 34, 39}) {
                for (intptr_t result : {intptr_t(0), intptr_t(-1), intptr_t(5)}) {
                    gScript.spawnResult = result;
                    const char *words[40];
                    for (int i = 0; i < 40; ++i) words[i] = i < count ? kWords[i % 8] : nullptr;
                    if (first == 1 && count > 0) words[0] = exe;
                    if (first == 2) words[0] = nullptr; // no words at all
                    std::string results[2];
                    for (int side = 0; side < 2; ++side) {
                        gLog.clear();
                        const intptr_t r = call(side == 0 ? original : &editor::SpawnProgram, exe, words);
                        results[side] = std::to_string(r) + " | " + gLog;
                    }
                    Compare(ctx, "SpawnProgram", std::string(exe ? exe : "null") + " first " + std::to_string(first) + " count " + std::to_string(count), results);
                }
            }
        }
    }
}

DIFF_TEST(EditorLaunch_OpenInEditor, kOpenInEditor)
{
    Env env;
    using Fn = bool(__cdecl *)(const char *, const char *);
    auto original = ctx.Original<Fn>(kOpenInEditor);
    const char *const files[] = {"C:\\data\\effects.txt", "a b.txt", "", "50%s\\x"};
    const char *const lines[] = {"1", "123", "", "x:y"};
    for (const char *sc : {"", kPaths[0]})
        for (const char *sc1 : {"", kPaths[1]})
            for (intptr_t spawn : {intptr_t(0), intptr_t(-1), intptr_t(3)})
                for (const char *file : files)
                    for (const char *line : lines) {
                        gScript.found[0] = sc;
                        gScript.found[1] = sc1;
                        gScript.spawnResult = spawn;
                        std::string results[2];
                        for (int side = 0; side < 2; ++side) {
                            gLog.clear();
                            const bool r = (side == 0 ? original : &editor::OpenInEditor)(file, line);
                            results[side] = std::string(r ? "true" : "false") + " | " + gLog;
                        }
                        Compare(ctx, "OpenInEditor", std::string(file) + "@" + line + " scite '" + sc + "' sc1 '" + sc1 + "' spawn " + std::to_string(spawn), results);
                    }
}

DIFF_TEST(EditorLaunch_ShowFile, kShowFile)
{
    Env env;
    using Fn = bool(__cdecl *)(const char *);
    auto original = ctx.Original<Fn>(kShowFile);
    const char *const paths[] = {"http://example.org/a", "http://", "https://example.org", "C:\\f.txt", "", "xhttp://a",
                                 "HTTP://A", "http:/x", "file.txt http://"};
    for (bool present : {true, false}) {
        ShellCell cell(present);
        for (intptr_t answer : {intptr_t(0), intptr_t(2), intptr_t(32), intptr_t(33), intptr_t(42), intptr_t(-1)}) {
            gScript.shellResult = answer;
            for (const char *path : paths) {
                std::string results[2];
                for (int side = 0; side < 2; ++side) {
                    gLog.clear();
                    const bool r = (side == 0 ? original : &editor::ShowFile)(path);
                    results[side] = std::string(r ? "true" : "false") + " | " + gLog;
                }
                Compare(ctx, "ShowFile", std::string(path) + " answer " + std::to_string(answer) + (present ? "" : " no shell"), results);
            }
        }
    }
}
