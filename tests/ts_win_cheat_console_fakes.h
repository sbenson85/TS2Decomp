#pragma once
// Shared test fakes and helpers for tests/ts_win_cheat_console.cpp and tests/ts_win_cheat_console_ops.cpp.
#include "app/cTSWinCheatConsole.h"

#include "app_debugger_fakes.h"
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "gz/cArguments.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIBaseParser.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZFontSys.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cInputEditFilter.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZTextFile.h"
#include "shape.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cCheatCommand.h"
#include "ts/cITSCheatSystem.h"
#include "ui/cIGZWinGen.h"
#include "ui/cIGZWinTextEdit.h"
#include "vt_pairs.h"

#define NOMINMAX
#include <windows.h>

#include <array>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <new>
#include <set>
#include <string>
#include <vector>

namespace cc_test {

using namespace appdebugger;

constexpr uint32_t kFaceOffsets[6] = {0x00, 0x04, 0x08, 0x0c, 0x1c, 0x20};
constexpr uint32_t kGameVTables[6] = {0xeb5b44, 0xeb5b7c, 0xeb5b94, 0xeb5ba8, 0xeb5c0c, 0xeb5c44};
constexpr unsigned kFaceSlots[6] = {13, 5, 4, 24, 13, 6};

constexpr uint32_t kFrameworkGlobal = 0x10c9378;
constexpr uint32_t kCOMDirectorObj = 0x10c9390;
constexpr uint32_t kCOMDirectorGuard = 0x10c93f4;
constexpr uint32_t kIatGetCurrentThreadId = 0xd9a194;
constexpr uint32_t kWinMgrServiceId = 0xa417445eu;
constexpr uint32_t kWinMgrIid = 0x5a4u;

inline uint32_t gTestThreadId = 0;
inline uint32_t WINAPI FakeGetCurrentThreadId() { return gTestThreadId; }

class IatGuard {
public:
    IatGuard(difftest::Context &ctx, uint32_t rva, void *fn) : mSlot(ctx.image.At<void *>(rva)), mSaved(*mSlot)
    {
        *mSlot = fn;
    }
    ~IatGuard() { *mSlot = mSaved; }

private:
    void **mSlot;
    void *mSaved;
};

template <typename R, typename... A> R CallSlot(void *face, unsigned slot, A... args)
{
    void *const *vt = nullptr;
    std::memcpy(&vt, face, sizeof(vt));
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>(vt[slot]);
    return fn(face, args...);
}

inline void StoreOutPtr(uint32_t addr, void *ptr)
{
    std::memcpy(reinterpret_cast<void *>(static_cast<uintptr_t>(addr)), &ptr, sizeof(ptr));
}

inline void *Face0(cTSWinCheatConsole *c) { return static_cast<cITSWinCheatConsole *>(c); }
inline void *Face1(cTSWinCheatConsole *c) { return static_cast<cIGZWinProc *>(c); }
inline void *Face2(cTSWinCheatConsole *c) { return static_cast<cIGZMessageTarget2 *>(c); }
inline void *Face3(cTSWinCheatConsole *c) { return static_cast<cRZTextOStream *>(c); }
inline void *Face4(cTSWinCheatConsole *c) { return static_cast<rz::cRZSystemService *>(c); }
inline void *Face5(cTSWinCheatConsole *c)
{
    return static_cast<cRZUnknownMT *>(static_cast<rz::cRZSystemService *>(c));
}

inline void *FacePtr(cTSWinCheatConsole *c, unsigned face)
{
    switch (face) {
    case 0: return Face0(c);
    case 1: return Face1(c);
    case 2: return Face2(c);
    case 3: return Face3(c);
    case 4: return Face4(c);
    default: return Face5(c);
    }
}

// ---- self-contained recording fakes (supports up to 140 slots and 0..5 stack arguments) ----

namespace cfx {

constexpr int kCap = 140;
using Handler = std::function<uint32_t(void *self, const uint32_t *args)>;

struct Obj {
    void **vt;
    std::string label;
    int id;
    std::array<void *, kCap> table{};
    std::array<Handler, kCap> handlers{};
};

inline std::vector<std::string> gLog;
inline const void *gConsoleBase = nullptr;

inline std::string Hex(uint32_t v)
{
    char b[16];
    std::snprintf(b, sizeof(b), "0x%x", v);
    return b;
}

inline std::string PtrTag(const void *p)
{
    if (!p) return "null";
    if (gConsoleBase) {
        const auto diff = reinterpret_cast<uintptr_t>(p) - reinterpret_cast<uintptr_t>(gConsoleBase);
        if (diff < sizeof(cTSWinCheatConsole)) {
            char b[32];
            std::snprintf(b, sizeof(b), "<console+0x%x>", static_cast<unsigned>(diff));
            return b;
        }
    }
    return "<ptr>";
}

inline uint32_t Dispatch(void *self, int slot, const uint32_t *args)
{
    auto *o = static_cast<Obj *>(self);
    if (o->handlers[static_cast<size_t>(slot)]) return o->handlers[static_cast<size_t>(slot)](self, args);
    std::fprintf(stderr, "ts_win_cheat_console: unasked slot %d on %s\n", slot, o->label.c_str());
    std::abort();
}

template <int A, int S> struct Tr;
template <int S> struct Tr<0, S> {
    static uint32_t __fastcall F(void *s, void *) { return Dispatch(s, S, nullptr); }
};
template <int S> struct Tr<1, S> {
    static uint32_t __fastcall F(void *s, void *, uint32_t a)
    {
        uint32_t v[1] = {a};
        return Dispatch(s, S, v);
    }
};
template <int S> struct Tr<2, S> {
    static uint32_t __fastcall F(void *s, void *, uint32_t a, uint32_t b)
    {
        uint32_t v[2] = {a, b};
        return Dispatch(s, S, v);
    }
};
template <int S> struct Tr<3, S> {
    static uint32_t __fastcall F(void *s, void *, uint32_t a, uint32_t b, uint32_t c)
    {
        uint32_t v[3] = {a, b, c};
        return Dispatch(s, S, v);
    }
};
template <int S> struct Tr<4, S> {
    static uint32_t __fastcall F(void *s, void *, uint32_t a, uint32_t b, uint32_t c, uint32_t d)
    {
        uint32_t v[4] = {a, b, c, d};
        return Dispatch(s, S, v);
    }
};
template <int S> struct Tr<5, S> {
    static uint32_t __fastcall F(void *s, void *, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e)
    {
        uint32_t v[5] = {a, b, c, d, e};
        return Dispatch(s, S, v);
    }
};

template <int A, size_t... S> constexpr std::array<void *, sizeof...(S)> Row(std::index_sequence<S...>)
{
    return {reinterpret_cast<void *>(&Tr<A, static_cast<int>(S)>::F)...};
}

inline void *Tramp(int arity, int slot)
{
    static const std::array<std::array<void *, kCap>, 6> rows = {
        Row<0>(std::make_index_sequence<kCap>()), Row<1>(std::make_index_sequence<kCap>()),
        Row<2>(std::make_index_sequence<kCap>()), Row<3>(std::make_index_sequence<kCap>()),
        Row<4>(std::make_index_sequence<kCap>()), Row<5>(std::make_index_sequence<kCap>())};
    return rows[static_cast<size_t>(arity)][static_cast<size_t>(slot)];
}

struct Fake {
    Obj obj;
    explicit Fake(const char *label, int id = 0)
    {
        obj.label = label;
        obj.id = id;
        for (int s = 0; s < kCap; ++s) obj.table[static_cast<size_t>(s)] = Tramp(0, s);
        obj.vt = obj.table.data();
    }
    void On(int slot, int arity, Handler h)
    {
        obj.table[static_cast<size_t>(slot)] = Tramp(arity, slot);
        obj.handlers[static_cast<size_t>(slot)] = std::move(h);
    }
    void *get() { return &obj; }
};

inline void Log(const std::string &line) { gLog.push_back(line); }

} // namespace cfx

inline std::string Utf8(const std::wstring &w)
{
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<size_t>(n - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, s.data(), n, nullptr, nullptr);
    return s;
}

inline bool WriteSandboxFile(const std::wstring &path, const std::string &text)
{
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    bool ok = WriteFile(h, text.data(), static_cast<DWORD>(text.size()), &written, nullptr) && written == text.size();
    CloseHandle(h);
    return ok;
}

inline std::string ReadSandboxFile(const std::wstring &path, bool *exists = nullptr)
{
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        if (exists) *exists = false;
        return {};
    }
    if (exists) *exists = true;
    std::string out;
    char buf[256];
    DWORD got = 0;
    while (ReadFile(h, buf, sizeof(buf), &got, nullptr) && got > 0) out.append(buf, got);
    CloseHandle(h);
    return out;
}

inline void *gFakeComForDirector = nullptr;
inline void *__fastcall FakeDirectorGZCOM(void *, void *) { return gFakeComForDirector; }

inline int32_t __fastcall FakeCritLock(void *, void *)
{
    cfx::Log("lock.Lock()");
    return 1;
}
inline int32_t __fastcall FakeCritUnlock(void *, void *)
{
    cfx::Log("lock.Unlock()");
    return 0;
}

// Restores the COM director singleton cell at 0x10c9390 and guard 0x10c93f4.
class COMDirectorOverride {
public:
    COMDirectorOverride(difftest::Context &ctx, void *fakeCom)
        : mObj(ctx.image.At<uint8_t>(kCOMDirectorObj)), mGuard(ctx.image.At<int32_t>(kCOMDirectorGuard)),
          mSavedGuard(*mGuard)
    {
        std::memcpy(mSavedObj, mObj, sizeof(mSavedObj));
        gFakeComForDirector = fakeCom;
        static void *kDirectorVt[16] = {};
        kDirectorVt[12] = reinterpret_cast<void *>(&FakeDirectorGZCOM);
        void *vt = kDirectorVt;
        std::memcpy(mObj, &vt, 4);
        *mGuard = INT32_MIN;
    }
    ~COMDirectorOverride()
    {
        gFakeComForDirector = nullptr;
        std::memcpy(mObj, mSavedObj, sizeof(mSavedObj));
        *mGuard = mSavedGuard;
    }

private:
    uint8_t *mObj;
    int32_t *mGuard;
    uint8_t mSavedObj[0x40];
    int32_t mSavedGuard;
};

// Helper to construct a console on side 0 (original) or side 1 (ours) in caller storage.
inline cTSWinCheatConsole *BuildConsoleInPlace(difftest::Context &ctx, int side, void *mem)
{
    if (side == 0) {
        auto orig = ctx.Original<cTSWinCheatConsole *(__thiscall *)(void *)>(0xca9bf0);
        return orig(mem);
    }
    return ::new (mem) cTSWinCheatConsole();
}

inline void DestroyConsoleInPlace(difftest::Context &ctx, int side, cTSWinCheatConsole *c)
{
    if (side == 0) {
        auto orig = ctx.Original<void(__thiscall *)(void *)>(0xca9e00);
        orig(c);
    } else {
        c->cTSWinCheatConsole::~cTSWinCheatConsole();
    }
}

inline void AddRefCountedFake(cfx::Fake &f)
{
    f.On(1, 0, [&f](void *, const uint32_t *) {
        cfx::Log(f.obj.label + ".AddRef()");
        return 1u;
    });
    f.On(2, 0, [&f](void *, const uint32_t *) {
        cfx::Log(f.obj.label + ".Release()");
        return 0u;
    });
}

// Summarizes observable console state (all non-vtable, non-pointer fields + string/vector/set contents).
inline std::string SnapshotConsole(const cTSWinCheatConsole *c, const std::map<const void *, std::string> &knownPtrs)
{
    auto tag = [&](const void *p) -> std::string {
        if (!p) return "null";
        auto it = knownPtrs.find(p);
        return it != knownPtrs.end() ? it->second : "<other>";
    };
    char buf[512];
    std::snprintf(buf, sizeof(buf),
                  "init=%d show=%d hide=%d ent=%d lh=%d col=%x win=%s in=%s out=%s exp=%d ci=%d prev=%s "
                  "hcur=%u brows=%d unix=%d hlim=%u outtxt=[%s] hpath=[%s] cmds=%zu comps=",
                  c->mInitialized, c->mShowPending, c->mHidePending, c->mCommandEntered, c->mFontLineHeight,
                  c->mConsoleColor, tag(c->mWindow.Get()).c_str(), tag(c->mInputWindow.Get()).c_str(),
                  tag(c->mOutputWindow.Get()).c_str(), c->mExpanded, c->mCompletionIndex,
                  tag(c->mPreviousFocus.Get()).c_str(), c->mHistoryCursor, c->mBrowsingHistory, c->mUnixHistoryStyle,
                  c->mHistoryLimit, c->mOutputText.mString.c_str(), c->mHistoryPath.mString.c_str(),
                  c->mCommands.size());
    std::string s = buf;
    s += "[";
    for (size_t i = 0; i < c->mCompletions.size(); ++i) {
        if (i) s += ",";
        s += c->mCompletions[i];
    }
    s += "] hist=[";
    for (int32_t i = 0; i < c->mHistory.Count(); ++i) {
        if (i) s += ",";
        s += c->mHistory.mFirst[i].mString;
    }
    s += "]";
    return s;
}

} // namespace cc_test
