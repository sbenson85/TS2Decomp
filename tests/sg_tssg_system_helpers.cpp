// Differential tests for lane 261213o service/parser/registration/world helpers:
//   0x20de7c GetCachedMaterialManager, 0x20db8e GetSoundRendererService, 0x9c5b7e GetCachedSoundProbe,
//   0xb38ef0 GetCachedCameraControllerManager, 0xb38f10 GetCachedCheatSystem,
//   0xb3a740 cTSConfigMaterialSettings::Shutdown, 0xb3a7c0 cPackedResourceParserSource::Construct,
//   0xb3bbd0 RegisterMaterialSettingsProperties, 0xb39640 RegisterCheatIfTestingEnabled,
//   0x3a18b0 RegisterTSSGCheats, 0x3a5de0 RegisterUserLightCommand, 0x3a65a0 UnregisterUserLightCommand,
//   0x253ec0 RegisterEffectsExpressionFunctions, 0x253f80 RegisterMaterialParserExtensions,
//   0x274a50 DumpAnimTrackRecordsToString, 0x7e2180 worldheights::IsPointOutside,
//   and the 8 weather/neighborhood expression functions (0x247420..0x2478f0); lane 261213r: the
//   cPackedResourceParserSource members 0xb3ab60, 0xb3a8c0, 0xb3a840, 0xb3aa20, 0xb3ab80, 0xb3a800, 0xb3a820.
#include "code_patch.h"
#include "difftest.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "app/AppInit.h"
#include "game/game.h"
#include "gz/PropCommands.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cIGZPropertySet.h"
#include "ifaces/cIBaseParser.h"
#include "ifaces/cITSCheatSystem.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSNeighborhoodInfo.h"
#include "ifaces/cITSWeatherInfo.h"
#include "misc/UtilitiesE.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "sg/cMaterialParser.h"
#include "sg/cTSConfigMaterialSettings.h"
#include "sg/cTSSGSystemHelpers.h"
#include "gz/cFileSource.h"
#include "gz/cGZPersistResourceManager.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSCommonSystem.h"
#include "ts/cTSEffectsManager.h"
#include "world/WorldHeights.h"
#include "world/WorldService.h"
#include "world/cWorldDB.h"
#include "world/cWorldOutsideSupport.h"
#include "world/cWorldRoof.h"

#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#pragma comment(linker, "/alternatename:_ts2_cPackedResourceParserSource_vftable=" \
                        "??_7cPackedResourceParserSource@nTSCommon@@6BcIParserSource@nGZCommandParser@@@")
#pragma comment(linker, "/alternatename:_ts2_cPackedResourceParserSource_refcount_vftable=" \
                        "??_7cPackedResourceParserSource@nTSCommon@@6BcRZRefCount@@@")
extern "C" const void *const ts2_cPackedResourceParserSource_vftable[];
extern "C" const void *const ts2_cPackedResourceParserSource_refcount_vftable[];

namespace {

// cPackedResourceParserSource's two tables (the parser-source face at +0, the reference count at +4).
const vtpair::Entry kPackedSourcePairs[] = {
    {"nTSCommon::cPackedResourceParserSource", 0xe83b1c,
     [] { return static_cast<const void *>(ts2_cPackedResourceParserSource_vftable); }},
    {"nTSCommon::cPackedResourceParserSource (cRZRefCount)", 0xe83b40,
     [] { return static_cast<const void *>(ts2_cPackedResourceParserSource_refcount_vftable); }},
};
REGISTER_VT_PAIRS(kPackedSourcePairs);

std::vector<std::string> gLog;
void Log(const std::string &s) { gLog.push_back(s); }
void Check(difftest::Context &ctx, bool ok, const char *msg)
{
    ++ctx.cases;
    if (!ok) ctx.Fail("%s", msg);
}

struct FakeUnknown {
    void **vptr = vt;
    void *vt[10]{};
    int32_t refs = 0;
    std::string name;
    static uint32_t __fastcall AddRef(FakeUnknown *s, void *) { return static_cast<uint32_t>(++s->refs); }
    static uint32_t __fastcall Release(FakeUnknown *s, void *)
    {
        --s->refs;
        Log(s->name + ":Release");
        return static_cast<uint32_t>(s->refs);
    }
    explicit FakeUnknown(const char *n) : name(n)
    {
        vt[1] = reinterpret_cast<void *>(&AddRef);
        vt[2] = reinterpret_cast<void *>(&Release);
    }
};

struct FakeFramework {
    void **vptr = vt;
    void *vt[8]{};
    FakeUnknown *answer = nullptr;
    FakeUnknown *answer2 = nullptr;
    uint32_t expectedSvc2 = 0;

    static bool __fastcall GetSysSvc(FakeFramework *s, void *, uint32_t svcId, uint32_t iid, void **out)
    {
        Log("GetSysSvc:" + std::to_string(svcId) + ":" + std::to_string(iid));
        FakeUnknown *target = (s->expectedSvc2 != 0 && svcId == s->expectedSvc2) ? s->answer2 : s->answer;
        if (target) {
            ++target->refs;
            *out = target;
            return true;
        }
        *out = nullptr;
        return false;
    }
    FakeFramework() { vt[5] = reinterpret_cast<void *>(&GetSysSvc); }
};

FakeFramework *gFw = nullptr;
void *__cdecl StandFw() { return gFw; }

struct FakeSGSystem {
    void **vptr = vt;
    void *vt[8]{};
    void *matMgr = nullptr;
    static void *__fastcall GetMatMgr(FakeSGSystem *s, void *)
    {
        Log("GetMaterialManager");
        return s->matMgr;
    }
    FakeSGSystem() { vt[5] = reinterpret_cast<void *>(&GetMatMgr); }
};
FakeSGSystem *gSG = nullptr;
void *__cdecl StandSG() { return gSG; }

struct FakeCommonSystem {
    void **vptr = vt;
    void *vt[8]{};
    void *camMgr = nullptr;
    static void *__fastcall GetCamMgr(FakeCommonSystem *s, void *)
    {
        Log("GetCameraControllerManager");
        return s->camMgr;
    }
    FakeCommonSystem() { vt[3] = reinterpret_cast<void *>(&GetCamMgr); }
};
FakeCommonSystem *gCommon = nullptr;
cITSCommonSystem *__cdecl StandCommon() { return reinterpret_cast<cITSCommonSystem *>(gCommon); }

struct FakePropSet {
    void **vptr = vt;
    void *vt[12]{};
    bool hasKey = false;
    uint8_t boolVal = 0;

    static bool __fastcall GetPropVal(FakePropSet *s, void *, const GZServiceString *key, void *out)
    {
        Log(std::string("GetProp:") + key->c_str());
        static_cast<gz::AnyBoolean *>(out)->mValue = s->boolVal;
        return true;
    }
    static bool __fastcall HasProp(FakePropSet *s, void *, const GZServiceString *key)
    {
        Log(std::string("HasProp:") + key->c_str());
        return s->hasKey;
    }
    FakePropSet()
    {
        vt[9] = reinterpret_cast<void *>(&GetPropVal);
        vt[10] = reinterpret_cast<void *>(&HasProp);
    }
};

struct FakePropMgr : FakeUnknown {
    FakePropSet *set = nullptr;
    static FakePropSet *__fastcall GetSet(FakePropMgr *s, void *) { return s->set; }
    static bool __fastcall RemoveAll(FakePropMgr *, void *target)
    {
        Log("RemoveAllNotifications:" + std::string(target ? "nonnull" : "null"));
        return true;
    }
    FakePropMgr() : FakeUnknown("PropMgr")
    {
        vt[3] = reinterpret_cast<void *>(&GetSet);
        vt[6] = reinterpret_cast<void *>(&RemoveAll);
    }
};

struct FakeCheatSystem : FakeUnknown {
    std::vector<std::string> registeredNames;
    static void __fastcall RegisterCheat(FakeCheatSystem *s, void *, void *cheat)
    {
        auto *cmd = static_cast<gzcmd::cICommand *>(cheat);
        const char *name = cmd ? cmd->GetName() : "<null>";
        Log(std::string("RegisterCheat:") + (name ? name : "<null>"));
        if (name) s->registeredNames.emplace_back(name);
    }
    FakeCheatSystem() : FakeUnknown("CheatSys") { vt[4] = reinterpret_cast<void *>(&RegisterCheat); }
};

void __cdecl StandB3bc40(void *settings, void *propSet)
{
    Log("b3bc40:" + std::string(settings ? "settings" : "null") + ":" + (propSet ? "propSet" : "null"));
}

// ---- Fake MaterialParser & EffectsManager parser ----
struct FakeBaseParser {
    void **vptr = vt;
    void *vt[16]{};
    static void __fastcall RegCmd(FakeBaseParser *, void *, void *cmd)
    {
        auto *c = static_cast<gzcmd::cICommand *>(cmd);
        Log(std::string("RegCmd:") + (c ? c->GetName() : "<null>"));
    }
    static bool __fastcall UnregCmd(FakeBaseParser *, void *, const char *name)
    {
        Log(std::string("UnregCmd:") + (name ? name : "<null>"));
        return true;
    }
    static void __fastcall RegFunc(FakeBaseParser *, void *, void *fn)
    {
        auto *f = static_cast<gzexpr::cIExpressionFunction *>(fn);
        Log(std::string("RegFunc:") + (f ? f->GetName() : "<null>"));
    }
    FakeBaseParser()
    {
        vt[4] = reinterpret_cast<void *>(&RegCmd);
        vt[5] = reinterpret_cast<void *>(&UnregCmd);
        vt[7] = reinterpret_cast<void *>(&RegFunc);
    }
};

// Material parser with virtual base cIBaseParser via vbptr at +4, entry 2 -> offset to FakeBaseParser.
struct FakeMaterialParser {
    void **vptr = vt;
    int32_t *vbptr = vbtable;
    void *pad = nullptr;
    FakeBaseParser base;
    void *vt[10]{};
    int32_t vbtable[3] = {0, 0, 8}; // offset from +4 to +12 (base)
};
FakeMaterialParser *gMatParser = nullptr;
nGZSceneGraph::cIMaterialParser *__cdecl StandMatParser()
{
    return reinterpret_cast<nGZSceneGraph::cIMaterialParser *>(gMatParser);
}

struct FakeEffectsManager {
    void **vptr = vt;
    void *vt[36]{};
    FakeBaseParser *parser = nullptr;
    static void *__fastcall GetParser(FakeEffectsManager *s, void *) { return s->parser; }
    FakeEffectsManager() { vt[33] = reinterpret_cast<void *>(&GetParser); }
};
FakeEffectsManager *gEffects = nullptr;
cIGZUnknown *__cdecl StandEffects() { return reinterpret_cast<cIGZUnknown *>(gEffects); }

// ---- Fake WeatherInfo / GameStateController / NeighborhoodInfo ----
struct FakeNhoodInfo {
    void **vptr = vt;
    void *vt[20]{};
    uint32_t kind = 0;
    static uint32_t __fastcall GetKind(FakeNhoodInfo *s, void *) { return s->kind; }
    FakeNhoodInfo() { vt[18] = reinterpret_cast<void *>(&GetKind); }
};

struct FakeGSC {
    void **vptr = vt;
    void *vt[10]{};
    uint32_t modeId = 0;
    FakeNhoodInfo *info = nullptr;
    static uint32_t __fastcall GetMode(FakeGSC *s, void *) { return s->modeId; }
    static FakeNhoodInfo *__fastcall GetInfo(FakeGSC *s, void *) { return s->info; }
    FakeGSC()
    {
        vt[5] = reinterpret_cast<void *>(&GetMode);
        vt[6] = reinterpret_cast<void *>(&GetInfo);
    }
};

struct FakeWeather {
    void **vptr = vt;
    void *vt[40]{};
    int32_t refs = 0;
    uint32_t season = 0, f25 = 0, f27 = 0, precipInt = 0, precipKind = 0, clarity = 0, pond = 0;
    static uint32_t __fastcall AddRef(FakeWeather *s, void *) { return static_cast<uint32_t>(++s->refs); }
    static uint32_t __fastcall Release(FakeWeather *s, void *) { return static_cast<uint32_t>(--s->refs); }
    static uint32_t __fastcall GetSeason(FakeWeather *s, void *) { return s->season; }
    static uint32_t __fastcall GetF25(FakeWeather *s, void *) { return s->f25; }
    static uint32_t __fastcall GetF27(FakeWeather *s, void *) { return s->f27; }
    static uint32_t __fastcall GetPI(FakeWeather *s, void *) { return s->precipInt; }
    static uint32_t __fastcall GetPK(FakeWeather *s, void *) { return s->precipKind; }
    static uint32_t __fastcall GetClarity(FakeWeather *s, void *) { return s->clarity; }
    static uint32_t __fastcall GetPond(FakeWeather *s, void *) { return s->pond; }
    FakeWeather()
    {
        vt[1] = reinterpret_cast<void *>(&AddRef);
        vt[2] = reinterpret_cast<void *>(&Release);
        vt[17] = reinterpret_cast<void *>(&GetSeason);
        vt[25] = reinterpret_cast<void *>(&GetF25);
        vt[27] = reinterpret_cast<void *>(&GetF27);
        vt[29] = reinterpret_cast<void *>(&GetPI);
        vt[31] = reinterpret_cast<void *>(&GetPK);
        vt[35] = reinterpret_cast<void *>(&GetClarity);
        vt[37] = reinterpret_cast<void *>(&GetPond);
    }
};

struct FakeTSGlobals {
    void **vptr = vt;
    void *vt[36]{};
    FakeGSC *gsc = nullptr;
    FakeWeather *weather = nullptr;
    static void *__fastcall GetGSC(FakeTSGlobals *s, void *) { return s->gsc; }
    static void *__fastcall GetWeather(FakeTSGlobals *s, void *) { return s->weather; }
    FakeTSGlobals()
    {
        vt[23] = reinterpret_cast<void *>(&GetGSC);
        vt[33] = reinterpret_cast<void *>(&GetWeather);
    }
};

FakeGSC *gGsc = nullptr;
FakeTSGlobals *gTSGlobals = nullptr;
uint32_t gOptBits = 0;
void *__cdecl StandGSC() { return gGsc; }
cITSGlobals *__cdecl StandTSGlobals() { return reinterpret_cast<cITSGlobals *>(gTSGlobals); }
uint32_t __cdecl StandHasOptBits(uint32_t bits) { return (gOptBits & bits) ? 1u : 0u; }

// ---- Fake WorldDB for IsPointOutside (0x7e2180) ----
struct FakeOutsideSupport {
    void **vptr = vt;
    void *vt[12]{};
    bool outside = false;
    static bool __fastcall IsOutsideAt(FakeOutsideSupport *s, void *, const nTSWorld::WorldPoint *pt)
    {
        Log("OutsideAt:" + std::to_string(static_cast<int>(pt->x * 10.0f)) + ":" +
            std::to_string(static_cast<int>(pt->y * 10.0f)) + ":" + std::to_string(pt->level));
        return s->outside;
    }
    FakeOutsideSupport() { vt[9] = reinterpret_cast<void *>(&IsOutsideAt); }
};

struct FakeRoof {
    void **vptr = vt;
    void *vt[26]{};
    float topHeight = 0.0f;
    static float __fastcall TopRoofHeight(FakeRoof *s, void *, float x, float y, int32_t *outLvl, bool eaves)
    {
        Log("TopRoof:" + std::to_string(static_cast<int>(x * 10.0f)) + ":" +
            std::to_string(static_cast<int>(y * 10.0f)) + ":" + std::to_string(outLvl ? 1 : 0) + ":" +
            std::to_string(eaves ? 1 : 0));
        return s->topHeight;
    }
    FakeRoof() { vt[24] = reinterpret_cast<void *>(&TopRoofHeight); }
};

struct FakeWorldDB {
    void **vptr = vt;
    void *vt[102]{};
    float minX = 0.0f, maxX = 10.0f, minY = 0.0f, maxY = 10.0f;
    int32_t minLvl = 0, maxLvl = 3;
    FakeOutsideSupport *outside = nullptr;
    FakeRoof *roof = nullptr;
    static void *__fastcall GetRoofs(FakeWorldDB *s, void *) { return s->roof; }
    static float __fastcall GetMinX(FakeWorldDB *s, void *) { return s->minX; }
    static float __fastcall GetMinY(FakeWorldDB *s, void *) { return s->minY; }
    static float __fastcall GetMaxX(FakeWorldDB *s, void *) { return s->maxX; }
    static float __fastcall GetMaxY(FakeWorldDB *s, void *) { return s->maxY; }
    static int32_t __fastcall GetMinL(FakeWorldDB *s, void *) { return s->minLvl; }
    static int32_t __fastcall GetMaxL(FakeWorldDB *s, void *) { return s->maxLvl; }
    static void *__fastcall GetOut(FakeWorldDB *s, void *) { return s->outside; }
    FakeWorldDB()
    {
        vt[36] = reinterpret_cast<void *>(&GetRoofs);
        vt[75] = reinterpret_cast<void *>(&GetMinX);
        vt[76] = reinterpret_cast<void *>(&GetMinY);
        vt[77] = reinterpret_cast<void *>(&GetMaxX);
        vt[78] = reinterpret_cast<void *>(&GetMaxY);
        vt[88] = reinterpret_cast<void *>(&GetMinL);
        vt[89] = reinterpret_cast<void *>(&GetMaxL);
        vt[100] = reinterpret_cast<void *>(&GetOut);
    }
};

nTSWorld::WorldPoint gGroundOut{};
bool gHasFloorRet = false;
nTSWorld::WorldPoint *__cdecl StandWithLevel(nTSWorld::WorldPoint *out, const float *)
{
    *out = gGroundOut;
    return out;
}
bool __cdecl StandHasFloor(const nTSWorld::WorldPoint *pt, bool s, bool v, bool p)
{
    Log("HasFloor:" + std::to_string(pt->level) + ":" + std::to_string(s) + ":" + std::to_string(v) + ":" +
        std::to_string(p));
    return gHasFloorRet;
}

} // namespace

DIFF_TEST(sg_tssg_system_helpers_service_getters, 0x20de7c)
{
    svcfx::Globals globals;
    shape::StandIn pFw(0x14323f, &RZFramework, &StandFw);
    shape::StandIn pSG(0x20df26, &GetCachedSceneGraphSystem, &StandSG);
    shape::StandIn pCommon(0xb38f60, &GetCachedCommonSystem, &StandCommon);

    auto origMat = ctx.Original<void *(__cdecl *)()>(0x20de7c);
    auto origSndSvc = ctx.Original<ScopedRef *(__thiscall *)(ScopedRef *)>(0x20db8e);
    auto origSndProbe = ctx.Original<void *(__cdecl *)()>(0x9c5b7e);
    auto origCam = ctx.Original<void *(__cdecl *)()>(0xb38ef0);
    auto origCheat = ctx.Original<void *(__cdecl *)()>(0xb38f10);

    int dummyA = 1, dummyB = 2;

    // 1. GetCachedMaterialManager (0x20de7c)
    for (int cached = 0; cached < 2; ++cached) {
        void *res[2]{};
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            FakeSGSystem sg;
            sg.matMgr = &dummyA;
            gSG = &sg;
            globals.Set(0x10cc2cc, cached ? &dummyB : nullptr);
            res[side] = side == 0 ? origMat() : GetCachedMaterialManager();
            logs[side] = gLog;
        }
        Check(ctx, res[0] == res[1] && logs[0] == logs[1], "GetCachedMaterialManager mismatch");
    }

    // 2. GetSoundRendererService (0x20db8e) & GetCachedSoundProbe (0x9c5b7e)
    for (int mode = 0; mode < 3; ++mode) {
        void *res[2]{};
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            FakeUnknown snd("Snd");
            FakeFramework fw;
            fw.answer = (mode == 2) ? &snd : nullptr;
            gFw = (mode == 0) ? nullptr : &fw;
            ScopedRef holder{&dummyA};
            ScopedRef *ret = side == 0 ? origSndSvc(&holder) : GetSoundRendererService(&holder);
            Check(ctx, ret == &holder, "GetSoundRendererService returns holder");
            res[side] = holder.mObject;
            if (holder.mObject) holder.ReleaseObject();
            Check(ctx, snd.refs == 0, "GetSoundRendererService ref leak");
            logs[side] = gLog;
        }
        Check(ctx, res[0] == res[1] && logs[0] == logs[1], "GetSoundRendererService mismatch");
    }
    for (int mode = 0; mode < 3; ++mode) {
        void *res[2]{};
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            FakeUnknown snd("Snd");
            FakeFramework fw;
            fw.answer = &snd;
            gFw = (mode == 1) ? nullptr : &fw;
            globals.Set(0x10f51b4, (mode == 0) ? &dummyB : nullptr);
            res[side] = side == 0 ? origSndProbe() : GetCachedSoundProbe();
            Check(ctx, snd.refs == 0, "GetCachedSoundProbe ref leak");
            logs[side] = gLog;
        }
        Check(ctx, res[0] == res[1] && logs[0] == logs[1], "GetCachedSoundProbe mismatch");
    }

    // 3. GetCachedCameraControllerManager (0xb38ef0)
    for (int cached = 0; cached < 2; ++cached) {
        void *res[2]{};
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            FakeCommonSystem cs;
            cs.camMgr = &dummyA;
            gCommon = &cs;
            globals.Set(0x10faf88, cached ? &dummyB : nullptr);
            res[side] = side == 0 ? origCam() : GetCachedCameraControllerManager();
            logs[side] = gLog;
        }
        Check(ctx, res[0] == res[1] && logs[0] == logs[1], "GetCachedCameraControllerManager mismatch");
    }

    // 4. GetCachedCheatSystem (0xb38f10)
    for (int mode = 0; mode < 3; ++mode) {
        void *res[2]{};
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            FakeUnknown ch("Ch");
            FakeFramework fw;
            fw.answer = &ch;
            gFw = (mode == 1) ? nullptr : &fw;
            globals.Set(0x10faf68, (mode == 0) ? &dummyB : nullptr);
            res[side] = side == 0 ? origCheat() : GetCachedCheatSystem();
            Check(ctx, ch.refs == 0, "GetCachedCheatSystem ref leak");
            logs[side] = gLog;
        }
        Check(ctx, res[0] == res[1] && logs[0] == logs[1], "GetCachedCheatSystem mismatch");
    }
}

DIFF_TEST(sg_tssg_system_helpers_material_and_cheats, 0xb3a740)
{
    svcfx::AllocatorScope alloc;
    shape::StandIn pFw(0x14323f, &RZFramework, &StandFw);
    shape::StandIn pB3bc40(0xb3bc40, &nGZCommandParser::RegisterPropCommands, &StandB3bc40);
    shape::StandIn pMat(0xae8980, &GetMaterialParserCached, &StandMatParser);
    shape::StandIn pFx(0xb39000, &GetCachedEffectsManager, &StandEffects);

    auto origShut = ctx.Original<bool(__thiscall *)(cTSConfigMaterialSettings *)>(0xb3a740);
    auto origPacked = ctx.Original<nTSCommon::cPackedResourceParserSource *(__thiscall *)(void *, uint32_t)>(0xb3a7c0);
    auto origRegProps = ctx.Original<void(__cdecl *)(void *)>(0xb3bbd0);
    auto origRegTestCheat = ctx.Original<void(__cdecl *)(void *)>(0xb39640);
    auto origRegCheats = ctx.Original<void(__cdecl *)()>(0x3a18b0);
    auto origRegUL = ctx.Original<void(__cdecl *)()>(0x3a5de0);
    auto origUnregUL = ctx.Original<void(__cdecl *)()>(0x3a65a0);
    auto origRegFx = ctx.Original<void(__cdecl *)()>(0x253ec0);
    auto origRegMat = ctx.Original<void(__cdecl *)()>(0x253f80);
    auto origDump = ctx.Original<void(__cdecl *)(cIGZString *)>(0x274a50);

    // 1. cTSConfigMaterialSettings::Shutdown (0xb3a740) — non-null and null `this`.
    for (int isNull = 0; isNull < 2; ++isNull) {
        bool rets[2]{};
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            FakePropMgr pm;
            FakeFramework fw;
            fw.answer = &pm;
            gFw = &fw;
            cTSConfigMaterialSettings obj;
            cTSConfigMaterialSettings *ptr = isNull ? nullptr : &obj;
            rets[side] = side == 0 ? origShut(ptr) : ptr->Shutdown();
            Check(ctx, pm.refs == 0, "Shutdown ref leak");
            logs[side] = gLog;
        }
        Check(ctx, rets[0] == rets[1] && logs[0] == logs[1], "cTSConfigMaterialSettings::Shutdown mismatch");
    }

    // 2. cPackedResourceParserSource::Construct (0xb3a7c0)
    {
        alignas(8) uint8_t memO[0x10]{}, memN[0x10]{};
        auto *o = origPacked(memO, 0xcd7fe87au);
        auto *n = ::new (memN) nTSCommon::cPackedResourceParserSource(0xcd7fe87au);
        Check(ctx, o->mResourceType == n->mResourceType && n->mResourceType == 0xcd7fe87au, "PackedSrc type mismatch");
        // Both tables, the face at +0 and the reference count at +4, are the class's (ours mapped to the image's).
        const auto word = [](const uint8_t *mem, size_t at) {
            uint32_t w = 0;
            std::memcpy(&w, mem + at, sizeof(w));
            return w;
        };
        Check(ctx, vtpair::Same(word(memO, 0), word(memN, 0)), "PackedSrc table");
        Check(ctx, vtpair::Same(word(memO, 4), word(memN, 4)), "PackedSrc refcount table");
        Check(ctx, n->CanonicalPath("x", nullptr) == false, "CanonicalPath false");
        void *out = nullptr;
        Check(ctx, n->QueryInterface(nTSCommon::cPackedResourceParserSource::kInterfaceId, &out) && out == n, "QI ok");
        out = nullptr;
        const bool unknownOk = n->QueryInterface(1, &out);
        Check(ctx, unknownOk && out == n, "QI cIGZUnknown");
        if (unknownOk) n->Release(); // the reference QueryInterface added
        Check(ctx, !n->QueryInterface(0x1234, &out), "QI unknown");
        Check(ctx, !n->QueryInterface(1, nullptr), "QI null out");
        Check(ctx, n->AddRef() == 2 && n->Release() == 1, "AddRef/Release");
        n->mRefCount = 0;
    }

    // 3. RegisterMaterialSettingsProperties (0xb3bbd0)
    for (int mode = 0; mode < 2; ++mode) {
        std::vector<std::string> logs[2];
        int dummy = 0;
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            FakeUnknown ps("PS");
            FakeFramework fw;
            fw.answer = mode ? &ps : nullptr;
            gFw = mode ? &fw : nullptr;
            if (side == 0) origRegProps(&dummy);
            else nTSSG::RegisterMaterialSettingsProperties(&dummy);
            Check(ctx, ps.refs == 0, "RegProps ref leak");
            logs[side] = gLog;
        }
        Check(ctx, logs[0] == logs[1], "RegisterMaterialSettingsProperties mismatch");
    }

    // 4. RegisterCheatIfTestingEnabled (0xb39640) & RegisterTSSGCheats (0x3a18b0)
    for (int cfg = 0; cfg < 5; ++cfg) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            FakePropSet ps;
            ps.hasKey = (cfg >= 2);
            ps.boolVal = (cfg >= 3) ? 1 : 0;
            FakePropMgr pm;
            pm.set = &ps;
            FakeCheatSystem cs;
            FakeFramework fw;
            fw.answer = (cfg >= 1) ? static_cast<FakeUnknown *>(&pm) : nullptr;
            fw.expectedSvc2 = 0x2a4915eau;
            fw.answer2 = (cfg == 4) ? static_cast<FakeUnknown *>(&cs) : nullptr;
            gFw = (cfg == 0) ? nullptr : &fw;
            nTSSG::cSlowMotionCheat testCheat;
            if (side == 0) origRegTestCheat(&testCheat);
            else nTSSG::RegisterCheatIfTestingEnabled(&testCheat);
            Check(ctx, pm.refs == 0 && cs.refs == 0, "RegTestCheat ref leak");
            logs[side] = gLog;
        }
        Check(ctx, logs[0] == logs[1], "RegisterCheatIfTestingEnabled mismatch");
    }
    for (int testing = 0; testing < 2; ++testing) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            FakePropSet ps;
            ps.hasKey = true;
            ps.boolVal = static_cast<uint8_t>(testing);
            FakePropMgr pm;
            pm.set = &ps;
            FakeCheatSystem cs;
            FakeFramework fw;
            fw.answer = &pm;
            fw.expectedSvc2 = 0x2a4915eau;
            fw.answer2 = &cs;
            gFw = &fw;
            if (side == 0) origRegCheats();
            else nTSSG::RegisterTSSGCheats();
            Check(ctx, pm.refs == 0 && cs.refs == 0, "RegisterTSSGCheats ref leak");
            logs[side] = gLog;
        }
        Check(ctx, logs[0] == logs[1], "RegisterTSSGCheats mismatch");
    }

    // 5. RegisterUserLightCommand (0x3a5de0), UnregisterUserLightCommand (0x3a65a0),
    //    RegisterEffectsExpressionFunctions (0x253ec0), RegisterMaterialParserExtensions (0x253f80).
    for (int which = 0; which < 4; ++which) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            FakeMaterialParser mp;
            FakeBaseParser fxParser;
            FakeEffectsManager fx;
            fx.parser = &fxParser;
            gMatParser = &mp;
            gEffects = &fx;
            if (which == 0) { if (side == 0) origRegUL(); else nTSSG::RegisterUserLightCommand(); }
            else if (which == 1) { if (side == 0) origUnregUL(); else nTSSG::UnregisterUserLightCommand(); }
            else if (which == 2) { if (side == 0) origRegFx(); else nTSSG::RegisterEffectsExpressionFunctions(); }
            else { if (side == 0) origRegMat(); else nTSSG::RegisterMaterialParserExtensions(); }
            logs[side] = gLog;
        }
        Check(ctx, logs[0] == logs[1], "Parser registration mismatch");
    }

    // 6. DumpAnimTrackRecordsToString (0x274a50)
    {
        cRZString outO("nonempty"), outN("nonempty");
        origDump(outO.AsInterface());
        nTSSG::DumpAnimTrackRecordsToString(outN.AsInterface());
        Check(ctx, outO.mString == outN.mString && outN.mString.empty(), "DumpAnimTrackRecordsToString mismatch");
    }
}

DIFF_TEST(sg_tssg_system_helpers_expr_functions, 0x247880)
{
    shape::StandIn pGsc(0x20dde0, &GetGameStateController, &StandGSC);
    shape::StandIn pGlob(0x20ddfb, &TSGlobals, &StandTSGlobals);
    shape::StandIn pOpt(0xb39490, &appinit::HasOptionBits, &StandHasOptBits);

    using EvalFn = gzexpr::Value *(__thiscall *)(void *, gzexpr::Value *, const char **, void *);
    auto checkEval = [&](uint32_t rva, gzexpr::cFunctionT &fn, const char *label) {
        auto orig = ctx.Original<EvalFn>(rva);
        gzexpr::Value vo{}, vn{};
        const char *cur = "";
        orig(&fn, &vo, &cur, nullptr);
        vn = fn.Evaluate(&cur, nullptr);
        Check(ctx, vo.type == vn.type && std::memcmp(vo.v, vn.v, sizeof(vo.v)) == 0, label);
    };

    FakeNhoodInfo info;
    FakeGSC gsc;
    FakeWeather weather;
    FakeTSGlobals gl;
    gl.gsc = &gsc;
    gGsc = &gsc;
    gTSGlobals = &gl;

    nTSSG::cNeighborhoodTypeFunction fNhoodType;
    nTSSG::cIsInNeighborhoodFunction fIsInNhood;
    nTSSG::cHasSnowFunction fSnow;
    nTSSG::cSeasonEnumFunction fSeason;
    nTSSG::cHasHailFunction fHail;
    nTSSG::cHasRainFunction fRain;
    nTSSG::cFrozenPondFunction fPond;
    nTSSG::cIsCloudyFunction fCloudy;

    for (uint32_t mode : {0u, 0xabea28c7u}) {
        gsc.modeId = mode;
        checkEval(0x247820, fIsInNhood, "cIsInNeighborhoodFunction");
    }
    for (int hasInfo = 0; hasInfo < 2; ++hasInfo) {
        gsc.info = hasInfo ? &info : nullptr;
        info.kind = 3;
        checkEval(0x247880, fNhoodType, "cNeighborhoodTypeFunction");
    }
    gsc.info = &info;
    for (int hasW = 0; hasW < 2; ++hasW) {
        gl.weather = hasW ? &weather : nullptr;
        for (uint32_t opt : {0u, 0x80u}) {
            gOptBits = opt;
            for (uint32_t k : {0u, 1u, 2u, 3u, 5u, 6u}) {
                info.kind = k;
                weather.season = k % 4;
                weather.precipKind = k % 4;
                weather.precipInt = 2 + k;
                weather.f25 = k % 3;
                weather.f27 = 3 + k;
                weather.pond = k % 2;
                weather.clarity = k % 2;
                checkEval(0x247680, fSnow, "cHasSnowFunction");
                checkEval(0x2478f0, fSeason, "cSeasonEnumFunction");
                checkEval(0x2474e0, fHail, "cHasHailFunction");
                checkEval(0x2475b0, fRain, "cHasRainFunction");
                checkEval(0x247420, fPond, "cFrozenPondFunction");
                checkEval(0x247750, fCloudy, "cIsCloudyFunction");
                Check(ctx, weather.refs == 0, "weather ref leak");
            }
        }
    }
}

DIFF_TEST(sg_tssg_system_helpers_is_point_outside, 0x7e2180)
{
    svcfx::Globals globals;
    shape::StandIn pWL(0x7ddd90, &worldheights::WithLevelOfGround, &StandWithLevel);
    shape::StandIn pHF(0x7e06e0, &worldheights::HasFloorOrStructureAt, &StandHasFloor);

    auto orig = ctx.Original<bool(__cdecl *)(const float *)>(0x7e2180);

    struct Case {
        float gx, gy;
        int32_t glvl;
        float pz;
        bool outsideAt;
        bool hasFloor;
        float topRoof;
    };
    const Case cases[] = {
        {-5.0f, -5.0f, -2, 1.0f, true, false, 5.0f},   // clamp minX, minY, minLevel; outsideAt=true
        {50.0f, 50.0f, 10, 1.0f, false, false, 5.0f},  // clamp maxX-1, maxY-1, maxLevel; level>0, z<=roof
        {4.0f, 5.0f, 2, 8.0f, false, false, 5.0f},     // level>0, no floor, z>roof -> true
        {4.0f, 5.0f, 2, 5.0f, false, false, 5.0f},     // level>0, no floor, z==roof -> false
        {4.0f, 5.0f, 2, 8.0f, false, true, 5.0f},      // level>0, hasFloor=true -> false
        {4.0f, 5.0f, 0, 8.0f, false, false, 5.0f},     // level==0 -> false (skips floor/roof)
    };

    for (const Case &c : cases) {
        bool rets[2]{};
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            FakeOutsideSupport out;
            out.outside = c.outsideAt;
            FakeRoof roof;
            roof.topHeight = c.topRoof;
            FakeWorldDB db;
            db.minX = 1.0f; db.maxX = 12.0f;
            db.minY = 2.0f; db.maxY = 14.0f;
            db.minLvl = 0; db.maxLvl = 4;
            db.outside = &out;
            db.roof = &roof;
            globals.Set(0x10cc45c, &db);
            gGroundOut = {c.gx, c.gy, c.glvl};
            gHasFloorRet = c.hasFloor;
            const float pos[3] = {c.gx, c.gy, c.pz};
            rets[side] = side == 0 ? orig(pos) : worldheights::IsPointOutside(pos);
            logs[side] = gLog;
        }
        Check(ctx, rets[0] == rets[1] && logs[0] == logs[1], "IsPointOutside mismatch");
    }
}

namespace {

// ---- cPackedResourceParserSource: the persist resource manager and record it asks (counted, logged) ----

std::string KeyText(const cGZPersistResourceKey &k)
{
    char b[64];
    std::snprintf(b, sizeof(b), "%08x:%08x:%08x:%08x", k.type, k.group, k.instance, k.resource);
    return b;
}

// cIGZPersistDBRecord: 1 AddRef, 2 Release, 6 Close, 8 ReadBytes, 10 GetSize. `size` bytes 'a'.. are read; `readAnswer`
// is the count ReadBytes answers (its low byte is the source's result).
struct FakePackedRecord {
    void **vptr = vt;
    void *vt[16]{};
    int32_t refs = 1;
    uint32_t size = 0, readAnswer = 0;
    static uint32_t __fastcall AddRef(FakePackedRecord *s, void *) { return static_cast<uint32_t>(++s->refs); }
    static uint32_t __fastcall Release(FakePackedRecord *s, void *)
    {
        Log("Rec:Release");
        return static_cast<uint32_t>(--s->refs);
    }
    static bool __fastcall Close(FakePackedRecord *, void *)
    {
        Log("Rec:Close");
        return true;
    }
    static uint32_t __fastcall ReadBytes(FakePackedRecord *s, void *, void *buffer, uint32_t n)
    {
        Log("Rec:ReadBytes:" + std::to_string(n));
        for (uint32_t i = 0; i < n && i < s->size; ++i)
            static_cast<char *>(buffer)[i] = static_cast<char>('a' + i % 26);
        return s->readAnswer;
    }
    static uint32_t __fastcall GetSize(FakePackedRecord *s, void *)
    {
        Log("Rec:GetSize");
        return s->size;
    }
    FakePackedRecord()
    {
        vt[1] = reinterpret_cast<void *>(&AddRef);
        vt[2] = reinterpret_cast<void *>(&Release);
        vt[6] = reinterpret_cast<void *>(&Close);
        vt[8] = reinterpret_cast<void *>(&ReadBytes);
        vt[10] = reinterpret_cast<void *>(&GetSize);
    }
};

// cIGZPersistResourceManager (handed out by the framework fake, so it starts as a FakeUnknown): 15 TestForKey,
// 39 OpenRecord (the record handed out with a reference, or none).
struct FakeResourceManager : FakeUnknown {
    uint8_t found = 0, opens = 0;
    FakePackedRecord *record = nullptr;
    static uint8_t __fastcall TestForKey(FakeResourceManager *s, void *, const cGZPersistResourceKey &key)
    {
        Log("RM:TestForKey:" + KeyText(key));
        return s->found;
    }
    static uint8_t __fastcall OpenRecord(FakeResourceManager *s, void *, const cGZPersistResourceKey &key,
                                         FakePackedRecord **out, uint32_t write)
    {
        Log("RM:OpenRecord:" + KeyText(key) + ":" + std::to_string(write));
        if (s->record) ++s->record->refs;
        *out = s->record;
        return s->opens;
    }
    FakeResourceManager() : FakeUnknown("RM")
    {
        vptr = table;
        table[1] = reinterpret_cast<void *>(&FakeUnknown::AddRef);
        table[2] = reinterpret_cast<void *>(&FakeUnknown::Release);
        table[15] = reinterpret_cast<void *>(&TestForKey);
        table[39] = reinterpret_cast<void *>(&OpenRecord);
    }
    void *table[48]{};
};

// Packed paths: the prefix (or not, for AcceptsPath), names with and without extensions (one dot, several, a dot only),
// numbers, "#num!" and "##num!" forms, the empty name.
const char *const kPackedPaths[] = {
    "packed:/", "packed:/abc", "packed:/abc.txt", "packed:/a.b.c", "packed:/.", "packed:/name.", "packed:/0x1234abcd",
    "packed:/0x1234abcd.mat", "packed:/#7!local", "packed:/##0x55!other.ext", "packed:/Mixed Case Name.Ext",
    "packed:/dir/file.txt", "packed:/12345",
};

} // namespace

// The source's members on objects our constructor built (types 0, 0xcd7fe87a, 0xffffffff): AcceptsPath over prefixed
// and near-miss paths; MakeKey's four words; Exists with the key found or not (the manager's calls logged with the key,
// its references balanced); ReadFile over open failures (with and without a record handed back), empty records, read
// counts whose low byte is zero, the data and its terminating zero (the vector's size and bytes compared, every
// allocator block freed); ResolvePath over directories, a trailing slash; the destructor and the deleting destructor
// (flags 0 to 3: the delete's block and size compared; the vtable words a destroyed object keeps are not compared,
// nothing reads them). Exists and ReadFile answer the original's al unnormalised (TestForKey's byte, the low byte of
// the count read); their callers only test it for zero, so the answers compare as truths (docs/verification.md,
// narrowing).
DIFF_TEST(sg_tssg_system_helpers_packed_source, 0xb3a840)
{
    using nTSCommon::cPackedResourceParserSource;
    using Ad = nTSCommon::cPackedResourceParserSourceAdapters;
    svcfx::AllocatorScope alloc;
    shape::StandIn pFw(0x14323f, &RZFramework, &StandFw);
    auto origAccepts = ctx.Original<uint8_t(__thiscall *)(void *, const char *)>(0xb3ab60);
    auto origExists = ctx.Original<uint8_t(__thiscall *)(void *, const char *)>(0xb3a840);
    auto origRead = ctx.Original<uint8_t(__thiscall *)(void *, const char *, nGZCommandParser::FileData *)>(0xb3aa20);
    auto origResolve = ctx.Original<void(__thiscall *)(void *, const char *, const char *, cIGZString *)>(0xb3ab80);
    auto origKey = ctx.Original<cGZPersistResourceKey *(__thiscall *)(const void *, cGZPersistResourceKey *,
                                                                       const char *)>(0xb3a8c0);
    auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0xb3a800);
    auto origDelete = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0xb3a820);

    const uint32_t kTypes[] = {0, 0xcd7fe87au, 0xffffffffu};
    for (uint32_t type : kTypes) {
        alignas(8) uint8_t mem[0x10]{};
        auto *src = ::new (mem) cPackedResourceParserSource(type);

        // AcceptsPath (0xb3ab60)
        const char *const kAccept[] = {"packed:/", "packed:/x", "packed:", "packed", "", "Packed:/x", "packed:\\x",
                                       "xpacked:/", "packed://", "file:/x"};
        for (const char *p : kAccept) {
            ++ctx.cases;
            const bool a = origAccepts(src, p) != 0, b = Ad::AcceptsPath(src, nullptr, p);
            if (a != b) ctx.Fail("AcceptsPath(%08x, '%s'): %d vs %d", type, p, a, b);
        }

        for (const char *p : kPackedPaths) {
            // MakeKey (0xb3a8c0)
            {
                cGZPersistResourceKey ko{1, 2, 3, 4}, kn{5, 6, 7, 8};
                cGZPersistResourceKey *ro = origKey(src, &ko, p), *rn = Ad::MakeKey(src, nullptr, &kn, p);
                ++ctx.cases;
                if (ro != &ko || rn != &kn || KeyText(ko) != KeyText(kn))
                    ctx.Fail("MakeKey(%08x, '%s'): %s vs %s", type, p, KeyText(ko).c_str(), KeyText(kn).c_str());
            }
            // Exists (0xb3a840)
            for (uint8_t found : {uint8_t(0), uint8_t(1), uint8_t(0x80)}) {
                bool r[2]{};
                std::vector<std::string> logs[2];
                for (int side = 0; side < 2; ++side) {
                    gLog.clear();
                    FakeResourceManager rm;
                    rm.found = found;
                    FakeFramework fw;
                    fw.answer = &rm;
                    gFw = &fw;
                    r[side] = side == 0 ? origExists(src, p) != 0 : Ad::Exists(src, nullptr, p);
                    if (rm.refs != 0) ctx.Fail("Exists side %d: manager references %d", side, rm.refs);
                    logs[side] = gLog;
                }
                ++ctx.cases;
                if (r[0] != r[1] || logs[0] != logs[1]) ctx.Fail("Exists(%08x, '%s', %d) mismatch", type, p, found);
            }
            // ReadFile (0xb3aa20)
            struct ReadCase {
                uint8_t opens;
                bool hasRecord;
                uint32_t size, answer;
                size_t startSize;
            };
            const ReadCase kReads[] = {{0, false, 0, 0, 0},   {0, true, 5, 5, 3},     {1, true, 0, 0, 0},
                                       {1, true, 7, 7, 0},    {1, true, 7, 0x100, 20}, {1, true, 300, 300, 4},
                                       {0x40, true, 2, 1, 1}, {1, true, 3, 0x203, 0}};
            for (const ReadCase &rc : kReads) {
                std::string got[2];
                for (int side = 0; side < 2; ++side) {
                    gLog.clear();
                    FakePackedRecord rec;
                    rec.size = rc.size;
                    rec.readAnswer = rc.answer;
                    FakeResourceManager rm;
                    rm.opens = rc.opens;
                    rm.record = rc.hasRecord ? &rec : nullptr;
                    FakeFramework fw;
                    fw.answer = &rm;
                    gFw = &fw;
                    {
                        nGZCommandParser::FileData data;
                        for (size_t k = 0; k < rc.startSize; ++k) data.push_back('z');
                        const bool r = side == 0 ? origRead(src, p, &data) != 0 : Ad::ReadFile(src, nullptr, p, &data);
                        got[side] = std::to_string(r) + " size " + std::to_string(data.size()) + " '" +
                                    std::string(data.data() ? data.data() : "", data.size()) + "'";
                    }
                    for (const std::string &l : gLog) got[side] += "; " + l;
                    if (rm.refs != 0 || rec.refs != 1)
                        ctx.Fail("ReadFile side %d: references manager %d record %d", side, rm.refs, rec.refs);
                }
                ++ctx.cases;
                if (got[0] != got[1])
                    ctx.Fail("ReadFile(%08x, '%s'):\n    A: %s\n    B: %s", type, p, got[0].c_str(), got[1].c_str());
            }
        }

        // ResolvePath (0xb3ab80)
        // relativeTo always holds a '/' (it is a packed path); the original reads through strrchr's answer unchecked,
        // so one without crashes there and is not a case (ours keeps none of it).
        const char *const kRelative[] = {"packed:/dir/file.txt", "packed:/file.txt", "packed:/a/b/", "/", "x/",
                                         "packed:/a/b/c.d"};
        const char *const kPath[] = {"other.txt", "", "sub/x.y"};
        for (const char *rel : kRelative)
            for (const char *p : kPath) {
                cRZString outO("before"), outN("before");
                origResolve(src, p, rel, outO.AsInterface());
                Ad::ResolvePath(src, nullptr, p, rel, outN.AsInterface());
                ++ctx.cases;
                if (outO.mString != outN.mString)
                    ctx.Fail("ResolvePath('%s', '%s'): '%s' vs '%s'", p, rel, outO.mString.c_str(),
                             outN.mString.c_str());
            }
    }

    // The destructor (0xb3a800) and the deleting destructor (0xb3a820, flags 0, 1, 3, 2).
    {
        shape::DeleteRecorder deletes;
        for (uint32_t flags : {0u, 1u, 3u, 2u}) {
            std::string got[2];
            for (int side = 0; side < 2; ++side) {
                auto *block = static_cast<uint8_t *>(::operator new(0x10));
                auto *src = ::new (block) cPackedResourceParserSource(0x1234u);
                deletes.Release();
                deletes.Begin();
                void *ret = side == 0 ? origDelete(src, flags) : Ad::DeletingDestructor(src, nullptr, flags);
                deletes.End();
                got[side] =
                    std::string(ret == block ? "self" : "other") + " deletes " + std::to_string(deletes.Count());
                for (int i = 0; i < deletes.Count(); ++i)
                    got[side] += std::string(deletes.At(i).block == block ? " block" : " other") + ":" +
                                 std::to_string(deletes.At(i).size);
                if (!(flags & 1)) {
                    got[side] += " type " + std::to_string(src->mResourceType);
                    // A side that deleted the block anyway left it with the recorder (freed at its Release).
                    if (!deletes.Deleted(block)) ::operator delete(block);
                }
            }
            ++ctx.cases;
            if (got[0] != got[1])
                ctx.Fail("DeletingDestructor(%u):\n    A: %s\n    B: %s", flags, got[0].c_str(), got[1].c_str());
        }
        for (int side = 0; side < 2; ++side) {
            alignas(8) uint8_t mem[0x10]{};
            auto *src = ::new (mem) cPackedResourceParserSource(0x77u);
            deletes.Release();
            deletes.Begin();
            if (side == 0) origDtor(src);
            else Ad::Destructor(src, nullptr);
            deletes.End();
            Check(ctx, deletes.Count() == 0 && src->mResourceType == 0x77u, "Destructor deletes or changes the type");
        }
        deletes.Release();
    }
}
