// The ambience's global primitives (see the header).
#include "audio/cTSAudioAmbienceGlobalPrimitives.h"

#include "audio/cTSAudioAmbienceLog.h"
#include "audio/cTSAudioAmbiencePartitionPrimitives.h" // NodeType
#include "audio/cTSAudioAmbienceProperties.h"
#include "audio/cTSAudioAmbienceSystem.h"
#include "audio/cTSAudioSoundInstanceServices.h" // GetCachedAudioAmbienceSystem
#include "gz/cIGZCOM.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/StaticGetters2.h"   // GetGameStateController
#include "sg/SgSystemService.h"  // GetCachedStateService
#include "sg/cILightingManager.h"
#include "sg/cITSCameraControllerManager.h"
#include "sg/cITSSGSystem.h"
#include "sg/cTSCameraSmoothSims1Controller.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSSimulator.h"
#include "ts/cTSString.h" // GetResourceManager
#include "ts/cTSWeatherInfo.h"

#include <cmath>

using namespace audioambience;
using nGZCompGeom::Vec3;

namespace {

constexpr uint32_t kNeighborhoodMode = 0xabea28c7, kLotMode = 0x0bea28c2; // the game state controller's modes
constexpr uint32_t kTropicalNeighborhood = 7; // cITSNeighborhoodInfo::GetKind
constexpr uint32_t kPondFrozen = 1;           // cITSWeatherInfo::GetPondFrozenState
constexpr float kMinutesPerDay = 1440.0f;

// cITSSimulator::GetGameSpeed.
enum GameSpeed : int32_t { kSpeed1 = 2, kSpeed2 = 3, kSpeed3 = 4 };

// cITSWeatherInfo::GetPrecipitationIntensity.
enum Intensity : uint32_t { kNothing = 0, kLight = 1, kHeavy = 2, kTorrential = 3 };

// nTSSG::cILightingManager::SkyMode.
enum SkyMode : uint32_t { kDay = 0, kDusk = 1, kNight = 2, kDawn = 3 };

constexpr char kSourceFile[] = "C:\\dev\\sims2remaster\\DL\\TS\\TSAudioD\\source\\TSAudioAmbienceGlobalPrimitives.cpp";

float YesNo(bool yes) { return yes ? 1.0f : 0.0f; }

cITSGameStateController *GameState() { return static_cast<cITSGameStateController *>(GetGameStateController()); }
cITSSimulator *Simulator() { return static_cast<cITSSimulator *>(TSGlobals()->GetSimulator()); }
cITSWeatherInfo *Weather() { return static_cast<cITSWeatherInfo *>(TSGlobals()->GetWeatherInfo()); }
nTSSG::cITSSGSystem *SceneSystem() { return static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService()); }

bool IsFalling(Precipitation type, Intensity intensity)
{
    cITSWeatherInfo *const weather = Weather();
    return weather && weather->GetPrecipitationType() == static_cast<uint32_t>(type) &&
           weather->GetPrecipitationIntensity() == intensity;
}

bool IsSeason(Season season)
{
    cITSWeatherInfo *const weather = Weather();
    return weather && weather->GetSeason() == static_cast<uint32_t>(season);
}
bool IsOtherSeason(Season season)
{
    cITSWeatherInfo *const weather = Weather();
    return weather && weather->GetSeason() != static_cast<uint32_t>(season);
}

float Distance(const Vec3 &a, const Vec3 &b)
{
    const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
    return std::sqrt(x * x + y * y + z * z);
}

} // namespace

// ---- the clock and the light ----------------------------------------------------------------------------------------------

float cTSAudioAmbienceGlobalPrimitiveTimeOfDay::GetValue()
{
    cITSSimulator *const simulator = Simulator();
    if (!simulator) return 0.0f;
    const int32_t hour = simulator->GetGlobal(cTSSimulator::kHour);
    const int32_t minute = simulator->GetGlobal(cTSSimulator::kMinute);
    return static_cast<float>(hour * 60 + minute) / kMinutesPerDay;
}

float cTSAudioAmbienceGlobalPrimitiveLightOfDay::GetValue()
{
    nTSSG::cITSSGSystem *const system = SceneSystem();
    if (!system) return 1.0f;
    switch (static_cast<nTSSG::cILightingManager *>(system->GetLightingManager())->SkyMode()) {
    case kDay: return 0.25f;
    case kDusk: return 0.5f;
    case kNight: return 0.75f;
    case kDawn: return 0.0f;
    default: return 1.0f;
    }
}

// ---- the game's mode and speed --------------------------------------------------------------------------------------------

float cTSAudioAmbienceGlobalPrimitiveInNeighborhood::GetValue() { return YesNo(GameState()->GetModeId() == kNeighborhoodMode); }

float cTSAudioAmbienceGlobalPrimitiveInLot::GetValue()
{
    return YesNo(!GameState()->IsCasLot() && GameState()->GetModeId() == kLotMode);
}

float cTSAudioAmbienceGlobalPrimitiveInCAS::GetValue() { return YesNo(GameState()->IsCasLot()); }

// Global 19 is the mode on a lot: 0 live, the others buy, build...
float cTSAudioAmbienceGlobalPrimitiveIsLiveMode::GetValue() { return YesNo(Simulator()->GetGlobal19() == 0); }

float cTSAudioAmbienceGlobalPrimitiveIsSimSpeedPaused::GetValue() { return YesNo(Simulator()->IsPaused()); }
float cTSAudioAmbienceGlobalPrimitiveIsSimSpeed1::GetValue() { return YesNo(Simulator()->GetGameSpeed() == kSpeed1); }
float cTSAudioAmbienceGlobalPrimitiveIsSimSpeed2::GetValue() { return YesNo(Simulator()->GetGameSpeed() == kSpeed2); }
float cTSAudioAmbienceGlobalPrimitiveIsSimSpeed3::GetValue() { return YesNo(Simulator()->GetGameSpeed() == kSpeed3); }

// ---- the weather ----------------------------------------------------------------------------------------------------------

float cTSAudioAmbienceGlobalPrimitiveIsRainingLight::GetValue() { return YesNo(IsFalling(Precipitation::kRain, kLight)); }
float cTSAudioAmbienceGlobalPrimitiveIsRainingHeavy::GetValue() { return YesNo(IsFalling(Precipitation::kRain, kHeavy)); }
float cTSAudioAmbienceGlobalPrimitiveIsRainingTorrential::GetValue() { return YesNo(IsFalling(Precipitation::kRain, kTorrential)); }
float cTSAudioAmbienceGlobalPrimitiveIsHailingLight::GetValue() { return YesNo(IsFalling(Precipitation::kHail, kLight)); }
float cTSAudioAmbienceGlobalPrimitiveIsHailingHeavy::GetValue() { return YesNo(IsFalling(Precipitation::kHail, kHeavy)); }
float cTSAudioAmbienceGlobalPrimitiveIsSnowingLight::GetValue() { return YesNo(IsFalling(Precipitation::kSnow, kLight)); }
float cTSAudioAmbienceGlobalPrimitiveIsSnowingHeavy::GetValue() { return YesNo(IsFalling(Precipitation::kSnow, kHeavy)); }

// DEVIATION(ub-fix): without weather 0x236286 goes on through a null pointer; nothing falls then.
float cTSAudioAmbienceGlobalPrimitiveNoPrecipitation::GetValue()
{
    cITSWeatherInfo *const weather = Weather();
    return YesNo(!weather || weather->GetPrecipitationIntensity() == kNothing ||
                 weather->GetPrecipitationType() == static_cast<uint32_t>(Precipitation::kNone));
}

float cTSAudioAmbienceGlobalPrimitiveIsWinter::GetValue() { return YesNo(IsSeason(Season::kWinter)); }
float cTSAudioAmbienceGlobalPrimitiveIsSpring::GetValue() { return YesNo(IsSeason(Season::kSpring)); }
float cTSAudioAmbienceGlobalPrimitiveIsSummer::GetValue() { return YesNo(IsSeason(Season::kSummer)); }
float cTSAudioAmbienceGlobalPrimitiveIsFall::GetValue() { return YesNo(IsSeason(Season::kFall)); }
float cTSAudioAmbienceGlobalPrimitiveIsNotWinter::GetValue() { return YesNo(IsOtherSeason(Season::kWinter)); }
float cTSAudioAmbienceGlobalPrimitiveIsNotSpring::GetValue() { return YesNo(IsOtherSeason(Season::kSpring)); }
float cTSAudioAmbienceGlobalPrimitiveIsNotSummer::GetValue() { return YesNo(IsOtherSeason(Season::kSummer)); }
float cTSAudioAmbienceGlobalPrimitiveIsNotFall::GetValue() { return YesNo(IsOtherSeason(Season::kFall)); }

float cTSAudioAmbienceGlobalPrimitivePondFrozen::GetValue()
{
    cITSWeatherInfo *const weather = Weather();
    return YesNo(weather && weather->GetPondFrozenState() == kPondFrozen);
}

float cTSAudioAmbienceGlobalPrimitivePondNotFrozen::GetValue()
{
    cITSWeatherInfo *const weather = Weather();
    return YesNo(weather && weather->GetPondFrozenState() != kPondFrozen);
}

// ---- the neighbourhood ----------------------------------------------------------------------------------------------------

float cTSAudioAmbienceGlobalPrimitiveIsTropicalNHD::GetValue()
{
    cITSNeighborhoodInfo *const neighborhood = GameState()->GetNeighborhoodInfo();
    return YesNo(neighborhood && neighborhood->GetKind() == kTropicalNeighborhood);
}

float cTSAudioAmbienceGlobalPrimitiveIsNotTropicalNHD::GetValue()
{
    cITSNeighborhoodInfo *const neighborhood = GameState()->GetNeighborhoodInfo();
    return YesNo(neighborhood && neighborhood->GetKind() != kTropicalNeighborhood);
}

// ---- the camera -----------------------------------------------------------------------------------------------------------

float cTSAudioAmbienceGlobalPrimitiveZoom::GetValue()
{
    auto *const controllers = static_cast<cITSCameraControllerManager *>(SceneSystem()->GetViewService());
    cITSCameraGenericController *const active = controllers->GetActiveController();
    if (!active) return 0.0f;
    cRZAutoRefCount<cITSCameraSmoothSims1Controller> camera;
    if (!active->QueryInterface(cITSCameraSmoothSims1Controller::kIid, camera.AsPPVoid())) return 0.0f;
    return camera->GetZoomFraction();
}

// ---- cTSAudioAmbienceGlobalPrimitiveOutside -------------------------------------------------------------------------------

bool cTSAudioAmbienceGlobalPrimitiveOutside::Init()
{
    if (!cTSAudioAmbienceGlobalPrimitiveBase::Init()) return false;
    GZCOM()->GetClassObject(cTSAudioAmbienceGlobalPrimitiveZoom::kClassId, cITSAudioAmbienceGlobalPrimitive::kIID, mZoom.AsPPVoid());
    if (!mZoom) {
        Report(kSourceFile, 0xc6, AmbienceLogChannel(), kProblem, "Failed to create zoom primitive class object.\n");
        return false;
    }

    auto *const resources = static_cast<cIGZPersistResourceManager *>(tsstring::GetResourceManager());
    PropertySetRef configuration;
    LoadPropertySet(*resources, PropertySetKey(HashName(cRZString("AmbienceSystem"))), configuration);
    if (!configuration) {
        Report(kSourceFile, 0xd1, AmbienceLogChannel(), kProblem, "Failed to load ambience system configuration property set.\n");
        return false;
    }
    ForgetResource(*configuration.Get());

    cRZString points;
    if (!GetString(*configuration.Get(), "InsideAmbienceZoomRadiusCurve", points)) {
        Report(kSourceFile, 0xd9, AmbienceLogChannel(), kProblem,
               "Failed to load curve data with property key InsideAmbienceZoomRadiusCurve.\n");
        return false;
    }
    mRadiusCurve.v.ParseFromString(points);
    return true;
}

float cTSAudioAmbienceGlobalPrimitiveOutside::GetValue()
{
    const Vec3 listener = GetCachedAudioAmbienceSystem()->GetState()->position;
    const float radius = mRadiusCurve.v.Evaluate(mZoom->GetValue());
    float nearby = 0.0f, indoors = 0.0f;
    for (cITSAudioAmbienceScenePartition *const partition : *GetCachedAudioAmbienceSystem()->GetActivePartitions()) {
        if (!(Distance(*partition->GetPosition(), listener) < radius)) continue;
        nearby += 1.0f;
        if (partition->HasTypeMask(kIndoorsNode)) indoors += 1.0f;
    }
    return nearby == 0.0f ? 1.0f : 1.0f - indoors / nearby;
}

// ---- the class factories --------------------------------------------------------------------------------------------------

cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitiveTimeOfDay::Create() { return new cTSAudioAmbienceGlobalPrimitiveTimeOfDay; }
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitiveLightOfDay::Create()
{
    return new cTSAudioAmbienceGlobalPrimitiveLightOfDay;
}
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitiveInNeighborhood::Create()
{
    return new cTSAudioAmbienceGlobalPrimitiveInNeighborhood;
}
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitiveInLot::Create() { return new cTSAudioAmbienceGlobalPrimitiveInLot; }
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitiveInCAS::Create() { return new cTSAudioAmbienceGlobalPrimitiveInCAS; }
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitiveIsLiveMode::Create()
{
    return new cTSAudioAmbienceGlobalPrimitiveIsLiveMode;
}
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitiveZoom::Create() { return new cTSAudioAmbienceGlobalPrimitiveZoom; }
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitiveOutside::Create() { return new cTSAudioAmbienceGlobalPrimitiveOutside; }
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitiveIsSimSpeedPaused::Create()
{
    return new cTSAudioAmbienceGlobalPrimitiveIsSimSpeedPaused;
}
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitiveIsSimSpeed1::Create()
{
    return new cTSAudioAmbienceGlobalPrimitiveIsSimSpeed1;
}
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitiveIsSimSpeed2::Create()
{
    return new cTSAudioAmbienceGlobalPrimitiveIsSimSpeed2;
}
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitiveIsSimSpeed3::Create()
{
    return new cTSAudioAmbienceGlobalPrimitiveIsSimSpeed3;
}
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitiveIsRainingLight::Create()
{
    return new cTSAudioAmbienceGlobalPrimitiveIsRainingLight;
}
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitiveIsRainingHeavy::Create()
{
    return new cTSAudioAmbienceGlobalPrimitiveIsRainingHeavy;
}
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitiveIsRainingTorrential::Create()
{
    return new cTSAudioAmbienceGlobalPrimitiveIsRainingTorrential;
}
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitiveIsHailingLight::Create()
{
    return new cTSAudioAmbienceGlobalPrimitiveIsHailingLight;
}
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitiveIsHailingHeavy::Create()
{
    return new cTSAudioAmbienceGlobalPrimitiveIsHailingHeavy;
}
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitiveIsSnowingLight::Create()
{
    return new cTSAudioAmbienceGlobalPrimitiveIsSnowingLight;
}
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitiveIsSnowingHeavy::Create()
{
    return new cTSAudioAmbienceGlobalPrimitiveIsSnowingHeavy;
}
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitiveNoPrecipitation::Create()
{
    return new cTSAudioAmbienceGlobalPrimitiveNoPrecipitation;
}
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitiveIsWinter::Create() { return new cTSAudioAmbienceGlobalPrimitiveIsWinter; }
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitiveIsSpring::Create() { return new cTSAudioAmbienceGlobalPrimitiveIsSpring; }
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitiveIsSummer::Create() { return new cTSAudioAmbienceGlobalPrimitiveIsSummer; }
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitiveIsFall::Create() { return new cTSAudioAmbienceGlobalPrimitiveIsFall; }
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitiveIsNotWinter::Create()
{
    return new cTSAudioAmbienceGlobalPrimitiveIsNotWinter;
}
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitiveIsNotSpring::Create()
{
    return new cTSAudioAmbienceGlobalPrimitiveIsNotSpring;
}
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitiveIsNotSummer::Create()
{
    return new cTSAudioAmbienceGlobalPrimitiveIsNotSummer;
}
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitiveIsNotFall::Create() { return new cTSAudioAmbienceGlobalPrimitiveIsNotFall; }
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitivePondFrozen::Create()
{
    return new cTSAudioAmbienceGlobalPrimitivePondFrozen;
}
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitivePondNotFrozen::Create()
{
    return new cTSAudioAmbienceGlobalPrimitivePondNotFrozen;
}
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitiveIsTropicalNHD::Create()
{
    return new cTSAudioAmbienceGlobalPrimitiveIsTropicalNHD;
}
cIGZUnknown *__cdecl cTSAudioAmbienceGlobalPrimitiveIsNotTropicalNHD::Create()
{
    return new cTSAudioAmbienceGlobalPrimitiveIsNotTropicalNHD;
}
