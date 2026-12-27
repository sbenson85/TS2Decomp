#pragma once
// Headless GZ UI runtime environment for standalone/ui_tree.cpp (lane 261218zs).
// Wires the real framework services and all 20 standard cGZWin* COM factories with zero game-image references:
//   - cGZWinMgrW32 (0xa417445e) + cGZWinCtrlMgr (0xc2c2eb0f, cIGZUIDefaults)
//   - cGZUIScriptService (0x5a356e15) + cGZScriptTerp + cGZScriptVocab + cGZScriptableControlSet + cGZLegacyControl
//   - LoadUIScript + cGZPersistResourceManager + cGZDBSegmentPackedFile
//   - cGZPropertyManagerString + cGZMessageServer + cGZMessageServer2 + nGZCommandParser::cBaseParser
// Minimal stand-ins are used only for the headless framework shell, Win32 HWND face, graphic color-conversion
// surface (no D3D9 device), and cheat-system wrapper around the real nGZCommandParser::cBaseParser.

#include "gz/LoadUIScript.h"
#include "gz/cBaseParser.h"
#include "gz/cGZBuffer.h"
#include "gz/cGZDBSegmentPackedFile.h"
#include "gz/cGZGraphicSystem.h"
#include "gz/cGZLegacyControl.h"
#include "gz/cGZMessageServer.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZPersistBinaryReader.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cGZScriptTerp.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZUIScriptService.h"
#include "gz/cGZWin.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZApp.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "gz/cIGZSystemService.h"
#include "gz/cIGZWin.h"
#include "gz/cRZCursor.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cITSCheatSystemStub.h"
#include "rz/MiscHelpersB.h"
#include "rz/RZCOMDllDirectorShape.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/cRZCallbackSystemService.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZString.h"
#include "rz/cRZThread.h"
#include "ui/cGZWinBMP.h"
#include "ui/cGZWinBtn.h"
#include "ui/cGZWinCombo.h"
#include "ui/cGZWinDragAndDropManager.h"
#include "ui/cGZWinFlatRect.h"
#include "ui/cGZWinFolders.h"
#include "ui/cGZWinGen.h"
#include "ui/cGZWinLineInput.h"
#include "ui/cGZWinListBox.h"
#include "ui/cGZWinMsgBox.h"
#include "ui/cGZWinOptGrp.h"
#include "ui/cGZWinOutline.h"
#include "ui/cGZWinPieMenu.h"
#include "ui/cGZWinScrollbar.h"
#include "ui/cGZWinScrollbar2.h"
#include "ui/cGZWinSlider.h"
#include "ui/cGZWinSpinner.h"
#include "ui/cGZWinText.h"
#include "ui/cGZWinTextEdit.h"
#include "ui/cGZWinToolTipMgr.h"
#include "ui/cGZWinTreeView.h"

#include <windows.h>
#undef GetCharWidth
#undef DrawText

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <set>
#include <string>
#include <vector>

// Cached service pointer cells cleared on runtime shutdown (defined in standalone/owned_statics.cpp and ui_tree.cpp).
TS2_OWNED_STATIC(cIGZMessageServer *, 10f5198);
TS2_OWNED_STATIC(void *, 10f51ac);
TS2_OWNED_STATIC(void *, 10f51b0);

namespace uitree {

inline uint8_t (&DefaultCallbackThreadStorage())[0x50] { return ts2_rva_10f59e8; }

inline void ResetCachedServices()
{
    cIGZMessageServer *&msgServer = ts2_rva_10f5198;
    void *&msgServer2 = ts2_rva_10f519c;
    ifaces::cIGZGraphicSystem *&graphics = ts2_rva_10f51a4;
    void *&winMgr = ts2_rva_10f51ac;
    void *&uiDefaults = ts2_rva_10f51b0;
    void *&cheatSystem = ts2_rva_10faf68;
    cIGZPropertyManagerString *&settings = ts2_rva_10fb348;
    int &settingsGuard = ts2_rva_10fb34c;
    msgServer = nullptr;
    msgServer2 = nullptr;
    graphics = nullptr;
    winMgr = nullptr;
    uiDefaults = nullptr;
    cheatSystem = nullptr;
    settings = nullptr;
    settingsGuard = 0;
}

[[noreturn]] inline void Unexpected(const char *who, const char *what)
{
    std::fprintf(stderr, "ui_tree: unexpected %s call: %s\n", who, what);
    std::abort();
}

// Deterministic fixed-width headless font stand-in (8x12 px) registered as cGZWinCtrlMgr::kDefaultFont ("main9")
// so controls like cGZWinTreeView and cGZWinText can measure text deterministically without loading OS font files.
class FontStandIn : public cIGZFont {
public:
    static constexpr uint32_t kCharWidth = 8;
    static constexpr uint32_t kLineHeight = 12;

    bool QueryInterface(uint32_t iid, void **ppv) override
    {
        if (!ppv) return false;
        if (iid == 1 || iid == cIGZFont::kIid) {
            *ppv = static_cast<cIGZFont *>(this);
            return true;
        }
        *ppv = nullptr;
        return false;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool Load() override { return true; }
    bool Unload() override { return true; }
    void GetFamily(cIGZString *out) override
    {
        if (out) out->FromChar("main9");
    }
    bool HasStyle(uint32_t) override { return false; }
    uint32_t GetStyle() override { return 0; }
    void SetStyle(uint32_t, bool) override {}
    uint32_t GetGroup() override { return 1; }
    uint32_t GetSize() override { return kLineHeight; }
    bool SetSize(uint32_t) override { return true; }
    uint32_t GetColour() override { return 0xffffffffu; }
    uint32_t GetShadowColour() override { return 0xff000000u; }
    void SetColours(uint32_t, uint32_t) override {}
    uint32_t GetQuality() override { return 0; }
    void SetQuality(uint32_t) override {}
    float GetGamma() override { return 1.0f; }
    void SetGamma(float) override {}
    float GetContrast() override { return 0.0f; }
    void SetContrast(float) override {}
    void GetPath(cIGZString *out) override
    {
        if (out) out->FromChar("");
    }
    void SetPath(const cIGZString *) override {}
    bool GetEncoding(uint32_t *out) override
    {
        if (out) *out = 1;
        return true;
    }
    bool SetEncoding(int32_t) override { return true; }
    bool SupportsEncoding(uint32_t) override { return true; }
    bool IsUnicodeGroup(uint32_t group) override { return group == 2; }
    bool HasGlyphs(const void *, uint32_t) override { return true; }
    bool CacheGlyphs(const void *, uint32_t) override { return true; }
    void GetScale(float *x, float *y) override
    {
        if (x) *x = 1.0f;
        if (y) *y = 1.0f;
    }
    void SetScale(float, float) override {}
    void GetAdvanceScale(float *x, float *y) override
    {
        if (x) *x = 1.0f;
        if (y) *y = 1.0f;
    }
    void SetAdvanceScale(float, float) override {}
    void GetSpacing(int32_t *x, int32_t *y) override
    {
        if (x) *x = 0;
        if (y) *y = 0;
    }
    void SetSpacing(int32_t, int32_t) override {}
    int32_t GetLineSpacing() override { return static_cast<int32_t>(kLineHeight); }
    int32_t GetCharWidth(const void *, uint32_t) override { return static_cast<int32_t>(kCharWidth); }
    uint32_t GetLineHeight(uint32_t, uint32_t) override { return kLineHeight; }
    int32_t GetAscent() override { return 10; }
    int32_t GetDescent() override { return 2; }
    int32_t GetCharAdvance(const void *, uint32_t) override { return static_cast<int32_t>(kCharWidth); }
    uint32_t BreakLine(const void *, uint32_t length, uint32_t maxWidth, uint32_t *width, uint32_t) override
    {
        const uint32_t maxChars = maxWidth / kCharWidth;
        const uint32_t fit = maxChars < length ? (maxChars ? maxChars : 1u) : length;
        if (width) *width = fit * kCharWidth;
        return fit;
    }
    uint32_t FitChars(const void *, uint32_t length, uint32_t width, uint32_t *used) override
    {
        const uint32_t fit = (std::min)(length, width / kCharWidth);
        if (used) *used = fit * kCharWidth;
        return fit;
    }
    uint32_t WrapLines(const void *, uint32_t length, uint32_t width, uint8_t, uint8_t *overflow) override
    {
        if (overflow) *overflow = 0;
        const uint32_t perLine = (std::max)(1u, width / kCharWidth);
        return length ? (length + perLine - 1u) / perLine : 1u;
    }
    uint32_t CountLines(const void *text, uint32_t length, uint32_t width) override
    {
        uint8_t ov = 0;
        return WrapLines(text, length, width, 0, &ov);
    }
    uint32_t WidthForLines(const void *, uint32_t length, uint32_t) override { return length * kCharWidth; }
    bool FitRect(const void *, uint32_t length, cGZRect *r, int32_t, int32_t, int32_t) override
    {
        if (r) {
            r->right = r->left + static_cast<int32_t>(length * kCharWidth);
            r->bottom = r->top + static_cast<int32_t>(kLineHeight);
        }
        return true;
    }
    void MeasureRect(const void *, uint32_t length, cGZRect *r, bool, bool) override
    {
        if (r) {
            r->right = r->left + static_cast<int32_t>(length * kCharWidth);
            r->bottom = r->top + static_cast<int32_t>(kLineHeight);
        }
    }
    void GetExtent(const void *, uint32_t length, cGZRect *r) override
    {
        if (r) {
            r->left = 0;
            r->top = 0;
            r->right = static_cast<int32_t>(length * kCharWidth);
            r->bottom = static_cast<int32_t>(kLineHeight);
        }
    }
    uint32_t GetWidth(const void *, uint32_t length) override { return length * kCharWidth; }
    uint32_t GetTrimmedWidth(const void *, uint32_t length, uint32_t *used) override
    {
        if (used) *used = length;
        return length * kCharWidth;
    }
    uint32_t ClipText(cIGZString *text, const cIGZString *, const cGZRect *, bool) override
    {
        return text ? text->Strlen() : 0;
    }
    bool DrawText(cIGZBuffer *, int32_t, int32_t, const void *, uint32_t, uint32_t, uint32_t, const cGZRect *,
                  int32_t *) override
    {
        return true;
    }
    bool DrawBox(cIGZBuffer *, const cGZRect *, const void *, uint32_t, uint32_t, uint32_t, uint32_t, const cGZRect *,
                 int32_t *) override
    {
        return true;
    }
    cIGZFontRenderer *GetRenderer() override { return nullptr; }
    void SetRenderer(cIGZFontRenderer *) override {}
    bool BeginDraw(cIGZBuffer *) override { return true; }
    bool EndDraw(cIGZBuffer *) override { return true; }
    int32_t GetCharBearing(const void *, uint32_t) override { return 0; }
    bool WrapText(cIGZString *, const cIGZString *, const cGZRect *) override { return true; }
    cGZFontGlyphCache *GetGlyphCache() override { return nullptr; }
    cGZFontCachedGlyph *FindGlyph(uint32_t) override { return nullptr; }
    cGZFontCachedGlyph *MakeGlyph(uint32_t, cGZFontGlyphCache *) override { return nullptr; }
    bool PlaceBitmap(cGZFontGlyphCache *, cGZFontCachedGlyph *, uint32_t, uint32_t, const uint8_t *, uint32_t,
                     uint32_t, uint32_t, uint32_t) override
    {
        return true;
    }
    bool GrowCache(cGZFontGlyphCache *, uint32_t, uint32_t) override { return true; }
};

// Headless graphic system stand-in: provides 32-bit ARGB color conversion and null canvas for cGZWinMgrW32::Init,
// cGZWinCtrlMgr::Init, and cGZLegacyHandlers* without standing up Direct3D9.
class GraphicSystemStandIn : public nGZGraphic4::cIGZGraphicSystem, public cIGZSystemService {
public:
    bool QueryInterface(uint32_t iid, void **ppv) override
    {
        if (!ppv) return false;
        if (iid == nGZGraphic4::cIGZGraphicSystem::kIid || iid == 1) {
            *ppv = static_cast<nGZGraphic4::cIGZGraphicSystem *>(this);
            return true;
        }
        if (iid == cIGZSystemService::kIID) {
            *ppv = static_cast<cIGZSystemService *>(this);
            return true;
        }
        *ppv = nullptr;
        return false;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }

    // cIGZSystemService
    uint32_t GetServiceID() override { return nGZGraphic4::cGZGraphicSystem::kServiceId; }
    void SetServiceID(uint32_t) override {}
    int32_t GetServicePriority() override { return 0; }
    bool IsServiceRunning() override { return mRunning; }
    void SetServiceRunning(bool running) override { mRunning = running; }
    bool Init() override { return true; }
    bool Shutdown() override { return true; }
    bool OnTick(uint32_t) override { return true; }
    bool OnIdle(uint32_t) override { return true; }
    int32_t GetServiceTickPriority() override { return 0; }

    // cIGZGraphicSystem (used by cGZWinMgrW32, cGZWinCtrlMgr, cGZLegacyHandlers, cGZWin* controls)
    uint32_t CreateBuffer(void **out) override
    {
        if (!out) return 0;
        cIGZBuffer *const buf = cGZBuffer::Create();
        if (!buf) {
            *out = nullptr;
            return 0;
        }
        buf->AddRef();
        *out = buf;
        return 1;
    }
    uint32_t CreateBufferAs(uint32_t iid, void **out) override
    {
        if (!out) return 0;
        cIGZBuffer *const buf = cGZBuffer::Create();
        if (!buf) {
            *out = nullptr;
            return 0;
        }
        const bool ok = buf->QueryInterface(iid, out);
        if (!ok) {
            buf->AddRef();
            buf->Release();
            *out = nullptr;
        }
        return ok ? 1u : 0u;
    }
    bool IsForceSystemRAMSurfaces() override { return false; }
    void SetForceSystemRAMSurfaces(bool) override {}
    cIGZUnknown *ScreenBuffer() override { return nullptr; }
    cIGZBuffer *ActiveDrawBuffer() override { return nullptr; }
    cGZColorType *GetScreenColorType(cGZColorType *out) override
    {
        if (out) {
            out->format = 8; // 32-bit ARGB
            out->bits = 32;
        }
        return out;
    }
    nGZGraphic4::cGZGraphicSystemMetrics *GetScreenMetrics(nGZGraphic4::cGZGraphicSystemMetrics *out) override
    {
        if (out) *out = {};
        return out;
    }
    nGZGraphic4::cGZGraphicSystemMetrics *GetGameMetrics(nGZGraphic4::cGZGraphicSystemMetrics *out) override
    {
        if (out) *out = {};
        return out;
    }
    bool IsFullscreen() override { return false; }
    bool Unused13() override { return false; }
    cIGZUnknown *GetCanvas() override { return nullptr; }
    bool Unused15(uint32_t, uint32_t) override { return true; }
    uint32_t Unused16(uint32_t value) override { return value; }
    bool Unused17() override { return false; }
    bool BeginModal() override { return true; }
    bool EndModal() override { return true; }
    bool IsWindowActive() override { return false; }
    int ShowMessageBox(cIGZString *, cIGZString *) override { return 0; }
    uint32_t Unused22(uint32_t) override { return 0; }
    uint32_t Unused23(uint32_t) override { return 0; }
    uint32_t Unused24(uint32_t, uint32_t) override { return 0; }
    void Unused25() override {}
    bool GetScale(uint32_t *x, uint32_t *y) override
    {
        if (x) *x = 1;
        if (y) *y = 1;
        return true;
    }
    uint32_t Unused27() override { return 0; }
    bool Unused28(uint32_t, uint32_t, uint32_t) override { return true; }
    bool Unused29(uint32_t, uint32_t) override { return true; }
    uint32_t ShowCursor(uint32_t) override { return 0; }
    void SetCursor(void *, int32_t, int32_t) override {}
    bool UseSystemCursor() override { return true; }
    bool GetCursorPosition(int32_t *x, int32_t *y) override
    {
        if (x) *x = 0;
        if (y) *y = 0;
        return false;
    }
    uint32_t ConvertRGBToNative(uint8_t r, uint8_t g, uint8_t b) override
    {
        return 0xff000000u | (uint32_t(r) << 16) | (uint32_t(g) << 8) | uint32_t(b);
    }
    bool ConvertRGBToNativeAt(uint32_t *out, uint8_t r, uint8_t g, uint8_t b) override
    {
        if (out) *out = ConvertRGBToNative(r, g, b);
        return true;
    }
    bool ConvertNativeToRGB(uint32_t value, uint8_t *r, uint8_t *g, uint8_t *b) override
    {
        if (r) *r = static_cast<uint8_t>((value >> 16) & 0xffu);
        if (g) *g = static_cast<uint8_t>((value >> 8) & 0xffu);
        if (b) *b = static_cast<uint8_t>(value & 0xffu);
        return true;
    }
    void Unused37(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) override {}
    void Unused38(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) override {}
    void Unused39(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) override {}
    void Unused40(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) override {}
    void Unused41(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) override {}
    void Unused42(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) override {}
    void Unused43(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) override {}
    void Unused44(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) override {}
    void Unused45(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) override {}
    void Unused46(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) override {}
    void Unused47(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) override {}
    void Unused48(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) override {}
    void Unused49(uint32_t) override {}
    float *GetRate50(float *out) override
    {
        if (out) *out = 60.0f;
        return out;
    }
    float *GetRate51(float *out) override
    {
        if (out) *out = 60.0f;
        return out;
    }
    float *GetRate52(float *out) override
    {
        if (out) *out = 60.0f;
        return out;
    }
    void SetSettings(const nGZGraphic4::cGZGraphicSystemSettings *) override {}
    void Unused54(uint32_t) override {}
    void SetFullscreen(bool) override {}
    void Unused56(uint32_t) override {}
    void Unused57(uint32_t) override {}
    uint32_t Unused58() override { return 0; }
    uint32_t Unused59() override { return 0; }
    uint32_t Unused60() override { return 0; }
    void Unused61(uint32_t) override {}
    void Unused62(uint32_t) override {}
    void Unused63(uint32_t) override {}
    void Unused64(uint32_t) override {}
    void Unused65() override {}
    void Unused66() override {}
    void Unused67() override {}
    void Unused68() override {}

private:
    bool mRunning = false;
};

// Headless deterministic callback service stand-in (service 0xa76c78e7 / iid 0x276c784b) for cRZCallbackTimer
// (used by cGZWinTextEdit caret blink, cGZWinBtn, cGZWinScrollbar2): assigns timer ids without spawning threads.
class CallbackThreadStandIn : public cIGZCallbackThread {
public:
    bool QueryInterface(uint32_t iid, void **ppv) override
    {
        if (!ppv) return false;
        if (iid == 1 || iid == 0x276c784b) {
            *ppv = this;
            return true;
        }
        *ppv = nullptr;
        return false;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t AddCallback(Callback, void *, uint32_t, bool, bool) override { return ++mNextId; }
    bool RemoveCallback(uint32_t id) override { return id != 0; }
    bool SetPriority(int32_t level) override
    {
        mPriority = level;
        return true;
    }
    int32_t GetPriority() override { return mPriority; }
    uint32_t GetThreadId() override { return 0; }

private:
    uint32_t mNextId = 0;
    int32_t mPriority = 0;
};

class CallbackServiceStandIn : public cIGZCallbackSystemService, public cIGZSystemService {
public:
    bool QueryInterface(uint32_t iid, void **ppv) override
    {
        if (!ppv) return false;
        if (iid == cIGZCallbackSystemService::kIid || iid == 1) {
            *ppv = static_cast<cIGZCallbackSystemService *>(this);
            return true;
        }
        if (iid == cIGZSystemService::kIID) {
            *ppv = static_cast<cIGZSystemService *>(this);
            return true;
        }
        *ppv = nullptr;
        return false;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }

    // Note: cIGZCallbackSystemService::GetCallbackThread() declares cRZCallbackThread * (whose primary base at
    // offset 0 is cIGZCallbackThread). The sole caller in this program (cRZCallbackTimer::SetUseService,
    // src/rz/cRZCallbackTimer.size.cpp:171) converts the returned pointer immediately to cIGZCallbackThread * and
    // dispatches only through cIGZCallbackThread virtual slots.
    cRZCallbackThread *GetCallbackThread() override
    {
        return reinterpret_cast<cRZCallbackThread *>(static_cast<cIGZCallbackThread *>(mThread));
    }
    void SetThread(CallbackThreadStandIn *thread) { mThread = thread; }

    uint32_t GetServiceID() override { return cRZCallbackSystemService::kServiceId; }
    void SetServiceID(uint32_t) override {}
    int32_t GetServicePriority() override { return cRZCallbackSystemService::kPriority; }
    bool IsServiceRunning() override { return mRunning; }
    void SetServiceRunning(bool running) override { mRunning = running; }
    bool Init() override { return true; }
    bool Shutdown() override { return true; }
    bool OnTick(uint32_t) override { return true; }
    bool OnIdle(uint32_t) override { return true; }
    int32_t GetServiceTickPriority() override { return 0; }

private:
    CallbackThreadStandIn *mThread = nullptr;
    bool mRunning = false;
};

// Cheat system stand-in wrapping the real nGZCommandParser::cBaseParser for LoadUIScript::EvaluateWindowCondition.
class CheatSystemStandIn : public ifaces::cITSCheatSystemStub<CheatSystemStandIn>, public cIGZSystemService {
public:
    static constexpr uint32_t kServiceId = 0x2a4915ea;
    static constexpr uint32_t kIid = 0x4a490e00;

    [[noreturn]] void Unasked(const char *iface, const char *slot) const { Unexpected(iface, slot); }

    bool QueryInterface(uint32_t iid, void **ppv) override
    {
        if (!ppv) return false;
        if (iid == kIid || iid == 1) {
            *ppv = static_cast<ifaces::cITSCheatSystem *>(this);
            return true;
        }
        if (iid == cIGZSystemService::kIID) {
            *ppv = static_cast<cIGZSystemService *>(this);
            return true;
        }
        *ppv = nullptr;
        return false;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }

    void *GetCommandParser() override { return static_cast<nGZCommandParser::cIBaseParser *>(&mParser); }

    // cIGZSystemService
    uint32_t GetServiceID() override { return kServiceId; }
    void SetServiceID(uint32_t) override {}
    int32_t GetServicePriority() override { return 0; }
    bool IsServiceRunning() override { return mRunning; }
    void SetServiceRunning(bool running) override { mRunning = running; }
    bool Init() override { return true; }
    bool Shutdown() override { return true; }
    bool OnTick(uint32_t) override { return true; }
    bool OnIdle(uint32_t) override { return true; }
    int32_t GetServiceTickPriority() override { return 0; }

private:
    nGZCommandParser::cBaseParser mParser;
    bool mRunning = false;
};

// Headless Win32 framework face (cIGZFrameWorkW32, 0x23ea70a1): returns null HWND.
class WindowFace : public cIGZFrameWorkW32 {
public:
    static constexpr uint32_t kIID = 0x23ea70a1;

    bool QueryInterface(uint32_t iid, void **ppv) override
    {
        if (!ppv || iid != kIID) return false;
        *ppv = this;
        return true;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    cIGZFrameWork *AsIGZFrameWork() override { return nullptr; }
    void *GetWindowsInstance() override { return ::GetModuleHandleA(nullptr); }
    void *GetMainHWND() override { return nullptr; }
    void SetMainHWND(void *) override {}
};

// COM registry backed by the real root COM director, recording any unimplemented class IDs asked for.
class ComRegistry : public cIGZCOM {
public:
    bool QueryInterface(uint32_t, void **ppv) override
    {
        if (ppv) *ppv = nullptr;
        return false;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t GetClassObject(uint32_t classId, uint32_t iid, void **ppv) override
    {
        const bool ok = GetCOMDirector()->GetClassObject(classId, iid, ppv);
        // cGZUIScriptService::BeginCompile probes COM for built-in markup tag ids 1..5 (children, /children, define,
        // name, val) under cIGZScriptableControl::kIID before handling them as structural tags; those are not missing.
        const bool isMarkupTag = iid == cIGZScriptableControl::kIID && classId >= 1 && classId <= 5;
        if (!ok && !isMarkupTag) {
            mMissingClasses.insert(classId);
            mMissingPairs.insert({classId, iid});
        }
        return ok;
    }
    cIGZFrameWork *FrameWork() override { Unexpected("COM", "FrameWork"); }
    bool AddLibrary(const cIGZString &) override { Unexpected("COM", "AddLibrary"); }
    void FreeUnusedLibraries() override { Unexpected("COM", "FreeUnusedLibraries"); }
    bool CreateGuid(uint32_t *) override { Unexpected("COM", "CreateGuid"); }
    bool CreateGuids(uint32_t *, uint32_t) override { Unexpected("COM", "CreateGuids"); }
    bool RealInit() override { Unexpected("COM", "RealInit"); }
    void RealShutdown() override { Unexpected("COM", "RealShutdown"); }
    void SetServiceRunning(bool) override { Unexpected("COM", "SetServiceRunning"); }
    uint32_t EnumerateLibraries(LibraryCallback, void *) override { Unexpected("COM", "EnumerateLibraries"); }
    uint32_t EnumerateLibrariesToArray(void **, uint32_t *) override { Unexpected("COM", "EnumerateLibrariesToArray"); }

    const std::set<uint32_t> &MissingClasses() const { return mMissingClasses; }
    const std::set<std::pair<uint32_t, uint32_t>> &MissingPairs() const { return mMissingPairs; }
    void ClearMissingClasses()
    {
        mMissingClasses.clear();
        mMissingPairs.clear();
    }

private:
    std::set<uint32_t> mMissingClasses;
    std::set<std::pair<uint32_t, uint32_t>> mMissingPairs;
};

class AppStandIn : public cIGZApp {
public:
    bool QueryInterface(uint32_t, void **ppv) override
    {
        if (ppv) *ppv = nullptr;
        return false;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    cIGZSystemService *AsIGZSystemService() override { Unexpected("App", "AsIGZSystemService"); }
    bool AddApplicationService(cIGZSystemService *) override { Unexpected("App", "AddApplicationService"); }
    const char *ModuleName() override { Unexpected("App", "ModuleName"); }
    bool PreFrameworkInit() override { Unexpected("App", "PreFrameworkInit"); }
    bool PostFrameworkInit() override { Unexpected("App", "PostFrameworkInit"); }
    bool GZRun() override { Unexpected("App", "GZRun"); }
    bool PreFrameworkShutdown() override { Unexpected("App", "PreFrameworkShutdown"); }
    cIGZFrameWork *Framework() override { Unexpected("App", "Framework"); }
    bool AddDynamicLibrariesHere() override { Unexpected("App", "AddDynamicLibrariesHere"); }
    bool AddCOMDirectorsHere() override { Unexpected("App", "AddCOMDirectorsHere"); }
    bool AddApplicationServicesHere() override { Unexpected("App", "AddApplicationServicesHere"); }
    bool LoadRegistry() override { Unexpected("App", "LoadRegistry"); }
};

class UiFramework : public cIGZFrameWork {
public:
    bool QueryInterface(uint32_t iid, void **ppv) override
    {
        if (!ppv) return false;
        *ppv = nullptr;
        return mWindowFace.QueryInterface(iid, ppv);
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool AddSystemService(cIGZSystemService *service) override
    {
        if (!service || Find(service->GetServiceID())) return false;
        service->AddRef();
        mServices.push_back(service);
        return true;
    }
    bool RemoveSystemService(cIGZSystemService *service) override
    {
        const auto it = std::find(mServices.begin(), mServices.end(), service);
        if (it == mServices.end()) return false;
        mServices.erase(it);
        service->Release();
        return true;
    }
    bool GetSystemService(uint32_t serviceId, uint32_t iid, void **ppv) override
    {
        if (!ppv) return false;
        *ppv = nullptr;
        cIGZSystemService *const service = Find(serviceId);
        return service && service->QueryInterface(iid, ppv);
    }
    bool EnumSystemServices(cIGZUnknownEnumerator *, uint32_t, uint32_t) override
    {
        Unexpected("Framework", "EnumSystemServices");
    }
    bool AddHook(cIGZFrameWorkHooks *) override { return true; }
    bool RemoveHook(cIGZFrameWorkHooks *) override { return true; }
    bool AddToTick(cIGZSystemService *) override { return true; }
    bool RemoveFromTick(cIGZSystemService *) override { return true; }
    bool AddToOnIdle(cIGZSystemService *) override { return true; }
    bool RemoveFromOnIdle(cIGZSystemService *) override { return true; }
    uint32_t GetOnIdleInterval() override { return 0; }
    void SetOnIdleInterval(int32_t) override {}
    void OnTick(uint32_t) override {}
    void OnIdle() override {}
    uint8_t IsTickEnabled() override { return 0; }
    void ToggleTick(uint32_t) override {}
    void Quit(int32_t) override { Unexpected("Framework", "Quit"); }
    void AbortiveQuit(int32_t) override { Unexpected("Framework", "AbortiveQuit"); }
    cIGZCmdLine *CommandLine() override { return &mCommandLine; }
    uint8_t IsInstall() override { return 0; }
    cIGZCOM *GetCOMObject() override { return &mCom; }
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
    cIGZApp *Application() override { return &mApp; }
    void ReportException(const char *) override { Unexpected("Framework", "ReportException"); }
    void *ExceptionNotificationObj() override { return nullptr; }

    ComRegistry &Com() { return mCom; }
    const std::vector<cIGZSystemService *> &Services() const { return mServices; }

private:
    cIGZSystemService *Find(uint32_t serviceId) const
    {
        for (cIGZSystemService *s : mServices)
            if (s->GetServiceID() == serviceId) return s;
        return nullptr;
    }

    WindowFace mWindowFace;
    ComRegistry mCom;
    AppStandIn mApp;
    cRZCmdLine mCommandLine;
    std::vector<cIGZSystemService *> mServices;
};

// Typed COM factories for the 20 standard cGZWin* controls and script runtime classes.
template <class T> void *__cdecl MakeWin() { return static_cast<cIGZUnknown *>(static_cast<cGZWin *>(new T)); }
inline void *__cdecl MakeWinBtn() { return static_cast<cIGZUnknown *>(static_cast<cIGZWinBtn *>(new cGZWinBtn)); }
inline void *__cdecl MakeWinBMP() { return static_cast<cIGZUnknown *>(static_cast<cGZWin *>(cGZWinBMP::Create())); }
inline void *__cdecl MakeWinCombo() { return static_cast<cIGZUnknown *>(static_cast<cGZWin *>(cGZWinCombo::Create())); }
inline void *__cdecl MakeWinFlatRect()
{
    return static_cast<cIGZUnknown *>(static_cast<cGZWin *>(cGZWinFlatRect::Create()));
}
inline void *__cdecl MakeWinListBox()
{
    return static_cast<cIGZUnknown *>(static_cast<cGZWin *>(cGZWinListBox::Create()));
}
inline void *__cdecl MakeWinTextEdit()
{
    return static_cast<cIGZUnknown *>(static_cast<cGZWin *>(cGZWinTextEdit::Create()));
}
inline void *__cdecl MakeBaseParser() { return static_cast<cIGZUnknown *>(new nGZCommandParser::cBaseParser); }
inline void *__cdecl MakeLegacyControl() { return cGZLegacyControl::Create(); }

inline void RegisterUiClasses()
{
    using Factory = void *(__cdecl *)();
    struct Entry {
        uint32_t clsid;
        Factory factory;
    };
    static const Entry kClasses[] = {
        // Script runtime + legacy control
        {cGZScriptTerp::kClassId, reinterpret_cast<Factory>(&cGZScriptTerp::Create)},
        {cGZScriptVocab::kClassId, reinterpret_cast<Factory>(&cGZScriptVocab::Create)},
        {cGZScriptableControlSet::kClassId, reinterpret_cast<Factory>(&cGZScriptableControlSet::Create)},
        {cGZLegacyControl::kClassId, &MakeLegacyControl},
        {0xfa3562fb, reinterpret_cast<Factory>(&cGZUIScriptService::Create)},
        // All 20 standard cGZWin* controls
        {0xe2ba00ee, &MakeWin<cGZWin>},                                                        // GZWin
        {0x4386d516, &MakeWin<cGZWinGen>},                                                     // GZWinGen
        {0x22ecfc47, &MakeWinBtn},                                                             // GZWinBtn
        {0x00000592, &MakeWin<cGZWinText>},                                                    // GZWinText
        {0x231a1c58, &MakeWinTextEdit},                                                        // GZWinTextEdit
        {0xc2afa76e, &MakeWinFlatRect},                                                        // GZWinFlatRect
        {0x82fe68c4, &MakeWinBMP},                                                             // GZWinBMP
        {0x61325a2e, reinterpret_cast<Factory>(&cGZWinScrollbar::Create)},                     // GZWinScrollbar
        {0x4b42da5d, &MakeWin<cGZWinScrollbar2>},                                              // GZWinScrollbar2
        {0x21325208, &MakeWin<cGZWinSlider>},                                                  // GZWinSlider
        {0x612ce0c4, reinterpret_cast<Factory>(&cGZWinSpinner::Create)},                       // GZWinSpinner
        {0x00000598, &MakeWinListBox},                                                         // GZWinListBox
        {0x0000059b, &MakeWinCombo},                                                           // GZWinCombo
        {0x21335c5a, reinterpret_cast<Factory>(&cGZWinLineInput::Create)},                     // GZWinLineInput
        {0xa1336cc1, reinterpret_cast<Factory>(&cGZWinOptGrp::Create)},                        // GZWinOptGrp
        {0x4303e5b6, reinterpret_cast<Factory>(&cGZWinOutline::Create)},                       // GZWinOutline
        {0x078e8055, reinterpret_cast<Factory>(&cGZWinFolders::Create)},                       // GZWinFolders
        {0x3ae8bae1, reinterpret_cast<Factory>(&cGZWinTreeView::Create)},                      // GZWinTreeView
        {0x00000593, &MakeWin<cGZWinMsgBox>},                                                  // GZWinMsgBox
        {0x86cb8b28, reinterpret_cast<Factory>(&cGZWinPieMenu::Create)},                       // GZWinPieMenu
        // UI managers & persistence / parser helpers
        {0x22c010ce, reinterpret_cast<Factory>(&cGZWinToolTipMgr::Create)},
        {cGZWinDragAndDropManager::kClassId, reinterpret_cast<Factory>(&cGZWinDragAndDropManager::Create)},
        {cGZWinCtrlMgr::kServiceId, reinterpret_cast<Factory>(&cGZWinCtrlMgr::Create)},
        {cGZWinMgrW32::kClassId, reinterpret_cast<Factory>(&cGZWinMgrW32::Create)},
        {cGZBuffer::kClassId, reinterpret_cast<Factory>(&cGZBuffer::Create)},
        {0xeaaad987, &MakeBaseParser},
        {0x5b101e6b, +[]() -> void * { return static_cast<cIGZUnknown *>(new (std::nothrow) cGZPersistBinaryReader); }},
    };
    rz::cGZCOMDirector *const director = GetCOMDirector();
    for (const Entry &e : kClasses) director->AddCls(e.clsid, reinterpret_cast<void *>(e.factory));
}

// Complete headless UI runtime: starts services in dependency order, mounts ui.package read-only, and shuts down cleanly.
class UiRuntime {
public:
    UiRuntime() = default;
    ~UiRuntime() { Shutdown(); }
    UiRuntime(const UiRuntime &) = delete;
    UiRuntime &operator=(const UiRuntime &) = delete;

    bool Start(const std::string &packagePath)
    {
        GlobalFrameworkFace() = UnidentifiedFrameworkReference() = static_cast<cIGZFrameWork *>(&mFramework);
        mFrameworkBound = true;
        RegisterUiClasses();

        // Construct a headless CallbackThreadStandIn in cRZCallbackTimer's default-service slot (0x10f59e8, 0x50 bytes)
        // so cRZCallbackTimer::cRZCallbackTimer -> SetUseService(true) sees a valid vtable without spawning a thread.
        static_assert(sizeof(CallbackThreadStandIn) <= sizeof(DefaultCallbackThreadStorage()),
                      "CallbackThreadStandIn fits in 0x10f59e8");
        static_assert(alignof(CallbackThreadStandIn) <= alignof(void *),
                      "CallbackThreadStandIn alignment matches 0x10f59e8");
        if (reinterpret_cast<uintptr_t>(DefaultCallbackThreadStorage()) % alignof(CallbackThreadStandIn) != 0) {
            mError = "default callback thread storage misaligned";
            return false;
        }
        mDefaultCallbackThread = ::new (DefaultCallbackThreadStorage()) CallbackThreadStandIn;
        mCallbackService.SetThread(mDefaultCallbackThread);

        mMessageServer = new cGZMessageServer;
        mMessageServer2 = new cGZMessageServer2;
        mPropertyManager = new cGZPropertyManagerString;
        mResourceManager = new cGZPersistResourceManager;
        mWinCtrlMgr = new cGZWinCtrlMgr;
        mWinMgr = new cGZWinMgrW32;
        mUiScriptService = new cGZUIScriptService;

        auto addAndInit = [&](cIGZSystemService *svc) -> bool {
            if (!mFramework.AddSystemService(svc)) return false;
            return svc->Init();
        };
        if (!addAndInit(static_cast<cIGZSystemService *>(&mGraphics)) ||
            !addAndInit(static_cast<cIGZSystemService *>(&mCallbackService)) ||
            !addAndInit(static_cast<cIGZSystemService *>(&mCheatSystem)) ||
            !addAndInit(static_cast<cIGZSystemService *>(mMessageServer)) ||
            !addAndInit(static_cast<cIGZSystemService *>(mMessageServer2)) ||
            !addAndInit(static_cast<cIGZSystemService *>(mPropertyManager)) ||
            !addAndInit(static_cast<cIGZSystemService *>(mResourceManager)) ||
            !addAndInit(static_cast<cIGZSystemService *>(mWinCtrlMgr)) ||
            !addAndInit(static_cast<cIGZSystemService *>(mWinMgr)) ||
            !addAndInit(static_cast<cIGZSystemService *>(mUiScriptService))) {
            mError = "failed to initialize one or more UI system services";
            return false;
        }

        // Register the deterministic default font ("main9" -> kDefaultFont) with cGZWinCtrlMgr.
        // Heap-allocate the font-name cRZString so cGZWinCtrlMgr::Shutdown()'s Release() frees it cleanly.
        auto *const defaultFontName = new cRZString("main9");
        mWinCtrlMgr->SetFont(cGZWinCtrlMgr::kDefaultFont, static_cast<cIGZUnknown *>(&mDefaultFont));
        mWinCtrlMgr->SetUnidentifiedAC(cGZWinCtrlMgr::kDefaultFont,
                                       static_cast<cIGZUnknown *>(defaultFontName->AsInterface()));

        // Give the root window a standard 1024x768 desktop area so UpdateScriptScreenSize() sees 1024x768.
        if (cIGZUnknown *const mainWin = mWinMgr->GetMainWindow()) {
            static_cast<cIGZWin *>(mainWin)->SetArea(0, 0, 1024, 768);
        }
        UpdateScriptScreenSize();

        // Mount ui.package strictly read-only.
        mPackageSegment = new cGZDBSegmentPackedFile;
        mPackageSegment->AddRef();
        cGZPersistDBSegment *const segment = mPackageSegment;
        cRZString path(packagePath);
        if (!segment->Init() || !segment->SetPath(path) || !segment->Open(true, false)) {
            mError = "cannot open package read-only: " + packagePath;
            return false;
        }
        if (!mResourceManager->AddSegmentToFront(segment)) {
            mError = "failed to register package segment with resource manager";
            return false;
        }
        mStarted = true;
        return true;
    }

    void Shutdown()
    {
        if (mPackageSegment) {
            cGZPersistDBSegment *const segment = mPackageSegment;
            segment->Close();
            segment->Shutdown();
            mPackageSegment->Release();
            mPackageSegment = nullptr;
        }
        auto services = mFramework.Services();
        for (auto it = services.rbegin(); it != services.rend(); ++it) {
            (*it)->Shutdown();
            mFramework.RemoveSystemService(*it);
        }
        mUiScriptService = nullptr;
        mWinMgr = nullptr;
        mWinCtrlMgr = nullptr;
        mResourceManager = nullptr;
        mPropertyManager = nullptr;
        mMessageServer2 = nullptr;
        mMessageServer = nullptr;

        // Clear cached service globals that pointed to this runtime's services.
        ResetCachedServices();
        if (mDefaultCallbackThread) {
            mDefaultCallbackThread->~CallbackThreadStandIn();
            mDefaultCallbackThread = nullptr;
        }

        if (mFrameworkBound) {
            GlobalFrameworkFace() = nullptr;
            UnidentifiedFrameworkReference() = nullptr;
            mFrameworkBound = false;
        }
        mStarted = false;
    }

    UiFramework &Framework() { return mFramework; }
    cGZWinMgrW32 *WinMgr() const { return mWinMgr; }
    cGZPersistResourceManager *ResourceManager() const { return mResourceManager; }
    cGZDBSegmentPackedFile *PackageSegment() const { return mPackageSegment; }
    const char *Error() const { return mError.c_str(); }

private:
    UiFramework mFramework;
    GraphicSystemStandIn mGraphics;
    CallbackServiceStandIn mCallbackService;
    CallbackThreadStandIn *mDefaultCallbackThread = nullptr;
    CheatSystemStandIn mCheatSystem;
    FontStandIn mDefaultFont;
    cGZMessageServer *mMessageServer = nullptr;
    cGZMessageServer2 *mMessageServer2 = nullptr;
    cGZPropertyManagerString *mPropertyManager = nullptr;
    cGZPersistResourceManager *mResourceManager = nullptr;
    cGZWinCtrlMgr *mWinCtrlMgr = nullptr;
    cGZWinMgrW32 *mWinMgr = nullptr;
    cGZUIScriptService *mUiScriptService = nullptr;
    cGZDBSegmentPackedFile *mPackageSegment = nullptr;
    std::string mError;
    bool mFrameworkBound = false;
    bool mStarted = false;
};

} // namespace uitree
