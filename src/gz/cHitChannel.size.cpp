// cHitChannel: see cHitChannel.h.
#include "gz/cHitChannel.h"

#include "gz/HitRegisters.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertySet.h"
#include "gz/cHitTrackPlayer.h" // HitRegisterProperty
#include "gz/cHitTrackPlayerServices.h"
#include "rz/StaticGetters.h" // GZCOM

void cHitChannel::CheckLayout()
{
    // The bases lie in their order, each a vtable pointer, so at +0, +4, ... +0x1c. (A base's offset itself is no constant
    // expression: tests/audio_hit_channel.cpp checks them.)
    static_assert(sizeof(cIGZSnd) == 4 && sizeof(gzsnd::cIGZSnd3D) == 4 && sizeof(cIGZSndUpdateTarget) == 4 &&
                  sizeof(cIGZSndRegisterSet) == 4 && sizeof(cIGZSndViewUpdateTarget) == 4 &&
                  sizeof(cIGZSndDataSourceHolder) == 4 && sizeof(cIGZSndGetElapsedTime) == 4 && sizeof(cIGZSndStreamed) == 4);
    static_assert(offsetof(cHitChannel, mRefCount) == 0x20);
    static_assert(offsetof(cHitChannel, mVolume) == 0x24);
    static_assert(offsetof(cHitChannel, mUnused28) == 0x28);
    static_assert(offsetof(cHitChannel, mSound) == 0x2c);
    static_assert(offsetof(cHitChannel, mHolder) == 0x30);
    static_assert(offsetof(cHitChannel, mDataSource) == 0x34);
    static_assert(offsetof(cHitChannel, mSoundManager) == 0x38);
    static_assert(offsetof(cHitChannel, mPropertySets) == 0x3c);
}

namespace {

constexpr uint32_t kPropertySetIid = 0xebb10cdd; // cIGZPropertySetUint32

// Where a patch definition's parent is: the resource (this type and group) whose instance the property names.
constexpr uint32_t kParentPatch = 0xff4c97be;
constexpr uint32_t kParentPatchHigh = 0xffff3067;
constexpr uint32_t kPatchResourceType = 0xebfee345;
constexpr uint32_t kPatchResourceGroup = 0xfc45caf7;

constexpr uint32_t kDataSourceUnused = 2; // cIGZSndDataSourceHolder::SetDataSource's second argument
constexpr int32_t kFullVolume = 0x400;
constexpr float kDefaultMaxDistance = 100000.0f; // when the registers have none

// A register number's property; an id that is no register number stays as it is.
uint32_t PropertyOf(uint32_t id)
{
    if (id <= 0xff) {
        if (const uint32_t property = HitRegisterProperty(id)) return property;
    }
    return id;
}

} // namespace

cIGZSnd *__cdecl cHitChannel::Create()
{
    return new cHitChannel;
}

cHitChannel::cHitChannel()
{
    mPropertySets.push_back(PropertySetRef(new cGZPropertySetUint32));
    const SoundManagerRef soundManager;
    mSoundManager = soundManager.Get();
}

cHitChannel::~cHitChannel()
{
    if (mSound) mSound->Shutdown();
    mSound = nullptr;
    mSoundManager = nullptr;
    mDataSource = nullptr;
    mHolder = nullptr;
}

// The sound's interface `Face`, or null when there is no sound or it doesn't have it.
template <class Face> cRZAutoRefCount<Face> cHitChannel::SoundFace()
{
    cRZAutoRefCount<Face> face;
    if (mSound) mSound->QueryInterface(Face::kIid, face.AsPPVoid());
    return face;
}

// ---- cIGZUnknown ----

bool cHitChannel::QueryInterface(uint32_t riid, void **out)
{
    switch (riid) {
    case cIGZSnd::kIid: *out = static_cast<cIGZSnd *>(this); break;
    case gzsnd::cIGZSnd3D::kIid: *out = static_cast<gzsnd::cIGZSnd3D *>(this); break;
    case cIGZSndUpdateTarget::kIid: *out = static_cast<cIGZSndUpdateTarget *>(this); break;
    case cIGZSndRegisterSet::kIid: *out = static_cast<cIGZSndRegisterSet *>(this); break;
    case cIGZSndViewUpdateTarget::kIid: *out = static_cast<cIGZSndViewUpdateTarget *>(this); break;
    case cIGZSndDataSourceHolder::kIid: *out = static_cast<cIGZSndDataSourceHolder *>(this); break;
    case cIGZSndGetElapsedTime::kIid: *out = static_cast<cIGZSndGetElapsedTime *>(this); break;
    case cIGZSndStreamed::kIid: *out = static_cast<cIGZSndStreamed *>(this); break;
    default: return false;
    }
    AddRef();
    return true;
}

uint32_t cHitChannel::Release()
{
    if (mRefCount > 1) return static_cast<uint32_t>(--mRefCount);
    delete this;
    return 0;
}

// ---- the sound ----

// A new sound of the manager's class for 2D or 3D sounds, with its data source face.
bool cHitChannel::CreateSound()
{
    uint32_t classId = 0;
    if (GetRegister(hit::kPlayIn3D)) mSoundManager->GetDefault3DPlayerClassId(&classId);
    else mSoundManager->GetDefault2DPlayerClassId(&classId);
    GZCOM()->GetClassObject(classId, cIGZSnd::kIid, mSound.AsPPVoid());
    if (mSound) {
        mSound->Init();
        mSound->QueryInterface(cIGZSndDataSourceHolder::kIid, mHolder.AsPPVoid());
    }

    if (GetRegister(hit::kPlayIn3D)) {
        const auto sound3D = SoundFace<gzsnd::cIGZSnd3D>();
        sound3D->UnidentifiedSlot15(GetRegister(hit::kHeadRelative) != 0);
        if (GetRegister(hit::kMinDistance)) sound3D->SetMinDistance(GetRegisterAsFloat(hit::kMinDistance));
        if (GetRegister(hit::kMaxDistance)) sound3D->SetMaxDistance(GetRegisterAsFloat(hit::kMaxDistance));
    }
    return static_cast<bool>(mHolder);
}

// Makes the sound if there is none, and gives it the data source and what the registers say.
bool cHitChannel::PrepareSound()
{
    if (!mSound) CreateSound();
    mHolder->SetDataSource(mDataSource.Get(), kDataSourceUnused);
    UpdateSound();
    ApplyPitch();
    return true;
}

// ---- cIGZSnd ----

bool cHitChannel::Shutdown()
{
    mSound = nullptr;
    return true;
}

bool cHitChannel::UnidentifiedSlot5(uint32_t, uint32_t, uint32_t, uint32_t)
{
    return Start();
}

bool cHitChannel::Play(uint32_t, uint32_t, uint32_t)
{
    return Start();
}

bool cHitChannel::IsPlaying()
{
    return IsSoundPlaying();
}

bool cHitChannel::Stop()
{
    return StopSound();
}

bool cHitChannel::Finish()
{
    return FinishSound();
}

uint32_t cHitChannel::GetId()
{
    return mSound ? mSound->GetId() : 0;
}

void cHitChannel::SetId(uint32_t id)
{
    if (mSound) mSound->SetId(id);
}

bool cHitChannel::Load()
{
    bool loaded = true;
    PrepareSound();
    if (mSound) {
        loaded = mSound->Load();
        PrepareSound();
        ApplyPitch();
    }
    return loaded;
}

bool cHitChannel::Unload()
{
    if (mSound) mSound->Unload();
    return true;
}

bool cHitChannel::IsLoaded()
{
    return mSound && mSound->IsLoaded();
}

bool cHitChannel::Pause(uint32_t)
{
    SetRegister(hit::kRegPaused, 1, false);
    return true;
}

bool cHitChannel::Resume()
{
    SetRegister(hit::kRegPaused, 0, false);
    return true;
}

bool cHitChannel::IsPaused()
{
    return GetRegister(hit::kRegPaused) != 0;
}

uint32_t cHitChannel::GetVolume()
{
    return GetRegister(hit::kExternalVolume);
}

bool cHitChannel::SetVolume(uint32_t volume)
{
    return SetRegister(hit::kExternalVolume, volume, false);
}

uint32_t cHitChannel::GetPan()
{
    return GetRegister(hit::kExternalPan);
}

bool cHitChannel::SetPan(uint32_t pan)
{
    return SetRegister(hit::kExternalPan, pan, false);
}

uint32_t cHitChannel::UnidentifiedSlot26()
{
    return GetRegister(hit::kPitch);
}

bool cHitChannel::SetPitch(uint32_t pitch)
{
    return SetRegister(hit::kPitch, pitch, false);
}

uint32_t cHitChannel::UnidentifiedSlot28()
{
    return mSound ? mSound->UnidentifiedSlot28() : 0;
}

bool cHitChannel::Start()
{
    PrepareSound();
    if (!mSound) return true;
    if (!Load()) return false;
    const bool looped = GetRegister(hit::kLooped) != 0;
    return mSound->Play(mVolume, looped, GetRegister(hit::kInterruptible));
}

bool cHitChannel::StopSound()
{
    return FinishSound();
}

bool cHitChannel::FinishSound()
{
    if (mSound) mSound->Finish();
    return true;
}

bool cHitChannel::IsSoundPlaying()
{
    return mSound && mSound->IsPlaying();
}

// The pitch register times the scale; without one, the register gets the sound's own pitch, scaled. (With the register the
// answer is whether the sound refused the pitch; nobody asks for it.)
bool cHitChannel::ApplyPitch()
{
    if (!mSound || !mSound->IsLoaded()) return false;
    const float scale = HasRegister(hit::kPitchScale) ? GetRegisterFloat(hit::kPitchScale) : 1.0f;
    if (HasRegister(hit::kPitch)) return !mSound->SetPitch(static_cast<uint32_t>(GetRegisterAsFloat(hit::kPitch) * scale));
    const float ownPitch = static_cast<float>(static_cast<int32_t>(mSound->UnidentifiedSlot26()));
    SetRegister(hit::kPitch, static_cast<uint32_t>(ownPitch * scale), true);
    return true;
}

bool cHitChannel::UpdateSound()
{
    if (!mSound) return true;
    if (GetRegister(hit::kPlayIn3D)) {
        if (const auto sound3D = SoundFace<gzsnd::cIGZSnd3D>()) {
            sound3D->SetMinDistance(GetRegisterAsFloat(hit::kMinDistance));
            const float maxDistance = GetRegisterAsFloat(hit::kMaxDistance);
            sound3D->SetMaxDistance(maxDistance == 0.0f ? kDefaultMaxDistance : maxDistance);
            const float x = GetRegisterAsFloat(hit::kPositionX);
            const float y = GetRegisterAsFloat(hit::kPositionY);
            const float z = GetRegisterAsFloat(hit::kPositionZ);
            sound3D->SetPosition(x, y, z);
            const float a = GetRegisterAsFloat(hit::kVelocityX);
            const float b = GetRegisterAsFloat(hit::kVelocityY);
            const float c = GetRegisterAsFloat(hit::kVelocityZ);
            sound3D->UnidentifiedSlot7(a, b, c);
        }
    } else {
        mSound->SetPan(GetRegister(hit::kExternalPan));
    }
    const uint32_t volume = GetRegister(hit::kVolume);
    mVolume = static_cast<uint32_t>(static_cast<int32_t>(volume * GetRegister(hit::kExternalVolume)) / kFullVolume);
    mSound->SetVolume(mVolume);
    return true;
}

void cHitChannel::SetExtent(float extent)
{
    if (const auto sound = SoundFace<cIGZSndEa3d>()) sound->SetUniformExtent(extent);
}

void cHitChannel::GetExtentLength(float *length)
{
    if (const auto sound = SoundFace<cIGZSndEa3d>()) sound->GetExtentLength(length);
}

bool cHitChannel::SetDryLevel(float level)
{
    const auto effects = SoundFace<cIGZSndEaEffects>();
    return effects && effects->SetDryLevel(level);
}

bool cHitChannel::SetWetLevel(float level)
{
    const auto effects = SoundFace<cIGZSndEaEffects>();
    return effects && effects->SetWetLevel(level);
}

bool cHitChannel::SetLowPass(uint32_t cutoff)
{
    const auto effects = SoundFace<cIGZSndEaEffects>();
    return effects && effects->SetLowPass(cutoff);
}

bool cHitChannel::SetHighPass(uint32_t cutoff)
{
    const auto effects = SoundFace<cIGZSndEaEffects>();
    return effects && effects->SetHighPass(cutoff);
}

bool cHitChannel::SetUnidentifiedEffect(float value)
{
    const auto effects = SoundFace<cIGZSndEaEffects>();
    return effects && effects->UnidentifiedSlot7(value);
}

// ---- cIGZSnd3D ----

void cHitChannel::GetPosition(float *x, float *y, float *z)
{
    if (x) *x = GetRegisterAsFloat(hit::kPositionX);
    if (y) *y = GetRegisterAsFloat(hit::kPositionY);
    if (z) *z = GetRegisterAsFloat(hit::kPositionZ);
}

bool cHitChannel::SetPosition(float x, float y, float z)
{
    SetRegisterTruncated(hit::kPositionX, x);
    SetRegisterTruncated(hit::kPositionY, y);
    SetRegisterTruncated(hit::kPositionZ, z);
    return true;
}

void cHitChannel::UnidentifiedSlot6(float *a, float *b, float *c)
{
    if (a) *a = GetRegisterAsFloat(hit::kVelocityX);
    if (b) *b = GetRegisterAsFloat(hit::kVelocityY);
    if (c) *c = GetRegisterAsFloat(hit::kVelocityZ);
}

bool cHitChannel::UnidentifiedSlot7(float a, float b, float c)
{
    SetRegisterTruncated(hit::kVelocityX, a);
    SetRegisterTruncated(hit::kVelocityY, b);
    SetRegisterTruncated(hit::kVelocityZ, c);
    return true;
}

void cHitChannel::UnidentifiedSlot8(float *x, float *y, float *z, float *a, float *b, float *c)
{
    cHitChannel::UnidentifiedSlot6(a, b, c);
    cHitChannel::GetPosition(x, y, z);
}

// ORIGINAL-BUG: the Z register gets `c` instead of `z`, which is ignored (0xb32ac2).
bool cHitChannel::UnidentifiedSlot9(float x, float y, float, float a, float b, float c)
{
    cHitChannel::UnidentifiedSlot7(a, b, c);
    return cHitChannel::SetPosition(x, y, c);
}

// ORIGINAL-BUG: this and GetMaxDistance ask for the register and drop it: *distance is never written (0xb32123, 0xb32113).
void cHitChannel::GetMinDistance(float *)
{
    GetRegister(hit::kMinDistance);
}

bool cHitChannel::SetMinDistance(float distance)
{
    return SetRegister(hit::kMinDistance, static_cast<uint32_t>(static_cast<int32_t>(distance)), false);
}

void cHitChannel::GetMaxDistance(float *)
{
    GetRegister(hit::kMaxDistance);
}

bool cHitChannel::SetMaxDistance(float distance)
{
    return SetRegister(hit::kMaxDistance, static_cast<uint32_t>(static_cast<int32_t>(distance)), false);
}

bool cHitChannel::UnidentifiedSlot15(uint32_t flag)
{
    return SetRegister(hit::kHeadRelative, flag & 0xff, false);
}

bool cHitChannel::UnidentifiedSlot16()
{
    return GetRegister(hit::kHeadRelative) != 0;
}

// ---- cIGZSndRegisterSet ----

bool cHitChannel::SetRegister(uint32_t id, uint32_t value, bool quiet)
{
    id = PropertyOf(id);
    gz::AnyUint32 any(value);
    mPropertySets.front()->SetProperty(&id, &any);
    return quiet || OnRegisterChanged(id);
}

uint32_t cHitChannel::GetRegister(uint32_t id)
{
    id = PropertyOf(id);
    gz::AnyUint32 value(0);
    for (const PropertySetRef &set : mPropertySets)
        if (set && set->GetPropertyValue(&id, &value)) return value.mValue;
    return 0;
}

// ORIGINAL-BUG: takes property ids only. For a register number the property is looked up but not used (0xb31e50), so nothing
// is forgotten.
void cHitChannel::NotifyRegisterChanged(uint32_t id, bool)
{
    mPropertySets.front()->RemoveProperty(&id);
}

bool cHitChannel::HasRegister(uint32_t id)
{
    id = PropertyOf(id);
    return mPropertySets.front()->HasProperty(&id);
}

bool cHitChannel::SetRegisterFloat(uint32_t id, float value, bool quiet)
{
    id = PropertyOf(id);
    gz::AnyFloat32 any(value);
    mPropertySets.front()->SetProperty(&id, &any);
    return quiet || OnRegisterChanged(id);
}

float cHitChannel::GetRegisterFloat(uint32_t id)
{
    id = PropertyOf(id);
    gz::AnyFloat32 value(0.0f);
    for (const PropertySetRef &set : mPropertySets)
        if (set && set->GetPropertyValue(&id, &value)) return value.mValue;
    return 0.0f;
}

// What a register's new value means for the sound.
bool cHitChannel::OnRegisterChanged(uint32_t property)
{
    switch (property) {
    case hit::kFadeOn:
        // DEVIATION(ub-fix): 0xb323c2 calls SetRegister without quiet=true, which recurses back here forever when no sound is playing.
        if (!IsSoundPlaying()) SetRegister(property, 0, true);
        return true;
    case hit::kExtent: SetExtent(GetRegisterFloat(property)); return true;
    case hit::kExtentWidth:
    case hit::kExtentHeight:
    case hit::kExtentScaled: ChangeExtent(property); return true;
    case hit::kPitchScale:
    case hit::kPitch: ApplyPitch(); return true;
    case hit::kDryLevel: return SetDryLevel(GetRegisterFloat(property));
    case hit::kWetLevel: return SetWetLevel(GetRegisterFloat(property));
    case hit::kPlaybackRate: return SetUnidentifiedEffect(GetRegisterFloat(property));
    case hit::kLowPass: return SetLowPass(GetRegister(property));
    case hit::kHighPass: return SetHighPass(GetRegister(property));
    case hit::kPaused:
        if (mSound) {
            if (GetRegister(property)) mSound->Pause(1);
            else mSound->Resume();
        }
        return true;
    case hit::kPatch: // the new one's data source comes later
        SetDataSource(nullptr, kDataSourceUnused);
        return true;
    case hit::kMinDistance:
    case hit::kMaxDistance: UpdateSound(); return true;
    case kParentPatch: CollectDefinitions(); return UpdateSound();
    case hit::kVolume:
    case hit::kExternalVolume:
    case hit::kExternalPan:
    case hit::kPositionX:
    case hit::kPositionY:
    case hit::kPositionZ:
    case hit::kVelocityX:
    case hit::kVelocityY:
    case hit::kVelocityZ: return UpdateSound();
    default: return true;
    }
}

// One of the sound's three sizes changed; the others stay.
void cHitChannel::ChangeExtent(uint32_t property)
{
    const auto sound = SoundFace<cIGZSndEa3d>();
    if (!sound) return;
    float width = 0.0f, height = 0.0f, scaled = 0.0f;
    sound->GetExtent(&width, &height, &scaled);
    const float changed = GetRegisterFloat(property);
    if (property == hit::kExtentWidth) width = changed;
    else if (property == hit::kExtentHeight) height = changed;
    else scaled = changed;
    sound->SetExtent(width, height, scaled);
}

// The channel's own set, then the definition it names as its parent, that one's parent, and so on.
void cHitChannel::CollectDefinitions()
{
    PropertySetRef set = mPropertySets.front();
    mPropertySets.clear();
    mPropertySets.push_back(set);

    gz::AnyUint32 value(0);
    while (set->GetPropertyValue(&kParentPatch, &value)) {
        const uint32_t instance = value.mValue;
        if (instance == 0) break;
        uint32_t instanceHigh = 0;
        if (set->HasProperty(&kParentPatchHigh)) {
            set->GetPropertyValue(&kParentPatchHigh, &value);
            instanceHigh = value.mValue;
        }
        const cGZPersistResourceKey key{kPatchResourceType, kPatchResourceGroup, instance, instanceHigh};
        mSoundManager->OpenThroughResources(key, kPropertySetIid, set.AsPPVoid());
        if (!set) break;
        mPropertySets.push_back(set);
    }
}

// ---- the other faces ----

bool cHitChannel::SetDataSource(cIGZUnknown *source, uint32_t)
{
    mDataSource = source;
    return true;
}

cIGZUnknown *cHitChannel::GetDataSource()
{
    return mHolder->GetDataSource();
}

bool cHitChannel::GetElapsedTime(uint32_t *elapsed)
{
    const auto sound = SoundFace<cIGZSndGetElapsedTime>();
    return sound && sound->GetElapsedTime(elapsed);
}

void cHitChannel::UnidentifiedSlot3(uint32_t value)
{
    if (const auto sound = SoundFace<cIGZSndStreamed>()) sound->UnidentifiedSlot3(value);
}

void cHitChannel::UnidentifiedSlot4(float value)
{
    if (const auto sound = SoundFace<cIGZSndStreamed>()) sound->UnidentifiedSlot4(value);
}
