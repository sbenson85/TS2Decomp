#include "ts/cTSAutonomyConstantsClient.h"
#include "ifaces/SimServiceC.h"
#include "ifaces/cITSEnvironmentScoreManager.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSRouteManager.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "simantics/AutonomyHelpers.h"
#include "simantics/PrimPerson.h"
#include "simantics/PrimRFindDeleteHelpers.h"
#include "ts/cTSFloatConstants.h"

#include <cstdint>

cTSAutonomyConstantsClient::cTSAutonomyConstantsClient()
{
    mTableId = 2;
}

cTSAutonomyConstantsClient::~cTSAutonomyConstantsClient() = default;

void cTSAutonomyConstantsClient::Load()
{
    void *const segment = GetSegment();
    const uint16_t id = GetTableId();
    cTSFloatConstants constants;
    constants.Load(segment, id);

    ts2_rva_101450c = constants.GetFloat("min autonomy score for family", 0.2f, true);
    ts2_rva_1014510 = constants.GetFloat("min autonomy score for visitors", 0.05f, true);
    const float lowAttenuation = constants.GetFloat("low attenuation", 0.002f, true);
    const float moderateAttenuation = constants.GetFloat("moderate attenuation", 0.02f, true);
    const float highAttenuation = constants.GetFloat("high attenuation", 0.1f, true);

    if (auto *const sim = static_cast<ifaces::SimServiceC *>(GetCachedSingletonC())) {
        sim->SetTuningValue(1000, lowAttenuation);
        sim->SetTuningValue(1001, moderateAttenuation);
        sim->SetTuningValue(1002, highAttenuation);

        const float visitorLow = constants.GetFloat("visitor low attenuation", 0.002f, true);
        const float visitorModerate = constants.GetFloat("visitor moderate attenuation", 0.02f, true);
        const float visitorHigh = constants.GetFloat("visitor high attenuation", 0.1f, true);
        sim->SetTuningValue(1003, visitorLow);
        sim->SetTuningValue(1004, visitorModerate);
        sim->SetTuningValue(1005, visitorHigh);

        ts2_rva_1014514 = constants.GetFloat("min autonomy score for sitting", 0.2f, true);
        ts2_rva_1014518 = static_cast<int32_t>(constants.GetFloat("random selection count", 10.0f, true));
        ts2_rva_101451c = static_cast<uint32_t>(static_cast<int32_t>(constants.GetFloat("random worst motive count", 3.0f, true)));
        ts2_rva_1014524 = static_cast<int32_t>(constants.GetFloat("autonomy memory count", 7.0f, true));
        ts2_rva_1014528 = static_cast<int32_t>(constants.GetFloat("max duration autonomy memory ", 3600.0f, true));
        ts2_rva_101452c = constants.GetFloat("autonomy ownership bias", 0.1f, true);
        ts2_rva_101440c = constants.GetFloat("meta mood lowest percentage split", 0.33f, true);
        ts2_rva_10dac40 = static_cast<int32_t>(constants.GetFloat("autonomy attenuation formula", 0.0f, true));
        ts2_rva_10dac44 = static_cast<int32_t>(constants.GetFloat("autonomy deactivate Memory", 0.0f, true));
        ts2_rva_10dac48 = static_cast<int32_t>(constants.GetFloat("autonomy deactivate Ownership", 0.0f, true));
        ts2_rva_1014530 = constants.GetFloat("autonomy attenuation tuning", 2.0f, true);
        ts2_rva_10dac4c = static_cast<int32_t>(constants.GetFloat("autonomy deactivate autonomy bias", 0.0f, true));
        ts2_rva_1014534 = constants.GetFloat("autonomy bias positive tuning", 4.0f, true);
        ts2_rva_1014538 = constants.GetFloat("autonomy bias negative tuning", 4.0f, true);
        ts2_rva_1014568 = constants.GetFloat("autonomy overall furious tuning", 1.0f, true);
        ts2_rva_1014554 = constants.GetFloat("autonomy preferred furious interaction tuning", 2.0f, true);
        ts2_rva_101453c = constants.GetFloat("autonomy furious falloff start distance", 1.0f, true);
        ts2_rva_1014540 = constants.GetFloat("autonomy furious falloff end distance", 4.0f, true);
        ts2_rva_101456c = constants.GetFloat("autonomy overall group tuning", 1.0f, true);
        ts2_rva_1014558 = constants.GetFloat("autonomy group leader joinable interaction tuning", 2.0f, true);
        ts2_rva_101455c = constants.GetFloat("autonomy group member joinable interaction tuning", 2.0f, true);
        ts2_rva_1014560 = constants.GetFloat("autonomy group member join member tuning", 2.0f, true);
        ts2_rva_1014564 = constants.GetFloat("autonomy group member join leader tuning", 2.0f, true);
        ts2_rva_1014544 = constants.GetFloat("autonomy group falloff start distance", 1.0f, true);
        ts2_rva_1014548 = constants.GetFloat("autonomy group falloff end distance", 4.0f, true);
        ts2_rva_1014570 = constants.GetFloat("autonomy overall attraction tuning", 1.0f, true);
        ts2_rva_101454c = constants.GetFloat("autonomy attraction falloff start distance", 1.0f, true);
        ts2_rva_1014550 = constants.GetFloat("autonomy attraction falloff end distance", 4.0f, true);
        ts2_rva_1014984 = static_cast<int32_t>(constants.GetFloat("friendship threshold", 25.0f, true));
        sim->SetFriendshipThreshold(static_cast<uint32_t>(ts2_rva_1014984));
        ts2_rva_1014520 = static_cast<int32_t>(constants.GetFloat("max check tree in fba count", 200.0f, true));
    }

    if (TSGlobals() != nullptr && TSGlobals()->GetEnvironmentScoreManager() != nullptr) {
        auto *const envScore = static_cast<ifaces::cITSEnvironmentScoreManager *>(TSGlobals()->GetEnvironmentScoreManager());
        envScore->SetParameter(0, constants.GetFloat("envscore max wall segment niceness", 14.0f, true));
        envScore->SetParameter(1, constants.GetFloat("envscore max floor tile niceness", 23.0f, true));
        constants.Remove("envscore max object niceness");
        constants.Remove("envscore area per object");
        constants.Remove("envscore object fraction");
        envScore->SetParameter(2, constants.GetFloat("envscore floor fraction", 0.25f, true));
        envScore->SetParameter(3, constants.GetFloat("envscore wall fraction", 0.25f, true));
        envScore->SetParameter(4, constants.GetFloat("envscore lighting fraction", 0.2f, true));
        envScore->SetParameter(7, constants.GetFloat("envscore object niceness increment", 0.5f, true));
        envScore->SetParameter(5, constants.GetFloat("envscore minimum illumination level", 0.55f, true));
        envScore->SetParameter(6, constants.GetFloat("envscore maximum illumination level", 0.9f, true));
        envScore->SetParameter(8, constants.GetFloat("envscore outside room partition size", 5.0f, true));
        envScore->LoadObjectScoreCurve();
    }

    if (TSGlobals() != nullptr && TSGlobals()->GetRouteManager() != nullptr) {
        auto *const routeMgr = static_cast<ifaces::cITSRouteManager *>(TSGlobals()->GetRouteManager());
        routeMgr->SetDefaultTileCost(0, constants.GetFloat("routing terrain tile penalty cost", 2.0f, true));
    }

    constants.Remove("functional half value distance ");
    constants.Remove("envscore average tiles lit by lightsource");
    constants.Remove("autonomy deactivate attraction multiplier");
    constants.Remove("autonomy attraction positive tuning");
    constants.Remove("autonomy attraction negative tuning");
    ts2_rva_1014400 = constants.GetFloat("functional half value distance", 5.0f, true);
    ts2_rva_1014404 = constants.GetFloat("autonomy floor to floor distance cost", 10.0f, true);

    if (constants.IsDirty()) constants.Save(segment, id);
    mFlag = 1;
}

cTSAutonomyConstantsClient *cTSAutonomyConstantsClient::DeletingDestructor(uint32_t flags)
{
    this->cTSAutonomyConstantsClient::~cTSAutonomyConstantsClient();
    if (flags & 1) ::operator delete(this, kObjectSize);
    return this;
}

void __fastcall cTSAutonomyConstantsClientAdapters::Load(cTSAutonomyConstantsClient *self, void *)
{
    self->cTSAutonomyConstantsClient::Load();
}

cTSAutonomyConstantsClient *__fastcall cTSAutonomyConstantsClientAdapters::DeletingDestructor(
    cTSAutonomyConstantsClient *self, void *, uint32_t flags)
{
    return self->cTSAutonomyConstantsClient::DeletingDestructor(flags);
}
