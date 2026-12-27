// cTSAudioMusicManagerState (lane 261224b, src/audio/cTSAudioMusicManagerState.h).
#include "audio/cTSAudioMusicManagerState.h"

#include "rz/cRZLock.h"

#include <algorithm>
#include <cfloat>
#include <cmath>

namespace {

float Distance(const nGZCompGeom::Vec3 &a, const nGZCompGeom::Vec3 &b)
{
    const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return static_cast<float>(std::sqrt(static_cast<double>(dy * dy + dx * dx + dz * dz)));
}

} // namespace

cTSAudioMusicManagerState::~cTSAudioMusicManagerState() noexcept(false) = default;

bool cTSAudioMusicManagerState::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1) return false;
    *out = this;
    AddRef();
    return true;
}

// The last one destroys it: 0x239cf7, 0x239cdd (the music is let go, not stopped).
uint32_t cTSAudioMusicManagerState::Release()
{
    const uint32_t left = --mRefCount;
    if (left == 0) delete this;
    return left;
}

void cTSAudioMusicManagerState::Add(uint32_t, Instance *instance)
{
    cRZLock lock(&mLock);
    mInstances.push_back(InstanceRef(instance));
}

void cTSAudioMusicManagerState::RemoveByObjectId(uint32_t objectId)
{
    cRZLock lock(&mLock);
    for (auto it = mInstances.begin(); it != mInstances.end(); ++it) {
        const InstanceRef instance(*it);
        if (instance->GetObjectId() != objectId) continue;
        instance->Stop(false);
        instance->Shutdown();
        mInstances.erase(it);
        return;
    }
}

bool cTSAudioMusicManagerState::FindByObjectId(uint32_t objectId, InstanceRef *out)
{
    if (objectId == 0) return false;
    cRZLock lock(&mLock);
    for (const InstanceRef &instance : mInstances) {
        if (instance->GetObjectId() != objectId) continue;
        out->Assign(instance.Get());
        return true;
    }
    return false;
}

bool cTSAudioMusicManagerState::FindByInstanceId(uint32_t instanceId, InstanceRef *out)
{
    if (instanceId == 0) return false;
    cRZLock lock(&mLock);
    for (const InstanceRef &instance : mInstances) {
        if (instance->GetInstanceId() != instanceId) continue;
        out->Assign(instance.Get());
        return true;
    }
    return false;
}

template <class Accept>
bool cTSAudioMusicManagerState::FindClosestIf(const Vec3 &place, Instance **out, Accept accept)
{
    if (!out) return false;
    *out = nullptr;
    cRZLock lock(&mLock);
    float best = FLT_MAX;
    for (const InstanceRef &instance : mInstances) {
        if (!accept(*instance.Get())) continue;
        const float distance = Distance(place, instance->GetPosition());
        if (distance < best) {
            *out = instance.Get();
            best = distance;
        }
    }
    return *out != nullptr;
}

bool cTSAudioMusicManagerState::FindClosestInRoom(const Vec3 &place, uint32_t room, Instance **out)
{
    return FindClosestIf(place, out, [room](const Instance &instance) { return instance.GetRoom() == room; });
}

bool cTSAudioMusicManagerState::FindClosestOnLevel(const Vec3 &place, int32_t level, Instance **out)
{
    return FindClosestIf(place, out, [level](const Instance &instance) { return instance.GetLevel() == level; });
}

bool cTSAudioMusicManagerState::FindClosest(const Vec3 &place, Instance **out)
{
    return FindClosestIf(place, out, [](const Instance &) { return true; });
}

bool cTSAudioMusicManagerState::IsAnyPlaying()
{
    cRZLock lock(&mLock);
    return std::any_of(mInstances.begin(), mInstances.end(), [](const InstanceRef &instance) { return instance->IsPlaying(); });
}

template <class Visit> void cTSAudioMusicManagerState::ForEach(Visit visit)
{
    cRZLock lock(&mLock);
    for (auto it = mInstances.begin(); it != mInstances.end(); ++it) {
        const InstanceRef instance(*it);
        visit(*instance.Get());
    }
}

void cTSAudioMusicManagerState::PauseAll(float seconds)
{
    ForEach([seconds](Instance &instance) { instance.Pause(seconds); });
}

void cTSAudioMusicManagerState::ResumeAll(float seconds)
{
    ForEach([seconds](Instance &instance) { instance.Resume(seconds); });
}

void cTSAudioMusicManagerState::UpdateAll(uint32_t ticks)
{
    ForEach([ticks](Instance &instance) { instance.Update(ticks); });
}

void cTSAudioMusicManagerState::SetVolume(float volume)
{
    ForEach([volume](Instance &instance) { instance.SetVolume(volume); });
}

void cTSAudioMusicManagerState::SetLowPass(uint32_t level)
{
    ForEach([level](Instance &instance) { instance.SetLowPass(level); });
}

void cTSAudioMusicManagerState::SetHighPass(uint32_t level)
{
    ForEach([level](Instance &instance) { instance.SetHighPass(level); });
}

void cTSAudioMusicManagerState::StopAll()
{
    cRZLock lock(&mLock);
    while (!mInstances.empty()) {
        const InstanceRef instance(mInstances.front());
        mInstances.pop_front();
        instance->Stop(false);
        instance->Shutdown();
    }
}

bool cTSAudioMusicManagerState::Shutdown()
{
    StopAll();
    return true;
}
