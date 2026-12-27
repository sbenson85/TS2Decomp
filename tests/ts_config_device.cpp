// Differential tests of cTSConfigDeviceSettings and cTSConfigDevice (lane 261217q; src/ts/cTSConfigDevice.h):
// compares the original image bodies against our standalone-shape C++ classes across:
//   - cTSConfigDeviceSettingsRegistry::RegistryFor (0xb6f910 + 0xb6e5a0)
//   - cTSConfigDeviceSettings ctor (0xb6e6b0, base ctor 0xb6e6a0), dtor (0xb6e720, 0xb6e710), deleting dtor (0xb6e7f0)
//   - cTSConfigDeviceSettings::OnEvent (0xb6ee20) and inherited cAbstractBehaviorTypeST slots (0-14, esp. GetEventIds 0xb6e810)
//   - cTSConfigDevice deleting dtor (0xc3d2d5), ConfigureDevice (0xc3fbf2), ApplyFullscreenMode (0xb6fed0),
//     ApplyWindowedMode (0xb6ff60).
//
// Narrowings:
//   - ConfigureDevice only runs with the framework answering the settings (0xac1887e/0x4bb0d269) and window
//     (0xfb6372ee/0x5b637209) services, and ApplyWindowedMode with the graphics system (0x85522803/0xa55227bb), as the
//     original uses each unchecked.
//   - ReadDisplayMode (0xb6f140), SetDeviceMode (0xb6fb30) and RecordActiveDisplayMode (0xb70030), tested in
//     ts_config_device_modes.cpp, are one recording stand-in on both sides.
//   - The original image's static registry guard/map bytes (0x10fc5f0..0x10fc60b) are reset via OrigRegistryScope
//     so the uninitialized image executes its first-use registry init path (0xb6f910/0xb6e5a0), and restored on exit.
#include "code_patch.h"
#include "difftest.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "game/game.h"
#include "gz/GraphicServices.h"
#include "gz/cCanvasW32.h"
#include "gz/cConnectionManager.h"
#include "gz/cDeviceDX.h"
#include "gz/cDeviceEnum.h"
#include "gz/cGZAny.h"
#include "gz/cGZEventReflector.h"
#include "gz/cGraphicSystemDX.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIPixelFormatsManager.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cTSConfigDevice.h"

#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

using Blob = std::vector<uint32_t>;

Blob gLog;

void Log(uint32_t tag) { gLog.push_back(tag); }
void Log(uint32_t tag, uint32_t a)
{
    gLog.push_back(tag);
    gLog.push_back(a);
}
void Log(uint32_t tag, uint32_t a, uint32_t b)
{
    gLog.push_back(tag);
    gLog.push_back(a);
    gLog.push_back(b);
}
void Log(uint32_t tag, uint32_t a, uint32_t b, uint32_t c)
{
    gLog.push_back(tag);
    gLog.push_back(a);
    gLog.push_back(b);
    gLog.push_back(c);
}

// Tags for recorded events.
enum Tag : uint32_t {
    kTagReadDisplayMode = 0x1001,
    kTagApplyDisplayMode = 0x1002,
    kTagRecordActiveDisplayMode = 0x1003,
    kTagFwGetService = 0x1004,
    kTagSettingsGetProp = 0x1005,
    kTagCanvasPowerFlags = 0x1006,
    kTagCanvasMinSize = 0x1007,
    kTagCanvasSize = 0x1008,
    kTagCanvasPlaceOnMonitor = 0x1009,
    kTagDeviceGetMonitor = 0x100a,
    kTagDeviceGetEnum = 0x100b,
    kTagEnumGetAdapterMode = 0x100c,
    kTagFmtGetARGB = 0x100d,
    kTagFmtGetUnknown = 0x100e,
    kTagGfxGetFormatsMgr = 0x100f,
    kTagGfxDisconnect = 0x1010,
    kTagCfgDetectAndConfig = 0x1011,
    kTagCfgRelease = 0x1012,
    kTagObjRelease = 0x1013,
    kTagDelete = 0x1014,
    kTagConnHasFrom = 0x1015,
    kTagConnDisconnectAll = 0x1016,
};

uint32_t gDeleteCount = 0;
void *gExpectedSelf = nullptr;

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }
int __cdecl StubAtexit(void(__cdecl *)()) { return 0; }
void __cdecl StubInitThreadHeader(int32_t *guard) { *guard = -1; }
void __cdecl StubInitThreadFooter(int32_t *guard) { *guard = INT_MIN; }

// Stand-in state for ReadDisplayMode / ApplyDisplayMode / RecordActiveDisplayMode.
struct StubState {
    uint32_t width = 1280;
    uint32_t height = 720;
    uint32_t refresh = 60;
    bool windowed = false;
    bool applyReturns = true;
    uint8_t clipToActiveMonitor = 0;
    bool fwHasGfx = true;
    bool connHasFrom = false;
};
StubState gState;

void __fastcall StubReadDisplayMode(cTSConfigDeviceSettings *self, void *, cTSConfigurationManager *cfg,
                                    nGZGraphic4::cIDeviceDX *dev, uint32_t arg3, bool *outWindowed)
{
    Log(kTagReadDisplayMode, self == gExpectedSelf ? 1u : 0u, cfg ? 1u : 0u, arg3);
    Log(dev ? 1u : 0u);
    self->mWidth = gState.width;
    self->mHeight = gState.height;
    self->mRefreshRate = gState.refresh;
    *outWindowed = gState.windowed;
}

bool __cdecl StubApplyDisplayMode(nGZGraphic4::cIDeviceDX *dev, const nGZGraphic4::cDisplayMode *mode,
                                  nGZGraphic4::cIPixelFormat *fmt, bool fullscreen)
{
    uint32_t aspectBits = 0;
    std::memcpy(&aspectBits, &mode->mAspect, 4);
    Log(kTagApplyDisplayMode, dev ? 1u : 0u, fullscreen ? 1u : 0u, mode->mWidth);
    Log(mode->mHeight, aspectBits, mode->mRefresh);
    Log(mode->mFormat ? mode->mFormat->GetFormatId() : 0u, fmt ? fmt->GetFormatId() : 0u);
    return gState.applyReturns;
}

void __fastcall StubRecordActiveDisplayMode(cTSConfigDeviceSettings *self, void *, nGZGraphic4::cIDeviceDX *dev)
{
    Log(kTagRecordActiveDisplayMode, self == gExpectedSelf ? 1u : 0u, dev ? 1u : 0u);
}

// Fake pixel formats.
struct FakePixelFormat : nGZGraphic4::cIPixelFormat {
    uint32_t mId;
    explicit FakePixelFormat(uint32_t id) : mId(id) {}
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t GetFormatId() const override { return mId; }
    const char *GetName() const override { return "fake"; }
    uint32_t GetClassId() const override { return 0; }
    int32_t GetBitsPerPixel() const override { return 32; }
    uint32_t GetBlockHeight() const override { return 1; }
    uint32_t GetBlockWidth() const override { return 1; }
    uint32_t GetRowBytes(uint32_t w) const override { return w * 4; }
    bool Less(const cIPixelFormat *, bool) const override { return false; }
};

FakePixelFormat gFmtARGB{0x15u};
FakePixelFormat gFmtUnknown{0x99u};

// Fake pixel formats manager.
struct FakeFormatsManager : nGZGraphic4::cIPixelFormatsManager {
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    void *CreateIterator(void *out, uint32_t) override { return out; }
    nGZGraphic4::cIPixelFormat *GetFormat(uint32_t) override { return &gFmtUnknown; }
    nGZGraphic4::cIPixelFormat *GetUnknownFormat() override
    {
        Log(kTagFmtGetUnknown);
        return &gFmtUnknown;
    }
    nGZGraphic4::cIPixelFormat *GetARGB(uint32_t total, uint32_t a, uint32_t r, uint32_t g, uint32_t b) override
    {
        Log(kTagFmtGetARGB, total, a, (r << 16) | (g << 8) | b);
        return &gFmtARGB;
    }
    nGZGraphic4::cIPixelFormat *GetAlphaLuminance(uint32_t, uint32_t, uint32_t) override { return nullptr; }
    nGZGraphic4::cIPixelFormat *GetABGRFloat(uint32_t, uint32_t, uint32_t, uint32_t) override { return nullptr; }
    nGZGraphic4::cIPixelFormat *GetYUV(const uint8_t *) override { return nullptr; }
    nGZGraphic4::cIPixelFormat *GetDXT(uint32_t) override { return nullptr; }
    nGZGraphic4::cIPixelFormat *GetDepthStencil(uint32_t, uint32_t, uint32_t, uint32_t) override { return nullptr; }
};

FakeFormatsManager gFormatsManager;

void *__cdecl StubGetPixelFormatsManagerCached() { return &gFormatsManager; }

// Fake monitor & device enum & device.
struct FakeMonitor : nGZGraphic4::cICanvasMonitor {
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    const char *GetDeviceName() override { return "MON0"; }
    nGZGraphic4::cCanvasRect *GetWorkRect(nGZGraphic4::cCanvasRect *out) override { return out; }
};
FakeMonitor gMonitor;

struct FakeDeviceEnum : nGZGraphic4::cIDeviceEnum {
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    cIGZUnknown *GetDevice() override { return nullptr; }
    cIGZUnknown *GetDeviceDX() override { return nullptr; }
    void GetDescription(cIGZString *, cIGZString *, cIGZString *, cIGZString *, cIGZString *, cIGZString *) override {}
    nGZGraphic4::cDisplayMode GetAdapterDisplayMode() override
    {
        Log(kTagEnumGetAdapterMode);
        return {1920u, 1080u, 1.777f, 60u, &gFmtARGB};
    }
    nGZGraphic4::cDisplayModeRange GetDisplayModes(nGZGraphic4::cIPixelFormat *) override { return {}; }
    nGZGraphic4::cPixelFormatRange GetDisplayFormats() override { return {}; }
    nGZGraphic4::cPixelFormatRange GetColorFormatsForDisplay(uint32_t, uint32_t) override { return {}; }
    nGZGraphic4::cPixelFormatRange GetColorFormats(uint32_t, nGZGraphic4::cIPixelFormat *, uint32_t) override { return {}; }
    bool IsColorFormatSupportedForDisplay(nGZGraphic4::cIPixelFormat *, uint32_t) override { return false; }
    bool IsColorFormatSupported(nGZGraphic4::cIPixelFormat *, uint32_t, nGZGraphic4::cIPixelFormat *) override { return false; }
    nGZGraphic4::cPixelFormatRange GetDepthFormatsForDisplay(uint32_t, nGZGraphic4::cIPixelFormat *) override { return {}; }
    nGZGraphic4::cPixelFormatRange GetDepthFormats(uint32_t, nGZGraphic4::cIPixelFormat *, nGZGraphic4::cIPixelFormat *) override { return {}; }
    bool IsDepthFormatSupportedForDisplay(nGZGraphic4::cIPixelFormat *, uint32_t, nGZGraphic4::cIPixelFormat *) override { return false; }
    bool IsDepthFormatSupported(nGZGraphic4::cIPixelFormat *, uint32_t, nGZGraphic4::cIPixelFormat *, nGZGraphic4::cIPixelFormat *) override { return false; }
    int32_t GetMultisampleQualitiesForDisplay(uint32_t, nGZGraphic4::cIPixelFormat *) override { return -1; }
    int32_t GetMultisampleQualities(uint32_t, nGZGraphic4::cIPixelFormat *, nGZGraphic4::cIPixelFormat *) override { return -1; }
    bool CanStretchRect(uint32_t, const nGZGraphic4::cSurfaceExtent *, const RECT *, nGZGraphic4::cIPixelFormat *, uint32_t,
                        const nGZGraphic4::cSurfaceExtent *, const RECT *, nGZGraphic4::cIPixelFormat *) override
    {
        return false;
    }
    uint8_t HasProcessingCap(uint32_t) override { return 0; }
    uint32_t GetLimit(uint32_t) override { return 0; }
    cIGZPropertySetString *GetProperties() override { return nullptr; }
    const D3DCAPS9 *GetCaps(bool) override { return nullptr; }
    const D3DCAPS9 *GetCurrentCaps() override { return nullptr; }
    uint8_t HasFeature(uint32_t) override { return 0; }
    uint32_t GetSetting(uint32_t) override { return 0; }
    D3DADAPTER_IDENTIFIER9 GetAdapterIdentifier() override { return {}; }
    uint32_t GetTextureFormatForUsage(uint32_t) override { return 0; }
};
FakeDeviceEnum gDeviceEnum;

// Minimal fake device implementing only the slots ConfigureDevice / ApplyFullscreenMode call (16 and 42).
struct FakeDevice {
    static cIGZUnknown *__fastcall GetEnum(void *, void *)
    {
        Log(kTagDeviceGetEnum);
        return &gDeviceEnum;
    }
    static cIGZUnknown *__fastcall GetMonitor(void *, void *)
    {
        Log(kTagDeviceGetMonitor);
        return &gMonitor;
    }
    void *const *vt;
    static void *sTable[48];
    FakeDevice() : vt(sTable)
    {
        sTable[16] = reinterpret_cast<void *>(&GetEnum);
        sTable[42] = reinterpret_cast<void *>(&GetMonitor);
    }
};
void *FakeDevice::sTable[48] = {};
FakeDevice gDevice;

// Fake canvas implementing SetSize(18), SetMinSize(19), PlaceOnMonitor(20), SetPowerFlags(21), Release(2).
struct FakeCanvas {
    static uint32_t __fastcall Release(void *, void *)
    {
        Log(kTagObjRelease, 0xCAu);
        return 0;
    }
    static void __fastcall SetSize(void *, void *, int32_t w, int32_t h)
    {
        Log(kTagCanvasSize, static_cast<uint32_t>(w), static_cast<uint32_t>(h));
    }
    static void __fastcall SetMinSize(void *, void *, int32_t w, int32_t h)
    {
        Log(kTagCanvasMinSize, static_cast<uint32_t>(w), static_cast<uint32_t>(h));
    }
    static void __fastcall PlaceOnMonitor(void *, void *, nGZGraphic4::cICanvasMonitor *mon)
    {
        Log(kTagCanvasPlaceOnMonitor, mon == &gMonitor ? 1u : 0u);
    }
    static uint32_t __fastcall SetPowerFlags(void *, void *, uint32_t flags)
    {
        Log(kTagCanvasPowerFlags, flags);
        return 0;
    }
    void *const *vt;
    static void *sTable[24];
    FakeCanvas() : vt(sTable)
    {
        sTable[2] = reinterpret_cast<void *>(&Release);
        sTable[18] = reinterpret_cast<void *>(&SetSize);
        sTable[19] = reinterpret_cast<void *>(&SetMinSize);
        sTable[20] = reinterpret_cast<void *>(&PlaceOnMonitor);
        sTable[21] = reinterpret_cast<void *>(&SetPowerFlags);
    }
};
void *FakeCanvas::sTable[24] = {};
FakeCanvas gCanvas;

// Fake settings property set implementing Release(2) and GetPropertyValue(9).
struct FakeSettings {
    static uint32_t __fastcall Release(void *, void *)
    {
        Log(kTagObjRelease, 0x5Eu);
        return 0;
    }
    static bool __fastcall GetPropertyValue(void *, void *, const GZServiceString *key, gz::AnyBoolean *out)
    {
        const char *name = key ? key->c_str() : "";
        uint32_t match = std::strcmp(name, "clipToActiveMonitor") == 0 ? 1u : 0u;
        Log(kTagSettingsGetProp, match, gState.clipToActiveMonitor);
        out->mValue = gState.clipToActiveMonitor;
        return true;
    }
    void *const *vt;
    static void *sTable[12];
    FakeSettings() : vt(sTable)
    {
        sTable[2] = reinterpret_cast<void *>(&Release);
        sTable[9] = reinterpret_cast<void *>(&GetPropertyValue);
    }
};
void *FakeSettings::sTable[12] = {};
FakeSettings gSettings;

// Fake graphics system implementing Release(2), Disconnect(9), GetPixelFormatsManager(16).
struct FakeGraphicSystem {
    static uint32_t __fastcall Release(void *, void *)
    {
        Log(kTagObjRelease, 0x6Fu);
        return 0;
    }
    static void __fastcall Disconnect(void *, void *, uint32_t ev, cIGZUnknown *target, uint32_t targetEv)
    {
        Log(kTagGfxDisconnect, ev, target == gExpectedSelf ? 1u : 0u, targetEv);
    }
    static void *__fastcall GetPixelFormatsManager(void *, void *)
    {
        Log(kTagGfxGetFormatsMgr);
        return &gFormatsManager;
    }
    void *const *vt;
    static void *sTable[20];
    FakeGraphicSystem() : vt(sTable)
    {
        sTable[2] = reinterpret_cast<void *>(&Release);
        sTable[9] = reinterpret_cast<void *>(&Disconnect);
        sTable[16] = reinterpret_cast<void *>(&GetPixelFormatsManager);
    }
};
void *FakeGraphicSystem::sTable[20] = {};
FakeGraphicSystem gGraphicSystem;

// Fake configuration manager implementing Release(2) and DetectAndConfigure(5).
struct FakeConfigManager {
    static uint32_t __fastcall Release(void *, void *)
    {
        Log(kTagCfgRelease);
        return 0;
    }
    static void __fastcall DetectAndConfigure(void *, void *) { Log(kTagCfgDetectAndConfig); }
    void *const *vt;
    static void *sTable[8];
    FakeConfigManager() : vt(sTable)
    {
        sTable[2] = reinterpret_cast<void *>(&Release);
        sTable[5] = reinterpret_cast<void *>(&DetectAndConfigure);
    }
};
void *FakeConfigManager::sTable[8] = {};
FakeConfigManager gConfigManager;

// Fake connection manager.
struct FakeConnMgr : nGZEvent::cIConnectionManager {
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    void Connect(cIGZUnknown *, uint32_t, cIGZUnknown *, uint32_t) override {}
    void Disconnect(cIGZUnknown *, uint32_t, cIGZUnknown *, uint32_t) override {}
    void DisconnectAll(cIGZUnknown *obj) override { Log(kTagConnDisconnectAll, obj == gExpectedSelf ? 1u : 0u); }
    bool HasConnectionsFrom(cIGZUnknown *obj) override
    {
        Log(kTagConnHasFrom, obj == gExpectedSelf ? 1u : 0u, gState.connHasFrom ? 1u : 0u);
        return gState.connHasFrom;
    }
    bool HasConnectionsTo(cIGZUnknown *) override { return false; }
    uint32_t CountFrom(cIGZUnknown *, uint32_t) override { return 0; }
    uint32_t CountTo(cIGZUnknown *, uint32_t) override { return 0; }
    nGZEvent::cConnectionRange ConnectionsFrom(cIGZUnknown *, uint32_t) override { return {}; }
    nGZEvent::cConnectionRange ConnectionsTo(cIGZUnknown *, uint32_t) override { return {}; }
    bool IsConnected(cIGZUnknown *, uint32_t, cIGZUnknown *, uint32_t) override { return false; }
};
FakeConnMgr gConnMgr;

// Fake framework implementing GetSystemService(5).
struct FakeFramework {
    static bool __fastcall GetSystemService(void *, void *, uint32_t clsid, uint32_t iid, void **out)
    {
        Log(kTagFwGetService, clsid, iid);
        if (clsid == 0x85522803u && iid == 0xa55227bbu) {
            *out = gState.fwHasGfx ? static_cast<void *>(&gGraphicSystem) : nullptr;
            return gState.fwHasGfx;
        }
        if (clsid == 0x0ac1887eu && iid == 0x4bb0d269u) {
            *out = &gSettings;
            return true;
        }
        if (clsid == 0xfb6372eeu && iid == 0x5b637209u) {
            *out = &gCanvas;
            return true;
        }
        *out = nullptr;
        return false;
    }
    void *const *vt;
    static void *sTable[8];
    FakeFramework() : vt(sTable) { sTable[5] = reinterpret_cast<void *>(&GetSystemService); }
};
void *FakeFramework::sTable[8] = {};
FakeFramework gFramework;

cIGZFrameWork *__cdecl StubGetFramework() { return reinterpret_cast<cIGZFrameWork *>(&gFramework); }

template <class R, class... A> R CallSlot(void *obj, unsigned slot, A... args)
{
    using Fn = R(__thiscall *)(void *, A...);
    return reinterpret_cast<Fn>((*static_cast<void *const *const *>(obj))[slot])(obj, args...);
}

void CaptureDeviceState(Blob &b, const void *obj)
{
    for (uint32_t off = 0; off < cTSConfigDevice::kSize; off += 4) {
        const uint32_t w = vtpair::WordAt(obj, off);
        b.push_back(off == 0 ? vtpair::ToGame(w) : w);
    }
}

void CaptureRegistry(Blob &b, const nGZEvent::cEventAttributeMap *map)
{
    b.push_back(static_cast<uint32_t>(map->size()));
    for (const auto &[k, v] : *map) {
        b.push_back(k);
        b.push_back(v.mId);
        uint32_t nameHash = 0;
        if (v.mName) {
            for (const char *p = v.mName; *p; ++p) nameHash = nameHash * 33u + static_cast<uint8_t>(*p);
        }
        b.push_back(nameHash);
        b.push_back(v.mCount);
        b.push_back(v.mTypeId);
        b.push_back(v.mKind);
        b.push_back(v.mDataSize);
    }
}

struct OrigRegistryScope {
    uint8_t saved[0x1c];
    OrigRegistryScope()
    {
        std::memcpy(saved, GameAddress<const void>(0x10fc5f0), sizeof(saved));
        const int32_t uninit = INT_MAX;
        const uint8_t zero = 0;
        std::memcpy(GameAddress<void>(0x10fc5f8), &uninit, sizeof(uninit));
        std::memcpy(GameAddress<void>(0x10fc608), &uninit, sizeof(uninit));
        std::memcpy(GameAddress<void>(0x10fc600), &zero, sizeof(zero));
        std::memset(GameAddress<void>(0x10fc5f0), 0, 8);
        nGZEvent::cAbstractBehaviorType::ResetRegistryForTest();
        cTSConfigDeviceSettingsRegistry::ResetRegistryForTest();
    }
    ~OrigRegistryScope()
    {
        std::memcpy(GameAddress<void>(0x10fc5f0), saved, sizeof(saved));
        cTSConfigDeviceSettingsRegistry::ResetRegistryForTest();
    }
    OrigRegistryScope(const OrigRegistryScope &) = delete;
    OrigRegistryScope &operator=(const OrigRegistryScope &) = delete;
};

} // namespace

DIFF_TEST(TS_ConfigDevice_Registry, 0xb6f910)
{
    // Patch CRT new/delete/atexit/init-thread and base registry helpers so original's 0xb6f910/0xb6e5a0 runs cleanly.
    shape::CodePatch pNew(0x824632, reinterpret_cast<const void *>(&GameNew));
    shape::CodePatch pDel(0x824624, reinterpret_cast<const void *>(&GameDelete));
    shape::CodePatch pAtexit(0x824cbe, reinterpret_cast<const void *>(&StubAtexit));
    shape::CodePatch pInitHdr(0x824d4f, reinterpret_cast<const void *>(&StubInitThreadHeader));
    shape::CodePatch pInitFtr(0x824cfe, reinterpret_cast<const void *>(&StubInitThreadFooter));
    shape::CodePatch pRegBase(0x1464f0, reinterpret_cast<const void *>(&nGZEvent::cAbstractBehaviorType::RegisterBaseEventsAdapter));
    shape::CodePatch pBaseReg(0x1480d0, reinterpret_cast<const void *>(&nGZEvent::cAbstractBehaviorType::Registry));
    shape::CodePatch pBaseRegFor(0x1485f0, reinterpret_cast<const void *>(&nGZEvent::cAbstractBehaviorType::RegistryFor));

    OrigRegistryScope regScope;

    const nGZEvent::cEventAttribute defaults = nGZEvent::behavior_mt::DefaultAttribute();
    const nGZEvent::cEventAttribute custom = {0x12345678u, "CustomEv", 2u, 0x99887766u, 3u, 8u};

    auto *origMap0 = ctx.Original<nGZEvent::cEventAttributeMap *(__cdecl *)(uint32_t, const nGZEvent::cEventAttribute *)>(
        0xb6f910)(0, &defaults);
    Blob origBlob0;
    CaptureRegistry(origBlob0, origMap0);

    auto *origMap1 = ctx.Original<nGZEvent::cEventAttributeMap *(__cdecl *)(uint32_t, const nGZEvent::cEventAttribute *)>(
        0xb6f910)(custom.mId, &custom);
    Blob origBlob1;
    CaptureRegistry(origBlob1, origMap1);

    nGZEvent::cAbstractBehaviorType::ResetRegistryForTest();
    cTSConfigDeviceSettingsRegistry::ResetRegistryForTest();

    auto *ourMap0 = nTS::behavior_copies::ConfigDeviceSettingsRegistryFor(0, &defaults);
    Blob ourBlob0;
    CaptureRegistry(ourBlob0, ourMap0);

    auto *ourMap1 = cTSConfigDeviceSettingsRegistry::RegistryFor(custom.mId, &custom);
    Blob ourBlob1;
    CaptureRegistry(ourBlob1, ourMap1);

    if (origBlob0 != ourBlob0) {
        ctx.Fail("ConfigDeviceSettingsRegistry default mismatch");
        return;
    }
    if (origBlob1 != ourBlob1) {
        ctx.Fail("ConfigDeviceSettingsRegistry insert mismatch");
        return;
    }
    ctx.cases += 2;
    cTSConfigDeviceSettingsRegistry::ResetRegistryForTest();
}

DIFF_TEST(TS_ConfigDevice_LifecycleAndSlots, 0xc3fbf2)
{
    svcfx::AllocatorScope allocator;
    shape::CodePatch pNew(0x824632, reinterpret_cast<const void *>(&GameNew));
    shape::CodePatch pDel(0x824624, reinterpret_cast<const void *>(&GameDelete));
    shape::CodePatch pAtexit(0x824cbe, reinterpret_cast<const void *>(&StubAtexit));
    shape::CodePatch pInitHdr(0x824d4f, reinterpret_cast<const void *>(&StubInitThreadHeader));
    shape::CodePatch pInitFtr(0x824cfe, reinterpret_cast<const void *>(&StubInitThreadFooter));
    shape::CodePatch pFw(0x14323f, reinterpret_cast<const void *>(&StubGetFramework));
    shape::CodePatch pFwOur(reinterpret_cast<void *>(&RZFramework), reinterpret_cast<const void *>(&StubGetFramework));
    shape::CodePatch pFmt(0x18acd0, reinterpret_cast<const void *>(&StubGetPixelFormatsManagerCached));
    shape::CodePatch pFmtOur(reinterpret_cast<void *>(&nGZGraphic4::GetPixelFormatsManagerCached),
                             reinterpret_cast<const void *>(&StubGetPixelFormatsManagerCached));
    shape::StandIn pRead(0xb6f140, &cTSConfigDeviceSettings::ReadDisplayMode, &StubReadDisplayMode);
    shape::StandIn pApply(0xb6fb30, &cTSConfigDeviceSettings::SetDeviceMode, &StubApplyDisplayMode);
    shape::StandIn pRecord(0xb70030, &cTSConfigDeviceSettings::RecordActiveDisplayMode, &StubRecordActiveDisplayMode);
    shape::CodePatch pRegBase(0x1464f0, reinterpret_cast<const void *>(&nGZEvent::cAbstractBehaviorType::RegisterBaseEventsAdapter));
    shape::CodePatch pBaseReg(0x1480d0, reinterpret_cast<const void *>(&nGZEvent::cAbstractBehaviorType::Registry));
    shape::CodePatch pBaseRegFor(0x1485f0, reinterpret_cast<const void *>(&nGZEvent::cAbstractBehaviorType::RegistryFor));
    OrigRegistryScope regScope;
    // Route original's behavior GetEventManager (0xb6eb80) to our cell, and set the cell to our fake connection manager.
    auto *const savedCell = ts2_rva_10fc5fc;
    ts2_rva_10fc5fc = reinterpret_cast<nGZEvent::cIConnectionManager *>(&gConnMgr);
    void **const origCell = GameAddress<void *>(0x10fc5fc);
    void *const savedOrigCell = *origCell;
    *origCell = &gConnMgr;

    std::mt19937 rng(0x2612171u);
    for (uint32_t seed = 0; seed < 80; ++seed) {
        Blob results[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 srng(seed * 7919u + 13u);
            gLog.clear();
            gDeleteCount = 0;
            gState.width = (srng() % 2) ? 1920u : 1024u;
            gState.height = (srng() % 2) ? 1080u : 768u;
            gState.refresh = (srng() % 3) * 30u;
            gState.windowed = (srng() % 2) != 0;
            gState.applyReturns = (srng() % 2) != 0;
            gState.clipToActiveMonitor = static_cast<uint8_t>(srng() % 2);
            gState.fwHasGfx = (srng() % 3) != 0;
            gState.connHasFrom = (srng() % 2) != 0;

            void *storage = ::operator new(cTSConfigDevice::kSize);
            std::memset(storage, 0xCC, cTSConfigDevice::kSize);
            gExpectedSelf = storage;
            if (side == 0) {
                ctx.Original<void *(__thiscall *)(void *)>(0xb6e6b0)(storage);
                const void *vt = GameAddress<const void>(cTSConfigDevice::kVTable);
                std::memcpy(storage, &vt, 4);
            } else {
                ::new (storage) cTSConfigDevice();
            }
            CaptureDeviceState(results[side], storage);

            // Slot 0: QueryInterface
            for (uint32_t riid : {1u, 0x3b253dc7u, 0xfb859324u, 0xdeadbeefu}) {
                void *out = reinterpret_cast<void *>(0x12345678u);
                bool ok = CallSlot<bool>(storage, 0, riid, &out);
                results[side].push_back(ok ? 1u : 0u);
                results[side].push_back(out == storage ? 1u : (out == reinterpret_cast<void *>(0x12345678u) ? 2u : 3u));
            }
            results[side].push_back(CallSlot<bool>(storage, 0, 1u, static_cast<void **>(nullptr)) ? 1u : 0u);

            // Slot 1: AddRef, Slot 11: IsActive
            results[side].push_back(CallSlot<uint32_t>(storage, 1));
            results[side].push_back(CallSlot<uint32_t>(storage, 11));

            // Plant mConfigManager on some seeds before OnEvent
            const bool hasCfg = (srng() % 2) != 0;
            if (hasCfg) {
                void *cfg = &gConfigManager;
                std::memcpy(static_cast<uint8_t *>(storage) + 8, &cfg, 4);
            }

            // Slot 3: OnEvent (ConnectionChanged, DevicesChanged, other)
            CallSlot<void>(storage, 3, nGZEvent::cConnectionChangedEvent::kType, 0u, nullptr, nullptr);
            results[side].push_back(CallSlot<uint32_t>(storage, 11));
            CallSlot<void>(storage, 3, cTSConfigDeviceSettings::kDevicesChangedEvent, 0u, nullptr, nullptr);
            CallSlot<void>(storage, 3, 0x99999999u, 0u, nullptr, nullptr);

            // Slots 7, 10: SetAttribute / GetAttribute (no-op)
            CallSlot<void>(storage, 7, 1u, 0u, nullptr);
            CallSlot<void>(storage, 10, nullptr, 1u, 0u);

            // Slot 12: GetEventCount, Slot 13: GetEventIds, Slot 14: GetEventAttribute
            results[side].push_back(CallSlot<uint32_t>(storage, 12));
            {
                nGZEvent::cAttributeIDRange range{};
                using GetIdsFn = nGZEvent::cAttributeIDRange *(__thiscall *)(void *, nGZEvent::cAttributeIDRange *);
                reinterpret_cast<GetIdsFn>((*static_cast<void *const *const *>(storage))[13])(storage, &range);
                while (!range.mCurrent->IsEqual(range.mEnd)) {
                    results[side].push_back(range.mCurrent->Get());
                    range.mCurrent->Next();
                }
                cIGZUnknown *const iterators[3] = {range.mCurrent, range.mBegin, range.mEnd};
                nGZEvent::ReleaseIteratorRange(iterators);
            }
            for (uint32_t evId : {cTSConfigDeviceSettings::kDevicesChangedEvent, 0x11111111u}) {
                nGZEvent::cEventAttribute attr{};
                using GetAttrFn = nGZEvent::cEventAttribute *(__thiscall *)(void *, nGZEvent::cEventAttribute *, uint32_t);
                reinterpret_cast<GetAttrFn>((*static_cast<void *const *const *>(storage))[14])(storage, &attr, evId);
                results[side].push_back(attr.mId);
                results[side].push_back(attr.mCount);
                results[side].push_back(attr.mTypeId);
                results[side].push_back(attr.mKind);
                results[side].push_back(attr.mDataSize);
            }

            // Slot 16: ConfigureDevice (only when windowed == false or fwHasGfx == true, per narrowing)
            if (!gState.windowed || gState.fwHasGfx) {
                const bool cfgOk = CallSlot<bool>(storage, 16, reinterpret_cast<cTSConfigurationManager *>(0x1111u),
                                                  reinterpret_cast<nGZGraphic4::cIDeviceDX *>(&gDevice),
                                                  static_cast<uint32_t>(seed));
                results[side].push_back(cfgOk ? 1u : 0u);
                CaptureDeviceState(results[side], storage);
            }

            // Slot 15: deleting destructor (flag 0 vs flag 1)
            const uint32_t delFlag = seed % 2;
            CallSlot<void *>(storage, 15, delFlag);
            if (delFlag == 0) {
                ::operator delete(storage);
            }
            results[side].push_back(static_cast<uint32_t>(gLog.size()));
            results[side].insert(results[side].end(), gLog.begin(), gLog.end());
        }

        if (results[0] != results[1]) {
            size_t diffIdx = 0;
            while (diffIdx < results[0].size() && diffIdx < results[1].size() && results[0][diffIdx] == results[1][diffIdx])
                ++diffIdx;
            char msg[192];
            std::snprintf(msg, sizeof(msg),
                          "TS_ConfigDevice mismatch on seed %u at idx %zu (orig=%zu:0x%x ours=%zu:0x%x)", seed, diffIdx,
                          results[0].size(), diffIdx < results[0].size() ? results[0][diffIdx] : 0u, results[1].size(),
                          diffIdx < results[1].size() ? results[1][diffIdx] : 0u);
            ctx.Fail(msg);
            ts2_rva_10fc5fc = savedCell;
            *origCell = savedOrigCell;
            return;
        }
        ++ctx.cases;
    }

    ts2_rva_10fc5fc = savedCell;
    *origCell = savedOrigCell;
    cTSConfigDeviceSettingsRegistry::ResetRegistryForTest();
}
