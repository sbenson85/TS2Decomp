// Differential tests for lane 261213n persist helpers:
//   0x1d0cc0 PersistHasAppOption
//   0x1dab60 InstallSegmentKeyTranslations
//   0x1f5f80 / 0x1f6ba0 / 0x1f6db0 / 0x1f6b00 / 0x1f65d0 / 0x1f61f0 / 0x1f61b0 cTSSceneGraphFileNameToResKeyConverter
#include "difftest.h"
#include "code_patch.h"
#include "game/game.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cGZRESIDtoExtensionMap.h"
#include "gz/cIGZPersistDBSegmentDirectoryFiles.h"
#include "misc/SmallVirtuals.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "sg/cSGResource.h"
#include "ts/cITSAppFW.h"
#include "ts/cTSKeyXlate.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSSceneGraphFileNameToResKeyConverter.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

std::vector<std::string> gLog;

// ---- Fake cITSAppCommon + cIGZApp + cIGZFrameWork for 0x1d0cc0 --------------------------------------------------------------

struct FakeCommon {
    const void *vt;
    uint32_t refs = 1;
    bool answer = false;

    static bool __fastcall QI(FakeCommon *, void *, uint32_t, void **) { return false; }
    static uint32_t __fastcall AddRef(FakeCommon *self) { return ++self->refs; }
    static uint32_t __fastcall Release(FakeCommon *self)
    {
        gLog.push_back("common.Release");
        return --self->refs;
    }
    static bool __fastcall HasOption(FakeCommon *self, void *, uint32_t key)
    {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "common.HasOption(%x)", key);
        gLog.push_back(buf);
        return self->answer;
    }
};

const void *kFakeCommonVt[8] = {
    reinterpret_cast<const void *>(&FakeCommon::QI),
    reinterpret_cast<const void *>(&FakeCommon::AddRef),
    reinterpret_cast<const void *>(&FakeCommon::Release),
    nullptr,
    nullptr,
    nullptr,
    reinterpret_cast<const void *>(&FakeCommon::HasOption),
    nullptr,
};

FakeCommon *gFakeCommonPtr = nullptr;

struct FakeApp {
    const void *vt;
    static bool __fastcall QI(FakeApp *, void *, uint32_t iid, void **out)
    {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "app.QI(%x)", iid);
        gLog.push_back(buf);
        *out = gFakeCommonPtr;
        ++gFakeCommonPtr->refs;
        return true;
    }
};
const void *kFakeAppVt[4] = {reinterpret_cast<const void *>(&FakeApp::QI)};

FakeApp gFakeApp{kFakeAppVt};

struct FakeFramework {
    const void *vt;
    static void *__fastcall Application(FakeFramework *)
    {
        gLog.push_back("fw.Application");
        return &gFakeApp;
    }
};

const void *BuildFakeFrameworkVt()
{
    static const void *vt[40]{};
    vt[37] = reinterpret_cast<const void *>(&FakeFramework::Application);
    return vt;
}

FakeFramework gFakeFw{BuildFakeFrameworkVt()};

cIGZFrameWork *__cdecl FakeGetFramework()
{
    gLog.push_back("GetFramework");
    return reinterpret_cast<cIGZFrameWork *>(&gFakeFw);
}

// ---- Fake segment for 0x1dab60 ----------------------------------------------------------------------------------------------

struct FakeSegmentForXlate {
    const void *vt;
    uint32_t groupCall = 0;
    uint32_t groups[3] = {0x1111u, 0x2222u, 0x3333u};
    std::vector<cTSKeyXlate *> readRules;
    std::vector<cTSKeyXlate *> writeRules;

    static uint32_t __fastcall GetGroup(FakeSegmentForXlate *self)
    {
        const uint32_t g = self->groups[self->groupCall % 3];
        ++self->groupCall;
        char buf[64];
        std::snprintf(buf, sizeof(buf), "seg.GetGroup=%x", g);
        gLog.push_back(buf);
        return g;
    }
    static void __fastcall AddRead(FakeSegmentForXlate *self, void *, cTSKeyXlate *rule)
    {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "seg.AddRead(%x->%x)", rule->mFromGroup, rule->mToGroup);
        gLog.push_back(buf);
        self->readRules.push_back(rule);
    }
    static void __fastcall AddWrite(FakeSegmentForXlate *self, void *, cTSKeyXlate *rule)
    {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "seg.AddWrite(%x->%x)", rule->mFromGroup, rule->mToGroup);
        gLog.push_back(buf);
        self->writeRules.push_back(rule);
    }
};

const void *kFakeSegXlateVt[12] = {
    nullptr, nullptr, nullptr, nullptr,
    reinterpret_cast<const void *>(&FakeSegmentForXlate::GetGroup),
    nullptr, nullptr, nullptr,
    reinterpret_cast<const void *>(&FakeSegmentForXlate::AddRead),
    reinterpret_cast<const void *>(&FakeSegmentForXlate::AddWrite),
};

// ---- Fakes for cTSSceneGraphFileNameToResKeyConverter -----------------------------------------------------------------------

struct FakeExtMap : public cIGZPersistRESIDtoExtensionMap {
    bool typeFound = true;
    uint32_t returnedType = 0x1c0532fau;
    bool extFound = true;
    std::string returnedExt = ".5cr";

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool AddExtension(uint32_t, const cIGZString &) override { return false; }
    bool GetTypeForExtension(const cIGZString &ext, uint32_t *type) override
    {
        gLog.push_back(std::string("extMap.GetType(") + ext.ToChar() + ")");
        if (!typeFound) return false;
        *type = returnedType;
        return true;
    }
    bool GetExtensionForType(const uint32_t &type, cIGZString *ext) override
    {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "extMap.GetExt(%x)", type);
        gLog.push_back(buf);
        if (!extFound) return false;
        ext->FromChar(returnedExt.c_str());
        return true;
    }
    void Clear() override {}
    void CopyFrom(const cIGZPersistRESIDtoExtensionMap &) override {}
    uint32_t GetCount() override { return 0; }
};

struct FakeDirSegment {
    const void *vt;
    cIGZPersistRESIDtoExtensionMap *extMap = nullptr;

    static cIGZPersistRESIDtoExtensionMap *__fastcall GetExtensionMap(FakeDirSegment *self)
    {
        gLog.push_back("dirSeg.GetExtensionMap");
        return self->extMap;
    }
};

const void *BuildFakeDirSegVt()
{
    static const void *vt[16]{};
    vt[12] = reinterpret_cast<const void *>(&FakeDirSegment::GetExtensionMap);
    return vt;
}

struct FakeSGResource {
    const void *vt;
    const char *name = "test_cres";
    uint32_t refs = 1;

    static uint32_t __fastcall Release(FakeSGResource *self)
    {
        gLog.push_back("sgRes.Release");
        return --self->refs;
    }
    static const char *__fastcall GetName(FakeSGResource *self)
    {
        gLog.push_back("sgRes.GetName");
        return self->name;
    }
};

const void *BuildFakeSGResVt()
{
    static const void *vt[20]{};
    vt[2] = reinterpret_cast<const void *>(&FakeSGResource::Release);
    vt[17] = reinterpret_cast<const void *>(&FakeSGResource::GetName);
    return vt;
}

FakeSGResource gFakeSGRes{BuildFakeSGResVt(), "my_mesh_cres", 1};
bool gGetResourceOk = true;

struct FakeResMgr {
    const void *vt;
    uint32_t refs = 1;

    static uint32_t __fastcall Release(FakeResMgr *self)
    {
        gLog.push_back("rm.Release");
        return --self->refs;
    }
    static uint8_t __fastcall GetResource(FakeResMgr *, void *, const cGZPersistResourceKey &key, uint32_t riid,
                                          void **out, uint32_t a4, uint32_t a5)
    {
        char buf[128];
        std::snprintf(buf, sizeof(buf), "rm.GetResource(%x,%x,%x,%x iid=%x %u %u)", key.type, key.group, key.instance,
                      key.resource, riid, a4, a5);
        gLog.push_back(buf);
        if (!gGetResourceOk) return 0;
        *out = &gFakeSGRes;
        ++gFakeSGRes.refs;
        return 1;
    }
};

const void *BuildFakeResMgrVt()
{
    static const void *vt[8]{};
    vt[2] = reinterpret_cast<const void *>(&FakeResMgr::Release);
    vt[3] = reinterpret_cast<const void *>(&FakeResMgr::GetResource);
    return vt;
}

FakeResMgr gFakeResMgr{BuildFakeResMgrVt(), 1};

struct FakeConvFramework {
    const void *vt;
    static bool __fastcall GetSystemService(FakeConvFramework *, void *, uint32_t sid, uint32_t iid, void **out)
    {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "fw.GetService(%x,%x)", sid, iid);
        gLog.push_back(buf);
        *out = &gFakeResMgr;
        ++gFakeResMgr.refs;
        return true;
    }
};

const void *BuildFakeConvFwVt()
{
    static const void *vt[8]{};
    vt[5] = reinterpret_cast<const void *>(&FakeConvFramework::GetSystemService);
    return vt;
}

FakeConvFramework gFakeConvFw{BuildFakeConvFwVt()};

cIGZFrameWork *__cdecl FakeGetConvFramework()
{
    gLog.push_back("GetFramework");
    return reinterpret_cast<cIGZFrameWork *>(&gFakeConvFw);
}

} // namespace

DIFF_TEST(PersistHelpers_HasAppOption, 0x1d0cc0)
{
    using Fn = uint32_t(__cdecl *)(uint32_t);
    auto orig = ctx.Original<Fn>(0x1d0cc0);
    shape::StandIn fw(0x1427b5, &RZFramework, &FakeGetFramework);

    void **cache = GameAddress<void *>(0x10cc040);
    void *savedCache = *cache;

    FakeCommon common{kFakeCommonVt, 1, false};
    gFakeCommonPtr = &common;

    for (int cached = 0; cached < 2; ++cached) {
        for (int ans = 0; ans < 2; ++ans) {
            for (uint32_t key : {0x2bd0234du, 0xcc4368f3u, 0u}) {
                common.answer = ans != 0;
                common.refs = 1;
                *cache = cached ? &common : nullptr;
                gLog.clear();
                const bool a = (orig(key) & 0xffu) != 0;
                const auto la = gLog;
                void *cacheA = *cache;
                uint32_t refsA = common.refs;

                common.refs = 1;
                *cache = cached ? &common : nullptr;
                gLog.clear();
                const bool b = PersistHasAppOption(key);
                ++ctx.cases;
                if (a != b || la != gLog || cacheA != *cache || refsA != common.refs)
                    ctx.Fail("cached=%d ans=%d key=%x: orig %d ours %d", cached, ans, key, a, b);
            }
        }
    }
    *cache = savedCache;
}

DIFF_TEST(PersistHelpers_InstallSegmentKeyTranslations, 0x1dab60)
{
    using Fn = void(__cdecl *)(void *);
    auto orig = ctx.Original<Fn>(0x1dab60);

    for (uint32_t seed = 0; seed < 4; ++seed) {
        FakeSegmentForXlate segA{kFakeSegXlateVt, 0, {0x100u + seed, 0x200u + seed, 0x300u + seed}};
        FakeSegmentForXlate segB{kFakeSegXlateVt, 0, {0x100u + seed, 0x200u + seed, 0x300u + seed}};

        gLog.clear();
        orig(&segA);
        const auto la = gLog;

        gLog.clear();
        InstallSegmentKeyTranslations(reinterpret_cast<cIGZUnknown *>(&segB));
        ++ctx.cases;
        if (la != gLog || segA.readRules.size() != segB.readRules.size() ||
            segA.writeRules.size() != segB.writeRules.size())
            ctx.Fail("seed=%u: logs or rule counts differ (%zu vs %zu)", seed, la.size(), gLog.size());

        // Verify each rule actually translates keys identically through TranslateKey.
        for (size_t i = 0; i < segA.readRules.size(); ++i) {
            cGZPersistResourceKey from{1, 0xffffffffu - static_cast<uint32_t>(i), 3, 4}, toA{}, toB{};
            const bool ra = segA.readRules[i]->TranslateKey(&from, &toA);
            const bool rb = segB.readRules[i]->TranslateKey(&from, &toB);
            if (ra != rb || std::memcmp(&toA, &toB, sizeof(toA)) != 0)
                ctx.Fail("read rule %zu translation differs", i);
            ::operator delete(segA.readRules[i], sizeof(cTSKeyXlate));
            delete segB.readRules[i];
        }
        for (size_t i = 0; i < segA.writeRules.size(); ++i) {
            cGZPersistResourceKey from{1, 0x200u + seed, 3, 4}, toA{}, toB{};
            const bool ra = segA.writeRules[i]->TranslateKey(&from, &toA);
            const bool rb = segB.writeRules[i]->TranslateKey(&from, &toB);
            if (ra != rb || std::memcmp(&toA, &toB, sizeof(toA)) != 0)
                ctx.Fail("write rule %zu translation differs", i);
            ::operator delete(segA.writeRules[i], sizeof(cTSKeyXlate));
            delete segB.writeRules[i];
        }
    }
}

DIFF_TEST(SceneGraphFileNameToResKeyConverter_AllSlots, 0x1f5f80)
{
    using CtorFn = cTSSceneGraphFileNameToResKeyConverter *(__thiscall *)(void *);
    using QiFn = uint32_t(__thiscall *)(void *, uint32_t, void **);
    using KeyFn = uint32_t(__thiscall *)(void *, const cIGZString *, cGZPersistResourceKey *, cIGZUnknown *);
    using NameFn = uint32_t(__thiscall *)(void *, const cGZPersistResourceKey *, cIGZString *, cIGZString *, cIGZUnknown *);
    using DtorFn = void *(__thiscall *)(void *, uint32_t);

    auto origCtor = ctx.Original<CtorFn>(0x1f5f80);
    auto origQi = ctx.Original<QiFn>(0x1f6ba0);
    auto origKeyFromName = ctx.Original<KeyFn>(0x1f65d0);
    auto origNameFromKey = ctx.Original<NameFn>(0x1f61f0);
    auto origDtor = ctx.Original<DtorFn>(0x1f61b0);

    // 1. Construct (0x1f5f80), QueryInterface (0x1f6ba0), AddRef (0x148fb0), Release (0x1f6db0), DeletingDestructor (0x1f61b0)
    alignas(8) unsigned char rawA[sizeof(cTSSceneGraphFileNameToResKeyConverter)];
    auto *a = origCtor(rawA);
    cTSSceneGraphFileNameToResKeyConverter b;
    if (a->mRefCount != 0 || b.mRefCount != 0) ctx.Fail("ctor refCount mismatch");

    for (uint32_t iid : {0u, 1u, cIGZFileNameToResKeyConverter::kIid, 0x12345678u}) {
        void *outA = reinterpret_cast<void *>(0xdeadbeefu);
        void *outB = reinterpret_cast<void *>(0xdeadbeefu);
        const bool ra = (origQi(a, iid, &outA) & 0xffu) != 0;
        const bool rb = b.QueryInterface(iid, &outB);
        ++ctx.cases;
        if (ra != rb || (ra && (outA != a || outB != &b)) || (!ra && (outA != outB)) || a->mRefCount != b.mRefCount)
            ctx.Fail("QI(%x): orig %d/%u ours %d/%u", iid, ra, a->mRefCount, rb, b.mRefCount);
    }

    // Release decrement (refCount 2 -> 1) and deleting Release (1 -> 0) on heap objects.
    auto *heapB = new cTSSceneGraphFileNameToResKeyConverter();
    heapB->AddRef();
    heapB->AddRef();
    if (heapB->Release() != 1u) ctx.Fail("Release 2->1 failed");
    difftest::FreeRecorder rec;
    const uint32_t lastRef = heapB->Release();
    rec.Stop();
    if (lastRef != 0u || !rec.Freed(heapB)) ctx.Fail("Release 1->0 failed to delete converter");

    // DeletingDestructor with flags=0 (no delete) and flags=1 (heap delete).
    origDtor(a, 0);
    {
        auto *delObj = new cTSSceneGraphFileNameToResKeyConverter();
        cTSSceneGraphFileNameToResKeyConverterAdapters::DeletingDestructor(delObj, nullptr, 1);
    }

    // 2. IsResourceFileName (slot 3, shared 0x1f6b00)
    FakeExtMap extMap;
    FakeDirSegment dirSeg{BuildFakeDirSegVt(), nullptr};
    cRZString sampleName("test.5cr");
    for (int hasMap = 0; hasMap < 2; ++hasMap) {
        dirSeg.extMap = hasMap ? &extMap : nullptr;
        const bool rb = b.IsResourceFileName(sampleName.AsInterface(), reinterpret_cast<cIGZUnknown *>(&dirSeg));
        ++ctx.cases;
        if (rb != (hasMap != 0)) ctx.Fail("IsResourceFileName hasMap=%d returned %d", hasMap, rb);
    }

    // 3. KeyFromFileName (slot 4, 0x1f65d0)
    const char *fileNames[] = {"my_mesh_cres.5cr", "0x12345678.5cr", "plain"};
    for (int hasMap = 0; hasMap < 2; ++hasMap) {
        dirSeg.extMap = hasMap ? &extMap : nullptr;
        for (int typeFound = 0; typeFound < 2; ++typeFound) {
            extMap.typeFound = typeFound != 0;
            for (const char *fn : fileNames) {
                cRZString name(fn);
                cGZPersistResourceKey kA{}, kB{};
                gLog.clear();
                const bool ra =
                    (origKeyFromName(a, name.AsInterface(), &kA, reinterpret_cast<cIGZUnknown *>(&dirSeg)) & 0xffu) != 0;
                const auto la = gLog;
                gLog.clear();
                const bool rb = b.KeyFromFileName(name.AsInterface(), &kB, reinterpret_cast<cIGZUnknown *>(&dirSeg));
                ++ctx.cases;
                if (ra != rb || la != gLog || (ra && std::memcmp(&kA, &kB, sizeof(kA)) != 0))
                    ctx.Fail("KeyFromFileName('%s' map=%d tf=%d): orig %d ours %d", fn, hasMap, typeFound, ra, rb);
            }
        }
    }

    // 4. FileNameFromKey (slot 5, 0x1f61f0)
    void **fwGlob = GameAddress<void *>(0x10c9378);
    void *savedFw = *fwGlob;
    *fwGlob = &gFakeConvFw;
    const cGZPersistResourceKey key{0x1c0532fau, 0x1111u, 0x2222u, 0x3333u};
    for (int hasMap = 0; hasMap < 2; ++hasMap) {
        dirSeg.extMap = hasMap ? &extMap : nullptr;
        for (int extFound = 0; extFound < 2; ++extFound) {
            extMap.extFound = extFound != 0;
            for (int resOk = 0; resOk < 2; ++resOk) {
                gGetResourceOk = resOk != 0;
                cRZString outA, extA, outB, extB;
                gFakeResMgr.refs = 1;
                gFakeSGRes.refs = 1;
                gLog.clear();
                const bool ra =
                    (origNameFromKey(a, &key, outA.AsInterface(), extA.AsInterface(),
                                     reinterpret_cast<cIGZUnknown *>(&dirSeg)) &
                     0xffu) != 0;
                const auto la = gLog;
                const uint32_t rmRefsA = gFakeResMgr.refs, sgRefsA = gFakeSGRes.refs;

                gFakeResMgr.refs = 1;
                gFakeSGRes.refs = 1;
                gLog.clear();
                const bool rb = b.FileNameFromKey(&key, outB.AsInterface(), extB.AsInterface(),
                                                  reinterpret_cast<cIGZUnknown *>(&dirSeg));
                ++ctx.cases;
                if (ra != rb || la != gLog || outA.mString != outB.mString || extA.mString != extB.mString ||
                    rmRefsA != gFakeResMgr.refs || sgRefsA != gFakeSGRes.refs)
                    ctx.Fail("FileNameFromKey(map=%d ef=%d res=%d): orig %d ours %d", hasMap, extFound, resOk, ra, rb);
            }
        }
    }
    *fwGlob = savedFw;
}
