#include "ts/cTSMotives.h"
#include "ts/cTSMotiveCurveSet.h"

#include "app/AppInit.h"
#include "game/vtable.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/cITSBehavior.h"
#include "ifaces/cITSBehaviorConstants.h"
#include "ifaces/cITSEnvironmentScoreManager.h"
#include "ifaces/cITSMotiveCurve.h"
#include "ifaces/cITSMotiveCurveSet.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSPerson.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZString.h"
#include "simantics/BconTable.h"

#include <algorithm>
#include <cstring>
#include <new>

namespace {

constexpr uint32_t kIidUnknown = 0x00000001u;
constexpr uint32_t kDefaultCurveSetGroup = 0x7fd46cd0u;
constexpr uint32_t kMoodCapObjectDefId = 0xd216ee01u;
constexpr uint32_t kMoodCapPrivateBconId = 0x1017u;
constexpr uint32_t kMoodCapGlobalBconId = 0x17fu;
constexpr uint32_t kOptionMoodCapBit = 0x80u;
constexpr float kMotiveMin = -100.0f;
constexpr float kMotiveMax = 100.0f;
constexpr float kDefaultEnergy = 70.0f;
constexpr float kDefaultHunger = -40.0f;
constexpr float kTickRateScale = 1.0f / 720.0f; // 0x3ab60b61 (0.0013888889f)

constexpr uint16_t kCurveSetInstanceIds[kMotivesCurveSetCount] = {
    0x0227u, // 0: Adult
    0x0229u, // 1: Child
    0x022au, // 2: Toddler
    0x0228u, // 3: Teen
    0x0226u, // 4: Elder
    0x022du, // 5: Adult Large Dog
    0x022cu, // 6: Elder Large Dog
    0x022fu, // 7: Adult Small Dog
    0x022eu, // 8: Elder Small Dog
    0x0232u, // 9: Adult Cat
    0x0231u, // 10: Elder Cat
    0x0230u, // 11: Puppy
    0x0233u, // 12: Kitten
    0x022bu, // 13: Baby
};

inline float ClampMotive(float value)
{
    if (value < kMotiveMin) value = kMotiveMin;
    if (value > kMotiveMax) value = kMotiveMax;
    return value;
}

inline float ComputeDecayScale(int16_t reductionPercent)
{
    const float raw = 1.0f - static_cast<float>(reductionPercent) / 100.0f;
    return std::clamp(raw, 0.0f, 1.0f);
}

size_t SelectMoodCurveSetIndex(ifaces::cITSPerson *person)
{
    if (person == nullptr) return 0;

    const int16_t species = static_cast<int16_t>(person->GetPersonData(0xbau, 1u));
    const int16_t age = static_cast<int16_t>(person->GetPersonData(0x3au, 1u));

    switch (species) {
    case 0: // Human
        if (age > 0x32) return 4; // Elder
        if (age > 0x12) return 0; // Adult
        if (age > 0x0f) return 3; // Teen
        if (age > 2) return 1;    // Child
        if (age > 1) return 2;    // Toddler
        return 13;                // Baby
    case 1:                       // Large Dog
        if (age > 0x32) return 6;
        return (age <= 0x12) ? 11 : 5;
    case 2: // Small Dog
        if (age > 0x32) return 8;
        return (age <= 0x12) ? 11 : 7;
    case 3: // Cat
        if (age > 0x32) return 10;
        return (age <= 0x12) ? 12 : 9;
    default: return 0;
    }
}

void ResetMotiveValues(float (&motives)[cTSMotives::kMotiveCount], float (&oldMotives)[cTSMotives::kMotiveCount])
{
    std::memset(motives, 0, sizeof(motives));
    std::memset(oldMotives, 0, sizeof(oldMotives));
    oldMotives[5] = kDefaultEnergy;
    motives[5] = kDefaultEnergy;
    motives[11] = 0.0f;
    motives[7] = kDefaultHunger;
    motives[0] = 0.0f;
}

} // namespace

const char *__cdecl GetSimAgeName(int32_t age)
{
    switch (age) {
    case 0: return "Adult";
    case 1: return "Child";
    case 2: return "Toddler";
    case 3: return "Teen";
    case 4: return "Elder";
    case 5: return "Adult Large Dog";
    case 6: return "Elder Large Dog";
    case 7: return "Adult Small Dog";
    case 8: return "Elder Small Dog";
    case 9: return "Adult Cat";
    case 10: return "Elder Cat";
    case 11: return "Puppie"; // the original's spelling
    case 12: return "Kitten";
    case 13: return "Baby";
    case 14: return "Young Adult";
    default: return "Invalid sim age";
    }
}

void __cdecl cTSMotives::InitMoodWeightCurveSets()
{
    if (CurveSetsInitialized() != 0) return;

    for (size_t i = 0; i < kMotivesCurveSetCount; ++i) {
        ifaces::cITSMotiveCurveSet *const curveSet = As<ifaces::cITSMotiveCurveSet>(MoodWeightCurveSetAt(i));
        for (int32_t j = 0; j < curveSet->GetCurveCount(); ++j) {
            auto *const fn = static_cast<cITSMotivePiecewiseFunction *>(curveSet->GetCurve(j)->GetFunction());
            fn->Reset(0x20);
            curveSet->GetCurve(j)->SetMotiveIndex(j);
        }
        curveSet->LoadFromStringTable(kDefaultCurveSetGroup, kCurveSetInstanceIds[i]);
    }
    CurveSetsInitialized() = 1;

    cIGZCmdLine *const cmdLine = RZFramework()->CommandLine();
    bool shouldDump = false;
    if (TSGlobals()->TestingCheatsEnabled()) {
        const cRZString switchName("dumpCurves");
        shouldDump = cmdLine->IsSwitchPresent(switchName);
    }

    if (shouldDump) {
        for (size_t i = 0; i < kMotivesCurveSetCount; ++i) {
            cRZString fileName(GetSimAgeName(static_cast<int32_t>(i)));
            fileName += " Debug Weights.txt";
            reinterpret_cast<cTSMotiveCurveSet *>(MoodWeightCurveSetAt(i))->cTSMotiveCurveSet::DumpToFile(
                fileName.ToChar());
        }
    }
}

cTSMotives::cTSMotives() : mRefCount(0), mMotives{}, mOldMotives{}, mPerson(nullptr)
{
    if (CurveSetsInitialized() == 0) {
        InitMoodWeightCurveSets();
    }
    ResetMotiveValues(mMotives, mOldMotives);
    SetPerson(nullptr);
}

cTSMotives::~cTSMotives()
{
    if (mPerson != nullptr) {
        ifaces::cITSPerson *const person = mPerson;
        mPerson = nullptr;
        person->Release();
    }
}

cTSMotives *__cdecl cTSMotives::Create()
{
    return new (std::nothrow) cTSMotives();
}

bool cTSMotives::QueryInterface(uint32_t iid, void **out)
{
    if (iid != kIidUnknown && iid != kIid) return false;
    *out = static_cast<cITSMotives *>(this);
    AddRef();
    return true;
}

uint32_t cTSMotives::AddRef()
{
    return ++mRefCount;
}

uint32_t cTSMotives::Release()
{
    if (mRefCount <= 1u) {
        delete this;
        return 0;
    }
    --mRefCount;
    // ORIGINAL-BUG: 0x436cd0 returns 0 even when mRefCount remains > 0 after decrement.
    return 0;
}

void cTSMotives::Reset()
{
    if (CurveSetsInitialized() == 0) {
        InitMoodWeightCurveSets();
    }
    ResetMotiveValues(mMotives, mOldMotives);
    SetPerson(nullptr);
}

void cTSMotives::Update()
{
    // Original 0x436d90 assumes mPerson is attached (no null check); callers only tick active Sims.
    const int16_t funReduction = static_cast<int16_t>(mPerson->GetPersonData(0xe0u, 1u));
    const float hygieneScale = ComputeDecayScale(static_cast<int16_t>(mPerson->GetPersonData(0xdfu, 1u)));
    const float bladderScale = ComputeDecayScale(static_cast<int16_t>(mPerson->GetPersonData(0xddu, 1u)));
    const float socialScale = ComputeDecayScale(static_cast<int16_t>(mPerson->GetPersonData(0xe1u, 1u)));
    const float hungerScale = ComputeDecayScale(static_cast<int16_t>(mPerson->GetPersonData(0xdbu, 1u)));
    const float energyScale = ComputeDecayScale(static_cast<int16_t>(mPerson->GetPersonData(0xdeu, 1u)));
    const float comfortScale = ComputeDecayScale(static_cast<int16_t>(mPerson->GetPersonData(0xdcu, 1u)));

    float funDelta = static_cast<float>(static_cast<int16_t>(mPerson->GetPersonData(0x65u, 1u)));
    float hygieneDelta = static_cast<float>(static_cast<int16_t>(mPerson->GetPersonData(0x61u, 1u)));
    float bladderDelta = static_cast<float>(static_cast<int16_t>(mPerson->GetPersonData(0x5fu, 1u)));
    float socialDelta = static_cast<float>(static_cast<int16_t>(mPerson->GetPersonData(0x63u, 1u)));
    float hungerDelta = static_cast<float>(static_cast<int16_t>(mPerson->GetPersonData(0x5du, 1u)));
    float energyDelta = static_cast<float>(static_cast<int16_t>(mPerson->GetPersonData(0x60u, 1u)));
    float comfortDelta = static_cast<float>(static_cast<int16_t>(mPerson->GetPersonData(0x5eu, 1u)));

    if (funDelta <= 0.0f) funDelta *= ComputeDecayScale(funReduction);
    if (hygieneDelta <= 0.0f) hygieneDelta *= hygieneScale;
    if (bladderDelta <= 0.0f) bladderDelta *= bladderScale;
    if (socialDelta <= 0.0f) socialDelta *= socialScale;
    if (hungerDelta <= 0.0f) hungerDelta *= hungerScale;
    if (energyDelta <= 0.0f) energyDelta *= energyScale;
    if (comfortDelta <= 0.0f) comfortDelta *= comfortScale;

    mMotives[15] += funDelta * kTickRateScale;
    mMotives[8] += hygieneDelta * kTickRateScale;
    mMotives[9] += bladderDelta * kTickRateScale;
    mMotives[14] += socialDelta * kTickRateScale;
    mMotives[7] += hungerDelta * kTickRateScale;
    mMotives[5] += energyDelta * kTickRateScale;
    mMotives[6] += comfortDelta * kTickRateScale;

    const int16_t airDelta = static_cast<int16_t>(mPerson->GetPersonData(0x64u, 1u));
    mMotives[0] += static_cast<float>(airDelta) * kTickRateScale;

    const int16_t scratchDelta = static_cast<int16_t>(mPerson->GetPersonData(0x6au, 1u));
    mMotives[1] += static_cast<float>(scratchDelta) * kTickRateScale;

    void *const envMgr = TSGlobals()->GetEnvironmentScoreManager();
    if (envMgr != nullptr) {
        mMotives[13] = As<ifaces::cITSEnvironmentScoreManager>(envMgr)->GetEnvironmentScore(GetPerson());
    }

    for (uint32_t i = 0; i < kMotiveCount; ++i) {
        float value = mMotives[i];
        if (value > kMotiveMax) {
            value = kMotiveMax;
            mMotives[i] = value;
        } else if (value < kMotiveMin) {
            value = kMotiveMin;
            mMotives[i] = value;
        }
        mOldMotives[i] = value;
    }

    ComputeMood();
    UpdateDisplayedMood();
}

int32_t cTSMotives::GetMotiveCount()
{
    return static_cast<int32_t>(kMotiveCount);
}

bool cTSMotives::IsMotiveValid(uint32_t motive)
{
    if (!IsStructurallyValidMotive(motive)) return false;
    if (mPerson == nullptr) return true;

    const int32_t disabledMask = static_cast<int16_t>(mPerson->GetPersonData(0x76u, 1u));
    if ((static_cast<uint32_t>(disabledMask) & (1u << (motive & 31u))) != 0u) return false;

    return (mPerson->IsHuman() != 0u) ? (motive != 1u) : (motive != 13u);
}

ifaces::cITSPerson *cTSMotives::GetPerson()
{
    return mPerson;
}

void cTSMotives::SetPerson(ifaces::cITSPerson *person)
{
    if (person == mPerson) return;
    if (person != nullptr) person->AddRef();
    ifaces::cITSPerson *const oldPerson = mPerson;
    mPerson = person;
    if (oldPerson != nullptr) oldPerson->Release();
}

float cTSMotives::GetMotive(uint32_t motive)
{
    if (motive >= kMotiveCount) return 0.0f;
    if (motive == 13u && mPerson != nullptr) {
        const int16_t roomOverride = static_cast<int16_t>(mPerson->GetPersonData(0x79u, 1u));
        if (roomOverride != 0) return static_cast<float>(roomOverride);
    }
    return mMotives[motive];
}

float cTSMotives::GetOldMotive(uint32_t motive)
{
    return (motive < kMotiveCount) ? mOldMotives[motive] : 0.0f;
}

void cTSMotives::SetMotive(uint32_t motive, float value)
{
    if (motive < kMotiveCount) {
        mMotives[motive] = ClampMotive(value);
    }
}

void cTSMotives::SetOldMotive(uint32_t motive, float value)
{
    if (motive < kMotiveCount) {
        mOldMotives[motive] = ClampMotive(value);
    }
}

void cTSMotives::ComputeMood()
{
    const size_t setIndex = SelectMoodCurveSetIndex(mPerson);
    ifaces::cITSMotiveCurveSet *const curveSet = As<ifaces::cITSMotiveCurveSet>(MoodWeightCurveSetAt(setIndex));
    const int32_t count = curveSet->GetCurveCount();

    const int32_t disabledMask =
        (mPerson != nullptr) ? static_cast<int16_t>(mPerson->GetPersonData(0x76u, 1u)) : 0;

    float weightedSum = 0.0f;
    float totalWeight = 0.0f;
    for (int32_t i = 0; i < count; ++i) {
        const uint32_t motive = static_cast<uint32_t>(i);
        if (!IsStructurallyValidMotive(motive)) continue;
        if ((static_cast<uint32_t>(disabledMask) & (1u << (motive & 31u))) != 0u) continue;

        ifaces::cITSMotiveCurve *const curve = curveSet->GetCurveConst(i);
        const float motiveValue = GetMotive(motive);
        const float weight = curve->Evaluate(motiveValue);
        totalWeight += weight;
        weightedSum += weight * motiveValue;
    }

    const int16_t moodBonus =
        (mPerson != nullptr) ? static_cast<int16_t>(mPerson->GetPersonData(0xa3u, 1u)) : 0;
    const float average = (totalWeight != 0.0f) ? (weightedSum / totalWeight) : 0.0f;
    const float mood = static_cast<float>(moodBonus) + average;

    if (mood > kMotiveMax) {
        mMotives[3] = kMotiveMax;
    } else if (mood < kMotiveMin) {
        mMotives[3] = kMotiveMin;
    } else {
        mMotives[3] = mood;
    }

    // HasOptionBits returns the boolean answer in al only (upper 24 bits hold mask & bits; app/AppInit.h).
    if (static_cast<uint8_t>(appinit::HasOptionBits(kOptionMoodCapBit)) != 0u) {
        if (MoodCapsInitialized() == 0) {
            ifaces::GscObjectDefTable *const defTable = TSGlobals()->GetObjectDefTable();
            void *const record = defTable->FindRecord(kMoodCapObjectDefId);
            if (record != nullptr) {
                void *const behavior = As<ifaces::cITSObjectSelector>(record)->GetBehavior();
                ifaces::cITSBehaviorConstants *constants = nullptr;
                As<ifaces::cITSBehavior>(behavior)->GetConstants(
                    kMoodCapPrivateBconId, kBconTableInterfaceId, &constants);
                if (constants != nullptr) {
                    for (int32_t i = 0; i < static_cast<int32_t>(kMotivesMoodCapCount); ++i) {
                        MoodCapValues()[i] = constants->GetConstant(static_cast<uint32_t>(i));
                        // Pre-read existing entry because GetBconValue leaves *value untouched if missing/out of range.
                        uint16_t threshold = static_cast<uint16_t>(MoodCapThresholds()[i]);
                        GetBconValue(kMoodCapGlobalBconId, i, &threshold);
                        MoodCapThresholds()[i] = static_cast<int16_t>(threshold);
                    }
                    constants->Release();
                }
            }
            MoodCapsInitialized() = 1;
        }

        if (mPerson != nullptr) {
            const int16_t personMetric = static_cast<int16_t>(mPerson->GetPersonData(0x14u, 1u));
            for (int32_t i = 0; i < static_cast<int32_t>(kMotivesMoodCapCount); ++i) {
                if (personMetric >= MoodCapThresholds()[i]) {
                    const float cap = static_cast<float>(MoodCapValues()[i]);
                    if (mMotives[3] > cap) mMotives[3] = cap;
                    break;
                }
            }
        }
    }
}

void cTSMotives::UpdateDisplayedMood()
{
    mMotives[4] = ClampMotive(mMotives[3]);
}

float *cTSMotives::GetMotivePtr(int32_t motive)
{
    if (motive < 0 || motive >= static_cast<int32_t>(kMotiveCount)) motive = 12;
    return &mMotives[motive];
}

float *cTSMotives::GetOldMotivePtr(int32_t motive)
{
    if (motive < 0 || motive >= static_cast<int32_t>(kMotiveCount)) motive = 12;
    return &mOldMotives[motive];
}

cTSMotives *__fastcall cTSMotivesAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSMotives();
}

void __fastcall cTSMotivesAdapters::Destruct(cTSMotives *self, void *)
{
    [[msvc::forceinline_calls]] self->cTSMotives::~cTSMotives();
}
