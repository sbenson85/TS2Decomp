// Differential tests for PathFileTime (0x1c2068) and PathDelete (0x1c2e25), lane QK. The original reaches the CRT's stat in
// the image (0x83bab7) and a wide file function cell / an import slot, none of which run in the harness, so each is stood in
// on both sides alike: the image's stat by a wrapper over the host _stat64i32, the delete cells by fakes that log the text.
#include "difftest.h"
#include "code_patch.h"
#include "game/game.h"
#include "rz/PathFileOps.h"
#include "rz/DirectoryScan.h"
#include "rz/RZTextConvert.h"
#include "rz/cRZFile.h"
#include "app/AppServices2.h"
#include "gz/cIGZString.h"
#include "rz/cRZString.h"

#define NOMINMAX
#include <windows.h>

#include <sys/stat.h>
#include <sys/utime.h>

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

std::vector<std::string> gLog;

int __cdecl StandStat(const char *path, struct _stat64i32 *out)
{
    gLog.push_back(std::string("stat ") + path);
    return _stat64i32(path, out);
}

int __cdecl StandUtime(const char *path, struct __utimbuf64 *times)
{
    gLog.push_back(std::string("utime ") + path);
    return _utime64(path, times);
}

bool __cdecl StandConvertString(const cIGZString &src, cIGZString &dst, int32_t)
{
    dst.FromChar(src.Data(), src.Strlen());
    return true;
}

BOOL WINAPI FakeDeleteW(LPCWSTR path)
{
    std::string text;
    for (; *path; ++path) text.push_back(static_cast<char>(*path));
    gLog.push_back("deleteW " + text);
    return 1;
}

BOOL WINAPI FakeDeleteA(LPCSTR path)
{
    gLog.push_back(std::string("deleteA ") + path);
    return path[0] == 'y';
}

void MakeFile(const std::wstring &name)
{
    void *h = difftest::SandboxCreateFile(name, 0x40000000, 2);
    difftest::SandboxCloseFile(h);
}

using TimeFn = uint32_t(__cdecl *)(const cIGZString *, int32_t);
using DeleteFn = uint32_t(__cdecl *)(const cIGZString *);

} // namespace

DIFF_TEST(PathFileOps_Time, 0x1c2068)
{
    auto orig = ctx.Original<TimeFn>(0x1c2068);
    shape::StandIn convert(0x1b025d, &RZText::ConvertStringToString, &StandConvertString);
    shape::CodePatch stat(0x83bab7, reinterpret_cast<const void *>(&StandStat));
    difftest::EmptySandbox();
    MakeFile(L"a.dat");
    {
        // Three different times, so that choosing the wrong one of the three shows.
        HANDLE h = CreateFileW(difftest::SandboxPath(L"a.dat").c_str(), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE,
                               nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        auto at = [](uint64_t unixSeconds) {
            const uint64_t ticks = (unixSeconds + 11644473600ull) * 10000000ull;
            FILETIME t;
            t.dwLowDateTime = static_cast<DWORD>(ticks);
            t.dwHighDateTime = static_cast<DWORD>(ticks >> 32);
            return t;
        };
        const FILETIME created = at(1500000000), accessed = at(1600000001), written = at(1700000002);
        if (h == INVALID_HANDLE_VALUE || !SetFileTime(h, &created, &accessed, &written)) ctx.Fail("could not set the sandbox file's times");
        if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    }
    SetCurrentDirectoryW(difftest::SandboxDir().c_str());  // short relative names stay in the string's inline buffer (no heap free)
    const std::string existing = "a.dat";
    const std::string missing = "none.dat";
    int nonzero = 0;
    for (const std::string &p : {existing, missing}) {
        for (int32_t which = -1; which <= 5; ++which) {
            alignas(8) unsigned char raw[sizeof(cRZString)];
            cRZString *s = reinterpret_cast<cRZString *>(raw);
            s->Construct(p.c_str());
            gLog.clear();
            const uint32_t a = orig(s->AsInterface(), which);
            const std::vector<std::string> la = gLog;
            gLog.clear();
            const uint32_t b = PathFileTime(s->AsInterface(), which);
            if (a != b) ctx.Fail("%s which %d: original %u, ours %u", p.c_str(), which, a, b);
            if (la.size() != 1 || la[0] != "stat " + p) ctx.Fail("%s which %d: original did not stat the converted text once", p.c_str(), which);
            if (a) ++nonzero;
            s->Destruct();
        }
    }
    if (nonzero < 3) ctx.Fail("setup reaches too little (%d nonzero times)", nonzero);
}

// The image's _utime64 (0x83c82b) is stood in for by a wrapper over the host's, like its stat.
DIFF_TEST(PathFileOps_SetTime, 0x1c37b1)
{
    using Fn = bool(__cdecl *)(const cIGZString *, int32_t, int32_t);
    const Fn orig = ctx.Original<Fn>(0x1c37b1);
    shape::StandIn convert(0x1b025d, &RZText::ConvertStringToString, &StandConvertString);
    shape::CodePatch stat(0x83bab7, reinterpret_cast<const void *>(&StandStat));
    shape::CodePatch utime(0x83c82b, reinterpret_cast<const void *>(&StandUtime));
    difftest::EmptySandbox();
    MakeFile(L"a.dat");
    SetCurrentDirectoryW(difftest::SandboxDir().c_str());
    // The file starts with the same two times for each side.
    const auto run = [&](Fn set, const char *name, int32_t which, int32_t seconds) {
        __utimbuf64 before{1600000001, 1700000002};
        _utime64("a.dat", &before);
        cRZString path(name);
        gLog.clear();
        const bool done = set(path.AsInterface(), which, seconds);
        struct _stat64i32 now{};
        _stat64i32("a.dat", &now);
        gLog.push_back("done " + std::to_string(done) + " accessed " + std::to_string(now.st_atime) + " written " +
                       std::to_string(now.st_mtime));
        return gLog;
    };
    for (const char *name : {"a.dat", "none.dat"}) {
        for (int32_t which = -1; which <= 5; ++which) {
            for (const int32_t seconds : {1500000000, 86400, -1}) {
                const std::vector<std::string> theirs = run(orig, name, which, seconds);
                const std::vector<std::string> ours = run(&PathSetTime, name, which, seconds);
                ++ctx.cases;
                if (theirs.back() != ours.back()) {
                    ctx.Fail("%s which %d to %d: original \"%s\", ours \"%s\"", name, which, seconds, theirs.back().c_str(),
                             ours.back().c_str());
                }
                if (std::string(name) != "a.dat" || seconds != 1500000000) continue;
                if (which == 2 || which == 3) {
                    if (theirs.size() != 3 || theirs[1] != "utime a.dat") ctx.Fail("which %d: the original set no time", which);
                }
                const char *const expected = which == 2   ? "done 1 accessed 1600000001 written 1500000000"
                                             : which == 3 ? "done 1 accessed 1500000000 written 1700000002"
                                                          : "done 0 accessed 1600000001 written 1700000002";
                if (theirs.back() != expected) ctx.Fail("which %d: the original left \"%s\"", which, theirs.back().c_str());
            }
        }
    }
}

DIFF_TEST(PathFileOps_Delete, 0x1c2e25)
{
    auto orig = ctx.Original<DeleteFn>(0x1c2e25);
    void **wide = GameAddress<void *>(0x10cb5f0);
    void **iat = GameAddress<void *>(0xd9a1f0);
    void *savedWide = *wide, *savedIat = *iat;
    const char *names[] = {"yes.dat", "no.dat", "C:\\x\\y.dat", ""};
    int ok = 0;
    for (int variant = 0; variant < 2; ++variant) {
        *wide = variant ? reinterpret_cast<void *>(&FakeDeleteW) : nullptr;
        *iat = reinterpret_cast<void *>(&FakeDeleteA);
        for (const char *n : names) {
            alignas(8) unsigned char raw[sizeof(cRZString)];
            cRZString *s = reinterpret_cast<cRZString *>(raw);
            s->Construct(n);
            gLog.clear();
            const bool a = (orig(s->AsInterface()) & 0xff) != 0;
            const std::vector<std::string> la = gLog;
            gLog.clear();
            const bool b = PathDelete(s->AsInterface());
            if (a != b) ctx.Fail("variant %d '%s': original %d, ours %d", variant, n, a, b);
            if (la != gLog || la.size() != 1) ctx.Fail("variant %d '%s': calls differ", variant, n);
            if (a) ++ok;
            s->Destruct();
        }
    }
    *wide = savedWide;
    *iat = savedIat;
    if (ok < 3) ctx.Fail("setup reaches too little (%d successes)", ok);
}

// ---- Lane 261213n: 0x1c116e, 0x1c1a65, 0x1c2182, 0x1c2269, 0x1c3505, 0x1c5fa0 ------------------------------------------------

namespace {

struct ScopedPtrPatch {
    void **slot;
    void *saved;
    ScopedPtrPatch(uint32_t rva, void *replacement) : slot(GameAddress<void *>(rva)), saved(*slot) { *slot = replacement; }
    ~ScopedPtrPatch() { *slot = saved; }
};

std::string NarrowW(LPCWSTR w)
{
    std::string out;
    for (; w && *w; ++w) out.push_back(static_cast<char>(*w));
    return out;
}

bool gFailCreate = false;
HANDLE gFakeHandle = reinterpret_cast<HANDLE>(0x12345678u);

HANDLE WINAPI FakeCreateFileW(LPCWSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp,
                              DWORD flags, HANDLE tmpl)
{
    char buf[256];
    std::snprintf(buf, sizeof(buf), "createW %s %lx %lx %lu %lu %lx %p", NarrowW(path).c_str(), access, share,
                  sa ? sa->nLength : 0u, disp, flags, tmpl);
    gLog.push_back(buf);
    return gFailCreate ? INVALID_HANDLE_VALUE : gFakeHandle;
}

HANDLE WINAPI FakeCreateFileA(LPCSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp,
                              DWORD flags, HANDLE tmpl)
{
    char buf[256];
    std::snprintf(buf, sizeof(buf), "createA %s %lx %lx %lu %lu %lx %p", path, access, share,
                  sa ? sa->nLength : 0u, disp, flags, tmpl);
    gLog.push_back(buf);
    return gFailCreate ? INVALID_HANDLE_VALUE : gFakeHandle;
}

DWORD WINAPI FakeSetFilePointer(HANDLE h, LONG dist, PLONG distHi, DWORD method)
{
    char buf[128];
    std::snprintf(buf, sizeof(buf), "seek %p %ld %p %lu", h, dist, distHi, method);
    gLog.push_back(buf);
    return 0;
}

BOOL WINAPI FakeSetEndOfFile(HANDLE h)
{
    char buf[64];
    std::snprintf(buf, sizeof(buf), "eof %p", h);
    gLog.push_back(buf);
    return TRUE;
}

BOOL WINAPI FakeCloseHandle(HANDLE h)
{
    char buf[64];
    std::snprintf(buf, sizeof(buf), "close %p", h);
    gLog.push_back(buf);
    return TRUE;
}

bool gDiskFail = false;
uint64_t gDiskFreeBytes = 0;

BOOL WINAPI FakeGetDiskFreeSpaceExW(LPCWSTR dir, PULARGE_INTEGER avail, PULARGE_INTEGER total, PULARGE_INTEGER freeB)
{
    gLog.push_back("diskW " + NarrowW(dir));
    if (gDiskFail) {
        avail->QuadPart = 0xdeadbeef12345678ull;
        return FALSE;
    }
    avail->QuadPart = gDiskFreeBytes;
    total->QuadPart = gDiskFreeBytes + 1000;
    freeB->QuadPart = gDiskFreeBytes + 500;
    return TRUE;
}

BOOL WINAPI FakeGetDiskFreeSpaceExA(LPCSTR dir, PULARGE_INTEGER avail, PULARGE_INTEGER total, PULARGE_INTEGER freeB)
{
    gLog.push_back(std::string("diskExA ") + dir);
    if (gDiskFail) return FALSE;
    avail->QuadPart = gDiskFreeBytes;
    total->QuadPart = gDiskFreeBytes + 1000;
    freeB->QuadPart = gDiskFreeBytes + 500;
    return TRUE;
}

BOOL WINAPI FakeGetDiskFreeSpaceA(LPCSTR dir, LPDWORD spc, LPDWORD bps, LPDWORD freeC, LPDWORD totalC)
{
    gLog.push_back(std::string("diskA ") + dir);
    if (gDiskFail) return FALSE;
    *spc = 8;
    *bps = 512;
    *freeC = static_cast<DWORD>(gDiskFreeBytes & 0xffffu);
    *totalC = 100000;
    return TRUE;
}

DWORD gFakeAttrResult = 0;
BOOL gFakeSetAttrResult = TRUE;

DWORD WINAPI FakeGetFileAttributesW(LPCWSTR path)
{
    gLog.push_back("getAttrW " + NarrowW(path));
    return gFakeAttrResult;
}

DWORD WINAPI FakeGetFileAttributesA(LPCSTR path)
{
    gLog.push_back(std::string("getAttrA ") + path);
    return gFakeAttrResult;
}

BOOL WINAPI FakeSetFileAttributesW(LPCWSTR path, DWORD attrs)
{
    char buf[256];
    std::snprintf(buf, sizeof(buf), "setAttrW %s %lx", NarrowW(path).c_str(), attrs);
    gLog.push_back(buf);
    return gFakeSetAttrResult;
}

BOOL WINAPI FakeSetFileAttributesA(LPCSTR path, DWORD attrs)
{
    char buf[256];
    std::snprintf(buf, sizeof(buf), "setAttrA %s %lx", path, attrs);
    gLog.push_back(buf);
    return gFakeSetAttrResult;
}

int gRemoveCalls = 0;
int gRemoveSucceedAt = 0;
DWORD gFakeLastError = 0;
bool gFakeDirExists = false;

BOOL WINAPI FakeRemoveDirW(LPCWSTR path)
{
    const std::string s = NarrowW(path);
    gLog.push_back("rmdirW " + s);
    ++gRemoveCalls;
    if (gRemoveSucceedAt > 0 && gRemoveCalls >= gRemoveSucceedAt) return TRUE;
    if (s.find("sub") != std::string::npos) return TRUE;
    return FALSE;
}

BOOL WINAPI FakeRemoveDirA(LPCSTR path)
{
    const std::string s(path);
    gLog.push_back("rmdirA " + s);
    ++gRemoveCalls;
    if (gRemoveSucceedAt > 0 && gRemoveCalls >= gRemoveSucceedAt) return TRUE;
    if (s.find("sub") != std::string::npos) return TRUE;
    return FALSE;
}

DWORD WINAPI FakeGetLastError()
{
    gLog.push_back("gle");
    return gFakeLastError;
}

bool __cdecl FakeDirExists(const cRZString *path)
{
    gLog.push_back("dirExists " + path->mString);
    return gFakeDirExists;
}

bool gListFoldersOk = false;
bool gListFilesOk = false;
bool gDeleteOk = true;

bool __fastcall FakeListFolders(DirectoryScan *, void *, dscan::PathList *out, uint32_t dots)
{
    char buf[64];
    std::snprintf(buf, sizeof(buf), "listFolders %u", dots);
    gLog.push_back(buf);
    if (!gListFoldersOk) return false;
    cRZString sub("sub1");
    out->emplace_back(sub);
    return true;
}

bool __fastcall FakeListFiles(DirectoryScan *, void *, dscan::PathList *out)
{
    gLog.push_back("listFiles");
    if (!gListFilesOk) return false;
    cRZString f1("a.txt");
    cRZString f2("b.txt");
    out->emplace_back(f1);
    out->emplace_back(f2);
    return true;
}

bool __cdecl FakePathDeleteForRmdir(const cIGZString *path)
{
    gLog.push_back(std::string("del ") + path->ToChar());
    return gDeleteOk;
}

bool gFakePathExists = false;
bool gFakeFileOpenOk = false;

bool __cdecl FakePathExists(const cIGZString &path)
{
    gLog.push_back(std::string("exists ") + path.ToChar());
    return gFakePathExists;
}

bool __fastcall FakeFileOpen(cRZFile *, void *, uint32_t access, uint32_t creation, uint32_t share)
{
    char buf[64];
    std::snprintf(buf, sizeof(buf), "open %u %u %u", access, creation, share);
    gLog.push_back(buf);
    return gFakeFileOpenOk;
}

bool __fastcall FakeFileClose(cRZFile *, void *)
{
    gLog.push_back("fileClose");
    return true;
}

} // namespace

DIFF_TEST(PathFileOps_CreateOrTouch, 0x1c116e)
{
    using Fn = uint32_t(__cdecl *)(const cIGZString *, uint32_t);
    auto orig = ctx.Original<Fn>(0x1c116e);
    shape::StandIn convert(0x1b025d, &RZText::ConvertStringToString, &StandConvertString);
    ScopedPtrPatch pCreateA(0xd9a1ac, reinterpret_cast<void *>(&FakeCreateFileA));
    ScopedPtrPatch pSeek(0xd9a1b0, reinterpret_cast<void *>(&FakeSetFilePointer));
    ScopedPtrPatch pEof(0xd9a210, reinterpret_cast<void *>(&FakeSetEndOfFile));
    ScopedPtrPatch pClose(0xd9a17c, reinterpret_cast<void *>(&FakeCloseHandle));

    for (int wide = 0; wide < 2; ++wide) {
        ScopedPtrPatch pCreateW(0x10cb5e0, wide ? reinterpret_cast<void *>(&FakeCreateFileW) : nullptr);
        for (int fail = 0; fail < 2; ++fail) {
            gFailCreate = fail != 0;
            for (int trunc = 0; trunc < 2; ++trunc) {
                cRZString path("C:\\tmp\\touch_test.dat");
                gLog.clear();
                const bool a = (orig(path.AsInterface(), static_cast<uint32_t>(trunc) | 0xab00u) & 0xffu) != 0;
                const auto la = gLog;
                gLog.clear();
                const bool b = PathCreateOrTouch(path.AsInterface(), trunc != 0);
                ++ctx.cases;
                if (a != b || la != gLog)
                    ctx.Fail("wide=%d fail=%d trunc=%d: orig %d ours %d (logs %zu/%zu)", wide, fail, trunc, a, b,
                             la.size(), gLog.size());
            }
        }
    }
}

DIFF_TEST(PathFileOps_FreeDiskSpace, 0x1c1a65)
{
    using Fn = uint64_t(__cdecl *)(const cIGZString *);
    auto orig = ctx.Original<Fn>(0x1c1a65);
    ScopedPtrPatch pDiskA(0xd9a200, reinterpret_cast<void *>(&FakeGetDiskFreeSpaceA));
    const char *paths[] = {"C:\\dir\\file.package", "D:/other/a.txt", "relative\\path.dat", ""};
    const uint64_t sizes[] = {0ull, 123456ull, 0x123456789abull};

    for (int mode = 0; mode < 3; ++mode) {
        ScopedPtrPatch pW(0x10cb60c, mode == 0 ? reinterpret_cast<void *>(&FakeGetDiskFreeSpaceExW) : nullptr);
        ScopedPtrPatch pExA(0x10cb608, mode == 1 ? reinterpret_cast<void *>(&FakeGetDiskFreeSpaceExA) : nullptr);
        for (int fail = 0; fail < 2; ++fail) {
            gDiskFail = fail != 0;
            for (uint64_t sz : sizes) {
                gDiskFreeBytes = sz;
                for (const char *p : paths) {
                    cRZString s(p);
                    gLog.clear();
                    const uint64_t a = orig(s.AsInterface());
                    const auto la = gLog;
                    gLog.clear();
                    const uint64_t b = PathFreeDiskSpace(s.AsInterface());
                    ++ctx.cases;
                    if (a != b || la != gLog)
                        ctx.Fail("mode=%d fail=%d '%s': orig %llu ours %llu", mode, fail, p, a, b);
                }
            }
        }
    }
}

DIFF_TEST(PathFileOps_IsWritable, 0x1c2182)
{
    using Fn = uint32_t(__cdecl *)(const cIGZString *);
    auto orig = ctx.Original<Fn>(0x1c2182);
    shape::StandIn exists(0x1c1242, static_cast<bool(__cdecl *)(const cIGZString &)>(&cRZFile::PathExists),
                          &FakePathExists);
    cRZFile probeFile;
    void *const *fileVt = nullptr;
    std::memcpy(&fileVt, &probeFile, sizeof(fileVt));
    shape::StandIn open(0x1c285d, shape::VirtualMemberCode(&cRZFile::Open, fileVt), &FakeFileOpen);
    shape::StandIn close(0x1c0faa, shape::VirtualMemberCode(&cRZFile::Close, fileVt), &FakeFileClose);
    ScopedPtrPatch pCreateW(0x10cb5e0, reinterpret_cast<void *>(&FakeCreateFileW));
    ScopedPtrPatch pDeleteW(0x10cb5f0, reinterpret_cast<void *>(&FakeDeleteW));
    ScopedPtrPatch pClose(0xd9a17c, reinterpret_cast<void *>(&FakeCloseHandle));

    cRZString path("C:\\tmp\\writable.package");
    for (int ex = 0; ex < 2; ++ex) {
        gFakePathExists = ex != 0;
        for (int ok = 0; ok < 2; ++ok) {
            gFakeFileOpenOk = ok != 0;
            gFailCreate = ok == 0;
            gLog.clear();
            const bool a = (orig(path.AsInterface()) & 0xffu) != 0;
            const auto la = gLog;
            gLog.clear();
            const bool b = PathIsWritable(path.AsInterface());
            ++ctx.cases;
            if (a != b || la != gLog)
                ctx.Fail("exists=%d ok=%d: orig %d ours %d (logs %zu/%zu)", ex, ok, a, b, la.size(), gLog.size());
        }
    }
}

DIFF_TEST(PathFileOps_IsSubpath, 0x1c2269)
{
    using Fn = uint32_t(__cdecl *)(const char *, const char *);
    auto orig = ctx.Original<Fn>(0x1c2269);
    const char *prefixes[] = {"",         "\\",      "/",         "C:\\Sims",      "C:/Sims/",
                              "C:\\Sims\\", "c:\\sims\\data", "C:\\Sim", "C:\\Sims\\Sub\\Deep"};
    const char *paths[] = {"",
                           "\\",
                           "/",
                           "C:\\Sims",
                           "C:\\Sims\\",
                           "C:/sims/Data/foo.package",
                           "C:\\Sims2\\foo",
                           "C:\\SIMS\\SUB\\deep\\file",
                           "D:\\Sims\\foo"};
    for (const char *pre : prefixes) {
        for (const char *p : paths) {
            const bool a = (orig(pre, p) & 0xffu) != 0;
            const bool b = PathIsSubpath(pre, p);
            ++ctx.cases;
            if (a != b) ctx.Fail("prefix='%s' path='%s': orig %d ours %d", pre, p, a, b);
        }
    }
}

DIFF_TEST(PathFileOps_SetAttributes, 0x1c3505)
{
    using Fn = uint32_t(__cdecl *)(const cIGZString *, uint32_t, uint32_t);
    auto orig = ctx.Original<Fn>(0x1c3505);
    shape::StandIn convert(0x1b025d, &RZText::ConvertStringToString, &StandConvertString);
    ScopedPtrPatch pGetA(0xd9a204, reinterpret_cast<void *>(&FakeGetFileAttributesA));
    ScopedPtrPatch pSetA(0xd9a214, reinterpret_cast<void *>(&FakeSetFileAttributesA));

    const uint32_t masks[] = {0u, 2u, 8u, 0x10u, 0x18u, 0x20u, 0x40u, 0x80u, 0x1000u, 0x2u | 0x20u | 0x40u | 0x80u, 0x1002u};
    const DWORD initialAttrs[] = {0u, 1u, 0x27u};
    cRZString path("C:\\tmp\\attr.package");

    for (int wide = 0; wide < 3; ++wide) {
        // wide==0: both W set; wide==1: getW null, setW set; wide==2: both W null (ANSI)
        ScopedPtrPatch pGetW(0x10cb5f4, wide == 0 ? reinterpret_cast<void *>(&FakeGetFileAttributesW) : nullptr);
        ScopedPtrPatch pSetW(0x10cb5f8, wide < 2 ? reinterpret_cast<void *>(&FakeSetFileAttributesW) : nullptr);
        for (DWORD init : initialAttrs) {
            gFakeAttrResult = init;
            for (uint32_t mask : masks) {
                for (int enable = 0; enable < 2; ++enable) {
                    for (int setOk = 0; setOk < 2; ++setOk) {
                        gFakeSetAttrResult = setOk;
                        gLog.clear();
                        const bool a = (orig(path.AsInterface(), mask, static_cast<uint32_t>(enable) | 0xfe00u) & 0xffu) != 0;
                        const auto la = gLog;
                        gLog.clear();
                        const bool b = PathSetAttributes(path.AsInterface(), mask, enable != 0);
                        ++ctx.cases;
                        if (a != b || la != gLog)
                            ctx.Fail("wide=%d init=%lx mask=%lx en=%d setOk=%d: orig %d ours %d", wide, init, mask,
                                     enable, setOk, a, b);
                    }
                }
            }
        }
    }
}

DIFF_TEST(PathFileOps_RemoveDirectory, 0x1c5fa0)
{
    using Fn = uint32_t(__cdecl *)(const cRZString *, uint32_t);
    auto orig = ctx.Original<Fn>(0x1c5fa0);
    shape::StandIn convert(0x1b025d, &RZText::ConvertStringToString, &StandConvertString);
    shape::StandIn dirExists(0x1c4f94, &as2::DirectoryExists, &FakeDirExists);
    shape::StandIn listFolders(0x1c587f, &DirectoryScan::ListFolders, &FakeListFolders);
    shape::StandIn listFiles(0x1c5bbd, &DirectoryScan::ListFiles, &FakeListFiles);
    ScopedPtrPatch pDelW(0x10cb5f0, reinterpret_cast<void *>(&FakeDeleteW));
    ScopedPtrPatch pDelA(0xd9a1f0, reinterpret_cast<void *>(&FakeDeleteA));
    ScopedPtrPatch pRmA(0xd9a240, reinterpret_cast<void *>(&FakeRemoveDirA));
    ScopedPtrPatch pGle(0xd9a118, reinterpret_cast<void *>(&FakeGetLastError));

    const char *dirs[] = {"C:\\tmp\\dir", "C:\\tmp\\dir\\", "C:\\tmp\\dir/", ""};
    const DWORD errors[] = {2u, 3u, 19u, 145u};

    for (int wide = 0; wide < 2; ++wide) {
        ScopedPtrPatch pRmW(0x10cb624, wide ? reinterpret_cast<void *>(&FakeRemoveDirW) : nullptr);
        for (const char *d : dirs) {
            cRZString path(d);
            for (int rec = 0; rec < 2; ++rec) {
                for (DWORD err : errors) {
                    for (int exists = 0; exists < 2; ++exists) {
                        for (int succeedAt : {1, 2, 0}) {
                            gFakeLastError = err;
                            gFakeDirExists = exists != 0;
                            gListFoldersOk = (err == 145u);
                            gListFilesOk = (err == 145u);
                            gDeleteOk = (succeedAt != 0);
                            gRemoveSucceedAt = succeedAt;

                            gRemoveCalls = 0;
                            gLog.clear();
                            const bool a = (orig(&path, static_cast<uint32_t>(rec) | 0xab00u) & 0xffu) != 0;
                            const auto la = gLog;

                            gRemoveCalls = 0;
                            gLog.clear();
                            const bool b = RemoveDirectoryPath(&path, rec != 0);
                            ++ctx.cases;
                            if (a != b || la != gLog)
                                ctx.Fail("wide=%d '%s' rec=%d err=%lu ex=%d succ=%d: orig %d ours %d (logs %zu/%zu)",
                                         wide, d, rec, err, exists, succeedAt, a, b, la.size(), gLog.size());
                        }
                    }
                }
            }
        }
    }
}
