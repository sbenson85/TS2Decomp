#pragma once
// Shared by the tests of cGZWWWSystem and the network classes under it (gz_www_system*.cpp).
//
// Nothing here reaches the network: the only way out is the two clients' worker threads, and cRZThread::StartRoutine
// (0x1b9bc1, verified on its own) is stood in for on both sides (NoThreads), so no thread starts, no name is looked up
// and no socket is made. The image's socket imports stay trapped by the harness, so a slip would fail the test.
#include "code_patch.h"
#include "difftest.h"
#include "game/game.h"
#include "hooked_table.h"
#include "shape.h"
#include "vt_pairs.h"

#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZMessageTarget2.h"
#include "rz/cRZFile.h"
#include "rz/cRZHTTPClient.h"
#include "rz/cRZFTPClientLowLevel.h"
#include "rz/cRZHTTPFtpClient.h"
#include "rz/cRZString.h"
#include "rz/cRZThread.h"

#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <iterator>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace wwwfx {

using Rng = std::mt19937;

inline uint32_t Below(Rng &rng, uint32_t n) { return static_cast<uint32_t>(rng() % n); }
template <class T, size_t N> const T &Pick(Rng &rng, const T (&values)[N]) { return values[Below(rng, N)]; }

// One side of a comparison: where its functions are, and what it did.
struct Side {
    difftest::Context &ctx;
    bool ours;
    std::string log;

    // The function at `rva`: the image's, or what our hook table installs there.
    template <class Fn> Fn Code(uint32_t rva) const
    {
        if (!ours) return ctx.Original<Fn>(rva);
        const HookSpec *hook = hookedtable::HookAt(rva);
        if (hook == nullptr) {
            std::fprintf(stderr, "gz_www_system: no hook row for 0x%x\n", rva);
            std::abort();
        }
        return reinterpret_cast<Fn>(hook->replacement);
    }

    void Log(const char *format, ...)
    {
        const difftest::NotCounted bookkeeping;
        char line[2048];
        va_list args;
        va_start(args, format);
        const int length = std::vsnprintf(line, sizeof line, format, args);
        va_end(args);
        log.append(line, static_cast<size_t>((std::min)(length, static_cast<int>(sizeof line) - 1)));
        log.push_back('\n');
    }
    void Text(const char *name, const std::string &text)
    {
        const difftest::NotCounted bookkeeping;
        // Long texts (file contents) by length and sum.
        if (text.size() > 400) {
            uint32_t sum = 0;
            for (const char c : text) sum = sum * 31 + static_cast<uint8_t>(c);
            Log("%s=<%u bytes, %08x>", name, static_cast<uint32_t>(text.size()), sum);
            return;
        }
        std::string shown;
        for (const char c : text) {
            char hex[8];
            std::snprintf(hex, sizeof hex, "\\x%02x", static_cast<uint8_t>(c));
            if (c >= ' ' && c < 0x7f) shown.push_back(c);
            else shown += hex;
        }
        Log("%s='%s'", name, shown.c_str());
    }
    void Text(const char *name, const cRZString &text) { Text(name, text.mString); }
};

inline Side *gSide = nullptr; // the side that runs, for the fakes

// The image C runtime's time zone, which mktime needs: the harness maps the image without this step of its start-up
// (__acrt_initialize_timeset). Once: run again, it would undo what the runtime has since read from the system.
inline void PrepareTimeZone(difftest::Context &ctx)
{
    const auto *names = *GameAddress<void *>(0x10dfca8); // _tzname, which that step sets
    if (names == nullptr) ctx.Original<bool(__cdecl *)()>(0x82f7fd)();
}

// Runs `body` for the original and for ours. What they logged must agree, and so must the number of blocks they left
// allocated. Returns the original's log, for the test's own checks that a case was reached.
template <class Body> std::string Compare(difftest::Context &ctx, const std::string &what, Body body)
{
    std::string logs[2];
    long long blocks[2] = {};
    for (int attempt = 0; attempt < 2; ++attempt) {
        for (int i = 0; i < 2; ++i) {
            Side side{ctx, i == 1, {}};
            gSide = &side;
            ctx.Mark(((i == 1 ? "ours: " : "original: ") + what).c_str());
            {
                difftest::AllocationCounter counter;
                body(side);
                counter.Stop();
                blocks[i] = counter.Blocks();
            }
            gSide = nullptr;
            logs[i] = side.log;
        }
        // Either CRT may allocate something once for all on the first call: a real difference is there again.
        if (blocks[0] == blocks[1]) break;
    }
    ++ctx.cases;
    if (logs[0] != logs[1]) {
        size_t at = 0;
        while (at < logs[0].size() && at < logs[1].size() && logs[0][at] == logs[1][at]) ++at;
        size_t line = logs[0].rfind('\n', at == 0 ? 0 : at - 1);
        line = line == std::string::npos ? 0 : line + 1;
        ctx.Fail("%s: original \"%.150s\" ours \"%.150s\"", what.c_str(), logs[0].c_str() + (std::min)(line, logs[0].size()),
                 logs[1].c_str() + (std::min)(line, logs[1].size()));
    }
    if (blocks[0] != blocks[1]) {
        ctx.Fail("%s: blocks left allocated: original %lld, ours %lld", what.c_str(), blocks[0], blocks[1]);
    }
    return logs[0];
}

inline uint32_t ImageRva(const void *address)
{
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(address) - reinterpret_cast<uintptr_t>(GameAddress<void>(0)));
}

// The code in a slot of the object's (or face's) table.
template <class Fn> Fn SlotCode(const void *object, size_t slot)
{
    const void *const table = *static_cast<const void *const *>(object);
    return static_cast<const Fn *>(table)[slot];
}

// Whether an object's first word is the class's table on this side (the game's, or ours).
template <class T> bool HasTable(const Side &side, const T *object, uint32_t gameRva, const void *ours)
{
    const void *word = *static_cast<const void *const *>(static_cast<const void *>(object));
    return word == (side.ours ? ours : GameAddress<void>(gameRva));
}

// Raw memory with the same noise in it on both sides, so that a member left alone shows.
template <class T> struct Noise {
    alignas(T) uint8_t bytes[sizeof(T)];
    Noise()
    {
        for (size_t i = 0; i < sizeof bytes; ++i) bytes[i] = static_cast<uint8_t>(0x5b + i * 7);
    }
    T *Get() { return reinterpret_cast<T *>(bytes); }
};

// cRZThread::StartRoutine on both sides: no thread is started; the call is logged and its data kept.
inline std::vector<std::pair<uint32_t, void *>> gStarted; // routine (RVA), data

// Our routines count as the image's they replace.
inline uint32_t RoutineRva(const void *routine)
{
    if (routine == reinterpret_cast<const void *>(&cRZHTTPClient::WorkerThread)) return 0x99134b;
    if (routine == reinterpret_cast<const void *>(&rzftp::cRZFTPClient::WorkerThread)) return 0x9985f6;
    if (routine == reinterpret_cast<const void *>(&rzftp::cRZFTPClientLowLevel::RunCommand)) return 0x9989a1;
    if (routine == reinterpret_cast<const void *>(&cRZNameLookup::RunThread)) return 0x999678;
    return ImageRva(routine);
}

inline uint32_t __fastcall StandStartRoutine(cRZThread *thread, void *, const void *routine, void *data)
{
    const difftest::NotCounted bookkeeping;
    gStarted.emplace_back(RoutineRva(routine), data);
    if (gSide != nullptr) gSide->Log("thread.Start(0x%x)%s", RoutineRva(routine), thread != nullptr ? "" : " no thread");
    // The thread gives the client back when it ends, so it must be held by now.
    if (gSide != nullptr && RoutineRva(routine) == 0x99134b) {
        gSide->Log("client refs %u", static_cast<const cRZHTTPWorker *>(data)->mClient->mRefCount);
    }
    if (gSide != nullptr && RoutineRva(routine) == 0x9985f6) {
        gSide->Log("client refs %u", static_cast<const rzftp::cRZFTPWorker *>(data)->mClient->mRefCount);
    }
    // So must the command be in the connection.
    if (gSide != nullptr && RoutineRva(routine) == 0x9989a1) {
        const auto *connection = static_cast<const rzftp::cRZFTPClientLowLevel *>(data);
        gSide->Log("async at work %d, state %u command %u, local %d", connection->mAsyncRunning, connection->mState, connection->mCommand,
                   connection->mLocalArgument != nullptr);
        gSide->Text("argument", connection->mArgument.mString);
    }
    return 1;
}

inline void *OurStartRoutine()
{
    const cRZThread thread; // for the table our constructor stores
    return shape::VirtualMemberCode(&cRZThread::StartRoutine, *static_cast<void *const *const *>(static_cast<const void *>(&thread)));
}

struct NoThreads {
    shape::CodePatch image{0x1b9bc1, reinterpret_cast<const void *>(&StandStartRoutine)};
    shape::CodePatch ours{OurStartRoutine(), reinterpret_cast<const void *>(&StandStartRoutine)};
};

class FakeTarget : public cIGZMessageTarget2 {
public:
    explicit FakeTarget(const char *name = "target") : mName(name) {}
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        gSide->Log("%s.AddRef", mName);
        return ++mReferences;
    }
    uint32_t Release() override
    {
        gSide->Log("%s.Release", mName);
        return --mReferences;
    }
    bool DoMessage(void *message) override
    {
        auto *standard = static_cast<cIGZMessage2Standard *>(message);
        gSide->Log("%s.DoMessage type %08x data %d%d%d%d", mName, standard->GetType(), standard->HasData1(),
                   standard->HasData2(), standard->HasData3(), standard->HasData4());
        Received(standard);
        return true;
    }
    virtual void Received(cIGZMessage2Standard *) {}

    const char *mName;
    uint32_t mReferences = 1;
};

// The files the tests use, all in the run's own directory.
inline std::string SandboxFile(const std::string &name)
{
    std::string path;
    for (const wchar_t c : difftest::SandboxPath(L"")) path.push_back(static_cast<char>(c));
    return path + name;
}
inline bool FileThere(const std::string &path) { return cRZFile::PathExists(cRZString(path)); }
inline void MakeFile(const std::string &path, const std::string &text = "x")
{
    cRZFile file(path.c_str());
    file.Open(2, 3, 1); // write, create always
    file.Write(text.data(), static_cast<uint32_t>(text.size()));
    file.Close();
}
inline std::string FileText(const std::string &path)
{
    cRZFile file(path.c_str());
    if (!file.Open(1, 2, 1)) return "(no file)";
    std::string text(file.Length(), '\0');
    file.Read(text.data(), static_cast<uint32_t>(text.size()));
    file.Close();
    return text;
}
inline void RemoveFile(const std::string &path) { cRZFile(path.c_str()).Remove(); }

// The current directory in the sandbox, for the files looked for there.
struct InSandbox {
    wchar_t before[MAX_PATH] = {};
    InSandbox()
    {
        GetCurrentDirectoryW(MAX_PATH, before);
        SetCurrentDirectoryW(difftest::SandboxDir().c_str());
    }
    ~InSandbox() { SetCurrentDirectoryW(before); }
};

// The tables of wide-character file and directory functions (rz/WinApiTables.h), which the game fills when it starts, with
// the sandbox's functions in them. Our code reads the image's tables.
struct WideFunctions {
    static constexpr std::pair<uint32_t, const char *> kFunctions[] = {
        {0x10cb5e0, "CreateFileW"},        {0x10cb5e4, "CopyFileW"},      {0x10cb5e8, "MoveFileExW"},   {0x10cb5ec, "FindFirstFileW"},
        {0x10cb5f0, "DeleteFileW"},        {0x10cb5f4, "GetFileAttributesW"}, {0x10cb614, "MoveFileExW"}, {0x10cb618, "FindFirstFileW"},
        {0x10cb61c, "FindNextFileW"},      {0x10cb620, "CreateDirectoryW"}, {0x10cb624, "RemoveDirectoryW"},
    };
    void *before[std::size(kFunctions)];
    WideFunctions()
    {
        for (size_t i = 0; i < std::size(kFunctions); ++i) {
            void *&entry = *GameAddress<void *>(kFunctions[i].first);
            before[i] = std::exchange(entry, difftest::SandboxFunction(kFunctions[i].second));
        }
    }
    ~WideFunctions()
    {
        for (size_t i = 0; i < std::size(kFunctions); ++i) *GameAddress<void *>(kFunctions[i].first) = before[i];
    }
};

// Removes the ".cache" files of a directory. Their number.
inline uint32_t RemoveCacheFiles(const std::string &directory)
{
    WIN32_FIND_DATAA found;
    uint32_t count = 0;
    const HANDLE search = FindFirstFileA((directory + "\\*.cache").c_str(), &found);
    if (search == INVALID_HANDLE_VALUE) return 0;
    do {
        DeleteFileA((directory + "\\" + found.cFileName).c_str());
        ++count;
    } while (FindNextFileA(search, &found));
    FindClose(search);
    return count;
}

// Stands in for cRZFile::Read or Write when it is to fail.
inline bool __fastcall StandNoTransfer(void *, void *, void *, uint32_t)
{
    gSide->Log("file: read or written, failed");
    return false;
}

// A time from the clock as its distance from now in hundreds of seconds, one from elsewhere as it is. The two sides run
// seconds apart, so the tests keep to lifetimes of whole hundreds, and to 0x7fffffff, which wraps.
inline std::string TimeFromNow(uint32_t time)
{
    for (const uint32_t lifetime : {0u, 0x7fffffffu}) {
        const auto distance = static_cast<int32_t>(time - lifetime - static_cast<uint32_t>(_time64(nullptr)));
        if (distance < -1000000 || distance > 1000000) continue;
        return (lifetime != 0 ? "<wrapped" : "<now") + std::to_string((distance + 1000050) / 100 - 10000) + "h>";
    }
    return std::to_string(time);
}

// Runs the body with a time that is still now, for original and our code, when it ends: for what happens at the very
// second a time names. Run again when the second passed meanwhile.
template <class Body> void WithinOneSecond(Side &side, Body body)
{
    const auto clock = [](bool precise) {
        FILETIME time;
        if (precise) GetSystemTimePreciseAsFileTime(&time);
        else GetSystemTimeAsFileTime(&time);
        const uint64_t ticks = static_cast<uint64_t>(time.dwHighDateTime) << 32 | time.dwLowDateTime;
        return static_cast<uint32_t>(ticks / 10000000 - 11644473600);
    };
    const std::string before = side.log;
    for (;;) {
        const uint32_t now = clock(false);
        if (clock(true) != now) continue;
        body(now);
        if (clock(true) == now) return;
        side.log = before;
    }
}

// A text with the times in it written that way.
inline std::string WithTimesFromNow(const std::string &text)
{
    std::string shown;
    for (size_t at = 0; at < text.size();) {
        const size_t end = (std::min)(text.find_first_not_of("0123456789", at), text.size());
        if (end - at == 10) shown += TimeFromNow(static_cast<uint32_t>(std::strtoul(text.substr(at, 10).c_str(), nullptr, 10)));
        else shown += text.substr(at, end == at ? 1 : end - at);
        at = end == at ? at + 1 : end;
    }
    return shown;
}

// The FTP client with its counts logged; freed by its last release.
class FakeFTPClient : public rzftp::cRZFTPClient {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        gSide->Log("ftp.AddRef");
        return ++mRefCount;
    }
    uint32_t Release() override
    {
        gSide->Log("ftp.Release");
        if (--mRefCount != 0) return mRefCount;
        delete this;
        return 0;
    }
    bool DoMessage(void *) override { return false; }
};
static_assert(sizeof(FakeFTPClient) == sizeof(rzftp::cRZFTPClient));

inline void DumpHeaders(Side &side, const std::vector<rzhttp::HeaderField> &headers)
{
    side.Log("headers: %u", static_cast<uint32_t>(headers.size()));
    for (const auto &[name, value] : headers) {
        side.Text("  name", name);
        side.Text("  value", value);
    }
}

inline void Dump(Side &side, const cRZHTTPMessage *message)
{
    if (message == nullptr) {
        side.Log("no message");
        return;
    }
    side.Log("message: refs %d version %d.%d file %d redirects %u table %d", message->mRefCount, message->mMajorVersion,
             message->mMinorVersion, message->mBodyIsFile, message->mRedirects,
             HasTable(side, message, cRZHTTPMessage::kVTable, cRZHTTPMessage::OwnVTable()));
    side.Text("method", message->mMethod);
    side.Text("url", message->mUrl);
    side.Text("original url", message->mOriginalUrl);
    side.Text("header text", message->mHeaderText);
    side.Text("body", message->mBody);
    DumpHeaders(side, message->mHeaders);
}

} // namespace wwwfx
