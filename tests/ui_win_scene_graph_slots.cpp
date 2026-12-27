// Differential tests for Lane 261219ao (scenegraph 100% clean closure — cTSWinSceneGraph remaining slots,
// internal picking/indicator helpers, cTSSceneCostIndicator, cTSSceneDimensionsIndicator, and shared UI helpers).
//
// Narrowings (docs/verification.md):
// - External world/scene/UI/framework singletons and helpers (GZCOM, RZFramework, TSGlobals, GetWorldDB,
//   worldsvc::GetWorldDB, GetWallPartitions, GetCachedStateService, GetCachedSingletonB, GetGameStateController,
//   GetCachedMessageServer, GetCachedServiceObjectB, GetCachedServiceObjectD, GetGraphicSystem, GetDetailObject,
//   GetCurrentDeviceCached, ColorFormatBits, worldmath::*, worldstructure::*, worldheights::*, worldwalls::*,
//   worldrect::*, worldcatalog::*, NodeInterfaceRef::AssignNearestOfKind, MakeSegmentBoxMesh) are stood in
//   identically on both sides via shape::StandIn / cached globals so both sides run one deterministic environment.
// - PickFence (0x5b978a) and PickAwning (0x5b8777) pass nullptr as outHitDist to PickFenceHelper (0x5b9665) /
//   PickAwningHelper (0x5b8652); the original binary unconditionally dereferences outHitDist on hit (ORIGINAL-BUG).
//   Differential tests for PickFence / PickAwning therefore cover miss and missing-extension paths (where the
//   original does not crash), while PickFenceHelper / PickAwningHelper are tested on hit with a non-null outHitDist,
//   and our null-guard on hit is checked on our side alone.
// - Destructor eax and freed-block contents are not compared (notes/decisions.md 2026-11-22).
// - Indicator vtables are registered locally via REGISTER_VT_PAIRS (without touching tests/vt_pairs.cpp).

#include "ui_win_scene_graph_fx.h"

#include "app/AppInit.h"
#include "compgeom/Frames.h"
#include "compgeom/Linear3.h"
#include "gz/GraphicServices.h"
#include "gz/cDeviceDX.h"
#include "gz/cFloatEvents.h"
#include "gz/cGZCanvas.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cRZCursor.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/ObjectTracker.h"
#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/cIGZDrawContext.h"
#include "ifaces/cIGZGraphicSystem.h"
#include "ifaces/cITSNeighborhood.h"
#include "ifaces/cTSObject.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/cRZLanguageManager.h"
#include "rz/cRZLanguageUtility.h"
#include "sg/DetailObject.h"
#include "sg/SGUtilities.h"
#include "sg/cAwningDataExtension.h"
#include "sg/cCurvedPoolManager.h"
#include "sg/cFenceDataExtension.h"
#include "sg/cFloorManager.h"
#include "sg/cIDisplayList.h"
#include "sg/cObject.h"
#include "sg/cQueryStrategyManager.h"
#include "sg/cRoofManager.h"
#include "sg/cSceneManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cTSCameraGenericController.h"
#include "sg/cTSCameraSmoothSims1Controller.h"
#include "sg/cViewerRefNodeImpl.h"
#include "ui/cIGZUIDefaults.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cRZWinKeyAccelerator.h"
#include "ui/cRZWinKeyAcceleratorRes.h"
#include "vt_pairs.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"
#include "world/WorldTileRects.h"
#include "world/WorldWallSnap.h"
#include "world/cPartitionManager.h"
#include "world/cWorldCurvedPool.h"

#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

namespace {
const void *CostIndicatorOwnVT()
{
    cTSSceneCostIndicator tmp;
    const void *vt = nullptr;
    std::memcpy(&vt, &tmp, sizeof(vt));
    return vt;
}
const void *DimensionsIndicatorOwnVT()
{
    cTSSceneDimensionsIndicator tmp;
    const void *vt = nullptr;
    std::memcpy(&vt, &tmp, sizeof(vt));
    return vt;
}
constexpr vtpair::Entry kIndicatorVTPairs[] = {
    {"cTSSceneCostIndicator", cTSSceneCostIndicator::kOriginalVTable, &CostIndicatorOwnVT},
    {"cTSSceneDimensionsIndicator", cTSSceneDimensionsIndicator::kOriginalVTable, &DimensionsIndicatorOwnVT},
};
REGISTER_VT_PAIRS(kIndicatorVTPairs);
} // namespace

namespace winsg_slots {

using namespace winsg_test;

constexpr uint32_t kRvaSetSimoleonSym = 0x743483;
constexpr uint32_t kRvaMakeMoneyString = 0x743c47;
constexpr uint32_t kRvaLoadAccelRes = 0x74376f;
constexpr uint32_t kRvaFindTileObj = 0x5bb46c;

constexpr uint32_t kRvaCostCtor = 0x5b7ecf;
constexpr uint32_t kRvaCostDtor = 0x5b821c;
constexpr uint32_t kRvaCostInit = 0x5ba780;
constexpr uint32_t kRvaCostShow = 0x5bc9b7;
constexpr uint32_t kRvaCostHide = 0x5ba72c;
constexpr uint32_t kRvaCostStartFloat = 0x5b8793;
constexpr uint32_t kRvaCostSetStartPos = 0x5bc8c5;
constexpr uint32_t kRvaCostSetOpacity = 0x5bc7c1;
constexpr uint32_t kRvaCostShowWin = 0x5bc98d;
constexpr uint32_t kRvaCostHideWin = 0x5ba6ed;
constexpr uint32_t kRvaCostIsFinished = 0x5b9636;
constexpr uint32_t kRvaCostRedraw = 0x5bbeb2;
constexpr uint32_t kRvaCostUpdate = 0x5bd138;

constexpr uint32_t kRvaDimCtor = 0x5b7f14;
constexpr uint32_t kRvaDimDtor = 0x5b8279;
constexpr uint32_t kRvaDimInit = 0x5ba8f4;
constexpr uint32_t kRvaDimShowLen = 0x5bcac8;
constexpr uint32_t kRvaDimShowRect = 0x5bca1a;
constexpr uint32_t kRvaDimHide = 0x5ba758;
constexpr uint32_t kRvaDimShowWin = 0x5bc9a2;
constexpr uint32_t kRvaDimRedraw = 0x5bc0c5;
constexpr uint32_t kRvaDimUpdate = 0x5bd307;

constexpr uint32_t kRvaSpawnFloatWorld = 0x5bbcdd;
constexpr uint32_t kRvaSpawnFloatCursor = 0x5bbd93;
constexpr uint32_t kRvaTickCosts = 0x5bd298;
constexpr uint32_t kRvaTickDims = 0x5bd3c4;

constexpr uint32_t kRvaEdgeScroll = 0x5b9225;
constexpr uint32_t kRvaPickHoverPoint = 0x5bbc15;
constexpr uint32_t kRvaPickFloorHelper = 0x5ba299;
constexpr uint32_t kRvaPickWallRay = 0x5baf58;
constexpr uint32_t kRvaPickCurvedPool = 0x5b8b7f;
constexpr uint32_t kRvaPickWallHelper = 0x5bd467;
constexpr uint32_t kRvaPickFenceHelper = 0x5b9665;
constexpr uint32_t kRvaPickAwningHelper = 0x5b8652;
constexpr uint32_t kRvaPickSurfaceOrWallHelper = 0x5ba5f2;

// Raw vtable-table fakes for large interfaces so slot numbers match the binary cleanly without huge pad classes.
struct RawLangUtility {
    void **vt = nullptr;
    bool formatOk = true;
    static bool __fastcall FormatMoney(RawLangUtility *s, void *, int64_t amount, cIGZString *out, cIGZString *sym)
    {
        const auto *rz = reinterpret_cast<const cRZString *>(sym);
        Log("langUtil.FormatMoney(%lld,'%s')->%u", static_cast<long long>(amount),
            rz ? rz->mString.c_str() : "<null>", s->formatOk ? 1u : 0u);
        if (!s->formatOk) return false;
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%s%lld", rz ? rz->mString.c_str() : "", static_cast<long long>(amount));
        out->FromChar(buf);
        return true;
    }
    static void **Table()
    {
        static void *t[32] = {};
        if (!t[16]) t[16] = reinterpret_cast<void *>(&FormatMoney);
        return t;
    }
    RawLangUtility() : vt(Table()) {}
};

struct RawLangMgr {
    void **vt = nullptr;
    uint32_t langId = 0;
    RawLangUtility *util = nullptr;

    static uint32_t __fastcall GetLanguage(RawLangMgr *s, void *)
    {
        Log("langMgr.GetLang->%u", s->langId);
        return s->langId;
    }
    static void *__fastcall GetLanguageUtility(RawLangMgr *s, void *, uint32_t lang)
    {
        Log("langMgr.GetUtil(%u)->%s", lang, s->util ? "nonnull" : "null");
        return s->util;
    }
    static void **Table()
    {
        static void *t[44] = {};
        if (!t[7]) {
            t[7] = reinterpret_cast<void *>(&GetLanguage);
            t[38] = reinterpret_cast<void *>(&GetLanguageUtility);
        }
        return t;
    }
    RawLangMgr() : vt(Table()) {}
};

struct RawAccelRes {
    void **vt = nullptr;
    uint32_t refs = 0;
    static uint32_t __fastcall AddRef(RawAccelRes *s, void *)
    {
        ++s->refs;
        Log("accelRes.AddRef->%u", s->refs);
        return s->refs;
    }
    static uint32_t __fastcall Release(RawAccelRes *s, void *)
    {
        if (s->refs > 0) --s->refs;
        Log("accelRes.Release->%u", s->refs);
        return s->refs;
    }
    static bool __fastcall RegisterResources(RawAccelRes *, void *, void *accel)
    {
        Log("accelRes.Register(%s)", DescribePtr(accel).c_str());
        return true;
    }
    static void **Table()
    {
        static void *t[9] = {};
        if (!t[1]) {
            t[1] = reinterpret_cast<void *>(&AddRef);
            t[2] = reinterpret_cast<void *>(&Release);
            t[3] = reinterpret_cast<void *>(&RegisterResources);
        }
        return t;
    }
    RawAccelRes() : vt(Table()) {}
};

struct RawResMgr {
    void **vt = nullptr;
    bool hitPrimary = true;
    bool hitFallback = true;
    uint32_t primaryGroup = 0;
    RawAccelRes *res = nullptr;

    static uint32_t __fastcall GetResource(RawResMgr *s, void *, const cGZPersistResourceKey &key, uint32_t riid,
                                           void **out, uint32_t loadFlags, uint32_t reserved)
    {
        const bool isFallback = (key.group == 0x8ca033a2u);
        const bool ok = (key.group == s->primaryGroup) ? s->hitPrimary : (isFallback ? s->hitFallback : false);
        Log("resMgr.GetRes(%08x,%08x,%08x,iid=%08x,f=%u,r=%u)->%u", key.type, key.group, key.instance, riid, loadFlags,
            reserved, ok ? 1u : 0u);
        if (ok && s->res) {
            *out = s->res;
            RawAccelRes::AddRef(s->res, nullptr);
            return 1;
        }
        return 0;
    }
    static void **Table()
    {
        static void *t[6] = {};
        if (!t[3]) t[3] = reinterpret_cast<void *>(&GetResource);
        return t;
    }
    RawResMgr() : vt(Table()) {}
};

struct RawCOMSimple {
    void **vt = nullptr;
    bool ok = true;
    void *obj = nullptr;
    static uint32_t __fastcall GetClassObject(RawCOMSimple *s, void *, uint32_t clsid, uint32_t iid, void **out)
    {
        Log("com.GetClassObject(%08x,%08x)->%u", clsid, iid, s->ok ? 1u : 0u);
        if (s->ok) {
            *out = s->obj;
            return 1;
        }
        return 0;
    }
    static void **Table()
    {
        static void *t[6] = {};
        if (!t[3]) t[3] = reinterpret_cast<void *>(&GetClassObject);
        return t;
    }
    RawCOMSimple() : vt(Table()) {}
};

// ---- Indicator fakes ----
struct FakeBuffer : public cIGZBuffer {
    uint32_t refs = 0;
    bool initOk = true;
    bool lockOk = true;
    uint32_t width = 128;
    uint32_t height = 32;
    cGZRect bounds{4, 6, 132, 38};

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        ++refs;
        Log("buf.AddRef->%u", refs);
        return refs;
    }
    uint32_t Release() override
    {
        if (refs > 0) --refs;
        Log("buf.Release->%u", refs);
        return refs;
    }
    bool Init(uint32_t w, uint32_t h, uint32_t fmt, uint32_t bpp) override
    {
        width = w;
        height = h;
        bounds = {4, 6, static_cast<int32_t>(w) + 4, static_cast<int32_t>(h) + 6};
        Log("buf.Init(%u,%u,%u,%u)->%u", w, h, fmt, bpp, initOk ? 1u : 0u);
        return initOk;
    }
    bool Shutdown() override { return true; }
    bool Uninitialize() override { return true; }
    bool Lock(uint32_t f) override
    {
        Log("buf.Lock(%x)->%u", f, lockOk ? 1u : 0u);
        return lockOk;
    }
    bool Unlock(uint32_t f) override
    {
        Log("buf.Unlock(%x)", f);
        return true;
    }
    bool IsLocked() override { return false; }
    uint32_t GetWidth() override
    {
        Log("buf.GetWidth->%u", width);
        return width;
    }
    uint32_t GetHeight() override
    {
        Log("buf.GetHeight->%u", height);
        return height;
    }
    cGZRect GetBounds() override { return bounds; }
    const cGZRect *GetBoundsPtr() override
    {
        Log("buf.GetBoundsPtr");
        return &bounds;
    }
    uint32_t GetMemoryUsage() override { return 0; }
    cGZColorType GetColorType() override { return {}; }
    cGZColorType GetNativeColorType() override { return {}; }
    uint32_t GetBitsPerPixel() override { return 32; }
    uint32_t GetBytesPerPixel() override { return 4; }
    bool Fill(uint32_t val, const cGZRect *clip) override
    {
        Log("buf.Fill(%x,%s)", val, clip ? "clip" : "null");
        return true;
    }
    bool FillCoords(uint32_t, int32_t, int32_t, int32_t, int32_t, const cGZRect *) override { return true; }
    bool FillRect(uint32_t, const cGZRect *, const cGZRect *) override { return true; }
    uint32_t GetPixel(uint32_t, uint32_t) override { return 0; }
    void SetPixel(uint32_t, uint32_t, uint32_t) override {}
    void SetTransparency(uint32_t) override {}
    bool GetTransparency() override { return false; }
    bool IsPixelTransparent(uint32_t, uint32_t) override { return false; }
    bool GetTransparentColor(uint32_t *) override { return false; }
    void RemoveTransparency() override {}
    bool DrawLine(int32_t, int32_t, int32_t, int32_t, uint32_t, int32_t) override { return true; }
    bool Blt(cIGZBuffer *, const cGZRect *, const cGZRect *, const cGZRect *) override { return true; }
    uint32_t ConvertRGBValueToNative(uint8_t, uint8_t, uint8_t) override { return 0; }
    bool ConvertNativeValueToRGB(uint32_t, uint8_t *, uint8_t *, uint8_t *) override { return false; }
    uint32_t ConvertRGBAValueToNative(uint8_t, uint8_t, uint8_t, uint8_t) override { return 0; }
    bool ConvertNativeValueToRGBA(uint32_t, uint8_t *, uint8_t *, uint8_t *, uint8_t *) override { return false; }
    void *GetColorSurfaceBits() override { return nullptr; }
    uint32_t GetColorSurfaceStride() override { return 0; }
    uint32_t GetChangeCounter() override { return 0; }
    cIGZUnknown *GetHardwareCache() override { return nullptr; }
    bool SetHardwareCache(cIGZUnknown *) override { return false; }
    bool IsReady() override { return true; }
};

struct FakeBitmapInnerWin : public FakeWin {
    uint32_t flags = 0;
    uint32_t tagVal = 0;
    uint32_t SetFlag(uint32_t mask, uint32_t val) override
    {
        Log("%s.SetFlag(%x,%u)", tag, mask, val & 0xffu);
        if (val & 0xffu) flags |= mask;
        else flags &= ~mask;
        return flags;
    }
    void SetAreaRect(const int32_t *r) override
    {
        Log("%s.SetAreaRect(%d,%d,%d,%d)", tag, r[0], r[1], r[2], r[3]);
        std::memcpy(area, r, 16);
    }
    void SetTag(uint32_t v) override
    {
        Log("%s.SetTag(%08x)", tag, v);
        tagVal = v;
    }
};

struct FakeWinBitmap : public cIGZWinBitmap {
    uint32_t refs = 0;
    FakeBitmapInnerWin win;
    const char *tag = "bmpWin";

    void Reset(const char *t, const char *wt)
    {
        tag = t;
        refs = 0;
        win.ResetWin(wt);
        win.flags = 0;
        win.tagVal = 0;
    }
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
    void *GetWindow() override
    {
        Log("%s.GetWindow", tag);
        return &win;
    }
    void SetImage(cIGZLegacyImage *img) override { Log("%s.SetImage(%s)", tag, DescribePtr(img).c_str()); }
    bool GetImage(uint32_t, void **) override { return false; }
    void SetAlpha(bool, float) override {}
    void GetAlpha(bool *, float *) override {}
    void SetImageRect(const int32_t *r) override
    {
        Log("%s.SetImageRect(%d,%d,%d,%d)", tag, r[0], r[1], r[2], r[3]);
    }
    void GetImageRect(int32_t *) override {}
    bool IsFlagSet(uint32_t) override { return false; }
    void SetFlag(uint32_t mask, bool on) override
    {
        Log("%s.SetBmpFlag(%x,%u)", tag, mask, on ? 1u : 0u);
    }
};

struct FakeFont : public cIGZFont {
    const char *tag = "font";
    bool beginOk = true;
    int32_t measuredW = 42;
    int32_t measuredH = 14;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool Load() override { return true; }
    bool Unload() override { return true; }
    void GetFamily(cIGZString *) override {}
    bool HasStyle(uint32_t) override { return false; }
    uint32_t GetStyle() override { return 0; }
    void SetStyle(uint32_t, bool) override {}
    uint32_t GetGroup() override { return 1; }
    uint32_t GetSize() override { return 12; }
    bool SetSize(uint32_t) override { return true; }
    uint32_t GetColour() override { return 0; }
    uint32_t GetShadowColour() override { return 0; }
    void SetColours(uint32_t, uint32_t) override {}
    uint32_t GetQuality() override { return 0; }
    void SetQuality(uint32_t) override {}
    float GetGamma() override { return 1.0f; }
    void SetGamma(float) override {}
    float GetContrast() override { return 0.0f; }
    void SetContrast(float) override {}
    void GetPath(cIGZString *) override {}
    void SetPath(const cIGZString *) override {}
    bool GetEncoding(uint32_t *) override { return false; }
    bool SetEncoding(int32_t) override { return true; }
    bool SupportsEncoding(uint32_t) override { return true; }
    bool IsUnicodeGroup(uint32_t) override { return false; }
    bool HasGlyphs(const void *, uint32_t) override { return true; }
    bool CacheGlyphs(const void *, uint32_t) override { return true; }
    void GetScale(float *, float *) override {}
    void SetScale(float, float) override {}
    void GetAdvanceScale(float *, float *) override {}
    void SetAdvanceScale(float, float) override {}
    void GetSpacing(int32_t *, int32_t *) override {}
    void SetSpacing(int32_t, int32_t) override {}
    int32_t GetLineSpacing() override { return 14; }
    int32_t GetCharWidth(const void *, uint32_t) override { return 8; }
    uint32_t GetLineHeight(uint32_t, uint32_t) override { return 14; }
    int32_t GetAscent() override { return 10; }
    int32_t GetDescent() override { return 4; }
    int32_t GetCharAdvance(const void *, uint32_t) override { return 8; }
    uint32_t BreakLine(const void *, uint32_t, uint32_t, uint32_t *, uint32_t) override { return 0; }
    uint32_t FitChars(const void *, uint32_t, uint32_t, uint32_t *) override { return 0; }
    uint32_t WrapLines(const void *, uint32_t, uint32_t, uint8_t, uint8_t *) override { return 1; }
    uint32_t CountLines(const void *, uint32_t, uint32_t) override { return 1; }
    uint32_t WidthForLines(const void *, uint32_t, uint32_t) override { return 40; }
    bool FitRect(const void *, uint32_t, cGZRect *, int32_t, int32_t, int32_t) override { return true; }
    void MeasureRect(const void *text, uint32_t len, cGZRect *rect, bool wrap, bool fixedW) override
    {
        std::string s(static_cast<const char *>(text), len);
        Log("%s.MeasureRect('%s',%u,wrap=%u,fw=%u)", tag, s.c_str(), len, wrap ? 1u : 0u, fixedW ? 1u : 0u);
        rect->left = 2;
        rect->top = 3;
        rect->right = 2 + measuredW;
        rect->bottom = 3 + measuredH;
    }
    void GetExtent(const void *, uint32_t, cGZRect *) override {}
    uint32_t GetWidth(const void *, uint32_t) override { return static_cast<uint32_t>(measuredW); }
    uint32_t GetTrimmedWidth(const void *, uint32_t, uint32_t *) override { return 0; }
    uint32_t ClipText(cIGZString *, const cIGZString *, const cGZRect *, bool) override { return 0; }
    bool DrawText(cIGZBuffer *, int32_t, int32_t, const void *, uint32_t, uint32_t, uint32_t, const cGZRect *,
                  int32_t *) override
    {
        return true;
    }
    bool DrawBox(cIGZBuffer *buf, const cGZRect *rect, const void *text, uint32_t len, uint32_t align, uint32_t colour,
                 uint32_t colour2, const cGZRect *clip, int32_t *pos) override
    {
        std::string s(static_cast<const char *>(text), len);
        Log("%s.DrawBox(%s,[%d,%d,%d,%d],'%s',a=%u,c=%08x,c2=%08x,%s,%s)", tag, DescribePtr(buf).c_str(), rect->left,
            rect->top, rect->right, rect->bottom, s.c_str(), align, colour, colour2, clip ? "c" : "0", pos ? "p" : "0");
        return true;
    }
    cIGZFontRenderer *GetRenderer() override { return nullptr; }
    void SetRenderer(cIGZFontRenderer *) override {}
    bool BeginDraw(cIGZBuffer *b) override
    {
        Log("%s.BeginDraw(%s)->%u", tag, DescribePtr(b).c_str(), beginOk ? 1u : 0u);
        return beginOk;
    }
    bool EndDraw(cIGZBuffer *b) override
    {
        Log("%s.EndDraw(%s)", tag, DescribePtr(b).c_str());
        return true;
    }
    int32_t GetCharBearing(const void *, uint32_t) override { return 0; }
    bool WrapText(cIGZString *, const cIGZString *, const cGZRect *) override { return true; }
    cGZFontGlyphCache *GetGlyphCache() override { return nullptr; }
    cGZFontCachedGlyph *FindGlyph(uint32_t) override { return nullptr; }
    cGZFontCachedGlyph *MakeGlyph(uint32_t, cGZFontGlyphCache *) override { return nullptr; }
    bool PlaceBitmap(cGZFontGlyphCache *, cGZFontCachedGlyph *, uint32_t, uint32_t, const uint8_t *, uint32_t, uint32_t,
                     uint32_t, uint32_t) override
    {
        return true;
    }
    bool GrowCache(cGZFontGlyphCache *, uint32_t, uint32_t) override { return true; }
};

struct RawUIDefaults {
    void **vt = nullptr;
    FakeFont *primaryFont = nullptr;
    FakeFont *fallbackFont = nullptr;
    static uint32_t __fastcall GetFont(RawUIDefaults *s, void *, uint32_t id)
    {
        FakeFont *f = (id == 0x2c7764d3u) ? s->primaryFont : ((id == 0x68963c4cu) ? s->fallbackFont : nullptr);
        Log("uiDef.GetFont(%08x)->%s", id, f ? f->tag : "null");
        return std::bit_cast<uint32_t>(f);
    }
    static void **Table()
    {
        static void *t[6] = {};
        if (!t[5]) t[5] = reinterpret_cast<void *>(&GetFont);
        return t;
    }
    RawUIDefaults() : vt(Table()) {}
};

struct RawGraphicSystem {
    void **vt = nullptr;
    bool createBufOk = true;
    FakeBuffer *buf = nullptr;
    static bool __fastcall CreateBuffer(RawGraphicSystem *s, void *, void **out)
    {
        Log("gfx.CreateBuffer->%u", s->createBufOk ? 1u : 0u);
        if (s->createBufOk && s->buf) {
            *out = s->buf;
            s->buf->AddRef();
            return true;
        }
        return false;
    }
    static uint32_t __fastcall ConvertRGBToNative(RawGraphicSystem *, void *, uint8_t r, uint8_t g, uint8_t b)
    {
        const uint32_t native = 0xff000000u | (uint32_t(r) << 16) | (uint32_t(g) << 8) | uint32_t(b);
        Log("gfx.RGB(%02x,%02x,%02x)->%08x", r, g, b, native);
        return native;
    }
    static void **Table()
    {
        static void *t[40] = {};
        if (!t[3]) {
            t[3] = reinterpret_cast<void *>(&CreateBuffer);
            t[34] = reinterpret_cast<void *>(&ConvertRGBToNative);
        }
        return t;
    }
    RawGraphicSystem() : vt(Table()) {}
};

// Fake cTSWinSceneGraph owner for standalone indicator tests (only +0 InsertChild/DestroyWindow and +0xf8 AsIGZWin/GetCursorPos).
struct FakeIndicatorOwner {
    void **vt0 = nullptr;
    uint8_t pad[0xf4] = {};
    void **vt248 = nullptr;
    int32_t cursorX = 320;
    int32_t cursorY = 240;

    static bool __fastcall InsertChild(FakeIndicatorOwner *, void *, void *child)
    {
        Log("indOwner.InsertChild(%s)", DescribePtr(child).c_str());
        return true;
    }
    static bool __fastcall DestroyWindow(FakeIndicatorOwner *, void *, void *win)
    {
        Log("indOwner.DestroyWin(%s)", DescribePtr(win).c_str());
        return true;
    }
    static void *__fastcall AsIGZWin(void *f248, void *)
    {
        auto *self = reinterpret_cast<FakeIndicatorOwner *>(static_cast<uint8_t *>(f248) - 0xf8);
        Log("indOwner.AsIGZWin");
        return self;
    }
    static void __fastcall GetCursorPos(void *f248, void *, int32_t *x, int32_t *y)
    {
        auto *self = reinterpret_cast<FakeIndicatorOwner *>(static_cast<uint8_t *>(f248) - 0xf8);
        *x = self->cursorX;
        *y = self->cursorY;
        Log("indOwner.GetCursorPos->(%d,%d)", *x, *y);
    }
    static void **Table0()
    {
        static void *t[24] = {};
        if (!t[19]) {
            t[19] = reinterpret_cast<void *>(&InsertChild);
            t[21] = reinterpret_cast<void *>(&DestroyWindow);
        }
        return t;
    }
    static void **Table248()
    {
        static void *t[50] = {};
        if (!t[15]) {
            t[15] = reinterpret_cast<void *>(&AsIGZWin);
            t[48] = reinterpret_cast<void *>(&GetCursorPos);
        }
        return t;
    }
    FakeIndicatorOwner() : vt0(Table0()), vt248(Table248()) {}
    cTSWinSceneGraph *AsSceneGraph() { return reinterpret_cast<cTSWinSceneGraph *>(this); }
};

// ---- Virtual-base fake for cIObject / camera controllers ----
struct FakeBehaviorFace {
    void **vt = nullptr;
    const char *tag = "beh";
    uint32_t refs = 0;
    bool qiSims1 = false;
    void *sims1Face = nullptr;

    static bool __fastcall QI(FakeBehaviorFace *s, void *, uint32_t iid, void **out)
    {
        const bool ok = (iid == cITSCameraSmoothSims1Controller::kIid && s->qiSims1 && s->sims1Face);
        Log("%s.QI(%08x)->%u", s->tag, iid, ok ? 1u : 0u);
        if (ok) {
            *out = s->sims1Face;
            AddRef(s, nullptr);
            return true;
        }
        return false;
    }
    static uint32_t __fastcall AddRef(FakeBehaviorFace *s, void *)
    {
        ++s->refs;
        Log("%s.AddRef->%u", s->tag, s->refs);
        return s->refs;
    }
    static uint32_t __fastcall Release(FakeBehaviorFace *s, void *)
    {
        if (s->refs > 0) --s->refs;
        Log("%s.Release->%u", s->tag, s->refs);
        return s->refs;
    }
    static bool __fastcall OnQuery(FakeBehaviorFace *s, void *, uint32_t eventId, uint32_t flags, void *ev)
    {
        if (eventId == 0xbb661106u) {
            const auto *v = static_cast<const nGZEvent::cVector3fEvent *>(ev);
            Log("%s.OnQuery(MoveTo,%u,%.2f,%.2f,%.2f)", s->tag, flags, v->mValue[0], v->mValue[1], v->mValue[2]);
        } else {
            const auto *f = static_cast<const nGZEvent::cFloatEvent *>(ev);
            Log("%s.OnQuery(%08x,%u,%.4f)", s->tag, eventId, flags, f->mValue);
        }
        return true;
    }
    static void **Table()
    {
        static void *t[8] = {};
        if (!t[0]) {
            t[0] = reinterpret_cast<void *>(&QI);
            t[1] = reinterpret_cast<void *>(&AddRef);
            t[2] = reinterpret_cast<void *>(&Release);
            t[3] = reinterpret_cast<void *>(&OnQuery);
            t[4] = reinterpret_cast<void *>(&OnQuery);
        }
        return t;
    }
    FakeBehaviorFace() : vt(Table()) {}
};

// Layout matching both cIObject (vbptr at +4, entry 1 -> cIEdithObjectAggregate) and
// cITSCameraGenericController / cITSCameraSmoothSims1Controller (vbptr at +4, entry 1 -> cIAbstractBehavior).
struct FakeVBaseEntity {
    void *vt = nullptr;
    const int32_t *vbptr = nullptr;
    int32_t vbtable[3] = {};
    FakeBehaviorFace vbase;

    void Init(const char *tag)
    {
        vbase = FakeBehaviorFace{};
        vbase.tag = tag;
        vbtable[0] = -4;
        vbtable[1] = static_cast<int32_t>(offsetof(FakeVBaseEntity, vbase) - offsetof(FakeVBaseEntity, vbptr));
        vbtable[2] = -4;
        vbptr = vbtable;
    }
    nTSSG::cIObject *AsObject() { return reinterpret_cast<nTSSG::cIObject *>(this); }
    cITSCameraGenericController *AsGenericCam() { return reinterpret_cast<cITSCameraGenericController *>(this); }
};

// ---- Rich Picking / Draw / EdgeScroll fakes ----
struct FakeDrawContext {
    void **vt = nullptr;
    static void __fastcall BeginBatch(FakeDrawContext *, void *) { Log("drawCtx.BeginBatch"); }
    static void __fastcall EndBatch(FakeDrawContext *, void *) { Log("drawCtx.EndBatch"); }
    static void **Table()
    {
        static void *t[48] = {};
        if (!t[43]) {
            t[43] = reinterpret_cast<void *>(&BeginBatch);
            t[44] = reinterpret_cast<void *>(&EndBatch);
        }
        return t;
    }
    FakeDrawContext() : vt(Table()) {}
};

struct FakeCanvas {
    void **vt = nullptr;
    uint32_t refs = 0;
    bool captionless = true;
    static uint32_t __fastcall AddRef(FakeCanvas *s, void *)
    {
        ++s->refs;
        return s->refs;
    }
    static uint32_t __fastcall Release(FakeCanvas *s, void *)
    {
        if (s->refs > 0) --s->refs;
        return s->refs;
    }
    static bool __fastcall IsCaptionless(FakeCanvas *s, void *)
    {
        Log("canvas.IsCaptionless->%u", s->captionless ? 1u : 0u);
        return s->captionless;
    }
    static void **Table()
    {
        static void *t[28] = {};
        if (!t[1]) {
            t[1] = reinterpret_cast<void *>(&AddRef);
            t[2] = reinterpret_cast<void *>(&Release);
            t[10] = reinterpret_cast<void *>(&IsCaptionless);
        }
        return t;
    }
    FakeCanvas() : vt(Table()) {}
};

struct FakeDisplayList {
    void **vt = nullptr;
    static void __fastcall SetPassCount(FakeDisplayList *, void *, uint32_t n)
    {
        Log("dispList.SetPassCount(%u)", n);
    }
    static void **Table()
    {
        static void *t[40] = {};
        if (!t[31]) t[31] = reinterpret_cast<void *>(&SetPassCount);
        return t;
    }
    FakeDisplayList() : vt(Table()) {}
};

struct FakeDeviceDX {
    void **vt = nullptr;
    FakeUnknown backBuf;
    static cIGZUnknown *__fastcall GetBackBuffer(FakeDeviceDX *s, void *, uint32_t idx)
    {
        Log("dev.GetBackBuffer(%u)", idx);
        return &s->backBuf;
    }
    static void __fastcall Clear(FakeDeviceDX *, void *, uint32_t flags, const float *color, float z, uint32_t stencil)
    {
        Log("dev.Clear(%u,[%.1f,%.1f,%.1f,%.1f],%.1f,%u)", flags, color[0], color[1], color[2], color[3], z, stencil);
    }
    static void **Table()
    {
        static void *t[52] = {};
        if (!t[27]) {
            t[27] = reinterpret_cast<void *>(&Clear);
            t[39] = reinterpret_cast<void *>(&GetBackBuffer);
        }
        return t;
    }
    FakeDeviceDX() : vt(Table()) { backBuf.tag = "backBuf"; }
};

struct FakeNeighborhood {
    void **vt = nullptr;
    uint32_t width = 128;
    uint32_t height = 96;
    float cellSize = 10.0f;
    static uint32_t __fastcall GetWidth(FakeNeighborhood *s, void *) { return s->width; }
    static uint32_t __fastcall GetHeight(FakeNeighborhood *s, void *) { return s->height; }
    static float __fastcall GetCellSize(FakeNeighborhood *s, void *) { return s->cellSize; }
    static void **Table()
    {
        static void *t[60] = {};
        if (!t[50]) {
            t[50] = reinterpret_cast<void *>(&GetCellSize);
            t[52] = reinterpret_cast<void *>(&GetWidth);
            t[53] = reinterpret_cast<void *>(&GetHeight);
        }
        return t;
    }
    FakeNeighborhood() : vt(Table()) {}
};

struct FakeFloorMgr {
    void **vt = nullptr;
    static void __fastcall SetWaterOffset(FakeFloorMgr *, void *, const nTSSG::WaterOffsetPoint *pt)
    {
        Log("floorMgr.SetWaterOffset(%.2f,%.2f,%d)", pt->x, pt->y, pt->level);
    }
    static void __fastcall ResetWaterOffset(FakeFloorMgr *, void *) { Log("floorMgr.ResetWaterOffset"); }
    static void **Table()
    {
        static void *t[24] = {};
        if (!t[16]) {
            t[16] = reinterpret_cast<void *>(&SetWaterOffset);
            t[17] = reinterpret_cast<void *>(&ResetWaterOffset);
        }
        return t;
    }
    FakeFloorMgr() : vt(Table()) {}
};

struct FakeRoofMgr {
    void **vt = nullptr;
    int32_t roofIdAnswer = 42;
    static int32_t __fastcall FindRoofId(FakeRoofMgr *s, void *, void *geom)
    {
        Log("roofMgr.FindRoofId(%s)->%d", DescribePtr(geom).c_str(), s->roofIdAnswer);
        return s->roofIdAnswer;
    }
    static void **Table()
    {
        static void *t[16] = {};
        if (!t[10]) t[10] = reinterpret_cast<void *>(&FindRoofId);
        return t;
    }
    FakeRoofMgr() : vt(Table()) {}
};

struct FakeViewerRich {
    void **vt = nullptr;
    nGZSceneGraph::cRigidTransform viewXform{{1.0f, 2.0f, 10.0f, 0.0f, 0.0f, 0.0f, 1.0f}};
    float farPt[3] = {1.0f, 2.0f, 0.0f};
    float screenOut[3] = {120.4f, 240.8f, 0.5f};
    nGZSceneGraph::cViewerRefEntry entry{};

    static void __fastcall Render(FakeViewerRich *, void *) { Log("viewer.Render"); }
    static void __fastcall SetViewport(FakeViewerRich *, void *, uint32_t idx, float x, float y, float w, float h)
    {
        Log("viewer.SetViewport(%u,%.1f,%.1f,%.1f,%.1f)", idx, x, y, w, h);
    }
    static nGZSceneGraph::cRigidTransform *__fastcall GetView(FakeViewerRich *s, void *,
                                                              nGZSceneGraph::cRigidTransform *out, uint32_t idx)
    {
        Log("viewer.GetView(%u)", idx);
        *out = s->viewXform;
        return out;
    }
    static float *__fastcall WorldToScreen(FakeViewerRich *s, void *, float *out, const float *pt, uint32_t idx)
    {
        Log("viewer.W2S(%.2f,%.2f,%.2f,%u)", pt[0], pt[1], pt[2], idx);
        out[0] = s->screenOut[0] + pt[0];
        out[1] = s->screenOut[1] + pt[1];
        out[2] = s->screenOut[2] + pt[2];
        return out;
    }
    static float *__fastcall ScreenToWorld(FakeViewerRich *s, void *, float *out, const float *pt, uint32_t idx)
    {
        Log("viewer.S2W(%.1f,%.1f,%.1f,%u)", pt[0], pt[1], pt[2], idx);
        out[0] = s->farPt[0] + pt[0] * 0.01f;
        out[1] = s->farPt[1] + pt[1] * 0.01f;
        out[2] = s->farPt[2];
        return out;
    }
    static nGZSceneGraph::cViewerRefEntry *__fastcall GetEntry(FakeViewerRich *s, void *, uint32_t idx)
    {
        Log("viewer.GetEntry(%u)", idx);
        return &s->entry;
    }
    static void **Table()
    {
        static void *t[150] = {};
        if (!t[123]) {
            t[123] = reinterpret_cast<void *>(&Render);
            t[128] = reinterpret_cast<void *>(&SetViewport);
            t[139] = reinterpret_cast<void *>(&GetEntry);
            t[140] = reinterpret_cast<void *>(&GetView);
            t[142] = reinterpret_cast<void *>(&WorldToScreen);
            t[144] = reinterpret_cast<void *>(&ScreenToWorld);
        }
        return t;
    }
    FakeViewerRich() : vt(Table()) { entry.mNear = 0.5f; }
};

struct FakeExtension {
    void **vt = nullptr;
    uint32_t refs = 0;
    nTSSG::WallSegment wallSeg{};
    nTSSG::FloorEdge fenceEdge{};
    worlditer::TileCoord awningTile{7, 8, 1};

    static uint32_t __fastcall AddRef(FakeExtension *s, void *)
    {
        ++s->refs;
        return s->refs;
    }
    static uint32_t __fastcall Release(FakeExtension *s, void *)
    {
        if (s->refs > 0) --s->refs;
        return s->refs;
    }
    static void __fastcall GetWall(FakeExtension *s, void *, nTSSG::WallSegment *out)
    {
        Log("ext.GetWall");
        *out = s->wallSeg;
    }
    static void __fastcall GetFenceOrAwning(FakeExtension *s, void *, void *out)
    {
        Log("ext.GetData");
        std::memcpy(out, &s->fenceEdge, sizeof(s->fenceEdge));
    }
    static void __fastcall GetAwning(FakeExtension *s, void *, worlditer::TileCoord *out)
    {
        Log("ext.GetAwning");
        *out = s->awningTile;
    }
    static void **WallTable()
    {
        static void *t[16] = {};
        if (!t[1]) {
            t[1] = reinterpret_cast<void *>(&AddRef);
            t[2] = reinterpret_cast<void *>(&Release);
            t[4] = reinterpret_cast<void *>(&GetWall);
        }
        return t;
    }
    static void **FenceTable()
    {
        static void *t[16] = {};
        if (!t[1]) {
            t[1] = reinterpret_cast<void *>(&AddRef);
            t[2] = reinterpret_cast<void *>(&Release);
            t[4] = reinterpret_cast<void *>(&GetFenceOrAwning);
        }
        return t;
    }
    static void **AwningTable()
    {
        static void *t[16] = {};
        if (!t[1]) {
            t[1] = reinterpret_cast<void *>(&AddRef);
            t[2] = reinterpret_cast<void *>(&Release);
            t[4] = reinterpret_cast<void *>(&GetAwning);
        }
        return t;
    }
};

struct FakeShape {
    void **vt = nullptr;
    uint32_t refs = 0;
    const char *tag = "shape";
    nGZSceneGraph::cShapeLodInfo lodInfo{};
    FakeUnknown partGeom;

    static uint32_t __fastcall AddRef(FakeShape *s, void *)
    {
        ++s->refs;
        return s->refs;
    }
    static uint32_t __fastcall Release(FakeShape *s, void *)
    {
        if (s->refs > 0) --s->refs;
        return s->refs;
    }
    static uint32_t __fastcall BindMaterial(FakeShape *s, void *, const char *mat, const char *sub)
    {
        Log("%s.BindMat('%s','%s')", s->tag, mat, sub);
        return 1;
    }
    static uint32_t __fastcall AddPart(FakeShape *s, void *, cIGZUnknown *g, int32_t lod)
    {
        Log("%s.AddPart(%s,%d)", s->tag, DescribePtr(g).c_str(), lod);
        return 1;
    }
    static void *__fastcall FirstPartObject(FakeShape *s, void *)
    {
        Log("%s.FirstPartObject", s->tag);
        return &s->partGeom;
    }
    static void __fastcall GetRenderInfo(FakeShape *s, void *, nGZSceneGraph::cShapeLodInfo *out)
    {
        Log("%s.GetRenderInfo", s->tag);
        *out = s->lodInfo;
    }
    static void **Table()
    {
        static void *t[60] = {};
        if (!t[1]) {
            t[1] = reinterpret_cast<void *>(&AddRef);
            t[2] = reinterpret_cast<void *>(&Release);
            t[34] = reinterpret_cast<void *>(&BindMaterial);
            t[41] = reinterpret_cast<void *>(&AddPart);
            t[49] = reinterpret_cast<void *>(&FirstPartObject);
            t[50] = reinterpret_cast<void *>(&FirstPartObject);
            t[52] = reinterpret_cast<void *>(&GetRenderInfo);
        }
        return t;
    }
    FakeShape() : vt(Table()) { partGeom.tag = "partGeom"; }
};

struct FakeHitNode {
    void **vt = nullptr;
    uint32_t refs = 0;
    const char *tag = "hitNode";
    uint32_t flags = 0;
    bool qiShapeRef = false;
    FakeExtension *ext = nullptr;
    uint32_t extIid = 0;
    nGZSceneGraph::cRigidTransform worldXform{{2.0f, 3.0f, 4.0f, 0.0f, 0.0f, 0.0f, 1.0f}};
    std::vector<nGZSceneGraph::cIShape *> shapes;

    static bool __fastcall QI(FakeHitNode *s, void *, uint32_t iid, void **out)
    {
        const bool ok = (iid == nGZSceneGraph::cIShapeRefNode::kIid && s->qiShapeRef);
        Log("%s.QI(%08x)->%u", s->tag, iid, ok ? 1u : 0u);
        if (ok) {
            *out = s;
            AddRef(s, nullptr);
            return true;
        }
        return false;
    }
    static uint32_t __fastcall AddRef(FakeHitNode *s, void *)
    {
        ++s->refs;
        return s->refs;
    }
    static uint32_t __fastcall Release(FakeHitNode *s, void *)
    {
        if (s->refs > 0) --s->refs;
        return s->refs;
    }
    static bool __fastcall FindExtension(FakeHitNode *s, void *, uint32_t iid, void **out, void *)
    {
        const bool ok = (s->ext != nullptr && iid == s->extIid);
        Log("%s.FindExt(%08x)->%u", s->tag, iid, ok ? 1u : 0u);
        if (ok) {
            *out = s->ext;
            FakeExtension::AddRef(s->ext, nullptr);
            return true;
        }
        return false;
    }
    static void __fastcall SetFlag(FakeHitNode *s, void *, uint32_t bit, bool val)
    {
        Log("%s.SetFlag(%u,%u)", s->tag, bit, val ? 1u : 0u);
        if (val) s->flags |= (1u << bit);
        else s->flags &= ~(1u << bit);
    }
    static bool __fastcall TestFlag(FakeHitNode *s, void *, uint32_t bit)
    {
        const bool r = (s->flags & (1u << bit)) != 0;
        Log("%s.TestFlag(%u)->%u", s->tag, bit, r ? 1u : 0u);
        return r;
    }
    static nGZSceneGraph::cRigidTransform *__fastcall GetWorldTransform(FakeHitNode *s, void *,
                                                                        nGZSceneGraph::cRigidTransform *out)
    {
        *out = s->worldXform;
        return out;
    }
    static nGZSceneGraph::cShapeRange *__fastcall GetShapes(FakeHitNode *s, void *, nGZSceneGraph::cShapeRange *out)
    {
        if (s->shapes.empty()) {
            out->mFirst = out->mCurrent = out->mEnd = nullptr;
        } else {
            out->mFirst = s->shapes.data();
            out->mCurrent = s->shapes.data();
            out->mEnd = s->shapes.data() + s->shapes.size();
        }
        return out;
    }
    static void __fastcall AddShape(FakeHitNode *s, void *, nGZSceneGraph::cIShape *sh)
    {
        Log("%s.AddShape(%s)", s->tag, DescribePtr(sh).c_str());
        s->shapes.push_back(sh);
    }
    static void **Table()
    {
        static void *t[100] = {};
        if (!t[0]) {
            t[0] = reinterpret_cast<void *>(&QI);
            t[1] = reinterpret_cast<void *>(&AddRef);
            t[2] = reinterpret_cast<void *>(&Release);
            t[24] = reinterpret_cast<void *>(&FindExtension);
            t[29] = reinterpret_cast<void *>(&SetFlag);
            t[48] = reinterpret_cast<void *>(&TestFlag);
            t[54] = reinterpret_cast<void *>(&GetWorldTransform);
            t[93] = reinterpret_cast<void *>(&GetShapes);
            t[94] = reinterpret_cast<void *>(&AddShape);
        }
        return t;
    }
    FakeHitNode() : vt(Table()) {}
};

struct RayScriptEntry {
    void *strategy;
    FakeHitNode *node;
    float t;
};

struct FakeRootScene {
    void **vt = nullptr;
    uint32_t refs = 0;
    std::vector<RayScriptEntry> script;
    std::array<size_t, 8> cursor{};

    static uint32_t __fastcall AddRef(FakeRootScene *s, void *)
    {
        ++s->refs;
        return s->refs;
    }
    static uint32_t __fastcall Release(FakeRootScene *s, void *)
    {
        if (s->refs > 0) --s->refs;
        return s->refs;
    }
    static void __fastcall AddChild(FakeRootScene *, void *, void *child)
    {
        Log("root.AddChild(%s)", DescribePtr(child).c_str());
    }
    static uint32_t __fastcall SceneRayCast(FakeRootScene *s, void *, float *tOut, void *strat,
                                            nGZCompGeom::cILinear3 *ray)
    {
        const nGZCompGeom::Vec3 o = ray->GetOrigin();
        const nGZCompGeom::Vec3 d = ray->GetDirection();
        for (size_t i = 0; i < s->script.size(); ++i) {
            if (s->script[i].strategy == strat) {
                RayScriptEntry e = s->script[i];
                s->script.erase(s->script.begin() + static_cast<ptrdiff_t>(i));
                if (e.node) {
                    *tOut = e.t;
                    Log("root.RayCast(%s,o=(%.2f,%.2f,%.2f),d=(%.2f,%.2f,%.2f))->%s@%.3f", DescribePtr(strat).c_str(),
                        o.x, o.y, o.z, d.x, d.y, d.z, e.node->tag, e.t);
                    return std::bit_cast<uint32_t>(e.node);
                }
                Log("root.RayCast(%s)->null", DescribePtr(strat).c_str());
                return 0;
            }
        }
        Log("root.RayCast(%s)->null", DescribePtr(strat).c_str());
        return 0;
    }
    static void **Table()
    {
        static void *t[98] = {};
        if (!t[1]) {
            t[1] = reinterpret_cast<void *>(&AddRef);
            t[2] = reinterpret_cast<void *>(&Release);
            t[45] = reinterpret_cast<void *>(&AddChild);
            t[92] = reinterpret_cast<void *>(&SceneRayCast);
        }
        return t;
    }
    FakeRootScene() : vt(Table()) {}
};

struct FakeQSM {
    void **vt = nullptr;
    FakeUnknown sNearer400, sNearer80000, sAny80000, sNearer440000, sAny800000, sNearer1000000, sAny10000000,
        sNearer20000000;
    static void *__fastcall GetNearer400(FakeQSM *s, void *) { return &s->sNearer400; }
    static void *__fastcall GetNearer80000(FakeQSM *s, void *) { return &s->sNearer80000; }
    static void *__fastcall GetAny80000(FakeQSM *s, void *) { return &s->sAny80000; }
    static void *__fastcall GetNearer440000(FakeQSM *s, void *) { return &s->sNearer440000; }
    static void *__fastcall GetAny800000(FakeQSM *s, void *) { return &s->sAny800000; }
    static void *__fastcall GetNearer1000000(FakeQSM *s, void *) { return &s->sNearer1000000; }
    static void *__fastcall GetAny10000000(FakeQSM *s, void *) { return &s->sAny10000000; }
    static void *__fastcall GetNearer20000000(FakeQSM *s, void *) { return &s->sNearer20000000; }
    static void **Table()
    {
        static void *t[24] = {};
        if (!t[3]) {
            t[3] = reinterpret_cast<void *>(&GetNearer400);
            t[5] = reinterpret_cast<void *>(&GetNearer440000);
            t[13] = reinterpret_cast<void *>(&GetNearer20000000);
            t[14] = reinterpret_cast<void *>(&GetNearer80000);
            t[15] = reinterpret_cast<void *>(&GetAny800000);
            t[16] = reinterpret_cast<void *>(&GetNearer1000000);
            t[18] = reinterpret_cast<void *>(&GetAny10000000);
            t[19] = reinterpret_cast<void *>(&GetAny80000);
        }
        return t;
    }
    FakeQSM() : vt(Table())
    {
        sNearer400.tag = "N400";
        sNearer80000.tag = "N80000";
        sAny80000.tag = "A80000";
        sNearer440000.tag = "N440000";
        sAny800000.tag = "A800000";
        sNearer1000000.tag = "N1000000";
        sAny10000000.tag = "A10000000";
        sNearer20000000.tag = "N20000000";
    }
};

struct FakeSceneMgrRich {
    void **vt = nullptr;
    FakeRootScene *root = nullptr;
    FakeViewerRich *viewer = nullptr;
    int32_t firstFrame = 0;
    uint8_t frameFlags[8] = {1, 1, 1, 1, 1, 1, 1, 1}; // indexed by level + 2

    static void *__fastcall GetScene(FakeSceneMgrRich *s, void *) { return s->root; }
    static void *__fastcall GetViewer(FakeSceneMgrRich *s, void *) { return s->viewer; }
    static int32_t __fastcall FirstFrame(FakeSceneMgrRich *s, void *) { return s->firstFrame; }
    static uint8_t __fastcall FrameFlag(FakeSceneMgrRich *s, void *, int32_t level)
    {
        const int32_t idx = level + 2;
        const uint8_t v = (idx >= 0 && idx < 8) ? s->frameFlags[idx] : 0;
        Log("sceneMgr.FrameFlag(%d)->%u", level, v);
        return v;
    }
    static void **Table()
    {
        static void *t[24] = {};
        if (!t[17]) {
            t[17] = reinterpret_cast<void *>(&GetScene);
            t[18] = reinterpret_cast<void *>(&GetViewer);
            t[19] = reinterpret_cast<void *>(&FirstFrame);
            t[22] = reinterpret_cast<void *>(&FrameFlag);
        }
        return t;
    }
    FakeSceneMgrRich() : vt(Table()) {}
};

struct FakeCamMgrRich {
    void **vt = nullptr;
    int32_t activeIdx = 2;
    FakeVBaseEntity *activeCam = nullptr;

    static void __fastcall Update(FakeCamMgrRich *, void *, uint32_t dt) { Log("camMgr.Update(%u)", dt); }
    static bool __fastcall SetActive(FakeCamMgrRich *s, void *, int32_t idx)
    {
        Log("camMgr.SetActive(%d)", idx);
        s->activeIdx = idx;
        return true;
    }
    static int32_t __fastcall GetActiveIndex(FakeCamMgrRich *s, void *)
    {
        Log("camMgr.GetActiveIndex->%d", s->activeIdx);
        return s->activeIdx;
    }
    static bool __fastcall ActivateController(FakeCamMgrRich *, void *, const char *name)
    {
        Log("camMgr.Activate('%s')", name);
        return true;
    }
    static void __fastcall SetClearColor(FakeCamMgrRich *, void *, uint8_t r, uint8_t g, uint8_t b)
    {
        Log("camMgr.SetClearColor(%u,%u,%u)", r, g, b);
    }
    static void *__fastcall GetActiveController(FakeCamMgrRich *s, void *)
    {
        Log("camMgr.GetActive");
        return s->activeCam;
    }
    static void **Table()
    {
        static void *t[44] = {};
        if (!t[20]) {
            t[20] = reinterpret_cast<void *>(&ActivateController);
            t[21] = reinterpret_cast<void *>(&SetActive);
            t[25] = reinterpret_cast<void *>(&Update);
            t[29] = reinterpret_cast<void *>(&SetClearColor);
            t[37] = reinterpret_cast<void *>(&GetActiveController);
            t[38] = reinterpret_cast<void *>(&GetActiveIndex);
        }
        return t;
    }
    FakeCamMgrRich() : vt(Table()) {}
};

struct FakeSGSystemRich {
    void **vt = nullptr;
    uint32_t refs = 0;
    FakeSceneMgrRich *sceneMgr = nullptr;
    FakeFloorMgr *floorMgr = nullptr;
    FakeQSM *qsm = nullptr;
    FakeCamMgrRich *camMgr = nullptr;
    FakeRoofMgr *roofMgr = nullptr;
    bool cinematic = false;
    uint32_t prerenderCount = 0;

    static uint32_t __fastcall AddRef(FakeSGSystemRich *s, void *)
    {
        ++s->refs;
        return s->refs;
    }
    static uint32_t __fastcall Release(FakeSGSystemRich *s, void *)
    {
        if (s->refs > 0) --s->refs;
        return s->refs;
    }
    static void __fastcall Update(FakeSGSystemRich *, void *) { Log("sgSys.Update"); }
    static void __fastcall SetPrerender(FakeSGSystemRich *s, void *, uint32_t v)
    {
        Log("sgSys.SetPrerender(%u)", v);
        s->prerenderCount = v;
    }
    static void *__fastcall GetSceneMgr(FakeSGSystemRich *s, void *) { return s->sceneMgr; }
    static void *__fastcall GetFloorMgr(FakeSGSystemRich *s, void *) { return s->floorMgr; }
    static void *__fastcall GetQSM(FakeSGSystemRich *s, void *) { return s->qsm; }
    static void *__fastcall GetCamMgr(FakeSGSystemRich *s, void *) { return s->camMgr; }
    static bool __fastcall IsCinematic(FakeSGSystemRich *s, void *) { return s->cinematic; }
    static uint32_t __fastcall GetPrerender(FakeSGSystemRich *s, void *) { return s->prerenderCount; }
    static void *__fastcall GetRoofMgr(FakeSGSystemRich *s, void *) { return s->roofMgr; }
    static void **Table()
    {
        static void *t[64] = {};
        if (!t[1]) {
            t[1] = reinterpret_cast<void *>(&AddRef);
            t[2] = reinterpret_cast<void *>(&Release);
            t[17] = reinterpret_cast<void *>(&Update);
            t[30] = reinterpret_cast<void *>(&SetPrerender);
            t[33] = reinterpret_cast<void *>(&GetSceneMgr);
            t[38] = reinterpret_cast<void *>(&GetFloorMgr);
            t[46] = reinterpret_cast<void *>(&GetQSM);
            t[53] = reinterpret_cast<void *>(&GetCamMgr);
            t[56] = reinterpret_cast<void *>(&IsCinematic);
            t[57] = reinterpret_cast<void *>(&GetPrerender);
            t[58] = reinterpret_cast<void *>(&GetRoofMgr);
        }
        return t;
    }
    FakeSGSystemRich() : vt(Table()) {}
    nTSSG::cITSSGSystem *AsSGSystem() { return reinterpret_cast<nTSSG::cITSSGSystem *>(this); }
};

struct FakeToolbarRich {
    void **vt = nullptr;
    uint32_t panelMode = 0;
    int32_t level = 1;
    int32_t view = 2;
    FakeUserTool *tool = nullptr;
    void *winSceneGraphFace248 = nullptr;

    static uint32_t __fastcall PanelMode(FakeToolbarRich *s, void *) { return s->panelMode; }
    static int32_t __fastcall Level(FakeToolbarRich *s, void *) { return s->level; }
    static void __fastcall SetLevel(FakeToolbarRich *s, void *, uint32_t v)
    {
        Log("tb.SetLevel(%u)", v);
        s->level = static_cast<int32_t>(v);
    }
    static int32_t __fastcall View(FakeToolbarRich *s, void *) { return s->view; }
    static void __fastcall SetView(FakeToolbarRich *s, void *, uint32_t v)
    {
        Log("tb.SetView(%u)", v);
        s->view = static_cast<int32_t>(v);
    }
    static void *__fastcall Window90(FakeToolbarRich *s, void *) { return s->tool; }
    static void *__fastcall GetWinSG(FakeToolbarRich *s, void *) { return s->winSceneGraphFace248; }
    static void **Table()
    {
        static void *t[96] = {};
        if (!t[23]) {
            t[23] = reinterpret_cast<void *>(&PanelMode);
            t[26] = reinterpret_cast<void *>(&Level);
            t[27] = reinterpret_cast<void *>(&SetLevel);
            t[28] = reinterpret_cast<void *>(&View);
            t[29] = reinterpret_cast<void *>(&SetView);
            t[36] = reinterpret_cast<void *>(&Window90);
            t[80] = reinterpret_cast<void *>(&GetWinSG);
        }
        return t;
    }
    FakeToolbarRich() : vt(Table()) {}
};

struct FakeGlobalsRich {
    void **vt = nullptr;
    FakeNeighborhood *hood = nullptr;
    void *objTable = nullptr;
    FakeGameStateController *stateCtrl = nullptr;
    static void *__fastcall GetNeighborhood(FakeGlobalsRich *s, void *) { return s->hood; }
    static void *__fastcall GetObjectTable(FakeGlobalsRich *s, void *) { return s->objTable; }
    static void *__fastcall GetStateCtrl(FakeGlobalsRich *s, void *) { return s->stateCtrl; }
    static void *__fastcall GetCamFx(FakeGlobalsRich *, void *) { return nullptr; }
    static void **Table()
    {
        static void *t[36] = {};
        if (!t[6]) {
            t[6] = reinterpret_cast<void *>(&GetNeighborhood);
            t[23] = reinterpret_cast<void *>(&GetStateCtrl);
            t[26] = reinterpret_cast<void *>(&GetObjectTable);
            t[30] = reinterpret_cast<void *>(&GetCamFx);
        }
        return t;
    }
    FakeGlobalsRich() : vt(Table()) {}
};

struct FakeCurvedPools {
    void **vt = nullptr;
    bool inPool = false;
    static bool __fastcall FindPoolAt(FakeCurvedPools *s, void *, float x, float y, void *)
    {
        Log("pools.FindPoolAt(%.2f,%.2f)->%u", x, y, s->inPool ? 1u : 0u);
        return s->inPool;
    }
    static void **Table()
    {
        static void *t[20] = {};
        if (!t[14]) t[14] = reinterpret_cast<void *>(&FindPoolAt);
        return t;
    }
    FakeCurvedPools() : vt(Table()) {}
};

struct FakeWorldDB {
    void **vt = nullptr;
    int32_t minX = 0, maxX = 20, minY = 0, maxY = 30, maxLevel = 4;
    bool inWorld = true;
    std::vector<int32_t> tileObjIds;
    FakeCurvedPools curvedPools;

    static int32_t __fastcall GetMinX(FakeWorldDB *s, void *) { return s->minX; }
    static int32_t __fastcall GetMaxX(FakeWorldDB *s, void *) { return s->maxX; }
    static int32_t __fastcall GetMinY(FakeWorldDB *s, void *) { return s->minY; }
    static int32_t __fastcall GetMaxY(FakeWorldDB *s, void *) { return s->maxY; }
    static int32_t __fastcall GetMaxLevel(FakeWorldDB *s, void *) { return s->maxLevel; }
    static bool __fastcall IsInWorldPoint(FakeWorldDB *s, void *, const nTSWorld::WorldPoint *)
    {
        Log("worldDB.IsInWorld->%u", s->inWorld ? 1u : 0u);
        return s->inWorld;
    }
    static int32_t __fastcall CountObjects(FakeWorldDB *s, void *, const nTSWorld::WorldTile *t)
    {
        Log("worldDB.CountObj(%d,%d,%d)->%u", t->x, t->y, t->level, static_cast<unsigned>(s->tileObjIds.size()));
        return static_cast<int32_t>(s->tileObjIds.size());
    }
    static int32_t __fastcall GetObjectAt(FakeWorldDB *s, void *, int32_t idx, const nTSWorld::WorldTile *, bool)
    {
        return s->tileObjIds[static_cast<size_t>(idx)];
    }
    static void *__fastcall GetCurvedPools(FakeWorldDB *s, void *) { return &s->curvedPools; }
    static void **Table()
    {
        static void *t[100] = {};
        if (!t[38]) {
            t[38] = reinterpret_cast<void *>(&GetCurvedPools);
            t[65] = reinterpret_cast<void *>(&CountObjects);
            t[67] = reinterpret_cast<void *>(&GetObjectAt);
            t[69] = reinterpret_cast<void *>(&IsInWorldPoint);
            t[81] = reinterpret_cast<void *>(&GetMinX);
            t[82] = reinterpret_cast<void *>(&GetMinY);
            t[83] = reinterpret_cast<void *>(&GetMaxX);
            t[84] = reinterpret_cast<void *>(&GetMaxY);
            t[89] = reinterpret_cast<void *>(&GetMaxLevel);
        }
        return t;
    }
    FakeWorldDB() : vt(Table()) {}
};

struct FakePartitions {
    void **vt = nullptr;
    uint32_t wallId = 5;
    bool hasFence = false;
    static uint32_t __fastcall GetWallId(FakePartitions *s, void *, const void *)
    {
        Log("part.GetWallId->%u", s->wallId);
        return s->wallId;
    }
    static bool __fastcall HasFenceSegment(FakePartitions *s, void *, const void *)
    {
        Log("part.HasFence->%u", s->hasFence ? 1u : 0u);
        return s->hasFence;
    }
    static void **Table()
    {
        static void *t[64] = {};
        if (!t[28]) {
            t[28] = reinterpret_cast<void *>(&HasFenceSegment);
            t[50] = reinterpret_cast<void *>(&GetWallId);
        }
        return t;
    }
    FakePartitions() : vt(Table()) {}
};

// Fake cTSObject + ObjectTracker + GscObjectTable for FindTileObjectAtPoint
struct FakeTSObject;
struct FakeTrackerHost {
    void **vt = nullptr;
    FakeTSObject *mainObj = nullptr;
    static void *__fastcall GetMainObject(FakeTrackerHost *s, void *)
    {
        Log("host.GetMainObj");
        return s->mainObj;
    }
    static void **Table()
    {
        static void *t[24] = {};
        if (!t[11]) t[11] = reinterpret_cast<void *>(&GetMainObject);
        return t;
    }
    FakeTrackerHost() : vt(Table()) {}
};

struct FakeTracker {
    void **vt = nullptr;
    uint32_t refs = 0;
    FakeTrackerHost *host = nullptr;
    static uint32_t __fastcall AddRef(FakeTracker *s, void *) { return ++s->refs; }
    static uint32_t __fastcall Release(FakeTracker *s, void *) { return s->refs ? --s->refs : 0; }
    static void *__fastcall GetHost(FakeTracker *s, void *)
    {
        Log("tracker.GetHost");
        return s->host;
    }
    static void **Table()
    {
        static void *t[16] = {};
        if (!t[1]) {
            t[1] = reinterpret_cast<void *>(&AddRef);
            t[2] = reinterpret_cast<void *>(&Release);
            t[6] = reinterpret_cast<void *>(&GetHost);
        }
        return t;
    }
    FakeTracker() : vt(Table()) {}
};

struct FakeTSObject {
    void **vt = nullptr;
    const char *tag = "tsObj";
    uint32_t refs = 0;
    uint16_t attr62 = 0;
    bool forwards = false;
    FakeTracker *tracker = nullptr;
    FakeVBaseEntity *modelObj = nullptr;

    static bool __fastcall QI(FakeTSObject *s, void *, uint32_t iid, void **out)
    {
        const bool ok = (iid == 0x5a6216f6u && s->tracker != nullptr);
        Log("%s.QI(%08x)->%u", s->tag, iid, ok ? 1u : 0u);
        if (ok) {
            *out = s->tracker;
            FakeTracker::AddRef(s->tracker, nullptr);
            return true;
        }
        return false;
    }
    static uint32_t __fastcall AddRef(FakeTSObject *s, void *) { return ++s->refs; }
    static uint32_t __fastcall Release(FakeTSObject *s, void *) { return s->refs ? --s->refs : 0; }
    static int16_t __fastcall GetAttribute(FakeTSObject *s, void *, uint32_t attr)
    {
        Log("%s.GetAttr(%x)->%x", s->tag, attr, s->attr62);
        return static_cast<int16_t>(s->attr62);
    }
    static bool __fastcall ForwardsPrimitives(FakeTSObject *s, void *)
    {
        Log("%s.Forwards->%u", s->tag, s->forwards ? 1u : 0u);
        return s->forwards;
    }
    static bool __fastcall FindModelInterface(FakeTSObject *s, void *, uint32_t clsid, uint32_t iid, void **out)
    {
        const bool ok = (s->modelObj != nullptr);
        Log("%s.FindModel(%08x,%08x)->%u", s->tag, clsid, iid, ok ? 1u : 0u);
        if (ok) {
            *out = s->modelObj;
            return true;
        }
        return false;
    }
    static void **Table()
    {
        static void *t[120] = {};
        if (!t[0]) {
            t[0] = reinterpret_cast<void *>(&QI);
            t[1] = reinterpret_cast<void *>(&AddRef);
            t[2] = reinterpret_cast<void *>(&Release);
            t[9] = reinterpret_cast<void *>(&FindModelInterface);
            t[13] = reinterpret_cast<void *>(&GetAttribute);
            t[104] = reinterpret_cast<void *>(&ForwardsPrimitives);
        }
        return t;
    }
    FakeTSObject() : vt(Table()) {}
};

struct FakeObjectTable {
    void **vt = nullptr;
    FakeTSObject *objs[4] = {};
    static void *__fastcall FindObject(FakeObjectTable *s, void *, int32_t id)
    {
        Log("objTbl.Find(%d)", id);
        if (id >= 1 && id <= 4) return s->objs[id - 1];
        return nullptr;
    }
    static void **Table()
    {
        static void *t[32] = {};
        if (!t[29]) t[29] = reinterpret_cast<void *>(&FindObject);
        return t;
    }
    FakeObjectTable() : vt(Table()) {}
};

// Global state for picking/draw stand-ins.
struct PickEnv {
    RawLangMgr langMgr;
    RawLangUtility langUtil;
    RawResMgr resMgr;
    RawAccelRes accelRes;
    RawCOMSimple comSimple;
    RawUIDefaults uiDefaults;
    RawGraphicSystem gfx;
    FakeBuffer buf;
    FakeWinBitmap bmpWin;
    FakeFont fontPrimary, fontFallback;

    FakeDrawContext drawCtx;
    FakeCanvas canvas;
    FakeDisplayList dispList;
    FakeDeviceDX device;
    FakeNeighborhood hood;
    FakeFloorMgr floorMgr;
    FakeRoofMgr roofMgr;
    FakeViewerRich viewer;
    FakeRootScene root;
    FakeQSM qsm;
    FakeSceneMgrRich sceneMgr;
    FakeCamMgrRich camMgr;
    FakeVBaseEntity activeCam;
    FakeSGSystemRich sgSys;
    FakeToolbarRich toolbar;
    FakeUserTool userTool;
    FakeGlobalsRich globals;
    FakeGameStateController stateCtrl;
    FakeWorldDB worldDB;
    FakePartitions partitions;
    FakeObjectTable objTable;
    FakeMessageServer msgSrv;
    FakeWinMgr winMgr;
    FakeWin mainWin;
    FakeCursorManager cursorMgr;
    FakeFramework fw;

    void *comPtr = nullptr;
    void *sgSysPtr = nullptr;
    void *toolbarPtr = nullptr;
    void *stateCtrlPtr = nullptr;
    void *langMgrPtr = nullptr;

    // Scripted world helper answers
    int32_t withTileLevel = 0;
    std::vector<int32_t> withTileLevelQueue;
    bool isPosSupported = true;
    std::vector<bool> isPosSupportedQueue;
    bool hasFloorAt = true;
    std::vector<bool> hasFloorAtQueue;
    bool isBelowDeck = false;
    bool isDeckFound = false;
    bool nearestWallOk = true;
    nTSSG::WallSegment nearestWallSeg{};
    double groundHeight = 0.0;
    bool isKind3 = false;
    FakeVBaseEntity *nearestObjAnswer = nullptr;
    std::vector<FakeVBaseEntity *> nearestObjQueue;
    std::vector<std::pair<bool, float>> boundHitQueue;
    FakeHitNode *comShapeRef = nullptr;
    FakeShape *comShape = nullptr;
    FakeUnknown comGeom;

    void Reset()
    {
        ClearNames();
        langMgr = RawLangMgr{};
        langUtil = RawLangUtility{};
        resMgr = RawResMgr{};
        accelRes = RawAccelRes{};
        comSimple = RawCOMSimple{};
        uiDefaults = RawUIDefaults{};
        gfx = RawGraphicSystem{};
        buf = FakeBuffer{};
        bmpWin.Reset("bmpWin", "bmpInnerWin");
        fontPrimary = FakeFont{};
        fontPrimary.tag = "fontPrimary";
        fontFallback = FakeFont{};
        fontFallback.tag = "fontFallback";

        drawCtx = FakeDrawContext{};
        canvas = FakeCanvas{};
        dispList = FakeDisplayList{};
        device = FakeDeviceDX{};
        hood = FakeNeighborhood{};
        floorMgr = FakeFloorMgr{};
        roofMgr = FakeRoofMgr{};
        viewer = FakeViewerRich{};
        root = FakeRootScene{};
        qsm = FakeQSM{};
        sceneMgr = FakeSceneMgrRich{};
        camMgr = FakeCamMgrRich{};
        activeCam.Init("activeCam");
        sgSys = FakeSGSystemRich{};
        toolbar = FakeToolbarRich{};
        userTool = FakeUserTool{};
        globals = FakeGlobalsRich{};
        stateCtrl = FakeGameStateController{};
        worldDB = FakeWorldDB{};
        partitions = FakePartitions{};
        objTable = FakeObjectTable{};
        msgSrv = FakeMessageServer{};
        winMgr = FakeWinMgr{};
        mainWin.ResetWin("mainWin");
        cursorMgr = FakeCursorManager{};
        fw = FakeFramework{};

        langMgr.util = &langUtil;
        uiDefaults.primaryFont = &fontPrimary;
        uiDefaults.fallbackFont = &fontFallback;
        gfx.buf = &buf;

        sceneMgr.root = &root;
        sceneMgr.viewer = &viewer;
        camMgr.activeCam = &activeCam;
        sgSys.sceneMgr = &sceneMgr;
        sgSys.floorMgr = &floorMgr;
        sgSys.qsm = &qsm;
        sgSys.camMgr = &camMgr;
        sgSys.roofMgr = &roofMgr;
        toolbar.tool = &userTool;
        globals.hood = &hood;
        globals.objTable = &objTable;
        globals.stateCtrl = &stateCtrl;
        winMgr.mainWin = &mainWin;
        winMgr.cursorMgr = &cursorMgr;

        comPtr = &comSimple;
        sgSysPtr = &sgSys;
        toolbarPtr = &toolbar;
        stateCtrlPtr = &stateCtrl;
        langMgrPtr = &langMgr;

        withTileLevel = 0;
        withTileLevelQueue.clear();
        isPosSupported = true;
        isPosSupportedQueue.clear();
        hasFloorAt = true;
        hasFloorAtQueue.clear();
        isBelowDeck = false;
        isDeckFound = false;
        nearestWallOk = true;
        nearestWallSeg = {{1.0f, 2.0f, 0}, {2.0f, 2.0f, 0}};
        groundHeight = 0.0;
        isKind3 = false;
        nearestObjAnswer = nullptr;
        nearestObjQueue.clear();
        boundHitQueue.clear();
        comShapeRef = nullptr;
        comShape = nullptr;
        comGeom = FakeUnknown{};
        comGeom.tag = "segGeom";

        Name(&buf, "buf");
        Name(&bmpWin, "bmpWin");
        Name(&bmpWin.win, "bmpInnerWin");
        Name(&qsm.sNearer400, "N400");
        Name(&qsm.sNearer80000, "N80000");
        Name(&qsm.sAny80000, "A80000");
        Name(&qsm.sNearer440000, "N440000");
        Name(&qsm.sAny800000, "A800000");
        Name(&qsm.sNearer1000000, "N1000000");
        Name(&qsm.sAny10000000, "A10000000");
        Name(&qsm.sNearer20000000, "N20000000");
        Name(&comGeom, "segGeom");
    }
};

PickEnv *gE = nullptr;

// ---- Stand-in shims ----
void *__cdecl S_COM() { return gE->comPtr; }
void *__cdecl S_SG() { return gE->sgSysPtr; }
void *__cdecl S_Toolbar() { return gE->toolbarPtr; }
void *__cdecl S_Globals() { return &gE->globals; }
void *__cdecl S_StateCtrl() { return gE->stateCtrlPtr; }
void *__cdecl S_MsgSrv() { return &gE->msgSrv; }
void *__cdecl S_WinMgr() { return &gE->winMgr; }
void *__cdecl S_UIDefaults() { return &gE->uiDefaults; }
void *__cdecl S_Gfx() { return &gE->gfx; }
void *__cdecl S_Detail() { return &gE->dispList; }
void *__cdecl S_Device() { return &gE->device; }
void *__cdecl S_WorldDB() { return &gE->worldDB; }
void *__cdecl S_Partitions() { return &gE->partitions; }
uint32_t __stdcall S_ColorBits(uint32_t fmt)
{
    Log("ColorFormatBits(%u)->32", fmt);
    return 32;
}

int32_t *__cdecl S_PosToTile(int32_t *out, const float *pos)
{
    out[0] = static_cast<int32_t>(std::floor(pos[0]));
    out[1] = static_cast<int32_t>(std::floor(pos[1]));
    std::memcpy(&out[2], &pos[2], 4);
    return out;
}
worldmath::TileQuadrant *__cdecl S_PosToQuad(worldmath::TileQuadrant *out, const float *pos)
{
    out->x = static_cast<int32_t>(std::floor(pos[0]));
    out->y = static_cast<int32_t>(std::floor(pos[1]));
    std::memcpy(&out->level, &pos[2], 4);
    out->quadrant = 1;
    return out;
}
int32_t *__cdecl S_WithTileValue(int32_t *out, const int32_t *in)
{
    out[0] = in[0];
    out[1] = in[1];
    int32_t lvl = gE->withTileLevel;
    if (!gE->withTileLevelQueue.empty()) {
        lvl = gE->withTileLevelQueue.front();
        gE->withTileLevelQueue.erase(gE->withTileLevelQueue.begin());
    }
    out[2] = lvl;
    return out;
}
bool __cdecl S_IsPosSupported(const nTSWorld::WorldPoint *pt, bool allowStruct, bool skipVis, bool allowPool)
{
    bool ans = gE->isPosSupported;
    if (!gE->isPosSupportedQueue.empty()) {
        ans = gE->isPosSupportedQueue.front();
        gE->isPosSupportedQueue.erase(gE->isPosSupportedQueue.begin());
    }
    Log("IsPosSupported(%.2f,%.2f,%d,as=%u,sv=%u,ap=%u)->%u", pt->x, pt->y, pt->level, allowStruct ? 1u : 0u,
        skipVis ? 1u : 0u, allowPool ? 1u : 0u, ans ? 1u : 0u);
    return ans;
}
bool __cdecl S_HasFloorAt(const nTSWorld::WorldPoint *pt, bool allowStruct, bool skipVis, bool allowPool)
{
    bool ans = gE->hasFloorAt;
    if (!gE->hasFloorAtQueue.empty()) {
        ans = gE->hasFloorAtQueue.front();
        gE->hasFloorAtQueue.erase(gE->hasFloorAtQueue.begin());
    }
    Log("HasFloorAt(%.2f,%.2f,%d,as=%u,sv=%u,ap=%u)->%u", pt->x, pt->y, pt->level, allowStruct ? 1u : 0u,
        skipVis ? 1u : 0u, allowPool ? 1u : 0u, ans ? 1u : 0u);
    return ans;
}
bool __cdecl S_IsBelowDeck(const worldmath::TileQuadrant *q)
{
    Log("IsBelowDeck(%d,%d,%d)->%u", q->x, q->y, q->level, gE->isBelowDeck ? 1u : 0u);
    return gE->isBelowDeck;
}
bool __cdecl S_IsDeckFound(const worldmath::TileQuadrant *q)
{
    Log("IsDeckFound(%d,%d,%d)->%u", q->x, q->y, q->level, gE->isDeckFound ? 1u : 0u);
    return gE->isDeckFound;
}
bool __cdecl S_NearestWall(const float *pos, float *out)
{
    Log("NearestWall(%.2f,%.2f,%.2f)->%u", pos[0], pos[1], pos[2], gE->nearestWallOk ? 1u : 0u);
    if (gE->nearestWallOk) {
        std::memcpy(out, &gE->nearestWallSeg, sizeof(gE->nearestWallSeg));
    }
    return gE->nearestWallOk;
}
worldmath::TileQuadrant *__cdecl S_SegToQuad(worldmath::TileQuadrant *out, const float *rect)
{
    out->x = static_cast<int32_t>(rect[0]);
    out->y = static_cast<int32_t>(rect[1]);
    std::memcpy(&out->level, &rect[2], 4);
    out->quadrant = 1;
    return out;
}
bool __cdecl S_IsKind3(const uint32_t *id)
{
    Log("IsKind3(%u)->%u", *id, gE->isKind3 ? 1u : 0u);
    return gE->isKind3;
}
double __cdecl S_GroundHeight(const nTSWorld::WorldPoint *pt)
{
    Log("GroundHeight(%.2f,%.2f,%d)->%.2f", pt->x, pt->y, pt->level, gE->groundHeight);
    return gE->groundHeight;
}
nTSWorld::WorldPoint *__cdecl S_WithLevelOfGround(nTSWorld::WorldPoint *out, const float *in)
{
    out->x = in[0];
    out->y = in[1];
    out->level = gE->withTileLevel;
    return out;
}
nGZSceneGraph::NodeInterfaceRef *__fastcall S_AssignNearest(nGZSceneGraph::NodeInterfaceRef *self, void *,
                                                            nGZSceneGraph::cICompositionTreeNode *, uint32_t iid)
{
    FakeVBaseEntity *ans = gE->nearestObjAnswer;
    if (!gE->nearestObjQueue.empty()) {
        ans = gE->nearestObjQueue.front();
        gE->nearestObjQueue.erase(gE->nearestObjQueue.begin());
    }
    Log("AssignNearest(%08x)->%s", iid, ans ? ans->vbase.tag : "null");
    self->pointer = ans;
    if (ans) FakeBehaviorFace::AddRef(&ans->vbase, nullptr);
    return self;
}
nGZSceneGraph::cIGeometryNode **__cdecl S_MakeSegBox(nGZSceneGraph::cIGeometryNode **out, const float *s,
                                                     const float *e, float r)
{
    Log("MakeSegBox((%.2f,%.2f,%.2f)->(%.2f,%.2f,%.2f),r=%.3f)", s[0], s[1], s[2], e[0], e[1], e[2], r);
    *out = reinterpret_cast<nGZSceneGraph::cIGeometryNode *>(&gE->comGeom);
    gE->comGeom.AddRef();
    return out;
}
// Stand-in for cRZString::Sprintf (0x1ad6f7) so original CRT locale tables are never touched in difftest.
cRZString *__cdecl S_Sprintf(cRZString *self, const char *fmt, ...)
{
    char text[512];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(text, sizeof(text), fmt, args);
    va_end(args);
    self->mString = text;
    return self;
}

int __cdecl S_NoopAtExit(void(__cdecl *)()) { return 0; }

void __fastcall S_GZWinCtor(void *self, void *)
{
    std::memset(static_cast<uint8_t *>(self) + 4, 0, 0xf4);
    void *vt = GameAddress<void>(cGZWin::kVTable);
    std::memcpy(self, &vt, sizeof(vt));
    if (gE) {
        auto *win = static_cast<cGZWin *>(self);
        win->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&gE->winMgr);
        win->mArea[0] = 0;
        win->mArea[1] = 0;
        win->mArea[2] = 800;
        win->mArea[3] = 600;
    }
}

void __fastcall S_GZWinDtor(void *self, void *)
{
    void *vt = GameAddress<void>(cGZWin::kVTable);
    std::memcpy(self, &vt, sizeof(vt));
}

struct FakeBound {
    void **vt = nullptr;
    static bool __fastcall FirstHitRayIn(FakeBound *b, void *, float *tOut, const AffineTransform3 *frame,
                                         const nGZCompGeom::Ray3 *)
    {
        bool ok = false;
        float t = 0.0f;
        if (!gE->boundHitQueue.empty()) {
            ok = gE->boundHitQueue.front().first;
            t = gE->boundHitQueue.front().second;
            gE->boundHitQueue.erase(gE->boundHitQueue.begin());
        }
        Log("FirstHitRayIn(%s,flags=%u,off=(%.1f,%.1f,%.1f))->%u@%.4f", DescribePtr(b).c_str(), frame->mFlags,
            frame->mOffset[0], frame->mOffset[1], frame->mOffset[2], ok ? 1u : 0u, t);
        if (ok) *tOut = t;
        return ok;
    }
    static void **Table()
    {
        static void *t[34] = {};
        if (!t[30]) t[30] = reinterpret_cast<void *>(&FirstHitRayIn);
        return t;
    }
    FakeBound() : vt(Table()) {}
};

// Framework stand-in that returns our FakeCanvas for service 0xa3460deb.
struct CanvasFramework : public FakeFramework {
    FakeCanvas *canvas = nullptr;
    bool GetSystemService(uint32_t serviceId, uint32_t iid, void **ppv) override
    {
        if (serviceId == 0xa3460debu && iid == nGZGraphic4::cIGZCanvas::kIid && canvas) {
            *ppv = canvas;
            FakeCanvas::AddRef(canvas, nullptr);
            return true;
        }
        return FakeFramework::GetSystemService(serviceId, iid, ppv);
    }
};

// COM stand-in that handles indicator cIGZWinBitmap (0x82fe68c4) + DrawDebugPickingRay shapeRef/shape.
struct RichCOM : public cIGZCOM {
    FakeWinBitmap *bmpWin = nullptr;
    FakeHitNode *shapeRef = nullptr;
    FakeShape *shape = nullptr;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t GetClassObject(uint32_t clsid, uint32_t iid, void **out) override
    {
        Log("com.GetClassObject(%08x,%08x)", clsid, iid);
        if (clsid == cIGZWinBitmap::kClassID && iid == cIGZWinBitmap::kIID && bmpWin) {
            *out = bmpWin;
            bmpWin->AddRef();
            return 1;
        }
        if (clsid == 0x65245517u && iid == nGZSceneGraph::cIShapeRefNode::kIid && shapeRef) {
            *out = shapeRef;
            FakeHitNode::AddRef(shapeRef, nullptr);
            return 1;
        }
        if (clsid == 0xfc6eb1f7u && iid == nGZSceneGraph::cIShape::kIid && shape) {
            *out = shape;
            FakeShape::AddRef(shape, nullptr);
            return 1;
        }
        *out = nullptr;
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

struct CachedGlobalsGuard {
    void *savedFw, *savedLang, *savedRes;
    CachedGlobalsGuard()
    {
        savedFw = ts2_rva_10c9378;
        savedLang = ts2_rva_10f51c8;
        savedRes = ts2_rva_10f51a8;
    }
    ~CachedGlobalsGuard()
    {
        ts2_rva_10c9378 = savedFw;
        ts2_rva_10f51c8 = savedLang;
        ts2_rva_10f51a8 = savedRes;
    }
};

// Helper to construct a clean cTSWinSceneGraph on either side for slot testing (uses real cGZWin::ctor stand-in).
struct MinimalWinSceneGraphStandIns {
    shape::StandIn gzCtor{0x92ff2a, const_cast<uint8_t *>(&GZWINFX_Ctor), &S_GZWinCtor};
    shape::StandIn gzDtor{0x930094, const_cast<uint8_t *>(&GZWINFX_Dtor), &S_GZWinDtor};
    shape::StandIn sprintfStand{0x1ad6f7u, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &S_Sprintf};
    shape::StandIn gzSetArea{0x932914, shape::OurVirtualBody<cGZWin>(&cGZWin::SetArea), &StandGZWinSetArea};
    shape::StandIn gzSetFlag{0x932c88, shape::OurVirtualBody<cGZWin>(&cGZWin::SetFlag), &StandGZWinSetFlag};
    shape::StandIn gzSetCursor{0x932be5, shape::OurVirtualBody<cGZWin>(&cGZWin::SetCursor), &StandGZWinSetCursor};
    shape::StandIn gzInsertChild{0x93061a, shape::OurVirtualBody<cGZWin>(&cGZWin::InsertChild), &StandGZWinInsertChild};
    shape::StandIn com{0x1ae18d, &GZCOM, &S_COM};
    shape::StandIn sgSys{0x211da3, &nTSSG::GetCachedStateService, &S_SG};
    shape::StandIn tb{0x20de51, &GetCachedSingletonB, &S_Toolbar};
    shape::StandIn glob{0x20ddfb, &TSGlobals, &S_Globals};
    shape::StandIn stateCtrl{0x20dde0, &GetGameStateController, &S_StateCtrl};
    shape::StandIn msgSrv{0x9c5a89, &GetCachedMessageServer, &S_MsgSrv};
    shape::StandIn winMgr{0x9c5bd6, &GetCachedServiceObjectD, &S_WinMgr};
    shape::StandIn uiDef{0x9c5baa, &GetCachedServiceObjectB, &S_UIDefaults};
    shape::StandIn gfx{0x9c5a05, &GetGraphicSystem, &S_Gfx};
    shape::StandIn colorBits{0x5ba211, &ColorFormatBits, &S_ColorBits};
    shape::StandIn detail{0xaead80, &nGZSceneGraph::GetDetailObject, &S_Detail};
    shape::StandIn dev{0x18ae40, &nGZGraphic4::GetCurrentDeviceCached, &S_Device};
    shape::StandIn worldDB1{0x20e0b2, &GetWorldDB, &S_WorldDB};
    shape::StandIn worldDB2{0x212e61, &worldsvc::GetWorldDB, &S_WorldDB};
    shape::StandIn parts{0x20de97, &GetWallPartitions, &S_Partitions};
    shape::StandIn posToTile{0x7dd9d0, &worldmath::PositionToTile, &S_PosToTile};
    shape::StandIn posToQuad{0x7dd6c0, &worldmath::PositionToTileQuadrant, &S_PosToQuad};
    shape::StandIn withTile{0x7ddd30, &worldmath::WithTileValue, &S_WithTileValue};
    shape::StandIn isPosSup{0x7e0800, &worldstructure::IsPositionSupported, &S_IsPosSupported};
    shape::StandIn hasFloor{0x7e06e0, &worldheights::HasFloorOrStructureAt, &S_HasFloorAt};
    shape::StandIn belowDeck{0x7e0430, &worldheights::IsLevelBelowDeckFoundation, &S_IsBelowDeck};
    shape::StandIn deckFound{0x7e0380, &worldheights::IsDeckFoundationTile, &S_IsDeckFound};
    shape::StandIn nearWall{0x7e2db0, &worldwalls::NearestWallSegmentOnGround, &S_NearestWall};
    shape::StandIn segToQuad{0x7eed90, &worldrect::SegmentToQuadrants, &S_SegToQuad};
    shape::StandIn kind3{0x7ef7b0, &worldcatalog::IsKind3, &S_IsKind3};
    shape::StandIn gndH{0x7e4680, &worldheights::GroundHeightAt, &S_GroundHeight};
    shape::StandIn withLvlGnd{0x7ddd90, &worldheights::WithLevelOfGround, &S_WithLevelOfGround};
    shape::StandIn assignNear{0x256d10, &nGZSceneGraph::NodeInterfaceRef::AssignNearestOfKind, &S_AssignNearest};
    shape::StandIn makeSegBox{0xaefdf0, &nGZSceneGraph::MakeSegmentBoxMesh, &S_MakeSegBox};
    shape::StandIn rzMalloc{0x1be3b0, &RZMemory::Malloc, &StandRZMalloc};
    shape::StandIn rzFree{0x1be3a1, &RZMemory::Free, &StandRZFree};
    shape::StandIn svcAlloc{0x1bf795, &as2::AllocateViaAllocatorService, &StandSvcAlloc};
    shape::StandIn svcFree{0x1bf84e, &as2::FreeViaAllocatorService, &StandSvcFree};
};

} // namespace winsg_slots

using namespace winsg_slots;

// ============================================================================
// 1. Shared UI Helpers: SetSimoleonCurrencySymbol (0x743483), UIMakeMoneyString (0x743c47),
//    LoadAcceleratorResource (0x74376f), FindTileObjectAtPoint (0x5bb46c)
// ============================================================================
DIFF_TEST(cTSWinSceneGraph_SharedUIHelpers, 0x743c47)
{
    CachedGlobalsGuard guard;
    PickEnv env;
    gE = &env;

    // 1. SetSimoleonCurrencySymbol (0x743483)
    {
        ++ctx.cases;
        std::string out[2];
        for (int side = 0; side < 2; ++side) {
            cRZString s;
            s.Construct("initial");
            if (side == 0) ctx.Original<void(__cdecl *)(cIGZString *)>(kRvaSetSimoleonSym)(reinterpret_cast<cIGZString *>(&s));
            else SetSimoleonCurrencySymbol(reinterpret_cast<cIGZString *>(&s));
            out[side] = s.mString;
            s.Destruct();
        }
        if (out[0] != out[1] || out[0] != "\xc2\xa7") {
            ctx.Fail("SetSimoleonCurrencySymbol orig='%s' ours='%s'", out[0].c_str(), out[1].c_str());
        }
    }

    // 2. UIMakeMoneyString (0x743c47): langMgr null / util null / FormatMoney false / FormatMoney true x various amounts.
    {
        shape::CodePatch atexitPatch{0x824cbeu, &S_NoopAtExit};
        shape::StandIn sprintfStand{0x1ad6f7u, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &S_Sprintf};
        static constexpr int32_t kAmounts[] = {0, 1, 12345, -1, -9999, (std::numeric_limits<int32_t>::min)()};
        for (int mode = 0; mode < 4; ++mode) {
            for (size_t ai = 0; ai < std::size(kAmounts); ++ai) {
                ++ctx.cases;
                std::vector<std::string> logs[2];
                std::string text[2];
                for (int side = 0; side < 2; ++side) {
                    env.Reset();
                    gLog = &logs[side];
                    ts2_rva_10c9378 = nullptr;
                    if (mode == 0) {
                        ts2_rva_10f51c8 = nullptr;
                    } else {
                        ts2_rva_10f51c8 = &env.langMgr;
                        env.langMgr.util = (mode == 1) ? nullptr : &env.langUtil;
                        env.langUtil.formatOk = (mode == 3);
                    }
                    cRZString *res = side == 0 ? ctx.Original<cRZString *(__cdecl *)(int32_t)>(kRvaMakeMoneyString)(kAmounts[ai])
                                               : UIMakeMoneyString(kAmounts[ai]);
                    text[side] = res ? res->mString : "<null>";
                    gLog = nullptr;
                }
                if (text[0] != text[1]) {
                    ctx.Fail("UIMakeMoneyString mode=%d amt=%d orig='%s' ours='%s'", mode, kAmounts[ai],
                             text[0].c_str(), text[1].c_str());
                }
                DiffLogs(ctx, "UIMakeMoneyString", static_cast<uint32_t>(mode * 10 + ai), logs[0], logs[1]);
            }
        }
    }

    // 3. LoadAcceleratorResource (0x74376f): all 5 control-flow paths.
    {
        shape::StandIn comStand{0x1ae18d, &GZCOM, &S_COM};
        struct Case {
            uint32_t lang;
            bool hitPri;
            bool hitFb;
            bool comOk;
        };
        static constexpr Case kCases[] = {
            {0, false, false, true},  // lang==0 miss -> immediate false
            {5, false, false, true},  // lang>0 primary miss, fallback miss -> false
            {5, false, true, false},  // lang>0 primary miss, fallback hit, COM fail -> false
            {5, false, true, true},   // lang>0 primary miss, fallback hit, COM ok -> true
            {3, true, false, true},   // lang>0 primary hit, COM ok -> true
            {0, true, false, true},   // lang==0 primary hit, COM ok -> true
        };
        for (size_t i = 0; i < std::size(kCases); ++i) {
            ++ctx.cases;
            std::vector<std::string> logs[2];
            bool rets[2] = {};
            void *slots[2] = {};
            uint32_t resRefs[2] = {};
            for (int side = 0; side < 2; ++side) {
                env.Reset();
                gLog = &logs[side];
                FakeUnknown accelObj;
                accelObj.tag = "accelObj";
                Name(&accelObj, "accelObj");
                env.langMgr.langId = kCases[i].lang;
                env.resMgr.primaryGroup = 0x8ca033a2u + kCases[i].lang;
                env.resMgr.hitPrimary = kCases[i].hitPri;
                env.resMgr.hitFallback = kCases[i].hitFb;
                env.resMgr.res = &env.accelRes;
                env.comSimple.ok = kCases[i].comOk;
                env.comSimple.obj = &accelObj;
                ts2_rva_10f51c8 = &env.langMgr;
                ts2_rva_10f51a8 = &env.resMgr;

                void *out = reinterpret_cast<void *>(0xdeadbeefu);
                rets[side] = side == 0 ? ctx.Original<bool(__cdecl *)(uint32_t, void **)>(kRvaLoadAccelRes)(0x12345u, &out)
                                       : LoadAcceleratorResource(0x12345u, &out);
                slots[side] = (out == &accelObj) ? reinterpret_cast<void *>(1) : out;
                resRefs[side] = env.accelRes.refs;
                gLog = nullptr;
            }
            if (rets[0] != rets[1] || slots[0] != slots[1] || resRefs[0] != resRefs[1]) {
                ctx.Fail("LoadAccelRes case %u mismatch ret=(%u,%u) refs=(%u,%u)", static_cast<unsigned>(i),
                         rets[0] ? 1u : 0u, rets[1] ? 1u : 0u, resRefs[0], resRefs[1]);
            }
            DiffLogs(ctx, "LoadAccelRes", static_cast<uint32_t>(i), logs[0], logs[1]);
        }
    }

    // 4. FindTileObjectAtPoint (0x5bb46c): empty, attr bit0=0, direct hit, forwarding w/ host hit, model miss.
    {
        shape::StandIn posToTile{0x7dd9d0, &worldmath::PositionToTile, &S_PosToTile};
        for (int variant = 0; variant < 6; ++variant) {
            ++ctx.cases;
            std::vector<std::string> logs[2];
            bool rets[2] = {};
            std::string gotObj[2];
            for (int side = 0; side < 2; ++side) {
                env.Reset();
                gLog = &logs[side];
                FakeTSObject o1, o2, mainObj;
                o1.tag = "o1";
                o2.tag = "o2";
                mainObj.tag = "mainObj";
                FakeTracker tracker;
                FakeTrackerHost host;
                FakeVBaseEntity m1, m2;
                m1.Init("model1");
                m2.Init("model2");
                host.mainObj = &mainObj;
                tracker.host = &host;

                env.objTable.objs[0] = &o1;
                env.objTable.objs[1] = &o2;
                if (variant == 0) {
                    env.worldDB.tileObjIds = {};
                } else if (variant == 1) {
                    env.worldDB.tileObjIds = {1};
                    o1.attr62 = 0xfe; // bit 0 clear
                } else if (variant == 2) {
                    env.worldDB.tileObjIds = {1};
                    o1.attr62 = 1;
                    o1.modelObj = &m1;
                } else if (variant == 3) {
                    env.worldDB.tileObjIds = {1, 2};
                    o1.attr62 = 1;
                    o1.modelObj = nullptr; // miss on first, hit on second
                    o2.attr62 = 3;
                    o2.forwards = true;
                    o2.tracker = &tracker;
                    mainObj.modelObj = &m2;
                } else if (variant == 4) {
                    env.worldDB.tileObjIds = {1};
                    o1.attr62 = 1;
                    o1.forwards = true;
                    o1.tracker = nullptr; // QI fails -> falls through to o1.FindModelInterface
                    o1.modelObj = &m1;
                } else {
                    env.worldDB.tileObjIds = {99}; // FindObject returns null
                }

                nTSWorld::WorldPoint pt{3.4f, 5.7f, 0};
                nTSSG::cIObject *out = nullptr;
                rets[side] = side == 0
                                 ? ctx.Original<bool(__cdecl *)(const nTSWorld::WorldPoint *, void *, void *,
                                                                nTSSG::cIObject **)>(kRvaFindTileObj)(
                                       &pt, &env.worldDB, &env.objTable, &out)
                                 : FindTileObjectAtPoint(&pt, reinterpret_cast<nTSWorld::cIWorldDB *>(&env.worldDB),
                                                         &env.objTable, &out);
                gotObj[side] = out ? reinterpret_cast<FakeVBaseEntity *>(out)->vbase.tag : "null";
                gLog = nullptr;
            }
            if (rets[0] != rets[1] || gotObj[0] != gotObj[1]) {
                ctx.Fail("FindTileObj v=%d orig=(%u,%s) ours=(%u,%s)", variant, rets[0] ? 1u : 0u, gotObj[0].c_str(),
                         rets[1] ? 1u : 0u, gotObj[1].c_str());
            }
            DiffLogs(ctx, "FindTileObj", static_cast<uint32_t>(variant), logs[0], logs[1]);
        }
    }
}

// ============================================================================
// 2. cTSSceneCostIndicator (all 14 methods: ctor 0x5b7ecf / dtor 0x5b821c / delDtor 0x5b8488 / Init 0x5ba780 /
//    Show / Hide / StartFloat / SetStartPos / SetOpacity / ShowWindow / HideWindow / IsFinished / Redraw / Update)
// ============================================================================
DIFF_TEST(cTSSceneCostIndicator_Full, 0x5b7ecf)
{
    CachedGlobalsGuard guard;
    PickEnv env;
    gE = &env;

    RichCOM rcom;
    shape::StandIn comStand{0x1ae18d, &GZCOM, &S_COM};
    shape::StandIn uiDefStand{0x9c5baa, &GetCachedServiceObjectB, &S_UIDefaults};
    shape::StandIn gfxStand{0x9c5a05, &GetGraphicSystem, &S_Gfx};
    shape::StandIn colorStand{0x5ba211, &ColorFormatBits, &S_ColorBits};
    shape::StandIn moneyStand{0x743c47, &UIMakeMoneyString, +[](int32_t amt) -> cRZString * {
                                  static cRZString s;
                                  static bool inited = false;
                                  if (!inited) {
                                      s.Construct();
                                      inited = true;
                                  }
                                  char b[32];
                                  std::snprintf(b, sizeof(b), "$%d", amt);
                                  s.FromChar(b);
                                  return &s;
                              }};

    auto makeCost = [&](int side, const uint8_t *fill) -> cTSSceneCostIndicator * {
        void *raw = ::operator new(sizeof(cTSSceneCostIndicator));
        std::memcpy(raw, fill, sizeof(cTSSceneCostIndicator));
        if (side == 0) ctx.Original<void *(__thiscall *)(void *)>(kRvaCostCtor)(raw);
        else ::new (raw) cTSSceneCostIndicator();
        return static_cast<cTSSceneCostIndicator *>(raw);
    };
    auto destroyCost = [&](int side, cTSSceneCostIndicator *p) {
        if (side == 0) ctx.Original<void(__thiscall *)(void *)>(kRvaCostDtor)(p);
        else p->~cTSSceneCostIndicator();
        ::operator delete(p, sizeof(cTSSceneCostIndicator));
    };

    auto compareBytes = [&](const char *what, uint32_t seed, const uint8_t *a, const uint8_t *b) {
        // Skip vtable word (+0..+3), compare exact remaining bytes (+4..+0x2f).
        for (size_t i = 4; i < sizeof(cTSSceneCostIndicator); ++i) {
            if (a[i] != b[i]) {
                ctx.Fail("%s seed %u byte +0x%x: orig=%02x ours=%02x", what, seed, static_cast<unsigned>(i), a[i], b[i]);
                return;
            }
        }
    };

    // A. Ctor + Deleting Dtor (slot 3, flags 0 and 1 with FreeRecorder)
    for (uint32_t flags = 0; flags <= 1; ++flags) {
        ++ctx.cases;
        uint8_t fill[sizeof(cTSSceneCostIndicator)];
        std::memset(fill, 0x5a, sizeof(fill));
        uint8_t snap[2][sizeof(cTSSceneCostIndicator)];
        size_t freedSz[2] = {};
        uint32_t freedCnt[2] = {};
        for (int side = 0; side < 2; ++side) {
            env.Reset();
            rcom.bmpWin = &env.bmpWin;
            env.comPtr = &rcom;
            cTSSceneCostIndicator *p = makeCost(side, fill);
            std::memcpy(snap[side], p, sizeof(cTSSceneCostIndicator));
            p->mBuffer.Assign(&env.buf);
            p->mBitmapWin.Assign(&env.bmpWin);
            difftest::FreeRecorder fr;
            void *ret = CallSlot<void *>(p, 3, flags);
            if (ret != p) ctx.Fail("CostDelDtor flags=%u side=%d ret wrong", flags, side);
            for (size_t i = 0; i < fr.Count(); ++i) {
                if (fr.Pointer(i) == p) {
                    freedSz[side] = fr.Size(i);
                    ++freedCnt[side];
                }
            }
            if ((flags & 1u) == 0) ::operator delete(p, sizeof(cTSSceneCostIndicator));
        }
        compareBytes("CostCtor", flags, snap[0], snap[1]);
        if (freedCnt[0] != freedCnt[1] || freedSz[0] != freedSz[1] ||
            (flags == 1 && (freedCnt[0] != 1 || freedSz[0] != sizeof(cTSSceneCostIndicator)))) {
            ctx.Fail("CostDelDtor flags=%u free orig=(%u,%u) ours=(%u,%u)", flags, freedCnt[0],
                     static_cast<unsigned>(freedSz[0]), freedCnt[1], static_cast<unsigned>(freedSz[1]));
        }
    }

    // B. Init (null owner, CreateBuffer false, buf->Init false, full success)
    for (int mode = 0; mode < 4; ++mode) {
        ++ctx.cases;
        uint8_t fill[sizeof(cTSSceneCostIndicator)];
        std::memset(fill, 0x33, sizeof(fill));
        std::vector<std::string> logs[2];
        bool rets[2] = {};
        uint8_t snap[2][sizeof(cTSSceneCostIndicator)];
        for (int side = 0; side < 2; ++side) {
            env.Reset();
            rcom.bmpWin = &env.bmpWin;
            env.comPtr = &rcom;
            env.gfx.createBufOk = (mode >= 2);
            env.buf.initOk = (mode >= 3);
            gLog = &logs[side];
            FakeIndicatorOwner owner;
            cTSSceneCostIndicator *p = makeCost(side, fill);
            cTSWinSceneGraph *own = (mode == 0) ? nullptr : owner.AsSceneGraph();
            rets[side] = side == 0 ? ctx.Original<bool(__thiscall *)(void *, void *)>(kRvaCostInit)(p, own)
                                   : p->Init(own);
            std::memcpy(snap[side], p, sizeof(cTSSceneCostIndicator));
            // Normalize pointer fields to null after verifying via logs.
            std::memset(snap[side] + 0x24, 0, 12);
            destroyCost(side, p);
            gLog = nullptr;
        }
        if (rets[0] != rets[1]) ctx.Fail("CostInit mode=%d ret orig=%u ours=%u", mode, rets[0], rets[1]);
        compareBytes("CostInit", static_cast<uint32_t>(mode), snap[0], snap[1]);
        DiffLogs(ctx, "CostInit", static_cast<uint32_t>(mode), logs[0], logs[1]);
    }

    // C. Show, Hide, StartFloat, SetStartPos, SetOpacity, ShowWindow, HideWindow, IsFinished, Redraw, Update
    for (int scenario = 0; scenario < 10; ++scenario) {
        ++ctx.cases;
        uint8_t fill[sizeof(cTSSceneCostIndicator)];
        std::memset(fill, 0x22, sizeof(fill));
        std::vector<std::string> logs[2];
        std::string extra[2];
        uint8_t snap[2][sizeof(cTSSceneCostIndicator)];
        for (int side = 0; side < 2; ++side) {
            env.Reset();
            rcom.bmpWin = &env.bmpWin;
            env.comPtr = &rcom;
            if (scenario == 4) env.uiDefaults.primaryFont = nullptr; // fallback font
            if (scenario == 5) {
                env.uiDefaults.primaryFont = nullptr;
                env.uiDefaults.fallbackFont = nullptr; // both fonts null
            }
            if (scenario == 6) {
                env.buf.lockOk = false;
                env.fontPrimary.beginOk = false;
            }
            gLog = &logs[side];
            FakeIndicatorOwner owner;
            cTSSceneCostIndicator *p = makeCost(side, fill);
            if (scenario != 8) {
                if (side == 0) ctx.Original<bool(__thiscall *)(void *, void *)>(kRvaCostInit)(p, owner.AsSceneGraph());
                else p->Init(owner.AsSceneGraph());
            }

            auto callShow = [&](int32_t amt, uint32_t fl) {
                if (side == 0) ctx.Original<void(__thiscall *)(void *, int32_t, uint32_t)>(kRvaCostShow)(p, amt, fl);
                else p->Show(amt, fl);
            };
            auto callHide = [&]() {
                if (side == 0) ctx.Original<void(__thiscall *)(void *)>(kRvaCostHide)(p);
                else p->Hide();
            };
            auto callStartFloat = [&]() {
                if (side == 0) ctx.Original<void(__thiscall *)(void *)>(kRvaCostStartFloat)(p);
                else p->StartFloat();
            };
            auto callSetStart = [&](const int32_t *pos) {
                if (side == 0) ctx.Original<void(__thiscall *)(void *, const int32_t *)>(kRvaCostSetStartPos)(p, pos);
                else p->SetStartPos(pos);
            };
            auto callSetOp = [&](uint8_t a) {
                if (side == 0) ctx.Original<void(__thiscall *)(void *, uint8_t)>(kRvaCostSetOpacity)(p, a);
                else p->SetOpacity(a);
            };
            auto callShowW = [&]() {
                if (side == 0) ctx.Original<void(__thiscall *)(void *)>(kRvaCostShowWin)(p);
                else p->ShowWindow();
            };
            auto callHideW = [&]() {
                if (side == 0) ctx.Original<void(__thiscall *)(void *)>(kRvaCostHideWin)(p);
                else p->HideWindow();
            };
            auto callFin = [&]() -> bool {
                return side == 0 ? ctx.Original<bool(__thiscall *)(const void *)>(kRvaCostIsFinished)(p)
                                 : p->IsFinished();
            };
            auto callRedraw = [&]() {
                if (side == 0) ctx.Original<void(__thiscall *)(void *)>(kRvaCostRedraw)(p);
                else p->Redraw();
            };
            auto callUpd = [&](float dt) {
                if (side == 0) ctx.Original<void(__thiscall *)(void *, float)>(kRvaCostUpdate)(p, dt);
                else p->Update(dt);
            };

            if (scenario == 0) {
                // Show positive, duplicate no-op, Show negative w/ red flag, Hide, Hide again (state 0 no-op)
                callShow(250, 0);
                callShow(250, 2); // flags & 1 == 0 -> same colorMode, no-op!
                callShow(-500, 1);
                callShow(0, 3); // flags & 1 == 1
                callHide();
                callHide();
            } else if (scenario == 1) {
                // StartFloat from state 0 (no-op), Show -> StartFloat -> StartFloat again (state 2 no-op), Hide (state 2 no-op)
                const int32_t pos[2] = {400, 300};
                callSetStart(pos);
                callStartFloat();
                callShow(-100, 0);
                callStartFloat();
                callStartFloat();
                callHide();
                // Update mid-float then expire
                callUpd(0.5f);
                const bool f1 = callFin();
                callUpd(1.0f);
                const bool f2 = callFin();
                char b[32];
                std::snprintf(b, sizeof(b), "%u,%u", f1 ? 1u : 0u, f2 ? 1u : 0u);
                extra[side] = b;
            } else if (scenario == 2) {
                // Update in state 1 (follows cursor, area change then area identical)
                callShow(100, 0);
                owner.cursorX = 200;
                owner.cursorY = 150;
                callUpd(0.016f);
                callUpd(0.016f); // area already equals target -> SetAreaRect skipped!
                callSetOp(0x7fu);
                callHideW();
                callShowW();
            } else if (scenario == 3) {
                // IsFinished across all states & timeLeft boundary values including NaN
                char b[64];
                p->mState = 0; p->mTimeLeftMs = 500.0f; bool a = callFin();
                p->mState = 1; p->mTimeLeftMs = 0.0f;   bool c = callFin();
                p->mState = 2; p->mTimeLeftMs = 0.01f;  bool d = callFin();
                p->mState = 2; p->mTimeLeftMs = 0.0f;   bool e = callFin();
                p->mState = 2; p->mTimeLeftMs = -5.0f;  bool f = callFin();
                p->mState = 2; p->mTimeLeftMs = std::numeric_limits<float>::quiet_NaN(); bool g = callFin();
                std::snprintf(b, sizeof(b), "%u%u%u%u%u%u", a, c, d, e, f, g);
                extra[side] = b;
                p->mTimeLeftMs = 0.0f; // avoid NaN raw-byte comparison
            } else if (scenario == 4 || scenario == 5 || scenario == 6) {
                callShow(-75, 0);
            } else if (scenario == 7) {
                // Color mode 3 (no foreground ConvertRGBToNative call) & state 0 early return in Redraw
                callRedraw(); // state 0 -> early return
                p->mState = 1;
                p->mColorMode = 3;
                p->mAmount = 99;
                callRedraw();
            } else if (scenario == 8) {
                // Uninitialized (null mBitmapWin / mBuffer) -> Update & Redraw early return
                p->mState = 1;
                callRedraw();
                callUpd(0.1f);
            } else {
                // Non-null mBuffer, null mBitmapWin -> Redraw early return
                p->mBitmapWin.Assign(nullptr);
                p->mState = 1;
                callRedraw();
            }

            std::memcpy(snap[side], p, sizeof(cTSSceneCostIndicator));
            std::memset(snap[side] + 0x24, 0, 12);
            destroyCost(side, p);
            gLog = nullptr;
        }
        if (extra[0] != extra[1]) {
            ctx.Fail("CostScenario %d extra orig='%s' ours='%s'", scenario, extra[0].c_str(), extra[1].c_str());
        }
        compareBytes("CostScenario", static_cast<uint32_t>(scenario), snap[0], snap[1]);
        DiffLogs(ctx, "CostScenario", static_cast<uint32_t>(scenario), logs[0], logs[1]);
    }
}

// ============================================================================
// 3. cTSSceneDimensionsIndicator (all 10 methods: ctor 0x5b7f14 / dtor 0x5b8279 / delDtor 0x5b84a7 / Init 0x5ba8f4 /
//    ShowLength / ShowRect / Hide / ShowWindow / Redraw / Update)
// ============================================================================
DIFF_TEST(cTSSceneDimensionsIndicator_Full, 0x5b7f14)
{
    CachedGlobalsGuard guard;
    PickEnv env;
    gE = &env;

    RichCOM rcom;
    shape::StandIn sprintfStand{0x1ad6f7u, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &S_Sprintf};
    shape::StandIn comStand{0x1ae18d, &GZCOM, &S_COM};
    shape::StandIn uiDefStand{0x9c5baa, &GetCachedServiceObjectB, &S_UIDefaults};
    shape::StandIn gfxStand{0x9c5a05, &GetGraphicSystem, &S_Gfx};
    shape::StandIn colorStand{0x5ba211, &ColorFormatBits, &S_ColorBits};

    auto makeDim = [&](int side, const uint8_t *fill) -> cTSSceneDimensionsIndicator * {
        void *raw = ::operator new(sizeof(cTSSceneDimensionsIndicator));
        std::memcpy(raw, fill, sizeof(cTSSceneDimensionsIndicator));
        if (side == 0) ctx.Original<void *(__thiscall *)(void *)>(kRvaDimCtor)(raw);
        else ::new (raw) cTSSceneDimensionsIndicator();
        return static_cast<cTSSceneDimensionsIndicator *>(raw);
    };
    auto destroyDim = [&](int side, cTSSceneDimensionsIndicator *p) {
        if (side == 0) ctx.Original<void(__thiscall *)(void *)>(kRvaDimDtor)(p);
        else p->~cTSSceneDimensionsIndicator();
        ::operator delete(p, sizeof(cTSSceneDimensionsIndicator));
    };

    // A. Ctor + Deleting Dtor (slot 3, flags 0 and 1)
    for (uint32_t flags = 0; flags <= 1; ++flags) {
        ++ctx.cases;
        uint8_t fill[sizeof(cTSSceneDimensionsIndicator)];
        std::memset(fill, 0x6b, sizeof(fill));
        uint8_t snap[2][sizeof(cTSSceneDimensionsIndicator)];
        size_t freedSz[2] = {};
        uint32_t freedCnt[2] = {};
        for (int side = 0; side < 2; ++side) {
            env.Reset();
            cTSSceneDimensionsIndicator *p = makeDim(side, fill);
            std::memcpy(snap[side], p, sizeof(cTSSceneDimensionsIndicator));
            p->mBuffer.Assign(&env.buf);
            p->mBitmapWin.Assign(&env.bmpWin);
            difftest::FreeRecorder fr;
            CallSlot<void *>(p, 3, flags);
            for (size_t i = 0; i < fr.Count(); ++i) {
                if (fr.Pointer(i) == p) {
                    freedSz[side] = fr.Size(i);
                    ++freedCnt[side];
                }
            }
            if ((flags & 1u) == 0) ::operator delete(p, sizeof(cTSSceneDimensionsIndicator));
        }
        if (std::memcmp(snap[0] + 4, snap[1] + 4, sizeof(cTSSceneDimensionsIndicator) - 4) != 0) {
            ctx.Fail("DimCtor bytes differ flags=%u", flags);
        }
        if (freedCnt[0] != freedCnt[1] || freedSz[0] != freedSz[1] ||
            (flags == 1 && (freedCnt[0] != 1 || freedSz[0] != sizeof(cTSSceneDimensionsIndicator)))) {
            ctx.Fail("DimDelDtor flags=%u free mismatch", flags);
        }
    }

    // B. Init + ShowLength + ShowRect (ortho & diag) + Hide + ShowWindow + Redraw + Update
    for (int scenario = 0; scenario < 9; ++scenario) {
        ++ctx.cases;
        uint8_t fill[sizeof(cTSSceneDimensionsIndicator)];
        std::memset(fill, 0x19, sizeof(fill));
        std::vector<std::string> logs[2];
        bool initRet[2] = {};
        for (int side = 0; side < 2; ++side) {
            env.Reset();
            rcom.bmpWin = &env.bmpWin;
            env.comPtr = &rcom;
            if (scenario == 0) env.gfx.createBufOk = false;
            if (scenario == 1) env.buf.initOk = false;
            if (scenario == 6) env.uiDefaults.primaryFont = nullptr;
            if (scenario == 7) {
                env.buf.lockOk = false;
                env.fontPrimary.beginOk = false;
            }
            gLog = &logs[side];
            FakeIndicatorOwner owner;
            cTSSceneDimensionsIndicator *p = makeDim(side, fill);
            cTSWinSceneGraph *own = (scenario == 8) ? nullptr : owner.AsSceneGraph();
            initRet[side] = side == 0 ? ctx.Original<bool(__thiscall *)(void *, void *)>(kRvaDimInit)(p, own)
                                      : p->Init(own);

            auto callLen = [&](float len) {
                if (side == 0) ctx.Original<void(__thiscall *)(void *, float)>(kRvaDimShowLen)(p, len);
                else p->ShowLength(len);
            };
            auto callRect = [&](int32_t x1, int32_t y1, int32_t x2, int32_t y2, bool diag) {
                if (side == 0)
                    ctx.Original<void(__thiscall *)(void *, int32_t, int32_t, int32_t, int32_t, bool)>(kRvaDimShowRect)(
                        p, x1, y1, x2, y2, diag);
                else p->ShowRect(x1, y1, x2, y2, diag);
            };
            auto callHide = [&]() {
                if (side == 0) ctx.Original<void(__thiscall *)(void *)>(kRvaDimHide)(p);
                else p->Hide();
            };
            auto callShowW = [&]() {
                if (side == 0) ctx.Original<void(__thiscall *)(void *)>(kRvaDimShowWin)(p);
                else p->ShowWindow();
            };
            auto callRedraw = [&]() {
                if (side == 0) ctx.Original<void(__thiscall *)(void *)>(kRvaDimRedraw)(p);
                else p->Redraw();
            };
            auto callUpd = [&]() {
                if (side == 0) ctx.Original<void(__thiscall *)(void *)>(kRvaDimUpdate)(p);
                else p->Update();
            };

            if (scenario == 2) {
                // ShowLength integer, repeat same (no-op), fractional, negative, non-zero colorMode reset, Hide, Hide again
                callLen(5.0f);
                callLen(5.0f);
                callLen(5.25f);
                callLen(-3.5f);
                p->mColorMode = 1;
                callLen(-3.5f); // colorMode != 0 -> forces redraw + resets to 0
                callHide();
                callHide();
            } else if (scenario == 3) {
                // ShowRect orthogonal: normal, reverse order, repeat same dims (no-op), change height only, change width only
                callRect(1, 2, 5, 9, false);
                callRect(5, 9, 1, 2, false); // same W/H -> no-op
                callRect(1, 2, 5, 12, false);
                callRect(1, 2, 8, 12, false);
                callShowW();
            } else if (scenario == 4) {
                // ShowRect diagonal: various parity/sign deltas
                callRect(10, 10, 4, 2, true);
                callRect(10, 10, 4, 2, true); // repeat no-op
                callRect(0, 0, 5, -3, true);
                callRect(-2, 7, 3, 1, true);
            } else if (scenario == 5) {
                // Update: area changed, then unchanged
                callLen(2.0f);
                owner.cursorX = 180;
                owner.cursorY = 90;
                callUpd();
                callUpd();
            } else if (scenario == 6 || scenario == 7) {
                callLen(std::numeric_limits<float>::quiet_NaN());
                callRect(0, 0, 3, 4, true);
            } else if (scenario == 8) {
                // Null bitmapWin -> Redraw & Update early return
                callRedraw();
                p->mState = 1;
                callRedraw();
                callUpd();
            }

            destroyDim(side, p);
            gLog = nullptr;
        }
        if (initRet[0] != initRet[1]) ctx.Fail("DimScenario %d initRet mismatch", scenario);
        DiffLogs(ctx, "DimScenario", static_cast<uint32_t>(scenario), logs[0], logs[1]);
    }
}

// ============================================================================
// 4. cTSWinSceneGraph Indicator Slots (38..45) & Cost/Dim Helpers
//    (0x5bca0f, 0x5ba74d, 0x5bcb1d, 0x5bcb0e, 0x5ba775, 0x5bce4c, 0x5bce03,
//     0x5bce92, 0x5bbcdd, 0x5bbd93, 0x5bd298, 0x5bd3c4)
// ============================================================================
DIFF_TEST(cTSWinSceneGraph_IndicatorSlotsAndTicks, 0x5bd298)
{
    CachedGlobalsGuard guard;
    MinimalWinSceneGraphStandIns si;
    PickEnv env;
    gE = &env;

    RichCOM rcom;
    shape::StandIn moneyStand{0x743c47, &UIMakeMoneyString, +[](int32_t amt) -> cRZString * {
                                  static cRZString s;
                                  static bool inited = false;
                                  if (!inited) {
                                      s.Construct();
                                      inited = true;
                                  }
                                  char b[32];
                                  std::snprintf(b, sizeof(b), "$%d", amt);
                                  s.FromChar(b);
                                  return &s;
                              }};

    // Compare slots 38..45, SpawnFloatingCostAtWorldPos, SpawnFloatingCostAtCursor, TickCostIndicators, TickDimensionsIndicator
    for (int variant = 0; variant < 5; ++variant) {
        ++ctx.cases;
        std::vector<std::string> logs[2];
        size_t floatCntAfter[2] = {};
        for (int side = 0; side < 2; ++side) {
            env.Reset();
            rcom.bmpWin = &env.bmpWin;
            env.comPtr = &rcom;
            gLog = &logs[side];

            uint8_t fill[cTSWinSceneGraph::kSize];
            std::memset(fill, 0x42, sizeof(fill));
            void *raw = ::operator new(cTSWinSceneGraph::kSize);
            std::memcpy(raw, fill, cTSWinSceneGraph::kSize);
            gSelf = raw;
            if (side == 0) ctx.Original<void *(__thiscall *)(void *)>(kRvaCtor)(raw);
            else ::new (raw) cTSWinSceneGraph();

            auto *obj = static_cast<cTSWinSceneGraph *>(raw);
            obj->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&env.winMgr);
            obj->mParent = nullptr;
            obj->mSGSystem.Assign(env.sgSys.AsSGSystem());

            // Allocate and Init real indicators on each side so slot bodies run full end-to-end.
            auto *ciRaw = ::operator new(sizeof(cTSSceneCostIndicator));
            auto *diRaw = ::operator new(sizeof(cTSSceneDimensionsIndicator));
            if (side == 0) {
                ctx.Original<void *(__thiscall *)(void *)>(kRvaCostCtor)(ciRaw);
                ctx.Original<void *(__thiscall *)(void *)>(kRvaDimCtor)(diRaw);
            } else {
                ::new (ciRaw) cTSSceneCostIndicator();
                ::new (diRaw) cTSSceneDimensionsIndicator();
            }
            obj->mCostIndicator.Assign(static_cast<cTSSceneCostIndicator *>(ciRaw));
            obj->mDimensionsIndicator.Assign(static_cast<cTSSceneDimensionsIndicator *>(diRaw));
            if (side == 0) {
                ctx.Original<bool(__thiscall *)(void *, void *)>(kRvaCostInit)(ciRaw, obj);
                ctx.Original<bool(__thiscall *)(void *, void *)>(kRvaDimInit)(diRaw, obj);
            } else {
                obj->mCostIndicator->Init(obj);
                obj->mDimensionsIndicator->Init(obj);
            }

            void *const f248 = static_cast<cITSWinSceneGraph *>(obj);
            if (variant == 0) {
                CallSlot<void>(f248, 38, 150, 1u); // ShowCostIndicator
                CallSlot<void>(f248, 39);          // HideCostIndicator
                CallSlot<void>(f248, 40, 7.5f);    // ShowLengthDimensions
                CallSlot<void>(f248, 41, 1, 2, 5, 8, true); // ShowRectDimensions
                CallSlot<void>(f248, 42);          // HideDimensionsIndicator
            } else if (variant == 1) {
                CallSlot<void>(f248, 43, 300, 100, 200); // FloatCostAtScreenPos
                const float wp[3] = {5.0f, 6.0f, 0.0f};
                CallSlot<void>(f248, 44, -200, wp);      // FloatCostAtWorldPos
                CallSlot<void>(f248, 45, 777);           // FloatCostAtCursor
            } else if (variant == 2) {
                // SpawnFloatingCostAtWorldPos + TickCostIndicators (1 active, 1 expiring) + TickDimensionsIndicator
                const float wp1[3] = {1.0f, 2.0f, 0.0f};
                const float wp2[3] = {3.0f, 4.0f, 0.0f};
                if (side == 0) {
                    ctx.Original<void(__thiscall *)(void *, int32_t, const float *)>(kRvaSpawnFloatWorld)(obj, 100, wp1);
                    ctx.Original<void(__thiscall *)(void *, int32_t, const float *)>(kRvaSpawnFloatWorld)(obj, -250, wp2);
                } else {
                    obj->SpawnFloatingCostAtWorldPos(100, wp1);
                    obj->SpawnFloatingCostAtWorldPos(-250, wp2);
                }
                obj->mFloatingCosts.front()->mTimeLeftMs = 0.0f; // finished -> pruned on tick!
                if (side == 0) {
                    ctx.Original<void(__thiscall *)(void *, float)>(kRvaTickCosts)(obj, 0.25f);
                    ctx.Original<void(__thiscall *)(void *, float)>(kRvaTickDims)(obj, 0.25f);
                } else {
                    obj->TickCostIndicators(0.25f);
                    obj->TickDimensionsIndicator(0.25f);
                }
            } else if (variant == 3) {
                // SpawnFloatingCostAtCursor (original omits Init(this) so mBitmapWin is null; stand in SetOpacity/ShowWindow
                // to log calls without dereferencing null mBitmapWin on either side, verifying every line of 0x5bbd93).
                struct CostWinShim {
                    static void __fastcall SetOpacity(cTSSceneCostIndicator *, void *, uint8_t a)
                    {
                        Log("cost.SetOpacity(%u)", a);
                    }
                    static void __fastcall ShowWindow(cTSSceneCostIndicator *, void *) { Log("cost.ShowWindow"); }
                };
                shape::StandIn opStand{kRvaCostSetOpacity, &cTSSceneCostIndicator::SetOpacity, &CostWinShim::SetOpacity};
                shape::StandIn swStand{kRvaCostShowWin, &cTSSceneCostIndicator::ShowWindow, &CostWinShim::ShowWindow};
                if (side == 0) {
                    ctx.Original<void(__thiscall *)(void *, int32_t)>(kRvaSpawnFloatCursor)(obj, 500);
                    ctx.Original<void(__thiscall *)(void *, float)>(kRvaTickCosts)(obj, 2.0f);
                } else {
                    obj->SpawnFloatingCostAtCursor(500);
                    obj->TickCostIndicators(2.0f);
                }
            } else {
                // TickCostIndicators with empty floating list
                if (side == 0) ctx.Original<void(__thiscall *)(void *, float)>(kRvaTickCosts)(obj, 0.1f);
                else obj->TickCostIndicators(0.1f);
            }

            floatCntAfter[side] = obj->mFloatingCosts.size();
            if (side == 0) ctx.Original<void(__thiscall *)(void *)>(kRvaDtor)(obj);
            else obj->~cTSWinSceneGraph();
            ::operator delete(raw, cTSWinSceneGraph::kSize);
            gSelf = nullptr;
            gLog = nullptr;
        }
        if (floatCntAfter[0] != floatCntAfter[1]) {
            ctx.Fail("IndSlots v=%d floatCnt orig=%u ours=%u", variant, static_cast<unsigned>(floatCntAfter[0]),
                     static_cast<unsigned>(floatCntAfter[1]));
        }
        DiffLogs(ctx, "IndSlots", static_cast<uint32_t>(variant), logs[0], logs[1]);
    }
}

// ============================================================================
// 5. EdgeScroll (0x5b9225), Draw (0x5b9c09), UpdateHoverPick (0x5bb92e), PickHoverPoint (0x5bbc15)
// ============================================================================
DIFF_TEST(cTSWinSceneGraph_EdgeScrollAndDraw, 0x5b9c09)
{
    CachedGlobalsGuard guard;
    MinimalWinSceneGraphStandIns si;
    PickEnv env;
    gE = &env;

    CanvasFramework cfw;

    // Part A: EdgeScroll (0x5b9225) — gates, 4px vs 16px margin, all 9 cursor directions, Sims1 QI fail/succeed.
    {
        struct Case {
            bool hasToolbar;
            uint32_t panelMode;
            uint8_t enabled;
            bool captionless;
            int32_t cx, cy;
            float prevVx, prevVy;
            uint32_t pri1000;
            bool qiSims1;
        };
        // mainWin.area = {0, 0, 800, 600}
        static constexpr Case kCases[] = {
            {false, 0, 1, true, 1, 1, 0.0f, 0.0f, 0, true},         // toolbar null
            {true, 1, 1, true, 1, 1, 0.0f, 0.0f, 0, true},          // panelMode == 1
            {true, 0, 0, true, 1, 1, 0.0f, 0.0f, 0, true},          // disabled
            {true, 0, 1, false, 1, 1, 0.0f, 0.0f, 0, true},         // not captionless
            {true, 0, 1, true, -5, 100, 0.0f, 0.0f, 0, true},       // outside mainRect
            {true, 0, 1, true, 400, 300, 0.0f, 0.0f, 0, true},      // center idle -> no update
            {true, 0, 1, true, 400, 300, 0.0f, 0.0f, 0x20, true},   // center idle, pri1000!=0 -> clears to 0
            {true, 0, 1, true, 10, 300, 0.0f, 0.0f, 0, true},       // x=10 outside 4px margin -> no scroll
            {true, 0, 1, true, 10, 300, 1.0f, 0.0f, 0, true},       // x=10 inside 16px margin (prevVx!=0) -> left
            {true, 0, 1, true, 1, 1, 0.0f, 0.0f, 0, true},          // top-left (cursor 0x25)
            {true, 0, 1, true, 400, 1, 0.0f, 0.0f, 0, true},        // top (cursor 0x22)
            {true, 0, 1, true, 798, 1, 0.0f, 0.0f, 0, true},        // top-right (cursor 0x24)
            {true, 0, 1, true, 1, 300, 0.0f, 0.0f, 0, true},        // left (cursor 0x20)
            {true, 0, 1, true, 798, 300, 0.0f, 0.0f, 0, true},      // right (cursor 0x21)
            {true, 0, 1, true, 1, 598, 0.0f, 0.0f, 0, true},        // bottom-left (cursor 0x27)
            {true, 0, 1, true, 400, 598, 0.0f, 0.0f, 0, true},      // bottom (cursor 0x23)
            {true, 0, 1, true, 798, 598, 0.0f, 0.0f, 0, true},      // bottom-right (cursor 0x26)
            {true, 0, 1, true, 400, 300, 2.0f, -2.0f, 0, true},     // deceleration back to 0 (sends both axes 0)
            {true, 0, 1, true, 1, 1, 0.0f, 0.0f, 0, false},         // Sims1 QI fail
        };
        for (size_t i = 0; i < std::size(kCases); ++i) {
            const Case &c = kCases[i];
            ++ctx.cases;
            std::vector<std::string> logs[2];
            std::string state[2];
            for (int side = 0; side < 2; ++side) {
                env.Reset();
                cfw.canvas = &env.canvas;
                ts2_rva_10c9378 = &cfw;
                env.toolbarPtr = c.hasToolbar ? &env.toolbar : nullptr;
                env.toolbar.panelMode = c.panelMode;
                env.canvas.captionless = c.captionless;
                env.winMgr.cursorX = c.cx;
                env.winMgr.cursorY = c.cy;
                env.activeCam.vbase.qiSims1 = c.qiSims1;
                env.activeCam.vbase.sims1Face = &env.activeCam;
                gLog = &logs[side];

                uint8_t fill[cTSWinSceneGraph::kSize];
                std::memset(fill, 0x11, sizeof(fill));
                void *raw = ::operator new(cTSWinSceneGraph::kSize);
                std::memcpy(raw, fill, cTSWinSceneGraph::kSize);
                gSelf = raw;
                if (side == 0) ctx.Original<void *(__thiscall *)(void *)>(kRvaCtor)(raw);
                else ::new (raw) cTSWinSceneGraph();

                auto *obj = static_cast<cTSWinSceneGraph *>(raw);
                obj->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&env.winMgr);
                obj->mSGSystem.Assign(env.sgSys.AsSGSystem());
                obj->mEdgeScrollingEnabled = c.enabled;
                obj->mHorzEdgeScrollRate = 1.5f;
                obj->mVertEdgeScrollRate = 2.0f;
                obj->mEdgeScrollVelX = c.prevVx;
                obj->mEdgeScrollVelY = c.prevVy;
                if (c.pri1000 != 0) obj->mCursorStack[1000] = c.pri1000;

                if (side == 0) ctx.Original<void(__thiscall *)(void *)>(kRvaEdgeScroll)(obj);
                else obj->EdgeScroll();

                char b[96];
                std::snprintf(b, sizeof(b), "act=%u vx=%.2f vy=%.2f", obj->mEdgeScrollingActive ? 1u : 0u,
                              obj->mEdgeScrollVelX, obj->mEdgeScrollVelY);
                state[side] = b;

                if (side == 0) ctx.Original<void(__thiscall *)(void *)>(kRvaDtor)(obj);
                else obj->~cTSWinSceneGraph();
                ::operator delete(raw, cTSWinSceneGraph::kSize);
                gSelf = nullptr;
                gLog = nullptr;
            }
            if (state[0] != state[1]) {
                ctx.Fail("EdgeScroll[%u] orig='%s' ours='%s'", static_cast<unsigned>(i), state[0].c_str(),
                         state[1].c_str());
            }
            DiffLogs(ctx, "EdgeScroll", static_cast<uint32_t>(i), logs[0], logs[1]);
        }
    }

    // Part B: Draw (0x5b9c09) — frame 0 (CAS/Hood/Lot/nullState/nullCam), frame 1..2 (prerender>0 vs 0), frame 3, waitCursor
    {
        struct Case {
            uint32_t frame;
            uint32_t prerender;
            uint32_t modeId;
            bool hasHood;
            bool hasState;
            bool hasCam;
            bool hasToolbar;
            bool hasTool;
            bool cinematic;
            uint32_t panelMode;
            bool waitCursor;
        };
        static constexpr Case kCases[] = {
            {0, 2, 0x0c18059au, true, true, true, true, true, false, 0, false},  // frame 0 CAS
            {0, 2, 0xabea28c7u, true, true, true, true, false, false, 0, false}, // frame 0 Neighborhood
            {0, 1, 0xabea28c7u, false, true, true, false, false, false, 0, false}, // frame 0 Neighborhood null hood/tb
            {0, 2, 0x0bea28c2u, true, true, true, true, true, false, 0, false},  // frame 0 Lot (saves/restores lvl+view)
            {0, 2, 0x0bea28c2u, true, true, true, true, true, true, 0, false},   // frame 0 Lot cinematic (skips save)
            {0, 2, 0x0bea28c2u, true, true, true, true, true, false, 1, false},  // frame 0 Lot panelMode 1
            {0, 0, 0x0bea28c2u, true, false, true, true, false, false, 0, false},// frame 0 null stateCtrl, prerender==0
            {0, 2, 0x12345678u, true, true, true, true, false, false, 0, false}, // frame 0 unknown modeId (skips CAS/Hood/Lot)
            {1, 2, 0x0bea28c2u, true, true, true, true, false, false, 0, false}, // frame 1 prerender>0 (no begin/end msg)
            {2, 0, 0x0bea28c2u, true, true, true, true, false, false, 0, false}, // frame 2 prerender==0 -> normal Render
            {3, 0, 0x0bea28c2u, true, true, true, true, false, false, 0, true},  // frame 3 -> Frame3Ready + waitCursor reset
            {3, 1, 0x0bea28c2u, true, true, true, true, false, false, 0, false}, // frame 3 prerender>0 -> Clear+dec, no prerender
            {4, 0, 0x0bea28c2u, true, true, true, true, false, false, 0, false}, // steady state
        };
        for (size_t i = 0; i < std::size(kCases); ++i) {
            const Case &c = kCases[i];
            ++ctx.cases;
            std::vector<std::string> logs[2];
            std::string state[2];
            for (int side = 0; side < 2; ++side) {
                env.Reset();
                cfw.canvas = &env.canvas;
                ts2_rva_10c9378 = &cfw;
                env.canvas.captionless = false; // keep EdgeScroll quiet
                env.sgSys.prerenderCount = c.prerender;
                env.sgSys.cinematic = c.cinematic;
                env.sgSys.camMgr = &env.camMgr;
                env.camMgr.activeCam = c.hasCam ? &env.activeCam : nullptr;
                env.stateCtrl.modeId = c.modeId;
                env.stateCtrlPtr = c.hasState ? &env.stateCtrl : nullptr;
                env.globals.stateCtrl = c.hasState ? &env.stateCtrl : nullptr;
                env.globals.hood = c.hasHood ? &env.hood : nullptr;
                env.toolbarPtr = c.hasToolbar ? &env.toolbar : nullptr;
                env.toolbar.tool = c.hasTool ? &env.userTool : nullptr;
                env.toolbar.panelMode = c.panelMode;
                env.winMgr.cursorX = 400;
                env.winMgr.cursorY = 300;
                gLog = &logs[side];

                uint8_t fill[cTSWinSceneGraph::kSize];
                std::memset(fill, 0x11, sizeof(fill));
                void *raw = ::operator new(cTSWinSceneGraph::kSize);
                std::memcpy(raw, fill, cTSWinSceneGraph::kSize);
                gSelf = raw;
                if (side == 0) ctx.Original<void *(__thiscall *)(void *)>(kRvaCtor)(raw);
                else ::new (raw) cTSWinSceneGraph();

                auto *obj = static_cast<cTSWinSceneGraph *>(raw);
                obj->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&env.winMgr);
                obj->mDrawContext = reinterpret_cast<cIGZDrawContext *>(&env.drawCtx);
                obj->mSGSystem.Assign(env.sgSys.AsSGSystem());
                obj->mRootSceneNode.Assign(reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(&env.root));
                obj->mFrameCount = c.frame;
                obj->mWaitCursorPending = c.waitCursor;
                obj->mEdgeScrollingEnabled = 0;

                const bool ok = CallSlot<bool>(obj, 101);
                char b[64];
                std::snprintf(b, sizeof(b), "ok=%u fc=%u pr=%u wc=%u", ok ? 1u : 0u, obj->mFrameCount,
                              env.sgSys.prerenderCount, obj->mWaitCursorPending ? 1u : 0u);
                state[side] = b;

                if (side == 0) ctx.Original<void(__thiscall *)(void *)>(kRvaDtor)(obj);
                else obj->~cTSWinSceneGraph();
                ::operator delete(raw, cTSWinSceneGraph::kSize);
                gSelf = nullptr;
                gLog = nullptr;
            }
            if (state[0] != state[1]) {
                ctx.Fail("Draw[%u] orig='%s' ours='%s'", static_cast<unsigned>(i), state[0].c_str(), state[1].c_str());
            }
            DiffLogs(ctx, "Draw", static_cast<uint32_t>(i), logs[0], logs[1]);
        }
    }

    // Part C: UpdateHoverPick (0x5bb92e) & PickHoverPoint (0x5bbc15)
    for (int variant = 0; variant < 9; ++variant) {
        ++ctx.cases;
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            env.Reset();
            env.stateCtrl.modeId = (variant == 1) ? 0xabea28c7u : 0x0bea28c2u;
            env.globals.stateCtrl = (variant == 0) ? nullptr : &env.stateCtrl;
            env.sgSys.cinematic = (variant == 3);
            env.toolbarPtr = (variant == 4) ? nullptr : &env.toolbar;
            env.toolbar.panelMode = (variant == 5) ? 1u : 0u;
            FakeHitNode floorNode, wallNode;
            floorNode.tag = "floorN";
            wallNode.tag = "wallN";
            if (variant == 6) {
                env.root.script.push_back({&env.qsm.sNearer440000, &floorNode, 4.0f});
            } else if (variant == 8) {
                env.root.script.push_back({&env.qsm.sNearer80000, &wallNode, 3.0f});
            }
            gLog = &logs[side];

            uint8_t fill[cTSWinSceneGraph::kSize];
            std::memset(fill, 0x11, sizeof(fill));
            void *raw = ::operator new(cTSWinSceneGraph::kSize);
            std::memcpy(raw, fill, cTSWinSceneGraph::kSize);
            gSelf = raw;
            if (side == 0) ctx.Original<void *(__thiscall *)(void *)>(kRvaCtor)(raw);
            else ::new (raw) cTSWinSceneGraph();

            auto *obj = static_cast<cTSWinSceneGraph *>(raw);
            obj->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&env.winMgr);
            if (variant != 2) obj->mSGSystem.Assign(env.sgSys.AsSGSystem());
            else obj->mSGSystem.Assign(nullptr);
            obj->mRootSceneNode.Assign(reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(&env.root));
            obj->mLastMouseMoveMsg[1] = 100;
            obj->mLastMouseMoveMsg[2] = 200;
            obj->mHoverPickIncludesWalls = (variant == 8);

            CallSlot<void>(obj, 173);

            if (side == 0) ctx.Original<void(__thiscall *)(void *)>(kRvaDtor)(obj);
            else obj->~cTSWinSceneGraph();
            ::operator delete(raw, cTSWinSceneGraph::kSize);
            gSelf = nullptr;
            gLog = nullptr;
        }
        DiffLogs(ctx, "UpdateHoverPick", static_cast<uint32_t>(variant), logs[0], logs[1]);
    }
}

// ============================================================================
// 6. Projection & Debug Ray: DrawDebugPickingRay (0x5bcbcb), ScreenToWorldRay (0x5bb9f9),
//    WorldToScreen (0x5bd6b6)
// ============================================================================
DIFF_TEST(cTSWinSceneGraph_ProjectionAndDebugRay, 0x5bb9f9)
{
    CachedGlobalsGuard guard;
    MinimalWinSceneGraphStandIns si;
    PickEnv env;
    gE = &env;

    RichCOM rcom;
    for (int variant = 0; variant < 4; ++variant) {
        ++ctx.cases;
        std::vector<std::string> logs[2];
        std::string res[2];
        for (int side = 0; side < 2; ++side) {
            env.Reset();
            FakeHitNode srNode;
            srNode.tag = "dbgShapeRef";
            FakeShape sh;
            sh.tag = "dbgShape";
            Name(&srNode, "dbgShapeRef");
            Name(&sh, "dbgShape");
            rcom.shapeRef = &srNode;
            rcom.shape = &sh;
            env.comPtr = &rcom;
            env.viewer.viewXform = {{1.5f * variant, -2.0f, 12.0f, 0.0f, 0.0f, 0.0f, 1.0f}};
            env.viewer.farPt[0] = 5.0f;
            env.viewer.farPt[1] = -3.0f;
            env.viewer.farPt[2] = -2.0f;
            env.viewer.entry.mNear = 0.25f * (variant + 1);
            gLog = &logs[side];

            uint8_t fill[cTSWinSceneGraph::kSize];
            std::memset(fill, 0x11, sizeof(fill));
            void *raw = ::operator new(cTSWinSceneGraph::kSize);
            std::memcpy(raw, fill, cTSWinSceneGraph::kSize);
            gSelf = raw;
            if (side == 0) ctx.Original<void *(__thiscall *)(void *)>(kRvaCtor)(raw);
            else ::new (raw) cTSWinSceneGraph();

            auto *obj = static_cast<cTSWinSceneGraph *>(raw);
            obj->AddRef();
            obj->mParent = nullptr;
            obj->mArea[0] = 10;
            obj->mArea[1] = 20;
            obj->mArea[2] = 810;
            obj->mArea[3] = 620;
            obj->mSGSystem.Assign(env.sgSys.AsSGSystem());
            obj->mRootSceneNode.Assign(reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(&env.root));

            void *const f248 = static_cast<cITSWinSceneGraph *>(obj);
            nGZCompGeom::Ray3 ray{};
            CallSlot<nGZCompGeom::Ray3 *>(f248, 21, &ray, 100 + variant * 17, 200 - variant * 13);

            int32_t sp[2] = {};
            const float wp[3] = {3.25f, -4.5f, 1.0f};
            CallSlot<int32_t *>(f248, 22, sp, wp);

            CallSlot<void>(f248, 16, 50 + variant * 10, 80 + variant * 5);

            char b[160];
            std::snprintf(b, sizeof(b), "o=(%.4f,%.4f,%.4f) d=(%.4f,%.4f,%.4f) sp=(%d,%d)", ray.origin.x, ray.origin.y,
                          ray.origin.z, ray.direction.x, ray.direction.y, ray.direction.z, sp[0], sp[1]);
            res[side] = b;

            if (side == 0) ctx.Original<void(__thiscall *)(void *)>(kRvaDtor)(obj);
            else obj->~cTSWinSceneGraph();
            ::operator delete(raw, cTSWinSceneGraph::kSize);
            gSelf = nullptr;
            gLog = nullptr;
        }
        if (res[0] != res[1]) ctx.Fail("Proj[%d] orig='%s' ours='%s'", variant, res[0].c_str(), res[1].c_str());
        DiffLogs(ctx, "Proj", static_cast<uint32_t>(variant), logs[0], logs[1]);
    }
}

// ============================================================================
// 7. 3D Picking: PickObject (23), PickPoint (24), PickFloorHelper/OrTerrain/AtLevel (25,26),
//    PickCeiling (27), PickWallRay/CurvedPool/WallHelper/Wall (28), PickFenceHelper/Fence (29),
//    PickAwningHelper/Awning (30), PickFloorOrCeiling (31), PickSurfaceOrWallHelper/SurfaceOrWall (32),
//    PickElement (33), PickRoof (34)
// ============================================================================
DIFF_TEST(cTSWinSceneGraph_Picking3D, 0x5bb5a6)
{
    CachedGlobalsGuard guard;
    MinimalWinSceneGraphStandIns si;
    PickEnv env;
    gE = &env;

    auto runBoth = [&](const char *what, uint32_t seed, auto &&setup, auto &&act) {
        ++ctx.cases;
        std::vector<std::string> logs[2];
        std::string out[2];
        for (int side = 0; side < 2; ++side) {
            env.Reset();
            setup(env);
            gLog = &logs[side];

            uint8_t fill[cTSWinSceneGraph::kSize];
            std::memset(fill, 0x11, sizeof(fill));
            void *raw = ::operator new(cTSWinSceneGraph::kSize);
            std::memcpy(raw, fill, cTSWinSceneGraph::kSize);
            gSelf = raw;
            if (side == 0) ctx.Original<void *(__thiscall *)(void *)>(kRvaCtor)(raw);
            else ::new (raw) cTSWinSceneGraph();

            auto *obj = static_cast<cTSWinSceneGraph *>(raw);
            obj->AddRef();
            obj->mParent = nullptr;
            obj->mArea[0] = 0;
            obj->mArea[1] = 0;
            obj->mArea[2] = 800;
            obj->mArea[3] = 600;
            obj->mSGSystem.Assign(env.sgSys.AsSGSystem());
            obj->mRootSceneNode.Assign(reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(&env.root));
            env.toolbar.winSceneGraphFace248 = static_cast<cITSWinSceneGraph *>(obj);

            out[side] = act(obj, side == 1, env);

            if (side == 0) ctx.Original<void(__thiscall *)(void *)>(kRvaDtor)(obj);
            else obj->~cTSWinSceneGraph();
            ::operator delete(raw, cTSWinSceneGraph::kSize);
            gSelf = nullptr;
            gLog = nullptr;
        }
        if (out[0] != out[1]) ctx.Fail("%s[%u] orig='%s' ours='%s'", what, seed, out[0].c_str(), out[1].c_str());
        DiffLogs(ctx, what, seed, logs[0], logs[1]);
    };

    // --- PickPoint (slot 24, 0x5b8a24) ---
    {
        FakeHitNode n;
        n.tag = "ptNode";
        for (int v = 0; v < 3; ++v) {
            runBoth(
                "PickPoint", static_cast<uint32_t>(v),
                [&](PickEnv &e) {
                    if (v > 0) e.root.script.push_back({&e.qsm.sNearer400, &n, 5.0f});
                },
                [&](cTSWinSceneGraph *obj, bool, PickEnv &) -> std::string {
                    float pt[3] = {-9.0f, -9.0f, -9.0f};
                    void *hit = CallSlot<void *>(static_cast<cITSWinSceneGraph *>(obj), 24, 100, 100,
                                                 v == 2 ? nullptr : pt);
                    char b[96];
                    std::snprintf(b, sizeof(b), "%s|(%.2f,%.2f,%.2f)", hit ? n.tag : "null", pt[0], pt[1], pt[2]);
                    return b;
                });
        }
    }

    // --- PickObject (slot 23, 0x5bb117) ---
    {
        FakeHitNode n1, n2, n3;
        n1.tag = "n1";
        n2.tag = "n2";
        n3.tag = "n3";
        FakeVBaseEntity objA, objTile;
        objA.Init("objA");
        objTile.Init("objTile");
        FakeTSObject tileTS;
        tileTS.tag = "tileTS";
        tileTS.attr62 = 1;
        tileTS.modelObj = &objTile;

        for (int v = 0; v < 8; ++v) {
            runBoth(
                "PickObject", static_cast<uint32_t>(v),
                [&](PickEnv &e) {
                    n1.flags = n2.flags = n3.flags = 0;
                    if (v == 0) {
                        // Miss
                    } else if (v == 1) {
                        // Direct cIObject hit
                        e.root.script.push_back({&e.qsm.sNearer400, &n1, 3.5f});
                        e.nearestObjQueue = {&objA};
                    } else if (v == 2) {
                        // Flag 0x12 supported + visible -> breaks and returns null
                        n1.flags = 1u << 0x12;
                        e.root.script.push_back({&e.qsm.sNearer400, &n1, 2.0f});
                        e.root.script.push_back({&e.qsm.sNearer400, &n2, 1.0f});
                        e.nearestObjQueue = {nullptr, &objA};
                        e.withTileLevel = 1;
                        e.isPosSupported = true;
                        e.sceneMgr.frameFlags[1 + 2] = 1;
                    } else if (v == 3) {
                        // Flag 0x12 level 0 in-world tile object hit
                        n1.flags = 1u << 0x12;
                        e.root.script.push_back({&e.qsm.sNearer400, &n1, 2.5f});
                        e.nearestObjQueue = {nullptr};
                        e.withTileLevel = 0;
                        e.isPosSupported = false;
                        e.worldDB.inWorld = true;
                        e.worldDB.tileObjIds = {1};
                        e.objTable.objs[0] = &tileTS;
                    } else if (v == 4) {
                        // Flag 0x12 unsupported -> steps through to n2 (objA)
                        n1.flags = 1u << 0x12;
                        e.root.script.push_back({&e.qsm.sNearer400, &n1, 2.0f});
                        e.root.script.push_back({&e.qsm.sNearer400, &n2, 1.5f});
                        e.nearestObjQueue = {nullptr, &objA};
                        e.withTileLevel = 1;
                        e.isPosSupported = false;
                    } else if (v == 5) {
                        // Flag 0x13: sets hitFlag13, steps to n2 (not an obj -> breaks!)
                        n1.flags = 1u << 0x13;
                        e.root.script.push_back({&e.qsm.sNearer400, &n1, 2.0f});
                        e.root.script.push_back({&e.qsm.sNearer400, &n2, 1.0f});
                        e.root.script.push_back({&e.qsm.sNearer400, &n3, 1.0f});
                        e.nearestObjQueue = {nullptr, nullptr, &objA};
                    } else if (v == 6) {
                        // Flag 0x19 -> immediate break
                        n1.flags = 1u << 0x19;
                        e.root.script.push_back({&e.qsm.sNearer400, &n1, 2.0f});
                        e.root.script.push_back({&e.qsm.sNearer400, &n2, 1.0f});
                        e.nearestObjQueue = {nullptr, &objA};
                    } else {
                        // Flag 0x12 supported but FrameFlag == 0 -> steps through, plus null outPoint/outHitDist
                        n1.flags = 1u << 0x12;
                        e.root.script.push_back({&e.qsm.sNearer400, &n1, 2.0f});
                        e.root.script.push_back({&e.qsm.sNearer400, &n2, 1.25f});
                        e.nearestObjQueue = {nullptr, &objA};
                        e.withTileLevel = 1;
                        e.isPosSupported = true;
                        e.sceneMgr.frameFlags[1 + 2] = 0;
                    }
                },
                [&](cTSWinSceneGraph *obj, bool, PickEnv &) -> std::string {
                    float pt[3] = {-1.0f, -1.0f, -1.0f};
                    float dist = -1.0f;
                    auto *got = CallSlot<nTSSG::cIObject *>(static_cast<cITSWinSceneGraph *>(obj), 23, 50, 60, true,
                                                            v == 7 ? nullptr : pt, v == 7 ? nullptr : &dist);
                    const char *name = got ? reinterpret_cast<FakeVBaseEntity *>(got)->vbase.tag : "null";
                    char b[128];
                    std::snprintf(b, sizeof(b), "%s|(%.2f,%.2f,%.2f)|%.4f", name, pt[0], pt[1], pt[2], dist);
                    return b;
                });
        }
    }

    // --- PickFloorHelper (0x5ba299), PickFloorOrTerrain (slot 25, 0x5ba590), PickFloorAtLevel (slot 26, 0x5ba5bc) ---
    {
        FakeHitNode f1, f2;
        f1.tag = "f1";
        f2.tag = "f2";
        for (int v = 0; v < 10; ++v) {
            runBoth(
                "PickFloor", static_cast<uint32_t>(v),
                [&](PickEnv &e) {
                    if (v == 0) {
                        // PickFloorOrTerrain: deck below not in pool -> skipVis forced true
                        e.root.script.push_back({&e.qsm.sNearer440000, &f1, 4.0f});
                        e.withTileLevel = 0;
                        e.isBelowDeck = true;
                        e.worldDB.curvedPools.inPool = false;
                        e.isPosSupported = true;
                    } else if (v == 1) {
                        // PickFloorOrTerrain: deck below IN pool + includeUnderground -> forceVisCheck
                        e.root.script.push_back({&e.qsm.sNearer440000, &f1, 4.0f});
                        e.withTileLevel = 0;
                        e.isBelowDeck = true;
                        e.worldDB.curvedPools.inPool = true;
                        e.isPosSupported = true;
                    } else if (v == 2) {
                        // PickFloorOrTerrain: level < minLevel (-1 < 0) -> immediate break false
                        e.root.script.push_back({&e.qsm.sNearer440000, &f1, 4.0f});
                        e.withTileLevel = -1;
                    } else if (v == 3) {
                        // PickFloorAtLevel target=-1 (allows level -1)
                        e.root.script.push_back({&e.qsm.sNearer440000, &f1, 2.0f});
                        e.root.script.push_back({&e.qsm.sNearer440000, &f2, 3.0f});
                        e.withTileLevelQueue = {0, -1};
                        e.isPosSupported = true;
                    } else if (v == 4) {
                        // PickFloorAtLevel target=2, level 1 filtered out -> steps to level 2
                        e.root.script.push_back({&e.qsm.sNearer440000, &f1, 2.0f});
                        e.root.script.push_back({&e.qsm.sNearer440000, &f2, 3.0f});
                        e.withTileLevelQueue = {1, 2};
                        e.isPosSupported = true;
                    } else if (v == 5) {
                        // PickFloorHelper useIsPositionSupported=false (HasFloorOrStructureAt), first invisible, second visible
                        e.root.script.push_back({&e.qsm.sNearer440000, &f1, 1.5f});
                        e.root.script.push_back({&e.qsm.sNearer440000, &f2, 2.5f});
                        e.withTileLevelQueue = {1, 0};
                        e.hasFloorAt = true;
                        e.sceneMgr.frameFlags[1 + 2] = 0;
                        e.sceneMgr.frameFlags[0 + 2] = 1;
                    } else if (v == 6) {
                        // PickFloorHelper useIsPositionSupported=false with includeUnderground=true on level 0 (forceVisCheck)
                        e.root.script.push_back({&e.qsm.sNearer440000, &f1, 3.0f});
                        e.withTileLevel = 0;
                        e.hasFloorAt = true;
                    } else if (v == 8 || v == 9) {
                        // PickFloorAtLevel target=0 (skipVisibility=false) with checkDeckBelow=true: distinguishes
                        // curvedPool->FindPoolAt false (effSkipVis=true) vs true (effSkipVis=false).
                        e.root.script.push_back({&e.qsm.sNearer440000, &f1, 4.0f});
                        e.withTileLevel = 0;
                        e.isBelowDeck = true;
                        e.worldDB.curvedPools.inPool = (v == 9);
                        e.isPosSupported = true;
                    } else {
                        // Miss
                    }
                },
                [&](cTSWinSceneGraph *obj, bool ours, PickEnv &) -> std::string {
                    nTSWorld::WorldPoint pt{-5.0f, -5.0f, -5};
                    float dist = -1.0f;
                    bool ok = false;
                    void *const f248 = static_cast<cITSWinSceneGraph *>(obj);
                    if (v <= 2) {
                        ok = CallSlot<bool>(f248, 25, 40, 50, &pt, true, v == 1);
                    } else if (v <= 4 || v >= 8) {
                        const int32_t lvl = (v == 3) ? -1 : (v == 4 ? 2 : 0);
                        ok = CallSlot<bool>(f248, 26, 40, 50, lvl, &pt, true);
                    } else {
                        ok = ours ? obj->PickFloorHelper(40, 50, false, true, true, false, false, 0, v == 6,
                                                         v == 7 ? nullptr : &pt, v == 7 ? nullptr : &dist)
                                  : ctx.Original<bool(__thiscall *)(void *, int32_t, int32_t, bool, bool, bool, bool,
                                                                    bool, int32_t, bool, nTSWorld::WorldPoint *,
                                                                    float *)>(kRvaPickFloorHelper)(
                                        obj, 40, 50, false, true, true, false, false, 0, v == 6,
                                        v == 7 ? nullptr : &pt, v == 7 ? nullptr : &dist);
                    }
                    char b[96];
                    std::snprintf(b, sizeof(b), "%u|(%.2f,%.2f,%d)|%.4f", ok ? 1u : 0u, pt.x, pt.y, pt.level, dist);
                    return b;
                });
        }
    }

    // --- PickCeiling (slot 27, 0x5b87af) ---
    {
        FakeHitNode c1, c2;
        c1.tag = "c1";
        c2.tag = "c2";
        for (int v = 0; v < 6; ++v) {
            runBoth(
                "PickCeiling", static_cast<uint32_t>(v),
                [&](PickEnv &e) {
                    // Camera at z=2, ray pointing UP (+z) so hitPos.z > camZ when v != 0
                    e.viewer.viewXform = {{0.0f, 0.0f, 2.0f, 0.0f, 0.0f, 0.0f, 1.0f}};
                    e.viewer.farPt[2] = (v == 0) ? -5.0f : 12.0f;
                    e.sceneMgr.firstFrame = 0;
                    if (v == 0) {
                        // hitPos.z < camZ -> returns false immediately
                        e.root.script.push_back({&e.qsm.sNearer20000000, &c1, 2.0f});
                    } else if (v == 1) {
                        // level < 1 -> breaks false
                        e.root.script.push_back({&e.qsm.sNearer20000000, &c1, 2.0f});
                        e.withTileLevel = 0;
                    } else if (v == 2) {
                        // filterLevel rejects 1, steps to 2 and succeeds
                        e.root.script.push_back({&e.qsm.sNearer20000000, &c1, 2.0f});
                        e.root.script.push_back({&e.qsm.sNearer20000000, &c2, 1.5f});
                        e.withTileLevelQueue = {1, 2};
                    } else if (v == 3) {
                        // level <= FirstFrame -> skipped
                        e.sceneMgr.firstFrame = 1;
                        e.root.script.push_back({&e.qsm.sNearer20000000, &c1, 2.0f});
                        e.withTileLevel = 1;
                    } else if (v == 4) {
                        // FrameFlag(level - 1) == 0 -> skipped
                        e.root.script.push_back({&e.qsm.sNearer20000000, &c1, 2.0f});
                        e.withTileLevel = 2;
                        e.sceneMgr.frameFlags[1 + 2] = 0;
                    } else {
                        // Direct hit with null outPoint / outHitDist
                        e.root.script.push_back({&e.qsm.sNearer20000000, &c1, 3.0f});
                        e.withTileLevel = 1;
                    }
                },
                [&](cTSWinSceneGraph *obj, bool, PickEnv &) -> std::string {
                    nTSWorld::WorldPoint pt{-1.0f, -1.0f, -1};
                    float dist = -1.0f;
                    const bool ok = CallSlot<bool>(static_cast<cITSWinSceneGraph *>(obj), 27, 10, 20, true, false,
                                                   v == 2, 2, v == 5 ? nullptr : &pt, v == 5 ? nullptr : &dist);
                    char b[96];
                    std::snprintf(b, sizeof(b), "%u|(%.2f,%.2f,%d)|%.4f", ok ? 1u : 0u, pt.x, pt.y, pt.level, dist);
                    return b;
                });
        }
    }

    // --- PickWallRay (0x5baf58), PickCurvedPool (0x5b8b7f), PickWallHelper (0x5bd467), PickWall (slot 28, 0x5bd694) ---
    {
        FakeHitNode w1, w2, fl, poolN;
        w1.tag = "w1";
        w2.tag = "w2";
        fl.tag = "fl";
        poolN.tag = "poolN";
        FakeExtension poolExt;
        poolExt.vt = FakeExtension::WallTable();
        poolExt.wallSeg = {{4.0f, 5.0f, -1}, {5.0f, 5.0f, -1}};

        // ULP edge tests for wallT vs floorT: diff = -33 (fail), -32 (pass), 0 (pass), +31 (pass), +32 (fail)
        auto stepUlps = [](float base, int32_t ulps) -> float {
            const uint32_t bits = std::bit_cast<uint32_t>(base);
            return std::bit_cast<float>(bits + static_cast<uint32_t>(ulps));
        };
        const float baseT = 5.0f;
        const float ulpCases[] = {stepUlps(baseT, -33), stepUlps(baseT, -32), baseT, stepUlps(baseT, 31),
                                  stepUlps(baseT, 32)};
        for (int v = 0; v < 12; ++v) {
            runBoth(
                "PickWall", static_cast<uint32_t>(v),
                [&](PickEnv &e) {
                    poolN.ext = &poolExt;
                    poolN.extIid = nTSSG::cICurvedPoolWall::kIid;
                    if (v == 0) {
                        // Wall miss
                    } else if (v == 1) {
                        // Wall hit, no floor hit, NearestWall ok, kind3 fence with relZ < 0.75 -> wallId = 0x12d
                        e.root.script.push_back({&e.qsm.sNearer80000, &w1, 3.0f});
                        e.root.script.push_back({&e.qsm.sNearer80000, &w2, 1.0f});
                        e.isKind3 = true;
                        e.partitions.hasFence = true;
                        e.groundHeight = 7.0; // hitPos.z ~ 6.7 -> relZ < 0.75
                    } else if (v == 2) {
                        // Wall hit, no floor hit, kind3 fence with relZ >= 0.75 -> keeps original wallId
                        e.root.script.push_back({&e.qsm.sNearer80000, &w1, 3.0f});
                        e.isKind3 = true;
                        e.partitions.hasFence = true;
                        e.groundHeight = 0.0;
                    } else if (v == 3) {
                        // Wall hit, no floor hit, NearestWall false -> false
                        e.root.script.push_back({&e.qsm.sNearer80000, &w1, 3.0f});
                        e.nearestWallOk = false;
                    } else if (v >= 4 && v <= 8) {
                        // Floor hit at baseT, wall hit at ulpCases[v-4] (tests exact -33/-32/0/+31/+32 ULP boundary!)
                        // Note: for wallT < floorT (i.e. floorT > wallT), passes immediately; for wallT >= floorT, ULP check governs!
                        e.root.script.push_back({&e.qsm.sNearer440000, &fl, baseT});
                        e.root.script.push_back({&e.qsm.sNearer80000, &w1, ulpCases[v - 4]});
                    } else if (v == 9) {
                        // Floor hit closer than wall, level == -1 + curved pool + IsDeckFoundationTile == true -> bypasses depth check!
                        e.root.script.push_back({&e.qsm.sNearer440000, &fl, 2.0f});
                        e.root.script.push_back({&e.qsm.sNearer80000, &w1, 8.0f});
                        e.root.script.push_back({&e.qsm.sAny80000, &poolN, 8.0f});
                        e.nearestWallSeg = {{1.0f, 1.0f, -1}, {2.0f, 1.0f, -1}};
                        e.withTileLevel = 0;
                        e.isDeckFound = true;
                    } else if (v == 10) {
                        // Floor hit closer, level == -1, curved pool miss (ext missing), IsDeckFoundationTile == false -> rejected
                        poolN.ext = nullptr;
                        e.root.script.push_back({&e.qsm.sNearer440000, &fl, 2.0f});
                        e.root.script.push_back({&e.qsm.sNearer80000, &w1, 8.0f});
                        e.root.script.push_back({&e.qsm.sAny80000, &poolN, 8.0f});
                        e.nearestWallSeg = {{1.0f, 1.0f, -1}, {2.0f, 1.0f, -1}};
                        e.withTileLevel = 0;
                        e.isDeckFound = false;
                    } else {
                        // PickWall slot 28 wrapper directly
                        e.root.script.push_back({&e.qsm.sNearer80000, &w1, 3.0f});
                    }
                },
                [&](cTSWinSceneGraph *obj, bool ours, PickEnv &) -> std::string {
                    nTSSG::WallSegment seg{};
                    float d1 = -1.0f, d2 = -1.0f;
                    uint32_t wallId = 999;
                    bool ok = false;
                    if (v == 11) {
                        ok = CallSlot<bool>(static_cast<cITSWinSceneGraph *>(obj), 28, 10, 20, &seg, &wallId);
                    } else {
                        ok = ours ? obj->PickWallHelper(10, 20, &seg, &d1, &d2, &wallId)
                                  : ctx.Original<bool(__thiscall *)(void *, int32_t, int32_t, nTSSG::WallSegment *,
                                                                    float *, float *, uint32_t *)>(kRvaPickWallHelper)(
                                        obj, 10, 20, &seg, &d1, &d2, &wallId);
                    }
                    char b[160];
                    std::snprintf(b, sizeof(b), "%u|id=%u|(%.1f,%.1f,%d)->(%.1f,%.1f,%d)|%.4f,%.4f", ok ? 1u : 0u,
                                  wallId, seg.from.x, seg.from.y, seg.from.level, seg.to.x, seg.to.y, seg.to.level, d1,
                                  d2);
                    return b;
                });
        }
    }

    // --- PickFenceHelper (0x5b9665) & PickFence (slot 29, 0x5b978a) ---
    // --- PickAwningHelper (0x5b8652) & PickAwning (slot 30, 0x5b8777) ---
    {
        FakeHitNode fn, an;
        fn.tag = "fn";
        an.tag = "an";
        FakeExtension fExt, aExt;
        fExt.vt = FakeExtension::FenceTable();
        fExt.fenceEdge = {{{1.0f, 2.0f, 0}, {3.0f, 4.0f, 1}}};
        aExt.vt = FakeExtension::AwningTable();
        aExt.awningTile = {9, 10, 2};

        for (int v = 0; v < 4; ++v) {
            runBoth(
                "PickFence", static_cast<uint32_t>(v),
                [&](PickEnv &e) {
                    fn.ext = (v == 2) ? &fExt : nullptr;
                    fn.extIid = nTSSG::cIFenceDataExtension::kIid;
                    if (v >= 1 && v <= 2) e.root.script.push_back({&e.qsm.sAny800000, &fn, 4.5f});
                },
                [&](cTSWinSceneGraph *obj, bool ours, PickEnv &) -> std::string {
                    nTSSG::FloorEdge edge{};
                    float d = -1.0f;
                    bool ok = false;
                    if (v == 3) {
                        // PickFence slot 29 on miss (safe on original; hit with null outHitDist is ORIGINAL-BUG)
                        ok = CallSlot<bool>(static_cast<cITSWinSceneGraph *>(obj), 29, 10, 20, &edge);
                    } else {
                        ok = ours ? obj->PickFenceHelper(10, 20, &edge, &d)
                                  : ctx.Original<bool(__thiscall *)(void *, int32_t, int32_t, nTSSG::FloorEdge *,
                                                                    float *)>(kRvaPickFenceHelper)(obj, 10, 20, &edge,
                                                                                                   &d);
                    }
                    char b[96];
                    std::snprintf(b, sizeof(b), "%u|(%.1f,%.1f,%d,%.1f,%.1f,%d)|%.2f", ok ? 1u : 0u, edge.point[0].x,
                                  edge.point[0].y, edge.point[0].level, edge.point[1].x, edge.point[1].y,
                                  edge.point[1].level, d);
                    return b;
                });

            runBoth(
                "PickAwning", static_cast<uint32_t>(v),
                [&](PickEnv &e) {
                    an.ext = (v == 2) ? &aExt : nullptr;
                    an.extIid = nTSSG::cIAwningDataExtension::kIid;
                    if (v >= 1 && v <= 2) e.root.script.push_back({&e.qsm.sAny10000000, &an, 6.25f});
                },
                [&](cTSWinSceneGraph *obj, bool ours, PickEnv &) -> std::string {
                    worlditer::TileCoord tile{};
                    float d = -1.0f;
                    bool ok = false;
                    if (v == 3) {
                        ok = CallSlot<bool>(static_cast<cITSWinSceneGraph *>(obj), 30, 10, 20, &tile);
                    } else {
                        ok = ours ? obj->PickAwningHelper(10, 20, &tile, &d)
                                  : ctx.Original<bool(__thiscall *)(void *, int32_t, int32_t, worlditer::TileCoord *,
                                                                    float *)>(kRvaPickAwningHelper)(obj, 10, 20, &tile,
                                                                                                    &d);
                    }
                    char b[64];
                    std::snprintf(b, sizeof(b), "%u|(%d,%d,%d)|%.2f", ok ? 1u : 0u, tile.x, tile.y, tile.level, d);
                    return b;
                });
        }
    }

    // --- PickFloorOrCeiling (slot 31, 0x5b97a6) & PickSurfaceOrWall (slot 32, 0x5ba6a4) ---
    {
        FakeHitNode n;
        n.tag = "n";
        for (int v = 0; v < 6; ++v) {
            runBoth(
                "PickFloorOrCeiling", static_cast<uint32_t>(v),
                [&](PickEnv &e) {
                    e.viewer.viewXform = {{0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f}};
                    e.viewer.farPt[2] = 10.0f;
                    e.withTileLevel = 1;
                    if (v == 1) e.root.script.push_back({&e.qsm.sNearer440000, &n, 3.0f});
                    else if (v == 2) e.root.script.push_back({&e.qsm.sNearer20000000, &n, 3.0f});
                    else if (v == 3) {
                        e.root.script.push_back({&e.qsm.sNearer440000, &n, 2.0f});
                        e.root.script.push_back({&e.qsm.sNearer20000000, &n, 4.0f});
                    } else if (v == 4) {
                        e.root.script.push_back({&e.qsm.sNearer440000, &n, 4.0f});
                        e.root.script.push_back({&e.qsm.sNearer20000000, &n, 4.0f}); // tie -> ceiling (2)
                    } else if (v == 5) {
                        e.root.script.push_back({&e.qsm.sNearer440000, &n, 5.0f});
                        e.root.script.push_back({&e.qsm.sNearer20000000, &n, 2.0f});
                    }
                },
                [&](cTSWinSceneGraph *obj, bool, PickEnv &) -> std::string {
                    nTSWorld::WorldPoint pt{-9.0f, -9.0f, -9};
                    const uint32_t r = CallSlot<uint32_t>(static_cast<cITSWinSceneGraph *>(obj), 31, 10, 20, &pt);
                    char b[64];
                    std::snprintf(b, sizeof(b), "%u|(%.2f,%.2f,%d)", r, pt.x, pt.y, pt.level);
                    return b;
                });

            runBoth(
                "PickSurfaceOrWall", static_cast<uint32_t>(v),
                [&](PickEnv &e) {
                    if (v == 1) e.root.script.push_back({&e.qsm.sNearer440000, &n, 3.0f});
                    else if (v == 2) e.root.script.push_back({&e.qsm.sNearer80000, &n, 3.0f});
                    else if (v == 3) {
                        e.withTileLevelQueue = {2}; // floorPt.level = 2 vs WithLevelOfGround level = 5
                        e.withTileLevel = 5;
                        e.root.script.push_back({&e.qsm.sNearer440000, &n, 3.0f});
                        e.root.script.push_back({&e.qsm.sNearer80000, &n, 3.0f}); // floorT <= wallT -> floor
                    } else if (v == 4) {
                        e.root.script.push_back({&e.qsm.sNearer440000, &n, 5.0f});
                        e.root.script.push_back({&e.qsm.sNearer80000, &n, 2.0f}); // wall wins
                    } else if (v == 5) {
                        e.root.script.push_back({&e.qsm.sNearer80000, &n, 2.0f}); // null outPoint
                    }
                },
                [&](cTSWinSceneGraph *obj, bool, PickEnv &) -> std::string {
                    nTSWorld::WorldPoint pt{-9.0f, -9.0f, -9};
                    const bool ok = CallSlot<bool>(static_cast<cITSWinSceneGraph *>(obj), 32, 10, 20,
                                                   v == 5 ? nullptr : &pt);
                    char b[64];
                    std::snprintf(b, sizeof(b), "%u|(%.2f,%.2f,%d)", ok ? 1u : 0u, pt.x, pt.y, pt.level);
                    return b;
                });
        }
    }

    // --- PickElement (slot 33, 0x5bb5a6): full 6-way tournament matrix ---
    {
        FakeHitNode nFl, nCeil, nW1, nW2, nObj, nFen, nAwn;
        nFl.tag = "fl";
        nCeil.tag = "ce";
        nW1.tag = "w1";
        nW2.tag = "w2";
        nObj.tag = "ob";
        nFen.tag = "fe";
        nAwn.tag = "aw";
        FakeVBaseEntity sgObj;
        sgObj.Init("sgObj");
        FakeExtension fExt, aExt;
        fExt.vt = FakeExtension::FenceTable();
        fExt.fenceEdge = {{{1.0f, 2.0f, 0}, {3.0f, 4.0f, 0}}};
        aExt.vt = FakeExtension::AwningTable();
        aExt.awningTile = {6, 7, 1};
        nFen.ext = &fExt;
        nFen.extIid = nTSSG::cIFenceDataExtension::kIid;
        nAwn.ext = &aExt;
        nAwn.extIid = nTSSG::cIAwningDataExtension::kIid;

        struct TCase {
            float fl, ce, w1, w2, ob, fe, aw; // <0 means miss
            bool nullOuts;
        };
        static constexpr TCase kT[] = {
            {-1, -1, -1, -1, -1, -1, -1, false}, // 0: nothing
            {5, -1, -1, -1, -1, -1, -1, false},  // 1: floor solo
            {-1, 5, -1, -1, -1, -1, -1, false},  // 2: ceiling solo
            {-1, -1, 5, 3, -1, -1, -1, false},   // 3: wall solo (w2 <= w1 -> picks w2)
            {-1, -1, 3, 5, -1, -1, -1, false},   // 3: wall solo (w1 < w2 -> picks w1)
            {-1, -1, -1, -1, 5, -1, -1, false},  // 4: object solo
            {-1, -1, -1, -1, -1, 5, -1, false},  // 5: fence solo
            {-1, -1, -1, -1, -1, -1, 5, false},  // 6: awning solo
            {-1, -1, 5, 6, -1, 5, -1, false},    // Wall vs Fence: fe <= w1 -> fence
            {-1, -1, 5, 6, -1, 6, -1, false},    // Wall vs Fence: fe > w1 -> wall
            {5, -1, -1, -1, -1, 5, -1, false},   // Floor vs Fence: fl <= fe -> floor
            {6, -1, -1, -1, -1, 5, -1, false},   // Floor vs Fence: fl > fe -> fence
            {5, -1, 4, 6, -1, -1, -1, false},    // Floor vs Wall: w1 < fl -> wall
            {5, -1, 5, 6, -1, -1, -1, false},    // Floor vs Wall: w1 == fl -> floor
            {5, -1, -1, -1, 4, -1, -1, false},   // Obj vs Floor: ob < fl -> obj
            {5, -1, -1, -1, 5, -1, -1, false},   // Obj vs Floor: ob == fl -> floor
            {-1, -1, 5, 4, 4, -1, -1, false},    // Obj vs Wall: w2 <= ob -> wall
            {-1, -1, 5, 6, 4, -1, -1, false},    // Obj vs Wall: w2 > ob -> obj
            {-1, -1, -1, -1, 9, 2, -1, false},   // Obj always beats Fence
            {-1, -1, 5, 6, -1, -1, 5, false},    // Awning vs Wall: aw <= w1 -> awning
            {-1, -1, 5, 6, -1, -1, 6, false},    // Awning vs Wall: aw > w1 -> wall
            {-1, -1, -1, -1, 5, -1, 5, false},   // Awning vs Obj: aw <= ob -> awning
            {-1, -1, -1, -1, 5, -1, 6, false},   // Awning vs Obj: aw > ob -> obj
            {-1, -1, -1, -1, -1, 5, 5, false},   // Awning vs Fence: aw <= fe -> awning
            {-1, -1, -1, -1, -1, 5, 6, false},   // Awning vs Fence: aw > fe -> fence
            {5, -1, -1, -1, -1, -1, 5, false},   // Awning vs Floor: fl < aw false -> awning
            {4, -1, -1, -1, -1, -1, 5, false},   // Awning vs Floor: fl < aw true -> floor
            {-1, 4, -1, -1, -1, -1, 5, false},   // Awning vs Ceiling: aw > ce -> ceiling
            {-1, 5, -1, -1, -1, -1, 5, false},   // Awning vs Ceiling: aw <= ce -> awning
            {-1, 5, 5, 6, -1, -1, -1, false},    // Ceiling vs Wall: ce <= w1 -> ceiling
            {-1, 6, 5, 6, -1, -1, -1, false},    // Ceiling vs Wall: ce > w1 -> wall
            {-1, 5, -1, -1, 5, -1, -1, false},   // Ceiling vs Obj: ce <= ob -> ceiling
            {-1, 6, -1, -1, 5, -1, -1, false},   // Ceiling vs Obj: ce > ob -> obj
            {-1, 5, -1, -1, -1, 5, -1, false},   // Ceiling vs Fence: ce <= fe -> ceiling
            {-1, 6, -1, -1, -1, 5, -1, false},   // Ceiling vs Fence: ce > fe -> fence
            {5, 5, -1, -1, -1, -1, -1, false},   // Ceiling vs Floor: ce <= fl -> ceiling
            {5, 6, -1, -1, -1, -1, -1, false},   // Ceiling vs Floor: ce > fl -> floor
            {5, -1, -1, -1, -1, -1, -1, true},   // null out pointers on hit
        };
        for (size_t i = 0; i < std::size(kT); ++i) {
            const TCase &tc = kT[i];
            runBoth(
                "PickElement", static_cast<uint32_t>(i),
                [&](PickEnv &e) {
                    e.viewer.viewXform = {{0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f}};
                    e.viewer.farPt[2] = 10.0f;
                    e.withTileLevel = 1;
                    // First floor pick (PickElement's own PickFloorHelper)
                    if (tc.fl >= 0) e.root.script.push_back({&e.qsm.sNearer440000, &nFl, tc.fl});
                    else e.root.script.push_back({&e.qsm.sNearer440000, nullptr, 0.0f});
                    // Second floor pick (inside PickWallHelper) -> miss so wall always keeps w1/w2 directly
                    e.root.script.push_back({&e.qsm.sNearer440000, nullptr, 0.0f});

                    if (tc.ce >= 0) e.root.script.push_back({&e.qsm.sNearer20000000, &nCeil, tc.ce});
                    if (tc.w1 >= 0) {
                        e.root.script.push_back({&e.qsm.sNearer80000, &nW1, tc.w1});
                        if (tc.w2 >= 0) {
                            // PickWallRay adds t + 0.001f + t2, so pass t2 = w2 - w1 - 0.001f (or positive offset)
                            e.root.script.push_back({&e.qsm.sNearer80000, &nW2, tc.w2 - tc.w1 - 0.001f});
                        }
                    }
                    if (tc.ob >= 0) {
                        e.root.script.push_back({&e.qsm.sNearer400, &nObj, tc.ob});
                        e.nearestObjQueue = {&sgObj};
                    }
                    if (tc.fe >= 0) e.root.script.push_back({&e.qsm.sAny800000, &nFen, tc.fe});
                    if (tc.aw >= 0) e.root.script.push_back({&e.qsm.sAny10000000, &nAwn, tc.aw});
                },
                [&](cTSWinSceneGraph *obj, bool, PickEnv &) -> std::string {
                    nTSWorld::WorldPoint pt{-1, -1, -1};
                    nTSSG::WallSegment seg{};
                    worlditer::TileCoord awn{-1, -1, -1};
                    nTSSG::cIObject *outObj = nullptr;
                    uint32_t wallId = 0;
                    float dist = -1.0f;
                    const uint32_t kind = CallSlot<uint32_t>(
                        static_cast<cITSWinSceneGraph *>(obj), 33, 10, 20, tc.nullOuts ? nullptr : &pt,
                        tc.nullOuts ? nullptr : &seg, tc.nullOuts ? nullptr : &awn, tc.nullOuts ? nullptr : &outObj,
                        &wallId, &dist);
                    char b[128];
                    std::snprintf(b, sizeof(b), "k=%u|d=%.3f|w=%u|o=%u", kind, dist, wallId, outObj ? 1u : 0u);
                    return b;
                });
        }
    }

    // --- PickRoof (slot 34, 0x5bc306) ---
    {
        FakeHitNode roofNode, flNode;
        roofNode.tag = "roofNode";
        flNode.tag = "flNode";
        FakeShape sh1, sh2;
        sh1.tag = "sh1";
        sh2.tag = "sh2";
        FakeBound fakeBound;
        nGZCompGeom::cIBound *boundPtrs[1] = {reinterpret_cast<nGZCompGeom::cIBound *>(&fakeBound)};
        auto stepUlps = [](float base, int32_t ulps) -> float {
            return std::bit_cast<float>(std::bit_cast<uint32_t>(base) + static_cast<uint32_t>(ulps));
        };
        const float roofT = 4.0f;

        for (int v = 0; v < 9; ++v) {
            runBoth(
                "PickRoof", static_cast<uint32_t>(v),
                [&](PickEnv &e) {
                    roofNode.qiShapeRef = (v != 3);
                    roofNode.shapes.clear();
                    sh1.lodInfo = {};
                    sh2.lodInfo = {};
                    Name(&fakeBound, "bound0");
                    Name(&sh1.partGeom, "geom1");
                    Name(&sh2.partGeom, "geom2");
                    if (v >= 1) {
                        e.root.script.push_back({&e.qsm.sNearer1000000, &roofNode, roofT});
                    }
                    if (v == 2) {
                        // Floor closer than roof -> -1
                        e.root.script.push_back({&e.qsm.sNearer440000, &flNode, 2.0f});
                    }
                    if (v == 4) {
                        // Empty shape list -> -1
                    } else if (v == 5) {
                        // sh1 has null mPartBounds; sh2 hits with diff = -33 (rejected)
                        sh2.lodInfo.mPartBounds = boundPtrs;
                        roofNode.shapes = {reinterpret_cast<nGZSceneGraph::cIShape *>(&sh1),
                                           reinterpret_cast<nGZSceneGraph::cIShape *>(&sh2)};
                        e.boundHitQueue = {{true, stepUlps(roofT, -33)}};
                    } else if (v == 6) {
                        // sh1 misses bound; sh2 hits within +31 ULPs -> returns roofId!
                        sh1.lodInfo.mPartBounds = boundPtrs;
                        sh2.lodInfo.mPartBounds = boundPtrs;
                        roofNode.shapes = {reinterpret_cast<nGZSceneGraph::cIShape *>(&sh1),
                                           reinterpret_cast<nGZSceneGraph::cIShape *>(&sh2)};
                        e.boundHitQueue = {{false, 9.0f}, {true, stepUlps(roofT, 31)}};
                        e.roofMgr.roofIdAnswer = 77;
                    } else if (v == 7) {
                        // sh1 hits at +32 ULPs (rejected), sh2 hits at -32 ULPs (accepted, null outHitDist)
                        sh1.lodInfo.mPartBounds = boundPtrs;
                        sh2.lodInfo.mPartBounds = boundPtrs;
                        roofNode.shapes = {reinterpret_cast<nGZSceneGraph::cIShape *>(&sh1),
                                           reinterpret_cast<nGZSceneGraph::cIShape *>(&sh2)};
                        e.boundHitQueue = {{true, stepUlps(roofT, 32)}, {true, stepUlps(roofT, -32)}};
                        e.roofMgr.roofIdAnswer = 88;
                    } else if (v == 8) {
                        // QI fail on toolbar->GetSceneGraphWindow
                        e.toolbar.winSceneGraphFace248 = &e.comGeom; // FakeUnknown whose QI returns false
                    }
                },
                [&](cTSWinSceneGraph *obj, bool, PickEnv &e) -> std::string {
                    if (v == 8) e.toolbar.winSceneGraphFace248 = &e.comGeom;
                    float pt[3] = {-1, -1, -1};
                    float dist = -1.0f;
                    const int32_t id = CallSlot<int32_t>(static_cast<cITSWinSceneGraph *>(obj), 34, 15, 25,
                                                         v == 1 ? nullptr : pt, v == 7 ? nullptr : &dist);
                    char b[96];
                    std::snprintf(b, sizeof(b), "id=%d|(%.2f,%.2f,%.2f)|%.3f", id, pt[0], pt[1], pt[2], dist);
                    return b;
                });
        }
    }
}
