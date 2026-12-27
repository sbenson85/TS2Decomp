// Differential tests for cTSWinAnimationRecorder (lane 261129a; src/ui/cTSWinAnimationRecorder.*):
// all 28 functions (26 hooked bodies + 2 compiler-emitted QueryInterface adjustor thunks 0x7762e3, 0x7762ee),
// verified in standalone shape with compiler-emitted vtables on our side, a slots test across all three faces
// (+0, +0xf8, +0xfc), an adapters test with arity-matched trap vtables, and boundary / allocation-balance checks.
//
// Narrowings (docs/verification.md):
// - cGZWin's constructor (0x92ff2a), destructor (0x930094), Activate (0x9317d9) and Teardown (0x9330c1), plus
//   already-verified external helpers (LoadUIScript, cTSString::Construct, GetAppOptionText, MessageIdSet,
//   MessageIdSet, cRZFileName::{Construct,Assemble,Destruct}, cRZStopwatch::{Start,Elapsed,ReadTsc,
//   ReadPerformanceCounter}, cRZStopwatch::Stop) are stood in identically on both sides via shape::StandIn /
//   CodePatch so both sides run one deterministic environment without unrelated subsystems.
// - Destructor eax and freed-block contents are not compared (notes/decisions.md 2026-11-22).
// - In StartRecording, the original passes &fileName.mFull (cRZString *) to cIAnimationRecorder::Start and
//   0xa07764a1 to cIGZSndEaRenderer::SetAudioTap (ours passes &cTSWinAnimationRecorder::AudioCallback); the fake
//   normalizes both callback addresses to "AudioCallback".
// - Unwritten member padding (+0x188, +0x21b, +0x230 before StartRecording, +0x234) starts from identical random
//   fill on both sides so unintended writes are caught while leaving unwritten bytes equal.
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "shape.h"
#include "vt_pairs.h"

#include "app/AppInit.h"
#include "app/AppServices2.h"
#include "game/game.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZAny.h"
#include "gz/cGZEventReflector.h"
#include "gz/cGZWin.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZMessageTarget2.h"
#include "ifaces/cIGZMessage2Standard.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cIGZPropertySetString.h"
#include "ifaces/cIGZScriptableControlSet.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersB.h"
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZFileName.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"
#include "sg/cAnimationRecorder.h"
#include "ts/cTSString.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSWinAnimationRecorder.h"
#include "ui/cTSWinProcLotInfoDialog.h"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <set>
#include <string>
#include <vector>

// cGZWin's constructor and destructor on our side (the derived windows call them directly), named for the
// linker so the stand-ins below replace them on both sides.
#pragma comment(linker, "/alternatename:_GZWINFX_Ctor=??0cGZWin@@QAE@XZ")
#pragma comment(linker, "/alternatename:_GZWINFX_Dtor=??1cGZWin@@UAE@XZ")
extern "C" const uint8_t GZWINFX_Ctor, GZWINFX_Dtor;


namespace {

constexpr uint32_t kGameVT0 = 0xdfbb28;
constexpr uint32_t kGameVT248 = 0xdfbde4;
constexpr uint32_t kGameVT252 = 0xdfbdf8;
constexpr uint32_t kFaceOff[3] = {0x000, 0x0f8, 0x0fc};

constexpr uint32_t kRvaCtor = 0x775645;
constexpr uint32_t kRvaDtor = 0x77589b;
constexpr uint32_t kRvaDelDtor = 0x7759bc;
constexpr uint32_t kRvaCloseWindow = 0x7759de;
constexpr uint32_t kRvaDoMessage = 0x775a3c;
constexpr uint32_t kRvaShowError = 0x775bf5;
constexpr uint32_t kRvaSanitize = 0x775d72;
constexpr uint32_t kRvaOnCommand = 0x775e4a;
constexpr uint32_t kRvaOnMouseDown = 0x775f38;
constexpr uint32_t kRvaOnMouseMove = 0x775f5e;
constexpr uint32_t kRvaOnMouseUp = 0x775fa7;
constexpr uint32_t kRvaOnTick = 0x775fc0;
constexpr uint32_t kRvaGetLastMovie = 0x776028;
constexpr uint32_t kRvaHide = 0x77602f;
constexpr uint32_t kRvaActivate = 0x776042;
constexpr uint32_t kRvaPauseRec = 0x776277;
constexpr uint32_t kRvaQI = 0x7762b5;
constexpr uint32_t kRvaQI248 = 0x7762e3;
constexpr uint32_t kRvaQI252 = 0x7762ee;
constexpr uint32_t kRvaCaptureAndUpdate = 0x7762f9;
constexpr uint32_t kRvaResumeRec = 0x776343;
constexpr uint32_t kRvaShow = 0x776378;
constexpr uint32_t kRvaTeardown = 0x7763a2;
constexpr uint32_t kRvaAudioCallback = 0x7764a1;
constexpr uint32_t kRvaStartRec = 0x7764b9;
constexpr uint32_t kRvaStopRec = 0x77674b;
constexpr uint32_t kRvaUpdateReadout = 0x776996;
constexpr uint32_t kRvaRelayout = 0x776a81;

// ---- log and pointer naming ----
std::vector<std::string> *gLog = nullptr;
void *gSelf = nullptr;
const void *gAudioCbOrig = nullptr;
bool gOursSide = false;

void Log(const char *fmt, ...)
{
    if (!gLog) return;
    difftest::NotCounted nc;
    char buf[1024];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    gLog->emplace_back(buf);
}

struct NamedPtr {
    const void *ptr;
    const char *name;
};
NamedPtr gNames[64];
int gNameCount = 0;

void ClearNames() { gNameCount = 0; }
void Name(const void *p, const char *n)
{
    if (gNameCount < 64) gNames[gNameCount++] = {p, n};
}

std::string DescribePtr(const void *p)
{
    if (!p) return "null";
    if (gSelf) {
        const auto base = reinterpret_cast<uintptr_t>(gSelf);
        const auto addr = reinterpret_cast<uintptr_t>(p);
        if (addr >= base && addr < base + cTSWinAnimationRecorder::kSize) {
            char b[32];
            std::snprintf(b, sizeof(b), "self+0x%x", static_cast<unsigned>(addr - base));
            return b;
        }
    }
    if (p == gAudioCbOrig || p == reinterpret_cast<const void *>(&cTSWinAnimationRecorder::AudioCallback)) {
        return "AudioCallback";
    }
    for (int i = 0; i < gNameCount; ++i) {
        if (gNames[i].ptr == p) return gNames[i].name;
    }
    char b[32];
    std::snprintf(b, sizeof(b), "ptr");
    return b;
}

bool DiffLogs(difftest::Context &ctx, const char *what, uint32_t seed, const std::vector<std::string> &a,
              const std::vector<std::string> &b)
{
    const size_t n = a.size() < b.size() ? a.size() : b.size();
    for (size_t i = 0; i < n; ++i) {
        if (a[i] != b[i]) {
            ctx.Fail("%s seed %u log[%u]: orig='%s' ours='%s'", what, seed, static_cast<unsigned>(i), a[i].c_str(),
                     b[i].c_str());
            return true;
        }
    }
    if (a.size() != b.size()) {
        ctx.Fail("%s seed %u log len orig=%u ours=%u (next='%s')", what, seed, static_cast<unsigned>(a.size()),
                 static_cast<unsigned>(b.size()),
                 a.size() > n ? a[n].c_str() : b[n].c_str());
        return true;
    }
    return false;
}

// ---- vtable helpers for calling slots on either side ----
template <class R, class... A> R CallSlot(void *face, unsigned slot, A... args)
{
    using Fn = R(__thiscall *)(void *, A...);
    auto *const vt = *reinterpret_cast<void *const *const *>(face);
    return reinterpret_cast<Fn>(vt[slot])(face, args...);
}

// ---- Fake objects ----

struct FakeWin : public cGZWin {
    const char *tag = "win";
    int32_t area[4] = {0, 0, 800, 600};
    rz::cRZStringMember caption;
    void *childReadout = nullptr;
    void *childPauseBtn = nullptr;
    bool findReadout = true;
    bool findPauseBtn = true;
    uint32_t refs = 0;

    // Provide a lightweight constructor bypassing cGZWin's 0x92ff2a by constructing via our stand-in.
    FakeWin() = default;

    bool QueryInterface(uint32_t riid, void **ppv) override
    {
        Log("%s.QI(%08x)", tag, riid);
        *ppv = this;
        ++refs;
        return true;
    }
    uint32_t AddRef() override
    {
        ++refs;
        Log("%s.AddRef->%u", tag, refs);
        return refs;
    }
    uint32_t Release() override
    {
        if (refs > 0) --refs;
        Log("%s.Release->%u", tag, refs);
        return refs;
    }
    bool BringToFront() override
    {
        Log("%s.BringToFront", tag);
        return 1;
    }
    bool GetChildInterfaceRecursive(uint32_t id, uint32_t iid, void **out) override
    {
        Log("%s.GetChildIface(%08x,%08x)", tag, id, iid);
        if (id == cTSWinAnimationRecorder::kControlReadout && findReadout && childReadout) {
            *out = childReadout;
            static_cast<cIGZUnknown *>(childReadout)->AddRef();
            return 1;
        }
        if (id == cTSWinAnimationRecorder::kControlPauseBtn && findPauseBtn && childPauseBtn) {
            *out = childPauseBtn;
            static_cast<cIGZUnknown *>(childPauseBtn)->AddRef();
            return 1;
        }
        return 0;
    }
    int32_t *GetAreaPtr() override
    {
        Log("%s.GetAreaPtr", tag);
        return area;
    }
    void SetArea(int32_t l, int32_t t, int32_t r, int32_t b) override
    {
        Log("%s.SetArea(%d,%d,%d,%d)", tag, l, t, r, b);
        area[0] = l;
        area[1] = t;
        area[2] = r;
        area[3] = b;
    }
    uint32_t SetFlag(uint32_t mask, uint32_t value) override
    {
        Log("%s.SetFlag(%08x,%u)", tag, mask, value & 0xffu);
        return 0;
    }
    void SetVisible(uint32_t v) override { Log("%s.SetVisible(%u)", tag, v & 0xffu); }
    void Hide() override { Log("%s.Hide", tag); }
    cIGZString *GetCaption() override
    {
        Log("%s.GetCaption", tag);
        return caption.value.AsInterface();
    }
    bool SetCaption(const cIGZString *text) override
    {
        const auto *s = static_cast<const cRZString *>(text);
        if (!s) {
            Log("%s.SetCaption('<null>')", tag);
            return 1;
        }
        // The readout's ORIGINAL-BUG (src/ui/cTSWinAnimationRecorder.size.cpp, UpdateReadout): "%s" reads the prefix
        // string's table as text, so a caption that starts with our cRZString table's bytes is logged with the game's
        // table's bytes instead (a vtable pair, tests/vt_pairs.h).
        std::string caption = s->mString;
        const char *ours = reinterpret_cast<const char *>(vtpair::OurTable(cRZString::kVTable));
        const char *game = reinterpret_cast<const char *>(GameAddress<void>(cRZString::kVTable));
        // Only normalize on our side: when OurTable's first byte is 0x00 (256-byte aligned slot 0),
        // strlen(ours) == 0 and an unconditional compare(0, 0, ...) would prepend a duplicate game prefix on orig.
        if (gOursSide && caption.compare(0, std::strlen(ours), ours) == 0)
            caption.replace(0, std::strlen(ours), game);
        Log("%s.SetCaption('%s')", tag, caption.c_str());
        return 1;
    }
};

struct FakeWinMgr : public ifaces::cIGZWinMgr {
    void *mainWin = nullptr;
    void *captureWin = nullptr;
    bool setCaptureResult = true;
    uint32_t refs = 0;

    void vf0_cIGZWinMgr() override {}
    void vf1_cIGZWinMgr() override
    {
        ++refs;
        Log("winMgr.AddRef");
    }
    void vf2_cIGZWinMgr() override
    {
        if (refs > 0) --refs;
        Log("winMgr.Release");
    }
    void *GetMainWindow() override
    {
        Log("winMgr.GetMainWindow");
        return mainWin;
    }
    bool SetMainWindow(void *) override { return false; }
    bool QueryMainWindow(uint32_t, void *) override { return false; }
    void UpdateMainWindow() override {}
    bool SendInputEvent(uint32_t, uint32_t, uint32_t) override { return false; }
    bool SendMouseInput(uint32_t, int32_t, int32_t, uint32_t) override { return false; }
    bool SendInputEvent2(uint32_t, uint32_t, uint32_t) override { return false; }
    bool SendWinMessage(void *, uint32_t, uint32_t, uint32_t, uint32_t) override { return false; }
    bool SendWinMessageStruct(void *, void *) override { return false; }
    void PostWinMessage(void *, uint32_t, uint32_t, uint32_t, uint32_t) override {}
    void PostWinMessageStruct(void *, void *) override {}
    void DispatchPostedMessages() override {}
    bool DispatchMouseEvent(void *) override { return false; }
    bool DispatchKeyEvent(void *) override { return false; }
    uint32_t GetCanvasState() override { return 0; }
    bool RegisterWindow(void *) override { return false; }
    bool UnregisterWindow(void *) override { return false; }
    void OnWindowRemoved(void *) override {}
    bool DestroyWindow(void *w) override
    {
        Log("winMgr.DestroyWindow(%s)", DescribePtr(w).c_str());
        return true;
    }
    bool IsWindowRegistered(void *) override { return false; }
    void *WindowAtPoint(int32_t x, int32_t y) override
    {
        Log("winMgr.WindowAtPoint(%d,%d)", x, y);
        return nullptr;
    }
    bool SetMouseOverWindow(void *) override { return false; }
    void *GetMouseOverWindow() override { return nullptr; }
    void *GetCanvas() override { return nullptr; }
    void AddTimerWindow(void *) override {}
    void RemoveTimerWindow(void *) override {}
    void *GetCapture() override
    {
        Log("winMgr.GetCapture");
        return captureWin;
    }
    bool SetCapture(void *w) override
    {
        Log("winMgr.SetCapture(%s)->%u", DescribePtr(w).c_str(), setCaptureResult ? 1u : 0u);
        if (setCaptureResult) captureWin = w;
        return setCaptureResult;
    }
    bool ReleaseCapture(void *w) override
    {
        Log("winMgr.ReleaseCapture(%s)", DescribePtr(w).c_str());
        captureWin = nullptr;
        return true;
    }
    uint32_t ShowCursor(uint32_t) override { return 0; }
    void *GetCursorManager() override { return nullptr; }
    void GetCursorPos(int32_t *, int32_t *) override {}
    void GetCursorPosIn(void *, int32_t *, int32_t *) override {}
    void SetCursorPos(int32_t, int32_t) override {}
    void *GetFocus() override { return nullptr; }
    void *SetFocus(void *) override { return nullptr; }
    void *GetKeyboard() override { return nullptr; }
    void AddMessageHook(void *) override {}
    void RemoveMessageHook(void *) override {}
    uint32_t DoModal(void *) override { return 0; }
    bool IsModal() override { return false; }
    uint32_t GetModalDepth() override { return 0; }
    uint32_t DoMessageBox(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) override { return 0; }
    bool Unused46(uint32_t, uint32_t, uint32_t) override { return false; }
    bool Unused47(uint32_t, uint32_t, uint32_t) override { return false; }
    float GetUIScale(int32_t *) override { return 1.0f; }
    void ScaleDown(int32_t *, int32_t *) override {}
    void ScaleUp(int32_t *, int32_t *) override {}
    void ScaleRectDown(int32_t *) override {}
    void ScaleRectUp(int32_t *) override {}
    void SetDesignHeight(float) override {}
    void ApplyUIScale() override {}
    void ReloadUIScale() override {}
    bool Unused56() override { return false; }
    void Unused57(uint32_t) override {}
    bool Unused58() override { return false; }
    void Unused59(uint32_t) override {}
    bool Unused60() override { return false; }
    void Unused61(uint32_t) override {}
    void Unused62() override {}
    bool PostModalResult(void *, uint32_t) override { return false; }
    void UpdateAllWindows() override {}
    bool DestroyWindowNow(void *) override { return false; }
    bool FlushDeferredDestroys() override { return false; }
    bool IsDestroyDeferred(void *) override { return false; }
    int32_t BeginDeferDestroy() override { return 0; }
    int32_t EndDeferDestroy() override { return 0; }
    void SendTimerMessages() override {}
    bool CallMessageHooks(void *) override { return false; }
    void SetModalResult(uint32_t, uint32_t) override {}
    uint32_t RunModalLoop(void *, void *, uint32_t, uint32_t) override { return 0; }
};

struct FakeScript : public ifaces::cIGZScriptableControlSet {
    uint32_t refs = 0;
    void *rootWin = nullptr;
    void *byId[16] = {};
    uint32_t ids[16] = {};
    int count = 0;

    void ClearMap() { count = 0; }
    void Bind(uint32_t id, void *w)
    {
        if (count < 16) {
            ids[count] = id;
            byId[count] = w;
            ++count;
        }
    }

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        ++refs;
        Log("script.AddRef->%u", refs);
        return refs;
    }
    uint32_t Release() override
    {
        if (refs > 0) --refs;
        Log("script.Release->%u", refs);
        return refs;
    }
    void vf3_cIGZScriptableControlSet() override {}
    bool Add(void *) override { return false; }
    void *FindById(uint32_t) override { return nullptr; }
    void vf6_cIGZScriptableControlSet() override {}
    void *FindWindowById(uint32_t id) override
    {
        void *res = nullptr;
        for (int i = 0; i < count; ++i)
            if (ids[i] == id) res = byId[i];
        Log("script.FindWindowById(%08x)->%s", id, DescribePtr(res).c_str());
        return res;
    }
    void *GetWindowAt(uint32_t index) override
    {
        Log("script.GetWindowAt(%u)", index);
        return index == 0 ? rootWin : nullptr;
    }
    void SetOwnsWindows(bool) override {}
    void vf10_cIGZScriptableControlSet() override {}
    bool BindAll(uint32_t, uint32_t) override { return false; }
};

struct FakeRecorder : public nTSSG::cIAnimationRecorder {
    const char *tag = "rec";
    uint32_t refs = 0;
    bool startResult = true;
    bool captureResult = true;
    uint32_t frameIndex = 0;
    uint32_t framesWritten = 0;
    uint32_t fps = 10;
    uint32_t status = 0;
    rz::cRZStringMember fileName;

    bool QueryInterface(uint32_t riid, void **) override
    {
        Log("%s.QI(%08x)", tag, riid);
        return false;
    }
    uint32_t AddRef() override
    {
        ++refs;
        Log("%s.AddRef->%u", tag, refs);
        return refs;
    }
    uint32_t Release() override
    {
        if (refs > 0) --refs;
        Log("%s.Release->%u", tag, refs);
        return refs;
    }
    bool Start(const int32_t *rect, int32_t mode, const cRZString *s) override
    {
        Log("%s.Start([%d,%d,%d,%d],%d,'%s')->%u", tag, rect[0], rect[1], rect[2], rect[3], mode,
            s ? s->mString.c_str() : "<null>", startResult ? 1u : 0u);
        return startResult;
    }
    void Stop() override { Log("%s.Stop", tag); }
    bool CaptureFrame() override
    {
        Log("%s.CaptureFrame->%u", tag, captureResult ? 1u : 0u);
        return captureResult;
    }
    void AddAudio(uint32_t count, uint8_t *samples) override
    {
        Log("%s.AddAudio(%u,%s)", tag, count, DescribePtr(samples).c_str());
    }
    bool Pause() override
    {
        Log("%s.Pause", tag);
        return true;
    }
    bool Resume() override
    {
        Log("%s.Resume", tag);
        return true;
    }
    uint32_t FrameIndex() override
    {
        Log("%s.FrameIndex->%u", tag, frameIndex);
        return frameIndex;
    }
    uint32_t FramesWritten() override
    {
        Log("%s.FramesWritten->%u", tag, framesWritten);
        return framesWritten;
    }
    uint32_t FramesPerSecond() override
    {
        Log("%s.FPS->%u", tag, fps);
        return fps;
    }
    const cIGZString *FileName() override
    {
        Log("%s.FileName('%s')", tag, fileName.value.mString.c_str());
        return fileName.value.AsInterface();
    }
    uint32_t Status() override
    {
        Log("%s.Status->%u", tag, status);
        return status;
    }
};

struct FakeEventReflector : public nGZEvent::cIGZEventReflector {
    const char *tag = "refl";
    uint32_t refs = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        ++refs;
        Log("%s.AddRef->%u", tag, refs);
        return refs;
    }
    uint32_t Release() override
    {
        if (refs > 0) --refs;
        Log("%s.Release->%u", tag, refs);
        return refs;
    }
    void ReflectRegistered() override { Log("%s.ReflectRegistered", tag); }
    void Reset() override { Log("%s.Reset", tag); }
    void *SetTarget(cIGZMessageTarget2 *t) override
    {
        Log("%s.SetTarget(%s)", tag, DescribePtr(t).c_str());
        return t;
    }
    void Reflect(nGZEvent::cIAbstractBehavior *src, uint32_t ev) override
    {
        Log("%s.Reflect(%s,%08x)", tag, DescribePtr(src).c_str(), ev);
    }
};

struct FakeFontSys : public winrec_detail::cIGZFontSysRecorder {
    uint32_t refs = 0;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++refs; }
    uint32_t Release() override
    {
        if (refs > 0) --refs;
        Log("fontSys.Release->%u", refs);
        return refs;
    }
    void *CreateFont(const cRZString *name, uint32_t a, uint32_t b, uint32_t c, uint32_t d) override
    {
        Log("fontSys.CreateFont('%s',%u,%u,%u,%u)", name ? name->mString.c_str() : "<null>", a, b, c, d);
        return nullptr;
    }
};

struct FakeSndEa : public winrec_detail::cIGZSndEaRendererRecorder {
    uint32_t refs = 0;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++refs; }
    uint32_t Release() override
    {
        if (refs > 0) --refs;
        Log("sndEa.Release->%u", refs);
        return refs;
    }
    bool SetAudioTap(AudioTapFn cb) override
    {
        Log("sndEa.SetAudioTap(%s)", DescribePtr(reinterpret_cast<const void *>(cb)).c_str());
        return true;
    }
    bool ClearAudioTap() override
    {
        Log("sndEa.ClearAudioTap");
        return true;
    }
};

struct FakeLotInfoDialog : public cITSWinProcLotInfoDialog {
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool Create(cIGZScriptableControlSet **) override { return false; }
    uint32_t Show(uint32_t, uint32_t, uint32_t) override { return 0; }
    bool Refresh() override { return false; }
    ifaces::cIGZWin *GetWindow() override { return nullptr; }
    bool Close() override
    {
        Log("lotDlg.Close");
        return true;
    }
};

struct FakeDialogMgr : public cITSUIDialogManager {
    cITSWinProcLotInfoDialog *lotDlg = nullptr;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    void UnidentifiedDialogManager3() override {}
    void ShowGraphicsOptions() override {}
    uint32_t ShowBulldozeDialog(const cIGZString *) override { return 0; }
    void ShowUITool() override {}
    uint32_t ShowIntroDialog(bool) override { return kIntroDone; }
    void AskForName(const cIGZString *, cIGZString *) override {}
    void AskForText(const cIGZString *, cIGZString *, uint32_t, TextValidator) override {}
    bool CreateObjectDialog(uint32_t, uint32_t, void **) override { return false; }
    cITSWinProcPlaceLotDialog *GetPlaceLotDialog() override { return nullptr; }
    cITSWinProcNameLotDialog *GetNameLotDialog() override { return nullptr; }
    cITSWinProcLotInfoDialog *GetLotInfoDialog() override
    {
        Log("dlgMgr.GetLotInfoDialog->%s", DescribePtr(lotDlg).c_str());
        return lotDlg;
    }
    cITSWinProcObjectDesignDialog *GetObjectDesignDialog() override { return nullptr; }
    cITSWinProcCollectionDialog *GetCollectionDialog(bool) override { return nullptr; }
    cITSWinProcProductSortDialog *GetProductSortDialog() override { return nullptr; }
    cITSWinProcCollectionsSortDialog *GetCollectionsSortDialog() override { return nullptr; }
    cITSWinProcSelectCollectionDialog *GetSelectCollectionDialog() override { return nullptr; }
    cITSWinProcModalProgressDialog *CreateRequestProgressDialog(uint32_t) override { return nullptr; }
    cITSWinProcModalProgressDialog *CreateResetProgressDialog() override { return nullptr; }
    cITSWinProcNeighborhoodCreateNeighborhood *GetCreateNeighborhoodDialog() override { return nullptr; }
    cITSWinProcSendSimsToCollege *CreateSendSimsToCollege() override { return nullptr; }
    cITSKissingPointsCodesDialog *GetKissingPointsCodesDialog() override { return nullptr; }
    cITSScriptedProgressDialog *OpenScriptedProgressDialog(uint32_t) override { return nullptr; }
    cITSScriptedProgressDialog *GetScriptedProgressDialog() override { return nullptr; }
};

struct FakeUIServiceMgr : public cITSUIServiceManager {
    cIGZUnknown *svc2 = nullptr;
    uint32_t refs = 0;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++refs; }
    uint32_t Release() override
    {
        if (refs > 0) --refs;
        Log("uiSvcMgr.Release->%u", refs);
        return refs;
    }
    cIGZUnknown *GetService0() override { return nullptr; }
    cIGZUnknown *GetService3() override { return nullptr; }
    cIGZUnknown *GetService2() override
    {
        Log("uiSvcMgr.GetService2->%s", DescribePtr(svc2).c_str());
        return svc2;
    }
    cIGZUnknown *GetService4() override { return nullptr; }
    cIGZUnknown *GetService5() override { return nullptr; }
    cIGZUnknown *GetService6() override { return nullptr; }
    cIGZUnknown *GetService7() override { return nullptr; }
    cIGZUnknown *GetService8() override { return nullptr; }
    cIGZUnknown *GetService9() override { return nullptr; }
    cIGZUnknown *GetService10() override { return nullptr; }
    bool AddTickService(cIGZUnknown *) override { return false; }
    bool RemoveTickService(cIGZUnknown *) override { return false; }
};

struct FakeControl : public winrec_detail::cIGZWinControlAsWin {
    const char *tag = "ctrl";
    void *win = nullptr;
    uint32_t refs = 0;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        ++refs;
        Log("%s.AddRef->%u", tag, refs);
        return refs;
    }
    uint32_t Release() override
    {
        if (refs > 0) --refs;
        Log("%s.Release->%u", tag, refs);
        return refs;
    }
    void *AsIGZWin() override
    {
        Log("%s.AsIGZWin->%s", tag, DescribePtr(win).c_str());
        return win;
    }
};

struct FakeTextEdit : public winrec_detail::cIGZWinTextEditRecorder {
    uint32_t refs = 0;
    std::string text;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++refs; }
    uint32_t Release() override
    {
        if (refs > 0) --refs;
        Log("textEdit.Release->%u", refs);
        return refs;
    }
    void GetText(cRZString *out) override
    {
        Log("textEdit.GetText('%s')", text.c_str());
        out->mString = text;
    }
};

struct FakePropertySet : public ifaces::cIGZPropertySetString {
    bool found = false;
    uint32_t value = 0;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool SetProperty(void *, void *) override { return false; }
    bool RemoveProperty(void *) override { return false; }
    void Clear() override {}
    bool GetFirst(void *, void **) override { return false; }
    bool GetNext(void *, void **) override { return false; }
    void *GetProperty(void *) override { return nullptr; }
    bool GetPropertyValue(void *key, void *out) override
    {
        const auto *s = static_cast<const GZServiceString *>(key);
        Log("props.GetPropertyValue('%s')->%u(%u)", s ? s->c_str() : "<null>", found ? 1u : 0u, value);
        if (found && out) {
            static_cast<gz::AnyUint32 *>(out)->mValue = value;
        }
        return found;
    }
    bool HasProperty(void *) override { return false; }
    uint32_t GetCount() override { return 0; }
    void CopyFrom(cIGZPropertySetString *) override {}
    void *DeletingDestructor(uint32_t) override { return this; }
    const char *KeyToString(uint32_t, void *) override { return ""; }
};

struct FakeTestingService : public winrec_detail::cITestingServiceRecorder {
    FakePropertySet *props = nullptr;
    uint32_t refs = 0;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++refs; }
    uint32_t Release() override
    {
        if (refs > 0) --refs;
        Log("testingSvc.Release->%u", refs);
        return refs;
    }
    void *GetProperties() override
    {
        Log("testingSvc.GetProperties");
        return props;
    }
};

struct FakeViewService : public cIGZUnknown {
    uint32_t refs = 0;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++refs; }
    uint32_t Release() override
    {
        if (refs > 0) --refs;
        Log("viewSvc.Release->%u", refs);
        return refs;
    }
};

struct FakeMessage : public ifaces::cIGZMessage2Standard {
    const char *tag = "msg";
    uint32_t refs = 0;
    bool qiOk = true;
    uint32_t type = 0;
    bool hasData1 = false;
    uint32_t data1 = 0;
    uint32_t data2 = 0;

    uint8_t QueryInterface(uint32_t iid, void **out) override
    {
        Log("%s.QI(%08x)->%u", tag, iid, qiOk ? 1u : 0u);
        if (!qiOk) return 0;
        *out = this;
        ++refs;
        return 1;
    }
    uint32_t AddRef() override
    {
        ++refs;
        Log("%s.AddRef->%u", tag, refs);
        return refs;
    }
    uint32_t Release() override
    {
        if (refs > 0) --refs;
        Log("%s.Release->%u", tag, refs);
        return refs;
    }
    void vf3_cIGZMessage2Standard() override {}
    uint32_t GetType() override
    {
        Log("%s.GetType->%08x", tag, type);
        return type;
    }
    void SetType(uint32_t t) override
    {
        type = t;
        Log("%s.SetType(%08x)", tag, t);
    }
    void vf6_cIGZMessage2Standard() override {}
    void vf7_cIGZMessage2Standard() override {}
    uint8_t HasData1() override
    {
        Log("%s.HasData1->%u", tag, hasData1 ? 1u : 0u);
        return hasData1 ? 1u : 0u;
    }
    uint32_t GetData1() override
    {
        Log("%s.GetData1->%08x", tag, data1);
        return data1;
    }
    void vf10_cIGZMessage2Standard() override {}
    void SetData1(uint32_t v) override
    {
        data1 = v;
        hasData1 = true;
        Log("%s.SetData1(%08x)", tag, v);
    }
    void vf12_cIGZMessage2Standard() override {}
    void vf13_cIGZMessage2Standard() override {}
    uint32_t GetData2() override { return data2; }
    void vf15_cIGZMessage2Standard() override {}
    void SetData2(uint32_t v) override
    {
        data2 = v;
        Log("%s.SetData2(%08x)", tag, v);
    }
    void vf17_cIGZMessage2Standard() override {}
    void vf18_cIGZMessage2Standard() override {}
    void vf19_cIGZMessage2Standard() override {}
    void vf20_cIGZMessage2Standard() override {}
    void SetData3(uint32_t) override {}
    void vf22_cIGZMessage2Standard() override {}
    void vf23_cIGZMessage2Standard() override {}
    void vf24_cIGZMessage2Standard() override {}
    void vf25_cIGZMessage2Standard() override {}
    void vf26_cIGZMessage2Standard() override {}
    void vf27_cIGZMessage2Standard() override {}
    void vf28_cIGZMessage2Standard() override {}
    void vf29_cIGZMessage2Standard() override {}
    void SetExtra(void *) override {}
    void vf31_cIGZMessage2Standard() override {}
    void vf32_cIGZMessage2Standard() override {}
    void SetObject(void *) override {}
};

struct FakeMessageServer : public ifaces::cIGZMessageServer2 {
    uint32_t refs = 0;
    bool QueryInterface(uint32_t, void **) override { return false; }
    void vf1_cIGZMessageServer2() override { ++refs; }
    uint32_t Release() override
    {
        if (refs > 0) --refs;
        Log("msgSrv.Release->%u", refs);
        return refs;
    }
    bool MessageSend(void *m) override
    {
        if (m) {
            auto *const stdm = As<ifaces::cIGZMessage2Standard>(m);
            Log("msgSrv.Send(type=%08x,d1=%08x,d2=%08x)", stdm->GetType(), stdm->GetData1(), stdm->GetData2());
        } else {
            Log("msgSrv.Send(null)");
        }
        return true;
    }
    bool MessagePost(void *m, bool urgent) override
    {
        if (m) {
            auto *const stdm = As<ifaces::cIGZMessage2Standard>(m);
            Log("msgSrv.Post(type=%08x,d1=%08x,d2=%08x,urg=%u)", stdm->GetType(), stdm->GetData1(), stdm->GetData2(),
                urgent ? 1u : 0u);
        } else {
            Log("msgSrv.Post(null,%u)", urgent ? 1u : 0u);
        }
        return true;
    }
    bool AddNotification(ifaces::cIGZMessageTarget2 *, uint32_t) override { return true; }
    bool RemoveNotification(ifaces::cIGZMessageTarget2 *, uint32_t) override { return true; }
    int32_t GeneralMessagePostToTarget(void *, ifaces::cIGZMessageTarget2 *) override { return 0; }
    int32_t CancelGeneralMessagePostsToTarget(ifaces::cIGZMessageTarget2 *) override { return 0; }
    bool OnTick(uint32_t) override { return true; }
    uint32_t GetMessageQueueSize() override { return 0; }
    void vf11_cIGZMessageServer2() override {}
    void vf12_cIGZMessageServer2() override {}
    bool CreateMessage(uint32_t, uint32_t, void **) override { return false; }
};

struct FakeToolbar : public cITSMainToolbar {
    uint32_t dialogResult = 0;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool Init() override { return false; }
    void MarkModified() override {}
    bool IsModified() override { return false; }
    bool IsLotChanged() override { return false; }
    bool SaveTo(cITSObjectFileRef *) override { return false; }
    bool LoadFrom(cITSObjectFileRef *) override { return false; }
    void ResetGameState() override {}
    void SetControlPanel(ifaces::cIGZWin *) override {}
    ifaces::cIGZWin *GetControlPanel() override { return nullptr; }
    void SetController(cIGZUnknown *) override {}
    cIGZUnknown *GetSceneGraphWindow() override { return nullptr; }
    cITSUCPState *GetControlPanelState() override { return nullptr; }
    cIGZUnknown *GetControlPanelWindow(uint32_t) override { return 0; }
    void SetGameSpeed(int32_t, bool, bool) override {}
    void SetPaused(bool, bool) override {}
    void PushPause() override {}
    void PopPause() override {}
    bool PausePushed() override { return false; }
    void SetApplicationActive(bool) override {}
    void OnWindowActivated(bool) override {}
    int32_t PanelMode() override { return 0; }
    uint32_t RequestedPanelMode() override { return 0; }
    void SetPanelMode(uint32_t, bool) override {}
    int32_t Level() override { return 0; }
    void SetLevel(int32_t) override {}
    int32_t View() override { return 0; }
    void SetView(int32_t) override {}
    void SetUnidentifiedB4(uint16_t) override {}
    uint16_t UnidentifiedB4() override { return 0; }
    void SetQuickTips(bool) override {}
    void SetUnidentified9F(bool) override {}
    bool Unidentified9F() override { return false; }
    bool RotatesCameraSims1Way() override { return false; }
    cITSUserToolHandler *GetToolHandler() override { return nullptr; }
    void GoToObject(uint32_t) override {}
    void FollowPerson(ifaces::cITSPerson *) override {}
    void FocusSelected() override {}
    void FollowSelectedPerson(bool) override {}
    void SetFollowedPerson(ifaces::cITSPerson *, bool) override {}
    void SelectNextPerson() override {}
    uint32_t GetFollowedObject() override { return 0; }
    void ShowLivePicture(uint32_t) override {}
    cRZString *GetGameTitle() override { return nullptr; }
    cIGZUnknown *GetEventSink() override { return nullptr; }
    cITSUserToolUndoManager *GetUndoManager() override { return nullptr; }
    void SetRewardToolActive(bool) override {}
    void PlaceReward(uint32_t, bool) override {}
    void SelectBuildTool(uint32_t, cIGZUnknown *) override {}
    void SetTilesUnlocked(bool) override {}
    void SetUnidentifiedAC(bool) override {}
    void SetUnidentifiedAD(bool) override {}
    bool ConstrainsFloorElevation() override { return false; }
    bool AreTilesUnlocked() override { return false; }
    bool SnapsObjectsToGrid() override { return false; }
    bool UnidentifiedAC() override { return false; }
    bool UnidentifiedAD() override { return false; }
    void SetUnidentifiedB0(float) override {}
    bool UnidentifiedB0(float *) override { return false; }
    void SelectBuyTool(uint32_t, cIGZUnknown *) override {}
    void PlaceObject(uint32_t) override {}
    void SetSeasonView(int32_t) override {}
    int32_t SeasonView() override { return 0; }
    int32_t Unidentified68() override { return 0; }
    int32_t Zoom() override { return 0; }
    void SetZoom(int32_t) override {}
    void StepZoom(int32_t) override {}
    void SwitchDayAndNight() override {}
    void SetBuildMode(bool) override {}
    bool IsBuildMode() override { return false; }
    void SetCeilingMode(bool) override {}
    bool IsCeilingMode() override { return false; }
    bool IsUnidentified129Clear() override { return false; }
    void SelectTool(uint32_t, cIGZUnknown *) override {}
    uint32_t PickLotPoint(int32_t, int32_t, int32_t *) override { return 0; }
    void StartTools(cIGZUnknown *) override {}
    void RegisterCameraTools() override {}
    void UnregisterCameraTools() override {}
    cIGZUnknown *GetSceneGraphWindowUnchecked() override { return nullptr; }
    uint32_t RunPaused(void *, bool, uint32_t) override { return 0; }
    uint32_t ShowDialog(const cIGZString *body, const cIGZString *title, uint32_t flags, uint32_t d,
                        cIGZBuffer *e) override
    {
        const auto *b = reinterpret_cast<const cTSString *>(body);
        const auto *t = reinterpret_cast<const cTSString *>(title);
        Log("toolbar.Dialog(body=%x:%u/%x,title=%x:%u/%x,flags=%x,%u,%u)->%x", b->mTable, b->mEntry, b->mGroup,
            t->mTable, t->mEntry, t->mGroup, flags, d, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(e)),
            dialogResult);
        return dialogResult;
    }
    cITSUIPauseIndicator *GetPauseIndicator() override { return nullptr; }
    cITSWinAnimationRecorder *GetAnimationRecorder() override { return nullptr; }
    cIGZUnknown *UnidentifiedD8() override { return nullptr; }
    void SetUnidentifiedD8(cIGZUnknown *) override {}
    bool ControlsPets() override { return false; }
    cIGZUnknown *GetNeighborhoodPanel() override { return nullptr; }
    void SetNeighborhoodPanel(cIGZUnknown *) override {}
    bool ShowsXRayCursor() override { return false; }
    bool IsRunningDialog() override { return false; }
    bool IsLotTerrainEditEnabled() override { return false; }
    void OnWindowSized(bool) override {}
};

struct FakeCOM : public cIGZCOM {
    FakeEventReflector *reflector = nullptr;
    FakeRecorder *recorder = nullptr;
    FakeMessage *msgWarn = nullptr;
    FakeMessage *msgStop = nullptr;
    bool giveReflector = true;
    bool giveWarnMsg = true;
    bool giveStopMsg = true;
    int msgCall = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t GetClassObject(uint32_t clsid, uint32_t iid, void **out) override
    {
        Log("com.GetClassObject(%08x,%08x)", clsid, iid);
        if (clsid == cTSWinAnimationRecorder::kClsidEventReflector &&
            iid == cTSWinAnimationRecorder::kIidEventReflector) {
            if (giveReflector && reflector) {
                *out = reflector;
                reflector->AddRef();
                return 1;
            }
            return 0;
        }
        if (clsid == cTSWinAnimationRecorder::kClsidAnimationRecorder &&
            iid == nTSSG::cIAnimationRecorder::kIid) {
            *out = recorder;
            recorder->AddRef();
            return 1;
        }
        if (clsid == cTSWinAnimationRecorder::kClsidMessage2Standard &&
            iid == cTSWinAnimationRecorder::kIidMessage2Standard) {
            ++msgCall;
            if (msgCall == 1) {
                if (giveWarnMsg && msgWarn) {
                    *out = msgWarn;
                    msgWarn->AddRef();
                    return 1;
                }
                return 0;
            }
            if (giveStopMsg && msgStop) {
                *out = msgStop;
                msgStop->AddRef();
                return 1;
            }
            return 0;
        }
        return 0;
    }
    cIGZFrameWork *FrameWork() override { return nullptr; }
    bool AddLibrary(const cIGZString &) override { return false; }
    void FreeUnusedLibraries() override {}
    bool CreateGuid(uint32_t *) override { return false; }
    bool CreateGuids(uint32_t *, uint32_t) override { return false; }
    bool RealInit() override { return false; }
    void RealShutdown() override {}
    void SetServiceRunning(bool) override {}
    uint32_t EnumerateLibraries(LibraryCallback, void *) override { return 0; }
    uint32_t EnumerateLibrariesToArray(void **, uint32_t *) override { return 0; }
};

struct FakeFramework : public cIGZFrameWork {
    FakeWinMgr *winMgr = nullptr;
    FakeFontSys *fontSys = nullptr;
    FakeViewService *viewSvc = nullptr;
    FakeUIServiceMgr *uiSvcMgr = nullptr;
    FakeTestingService *testingSvc = nullptr;
    FakeSndEa *sndEa = nullptr;
    FakeMessageServer *msgSrv = nullptr;
    FakeToolbar *toolbar = nullptr;
    FakeViewService *uiDefaults = nullptr;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool AddSystemService(cIGZSystemService *) override { return false; }
    bool RemoveSystemService(cIGZSystemService *) override { return false; }
    bool GetSystemService(uint32_t id, uint32_t iid, void **out) override
    {
        Log("fw.GetService(%08x,%08x)", id, iid);
        if (id == 0xa417445e && iid == 0x5a4 && winMgr) {
            *out = winMgr;
            winMgr->vf1_cIGZWinMgr();
            return true;
        }
        if (id == 0x20673960 && iid == 0x673960 && fontSys) {
            *out = fontSys;
            fontSys->AddRef();
            return true;
        }
        if (id == 0xfb6372ee && iid == 0x5b637209 && viewSvc) {
            *out = viewSvc;
            viewSvc->AddRef();
            return true;
        }
        if (id == 0x0bd09b0b && iid == 0xebd09b07 && uiSvcMgr) {
            *out = uiSvcMgr;
            uiSvcMgr->AddRef();
            return true;
        }
        if (id == 0x0ac1887e && iid == 0x6bb22f38 && testingSvc) {
            *out = testingSvc;
            testingSvc->AddRef();
            return true;
        }
        if (id == 0xe99b3207 && iid == 0x899b182d && sndEa) {
            *out = sndEa;
            sndEa->AddRef();
            return true;
        }
        if (id == 0x04fa845b && iid == 0x652294c7 && msgSrv) {
            *out = msgSrv;
            msgSrv->vf1_cIGZMessageServer2();
            return true;
        }
        if (id == 0xe92db716 && iid == 0x292db38c && toolbar) {
            *out = toolbar;
            toolbar->AddRef();
            return true;
        }
        if (id == 0xc2c2eb0f && iid == 0x22c2eb1f && uiDefaults) {
            *out = uiDefaults;
            uiDefaults->AddRef();
            return true;
        }
        return false;
    }
    bool EnumSystemServices(cIGZUnknownEnumerator *, uint32_t, uint32_t) override { return false; }
    bool AddHook(cIGZFrameWorkHooks *) override { return false; }
    bool RemoveHook(cIGZFrameWorkHooks *) override { return false; }
    bool AddToTick(cIGZSystemService *) override { return false; }
    bool RemoveFromTick(cIGZSystemService *) override { return false; }
    bool AddToOnIdle(cIGZSystemService *) override { return false; }
    bool RemoveFromOnIdle(cIGZSystemService *) override { return false; }
    uint32_t GetOnIdleInterval() override { return 0; }
    void SetOnIdleInterval(int32_t) override {}
    void OnTick(uint32_t) override {}
    void OnIdle() override {}
    uint8_t IsTickEnabled() override { return 0; }
    void ToggleTick(uint32_t) override {}
    void Quit(int32_t) override {}
    void AbortiveQuit(int32_t) override {}
    cIGZCmdLine *CommandLine() override { return nullptr; }
    uint8_t IsInstall() override { return 0; }
    cIGZCOM *GetCOMObject() override { return nullptr; }
    uint32_t GetState() override { return 0; }
    void *GetDebugStream() override { return nullptr; }
    void *DefaultDebugStream() override { return nullptr; }
    void *DebugStream() override { return nullptr; }
    void SetDebugStream(void *) override {}
    bool SetDebugLevel(int32_t) override { return false; }
    int32_t GetDebugLevel() override { return 0; }
    void *StdOut() override { return nullptr; }
    void *StdErr() override { return nullptr; }
    void *StdIn() override { return nullptr; }
    bool GetStream(uint32_t, uint32_t, void **) override { return false; }
    bool SetStream(uint32_t, void *) override { return false; }
    void SetApplication(cIGZApp *) override {}
    cIGZApp *Application() override { return nullptr; }
    void ReportException(const char *) override {}
    void *ExceptionNotificationObj() override { return nullptr; }
};

// ---- World state & stand-in handlers ----

struct World {
    FakeFramework fw;
    FakeCOM com;
    FakeWinMgr winMgr;
    FakeFontSys fontSys;
    FakeViewService viewSvc;
    FakeViewService uiDefaults;
    FakeUIServiceMgr uiSvcMgr;
    FakeDialogMgr dlgMgr;
    FakeLotInfoDialog lotDlg;
    FakeTestingService testingSvc;
    FakePropertySet props;
    FakeSndEa sndEa;
    FakeMessageServer msgSrv;
    FakeToolbar toolbar;
    FakeScript script;
    FakeRecorder recorder;
    FakeRecorder oldRecorder;
    FakeEventReflector reflector;
    FakeEventReflector oldReflector;
    FakeMessage msgIn, msgWarn, msgStop;
    FakeWin mainWin, rootWin, readoutWin, pauseBtnWin, resumeBtnWin, parentWin;
    FakeWin trWin, topWin, leftWin, rightWin, blWin, botWin, brWin;
    FakeWin stopBtnWin, startBtnWin;
    FakeControl ctrlPause, ctrlStart, ctrlStop, ctrl128, ctrl158;
    FakeTextEdit textEdit;
    uint32_t elapsedAnswer = 1000;
    uint64_t tscAnswer = 0x1122334455667788ull;
    uint64_t qpcAnswer = 0x99aabbccddeeff00ull;
    bool mutateDragInMoveBy = false;
    bool testFlag4000Answer = false;
    std::string moviesPathAnswer = "C:\\Movies\\";
    std::string assembledPathAnswer = "C:\\Movies\\movie001.avi";

    void Reset(uint32_t seed)
    {
        std::mt19937 rng(seed);
        ClearNames();
        fw = FakeFramework{};
        com = FakeCOM{};
        winMgr = FakeWinMgr{};
        fontSys = FakeFontSys{};
        viewSvc = FakeViewService{};
        uiDefaults = FakeViewService{};
        uiSvcMgr = FakeUIServiceMgr{};
        dlgMgr = FakeDialogMgr{};
        lotDlg = FakeLotInfoDialog{};
        testingSvc = FakeTestingService{};
        props = FakePropertySet{};
        sndEa = FakeSndEa{};
        msgSrv = FakeMessageServer{};
        toolbar = FakeToolbar{};
        script.refs = 0;
        script.rootWin = &rootWin;
        script.ClearMap();
        recorder.tag = "rec";
        recorder.refs = 0;
        recorder.startResult = true;
        recorder.captureResult = true;
        recorder.frameIndex = 0;
        recorder.framesWritten = 0;
        recorder.fps = 10;
        recorder.status = 0;
        recorder.fileName.value.mString = "movie001.avi";
        oldRecorder.tag = "oldRec";
        oldRecorder.refs = 1;
        oldRecorder.fileName.value.mString = "old.avi";
        reflector.tag = "refl";
        reflector.refs = 0;
        oldReflector.tag = "oldRefl";
        oldReflector.refs = 1;
        msgIn.tag = "msgIn";
        msgIn.refs = 0;
        msgIn.qiOk = true;
        msgIn.type = 0;
        msgIn.hasData1 = false;
        msgIn.data1 = 0;
        msgIn.data2 = 0;
        msgWarn.tag = "msgWarn";
        msgWarn.refs = 0;
        msgStop.tag = "msgStop";
        msgStop.refs = 0;

        auto initWin = [&](FakeWin &w, const char *t, int32_t l, int32_t top, int32_t r, int32_t b) {
            w.tag = t;
            w.refs = 0;
            w.area[0] = l;
            w.area[1] = top;
            w.area[2] = r;
            w.area[3] = b;
            w.caption.value.mString = "REC";
            w.childReadout = &readoutWin;
            w.childPauseBtn = &ctrlPause;
            w.findReadout = true;
            w.findPauseBtn = true;
            Name(&w, t);
        };
        initWin(mainWin, "mainWin", 0, 0, 1024, 768);
        initWin(rootWin, "rootWin", 0, 0, 1024, 768);
        initWin(readoutWin, "readoutWin", 10, 10, 120, 30);
        initWin(pauseBtnWin, "pauseBtnWin", 5, 5, 45, 25);
        initWin(resumeBtnWin, "resumeBtnWin", 6, 6, 46, 26);
        initWin(parentWin, "parentWin", 0, 0, 1024, 768);
        initWin(trWin, "trWin", 100, 12, 118, 28);
        initWin(topWin, "topWin", 0, 2, 100, 14);
        initWin(leftWin, "leftWin", 3, 0, 17, 100);
        initWin(rightWin, "rightWin", 50, 0, 62, 100);
        initWin(blWin, "blWin", 4, 80, 20, 96);
        initWin(botWin, "botWin", 0, 70, 100, 85);
        initWin(brWin, "brWin", 90, 90, 100, 100);
        initWin(stopBtnWin, "stopBtnWin", 0, 0, 20, 20);
        initWin(startBtnWin, "startBtnWin", 0, 0, 20, 20);

        ctrlPause.tag = "ctrlPause";
        ctrlPause.win = &pauseBtnWin;
        ctrlPause.refs = 0;
        ctrlStart.tag = "ctrlStart";
        ctrlStart.win = &startBtnWin;
        ctrlStart.refs = 0;
        ctrlStop.tag = "ctrlStop";
        ctrlStop.win = &stopBtnWin;
        ctrlStop.refs = 0;
        ctrl128.tag = "ctrl128";
        ctrl128.win = nullptr;
        ctrl128.refs = 0;
        ctrl158.tag = "ctrl158";
        ctrl158.win = nullptr;
        ctrl158.refs = 0;
        textEdit.refs = 0;
        textEdit.text = "My_Movie! 01";

        winMgr.mainWin = &mainWin;
        winMgr.captureWin = nullptr;
        winMgr.setCaptureResult = true;
        dlgMgr.lotDlg = &lotDlg;
        uiSvcMgr.svc2 = &dlgMgr;
        testingSvc.props = &props;

        fw.winMgr = &winMgr;
        fw.fontSys = &fontSys;
        fw.viewSvc = &viewSvc;
        fw.uiSvcMgr = &uiSvcMgr;
        fw.testingSvc = &testingSvc;
        fw.sndEa = &sndEa;
        fw.msgSrv = &msgSrv;
        fw.toolbar = &toolbar;
        fw.uiDefaults = &uiDefaults;

        com.reflector = &reflector;
        com.recorder = &recorder;
        com.msgWarn = &msgWarn;
        com.msgStop = &msgStop;
        com.giveReflector = true;
        com.giveWarnMsg = true;
        com.giveStopMsg = true;
        com.msgCall = 0;

        Name(&winMgr, "winMgr");
        Name(&script, "script");
        Name(&recorder, "rec");
        Name(&oldRecorder, "oldRec");
        Name(&reflector, "refl");
        Name(&oldReflector, "oldRefl");
        Name(&viewSvc, "viewSvc");
        Name(&ctrlPause, "ctrlPause");
        Name(&ctrlStart, "ctrlStart");
        Name(&ctrlStop, "ctrlStop");
        Name(&ctrl128, "ctrl128");
        Name(&ctrl158, "ctrl158");
        Name(&textEdit, "textEdit");
        Name(&lotDlg, "lotDlg");
        Name(&dlgMgr, "dlgMgr");
        Name(&msgIn, "msgIn");
        Name(&msgWarn, "msgWarn");
        Name(&msgStop, "msgStop");

        elapsedAnswer = 1000;
        tscAnswer = 0x1122334455667788ull ^ rng();
        qpcAnswer = 0x99aabbccddeeff00ull ^ rng();
        mutateDragInMoveBy = false;
        testFlag4000Answer = false;
        moviesPathAnswer = "C:\\Movies\\";
        assembledPathAnswer = "C:\\Movies\\movie001.avi";

        *GameAddress<void *>(0x10c9378) = &fw;
        cTSWinAnimationRecorder::ActiveRecorder() = nullptr;
        cTSWinAnimationRecorder::SlowFpsWarned() = false;
        cTSWinAnimationRecorder::CachedFontSys() = nullptr;
        *GameAddress<void *>(0x10f51b0) = nullptr; // GetCachedServiceObjectB
        *GameAddress<void *>(0x10cc28c) = nullptr; // GetCachedSingletonB
        *GameAddress<void *>(0x10f519c) = nullptr; // GetCachedMessageServer
    }

    ~World()
    {
        // Clear stack-local fake pointers from image globals so later tests in the same shard never dereference &fw.
        *GameAddress<void *>(0x10c9378) = nullptr;
        cTSWinAnimationRecorder::ActiveRecorder() = nullptr;
        cTSWinAnimationRecorder::SlowFpsWarned() = false;
        cTSWinAnimationRecorder::CachedFontSys() = nullptr;
        *GameAddress<void *>(0x10f51b0) = nullptr;
        *GameAddress<void *>(0x10cc28c) = nullptr;
        *GameAddress<void *>(0x10f519c) = nullptr;
    }
};

World *gW = nullptr;

// ---- Stand-in functions ----

void __fastcall StandGZWinCtor(void *self, void *)
{
    Log("cGZWin.ctor(%s)", DescribePtr(self).c_str());
    std::memset(static_cast<uint8_t *>(self) + 4, 0, 0xf4);
    *reinterpret_cast<void **>(self) = GameAddress<void>(cGZWin::kVTable);
    if (gW) {
        *reinterpret_cast<void **>(static_cast<uint8_t *>(self) + 0x04) = &gW->winMgr;
        *reinterpret_cast<void **>(static_cast<uint8_t *>(self) + 0x58) = &gW->parentWin;
    }
}

void __fastcall StandGZWinDtor(void *self, void *)
{
    Log("cGZWin.dtor(%s)", DescribePtr(self).c_str());
    *reinterpret_cast<void **>(self) = GameAddress<void>(cGZWin::kVTable);
}

bool __fastcall StandGZWinActivate(void *self, void *)
{
    Log("cGZWin.Activate(%s)", DescribePtr(self).c_str());
    return true;
}

bool __fastcall StandGZWinTeardown(void *self, void *)
{
    Log("cGZWin.Teardown(%s)", DescribePtr(self).c_str());
    return true;
}

uint32_t __fastcall StandGZWinSetFlag(void *self, void *, uint32_t mask, uint32_t value)
{
    Log("self.SetFlag(%08x,%u)", mask, value & 0xffu);
    auto *flags = reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(self) + 0xe8);
    if (value & 0xffu) *flags |= mask;
    else *flags &= ~mask;
    return *flags;
}

uint32_t __fastcall StandGZWinBringToFront(void *, void *)
{
    Log("self.BringToFront");
    return 1;
}

uint32_t __fastcall StandGZWinMoveBy(void *self, void *, int32_t dx, int32_t dy)
{
    Log("self.MoveBy(%d,%d)", dx, dy);
    if (gW && gW->mutateDragInMoveBy) {
        // Mutate drag start inside MoveBy to verify OnMouseMove's post-call restore stores!
        auto *w = static_cast<cTSWinAnimationRecorder *>(self);
        w->mDragStartX = 0x12345;
        w->mDragStartY = 0x6789a;
    }
    return 1;
}

uint32_t __fastcall StandGZWinSetAreaRect(void *, void *, const int32_t *rect)
{
    Log("self.SetAreaRect(%d,%d,%d,%d)", rect[0], rect[1], rect[2], rect[3]);
    return 1;
}

uint32_t __fastcall StandGZWinPostWinMsg(void *, void *, void *target, uint32_t msg, void *p1, uint32_t p2, uint32_t p3)
{
    Log("self.PostWinMsg(%s,%u,%s,%u,%u)", DescribePtr(target).c_str(), msg, DescribePtr(p1).c_str(), p2, p3);
    return 1;
}

cIGZCOM *__cdecl StandGetDirectorFramework()
{
    Log("GetDirectorCOM");
    return &gW->com;
}

bool __cdecl StandLoadUIScript(uint32_t instance, cIGZUnknown *scriptArg, cIGZWinProc *proc,
                               cIGZScriptableControlSet **out, bool screenSized)
{
    Log("LoadUIScript(%08x,%s,%s,%u)", instance, DescribePtr(scriptArg).c_str(),
        DescribePtr(proc).c_str(), screenSized ? 1u : 0u);
    if (out) {
        *out = reinterpret_cast<cIGZScriptableControlSet *>(&gW->script);
        gW->script.AddRef();
    }
    return true;
}

cTSString *__fastcall StandTSStringCtor(cTSString *self, void *, uint16_t table, uint16_t entry, uint32_t group,
                                        uint32_t resType)
{
    Log("cTSString.ctor(%x,%u,%x,%x)", table, entry, group, resType);
    self->mString.Construct();
    self->mResourceType = resType;
    self->mGroup = group;
    self->mEntry = entry;
    self->mTable = table;
    self->mKeyWord3 = 0;
    self->mLoaded = 1;
    self->mLoadFlags = 0;
    return self;
}

uint32_t __cdecl StandCommonImplSlot4(uint32_t id, uint32_t outStr, uint32_t a, uint32_t b, uint32_t c)
{
    Log("GetAppOptionText(%08x,%s,%u,%u,%08x)", id, DescribePtr(reinterpret_cast<void *>(uintptr_t(outStr))).c_str(), a,
        b, c);
    if (outStr && gW) {
        reinterpret_cast<cRZString *>(uintptr_t(outStr))->mString = gW->moviesPathAnswer;
    }
    return 1;
}

void __fastcall StandWalkSlot5(void *setPtr, void *, uint32_t target, void *srv)
{
    const auto *s = static_cast<const std::set<uint32_t> *>(setPtr);
    Log("WalkSlot5(n=%u,target=%s,srv=%s)", static_cast<unsigned>(s->size()),
        DescribePtr(reinterpret_cast<void *>(uintptr_t(target))).c_str(), DescribePtr(srv).c_str());
    for (uint32_t id : *s) Log("  reg %08x", id);
}

void __fastcall StandWalkSlot6(void *setPtr, void *, uint32_t target, void *srv)
{
    const auto *s = static_cast<const std::set<uint32_t> *>(setPtr);
    Log("WalkSlot6(n=%u,target=%s,srv=%s)", static_cast<unsigned>(s->size()),
        DescribePtr(reinterpret_cast<void *>(uintptr_t(target))).c_str(), DescribePtr(srv).c_str());
}

cRZFileName *__fastcall StandFileNameCtor(cRZFileName *self, void *, const cRZString *path)
{
    Log("cRZFileName.ctor('%s')", path ? path->mString.c_str() : "<null>");
    self->mDrive.Construct();
    self->mDir.Construct();
    self->mName.Construct();
    self->mExt.Construct();
    self->mFull.Construct(path ? path->mString.c_str() : "");
    return self;
}

void __fastcall StandFileNameAssemble(cRZFileName *self, void *, uint32_t mask)
{
    Log("cRZFileName.Assemble(%x)", mask & 0xffu);
    if (gW) self->mFull.mString = gW->assembledPathAnswer + "|" + self->mFull.mString;
}

void __fastcall StandFileNameDtor(cRZFileName *self, void *)
{
    Log("cRZFileName.dtor");
    self->mFull.Destruct();
    self->mExt.Destruct();
    self->mName.Destruct();
    self->mDir.Destruct();
    self->mDrive.Destruct();
}

void __fastcall StandStopwatchStart(cRZStopwatch *self, void *)
{
    Log("sw.Start(%s)", DescribePtr(self).c_str());
    self->mStart = 12345;
}

void __fastcall StandStopwatchStop(cRZStopwatch *self, void *)
{
    Log("sw.Stop(%s)", DescribePtr(self).c_str());
    self->mStart = 0;
}

uint32_t __fastcall StandStopwatchElapsed(const cRZStopwatch *self, void *)
{
    const uint32_t v = gW ? gW->elapsedAnswer : 0;
    Log("sw.Elapsed(%s)->%u", DescribePtr(self).c_str(), v);
    return v;
}

void __cdecl StandReadTsc(uint64_t *out)
{
    *out = gW ? gW->tscAnswer : 0;
    Log("sw.ReadTsc");
}

int32_t __cdecl StandReadQpc(uint64_t *out)
{
    *out = gW ? gW->qpcAnswer : 0;
    Log("sw.ReadQpc");
    return 1;
}

// cRZStopwatch::Restart (0x1c95ec): the start re-read from the mode's clock, the accumulated count cleared. The
// original inlines it into StartRecording (its clock reads land on the stand-ins above); ours calls it, so it reads
// the same stand-ins here.
void __fastcall StandStopwatchRestart(cRZStopwatch *self, void *)
{
    if (self->mMode == 0) StandReadTsc(&self->mStart);
    else StandReadQpc(&self->mStart);
    self->mAccumulated = 0;
}

void *__cdecl StandRZMalloc(uint32_t size) { return std::malloc(size ? size : 1); }
void __cdecl StandRZFree(void *p) { std::free(p); }
void *__stdcall StandSvcAlloc(uint32_t size, uint32_t) { return std::malloc(size ? size : 1); }
void __stdcall StandSvcFree(void *p, uint32_t) { std::free(p); }

// Installs all common stand-ins on both sides for a test scope.
struct StandIns {
    shape::StandIn gzCtor{0x92ff2a, const_cast<uint8_t *>(&GZWINFX_Ctor), &StandGZWinCtor};
    shape::StandIn gzDtor{0x930094, const_cast<uint8_t *>(&GZWINFX_Dtor), &StandGZWinDtor};
    shape::StandIn gzSetFlag{0x932c88, shape::OurVirtualBody<cGZWin>(&cGZWin::SetFlag), &StandGZWinSetFlag};
    shape::StandIn gzBringToFront{0x9325c5, shape::OurVirtualBody<cGZWin>(&cGZWin::BringToFront), &StandGZWinBringToFront};
    shape::StandIn gzMoveBy{0x930fae, shape::OurVirtualBody<cGZWin>(&cGZWin::MoveBy), &StandGZWinMoveBy};
    shape::StandIn gzSetAreaRect{0x62ab36, shape::OurVirtualBody<cGZWin>(&cGZWin::SetAreaRect), &StandGZWinSetAreaRect};
    shape::StandIn gzPostWinMsg{0x932200, shape::OurVirtualBody<cGZWin>(&cGZWin::PostWindowMessage), &StandGZWinPostWinMsg};

    shape::StandIn gzAct{0x9317d9, shape::OurVirtualBody<cGZWin>(&cGZWin::Activate), &StandGZWinActivate};
    shape::StandIn gzTear{0x9330c1, shape::OurVirtualBody<cGZWin>(&cGZWin::Teardown), &StandGZWinTeardown};
    shape::StandIn com{0x1ae18d, &GZCOM, &StandGetDirectorFramework};
    shape::StandIn loadUi{0xb41b50, &LoadUIScript, &StandLoadUIScript};
    shape::StandIn tsStr{0x1d0e90,
                         static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(
                             &cTSString::Construct),
                         &StandTSStringCtor};
    shape::StandIn common4{0x1d0c00, &appinit::GetAppOptionText, &StandCommonImplSlot4};
    shape::StandIn walk5{0x1c0458, &MessageIdSet::AddNotifications, &StandWalkSlot5};
    shape::StandIn walk6{0x1c081e, &MessageIdSet::RemoveNotifications, &StandWalkSlot6};
    shape::StandIn fnCtor{0x1c7ef4, const_cast<uint8_t *>(&cRZFileName_ConstructorPath), &StandFileNameCtor};
    shape::StandIn fnAsm{0x1c898e, &cRZFileName::Assemble, &StandFileNameAssemble};
    shape::StandIn fnDtor{0x1c0eb2, const_cast<uint8_t *>(&cRZFileName_Destructor), &StandFileNameDtor};
    shape::StandIn swStart{0x1c982b, &cRZStopwatch::Start, &StandStopwatchStart};
    shape::StandIn swStop{0x1c9842, &cRZStopwatch::Stop, &StandStopwatchStop};
    shape::StandIn swElap{0x1c9256, &cRZStopwatch::Elapsed, &StandStopwatchElapsed};
    shape::StandIn swTsc{0x1c9244, &cRZStopwatch::ReadTsc, &StandReadTsc};
    shape::StandIn swQpc{0x1c95c4, &cRZStopwatch::ReadPerformanceCounter, &StandReadQpc};
    shape::StandIn swRestart{0x1c95ec, &cRZStopwatch::Restart, &StandStopwatchRestart};
    shape::StandIn rzMalloc{0x1be3b0, &RZMemory::Malloc, &StandRZMalloc};
    shape::StandIn rzFree{0x1be3a1, &RZMemory::Free, &StandRZFree};
    shape::StandIn svcAlloc{0x1bf795, &as2::AllocateViaAllocatorService, &StandSvcAlloc};
    shape::StandIn svcFree{0x1bf84e, &as2::FreeViaAllocatorService, &StandSvcFree};
    // Also patch the service-string allocator used by GZServiceString (0x177110 -> 0x1bf795) and cRZMessage2Standard
    // deleting dtor uses RZMemory::Free (0x1be3a1).
};

// Dumps the complete logical state of a cTSWinAnimationRecorder object for comparison.
std::string DumpObject(const uint8_t *buf, const shape::OurTables<3> &ours, bool isOurs)
{
    std::string out;
    auto add = [&](const char *fmt, ...) {
        char b[256];
        va_list a;
        va_start(a, fmt);
        std::vsnprintf(b, sizeof(b), fmt, a);
        va_end(a);
        out += b;
        out += '\n';
    };
    const uint32_t gameVts[3] = {kGameVT0, kGameVT248, kGameVT252};
    for (int f = 0; f < 3; ++f) {
        const void *vt = *reinterpret_cast<void *const *>(buf + kFaceOff[f]);
        const void *expected = isOurs ? static_cast<const void *>(ours.face[f]) : GameAddress<void>(gameVts[f]);
        add("vt%d=%s", f, vt == expected ? "OK" : "BAD");
    }
    const auto *w = reinterpret_cast<const cTSWinAnimationRecorder *>(buf);
    add("flagsE8=%08x ref=%u", *reinterpret_cast<const uint32_t *>(buf + 0xe8),
        *reinterpret_cast<const uint32_t *>(buf + 0x0c));
    add("script=%s textEdit=%s ctrl128=%s pauseBtn=%s startBtn=%s stopBtn=%s ctrl158=%s",
        DescribePtr(w->mScript.Get()).c_str(), DescribePtr(w->mTextEdit).c_str(), DescribePtr(w->mControl128).c_str(),
        DescribePtr(w->mPauseButton).c_str(), DescribePtr(w->mStartButton).c_str(), DescribePtr(w->mStopButton).c_str(),
        DescribePtr(w->mControl158).c_str());
    add("sAnim='%s' s12c='%s' sMovies='%s' sLast='%s' s1b4='%s' sPrefix='%s' sReadout='%s'",
        w->mAnimationDir.value.mString.c_str(), w->mString12c.value.mString.c_str(), w->mMoviesPath.value.mString.c_str(),
        w->mLastMovieFileName.value.mString.c_str(), w->mString1b4.value.mString.c_str(),
        w->mMoviePrefix.value.mString.c_str(), w->mReadoutPrefix.value.mString.c_str());
    add("f15c=%08x drag=(%d,%d) q=%d p=%u r=%u e=%u fc=%u rect=[%d,%d,%d,%d] maxS=%u", w->mUnidentified15c, w->mDragStartX,
        w->mDragStartY, w->mQualityMode, w->mPaused ? 1u : 0u, w->mRecording ? 1u : 0u, w->mErrorShown ? 1u : 0u,
        w->mFrameCount, w->mCaptureRect[0], w->mCaptureRect[1], w->mCaptureRect[2], w->mCaptureRect[3],
        w->mMaxRecordingSeconds);
    add("sw=(%d,%llx,%llx) f250=%08x f254=%08x rec=%s refl=%s", w->mStopwatch.mMode,
        static_cast<unsigned long long>(w->mStopwatch.mStart),
        static_cast<unsigned long long>(w->mStopwatch.mAccumulated), w->mUnidentified250, w->mUnidentified254,
        DescribePtr(w->mRecorder.Get()).c_str(), DescribePtr(w->mEventReflector.Get()).c_str());
    add("msgIds=%u", static_cast<unsigned>(w->mMessageIds.size()));
    for (uint32_t id : w->mMessageIds) add(" id=%08x", id);
    add("gRec=%s gWarn=%u", DescribePtr(cTSWinAnimationRecorder::ActiveRecorder()).c_str(),
        cTSWinAnimationRecorder::SlowFpsWarned() ? 1u : 0u);
    return out;
}

// Builds a recorder window on either side into `mem` (0x260 bytes, pre-filled identically).
cTSWinAnimationRecorder *BuildWindow(difftest::Context &ctx, uint8_t *mem, bool ours)
{
    if (ours) return cTSWinAnimationRecorderAdapters::Construct(mem, nullptr);
    return ctx.Original<cTSWinAnimationRecorder *(__thiscall *)(void *)>(kRvaCtor)(mem);
}

void DestroyWindowInPlace(difftest::Context &ctx, uint8_t *mem, bool ours)
{
    if (ours) cTSWinAnimationRecorderAdapters::Destruct(reinterpret_cast<cTSWinAnimationRecorder *>(mem), nullptr);
    else ctx.Original<void(__thiscall *)(void *)>(kRvaDtor)(mem);
}

// Helper to run one scenario on both sides and compare logs, object dumps, and extra string.
template <class Fn>
void CompareSides(difftest::Context &ctx, const char *name, uint32_t seed, World &world,
                  const shape::OurTables<3> &oursVt, Fn &&body)
{
    ++ctx.cases;
    gAudioCbOrig = ctx.image.At(kRvaAudioCallback);
    alignas(16) uint8_t initFill[cTSWinAnimationRecorder::kSize];
    std::mt19937 rng(seed ^ 0x5a5a5a5au);
    for (auto &b : initFill) b = static_cast<uint8_t>(rng());

    std::vector<std::string> logs[2];
    std::string dumps[2];
    std::string extras[2];
    long long blocks[2] = {0, 0};

    for (int side = 0; side < 2; ++side) {
        const bool ours = side == 1;
        gOursSide = ours;
        world.Reset(seed);
        gW = &world;
        gLog = &logs[side];
        alignas(16) uint8_t mem[cTSWinAnimationRecorder::kSize];
        std::memcpy(mem, initFill, sizeof(mem));
        gSelf = mem;

        difftest::AllocationCounter alloc;
        cTSWinAnimationRecorder *const obj = BuildWindow(ctx, mem, ours);
        {
            std::string r = body(obj, ours, world);
            difftest::NotCounted nc;
            extras[side] = std::move(r);
            dumps[side] = DumpObject(mem, oursVt, ours);
        }
        DestroyWindowInPlace(ctx, mem, ours);
        alloc.Stop();
        blocks[side] = alloc.Blocks();
        gSelf = nullptr;
        gLog = nullptr;
    }
    if (extras[0] != extras[1]) {
        ctx.Fail("%s seed %u result: orig='%s' ours='%s'", name, seed, extras[0].c_str(), extras[1].c_str());
    }
    DiffLogs(ctx, name, seed, logs[0], logs[1]);
    if (dumps[0] != dumps[1]) {
        ctx.Fail("%s seed %u state differs:\nORIG:\n%s\nOURS:\n%s", name, seed, dumps[0].c_str(), dumps[1].c_str());
    }
    if (blocks[0] != blocks[1]) {
        ctx.Fail("%s seed %u alloc balance orig=%lld ours=%lld", name, seed, blocks[0], blocks[1]);
    }
}

uint32_t gTrapHits = 0;
uint32_t TrapHit(void *, unsigned)
{
    ++gTrapHits;
    return 0;
}

} // namespace

// 0x775645 constructor, 0x77589b destructor, 0x7759bc deleting destructor (slot 170).
DIFF_TEST(WinAnimationRecorder_CtorDtor, 0x775645)
{
    StandIns si;
    World world;
    gW = &world;
    const auto &oursVt = shape::Ours<cTSWinAnimationRecorder>(kFaceOff);
    // Verify our vtables are distinct from the game's.
    if (oursVt.face[0] == shape::GameVTable(kGameVT0) || oursVt.face[1] == shape::GameVTable(kGameVT248) ||
        oursVt.face[2] == shape::GameVTable(kGameVT252)) {
        ctx.Fail("our vtables match game vtables");
    }

    // 1. Constructor + destructor across all 8 combinations of (mScript, mRecorder, mEventReflector) and populated strings.
    for (uint32_t mask = 0; mask < 8; ++mask) {
        CompareSides(ctx, "CtorDtor", 100 + mask, world, oursVt,
                     [&](cTSWinAnimationRecorder *obj, bool, World &w) -> std::string {
                         if (mask & 1u) obj->mScript.Assign(reinterpret_cast<cIGZUnknown *>(&w.script));
                         if (mask & 2u) obj->mRecorder.Assign(&w.recorder);
                         if (mask & 4u) obj->mEventReflector.Assign(&w.reflector);
                         obj->mMoviesPath.value.mString = "a_very_long_heap_allocated_movies_path_0123456789";
                         obj->mLastMovieFileName.value.mString = "a_very_long_heap_allocated_last_movie_0123456789";
                         obj->mString1b4.value.mString = "a_very_long_heap_allocated_string_1b4_0123456789";
                         obj->mMoviePrefix.value.mString = "a_very_long_heap_allocated_prefix_str_0123456789";
                         obj->mReadoutPrefix.value.mString = "a_very_long_heap_allocated_readout_str_012345678";
                         return "ok";
                     });
    }

    // 2. Deleting destructor (0x7759bc, slot 170) through both tables, flags = 0 and flags = 1.
    for (uint32_t flags = 0; flags <= 1; ++flags) {
        ++ctx.cases;
        std::vector<std::string> logs[2];
        size_t delSizes[2] = {0, 0};
        uint32_t delCounts[2] = {0, 0};
        for (int side = 0; side < 2; ++side) {
            const bool ours = side == 1;
            world.Reset(200 + flags);
            gW = &world;
            gLog = &logs[side];
            auto *mem = static_cast<uint8_t *>(::operator new(cTSWinAnimationRecorder::kSize));
            std::memset(mem, 0x55, cTSWinAnimationRecorder::kSize);
            gSelf = mem;
            cTSWinAnimationRecorder *obj = BuildWindow(ctx, mem, ours);
            obj->mRecorder.Assign(&world.recorder);
            obj->mEventReflector.Assign(&world.reflector);
            // Seed secondary face vtable words with junk to verify destructor restores them.
            *reinterpret_cast<uint32_t *>(mem + 0xf8) = 0xdead0001u;
            *reinterpret_cast<uint32_t *>(mem + 0xfc) = 0xdead0002u;

            difftest::FreeRecorder dr;
            void *ret = CallSlot<void *>(obj, 170, flags);
            if (ret != obj) ctx.Fail("DelDtor flags=%u side=%d returned wrong ptr", flags, side);
            for (size_t fi = 0; fi < dr.Count(); ++fi) {
                if (dr.Pointer(fi) == mem) {
                    delSizes[side] = dr.Size(fi);
                    ++delCounts[side];
                }
            }
            if ((flags & 1u) == 0) ::operator delete(mem, cTSWinAnimationRecorder::kSize);
            gSelf = nullptr;
            gLog = nullptr;
        }
        DiffLogs(ctx, "DelDtor", 200 + flags, logs[0], logs[1]);
        if (delCounts[0] != delCounts[1] || delSizes[0] != delSizes[1] ||
            (flags == 1 && (delCounts[0] != 1 || delSizes[0] != cTSWinAnimationRecorder::kSize))) {
            ctx.Fail("DelDtor flags=%u delete orig=(%u,%u) ours=(%u,%u)", flags, delCounts[0],
                     static_cast<unsigned>(delSizes[0]), delCounts[1], static_cast<unsigned>(delSizes[1]));
        }
    }
}

// Slots test across all three faces (+0, +0xf8, +0xfc): 0x7762b5, 0x7762e3, 0x7762ee, 0x776028, 0x5c51e0/5c6ab2
// and all own primary slots (4, 5, 85, 155, 157, 159, 164, 165, 170, 173) through both vtables.
DIFF_TEST(WinAnimationRecorder_Slots, 0x7762b5)
{
    StandIns si;
    World world;
    gW = &world;
    const auto &oursVt = shape::Ours<cTSWinAnimationRecorder>(kFaceOff);

    const uint32_t iids[] = {0u, 1u, 0x22ba0121u, 0xe98b2f57u, 0x452294aau, 0x12345678u};
    for (int faceIdx = 0; faceIdx < 3; ++faceIdx) {
        for (uint32_t riid : iids) {
            CompareSides(ctx, "QI_AllFaces", 300 + faceIdx * 16 + (riid & 0xfu), world, oursVt,
                         [&](cTSWinAnimationRecorder *obj, bool, World &) -> std::string {
                             void *face = reinterpret_cast<uint8_t *>(obj) + kFaceOff[faceIdx];
                             void *out = reinterpret_cast<void *>(uintptr_t(0xfeedfaceu));
                             const bool ok = CallSlot<bool>(face, 0, riid, &out);
                             const uint32_t rc = *reinterpret_cast<uint32_t *>(reinterpret_cast<uint8_t *>(obj) + 0x0c);
                             std::string outDesc = out == reinterpret_cast<void *>(uintptr_t(0xfeedfaceu))
                                                       ? "UNTOUCHED"
                                                       : DescribePtr(out);
                             char b[128];
                             std::snprintf(b, sizeof(b), "ok=%u out=%s rc=%u", ok ? 1u : 0u, outDesc.c_str(), rc);
                             return b;
                         });
        }
    }

    // +0xf8 slot 3 (0x776028 GetLastMovieFileName) through both tables.
    CompareSides(ctx, "Slot248_3", 390, world, oursVt, [&](cTSWinAnimationRecorder *obj, bool, World &) -> std::string {
        void *face248 = reinterpret_cast<uint8_t *>(obj) + 0xf8;
        cRZString *p = CallSlot<cRZString *>(face248, 3);
        return DescribePtr(p);
    });

    // AddRef / Release through all three faces (count 0 -> 1 -> 2 -> 3 -> 2 -> 1 -> 0 deleting).
    for (int faceIdx = 0; faceIdx < 3; ++faceIdx) {
        ++ctx.cases;
        std::vector<std::string> logs[2];
        std::string res[2];
        for (int side = 0; side < 2; ++side) {
            const bool ours = side == 1;
            world.Reset(400 + faceIdx);
            gW = &world;
            gLog = &logs[side];
            auto *mem = static_cast<uint8_t *>(::operator new(cTSWinAnimationRecorder::kSize));
            std::memset(mem, 0x33, cTSWinAnimationRecorder::kSize);
            gSelf = mem;
            (void)BuildWindow(ctx, mem, ours);
            void *face = mem + kFaceOff[faceIdx];
            const uint32_t r1 = CallSlot<uint32_t>(face, 1);
            const uint32_t r2 = CallSlot<uint32_t>(face, 1);
            const uint32_t r3 = CallSlot<uint32_t>(face, 1);
            const uint32_t d1 = CallSlot<uint32_t>(face, 2);
            const uint32_t d2 = CallSlot<uint32_t>(face, 2);
            difftest::FreeRecorder dr;
            const uint32_t d3 = CallSlot<uint32_t>(face, 2);
            size_t delSz = 0;
            for (size_t fi = 0; fi < dr.Count(); ++fi)
                if (dr.Pointer(fi) == mem) delSz = dr.Size(fi);
            char b[128];
            std::snprintf(b, sizeof(b), "%u,%u,%u,%u,%u,%u,del=%u", r1, r2, r3, d1, d2, d3,
                          static_cast<unsigned>(delSz));
            res[side] = b;
            gSelf = nullptr;
            gLog = nullptr;
        }
        if (res[0] != res[1]) ctx.Fail("AddRefRelease face %d: orig='%s' ours='%s'", faceIdx, res[0].c_str(), res[1].c_str());
        DiffLogs(ctx, "AddRefRelease", 400 + faceIdx, logs[0], logs[1]);
    }
}

// Adapters test: original-built object with arity-matched trap vtables on all 3 faces; calling every adapter must
// never dispatch back into its own trapped slot (zero trap hits).
DIFF_TEST(WinAnimationRecorder_Adapters, 0x7762e3)
{
    StandIns si;
    World world;
    world.Reset(500);
    gW = &world;
    gAudioCbOrig = ctx.image.At(kRvaAudioCallback);

    // Copy all three game vtables and plant traps in every forwarded slot.
    void *vt0[174], *vt248[4], *vt252[4];
    std::memcpy(vt0, shape::GameVTable(kGameVT0), sizeof(vt0));
    std::memcpy(vt248, shape::GameVTable(kGameVT248), sizeof(vt248));
    std::memcpy(vt252, shape::GameVTable(kGameVT252), sizeof(vt252));

    vt0[0] = shape::TrapFor<TrapHit>(2);   // QueryInterface
    vt0[4] = shape::TrapFor<TrapHit>(0);   // Activate
    vt0[5] = shape::TrapFor<TrapHit>(0);   // Teardown
    // Leave slot 85 untrapped when testing OnTick (which calls Hide() virtually), trap it separately below!
    vt0[155] = shape::TrapFor<TrapHit>(3); // OnMouseDown
    vt0[157] = shape::TrapFor<TrapHit>(3); // OnMouseUp
    vt0[159] = shape::TrapFor<TrapHit>(3); // OnMouseMove
    vt0[164] = shape::TrapFor<TrapHit>(1); // OnTick
    vt0[165] = shape::TrapFor<TrapHit>(2); // OnCommand
    vt0[170] = shape::TrapFor<TrapHit>(1); // DeletingDestructor
    vt0[173] = shape::TrapFor<TrapHit>(0); // Show
    vt248[3] = shape::TrapFor<TrapHit>(0); // GetLastMovieFileName
    vt252[3] = shape::TrapFor<TrapHit>(1); // DoMessage

    auto *mem = static_cast<uint8_t *>(::operator new(cTSWinAnimationRecorder::kSize));
    std::memset(mem, 0, cTSWinAnimationRecorder::kSize);
    gSelf = mem;
    auto *obj = BuildWindow(ctx, mem, false);
    shape::VTableAt(mem, 0x000) = vt0;
    shape::VTableAt(mem, 0x0f8) = vt248;
    shape::VTableAt(mem, 0x0fc) = vt252;

    gTrapHits = 0;
    void *out = nullptr;
    const bool qiOk = cTSWinAnimationRecorderAdapters::QueryInterface(obj, nullptr, 0x452294aa, &out);
    if (!qiOk || out != static_cast<cIGZMessageTarget2 *>(obj)) ctx.Fail("Adapters QI wrong result");
    cTSWinAnimationRecorderAdapters::Activate(obj, nullptr);
    cTSWinAnimationRecorderAdapters::OnMouseDown(obj, nullptr, 10, 20, 0);
    cTSWinAnimationRecorderAdapters::OnMouseMove(obj, nullptr, 15, 25, 0);
    cTSWinAnimationRecorderAdapters::OnMouseUp(obj, nullptr, 15, 25, 0);
    cTSWinAnimationRecorderAdapters::OnTick(obj, nullptr, 0);
    cTSWinAnimationRecorderAdapters::OnCommand(obj, nullptr, 0, 0);
    cTSWinAnimationRecorderAdapters::Show(obj, nullptr);
    cRZString *const lastFn = cTSWinAnimationRecorderAdapters::GetLastMovieFileName(
        static_cast<cITSWinAnimationRecorder *>(obj), nullptr);
    if (lastFn != &obj->mLastMovieFileName.value) {
        ctx.Fail("Adapters GetLastMovieFileName returned %p expected %p", lastFn, &obj->mLastMovieFileName.value);
    }
    obj->mRecording = true;
    obj->mPaused = false;
    world.msgIn.type = cTSWinAnimationRecorder::kMsgTogglePause;
    const bool dmOk =
        cTSWinAnimationRecorderAdapters::DoMessage(static_cast<cIGZMessageTarget2 *>(obj), nullptr, &world.msgIn);
    if (!dmOk || !obj->mPaused) {
        ctx.Fail("Adapters DoMessage(TogglePause) failed: ok=%u paused=%u", dmOk ? 1u : 0u, obj->mPaused ? 1u : 0u);
    }
    vt0[85] = shape::TrapFor<TrapHit>(0);
    cTSWinAnimationRecorderAdapters::Hide(obj, nullptr);
    cTSWinAnimationRecorderAdapters::Teardown(obj, nullptr);

    // DeletingDestructor with flags=0 must destroy without freeing mem; flags=1 must free mem of size kSize.
    {
        difftest::FreeRecorder fr0;
        void *r0 = cTSWinAnimationRecorderAdapters::DeletingDestructor(obj, nullptr, 0);
        if (r0 != obj || fr0.Freed(mem)) ctx.Fail("Adapters DeletingDestructor(0) freed or wrong ptr");
    }
    obj = cTSWinAnimationRecorderAdapters::Construct(mem, nullptr);
    shape::VTableAt(mem, 0x000) = vt0;
    shape::VTableAt(mem, 0x0f8) = vt248;
    shape::VTableAt(mem, 0x0fc) = vt252;
    {
        difftest::FreeRecorder fr1;
        void *r1 = cTSWinAnimationRecorderAdapters::DeletingDestructor(obj, nullptr, 1);
        size_t freedSz = 0;
        for (size_t fi = 0; fi < fr1.Count(); ++fi)
            if (fr1.Pointer(fi) == mem) freedSz = fr1.Size(fi);
        if (r1 != obj || freedSz != cTSWinAnimationRecorder::kSize) {
            ctx.Fail("Adapters DeletingDestructor(1) freedSz=%u expected=%u", static_cast<unsigned>(freedSz),
                     cTSWinAnimationRecorder::kSize);
        }
    }

    ++ctx.cases;
    if (gTrapHits != 0) ctx.Fail("Adapters test: %u virtual trap hits", gTrapHits);
    gSelf = nullptr;
}

// 0x775d72 SanitizeFileName and 0x7764a1 AudioCallback.
DIFF_TEST(WinAnimationRecorder_SanitizeAndAudio, 0x775d72)
{
    StandIns si;
    World world;
    gW = &world;
    const auto &oursVt = shape::Ours<cTSWinAnimationRecorder>(kFaceOff);

    // Test SanitizeFileName on empty, short, boundary 127/128/129/200, punctuation, whitespace, high-bit bytes.
    const std::string inputs[] = {
        "",
        "a",
        "Hello World 123!",
        "foo/bar\\baz:qux*?\"<>|",
        std::string("\t\n\r\v\f ABC09-_.\x7f\x80\xff\xfe", 20),
        std::string(127, 'a') + "!",
        std::string(128, 'b') + "c",
        std::string(129, 'd'),
        std::string(200, 'e'),
    };
    for (size_t i = 0; i < sizeof(inputs) / sizeof(inputs[0]); ++i) {
        CompareSides(ctx, "Sanitize", 600 + static_cast<uint32_t>(i), world, oursVt,
                     [&](cTSWinAnimationRecorder *obj, bool ours, World &) -> std::string {
                         rz::cRZStringMember s;
                         s.value.mString = inputs[i];
                         if (ours) obj->SanitizeFileName(&s.value);
                         else ctx.Original<void(__thiscall *)(void *, cRZString *)>(kRvaSanitize)(obj, &s.value);
                         return s.value.mString;
                     });
    }

    // Random byte strings including embedded NULs and negative chars.
    std::mt19937 rng(650);
    for (int i = 0; i < 40; ++i) {
        const size_t len = rng() % 160;
        std::string s(len, '\0');
        for (size_t j = 0; j < len; ++j) s[j] = static_cast<char>(rng() & 0xffu);
        CompareSides(ctx, "SanitizeRnd", 660 + i, world, oursVt,
                     [&](cTSWinAnimationRecorder *obj, bool ours, World &) -> std::string {
                         rz::cRZStringMember str;
                         str.value.mString = s;
                         if (ours) obj->SanitizeFileName(&str.value);
                         else ctx.Original<void(__thiscall *)(void *, cRZString *)>(kRvaSanitize)(obj, &str.value);
                         return str.value.mString;
                     });
    }

    // 0x7764a1 AudioCallback: null and non-null global recorder.
    uint8_t sampleBuf[16] = {};
    for (int hasRec = 0; hasRec <= 1; ++hasRec) {
        ++ctx.cases;
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            world.Reset(700 + hasRec);
            Name(sampleBuf, "samples");
            gW = &world;
            gLog = &logs[side];
            cTSWinAnimationRecorder::ActiveRecorder() = hasRec ? &world.recorder : nullptr;
            if (side == 0) {
                ctx.Original<void(__cdecl *)(uint32_t, uint32_t, uint32_t, uint8_t *)>(kRvaAudioCallback)(
                    0x11u, 0x222u, 0x33u, sampleBuf);
            } else {
                cTSWinAnimationRecorder::AudioCallback(0x11u, 0x222u, 0x33u, sampleBuf);
            }
            gLog = nullptr;
        }
        DiffLogs(ctx, "AudioCallback", 700 + hasRec, logs[0], logs[1]);
    }
}

// Mouse drag (0x775f38, 0x775f5e, 0x775fa7), OnTick (0x775fc0), CaptureAndUpdate (0x7762f9), UpdateReadout (0x776996),
// OnCommand (0x775e4a), PauseRecording (0x776277), ResumeRecording (0x776343), Hide (0x77602f), Show (0x776378),
// CloseWindow (0x7759de).
DIFF_TEST(WinAnimationRecorder_MouseTickCommand, 0x775fc0)
{
    StandIns si;
    World world;
    gW = &world;
    const auto &oursVt = shape::Ours<cTSWinAnimationRecorder>(kFaceOff);

    // Mouse down / move / up: capture succeeds & fails, MoveBy mutates mDragStartX/Y to check post-call restore.
    for (int capOk = 0; capOk <= 1; ++capOk) {
        for (int mutDrag = 0; mutDrag <= 1; ++mutDrag) {
            CompareSides(ctx, "MouseDrag", 800 + capOk * 2 + mutDrag, world, oursVt,
                         [&](cTSWinAnimationRecorder *obj, bool, World &w) -> std::string {
                             w.winMgr.setCaptureResult = (capOk != 0);
                             w.mutateDragInMoveBy = (mutDrag != 0);
                             const bool r1 = CallSlot<bool>(obj, 155, -17, 42, 0x1u);
                             const bool r2 = CallSlot<bool>(obj, 159, 100, -5, 0x2u);
                             const bool r3 = CallSlot<bool>(obj, 157, 100, -5, 0x0u);
                             // Second move & up after release (GetCapture != this).
                             const bool r4 = CallSlot<bool>(obj, 159, 200, 300, 0x0u);
                             const bool r5 = CallSlot<bool>(obj, 157, 200, 300, 0x0u);
                             char b[64];
                             std::snprintf(b, sizeof(b), "%u%u%u%u%u", r1, r2, r3, r4, r5);
                             return b;
                         });
        }
    }

    // OnTick (0x775fc0) + CaptureAndUpdate (0x7762f9) + UpdateReadout (0x776996):
    // Cover exact boundary (mFrameCount * 1000) / fps vs mMaxRecordingSeconds * 1000 (==, -1, +1),
    // CaptureFrame false/true, mRecording, mErrorShown, mPaused, mRecorder null/non-null, readout found/not found.
    struct TickCase {
        bool rec, err, paused, hasRec, capOk, findReadout;
        uint32_t frameIdx, fps, maxSec;
    };
    const TickCase tickCases[] = {
        {false, false, false, true, true, true, 50, 10, 1},   // not recording
        {true, true, false, true, true, true, 50, 10, 1},     // error already shown
        {true, false, false, false, true, true, 50, 10, 1},   // null recorder
        {true, false, true, true, true, true, 10, 10, 1},     // paused (UpdateReadout early-exits), exact equality
        {true, false, false, true, true, true, 10, 10, 1},    // exact equality: 10*1000/10 == 1000 -> MUST NOT hide
        {true, false, false, true, true, true, 9, 10, 1},     // below equality: 900 <= 1000
        {true, false, false, true, true, true, 11, 10, 1},    // above equality: 1100 > 1000 -> MUST hide
        {true, false, false, true, true, true, 30, 30, 1},    // 30*1000/30 == 1000 -> NOT hide
        {true, false, false, true, true, true, 31, 30, 1},    // 31*1000/30 == 1033 > 1000 -> hide
        {true, false, false, true, true, true, 19, 20, 1},    // 19000/20 == 950 <= 1000
        {true, false, false, true, true, false, 5, 10, 2},    // readout child missing
        {true, false, false, true, false, true, 5, 10, 2},    // CaptureFrame fails -> ShowError + Hide
    };
    for (size_t i = 0; i < sizeof(tickCases) / sizeof(tickCases[0]); ++i) {
        const auto &tc = tickCases[i];
        CompareSides(ctx, "OnTick", 850 + static_cast<uint32_t>(i), world, oursVt,
                     [&](cTSWinAnimationRecorder *obj, bool, World &w) -> std::string {
                         obj->mScript.Assign(reinterpret_cast<cIGZUnknown *>(&w.script));
                         obj->mRecording = tc.rec;
                         obj->mErrorShown = tc.err;
                         obj->mPaused = tc.paused;
                         obj->mMaxRecordingSeconds = tc.maxSec;
                         obj->mReadoutPrefix.value.mString = "Frame";
                         w.rootWin.findReadout = tc.findReadout;
                         w.recorder.captureResult = tc.capOk;
                         w.recorder.frameIndex = tc.frameIdx;
                         w.recorder.fps = tc.fps;
                         w.recorder.status = 1;
                         if (tc.hasRec) obj->mRecorder.Assign(&w.recorder);
                         const bool r = CallSlot<bool>(obj, 164, 0x1234u);
                         return r ? "1" : "0";
                     });
    }

    // PauseRecording (0x776277) & ResumeRecording (0x776343) across all (mRecording, mPaused, mRecorder) combos.
    for (uint32_t mask = 0; mask < 8; ++mask) {
        CompareSides(ctx, "PauseResume", 900 + mask, world, oursVt,
                     [&](cTSWinAnimationRecorder *obj, bool ours, World &w) -> std::string {
                         obj->mScript.Assign(reinterpret_cast<cIGZUnknown *>(&w.script));
                         obj->mRecording = (mask & 1u) != 0;
                         obj->mPaused = (mask & 2u) != 0;
                         if (mask & 4u) obj->mRecorder.Assign(&w.recorder);
                         if (ours) {
                             obj->PauseRecording();
                             obj->ResumeRecording();
                         } else {
                             ctx.Original<void(__thiscall *)(void *)>(kRvaPauseRec)(obj);
                             ctx.Original<void(__thiscall *)(void *)>(kRvaResumeRec)(obj);
                         }
                         return "ok";
                     });
    }

    // OnCommand (0x775e4a, slot 165): every cmd, button id, recording/paused/msgSrv combo.
    struct CmdCase {
        uint32_t cmd, id;
        bool rec, paused, hasMsgSrv;
    };
    const CmdCase cmdCases[] = {
        {0x11111111, 0x80293a3, true, false, true},
        {0x287259f6, 0x80293a3, false, false, true},
        {0x287259f6, 0x80293a3, true, false, false},
        {0x287259f6, 0x80293a3, true, false, true},
        {0x287259f6, 0x80293a4, true, false, true},
        {0x287259f6, 0x80293a4, false, false, true},
        {0x287259f6, 0x4cbde9f4, false, false, true},
        {0x287259f6, 0x4cbde9f4, true, false, true},
        {0x287259f6, 0x4cbde9f4, true, true, true},
        {0x287259f6, 0xad9123ff, false, false, true},
        {0x287259f6, 0xad9123ff, true, false, true},
        {0x287259f6, 0xad9123ff, true, true, true},
        {0x287259f6, 0xdeadbeef, true, false, true},
    };
    for (size_t i = 0; i < sizeof(cmdCases) / sizeof(cmdCases[0]); ++i) {
        const auto &cc = cmdCases[i];
        CompareSides(ctx, "OnCommand", 950 + static_cast<uint32_t>(i), world, oursVt,
                     [&](cTSWinAnimationRecorder *obj, bool, World &w) -> std::string {
                         obj->mScript.Assign(reinterpret_cast<cIGZUnknown *>(&w.script));
                         obj->mRecording = cc.rec;
                         obj->mPaused = cc.paused;
                         obj->mRecorder.Assign(&w.recorder);
                         if (!cc.hasMsgSrv) w.fw.msgSrv = nullptr;
                         const bool r = CallSlot<bool>(obj, 165, cc.cmd, cc.id);
                         return r ? "1" : "0";
                     });
    }

    // Hide (0x77602f, slot 85) and Show (0x776378, slot 173) through both vtables.
    CompareSides(ctx, "ShowAndHide", 990, world, oursVt,
                 [&](cTSWinAnimationRecorder *obj, bool, World &w) -> std::string {
                     obj->mScript.Assign(reinterpret_cast<cIGZUnknown *>(&w.script));
                     CallSlot<void>(obj, 173); // Show -> StartRecording
                     CallSlot<void>(obj, 85);  // Hide -> Hide + StopRecording(1)
                     return "ok";
                 });

    // CloseWindow (0x7759de) with mRecording 0/1, mRecorder null/non-null, warn 0/1.
    // (When mRecording && warn, StopRecording requires non-null mRecorder to query FramesPerSecond/FramesWritten.)
    for (uint32_t mask = 0; mask < 8; ++mask) {
        const bool rec = (mask & 1u) != 0;
        const bool warn = (mask & 4u) != 0;
        const bool hasRec = ((mask & 2u) != 0) || (rec && warn);
        CompareSides(ctx, "CloseWindow", 1000 + mask, world, oursVt,
                     [&](cTSWinAnimationRecorder *obj, bool ours, World &w) -> std::string {
                         obj->mScript.Assign(reinterpret_cast<cIGZUnknown *>(&w.script));
                         obj->mRecording = rec;
                         if (hasRec) obj->mRecorder.Assign(&w.recorder);
                         // Through the hooked entry, with the argument's upper bytes dirty on odd cases: the
                         // original reads the low byte only (coordinator, 2026-11-29).
                         const uint32_t arg = (warn ? 1u : 0u) | ((mask & 1u) ? 0xa5a5a500u : 0u);
                         if (ours) cTSWinAnimationRecorderAdapters::CloseWindow(obj, nullptr, arg);
                         else ctx.Original<void(__thiscall *)(void *, uint32_t)>(kRvaCloseWindow)(obj, arg);
                         return "ok";
                     });
    }
}

// 0x775a3c DoMessage (+0xfc slot 3) and 0x775bf5 ShowError.
DIFF_TEST(WinAnimationRecorder_DoMessageAndShowError, 0x775a3c)
{
    StandIns si;
    World world;
    gW = &world;
    const auto &oursVt = shape::Ours<cTSWinAnimationRecorder>(kFaceOff);

    // Every message id handled by DoMessage + unknown + QI fail.
    const uint32_t closeIds[] = {
        0x0ce5f8d7, 0x2bea2063, 0x2d0d20ad, 0x2f90ce2e, 0x4c45e476, 0x4ce93d2d, 0x6c968570,
        0x8d0d021c, 0x8d0d022a, 0x8e0e5752, 0xace5bfbe, 0xcca3d89f, 0xebf16aac, 0xec1aac03,
    };
    for (size_t i = 0; i < sizeof(closeIds) / sizeof(closeIds[0]); ++i) {
        CompareSides(ctx, "DoMsg_Close", 1100 + static_cast<uint32_t>(i), world, oursVt,
                     [&](cTSWinAnimationRecorder *obj, bool, World &w) -> std::string {
                         obj->mScript.Assign(reinterpret_cast<cIGZUnknown *>(&w.script));
                         obj->mRecording = true;
                         obj->mRecorder.Assign(&w.recorder);
                         w.msgIn.type = closeIds[i];
                         void *face252 = reinterpret_cast<uint8_t *>(obj) + 0xfc;
                         return CallSlot<bool>(face252, 3, &w.msgIn) ? "1" : "0";
                     });
    }

    // 0x2ccf4bf9: HasData1=false (warn=true), HasData1=true/data1=0 (warn=false), HasData1=true/data1=7 (warn=true).
    for (int sub = 0; sub < 3; ++sub) {
        CompareSides(ctx, "DoMsg_2ccf4bf9", 1150 + sub, world, oursVt,
                     [&](cTSWinAnimationRecorder *obj, bool, World &w) -> std::string {
                         obj->mScript.Assign(reinterpret_cast<cIGZUnknown *>(&w.script));
                         obj->mRecording = true;
                         obj->mRecorder.Assign(&w.recorder);
                         w.msgIn.type = 0x2ccf4bf9;
                         w.msgIn.hasData1 = (sub != 0);
                         w.msgIn.data1 = (sub == 2) ? 7u : 0u;
                         void *face252 = reinterpret_cast<uint8_t *>(obj) + 0xfc;
                         return CallSlot<bool>(face252, 3, &w.msgIn) ? "1" : "0";
                     });
    }

    // 0xecc0851b (pause toggle), 0xecc08534 (record toggle), 0xed6c1159 (resize / other), unknown, QI fail.
    struct MsgCase {
        bool qiOk, rec, paused;
        uint32_t type, data1;
    };
    const MsgCase msgCases[] = {
        {false, false, false, 0xecc08534, 0},
        {true, false, false, 0x12345678, 0},
        {true, false, false, 0x8d0d022b, 0},
        {true, false, false, 0xec1aac04, 0},
        {true, false, false, 0xecc0851b, 0},
        {true, true, false, 0xecc0851b, 0},
        {true, true, true, 0xecc0851b, 0},
        {true, false, false, 0xecc08534, 0},
        {true, true, false, 0xecc08534, 0},
        {true, false, false, 0xed6c1159, 0x3b6decd1},
        {true, false, false, 0xed6c1159, 0x99999999},
    };
    for (size_t i = 0; i < sizeof(msgCases) / sizeof(msgCases[0]); ++i) {
        const auto &mc = msgCases[i];
        CompareSides(ctx, "DoMsg_Ctrl", 1200 + static_cast<uint32_t>(i), world, oursVt,
                     [&](cTSWinAnimationRecorder *obj, bool, World &w) -> std::string {
                         obj->mScript.Assign(reinterpret_cast<cIGZUnknown *>(&w.script));
                         obj->mRecording = mc.rec;
                         obj->mPaused = mc.paused;
                         obj->mRecorder.Assign(&w.recorder);
                         w.msgIn.qiOk = mc.qiOk;
                         w.msgIn.type = mc.type;
                         w.msgIn.data1 = mc.data1;
                         void *face252 = reinterpret_cast<uint8_t *>(obj) + 0xfc;
                         return CallSlot<bool>(face252, 3, &w.msgIn) ? "1" : "0";
                     });
    }

    // ShowError (0x775bf5): statuses 0, 1, 2, 3, 4 (accept and cancel), 5.
    const struct {
        uint32_t status, dlgRes;
    } errCases[] = {
        {0, 0}, {1, 0}, {2, 0}, {3, 0}, {4, 0x5301814a}, {4, 0x11111111}, {5, 0},
    };
    for (size_t i = 0; i < sizeof(errCases) / sizeof(errCases[0]); ++i) {
        CompareSides(ctx, "ShowError", 1250 + static_cast<uint32_t>(i), world, oursVt,
                     [&](cTSWinAnimationRecorder *obj, bool ours, World &w) -> std::string {
                         w.recorder.status = errCases[i].status;
                         w.toolbar.dialogResult = errCases[i].dlgRes;
                         obj->mRecorder.Assign(&w.recorder);
                         if (ours) obj->ShowError();
                         else ctx.Original<void(__thiscall *)(void *)>(kRvaShowError)(obj);
                         return "ok";
                     });
    }
}

// 0x776042 Activate, 0x7763a2 Teardown, 0x776a81 Relayout.
DIFF_TEST(WinAnimationRecorder_ActivateTeardownRelayout, 0x776042)
{
    StandIns si;
    World world;
    gW = &world;
    const auto &oursVt = shape::Ours<cTSWinAnimationRecorder>(kFaceOff);

    // Activate: IsActivated true/false, readout found/missing, pauseBtn found/missing, viewSvc null/non-null,
    // reflector created/failed, pre-existing mScript / mEventReflector released before overwrite.
    for (uint32_t mask = 0; mask < 32; ++mask) {
        CompareSides(ctx, "Activate", 1300 + mask, world, oursVt,
                     [&](cTSWinAnimationRecorder *obj, bool, World &w) -> std::string {
                         if (mask & 1u) *reinterpret_cast<uint32_t *>(reinterpret_cast<uint8_t *>(obj) + 0xe8) |= 0x4000u;
                         w.rootWin.findReadout = (mask & 2u) != 0;
                         w.rootWin.findPauseBtn = (mask & 4u) != 0;
                         if (mask & 8u) w.fw.viewSvc = nullptr;
                         w.com.giveReflector = (mask & 16u) != 0;
                         if (mask == 6) {
                             obj->mScript.Assign(reinterpret_cast<cIGZUnknown *>(&w.script));
                             obj->mEventReflector.Assign(&w.oldReflector);
                         }
                         const bool r = CallSlot<bool>(obj, 4);
                         return r ? "1" : "0";
                     });
    }

    // Teardown: IsActivated false/true, all 6 control pointers, mScript, mRecording, mRecorder, mEventReflector.
    std::mt19937 rng(1400);
    for (int i = 0; i < 32; ++i) {
        const uint32_t bits = (i == 0) ? 0u : (i == 1 ? 0xfffu : (rng() | 1u));
        CompareSides(ctx, "Teardown", 1400 + i, world, oursVt,
                     [&](cTSWinAnimationRecorder *obj, bool, World &w) -> std::string {
                         if (bits & 1u) *reinterpret_cast<uint32_t *>(reinterpret_cast<uint8_t *>(obj) + 0xe8) |= 0x4000u;
                         if (bits & 2u) obj->mScript.Assign(reinterpret_cast<cIGZUnknown *>(&w.script));
                         if (bits & 4u) obj->mRecording = true;
                         if (bits & 8u) { obj->mTextEdit = &w.textEdit; w.textEdit.AddRef(); }
                         if (bits & 16u) { obj->mControl128 = &w.ctrl128; w.ctrl128.AddRef(); }
                         if (bits & 32u) { obj->mPauseButton = &w.ctrlPause; w.ctrlPause.AddRef(); }
                         if (bits & 64u) { obj->mStopButton = &w.ctrlStop; w.ctrlStop.AddRef(); }
                         if (bits & 128u) { obj->mStartButton = &w.ctrlStart; w.ctrlStart.AddRef(); }
                         if (bits & 256u) { obj->mControl158 = &w.ctrl158; w.ctrl158.AddRef(); }
                         if ((bits & 512u) || (bits & 4u)) obj->mRecorder.Assign(&w.recorder);
                         if (bits & 1024u) obj->mEventReflector.Assign(&w.reflector);
                         const bool r = CallSlot<bool>(obj, 5);
                         return r ? "1" : "0";
                     });
    }

    // Relayout (0x776a81): mScript null/non-null, mPaused false/true, every child window independently present/absent.
    std::mt19937 rrng(1500);
    for (int i = 0; i < 40; ++i) {
        const uint32_t present = (i == 0) ? 0u : (i == 1 ? 0x7ffu : (i == 2 ? 0x7ffu : rrng()));
        const bool hasScript = (i != 0);
        const bool paused = (i == 2) || ((i > 2) && ((rrng() & 1u) != 0));
        CompareSides(ctx, "Relayout", 1500 + i, world, oursVt,
                     [&](cTSWinAnimationRecorder *obj, bool ours, World &w) -> std::string {
                         obj->mPaused = paused;
                         if (hasScript) {
                             obj->mScript.Assign(reinterpret_cast<cIGZUnknown *>(&w.script));
                             if (present & (1u << 0)) w.script.Bind(0x80293a3, &w.pauseBtnWin);
                             if (present & (1u << 1)) w.script.Bind(0xad9123ff, &w.resumeBtnWin);
                             if (present & (1u << 2)) w.script.Bind(0x6c364772, &w.trWin);
                             if (present & (1u << 3)) w.script.Bind(0x6c364771, &w.topWin);
                             if (present & (1u << 4)) w.script.Bind(0x6c364773, &w.leftWin);
                             if (present & (1u << 5)) w.script.Bind(0x6c364774, &w.rightWin);
                             if (present & (1u << 6)) w.script.Bind(0x6c364775, &w.blWin);
                             if (present & (1u << 7)) w.script.Bind(0x6c364776, &w.botWin);
                             if (present & (1u << 8)) w.script.Bind(0x6c364777, &w.brWin);
                             if (present & (1u << 9)) w.script.Bind(0u, &w.rootWin);
                         }
                         if (ours) obj->Relayout();
                         else ctx.Original<void(__thiscall *)(void *)>(kRvaRelayout)(obj);
                         return "ok";
                     });
    }
}

// 0x7764b9 StartRecording and 0x77674b StopRecording (including exact signed/unsigned boundaries).
DIFF_TEST(WinAnimationRecorder_StartStopRecording, 0x7764b9)
{
    StandIns si;
    World world;
    gW = &world;
    const auto &oursVt = shape::Ours<cTSWinAnimationRecorder>(kFaceOff);

    // StartRecording: cover uiSvcMgr/dlgMgr/lotDlg null/non-null, controls null/non-null, testingSvc null/non-null,
    // maxSeconds signed boundary (-5, 0, 1, 2, 100, 0x80000000), old recorder replaced, Start fail/succeed,
    // sndEa null/non-null, stopwatch mode 0 (TSC) and mode 4 (QPC).
    struct StartCase {
        bool hasUiMgr, hasDlgMgr, hasLotDlg, hasControls, hasTestSvc, propFound, startOk, hasSndEa, hasOldRec;
        uint32_t maxSecProp;
        int32_t swMode;
    };
    const StartCase startCases[] = {
        {true, true, true, true, true, true, true, true, true, 60, 4},
        {true, true, true, true, true, true, true, true, false, 1, 0},          // boundary: 1 -> stays 1, mode 0 (TSC)
        {true, true, true, true, true, true, true, true, false, 2, 4},          // boundary: 2 -> becomes 2
        {true, true, true, true, true, true, true, true, false, 0, 4},          // boundary: 0 -> clamps to 1
        {true, true, true, true, true, true, true, true, false, 0xffffffffu, 4},// boundary: -1 (signed!) -> clamps to 1
        {true, true, true, true, true, true, true, true, false, 0x80000000u, 4},// boundary: INT_MIN -> clamps to 1
        {true, true, true, true, true, false, true, true, false, 99, 4},        // property not found
        {false, false, false, false, false, false, true, false, false, 0, 4},   // all optional services/controls null
        {true, false, false, true, true, true, false, true, false, 10, 4},      // Start fails -> ShowError + CloseWindow
        {true, true, false, true, true, true, true, false, false, 30, 4},       // lotDlg null, sndEa null
    };
    for (size_t i = 0; i < sizeof(startCases) / sizeof(startCases[0]); ++i) {
        const auto &sc = startCases[i];
        CompareSides(ctx, "StartRecording", 1600 + static_cast<uint32_t>(i), world, oursVt,
                     [&](cTSWinAnimationRecorder *obj, bool ours, World &w) -> std::string {
                         obj->mScript.Assign(reinterpret_cast<cIGZUnknown *>(&w.script));
                         obj->mStopwatch.mMode = sc.swMode;
                         obj->mStopwatch.mAccumulated = 0xdeadbeefull;
                         obj->mFrameCount = 77;
                         obj->mPaused = true;
                         obj->mErrorShown = true;
                         obj->mMaxRecordingSeconds = 42;
                         obj->mMoviesPath.value.mString = "C:\\Movies\\";
                         obj->mCaptureRect[0] = 10;
                         obj->mCaptureRect[1] = 20;
                         obj->mCaptureRect[2] = 650;
                         obj->mCaptureRect[3] = 500;
                         obj->mQualityMode = 3;
                         if (!sc.hasUiMgr) w.fw.uiSvcMgr = nullptr;
                         if (!sc.hasDlgMgr) w.uiSvcMgr.svc2 = nullptr;
                         if (!sc.hasLotDlg) w.dlgMgr.lotDlg = nullptr;
                         if (sc.hasControls) {
                             obj->mStopButton = &w.ctrlStop;
                             obj->mStartButton = &w.ctrlStart;
                             obj->mTextEdit = &w.textEdit;
                         }
                         if (!sc.hasTestSvc) w.fw.testingSvc = nullptr;
                         w.props.found = sc.propFound;
                         w.props.value = sc.maxSecProp;
                         w.recorder.startResult = sc.startOk;
                         w.recorder.status = 2;
                         if (!sc.hasSndEa) w.fw.sndEa = nullptr;
                         if (sc.hasOldRec) obj->mRecorder.Assign(&w.oldRecorder);
                         if (ours) obj->StartRecording();
                         else ctx.Original<void(__thiscall *)(void *)>(kRvaStartRec)(obj);
                         return "ok";
                     });
    }

    // StopRecording (0x77674b): cover all flags, nullness, and exact slow-FPS warning boundaries:
    // minFps = min(fps, 5), denom = max(elapsed, 1), warn iff ((framesWritten + 5) * 1000) / denom < minFps.
    struct StopCase {
        bool rec, warn, hasRec, hasControls, hasSndEa, hasMsgSrv, alreadyWarned, giveWarn, giveStop;
        uint32_t fps, framesWritten, elapsed;
    };
    const StopCase stopCases[] = {
        {false, true, false, false, false, false, false, true, true, 10, 0, 1000},     // not recording, no recorder
        {false, false, true, true, true, true, false, true, true, 10, 0, 1000},        // not recording, has recorder+controls
        {true, false, true, true, true, true, false, true, true, 10, 0, 5000},         // recording, warn=false
        {true, true, true, true, false, false, false, true, true, 10, 0, 5000},        // sndEa=null, msgSrv=null
        {true, true, true, true, true, true, true, true, true, 10, 0, 5000},           // alreadyWarned=true
        // Exact boundary: fps=10 -> minFps=5; frames=5 -> (5+5)*1000=10000; elapsed=2000 -> 10000/2000 == 5 (NOT < 5)
        {true, true, true, true, true, true, false, true, true, 10, 5, 2000},
        // One above elapsed -> 10000/2001 == 4 < 5 (WARN!)
        {true, true, true, true, true, true, false, true, true, 10, 5, 2001},
        // fps=4 (< 5, not clamped): frames=3 -> 8000; elapsed=2000 -> 4 (NOT < 4) vs elapsed=2001 -> 3 < 4 (WARN!)
        {true, true, true, true, true, true, false, true, true, 4, 3, 2000},
        {true, true, true, true, true, true, false, true, true, 4, 3, 2001},
        // fps=5 (exact clamp edge): frames=0 -> 5000; elapsed=1000 -> 5 (NOT < 5) vs elapsed=1001 -> 4 < 5 (WARN!)
        {true, true, true, true, true, true, false, true, true, 5, 0, 1000},
        {true, true, true, true, true, true, false, true, true, 5, 0, 1001},
        // fps=6 (above clamp edge, clamped to 5): frames=0 -> 5000; elapsed=1000 -> 5 (NOT < 5)
        {true, true, true, true, true, true, false, true, true, 6, 0, 1000},
        // elapsed=0 -> clamped to 1 (no div-by-zero), 5000/1=5000 >= 5
        {true, true, true, true, true, true, false, true, true, 10, 0, 0},
        // GetClassObject fails on warn message (still sets global warned=1!) and on stopped message
        {true, true, true, true, true, true, false, false, false, 10, 0, 5000},
        {true, true, true, true, true, true, false, true, false, 10, 0, 5000},
    };
    for (size_t i = 0; i < sizeof(stopCases) / sizeof(stopCases[0]); ++i) {
        const auto &sc = stopCases[i];
        CompareSides(ctx, "StopRecording", 1700 + static_cast<uint32_t>(i), world, oursVt,
                     [&](cTSWinAnimationRecorder *obj, bool ours, World &w) -> std::string {
                         obj->mScript.Assign(reinterpret_cast<cIGZUnknown *>(&w.script));
                         obj->mRecording = sc.rec;
                         obj->mPaused = true;
                         if (sc.hasRec) obj->mRecorder.Assign(&w.recorder);
                         if (sc.hasControls) {
                             obj->mStopButton = &w.ctrlStop;
                             obj->mStartButton = &w.ctrlStart;
                         }
                         if (!sc.hasSndEa) w.fw.sndEa = nullptr;
                         if (!sc.hasMsgSrv) w.fw.msgSrv = nullptr;
                         cTSWinAnimationRecorder::SlowFpsWarned() = sc.alreadyWarned;
                         w.com.giveWarnMsg = sc.giveWarn;
                         w.com.giveStopMsg = sc.giveStop;
                         w.recorder.fps = sc.fps;
                         w.recorder.framesWritten = sc.framesWritten;
                         w.elapsedAnswer = sc.elapsed;
                         // Through the hooked entry, upper bytes dirty on odd cases (low byte only is read).
                         const uint32_t arg = (sc.warn ? 1u : 0u) | ((!sc.warn || (i & 1u)) ? 0xa5a5a500u : 0u);
                         if (ours) cTSWinAnimationRecorderAdapters::StopRecording(obj, nullptr, arg);
                         else ctx.Original<void(__thiscall *)(void *, uint32_t)>(kRvaStopRec)(obj, arg);
                         return "ok";
                     });
    }
}
