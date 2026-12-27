#include "audio/cTSAudioAmbienceLayer.h"

#include "audio/cTSAudioAmbienceLog.h"
#include "audio/cTSAudioAmbienceManager.h"
#include "audio/cTSAudioAmbienceNames.h"
#include "audio/cTSAudioAmbienceServices.h"
#include "audio/cTSAudioAmbienceSystem.h"
#include "audio/cTSAudioEvent.h"
#include "audio/cTSAudioListener.h"
#include "audio/cTSAudioSoundInstanceServices.h" // GetCachedAudioListener, GetCachedAudioAmbienceSystem
#include "audio/cTSAudioSoundManager.h"
#include "compgeom/Rigid.h" // Dot87
#include "gz/cGZAny.h"
#include "gz/cGZPropertySet.h"
#include "gz/cGZSndSys.h"
#include "misc/UtilitiesC.h" // GetCachedServiceObjectC: the sound manager
#include "rz/ServiceGetters.h"
#include "rz/StringKeyParser.h" // LowerCase

#include <algorithm>
#include <cmath>

using namespace audioambience;
using nGZCompGeom::Vec3;

namespace {

constexpr char kSourceFile[] = "C:\\dev\\sims2remaster\\DL\\TS\\TSAudioD\\source\\TSAudioAmbienceLayer.cpp";

// The events a layer sends itself; the user word is the layer.
enum : uint32_t {
    kTargetsEvent = 0x8c71676b,
    kLoopStartedEvent = 0xac716b80, // the loop's first position
};
// The keys of their values.
enum : uint32_t {
    kScoreLowPassKey = 0x6c716739,
    kScoreHighPassKey = 0x6c71673e,
    kScoreVolumeKey = 0x6c716745,
    kLoopLowPassKey = 0x6c716748,
    kLoopHighPassKey = 0x6c71674a,
    kLoopVolumeKey = 0x6c71674d,
    kLoopPositionKey = 0x6c716750, // a vector
};

constexpr uint32_t kUpdatePeriod = 20; // milliseconds
constexpr float kMaxDistanceRatio = 32.0f; // a sound's maximum distance over its minimum
constexpr uint32_t kMaxScorePoints = 9;
constexpr uint32_t kAmbienceCategory = 2; // the sound manager's

constexpr float kDefaultLerpSteps = 20.0f;

template <class... A> void Log(uint32_t line, const char *channel, LogLevel level, const char *format, A... args)
{
    Report(kSourceFile, line, channel, level, format, args...);
}

cIGZSndSys &SoundSystem() { return *static_cast<cIGZSndSys *>(GetCachedSoundProbe()); }
cITSAudioSoundManager &SoundManager() { return *static_cast<cITSAudioSoundManager *>(GetCachedServiceObjectC()); }
cITSAudioAmbienceManager &AmbienceManager() { return *GetCachedAudioAmbienceManager(); }

uint32_t Low(uint64_t id) { return static_cast<uint32_t>(id); }
uint32_t High(uint64_t id) { return static_cast<uint32_t>(id >> 32); }

Vec3 operator+(const Vec3 &a, const Vec3 &b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec3 operator-(const Vec3 &a, const Vec3 &b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec3 operator*(const Vec3 &v, float scale) { return {v.x * scale, v.y * scale, v.z * scale}; }
Vec3 operator/(const Vec3 &v, float divisor) { return {v.x / divisor, v.y / divisor, v.z / divisor}; }

float Length(const Vec3 &v)
{
    return static_cast<float>(std::sqrt(static_cast<double>(v.x * v.x + v.y * v.y + v.z * v.z)));
}

bool NearlyEqual(const Vec3 &a, const Vec3 &b)
{
    return nGZCompGeom::NearlyEqual(a.x, b.x) && nGZCompGeom::NearlyEqual(a.y, b.y) && nGZCompGeom::NearlyEqual(a.z, b.z);
}

using EventRef = cRZAutoRefCount<cTSAudioEvent>;

EventRef NewEvent(uint32_t id, const cTSAudioAmbienceLayer *layer)
{
    EventRef event(new cTSAudioEvent(id));
    event->SetUserWord(reinterpret_cast<uint32_t>(layer));
    return event;
}

void ReadTarget(cITSAudioEvent &event, uint32_t key, cTSCameraSmoothFloat &value)
{
    if (event.HasFloat(key)) value.SetTarget(event.GetFloat(key));
}

} // namespace

// ---- construction ---------------------------------------------------------------------------------------------------------

// Everything else starts as the header says, and goes with its member in the destructor 0x23ba0a.
cTSAudioAmbienceLayer::cTSAudioAmbienceLayer(const cGZPersistResourceKey &key) : mKey(key) {}
cTSAudioAmbienceLayer::~cTSAudioAmbienceLayer() noexcept = default;

// ---- cIGZUnknown ----------------------------------------------------------------------------------------------------------

// As cIGZUnknown the layer is its update target face.
bool cTSAudioAmbienceLayer::QueryInterface(uint32_t riid, void **out)
{
    if (riid == 1) *out = static_cast<cIGZSndUpdateTarget *>(this);
    else if (riid == cITSAudioAmbienceLayer::kIid) *out = static_cast<cITSAudioAmbienceLayer *>(this);
    else return false;
    AddRef();
    return true;
}

uint32_t cTSAudioAmbienceLayer::AddRef() { return ++mRefCount; }

uint32_t cTSAudioAmbienceLayer::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

// ---- cITSAudioAmbienceLayer -----------------------------------------------------------------------------------------------

bool cTSAudioAmbienceLayer::Init()
{
    if (!Load(PropertySetKey(ts2_rva_10cc690)) || !Load(mKey)) return false;
    SoundSystem().AddUpdateTarget(this, kUpdatePeriod);
    SoundSystem().AddEventHandler(this);
    return true;
}

bool cTSAudioAmbienceLayer::Shutdown()
{
    SoundSystem().RemoveEventHandler(this);
    SoundSystem().RemoveUpdateTarget(this);
    ForgetPropertySet(mProperties);
    mRequired.clear();
    mExcluded.clear();
    mPoints.clear();
    for (auto *const aggregate : {&mEnabled, &mScoreVolume, &mLoopVolume, &mScoreLowPass, &mScoreHighPass, &mLoopLowPass,
                                  &mLoopHighPass})
        aggregate->Clear();
    return true;
}

void cTSAudioAmbienceLayer::OnSeconds(uint32_t) {}

void cTSAudioAmbienceLayer::BeginPass(const AudioAmbienceState *state)
{
    mListenerPosition = state->position;
    mPoints.clear();
    mPointCount = 0;
    for (auto *const aggregate : {&mEnabled, &mScoreVolume, &mLoopVolume, &mScoreLowPass, &mScoreHighPass, &mLoopLowPass,
                                  &mLoopHighPass})
        aggregate->Invalidate();
}

void cTSAudioAmbienceLayer::VisitPartition(cITSAudioAmbienceScenePartition *partition)
{
    if (!mActive || mEnabled.GetValue() == 0.0f) return;
    AudioAmbiencePointList points;
    for (const auto &primitive : mRequired)
        if (!primitive->Test(partition, &points)) return;
    for (const auto &primitive : mExcluded)
        if (primitive->Test(partition, &points)) return;
    mPointCount += static_cast<uint32_t>(points.size());
    mPoints.splice(mPoints.end(), points);
}

bool cTSAudioAmbienceLayer::IsHeard(SpatialMode mode)
{
    return mActive && mEnabled.GetValue() != 0.0f && (mode != kPositional || mPointCount != 0);
}

void cTSAudioAmbienceLayer::EndPass()
{
    if (IsHeard(mScoreSpatialMode)) StartScore();
    else StopScore();
    if (IsHeard(mLoopSpatialMode)) StartLoop();
    else StopLoop();

    const EventRef event = NewEvent(kTargetsEvent, this);
    if (mFlags[kScorePlaying]) {
        SendScorePoints();
        if (mFlags[kScoreLowPass]) event->SetFloat(kScoreLowPassKey, mScoreLowPass.GetValue());
        if (mFlags[kScoreHighPass]) event->SetFloat(kScoreHighPassKey, mScoreHighPass.GetValue());
        event->SetFloat(kScoreVolumeKey, mScoreVolume.GetValue());
    }
    if (mFlags[kLoopPlaying]) {
        AverageLoopPosition();
        if (mFlags[kLoopLowPass]) event->SetFloat(kLoopLowPassKey, mLoopLowPass.GetValue());
        if (mFlags[kLoopHighPass]) event->SetFloat(kLoopHighPassKey, mLoopHighPass.GetValue());
        event->SetFloat(kLoopVolumeKey, mLoopVolume.GetValue());
        event->SetVector3(kLoopPositionKey, &mLoopCentre.x);
    }
    SoundManager().PostEvent(event.Get());
}

void cTSAudioAmbienceLayer::SetActive(bool active)
{
    mActive = active;
    if (!active) EndPass();
}

// ---- on the sound renderer's thread ---------------------------------------------------------------------------------------

void cTSAudioAmbienceLayer::Update(uint32_t elapsed)
{
    if (mLoopSpatialMode == kPositional) mLoopPosition.Step(elapsed);
    mScoreVolumeSmooth.Step(elapsed);
    mLoopVolumeSmooth.Step(elapsed);
    if (mFlags[kScoreLowPass]) mScoreLowPassSmooth.Step(elapsed);
    if (mFlags[kScoreHighPass]) mScoreHighPassSmooth.Step(elapsed);
    if (mFlags[kLoopLowPass]) mLoopLowPassSmooth.Step(elapsed);
    if (mFlags[kLoopHighPass]) mLoopHighPassSmooth.Step(elapsed);

    if (mFlags[kScorePlaying]) {
        ApplyScoreVolume(mScoreVolumeSmooth.mCurrent);
        if (mFlags[kScoreLowPass]) ApplyScoreLowPass(mScoreLowPassSmooth.mCurrent);
        if (mFlags[kScoreHighPass]) ApplyScoreHighPass(mScoreHighPassSmooth.mCurrent);
    }
    if (mFlags[kLoopPlaying]) {
        ApplyLoopVolume(mLoopVolumeSmooth.mCurrent);
        if (mLoopSpatialMode == kPositional) ApplyLoopPosition(mLoopPosition.mCurrent);
        if (mFlags[kLoopLowPass]) ApplyLoopLowPass(mLoopLowPassSmooth.mCurrent);
        if (mFlags[kLoopHighPass]) ApplyLoopHighPass(mLoopHighPassSmooth.mCurrent);
    }
}

bool cTSAudioAmbienceLayer::HandleEvent(cIGZUnknown *unknown)
{
    cRZAutoRefCount<cITSAudioEvent> event;
    if (!unknown || !unknown->QueryInterface(cITSAudioEvent::kIid, event.AsPPVoid())) return false;
    if (event->GetUserWord() != reinterpret_cast<uint32_t>(this)) return false;
    switch (event->GetEventId()) {
    case kTargetsEvent:
        SetTargets(*event.Get());
        return true;
    case kLoopStartedEvent:
        if (mLoopSpatialMode == kPositional) {
            Vec3 position;
            event->GetVector3(kLoopPositionKey, &position.x);
            mLoopPosition.Snap(position);
        }
        return true;
    default: return false;
    }
}

void cTSAudioAmbienceLayer::SetTargets(cITSAudioEvent &event)
{
    ReadTarget(event, kScoreLowPassKey, mScoreLowPassSmooth);
    ReadTarget(event, kScoreHighPassKey, mScoreHighPassSmooth);
    ReadTarget(event, kLoopLowPassKey, mLoopLowPassSmooth);
    ReadTarget(event, kLoopHighPassKey, mLoopHighPassSmooth);
    if (event.HasFloat(kLoopVolumeKey)) {
        mLoopVolumeSmooth.SetTarget(event.GetFloat(kLoopVolumeKey));
        Vec3 position;
        event.GetVector3(kLoopPositionKey, &position.x);
        mLoopPosition.SetTarget(position);
        const Vec3 lag = mLoopPosition.mCurrent - mLoopPosition.mTarget;
        const float distance = Length(lag);
        if (distance > mLoopMaxLagDistance)
            mLoopPosition.mCurrent = lag * (1.0f / distance) * mLoopMaxLagDistance + mLoopPosition.mTarget;
    }
    ReadTarget(event, kScoreVolumeKey, mScoreVolumeSmooth);
}

void cTSAudioAmbienceLayer::ApplyScoreVolume(float volume)
{
    if (volume != mLastScoreVolume) AmbienceManager().SetVolume(Low(mScoreId), High(mScoreId), volume * mScoreMasterVolume);
    mLastScoreVolume = volume;
}

void cTSAudioAmbienceLayer::ApplyScoreLowPass(float level)
{
    if (level != mLastScoreLowPass) AmbienceManager().SetSoundManagerParam48(Low(mScoreId), High(mScoreId), level);
    mLastScoreLowPass = level;
}

void cTSAudioAmbienceLayer::ApplyScoreHighPass(float level)
{
    if (level != mLastScoreHighPass) AmbienceManager().SetSoundManagerParam49(Low(mScoreId), High(mScoreId), level);
    mLastScoreHighPass = level;
}

void cTSAudioAmbienceLayer::ApplyLoopVolume(float volume)
{
    if (volume != mLastLoopVolume) SoundManager().Request36(mLoopInstance, volume, 0.0f);
    mLastLoopVolume = volume;
}

void cTSAudioAmbienceLayer::ApplyLoopPosition(const Vec3 &position)
{
    if (!NearlyEqual(mLastLoopPosition, position)) SoundManager().Request34(mLoopInstance, &position.x);
    mLastLoopPosition = position;
}

void cTSAudioAmbienceLayer::ApplyLoopLowPass(float level)
{
    if (level != mLastLoopLowPass) SoundManager().Request46(mLoopInstance, level);
    mLastLoopLowPass = level;
}

void cTSAudioAmbienceLayer::ApplyLoopHighPass(float level)
{
    if (level != mLastLoopHighPass) SoundManager().Request47(mLoopInstance, level);
    mLastLoopHighPass = level;
}

// ---- the sounds -----------------------------------------------------------------------------------------------------------

// The original asks for kScorePlaying through a function, 0x23c13f.
void cTSAudioAmbienceLayer::StartScore()
{
    if (!mFlags[kHasScore] || mFlags[kScorePlaying]) return;
    const uint32_t instance = Low(mScoreId), resource = High(mScoreId);
    if (!AmbienceManager().Play(instance, resource, mScoreSpatialMode != kPositional)) return;
    if (mScoreSpatialMode == kPositional) AmbienceManager().SetGridPoints(instance, resource, nullptr, 0);
    AmbienceManager().SetDistances(instance, resource, mScoreMinDistance, mScoreMinDistance * kMaxDistanceRatio);
    Log(0x3ba, AmbienceLogChannel(), kDetail, "StartFreshnessScore %s\n", mName.ToChar());
    mFlags.set(kScorePlaying);
}

void cTSAudioAmbienceLayer::StopScore()
{
    if (!mFlags[kScorePlaying]) return;
    AmbienceManager().StopSound(Low(mScoreId), High(mScoreId));
    mFlags.reset(kScorePlaying);
    Log(0x3cf, AmbienceLogChannel(), kDetail, "StopFreshnessScore  %s\n", mName.ToChar());
}

// The original asks for kLoopPlaying through a function, 0x23c14a.
void cTSAudioAmbienceLayer::StartLoop()
{
    if (!mFlags[kHasLoop] || mFlags[kLoopPlaying]) return;
    SoundManager().Request25(Low(mLoopId), High(mLoopId), mLoopInstance, 0, kAmbienceCategory, 0);
    SoundManager().Request45(mLoopInstance, mLoopMinDistance, mLoopMinDistance * kMaxDistanceRatio);
    if (mLoopSpatialMode == kPositional) {
        AverageLoopPosition();
        const EventRef event = NewEvent(kLoopStartedEvent, this);
        event->SetVector3(kLoopPositionKey, &mLoopCentre.x);
        SoundManager().PostEvent(event.Get());
    }
    mFlags.set(kLoopPlaying);
    Log(0x34c, AmbienceLogChannel(), kDetail, "StartAmbienceLoop soundId(%llx) instanceid(%08x) %s\n", mLoopId, mLoopInstance,
        mLoopName.ToChar());
}

void cTSAudioAmbienceLayer::StopLoop()
{
    if (!mFlags[kLoopPlaying]) return;
    SoundManager().Request27(mLoopInstance, 0);
    Log(0x394, AmbienceLogChannel(), kDetail, "StopAmbienceLoop %08x %s\n", mLoopInstance, mLoopName.ToChar());
    mFlags.reset(kLoopPlaying);
}

// 0x23e271 hands this pass's points to 0x23e19b, which does it.
void cTSAudioAmbienceLayer::SendScorePoints()
{
    if (mScoreSpatialMode != kPositional) return;
    Vec3 points[kMaxScorePoints];
    uint32_t count = static_cast<uint32_t>(mPoints.size());
    if (count <= kMaxScorePoints) {
        std::copy(mPoints.begin(), mPoints.end(), points);
    } else {
        // Nine spread over the list: a whole step of `position` is one point on.
        const float step = static_cast<float>(count) / static_cast<float>(kMaxScorePoints);
        float position = 0.0f;
        auto from = mPoints.begin();
        for (Vec3 &point : points) {
            point = *from;
            for (position += step; position > 1.0f; position -= 1.0f) ++from;
        }
        count = kMaxScorePoints;
    }
    AmbienceManager().SetGridPoints(Low(mScoreId), High(mScoreId), &points[0].x, count);
}

// 0x23e51e hands this pass's points to 0x23e287, which does it.
void cTSAudioAmbienceLayer::AverageLoopPosition()
{
    if (mLoopSpatialMode != kPositional) return;
    Vec3 listener, camera, forward;
    GetCachedAudioListener()->GetPrimary(&listener.x);
    GetCachedAudioListener()->GetCameraPosAndForward(&camera.x, &forward.x);
    // Points ahead of the camera or behind it, and distant ones, count for more.
    Vec3 sum{};
    float totalWeight = 0.0f;
    for (const Vec3 &point : mPoints) {
        const Vec3 fromCamera = point - camera;
        const Vec3 direction = fromCamera * (1.0f / Length(fromCamera));
        const float facing = std::fabs(static_cast<float>(nGZCompGeom::Dot87(&direction.x, &forward.x)));
        const float weight = 1.0f / (mAverageWeightInfluence - facing) * Length(listener - point);
        totalWeight += weight;
        sum = sum + point * weight;
    }
    mLoopCentre = sum / totalWeight;
}

// ---- loading --------------------------------------------------------------------------------------------------------------

bool cTSAudioAmbienceLayer::Load(const cGZPersistResourceKey &key)
{
    const cRZAutoRefCount<cIGZPersistResourceManager> manager = GetResourceManager();
    if (!manager) return false;
    if (!LoadPropertySet(*manager.Get(), key, mProperties)) {
        Log(0x496, AudioLogChannel(), kProblem, "Failed to load layer description property set.\n");
        return false;
    }
    cIGZPropertySetString &properties = *mProperties.Get();
    GetString(properties, "Name", mName);

    const auto loadGlobals = [&](const char *name, cTSAudioAmbiencePrimitiveAggregate &aggregate) {
        cRZString names;
        if (!GetString(properties, name, names)) return false;
        LoadGlobalPrimitives(names, aggregate);
        return true;
    };
    loadGlobals("EnabledPrimitiveIds", mEnabled);
    loadGlobals("FreshnessVolumePrimitives", mScoreVolume);
    loadGlobals("LoopVolumePrimitives", mLoopVolume);
    if (loadGlobals("FreshnessLowPassFilter", mScoreLowPass)) mFlags.set(kScoreLowPass);
    if (loadGlobals("FreshnessHighPassFilter", mScoreHighPass)) mFlags.set(kScoreHighPass);
    if (loadGlobals("LoopLowPassFilter", mLoopLowPass)) mFlags.set(kLoopLowPass);
    if (loadGlobals("LoopHighPassFilter", mLoopHighPass)) mFlags.set(kLoopHighPass);

    cRZString names;
    if (GetString(properties, "ANDPartitionPrimitiveIds", names)) LoadPartitionPrimitives(names, mRequired);
    if (GetString(properties, "NOTPartitionPrimitiveIds", names)) LoadPartitionPrimitives(names, mExcluded);

    const GZServiceString groupKey("FreshnessGroupId");
    gz::AnyUint32 group(0);
    if (properties.GetPropertyValue(&groupKey, &group)) mScoreGroup = group.mValue;
    GetString(properties, "FreshnessScoreName", mScoreName);
    GetString(properties, "AmbientLoopName", mLoopName);
    if (!mScoreName.IsEmpty()) {
        mScoreId = HashName(mScoreName).Id();
        if (AmbienceManager().LoadSound(mScoreGroup, Low(mScoreId), High(mScoreId))) mFlags.set(kHasScore);
        else
            Log(0x4e8, AudioLogChannel(), kProblem, "Failed to load freshness score (%s) group(%08x)\n", mScoreName.ToChar(),
                mScoreGroup);
    }
    if (!mLoopName.IsEmpty()) {
        mLoopId = HashName(mLoopName).Id();
        mLoopInstance = reinterpret_cast<uint32_t>(this);
        mFlags.set(kHasLoop);
    }

    const auto spatialMode = [&](const char *name) {
        cRZString mode;
        const SpatialMode parsed = GetString(properties, name, mode) ? ParseSpatialMode(mode) : SpatialMode{};
        return parsed ? parsed : kPositional;
    };
    mScoreSpatialMode = spatialMode("FreshnessSpatialMode");
    mLoopSpatialMode = spatialMode("LoopSpatialMode");

    mScoreMinDistance = GetFloat(properties, "FreshnessMinDistance", mScoreMinDistance);
    mLoopMinDistance = GetFloat(properties, "LoopMinDistance", mLoopMinDistance);
    mLoopMaxLagDistance = GetFloat(properties, "LoopMaxLagDistance", mLoopMaxLagDistance);

    const auto lerp = [&](const char *steps, const char *minChange, float defaultMinChange, auto &smooth) {
        smooth.mSteps = static_cast<int32_t>(GetFloat(properties, steps, kDefaultLerpSteps));
        smooth.mMinChange = GetFloat(properties, minChange, defaultMinChange);
        smooth.mMinChangeSq = smooth.mMinChange * smooth.mMinChange;
    };
    lerp("FreshnessVolumeLerpSteps", "FreshnessVolumeLerpMinChange", 1.0f, mScoreVolumeSmooth);
    lerp("LoopPositionLerpSteps", "LoopPositionLerpMinChange", 0.1f, mLoopPosition);
    lerp("LoopVolumeLerpSteps", "LoopVolumeLerpMinChange", 1.0f, mLoopVolumeSmooth);

    mScoreMasterVolume = GetFloat(properties, "FreshnessMasterVolume", 1.0f);
    mAverageWeightInfluence = GetFloat(properties, "AverageWeightInfluence", kMinWeightInfluence);
    if (mAverageWeightInfluence <= 1.0f) mAverageWeightInfluence = kMinWeightInfluence;
    return true;
}

void cTSAudioAmbienceLayer::LoadGlobalPrimitives(const cIGZString &list, cTSAudioAmbiencePrimitiveAggregate &aggregate)
{
    aggregate.Clear();
    const std::vector<cRZString> names = SplitNames(list);
    for (auto name = names.begin(); name != names.end();) {
        cRZAutoRefCount<cITSAudioAmbienceGlobalPrimitive> primitive; // the one named
        cRZAutoRefCount<cITSAudioAmbienceGlobalPrimitive> value;     // it, or its curve
        const uint32_t id = GetCachedAudioAmbienceSystem()->GetPrimitiveId(&*name);
        if (id == 0)
            Log(0x44a, AudioLogChannel(), kProblem, "Invalid or NULL primitive id (%s) in layer (%s).\n", name->ToChar(),
                mName.ToChar());
        else if (!GetCachedAudioAmbienceSystem()->GetPrimitive(id, cITSAudioAmbienceGlobalPrimitive::kIID, primitive.AsPPVoid()))
            // DEVIATION(ub-fix): <0x23c348> the original goes on to initialize the primitive it did not get, through null.
            Log(0x455, AudioLogChannel(), kProblem,
                "Failed in GetPrimitive() : Primitive Id %08x is either invalid, or not a global primitive.\n", id);
        else if (!primitive->Init())
            Log(0x45a, AudioLogChannel(), kProblem, "Failed to initialize primitive %08x\n", id);
        else value = primitive;
        ++name;

        if (name != names.end()) {
            const GZServiceString curveKey(name->ToChar());
            if (mProperties->HasProperty(&curveKey)) {
                // A primitive that failed to initialize is used all the same if it has a curve.
                gz::AnyString points;
                if (!primitive) {
                } else if (!mProperties->GetPropertyValue(&curveKey, &points)) {
                    Log(0x478, AudioLogChannel(), kProblem,
                        "The response curve data by the name (%s) in the layer is not of the correct type.\n", name->ToChar());
                } else {
                    const cRZAutoRefCount<cTSAudioAmbienceGlobalTuningPrimitive> tuned(new cTSAudioAmbienceGlobalTuningPrimitive);
                    tuned->SetSource(primitive.Get());
                    tuned->LoadCurve(cRZString(*points.mString));
                    value = tuned.Get();
                }
                ++name;
            }
        }
        if (value) aggregate.Add(value.Get());
    }
}

void cTSAudioAmbienceLayer::LoadPartitionPrimitives(const cIGZString &list, PartitionPrimitives &primitives)
{
    primitives.clear();
    for (const cRZString &name : SplitNames(list)) {
        const uint32_t id = GetCachedAudioAmbienceSystem()->GetPrimitiveId(&name);
        cRZAutoRefCount<cITSAudioAmbiencePartitionPrimitive> primitive;
        if (id == 0)
            Log(0x410, AudioLogChannel(), kProblem,
                "Invalid or NULL primitive id (%s) in partition primitives configuration string.\n", name.ToChar());
        else if (!GetCachedAudioAmbienceSystem()->GetPrimitive(id, cITSAudioAmbiencePartitionPrimitive::kIID, primitive.AsPPVoid()))
            Log(0x41d, AudioLogChannel(), kProblem,
                "Failed in GetPrimitive() : Primitive Id %08x is either invalid, or not a partition primitive.\n", id);
        else primitives.push_back(primitive);
    }
}

cTSAudioAmbienceLayer::SpatialMode cTSAudioAmbienceLayer::ParseSpatialMode(const cIGZString &name)
{
    cRZString mode(name);
    rzstring::LowerCase(mode);
    if (mode.mString == "dynamic" || mode.mString == "3d") return kPositional;
    if (mode.mString == "2d" || mode.mString == "none") return kFlat;
    Log(0x545, AmbienceLogChannel(), kProblem, "Error: Spatial mode %s is invalid.\n", mode.ToChar());
    return SpatialMode{};
}
