// Differential tests of cTSConfigurationChangeManager and its embedded cTSVideoMemoryStats plus cTSConfigTargets
// viewer helpers (lane 261217q; src/ts/cTSConfigurationChangeManager.h, src/ts/cTSConfigTargets.h):
// compares the original image bodies against our standalone-shape C++ class across:
//   - cTSConfigurationChangeManagerRegistry::RegistryFor (0xcd6c00 + 0xcd5630)
//   - Create factory (0xcd62a0), ctor (0xcd5800, base ctor 0xcd5730), cTSVideoMemoryStats ctor (0xcd5740), dtor (0xcd58f0, 0xcd5860),
//     deleting dtor (0xcd59a0)
//   - All 28 vtable slots (0-27): QueryInterface (0xcd6bd0), OnEvent (0xcd6980), GetEventIds (0xcd5a50), Init (0xcd6a10),
//     Shutdown (0xcd7460), GetConfigurationManager (0x46390), StartWatching (0xcd7150), SetViewer (0xcd7420 -> 0xcd73f0
//     -> 0xcd59c0 / 0xcd71c0), GetRenderStrategy (0xcd6310), SetBloomParams (0xcd7330), SetVignetteParams (0xcd73b0),
//     SetFilmGrainParam (0xcd7370), SetLetterboxParam (0xcd7390), UnidentifiedConfigStub (0xcd6630), PrintStatus
//     (0xcd7230 -> 0xcd7200 -> 0xcd6320, 0xcd6080, 0xcd63b0, 0xcd63c0).
//
// Narrowings:
//   - Init/Shutdown run with the framework answering the graphics system (0x85522803/0xa55227bb) and GZCOM answering
//     cTSConfigurationManager (0xa1d8285/0xa1d8284), as the original uses each unchecked.
//   - The helpers with tests of their own (ts_config_targets_effects.cpp: 0xcd6cf0, 0xd0a5f0, 0xd0a820, 0xd0a6c0,
//     0xd0a770; ts_config_video_memory.cpp: 0xcd63e0, 0xcd6640) are one recording stand-in on both sides.
//   - The original image's static registry guard/map bytes (0x1107a50..0x1107a6b) are reset via OrigRegistryScope
//     so the uninitialized image executes its first-use registry init path (0xcd6c00/0xcd5630), and restored on exit.
#include "code_patch.h"
#include "difftest.h"
#include "vt_pairs.h"

#include "game/game.h"
#include "gz/DeviceTargetSize.h"
#include "gz/GraphicServices.h"
#include "gz/cConnectionManager.h"
#include "gz/cDeviceDX.h"
#include "gz/cDeviceEnum.h"
#include "gz/cGZEventReflector.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIPixelFormat.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "sg/DetailObject.h"
#include "sg/cIDisplayList.h"
#include "ts/cTSConfigTargets.h"
#include "ts/cTSConfigurationChangeManager.h"

#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <random>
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

uint32_t FBits(float f)
{
    uint32_t u = 0;
    std::memcpy(&u, &f, 4);
    return u;
}

enum Tag : uint32_t {
    kTagDelete = 0x2001,
    kTagComGetClass = 0x2002,
    kTagCfgInit = 0x2003,
    kTagCfgShutdown = 0x2004,
    kTagCfgRelease = 0x2005,
    kTagGfxConnect = 0x2006,
    kTagGfxDisconnect = 0x2007,
    kTagGfxRelease = 0x2008,
    kTagStratInvalidate = 0x2009,
    kTagStratAddRef = 0x200a,
    kTagStratRelease = 0x200b,
    kTagPrevStratAddRef = 0x200c,
    kTagPrevStratRelease = 0x200d,
    kTagDetailGetStrat = 0x200e,
    kTagDetailSetStrat = 0x200f,
    kTagStartWatching = 0x2010,
    kTagBloom = 0x2011,
    kTagVignette = 0x2012,
    kTagFilmGrain = 0x2013,
    kTagLetterbox = 0x2014,
    kTagMemReadSettings = 0x2015,
    kTagMemFormatOut = 0x2016,
    kTagEnumLimit = 0x2017,
    kTagEnumAdapterMode = 0x2018,
    kTagTargetSize = 0x2019,
    kTagFmtBpp = 0x201a,
    kTagConnHasFrom = 0x201b,
    kTagConnDisconnectAll = 0x201c,
    kTagStopWatching = 0x201d,
};

void *gExpectedSelf = nullptr;
void *gExpectedTargets = nullptr;

struct TestState {
    uint8_t cfgInitRet = 1;
    uint8_t cfgShutdownRet = 1;
    bool comReturnsStrat = true;
    bool detailHasPrevStrat = true;
    bool prevStratSameAsNew = false;
    bool targetHasFormat = true;
    int32_t bpp = 32;
    uint32_t deskW = 1920;
    uint32_t deskH = 1080;
    uint32_t targW = 1280;
    uint32_t targH = 720;
    uint32_t availMem = 0x10000000u;
    uint8_t f2c = 0;
    uint8_t f2e = 0;
    uint8_t f30 = 0;
    uint8_t f31 = 0;
    int32_t f38 = 0;
    int32_t f3c = 1;
    bool connHasFrom = false;
};
TestState gState;

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }
int __cdecl StubAtexit(void(__cdecl *)()) { return 0; }
void __cdecl StubInitThreadHeader(int32_t *guard) { *guard = -1; }
void __cdecl StubInitThreadFooter(int32_t *guard) { *guard = INT_MIN; }

// Fake render strategies (vtable pointer MUST be at offset 0!).
struct FakeStrategy {
    void *const *vt;
    uint32_t id;
    static uint32_t __fastcall AddRef(FakeStrategy *self, void *)
    {
        Log(self->id == 1 ? kTagStratAddRef : kTagPrevStratAddRef);
        return 1;
    }
    static uint32_t __fastcall Release(FakeStrategy *self, void *)
    {
        Log(self->id == 1 ? kTagStratRelease : kTagPrevStratRelease);
        return 0;
    }
    static void __fastcall Invalidate(FakeStrategy *self, void *) { Log(kTagStratInvalidate, self->id); }
    static void *sTable[12];
    explicit FakeStrategy(uint32_t i) : vt(sTable), id(i)
    {
        sTable[1] = reinterpret_cast<void *>(&AddRef);
        sTable[2] = reinterpret_cast<void *>(&Release);
        sTable[8] = reinterpret_cast<void *>(&Invalidate);
    }
};
void *FakeStrategy::sTable[12] = {};
FakeStrategy gNewStrategy{1};
FakeStrategy gPrevStrategy{2};

// Fake display list (detail object): slot 32 SetRenderStrategy, slot 42 GetRenderStrategy.
struct FakeDetailList {
    static void __fastcall SetRenderStrategy(void *, void *, void *strat)
    {
        uint32_t which = strat == &gNewStrategy ? 1u : (strat == &gPrevStrategy ? 2u : (strat == nullptr ? 0u : 3u));
        Log(kTagDetailSetStrat, which);
    }
    static void *__fastcall GetRenderStrategy(void *, void *)
    {
        void *ret = nullptr;
        if (gState.detailHasPrevStrat) ret = gState.prevStratSameAsNew ? &gNewStrategy : &gPrevStrategy;
        Log(kTagDetailGetStrat, ret == &gNewStrategy ? 1u : (ret == &gPrevStrategy ? 2u : 0u));
        return ret;
    }
    void *const *vt;
    static void *sTable[48];
    FakeDetailList() : vt(sTable)
    {
        sTable[32] = reinterpret_cast<void *>(&SetRenderStrategy);
        sTable[42] = reinterpret_cast<void *>(&GetRenderStrategy);
    }
};
void *FakeDetailList::sTable[48] = {};
FakeDetailList gDetailList;

void *__cdecl StubGetDetailObject() { return &gDetailList; }

// Fake configuration manager: Release(2), Init(3), Shutdown(4).
struct FakeConfigManager {
    static uint32_t __fastcall Release(void *, void *)
    {
        Log(kTagCfgRelease);
        return 0;
    }
    static uint8_t __fastcall Init(void *, void *)
    {
        Log(kTagCfgInit, gState.cfgInitRet);
        return gState.cfgInitRet;
    }
    static uint8_t __fastcall Shutdown(void *, void *)
    {
        Log(kTagCfgShutdown, gState.cfgShutdownRet);
        return gState.cfgShutdownRet;
    }
    void *const *vt;
    static void *sTable[8];
    FakeConfigManager() : vt(sTable)
    {
        sTable[2] = reinterpret_cast<void *>(&Release);
        sTable[3] = reinterpret_cast<void *>(&Init);
        sTable[4] = reinterpret_cast<void *>(&Shutdown);
    }
};
void *FakeConfigManager::sTable[8] = {};
FakeConfigManager gConfigManager;

// Fake graphics system: Release(2), Connect(8), Disconnect(9).
struct FakeGraphicSystem {
    static uint32_t __fastcall Release(void *, void *)
    {
        Log(kTagGfxRelease);
        return 0;
    }
    static void __fastcall Connect(void *, void *, uint32_t ev, cIGZUnknown *target, uint32_t targetEv)
    {
        Log(kTagGfxConnect, ev, target == gExpectedSelf ? 1u : 0u, targetEv);
    }
    static void __fastcall Disconnect(void *, void *, uint32_t ev, cIGZUnknown *target, uint32_t targetEv)
    {
        Log(kTagGfxDisconnect, ev, target == gExpectedSelf ? 1u : 0u, targetEv);
    }
    void *const *vt;
    static void *sTable[12];
    FakeGraphicSystem() : vt(sTable)
    {
        sTable[2] = reinterpret_cast<void *>(&Release);
        sTable[8] = reinterpret_cast<void *>(&Connect);
        sTable[9] = reinterpret_cast<void *>(&Disconnect);
    }
};
void *FakeGraphicSystem::sTable[12] = {};
FakeGraphicSystem gGraphicSystem;

// Fake property manager (0x0ac1887e / 0x6bb22f38): Release(2), RemoveAllNotifications(6).
struct FakePropertyManager {
    static uint32_t __fastcall Release(void *, void *) { return 0; }
    static bool __fastcall RemoveAllNotifications(void *, void *, void *target)
    {
        auto *const expected = gExpectedTargets ? static_cast<uint8_t *>(gExpectedTargets) + 8 : nullptr;
        Log(kTagStopWatching, target == expected ? 1u : 0u);
        return true;
    }
    void *const *vt;
    static void *sTable[8];
    FakePropertyManager() : vt(sTable)
    {
        sTable[2] = reinterpret_cast<void *>(&Release);
        sTable[6] = reinterpret_cast<void *>(&RemoveAllNotifications);
    }
};
void *FakePropertyManager::sTable[8] = {};
FakePropertyManager gPropertyManager;

// Fake framework: GetSystemService(5).
struct FakeFramework {
    static bool __fastcall GetSystemService(void *, void *, uint32_t clsid, uint32_t iid, void **out)
    {
        if (clsid == 0x85522803u && iid == 0xa55227bbu) {
            *out = &gGraphicSystem;
            return true;
        }
        if (clsid == 0x0ac1887eu && iid == 0x6bb22f38u) {
            *out = &gPropertyManager;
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

// Fake COM: GetClassObject(3).
struct FakeCOM {
    static bool __fastcall GetClassObject(void *, void *, uint32_t clsid, uint32_t iid, void **out)
    {
        Log(kTagComGetClass, clsid, iid);
        if (clsid == cTSConfigurationManager::kClassId && iid == cTSConfigurationManager::kInterfaceId) {
            *out = &gConfigManager;
            return true;
        }
        if (clsid == 0x0bf07804u && iid == 0x2ca4c07du) {
            *out = gState.comReturnsStrat ? static_cast<void *>(&gNewStrategy) : nullptr;
            return gState.comReturnsStrat;
        }
        *out = nullptr;
        return false;
    }
    void *const *vt;
    static void *sTable[8];
    FakeCOM() : vt(sTable) { sTable[3] = reinterpret_cast<void *>(&GetClassObject); }
};
void *FakeCOM::sTable[8] = {};
FakeCOM gCOM;

void *__cdecl StubGetCOM() { return &gCOM; }

// Fake pixel format, device enum, device for QueryDevice.
struct FakePixelFormat : nGZGraphic4::cIPixelFormat {
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t GetFormatId() const override { return 0x15u; }
    const char *GetName() const override { return "fmt"; }
    uint32_t GetClassId() const override { return 0; }
    int32_t GetBitsPerPixel() const override
    {
        Log(kTagFmtBpp, static_cast<uint32_t>(gState.bpp));
        return gState.bpp;
    }
    uint32_t GetBlockHeight() const override { return 1; }
    uint32_t GetBlockWidth() const override { return 1; }
    uint32_t GetRowBytes(uint32_t w) const override { return w * 4; }
    bool Less(const cIPixelFormat *, bool) const override { return false; }
};
FakePixelFormat gPixelFormat;

struct FakeDeviceEnum {
    static nGZGraphic4::cDisplayMode *__fastcall GetAdapterDisplayMode(void *, void *, nGZGraphic4::cDisplayMode *out)
    {
        Log(kTagEnumAdapterMode, gState.deskW, gState.deskH);
        *out = {gState.deskW, gState.deskH, 1.5f, 60u, &gPixelFormat};
        return out;
    }
    static uint32_t __fastcall GetLimit(void *, void *, uint32_t idx)
    {
        Log(kTagEnumLimit, idx, gState.availMem);
        return gState.availMem;
    }
    void *const *vt;
    static void *sTable[24];
    FakeDeviceEnum() : vt(sTable)
    {
        sTable[6] = reinterpret_cast<void *>(&GetAdapterDisplayMode);
        sTable[21] = reinterpret_cast<void *>(&GetLimit);
    }
};
void *FakeDeviceEnum::sTable[24] = {};
FakeDeviceEnum gDeviceEnum;

struct FakeDevice {
    static void *__fastcall GetEnum(void *, void *) { return &gDeviceEnum; }
    void *const *vt;
    static void *sTable[20];
    FakeDevice() : vt(sTable) { sTable[16] = reinterpret_cast<void *>(&GetEnum); }
};
void *FakeDevice::sTable[20] = {};
FakeDevice gDevice;

void *__cdecl StubGetCurrentDevice() { return &gDevice; }

nGZGraphic4::cDeviceDisplaySize *__cdecl StubGetDeviceTargetSize(nGZGraphic4::cDeviceDisplaySize *out)
{
    Log(kTagTargetSize, gState.targW, gState.targH);
    out->mWidth = gState.targW;
    out->mHeight = gState.targH;
    out->mAspect = 1.333f;
    out->mFormat = gState.targetHasFormat ? &gPixelFormat : nullptr;
    return out;
}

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

// Stand-ins for the helpers tested elsewhere (the header).
void __fastcall StubStartWatching(cTSConfigTargets *t, void *) { Log(kTagStartWatching, t == gExpectedTargets ? 1u : 0u); }
void __fastcall StubStopWatching(cTSConfigTargets *t, void *)
{
    Log(kTagStopWatching, t == gExpectedTargets ? 1u : 0u);
    t->mWatching = 0;
}
void __fastcall StubBloom(cTSConfigTargets *t, void *, float a, float b, float c, float d)
{
    Log(kTagBloom, t == gExpectedTargets ? 1u : 0u, FBits(a), FBits(b));
    Log(FBits(c), FBits(d));
}
void __fastcall StubVignette(cTSConfigTargets *t, void *, float a, float b, float c)
{
    Log(kTagVignette, t == gExpectedTargets ? 1u : 0u, FBits(a), FBits(b));
    Log(FBits(c));
}
void __fastcall StubFilmGrain(cTSConfigTargets *t, void *, float a)
{
    Log(kTagFilmGrain, t == gExpectedTargets ? 1u : 0u, FBits(a));
}
void __fastcall StubLetterbox(cTSConfigTargets *t, void *, float a)
{
    Log(kTagLetterbox, t == gExpectedTargets ? 1u : 0u, FBits(a));
}
void __fastcall StubMemReadSettings(cTSVideoMemoryStats *s, void *)
{
    Log(kTagMemReadSettings, static_cast<uint32_t>(s->mBytesPerPixel), s->mDesktopMode.mWidth, s->mTargetSize.mWidth);
    s->mDynamicRenderStrategy2 = gState.f2c;
    s->mReflections = gState.f2e;
    s->mSnapshots = gState.f30;
    s->mAntialiasing = gState.f31;
    s->mSampleCount = gState.f38;
    s->mBackBufferCount = gState.f3c;
}
void __fastcall StubMemFormatOut(cTSVideoMemoryStats *s, void *, cIGZString *out)
{
    const uint64_t avail = s->mAvailableMemory;
    const uint64_t est = static_cast<uint64_t>(s->mEstimatedUsage);
    Log(kTagMemFormatOut, out ? 1u : 0u, static_cast<uint32_t>(avail), static_cast<uint32_t>(avail >> 32));
    Log(static_cast<uint32_t>(est), static_cast<uint32_t>(est >> 32), static_cast<uint32_t>(s->mBytesPerPixel));
}

template <class R, class... A> R CallSlot(void *obj, unsigned slot, A... args)
{
    using Fn = R(__thiscall *)(void *, A...);
    return reinterpret_cast<Fn>((*static_cast<void *const *const *>(obj))[slot])(obj, args...);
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

void CaptureManagerHeader(Blob &b, const void *obj)
{
    b.push_back(vtpair::ToGame(vtpair::WordAt(obj, 0)));
    b.push_back(vtpair::WordAt(obj, 4));
    const void *cfg = nullptr;
    const void *tgt = nullptr;
    std::memcpy(&cfg, static_cast<const uint8_t *>(obj) + 8, 4);
    std::memcpy(&tgt, static_cast<const uint8_t *>(obj) + 12, 4);
    b.push_back(cfg == &gConfigManager ? 1u : (cfg == nullptr ? 0u : 2u));
    b.push_back(tgt != nullptr ? 1u : 0u);
    if (tgt != nullptr) b.push_back(vtpair::WordAt(tgt, 4)); // mTargets->mRefCount
    // mDesktopMode (+0x14..+0x27)
    for (uint32_t off = 0x14; off < 0x28; off += 4) b.push_back(vtpair::WordAt(obj, off));
}

struct OrigRegistryScope {
    uint8_t saved[0x1c];
    OrigRegistryScope()
    {
        std::memcpy(saved, GameAddress<const void>(0x1107a50), sizeof(saved));
        const int32_t uninit = INT_MAX;
        const uint8_t zero = 0;
        std::memcpy(GameAddress<void>(0x1107a58), &uninit, sizeof(uninit));
        std::memcpy(GameAddress<void>(0x1107a68), &uninit, sizeof(uninit));
        std::memcpy(GameAddress<void>(0x1107a60), &zero, sizeof(zero));
        std::memset(GameAddress<void>(0x1107a50), 0, 8);
        nGZEvent::cAbstractBehaviorType::ResetRegistryForTest();
        cTSConfigurationChangeManagerRegistry::ResetRegistryForTest();
    }
    ~OrigRegistryScope()
    {
        std::memcpy(GameAddress<void>(0x1107a50), saved, sizeof(saved));
        cTSConfigurationChangeManagerRegistry::ResetRegistryForTest();
    }
    OrigRegistryScope(const OrigRegistryScope &) = delete;
    OrigRegistryScope &operator=(const OrigRegistryScope &) = delete;
};

} // namespace

DIFF_TEST(TS_ConfigurationChangeManager_Registry, 0xcd6c00)
{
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
    const nGZEvent::cEventAttribute custom = {0x87654321u, "CustomCfgEv", 3u, 0x11223344u, 2u, 4u};

    auto *origMap0 = ctx.Original<nGZEvent::cEventAttributeMap *(__cdecl *)(uint32_t, const nGZEvent::cEventAttribute *)>(
        0xcd6c00)(0, &defaults);
    Blob origBlob0;
    CaptureRegistry(origBlob0, origMap0);

    auto *origMap1 = ctx.Original<nGZEvent::cEventAttributeMap *(__cdecl *)(uint32_t, const nGZEvent::cEventAttribute *)>(
        0xcd6c00)(custom.mId, &custom);
    Blob origBlob1;
    CaptureRegistry(origBlob1, origMap1);

    nGZEvent::cAbstractBehaviorType::ResetRegistryForTest();
    cTSConfigurationChangeManagerRegistry::ResetRegistryForTest();

    auto *ourMap0 = nTS::behavior_copies::ConfigurationChangeManagerRegistryFor(0, &defaults);
    Blob ourBlob0;
    CaptureRegistry(ourBlob0, ourMap0);

    auto *ourMap1 = cTSConfigurationChangeManagerRegistry::RegistryFor(custom.mId, &custom);
    Blob ourBlob1;
    CaptureRegistry(ourBlob1, ourMap1);

    if (origBlob0 != ourBlob0) {
        ctx.Fail("ConfigurationChangeManagerRegistry default mismatch");
        return;
    }
    if (origBlob1 != ourBlob1) {
        ctx.Fail("ConfigurationChangeManagerRegistry insert mismatch");
        return;
    }
    ctx.cases += 2;
    cTSConfigurationChangeManagerRegistry::ResetRegistryForTest();
}

DIFF_TEST(TS_ConfigurationChangeManager_LifecycleAndSlots, 0xcd62a0)
{
    shape::CodePatch pNew(0x824632, reinterpret_cast<const void *>(&GameNew));
    shape::CodePatch pDel(0x824624, reinterpret_cast<const void *>(&GameDelete));
    shape::CodePatch pAtexit(0x824cbe, reinterpret_cast<const void *>(&StubAtexit));
    shape::CodePatch pInitHdr(0x824d4f, reinterpret_cast<const void *>(&StubInitThreadHeader));
    shape::CodePatch pInitFtr(0x824cfe, reinterpret_cast<const void *>(&StubInitThreadFooter));
    shape::CodePatch pFw(0x14323f, reinterpret_cast<const void *>(&StubGetFramework));
    shape::CodePatch pFwOur(reinterpret_cast<void *>(&RZFramework), reinterpret_cast<const void *>(&StubGetFramework));
    shape::CodePatch pCom(0x1ae18d, reinterpret_cast<const void *>(&StubGetCOM));
    shape::CodePatch pComOur(reinterpret_cast<void *>(&GZCOM), reinterpret_cast<const void *>(&StubGetCOM));
    shape::CodePatch pDetail(0xaead80, reinterpret_cast<const void *>(&StubGetDetailObject));
    shape::CodePatch pDetailOur(reinterpret_cast<void *>(&nGZSceneGraph::GetDetailObject),
                                reinterpret_cast<const void *>(&StubGetDetailObject));
    shape::CodePatch pDev(0x18ae40, reinterpret_cast<const void *>(&StubGetCurrentDevice));
    shape::CodePatch pDevOur(reinterpret_cast<void *>(&nGZGraphic4::GetCurrentDeviceCached),
                             reinterpret_cast<const void *>(&StubGetCurrentDevice));
    shape::CodePatch pTargSz(0x18aea0, reinterpret_cast<const void *>(&StubGetDeviceTargetSize));
    shape::CodePatch pTargSzOur(reinterpret_cast<void *>(&nGZGraphic4::GetDeviceTargetSize),
                                reinterpret_cast<const void *>(&StubGetDeviceTargetSize));
    shape::StandIn pStartWatch(0xcd6cf0, &cTSConfigTargets::StartWatching, &StubStartWatching);
    shape::StandIn pBloom(0xd0a5f0, &cTSConfigTargets::SetBloomParams, &StubBloom);
    shape::StandIn pVig(0xd0a820, &cTSConfigTargets::SetVignetteParams, &StubVignette);
    shape::StandIn pGrain(0xd0a6c0, &cTSConfigTargets::SetFilmGrainParam, &StubFilmGrain);
    shape::StandIn pLetter(0xd0a770, &cTSConfigTargets::SetLetterboxParam, &StubLetterbox);
    shape::StandIn pMemRead(0xcd63e0, &cTSVideoMemoryStats::ReadSettings, &StubMemReadSettings);
    shape::StandIn pMemFmt(0xcd6640, &cTSVideoMemoryStats::FormatStatus, &StubMemFormatOut);
    shape::CodePatch pRegBase(0x1464f0, reinterpret_cast<const void *>(&nGZEvent::cAbstractBehaviorType::RegisterBaseEventsAdapter));
    shape::CodePatch pBaseReg(0x1480d0, reinterpret_cast<const void *>(&nGZEvent::cAbstractBehaviorType::Registry));
    shape::CodePatch pBaseRegFor(0x1485f0, reinterpret_cast<const void *>(&nGZEvent::cAbstractBehaviorType::RegistryFor));
    OrigRegistryScope regScope;
    // Original's cTSConfigTargets runs against FakePropertyManager and FakeStrategy identically to ours.

    auto *const savedCell = ts2_rva_1107a5c;
    ts2_rva_1107a5c = reinterpret_cast<nGZEvent::cIConnectionManager *>(&gConnMgr);
    void **const origCell = GameAddress<void *>(0x1107a5c);
    void *const savedOrigCell = *origCell;
    *origCell = &gConnMgr;

    for (uint32_t seed = 0; seed < 80; ++seed) {
        Blob results[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 srng(seed * 65521u + 37u);
            gLog.clear();
            gState.cfgInitRet = static_cast<uint8_t>(srng() % 2);
            gState.cfgShutdownRet = static_cast<uint8_t>(srng() % 2);
            gState.comReturnsStrat = (srng() % 3) != 0;
            gState.detailHasPrevStrat = (srng() % 2) != 0;
            gState.prevStratSameAsNew = (srng() % 4) == 0;
            gState.targetHasFormat = (srng() % 3) != 0;
            static constexpr int32_t kBpps[] = {16, 24, 32, 64};
            gState.bpp = kBpps[srng() % 4];
            gState.deskW = (srng() % 2) ? 1920u : 1024u;
            gState.deskH = (srng() % 2) ? 1080u : 768u;
            gState.targW = (srng() % 2) ? 1280u : 800u;
            gState.targH = (srng() % 2) ? 720u : 600u;
            gState.availMem = (srng() % 2) ? 0x10000000u : 0x80000000u;
            gState.f2c = static_cast<uint8_t>(srng() % 2);
            gState.f2e = static_cast<uint8_t>(srng() % 2);
            gState.f30 = static_cast<uint8_t>(srng() % 2);
            gState.f31 = static_cast<uint8_t>(srng() % 2);
            gState.f38 = static_cast<int32_t>(srng() % 5);
            gState.f3c = static_cast<int32_t>(srng() % 4);
            gState.connHasFrom = (srng() % 2) != 0;

            void *obj = (side == 0) ? ctx.Original<void *(__cdecl *)()>(0xcd62a0)()
                                    : static_cast<void *>(cTSConfigurationChangeManager::Create());
            gExpectedSelf = obj;
            gExpectedTargets = nullptr;
            CaptureManagerHeader(results[side], obj);

            // Slot 0: QueryInterface (kIid, 1, 0x3b253dc7, 0xfb859324, unknown, null out on non-kIid)
            for (uint32_t riid : {cITSConfigurationChangeManager::kIid, 1u, 0x3b253dc7u, 0xfb859324u, 0xdeadbeefu}) {
                void *out = reinterpret_cast<void *>(0x12345678u);
                bool ok = CallSlot<bool>(obj, 0, riid, &out);
                results[side].push_back(ok ? 1u : 0u);
                results[side].push_back(out == obj ? 1u : (out == reinterpret_cast<void *>(0x12345678u) ? 2u : 3u));
            }
            results[side].push_back(CallSlot<bool>(obj, 0, 1u, static_cast<void **>(nullptr)) ? 1u : 0u);

            // Slot 1: AddRef, Slot 11: IsActive
            results[side].push_back(CallSlot<uint32_t>(obj, 1));
            results[side].push_back(CallSlot<uint32_t>(obj, 11));

            // Slot 15: Init (and optional second Init after SetViewer to exercise replacing mTargets with live refs)
            results[side].push_back(CallSlot<bool>(obj, 15) ? 1u : 0u);
            std::memcpy(&gExpectedTargets, static_cast<const uint8_t *>(obj) + 12, 4);
            if (seed % 4 == 0) {
                auto *const preViewer = reinterpret_cast<nGZSceneGraph::cIViewerRefNode *>(0x10001000u);
                CallSlot<void>(obj, 19, preViewer);
                results[side].push_back(CallSlot<bool>(obj, 15) ? 1u : 0u);
                std::memcpy(&gExpectedTargets, static_cast<const uint8_t *>(obj) + 12, 4);
            }
            CaptureManagerHeader(results[side], obj);

            // Slot 17: GetConfigurationManager
            results[side].push_back(CallSlot<void *>(obj, 17) == &gConfigManager ? 1u : 0u);

            // Slot 18: StartWatching
            CallSlot<void>(obj, 18);

            // Slot 19: SetViewer (non-null, optional second non-null to exercise replacing mSavedRenderStrategy, then null)
            auto *const fakeViewer = reinterpret_cast<nGZSceneGraph::cIViewerRefNode *>(0x10001000u);
            CallSlot<void>(obj, 19, fakeViewer);
            if (seed % 3 == 0) {
                gState.prevStratSameAsNew = !gState.prevStratSameAsNew;
                CallSlot<void>(obj, 19, fakeViewer);
                gState.prevStratSameAsNew = !gState.prevStratSameAsNew;
            }
            // Slot 20: GetRenderStrategy
            void *strat = CallSlot<void *>(obj, 20);
            results[side].push_back(strat == &gNewStrategy ? 1u : (strat == nullptr ? 0u : 2u));

            // Slot 3: OnEvent (ConnectionChanged, CurrentDeviceEvent reason 1/0/2, other)
            CallSlot<void>(obj, 3, nGZEvent::cConnectionChangedEvent::kType, 0u, nullptr, nullptr);
            results[side].push_back(CallSlot<uint32_t>(obj, 11));
            for (int32_t reason : {1, 0, 2}) {
                Log(0x20ffu, static_cast<uint32_t>(reason));
                cTSConfigurationChangeManager::CurrentDeviceEvent ev{nullptr, reason};
                CallSlot<void>(obj, 3, cTSConfigurationChangeManager::kCurrentDeviceEvent, 0u, &ev, nullptr);
            }
            CallSlot<void>(obj, 3, 0x88888888u, 0u, nullptr, nullptr);

            // Slot 19: SetViewer(nullptr) -> RestoreRenderStrategy
            CallSlot<void>(obj, 19, static_cast<nGZSceneGraph::cIViewerRefNode *>(nullptr));
            // Second SetViewer(nullptr) when mScene == nullptr (no-op)
            CallSlot<void>(obj, 19, static_cast<nGZSceneGraph::cIViewerRefNode *>(nullptr));

            // Slots 21-24: post-processing parameter forwarders
            CallSlot<void>(obj, 21, 1.25f, 2.5f, -3.75f, 4.0f);
            CallSlot<void>(obj, 22, 0.5f, 1.5f, 2.25f);
            CallSlot<void>(obj, 23, 0.75f);
            CallSlot<void>(obj, 24, 0.125f);

            // Slot 25: UnidentifiedConfigStub
            results[side].push_back(CallSlot<bool>(obj, 25, 1u, 2u, 3u) ? 1u : 0u);

            // Slot 26: PrintStatus (QueryDevice + 0xcd63e0 + ComputeEstimate + 0xcd6640)
            CallSlot<void>(obj, 26, reinterpret_cast<cIGZString *>(0x20002000u));

            // Slots 12-14: GetEventCount, GetEventIds, GetEventAttribute
            results[side].push_back(CallSlot<uint32_t>(obj, 12));
            {
                nGZEvent::cAttributeIDRange range{};
                using GetIdsFn = nGZEvent::cAttributeIDRange *(__thiscall *)(void *, nGZEvent::cAttributeIDRange *);
                reinterpret_cast<GetIdsFn>((*static_cast<void *const *const *>(obj))[13])(obj, &range);
                while (!range.mCurrent->IsEqual(range.mEnd)) {
                    results[side].push_back(range.mCurrent->Get());
                    range.mCurrent->Next();
                }
                cIGZUnknown *const iterators[3] = {range.mCurrent, range.mBegin, range.mEnd};
                nGZEvent::ReleaseIteratorRange(iterators);
            }
            for (uint32_t evId : {cTSConfigurationChangeManager::kCurrentDeviceEvent, 0x22222222u}) {
                nGZEvent::cEventAttribute attr{};
                using GetAttrFn = nGZEvent::cEventAttribute *(__thiscall *)(void *, nGZEvent::cEventAttribute *, uint32_t);
                reinterpret_cast<GetAttrFn>((*static_cast<void *const *const *>(obj))[14])(obj, &attr, evId);
                results[side].push_back(attr.mId);
                results[side].push_back(attr.mCount);
                results[side].push_back(attr.mTypeId);
                results[side].push_back(attr.mKind);
                results[side].push_back(attr.mDataSize);
            }

            // Slot 16: Shutdown on half the seeds; on the other half let destructor release mTargets + mConfigManager
            if (seed % 2 == 0) {
                results[side].push_back(CallSlot<bool>(obj, 16) ? 1u : 0u);
            }

            // Slot 27: deleting destructor (flag 1)
            CallSlot<void *>(obj, 27, 1u);

            results[side].push_back(static_cast<uint32_t>(gLog.size()));
            results[side].insert(results[side].end(), gLog.begin(), gLog.end());
        }

        if (results[0] != results[1]) {
            size_t diffIdx = 0;
            while (diffIdx < results[0].size() && diffIdx < results[1].size() && results[0][diffIdx] == results[1][diffIdx])
                ++diffIdx;
            char msg[192];
            std::snprintf(msg, sizeof(msg),
                          "TS_ConfigurationChangeManager mismatch on seed %u at idx %zu (orig=%zu:0x%x ours=%zu:0x%x)",
                          seed, diffIdx, results[0].size(), diffIdx < results[0].size() ? results[0][diffIdx] : 0u,
                          results[1].size(), diffIdx < results[1].size() ? results[1][diffIdx] : 0u);
            ctx.Fail(msg);
            ts2_rva_1107a5c = savedCell;
            *origCell = savedOrigCell;
            return;
        }
        ++ctx.cases;
    }

    ts2_rva_1107a5c = savedCell;
    *origCell = savedOrigCell;
    cTSConfigurationChangeManagerRegistry::ResetRegistryForTest();
}
