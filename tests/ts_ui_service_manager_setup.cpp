// Differential tests for cTSUIServiceManager's 6 UI setup helpers (lane 261219ah), their internal helpers, and
// the 5 service-getter wrappers they call (src/ui/cTSUIServiceManager.h/.size.cpp).
//
// Tests:
//   UIServiceMgr_ServiceGetters      0x18ae10, 0x1cbaf3, 0x20db1f, 0x20dbfd, 0x20e05c
//   UIServiceMgr_LoadControlImage    0x73f91c
//   UIServiceMgr_SetUpFontsAndImages 0x7406c1
//   UIServiceMgr_SetUpMainWindow     0x740c99
//   UIServiceMgr_SetUpToolTipManager 0x7436b1 (real new cTSToolTipManager(); Init stood in via StandIn)
//   UIServiceMgr_LoadCursorFile      0x73fbc4 (plus 0x1c85f3 / 0x1c858d exercised with real temp files)
//   UIServiceMgr_LoadCursors         0x73ffae (GZDirectoryList on AllocatorScope, all 45 cursor names/IDs)
//   UIServiceMgr_SetUpUIControls     0x7408f4 (13 colors, 8 fallback button strings, LoadFontStyles call)
//   UIServiceMgr_FontAliasesAndStyle 0x73faea, 0x73facf, 0x73fbb2, 0x73fafc (real ParseFontStyleDefinition 0xb824b0)
//   UIServiceMgr_LoadFontStyles      0x740422 (GZDirectoryList on AllocatorScope, real FontStyle.ini, vocab push)
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "gz/cGZAny.h"
#include "gz/cGZDBSegmentPackedFile.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cRZCursor.h"
#include "rz/cRZString.h"
#include "ui/cTSToolTipManager.h"
#include "ui/cTSUIServiceManager.h"

#include <Windows.h>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <list>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace uisvcsetup_test {

using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using svcfx::P;
using Mgr = cTSUIServiceManager;
using GZDirList = std::list<GZString, GZServiceAllocator<GZString>>;

enum : unsigned {
    kFramework = 0,
    kWinCtrlMgr,
    kWinMgr,
    kFontSys,
    kWinProcMgr,
    kSettings,
    kViewSvc,
    kFileSys,
    kResMgr,
    kResBuf,
    kBuffer,
    kFont,
    kOldMainWin,
    kNewMainWin,
    kToolTipMgr,
    kCursorMgr,
    kAppCommon,
    kUIScriptSvc,
    kScriptTerp,
    kScriptVocab,
    kGraphicSys,
    kAppObj,
};

constexpr uint32_t kCellFramework = 0x10c9378;
constexpr uint32_t kCellAppCommon = 0x10cc040;
constexpr uint32_t kCellWinCtrlCache = 0x10cc2e0;
constexpr uint32_t kCellFontSysCache = 0x10f51c0;
constexpr uint32_t kCellWinCtrlB = 0x10f51b0;
constexpr uint32_t kCellToolTipMgr = 0x10de488;
constexpr uint32_t kCellFontVocab = 0x10de470;
constexpr uint32_t kIatLoadImageA = 0xd9a4c4;

uint32_t HashText(const char *s)
{
    uint32_t h = 0x811c9dc5u;
    if (!s) return 0;
    for (const unsigned char *p = reinterpret_cast<const unsigned char *>(s); *p; ++p) h = (h ^ *p) * 0x01000193u;
    return h;
}
void LogText(const char *s)
{
    Ev(0x7e570001u);
    Ev(s ? HashText(s) : 0xdeadbeefu);
    Ev(s ? uint32_t(std::strlen(s)) : ~0u);
}
void LogRZString(const cIGZString *s)
{
    if (!s) {
        Ev(0x7e570002u);
        return;
    }
    LogText(s->ToChar());
}

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }
void *__stdcall FakeLoadImageA(void *, const char *path, uint32_t, int32_t, int32_t, uint32_t)
{
    Ev(0x1ad1a000u);
    LogText(path);
    return nullptr;
}

struct World {
    bool fw = true;
    bool ctrlMgr = true;
    bool winMgr = true;
    bool fontSys = true;
    bool procMgr = true;
    bool settings = true;
    bool viewSvc = true;
    bool fileSys = true;
    bool resMgr = true;
    bool hasFont = true;
    bool hasTooltipFont = false;
    bool createProcOk = true;
    bool createProcNullWin = false;
    bool propReturnsValue = true;
    uint8_t propBoolVal = 1;
    bool getResourceOk = true;
    bool getResourceNull = false;
    bool queryBufferOk = true;
    bool queryBufferNull = false;
    bool hasScriptNode = true;
    bool hasVocab = true;
    bool hasFontOption = false;
    bool graphicSys = false;
    std::vector<std::string> dirs;
    std::vector<std::string> dirsPass0;
    bool parseFontOk = true;
};
World gW;

void WriteOutPtr(uint32_t addr, void *value)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(addr)), &value, sizeof(value));
}

uint32_t GetSystemService(Obj *, uint32_t *a)
{
    const uint32_t id = a[0], iid = a[1];
    Obj *answer = nullptr;
    if (id == 0xc2c2eb0f && iid == 0x22c2eb1f) answer = gW.ctrlMgr ? &F(kWinCtrlMgr) : nullptr;
    else if (id == 0xa417445e && iid == 0x5a4) answer = gW.winMgr ? &F(kWinMgr) : nullptr;
    else if (id == 0xfb6372ee && iid == 0x5b637209) answer = gW.viewSvc ? &F(kViewSvc) : nullptr;
    else if (id == 0x0ac1887e && iid == 0x4bb0d269) answer = gW.settings ? &F(kSettings) : nullptr;
    else if (id == 0x20673960 && iid == 0x673960) answer = gW.fontSys ? &F(kFontSys) : nullptr;
    else if (id == 0x17aa3541 && iid == 0x47aa34da) answer = gW.procMgr ? &F(kWinProcMgr) : nullptr;
    else if (id == 0x2073215d && iid == 0xe0203660) answer = gW.fileSys ? &F(kFileSys) : nullptr;
    else if (id == 0x056b906e && iid == 0x656b8efc) answer = gW.resMgr ? &F(kResMgr) : nullptr;
    else if (id == 0x5a356e15 && iid == 0xfa3562fa) answer = &F(kUIScriptSvc);
    else if (id == 0xc416025c && iid == 0x73283c) answer = gW.graphicSys ? &F(kGraphicSys) : nullptr;
    if (!answer) return 0x100;
    ++answer->refs;
    WriteOutPtr(a[2], answer);
    return 0x101;
}

uint32_t ComGetClassObject(Obj *, uint32_t *a)
{
    if (a[0] == 0xba2e7954 && a[1] == 0x1a2bdebb) {
        if (!gW.hasVocab) return 0;
        ++F(kScriptVocab).refs;
        WriteOutPtr(a[2], &F(kScriptVocab));
        return 1;
    }
    return 0;
}

uint32_t CtrlGetFont(Obj *, uint32_t *a)
{
    if (a[0] == 0xa85f1a83) return gW.hasTooltipFont ? P(&F(kFont)) : 0;
    if (a[0] == 0x68963c4c) return gW.hasFont ? P(&F(kFont)) : 0;
    return 0;
}
uint32_t CtrlGetColorRGB(Obj *, uint32_t *a)
{
    *reinterpret_cast<uint8_t *>(uintptr_t(a[1])) = 0xff;
    *reinterpret_cast<uint8_t *>(uintptr_t(a[2])) = 0x11;
    *reinterpret_cast<uint8_t *>(uintptr_t(a[3])) = 0xee;
    return 0;
}
uint32_t CtrlSetString8C(Obj *, uint32_t *a)
{
    Ev(0x8c000001u);
    Ev(a[0]);
    LogRZString(reinterpret_cast<const cIGZString *>(uintptr_t(a[1])));
    return 0;
}
uint32_t CtrlSetStringAC(Obj *, uint32_t *a)
{
    Ev(0xac000001u);
    Ev(a[0]);
    LogRZString(reinterpret_cast<const cIGZString *>(uintptr_t(a[1])));
    return 0;
}
uint32_t FontGetFamily(Obj *, uint32_t *a)
{
    auto *const out = reinterpret_cast<cRZString *>(uintptr_t(a[0]));
    out->mString = "SimSansFamily";
    return 0;
}
uint32_t FontSysAddAlias(Obj *, uint32_t *a)
{
    Ev(0xf0500001u);
    LogRZString(reinterpret_cast<const cIGZString *>(uintptr_t(a[0])));
    LogRZString(reinterpret_cast<const cIGZString *>(uintptr_t(a[1])));
    return 1;
}
uint32_t __fastcall FontSysAddDirFn(Obj *, void *, const cIGZString *dir)
{
    Ev(0xf03c0001u);
    LogRZString(dir);
    return 1;
}
uint32_t __fastcall FontSysFindFontFn(Obj *, void *, const cIGZString *names, uint32_t group, uint32_t size,
                                      uint32_t style, uint32_t sharedRaw)
{
    Ev(0xf0110001u);
    LogRZString(names);
    Ev(group);
    Ev(size);
    Ev(style);
    Ev(sharedRaw & 0xffu);
    if (!gW.parseFontOk) return 0;
    ++F(kFont).refs;
    return P(&F(kFont));
}
uint32_t __fastcall GraphicConvertRGBFn(Obj *, void *, uint32_t rRaw, uint32_t gRaw, uint32_t bRaw)
{
    const uint32_t r = rRaw & 0xffu, g = gRaw & 0xffu, b = bRaw & 0xffu;
    Ev(0x9f000001u);
    Ev(r);
    Ev(g);
    Ev(b);
    return 0xff000000u | (r << 16) | (g << 8) | b;
}
uint32_t ResGetResource(Obj *, uint32_t *a)
{
    const auto *k = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    for (int i = 0; i < 4; ++i) Ev(k[i]);
    if (!gW.getResourceOk) return 0;
    if (!gW.getResourceNull) {
        ++F(kResBuf).refs;
        WriteOutPtr(a[2], &F(kResBuf));
    }
    return 1;
}
uint32_t ResQueryBuffer(Obj *, uint32_t *a)
{
    if (!gW.queryBufferOk) return 0;
    if (!gW.queryBufferNull) {
        ++F(kBuffer).refs;
        WriteOutPtr(a[1], &F(kBuffer));
    }
    return 1;
}
uint32_t BufConvertRGB(Obj *, uint32_t *a)
{
    const uint32_t r = a[0] & 0xff, g = a[1] & 0xff, b = a[2] & 0xff;
    Ev(0x30000001u);
    Ev(r);
    Ev(g);
    Ev(b);
    return (r << 16) | (g << 8) | b;
}
uint32_t ProcCreateDefault(Obj *, uint32_t *a)
{
    if (!gW.createProcOk) return 0;
    if (!gW.createProcNullWin) {
        ++F(kNewMainWin).refs;
        WriteOutPtr(a[2], &F(kNewMainWin));
    }
    return 1;
}
uint32_t SettingsGetProp(Obj *, uint32_t *a)
{
    const auto *k = reinterpret_cast<const GZString *>(uintptr_t(a[0]));
    LogText(k ? k->c_str() : nullptr);
    if (!gW.propReturnsValue) return 0;
    auto *const b = reinterpret_cast<gz::AnyBoolean *>(uintptr_t(a[1]));
    b->mValue = gW.propBoolVal;
    return 1;
}
uint32_t __fastcall AppGetOptionListFn(Obj *, void *, uint32_t id, void *list, uint32_t a, uint32_t defaultsOnlyRaw, int32_t mask)
{
    const uint32_t defaultsOnly = defaultsOnlyRaw & 0xff;
    Ev(0x50500001u);
    Ev(id);
    Ev(a);
    Ev(defaultsOnly);
    Ev(uint32_t(mask));
    auto *const dst = reinterpret_cast<GZDirList *>(list);
    const auto &src = (id == 0xec4f2a83 && defaultsOnly == 0) ? gW.dirsPass0 : gW.dirs;
    for (const std::string &d : src) {
        dst->emplace_back(d.c_str());
    }
    return src.empty() ? 0u : 1u;
}
uint32_t AppHasOption(Obj *, uint32_t *a)
{
    return (a[0] == 0xec4f2a83 && gW.hasFontOption) ? 1u : 0u;
}
uint32_t CursorAdd(Obj *, uint32_t *a)
{
    Ev(0xc0180001u);
    Ev(a[1]);
    auto *const c = reinterpret_cast<const uint8_t *>(uintptr_t(a[0]));
    const auto *const p = c ? reinterpret_cast<const cRZString *>(c + 0x10) : nullptr;
    LogText(p ? p->mString.c_str() : nullptr);
    return 1;
}
uint32_t VocabAddId(Obj *, uint32_t *a)
{
    Ev(0xb00c0001u);
    LogRZString(reinterpret_cast<const cIGZString *>(uintptr_t(a[0])));
    Ev(a[1]);
    return 1;
}
uint32_t ScriptGetNode(Obj *, uint32_t *)
{
    return gW.hasScriptNode ? P(&F(kScriptTerp)) : 0;
}

bool __fastcall FakeToolTipInit(cTSToolTipManager *self, void *, cIGZFont *font, int8_t padX, int8_t padY)
{
    svcfx::AddRange(self, cTSToolTipManager::kSize, 0x56000000u);
    Ev(0x7cdb4e00u);
    Ev(svcfx::Norm(P(font)));
    Ev(uint32_t(uint8_t(padX)));
    Ev(uint32_t(uint8_t(padY)));
    return true;
}
struct TimerGlobalsGuard {
    uint8_t saved[0x14]{};
    TimerGlobalsGuard()
    {
        std::memcpy(saved, GameAddress<void>(cRZCallbackTimer::kLiveSetRva), sizeof(saved));
        ::new (GameAddress<void>(cRZCallbackTimer::kLiveSetRva)) std::set<const cRZCallbackTimer *>();
        GameAddress<cRZCriticalSection>(cRZCallbackTimer::kLiveLockRva)->Construct();
    }
    ~TimerGlobalsGuard()
    {
        GameAddress<cRZCriticalSection>(cRZCallbackTimer::kLiveLockRva)->Destruct();
        std::destroy_at(GameAddress<std::set<const cRZCallbackTimer *>>(cRZCallbackTimer::kLiveSetRva));
        std::memcpy(GameAddress<void>(cRZCallbackTimer::kLiveSetRva), saved, sizeof(saved));
    }
};
void *__cdecl NullNew(size_t) { return nullptr; }

void ResetWorld()
{
    svcfx::ResetAll();
    F(kFramework).Set(5, "ddp", 0, &GetSystemService);
    F(kAppObj).Set(3, "ddp", 0, &ComGetClassObject);
    F(kWinCtrlMgr).Set(5, "d", 0, &CtrlGetFont);
    F(kWinCtrlMgr).Set(6, "dp", 0u);
    F(kWinCtrlMgr).Set(8, "dp", 0u);
    F(kWinCtrlMgr).Set(31, "dppp", 0u, &CtrlGetColorRGB);
    F(kWinCtrlMgr).Set(33, "dddd", 0u);
    F(kWinCtrlMgr).Set(36, "dp", 0u, &CtrlSetString8C);
    F(kWinCtrlMgr).Set(39, "dp", 0u, &CtrlSetStringAC);
    F(kWinMgr).Set(3, 0, P(&F(kOldMainWin)));
    F(kWinMgr).Set(4, "p", 1u);
    F(kWinMgr).Set(33, 0, P(&F(kCursorMgr)));
    F(kFontSys).Set(5, "d", 1u);
    F(kFontSys).Set(7, "d", 0u);
    F(kFontSys).table[11] = reinterpret_cast<void *>(&FontSysFindFontFn);
    F(kFontSys).table[15] = reinterpret_cast<void *>(&FontSysAddDirFn);
    F(kFontSys).Set(20, "pp", 0u, &FontSysAddAlias);
    F(kWinProcMgr).Set(6, "ddp", 0u, &ProcCreateDefault);
    F(kSettings).Set(9, "pp", 0u, &SettingsGetProp);
    F(kResMgr).Set(3, "pdpdd", 0u, &ResGetResource);
    F(kResBuf).Set(4, "dp", 0u, &ResQueryBuffer);
    F(kBuffer).Set(23, "d", 0u);
    F(kBuffer).Set(30, "xxx", 0u, &BufConvertRGB);
    F(kFont).Set(5, "p", 0u, &FontGetFamily);
    F(kFont).Set(14, "dd", 0u);
    F(kGraphicSys).table[34] = reinterpret_cast<void *>(&GraphicConvertRGBFn);
    F(kOldMainWin).Set(5, 0, 1u);
    F(kOldMainWin).Set(84, "d", 0u);
    F(kNewMainWin).Set(79, "d", 0u);
    F(kToolTipMgr).Set(4, "pdd", 1u);
    F(kToolTipMgr).Set(5, 0, 1u);
    F(kCursorMgr).Set(6, "pd", 0u, &CursorAdd);
    F(kCursorMgr).Set(7, "d", 1u);
    // Slot 5's 4th param (defaultsOnly) is read as a byte; original 0x74047a pushes 1 initialized byte in a dword.
    F(kAppCommon).table[5] = reinterpret_cast<void *>(&AppGetOptionListFn);
    F(kAppCommon).Set(6, "d", 0u, &AppHasOption);
    F(kUIScriptSvc).Set(8, 0, 0u, &ScriptGetNode);
    F(kScriptTerp).Set(13, "p", 1u);
    F(kScriptVocab).Set(3, "pd", 0u, &VocabAddId);

    *GameAddress<void *>(kCellFramework) = gW.fw ? &F(kFramework) : nullptr;
    *GameAddress<void *>(kCellAppCommon) = &F(kAppCommon);
    *GameAddress<void *>(kCellWinCtrlCache) = nullptr;
    *GameAddress<void *>(kCellFontSysCache) = nullptr;
    *GameAddress<void *>(kCellWinCtrlB) = &F(kWinCtrlMgr);
    *GameAddress<void *>(kCellToolTipMgr) = nullptr;
    *GameAddress<void *>(kCellFontVocab) = nullptr;
    svcfx::gFrameworkIndex = kAppObj;
}

void CaptureCommon(Blob &b)
{
    b.push_back(svcfx::Norm(*GameAddress<uint32_t>(kCellWinCtrlCache)));
    b.push_back(svcfx::Norm(*GameAddress<uint32_t>(kCellFontSysCache)));
    b.push_back(svcfx::Norm(*GameAddress<uint32_t>(kCellToolTipMgr)));
    b.push_back(svcfx::Norm(*GameAddress<uint32_t>(kCellFontVocab)));
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    svcfx::gEv.clear();
    svcfx::CaptureFakes(b);
}

struct TempDir {
    std::filesystem::path root;
    explicit TempDir(const char *tag)
    {
        std::string s(tag);
        root = difftest::SandboxPath(std::wstring(s.begin(), s.end()));
        std::error_code ec;
        std::filesystem::remove_all(root, ec);
        std::filesystem::create_directories(root, ec);
    }
    ~TempDir()
    {
        std::error_code ec;
        std::filesystem::remove_all(root, ec);
    }
    void Touch(const std::string &rel, const std::string &content = "x")
    {
        std::filesystem::path p = root / rel;
        std::filesystem::create_directories(p.parent_path());
        std::ofstream f(p, std::ios::binary);
        f << content;
    }
};

void SaveAllSetupCells(svcfx::Globals &globals)
{
    globals.SetWord(kCellFramework, 0);
    globals.SetWord(kCellAppCommon, 0);
    globals.SetWord(kCellWinCtrlCache, 0);
    globals.SetWord(kCellFontSysCache, 0);
    globals.SetWord(kCellWinCtrlB, 0);
    globals.SetWord(kCellToolTipMgr, 0);
    globals.SetWord(kCellFontVocab, 0);
}

} // namespace uisvcsetup_test

using namespace uisvcsetup_test;

DIFF_TEST(UIServiceMgr_ServiceGetters, 0x20e05c)
{
    svcfx::Globals globals;
    SaveAllSetupCells(globals);
    svcfx::gFrameworkIndex = kAppObj;

    struct Case {
        bool fw, viewSvc, settings, fontSys, procMgr, ctrlMgr, preCached;
    };
    const Case cases[] = {
        {false, true, true, true, true, true, false},
        {true, false, false, false, false, false, false},
        {true, true, true, true, true, true, false},
        {true, true, true, true, true, true, true},
    };
    for (uint32_t i = 0; i < 4; ++i) {
        gW = World{};
        gW.fw = cases[i].fw;
        gW.viewSvc = cases[i].viewSvc;
        gW.settings = cases[i].settings;
        gW.fontSys = cases[i].fontSys;
        gW.procMgr = cases[i].procMgr;
        gW.ctrlMgr = cases[i].ctrlMgr;
        Blob res[2];
        for (int side = 0; side < 2; ++side) {
            ResetWorld();
            if (cases[i].preCached) *GameAddress<void *>(kCellWinCtrlCache) = &F(kFont);
            auto runAcq = [&](uint32_t rva, ScopedRef *(__fastcall *fn)(ScopedRef *)) {
                ScopedRef ref{reinterpret_cast<void *>(uintptr_t(0xdeadbeef))};
                ScopedRef *ret = side == 0 ? ctx.Original<ScopedRef *(__thiscall *)(ScopedRef *)>(rva)(&ref) : fn(&ref);
                res[side].push_back(ret == &ref ? 1u : 0u);
                res[side].push_back(svcfx::Norm(P(ref.mObject)));
            };
            runAcq(0x18ae10, &AcquireViewService);
            runAcq(0x1cbaf3, &AcquireSettingsService);
            runAcq(0x20db1f, &AcquireFontSysService);
            runAcq(0x20dbfd, &AcquireWinProcMgrService);
            cIGZWinCtrlMgr *c = side == 0 ? ctx.Original<cIGZWinCtrlMgr *(__cdecl *)()>(0x20e05c)() : GetCachedWinCtrlMgr();
            res[side].push_back(svcfx::Norm(P(c)));
            CaptureCommon(res[side]);
        }
        if (!svcfx::Same(ctx, res[0], res[1], "UIServiceMgr_ServiceGetters", i)) return;
    }
}

DIFF_TEST(UIServiceMgr_LoadControlImage, 0x73f91c)
{
    svcfx::Globals globals;
    SaveAllSetupCells(globals);
    svcfx::gFrameworkIndex = kAppObj;
    uint32_t seed = 0;
    for (int resNull = 0; resNull < 2; ++resNull)
        for (int ctrlNull = 0; ctrlNull < 2; ++ctrlNull)
            for (int getOk = 0; getOk < 2; ++getOk)
                for (int qOk = 0; qOk < 2; ++qOk)
                    for (int colorKey = 0; colorKey < 2; ++colorKey) {
                        gW = World{};
                        gW.getResourceOk = getOk != 0;
                        gW.queryBufferOk = qOk != 0;
                        Blob res[2];
                        for (int side = 0; side < 2; ++side) {
                            ResetWorld();
                            auto *rm = resNull ? nullptr : reinterpret_cast<ifaces::cIGZPersistResourceManager *>(&F(kResMgr));
                            auto *cm = ctrlNull ? nullptr : reinterpret_cast<cIGZWinCtrlMgr *>(&F(kWinCtrlMgr));
                            const uint32_t ok = side == 0
                                ? ctx.Original<uint8_t(__cdecl *)(ifaces::cIGZPersistResourceManager *, uint32_t, uint32_t,
                                                                  uint8_t, cIGZWinCtrlMgr *, uint32_t, uint32_t, uint32_t,
                                                                  uint32_t)>(0x73f91c)(rm, 0x499db772, 0x1004,
                                                                                       uint8_t(colorKey), cm, 0xc8963ef6,
                                                                                       0, 0, 0)
                                : uint8_t(Mgr::LoadControlImage(rm, 0x499db772, 0x1004, colorKey != 0, cm, 0xc8963ef6,
                                                                0, 0, 0));
                            res[side].push_back(ok & 0xff);
                            CaptureCommon(res[side]);
                        }
                        if (!svcfx::Same(ctx, res[0], res[1], "UIServiceMgr_LoadControlImage", seed++)) return;
                    }
}

DIFF_TEST(UIServiceMgr_SetUpFontsAndImages, 0x7406c1)
{
    svcfx::Globals globals;
    SaveAllSetupCells(globals);
    svcfx::gFrameworkIndex = kAppObj;
    uint32_t seed = 0;
    for (int ctrlNull = 0; ctrlNull < 2; ++ctrlNull)
        for (int hasFont = 0; hasFont < 2; ++hasFont)
            for (int getOk = 0; getOk < 2; ++getOk) {
                gW = World{};
                gW.hasFont = hasFont != 0;
                gW.getResourceOk = getOk != 0;
                Blob res[2];
                for (int side = 0; side < 2; ++side) {
                    ResetWorld();
                    auto *cm = ctrlNull ? nullptr : reinterpret_cast<cIGZWinCtrlMgr *>(&F(kWinCtrlMgr));
                    const uint32_t ok = side == 0
                        ? ctx.Original<uint8_t(__stdcall *)(cIGZWinCtrlMgr *)>(0x7406c1)(cm)
                        : uint8_t(Mgr::SetUpFontsAndImages(cm));
                    res[side].push_back(ok & 0xff);
                    CaptureCommon(res[side]);
                }
                if (!svcfx::Same(ctx, res[0], res[1], "UIServiceMgr_SetUpFontsAndImages", seed++)) return;
            }
}

DIFF_TEST(UIServiceMgr_SetUpMainWindow, 0x740c99)
{
    svcfx::Globals globals;
    SaveAllSetupCells(globals);
    svcfx::gFrameworkIndex = kAppObj;
    uint32_t seed = 0;
    for (int view = 0; view < 2; ++view)
        for (int win = 0; win < 2; ++win)
            for (int proc = 0; proc < 2; ++proc)
                for (int createOk = 0; createOk < 2; ++createOk) {
                    gW = World{};
                    gW.viewSvc = view != 0;
                    gW.winMgr = win != 0;
                    gW.procMgr = proc != 0;
                    gW.createProcOk = createOk != 0;
                    Blob res[2];
                    for (int side = 0; side < 2; ++side) {
                        ResetWorld();
                        const uint32_t ok = side == 0
                            ? ctx.Original<uint8_t(__cdecl *)()>(0x740c99)()
                            : uint8_t(Mgr::SetUpMainWindow());
                        res[side].push_back(ok & 0xff);
                        CaptureCommon(res[side]);
                    }
                    if (!svcfx::Same(ctx, res[0], res[1], "UIServiceMgr_SetUpMainWindow", seed++)) return;
                }
}

DIFF_TEST(UIServiceMgr_SetUpToolTipManager, 0x7436b1)
{
    svcfx::Globals globals;
    SaveAllSetupCells(globals);
    TimerGlobalsGuard timerGlobals;
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::StandIn tipInit(0x7cdb4e, shape::OurVirtualBody<cTSToolTipManager>(&cTSToolTipManager::Init),
                           shape::CodeOf(&FakeToolTipInit));
    svcfx::gFrameworkIndex = kAppObj;
    uint32_t seed = 0;
    for (int preSet = 0; preSet < 2; ++preSet)
        for (int ctrl = 0; ctrl < 2; ++ctrl)
            for (int tipFont = 0; tipFont < 2; ++tipFont)
                for (int defFont = 0; defFont < 2; ++defFont) {
                    gW = World{};
                    gW.ctrlMgr = ctrl != 0;
                    gW.hasTooltipFont = tipFont != 0;
                    gW.hasFont = defFont != 0;
                    Blob res[2];
                    for (int side = 0; side < 2; ++side) {
                        ResetWorld();
                        svcfx::gRanges.clear();
                        if (preSet) *GameAddress<void *>(kCellToolTipMgr) = &F(kToolTipMgr);
                        if (side == 0) ctx.Original<void(__cdecl *)()>(0x7436b1)();
                        else Mgr::SetUpToolTipManager();
                        CaptureCommon(res[side]);
                        if (!preSet && *GameAddress<void *>(kCellToolTipMgr)) {
                            static_cast<cIGZUnknown *>(*GameAddress<void *>(kCellToolTipMgr))->Release();
                            *GameAddress<void *>(kCellToolTipMgr) = nullptr;
                        }
                        svcfx::gRanges.clear();
                    }
                    if (!svcfx::Same(ctx, res[0], res[1], "UIServiceMgr_SetUpToolTipManager", seed++)) return;
                }
}

DIFF_TEST(UIServiceMgr_LoadCursorFile, 0x73fbc4)
{
    svcfx::Globals globals;
    SaveAllSetupCells(globals);
    globals.SetWord(kIatLoadImageA, uint32_t(uintptr_t(&FakeLoadImageA)));
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    svcfx::gFrameworkIndex = kAppObj;

    TempDir tmp("ts2_ui_cursor_file_test");
    tmp.Touch("alpha_8.ani");
    tmp.Touch("beta_8.cur");
    tmp.Touch("gamma.cur");
    tmp.Touch("delta_1.cur");
    const std::string dirStr = tmp.root.string() + "\\";

    struct Case {
        const char *name;
        const char *suffix;
        uint32_t id;
    };
    const Case cases[] = {
        {"alpha", "_8", 1},
        {"beta", "_8", 2},
        {"gamma", "_8", 3},
        {"delta", "_1", 4},
        {"missing", "_8", 5},
        {"gamma", nullptr, 6},
        {"missing", nullptr, 7},
        {"", nullptr, 8}, // empty stem + ".cur": mName empty, exercises IsAbsoluteFile()==false -> DirectoryExists
    };
    for (uint32_t i = 0; i < 8; ++i) {
        gW = World{};
        gW.fw = false; // cRZCursor skips graphic system lookup
        Blob res[2];
        for (int side = 0; side < 2; ++side) {
            ResetWorld();
            cRZString dir;
            dir.mString = dirStr;
            if (side == 0) {
                ctx.Original<void(__cdecl *)(cRZCursorManager *, uint32_t, const cRZString *, const char *, const char *)>(
                    0x73fbc4)(reinterpret_cast<cRZCursorManager *>(&F(kCursorMgr)), cases[i].id, &dir, cases[i].name,
                              cases[i].suffix);
            } else {
                Mgr::LoadCursorFile(reinterpret_cast<cRZCursorManager *>(&F(kCursorMgr)), cases[i].id, dir, cases[i].name,
                                    cases[i].suffix);
            }
            CaptureCommon(res[side]);
        }
        if (!svcfx::Same(ctx, res[0], res[1], "UIServiceMgr_LoadCursorFile", i)) return;
    }
}

DIFF_TEST(UIServiceMgr_LoadCursors, 0x73ffae)
{
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    SaveAllSetupCells(globals);
    globals.SetWord(kIatLoadImageA, uint32_t(uintptr_t(&FakeLoadImageA)));
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    svcfx::gFrameworkIndex = kAppObj;

    TempDir tmp("ts2_ui_cursors_long_dir_name_test");
    tmp.Touch("d1/arrow_8.ani");
    tmp.Touch("d1/arrow_1.cur");
    tmp.Touch("d1/Sledgehammer.cur");
    tmp.Touch("d2/roof_cursor_8.cur");
    tmp.Touch("d2/Cursor_EvictStudents_1.ani");
    const std::string dir1 = (tmp.root / "d1").string() + "\\";
    const std::string dir2 = (tmp.root / "d2").string() + "\\";

    for (uint32_t i = 0; i < 4; ++i) {
        gW = World{};
        gW.propReturnsValue = (i != 2);
        gW.propBoolVal = (i == 1) ? 0 : 1;
        gW.dirs = (i == 3) ? std::vector<std::string>{} : std::vector<std::string>{dir1, dir2};
        Blob res[2];
        for (int side = 0; side < 2; ++side) {
            ResetWorld();
            if (side == 0) ctx.Original<void(__cdecl *)()>(0x73ffae)();
            else Mgr::LoadCursors();
            CaptureCommon(res[side]);
        }
        if (!svcfx::Same(ctx, res[0], res[1], "UIServiceMgr_LoadCursors", i)) return;
    }
}

DIFF_TEST(UIServiceMgr_SetUpUIControls, 0x7408f4)
{
    svcfx::Globals globals;
    SaveAllSetupCells(globals);
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    svcfx::gFrameworkIndex = kAppObj;

    gW = World{};
    gW.fontSys = false; // LoadFontStyles returns early without touching disk
    Blob res[2];
    for (int side = 0; side < 2; ++side) {
        ResetWorld();
        alignas(Mgr) uint8_t storage[Mgr::kSize]{};
        auto *const mgr = reinterpret_cast<Mgr *>(storage);
        if (side == 0) ctx.Original<void(__thiscall *)(Mgr *)>(0x7408f4)(mgr);
        else mgr->SetUpUIControls();
        CaptureCommon(res[side]);
    }
    svcfx::Same(ctx, res[0], res[1], "UIServiceMgr_SetUpUIControls", 0);
}

DIFF_TEST(UIServiceMgr_FontAliasesAndStyle, 0x73fafc)
{
    svcfx::Globals globals;
    SaveAllSetupCells(globals);
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    svcfx::gFrameworkIndex = kAppObj;

    uint32_t seed = 0;
    for (int fontSys = 0; fontSys < 2; ++fontSys) {
        gW = World{};
        gW.fontSys = fontSys != 0;
        Blob res[2];
        for (int side = 0; side < 2; ++side) {
            ResetWorld();
            cRZString key, val;
            key.mString = "AliasKey";
            val.mString = "AliasVal";
            if (side == 0) ctx.Original<void(__cdecl *)(const cIGZString *, const cIGZString *, void *)>(0x73faea)(key.AsInterface(), val.AsInterface(), nullptr);
            else Mgr::FontAliasCallback(key.AsInterface(), val.AsInterface(), nullptr);
            CaptureCommon(res[side]);
        }
        if (!svcfx::Same(ctx, res[0], res[1], "UIServiceMgr_FontAlias", seed++)) return;
    }

    for (int parseOk = 0; parseOk < 2; ++parseOk)
        for (int ctrlB = 0; ctrlB < 2; ++ctrlB)
            for (int vocab = 0; vocab < 2; ++vocab) {
                gW = World{};
                gW.parseFontOk = parseOk != 0;
                gW.graphicSys = true;
                Blob res[2];
                for (int side = 0; side < 2; ++side) {
                    ResetWorld();
                    *GameAddress<void *>(kCellWinCtrlB) = ctrlB ? &F(kWinCtrlMgr) : nullptr;
                    *GameAddress<void *>(kCellFontVocab) = vocab ? &F(kScriptVocab) : nullptr;
                    cRZString key, val;
                    key.mString = "StyleTitle";
                    val.mString = "SimSans,12,regular,0x1234";
                    if (side == 0) ctx.Original<void(__cdecl *)(const cIGZString *, const cIGZString *, void *)>(0x73fbb2)(key.AsInterface(), val.AsInterface(), nullptr);
                    else Mgr::FontStyleCallback(key.AsInterface(), val.AsInterface(), nullptr);
                    CaptureCommon(res[side]);
                }
                if (!svcfx::Same(ctx, res[0], res[1], "UIServiceMgr_FontStyle", seed++)) return;
            }
}

DIFF_TEST(UIServiceMgr_LoadFontStyles, 0x740422)
{
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    SaveAllSetupCells(globals);
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    svcfx::gFrameworkIndex = kAppObj;

    TempDir tmp("ts2_ui_font_styles_long_dir_test");
    tmp.Touch("FontStyle.ini",
              "[Font Aliases]\n"
              "AliasA = TargetFontA\n"
              "[Font Styles]\n"
              "StyleOne = TestFont,10,normal,1\n");
    const std::string dirWithIni = tmp.root.string() + "\\";
    const std::string dirNoIni = (tmp.root / "missing_sub_dir_long_name").string() + "\\";

    struct Case {
        bool fontSys, hasOpt, scriptNode, vocab;
    };
    const Case cases[] = {
        {false, false, false, false},
        {true, false, false, false},
        {true, true, true, false},
        {true, true, true, true},
    };
    for (uint32_t i = 0; i < 4; ++i) {
        gW = World{};
        gW.fontSys = cases[i].fontSys;
        gW.hasFontOption = cases[i].hasOpt;
        gW.hasScriptNode = cases[i].scriptNode;
        gW.hasVocab = cases[i].vocab;
        gW.graphicSys = true;
        gW.dirs = {dirNoIni, dirWithIni};
        gW.dirsPass0 = {dirWithIni};
        Blob res[2];
        for (int side = 0; side < 2; ++side) {
            ResetWorld();
            alignas(Mgr) uint8_t storage[Mgr::kSize]{};
            auto *const mgr = reinterpret_cast<Mgr *>(storage);
            if (side == 0) ctx.Original<void(__thiscall *)(Mgr *)>(0x740422)(mgr);
            else mgr->LoadFontStyles();
            CaptureCommon(res[side]);
        }
        if (!svcfx::Same(ctx, res[0], res[1], "UIServiceMgr_LoadFontStyles", i)) return;
    }
}
