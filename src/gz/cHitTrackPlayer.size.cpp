// cHitTrackPlayer: see cHitTrackPlayer.h. The script interpreter is in cHitTrackPlayerVM.size.cpp.
#include "gz/cHitTrackPlayer.h"

#include "audio/cTSAudioSoundManager.h" // cIGZSndCompletionFunctionObject
#include "gz/HitRegisters.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertySet.h"
#include "gz/cHitTrackPlayerServices.h"
#include "gz/cIGZPersistResource.h"

#include <algorithm>
#include <cmath>

void cHitTrackPlayer::CheckLayout()
{
    // The bases lie in their order, each a vtable pointer, so at +0, +4, ... +0x1c. (A base's offset itself is no constant
    // expression: tests/audio_hit_track_player.cpp checks them.)
    static_assert(sizeof(cIHitTrackPlayer) == 4 && sizeof(cIGZSndRegisterSet) == 4 && sizeof(gzsnd::cIGZSnd3D) == 4 &&
                  sizeof(cIGZSnd) == 4 && sizeof(cIGZSndViewUpdateTarget) == 4 && sizeof(cIGZSndUpdateTarget) == 4 &&
                  sizeof(cIGZSndMultipleSources) == 4 && sizeof(gzsnd::cIGZSndCompletionNotification) == 4);
    static_assert(offsetof(cHitTrackPlayer, mName) == 0x20);
    static_assert(offsetof(cHitTrackPlayer, mUnused40) == 0x40);
    static_assert(offsetof(cHitTrackPlayer, mId) == 0x48);
    static_assert(offsetof(cHitTrackPlayer, mWaitTicks) == 0x50);
    static_assert(offsetof(cHitTrackPlayer, mRefCount) == 0x5c);
    static_assert(offsetof(cHitTrackPlayer, mRunning) == 0x64);
    static_assert(offsetof(cHitTrackPlayer, mPaused) == 0x68);
    static_assert(offsetof(cHitTrackPlayer, mProgramCounter) == 0x78);
    static_assert(offsetof(cHitTrackPlayer, mReturnStack) == 0x84);
    static_assert(offsetof(cHitTrackPlayer, mChannelRegisters) == 0x8c);
    static_assert(offsetof(cHitTrackPlayer, mHitMan) == 0x9c);
    static_assert(offsetof(cHitTrackPlayer, mChildren) == 0xa8);
    static_assert(offsetof(cHitTrackPlayer, mEqual) == 0xb0);
    static_assert(offsetof(cHitTrackPlayer, mPropertySets) == 0xb4);
    static_assert(offsetof(cHitTrackPlayer, mDefaultHitList) == 0xc0);
    static_assert(offsetof(cHitTrackPlayer, mSourceIds) == 0xc8);
    static_assert(offsetof(cHitTrackPlayer, mCompletionFunction) == 0xd0);
    static_assert(offsetof(cHitTrackPlayer, mStoppingByFade) == 0xd5);
}

namespace {

// 0x1078628: the property of each register number; 0 where there is none.
constexpr uint32_t kRegisterProperties[] = {
    hit::kArgument0, hit::kArgument1, hit::kArgument2, hit::kArgument3, hit::kArgument4, // 0x00
    hit::kVariable1, hit::kVariable2, hit::kVariable3, hit::kVariable4,                  // 0x05
    hit::kVariable5, hit::kVariable6, hit::kVariable7, hit::kVariable8,                  // 0x09
    0, 0, 0,                                                                             // 0x0d
    hit::kArgumentsType, hit::kTrackDataSource, hit::kPatch, hit::kPriority,             // 0x10
    hit::kVolume, hit::kExternalVolume, hit::kExternalPan, hit::kPitch,                  // 0x14
    hit::kPaused, hit::kFxType, hit::kFxLevel, hit::kDuckPriority,                       // 0x18
    hit::kPlayIn3D, hit::kHeadRelative, hit::kMinDistance, hit::kMaxDistance,          // 0x1c
    hit::kPositionX, hit::kPositionY, hit::kPositionZ, hit::kUnidentified23,             // 0x20
    hit::kUnidentified24, hit::kUnidentified25, hit::kUnidentified26, hit::kFadeDestination, // 0x24
    hit::kFadeRegister, hit::kFadeSpeed, hit::kFadeOn, 0,                                // 0x28
    hit::kIsPlaying, 0, 0, hit::kTarget,                                                 // 0x2c
    hit::kControlGroup, hit::kInterruptible, 0, hit::kLooped,                            // 0x30
    hit::kSourceObject, hit::kUnidentified35, hit::kSemitonesDown, hit::kSemitonesUp,    // 0x34
    hit::kReferenceDistance, hit::kEnvironmentModel, hit::kSubtrack, hit::kUnidentified3b,  // 0x38
    hit::kStartDelay, hit::kFadeInTime, hit::kFadeOutTime, hit::kHitList,                // 0x3c
    hit::kVelocityX, hit::kVelocityY, hit::kVelocityZ, hit::kUnidentified43, // 0x40
    hit::kUnidentified44, hit::kUnidentified45, 0, 0,                                    // 0x44
    0, 0, hit::kDryLevel, hit::kWetLevel,                                                // 0x48
    hit::kLowPass, hit::kHighPass, hit::kPlaybackRate, hit::kExtent,                   // 0x4c
    hit::kPatchHigh, hit::kHitListHigh,                                                  // 0x50
    hit::kVariable1High, hit::kVariable2High, hit::kVariable3High, hit::kVariable4High,  // 0x52
    hit::kVariable5High, hit::kVariable6High, hit::kVariable7High, hit::kVariable8High,  // 0x56
};
static_assert(std::size(kRegisterProperties) == hit::kRegisterCount);

constexpr uint32_t kHitResourceIid = 0x3b93c5e7;     // the HIT manager's resources; their cIGZPersistResource face
constexpr uint32_t kPersistResourceIid = 0x456b8f1d; // cIGZPersistResource
constexpr uint32_t kPropertySetIid = 0xebb10cdd;     // cIGZPropertySetUint32

// Where a track definition's parent is: the resource (this type and group) whose instance the property names.
constexpr uint32_t kParentTrack = 0xff4c97be;
constexpr uint32_t kParentTrackHigh = 0xffff3067;
constexpr uint32_t kTrackResourceType = 0x0b8d821a;
constexpr uint32_t kTrackResourceGroup = 0xfc45caf7;

constexpr uint32_t kUpdatePeriod = 20; // the sound system's update period for a player
constexpr int32_t kTicksPerSecond = 1000;
constexpr uint32_t kFullVolume = 0x400;
constexpr double kSemitone = 1.0594630943592953; // 2 ^ (1 / 12)

// A register number's property; an id that is no register number stays as it is.
uint32_t PropertyOf(uint32_t id)
{
    if (id <= 0xff) {
        if (const uint32_t property = HitRegisterProperty(id)) return property;
    }
    return id;
}

uint64_t WideId(uint32_t low, uint32_t high)
{
    return uint64_t(high) << 32 | low;
}

// The player behind another interface of it, or null.
cRZAutoRefCount<cIHitTrackPlayer> AsTrackPlayer(cIGZUnknown *sound)
{
    cRZAutoRefCount<cIHitTrackPlayer> player;
    sound->QueryInterface(cIHitTrackPlayer::kIid, player.AsPPVoid());
    return player;
}

// `target` as a player, if it is the one made from the resource `id`; otherwise null.
cRZAutoRefCount<cIHitTrackPlayer> TrackPlayerWithId(cIGZUnknown *target, uint32_t id)
{
    cRZAutoRefCount<cIHitTrackPlayer> player = AsTrackPlayer(target);
    if (player) {
        cRZAutoRefCount<cIGZPersistResource> resource;
        if (!player->QueryPropertySet(kPersistResourceIid, resource.AsPPVoid()) || resource->GetInstance() != id)
            player = nullptr;
    }
    return player;
}

} // namespace

uint32_t __cdecl HitRegisterProperty(uint32_t number)
{
    return number < hit::kRegisterCount ? kRegisterProperties[number] : 0;
}

bool __cdecl FinishTrackWithId(cIGZUnknown *target, uint32_t id, void *)
{
    const auto player = TrackPlayerWithId(target, id);
    if (!player) return true;
    player->AsSnd()->Finish();
    return false;
}

bool __cdecl StopTrackWithId(cIGZUnknown *target, uint32_t id, void *)
{
    const auto player = TrackPlayerWithId(target, id);
    if (!player) return true;
    player->AsSnd()->Stop();
    return false;
}

// DEVIATION(init): 0xb334ef leaves +0x6c, the program counter and the loop point as they are; ours clears them (SetTrack
// sets the last two before a script runs, but GetProgramCounter would hand out the garbage).
cHitTrackPlayer::cHitTrackPlayer()
{
    mPropertySets.resize(kPropertySetCount);
    const SoundSystemRef soundSystem;
    mSoundSystem = soundSystem.Get();
    const HitManRef hitMan;
    mHitMan = hitMan.Get();
    const SoundManagerRef soundManager;
    mSoundManager = soundManager.Get();
    ++ts2_rva_10faec4;
}

cHitTrackPlayer::~cHitTrackPlayer() noexcept
{
    if (mCompletionFunction) mCompletionFunction->Release();
    mDefaultHitList = nullptr;
    mHitList = nullptr;
    mChannelRegisters = nullptr;
    mChannel = nullptr;
    --ts2_rva_10faec4;
}

// Written out because cRZString declares no assignment of its own: what the compiler's would do.
cHitTrackPlayer &cHitTrackPlayer::operator=(const cHitTrackPlayer &other)
{
    mName.mString = other.mName.mString;
    mUnused40 = other.mUnused40;
    mUnused44 = other.mUnused44;
    mId = other.mId;
    mLoadCount = other.mLoadCount;
    mWaitTicks = other.mWaitTicks;
    mNoteUpdates = other.mNoteUpdates;
    mUnused58 = other.mUnused58;
    mRefCount = other.mRefCount;
    mUnused60 = other.mUnused60;
    mRunning = other.mRunning;
    mPaused = other.mPaused;
    mUnused6c = other.mUnused6c;
    mPatch = other.mPatch;
    mCodeBase = other.mCodeBase;
    mProgramCounter = other.mProgramCounter;
    mEntryPoint = other.mEntryPoint;
    mLoopPoint = other.mLoopPoint;
    mReturnStack = other.mReturnStack;
    mChannelRegisters = other.mChannelRegisters;
    mChannel = other.mChannel;
    mTarget = other.mTarget;
    mEnvironmentModel = other.mEnvironmentModel;
    mHitMan = other.mHitMan;
    mSoundSystem = other.mSoundSystem;
    mSoundManager = other.mSoundManager;
    mChildren = other.mChildren;
    mEqual = other.mEqual;
    mGreater = other.mGreater;
    mLess = other.mLess;
    mPropertySets = other.mPropertySets;
    mDefaultHitList = other.mDefaultHitList;
    mHitList = other.mHitList;
    mSourceIds = other.mSourceIds;
    mCompletionFunction = other.mCompletionFunction;
    mFailed = other.mFailed;
    mStoppingByFade = other.mStoppingByFade;
    return *this;
}

cIGZSnd *__cdecl cHitTrackPlayer::Create()
{
    return new cHitTrackPlayer;
}

// ORIGINAL-BUG: a player that doesn't have the interface asked for is leaked (0xb2d56f).
bool cHitTrackPlayer::CreateTrackPlayer(uint32_t riid, void **out)
{
    return (new cHitTrackPlayer)->QueryInterface(riid, out);
}

// ---- cIGZUnknown ----

bool cHitTrackPlayer::QueryInterface(uint32_t riid, void **out)
{
    switch (riid) {
    case 0x00000001: // cIGZUnknown
    case cIHitTrackPlayer::kIid: *out = static_cast<cIHitTrackPlayer *>(this); break;
    case cIGZSndRegisterSet::kIid: *out = static_cast<cIGZSndRegisterSet *>(this); break;
    case gzsnd::cIGZSnd3D::kIid: *out = static_cast<gzsnd::cIGZSnd3D *>(this); break;
    case cIGZSnd::kIid: *out = static_cast<cIGZSnd *>(this); break;
    case cIGZSndViewUpdateTarget::kIid: *out = static_cast<cIGZSndViewUpdateTarget *>(this); break;
    case 0x5b34f0af: *out = static_cast<cIGZSndUpdateTarget *>(this); break;
    case cIGZSndMultipleSources::kIid: *out = static_cast<cIGZSndMultipleSources *>(this); break;
    case gzsnd::cIGZSndCompletionNotification::kIid:
        *out = static_cast<gzsnd::cIGZSndCompletionNotification *>(this);
        break;
    default: return false;
    }
    AddRef();
    return true;
}

uint32_t cHitTrackPlayer::AddRef()
{
    return ++mRefCount;
}

uint32_t cHitTrackPlayer::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

// ---- cIHitTrackPlayer ----

cIGZSndMultipleSources *cHitTrackPlayer::GetMultipleSourcesInterface()
{
    return this;
}

// The definition and its parents become the property sets [1] and on; the script, the environment model and the id follow
// from them. DEVIATION(ub-fix): 0xb36c69 writes past the ten sets when a definition has more than eight parents (or is its
// own parent); ours leaves the others out.
bool cHitTrackPlayer::SetPropertySet(cIGZUnknown *definition)
{
    if (mPropertySets[0]) mPropertySets[0]->Clear();
    else mPropertySets[0] = new cGZPropertySetUint32;
    mPropertySets[1] = static_cast<cIGZPropertySetUint32 *>(definition);

    gz::AnyUint32 value(0);
    PropertySetRef set = mPropertySets[1];
    for (size_t i = 2; set->GetPropertyValue(&kParentTrack, &value); ++i) {
        const uint32_t instance = value.mValue;
        uint32_t instanceHigh = 0;
        if (set->HasProperty(&kParentTrackHigh)) {
            set->GetPropertyValue(&kParentTrackHigh, &value);
            instanceHigh = value.mValue;
        }
        if (instance == 0) break;
        const cGZPersistResourceKey key{kTrackResourceType, kTrackResourceGroup, instance, instanceHigh};
        mSoundManager->OpenThroughResources(key, kPropertySetIid, set.AsPPVoid());
        if (!set || i == kPropertySetCount) break;
        mPropertySets[i] = set;
    }

    if (const uint32_t track = GetRegister(hit::kTrackDataSource)) SetTrack(track);
    if (const uint32_t model = GetRegister(hit::kEnvironmentModel)) mEnvironmentModel = mHitMan->GetEnvironmentModel(model);
    cRZAutoRefCount<cIGZPersistResource> resource;
    if (definition->QueryInterface(kHitResourceIid, resource.AsPPVoid())) SetId(resource->GetInstance());
    return true;
}

bool cHitTrackPlayer::QueryPropertySet(uint32_t riid, void **out)
{
    return mPropertySets[1] && mPropertySets[1]->QueryInterface(riid, out);
}

bool cHitTrackPlayer::SetHitList(cIHitList *list)
{
    mDefaultHitList = list;
    return true;
}

// ORIGINAL-BUG: the default list is meant to answer when there is no current one, but the test is the wrong way round
// (0xb359a2): with a default list the answer is false.
// DEVIATION(ub-fix): with neither list 0xb359a2 calls through null; ours answers false.
bool cHitTrackPlayer::QueryHitList(uint32_t riid, void **out)
{
    return mHitList && mHitList->QueryInterface(riid, out);
}

float cHitTrackPlayer::GetLength()
{
    if (!mChannelRegisters) return 0.0f;
    cRZAutoRefCount<cIGZSndDataSourceHolder> holder;
    if (!mChannelRegisters->QueryInterface(cIGZSndDataSourceHolder::kIid, holder.AsPPVoid())) return 0.0f;
    const cRZAutoRefCount<gzsnd::cIGZSndDataSource> source(static_cast<gzsnd::cIGZSndDataSource *>(holder->GetDataSource()));
    if (!source) return 0.0f;
    const gzsnd::SndDataFormat *format = source->GetFormat();
    if (!format || format->mBytesPerSecond == 0) return 0.0f;
    return static_cast<float>(source->GetDataSize()) / static_cast<float>(format->mBytesPerSecond);
}

bool cHitTrackPlayer::ClearRuntimeRegisters()
{
    mPropertySets[0]->Clear();
    return true;
}

void cHitTrackPlayer::Update(uint32_t ticks)
{
    Advance(ticks);
}

bool cHitTrackPlayer::Start()
{
    if (const uint32_t group = GetRegister(hit::kControlGroup)) {
        cIHitControlGroup *controls = GetCachedHitMan()->GetControlGroup(group);
        if (controls && controls->AsSnd()->GetVolume() == 0) return true; // turned off: nothing to play
    }
    if (IsPlaying() && IsPaused()) {
        mPaused = 1;
        return Resume();
    }

    mStoppingByFade = false;
    if (GetRegister(hit::kFadeInTime)) {
        // An interrupted fade ends first; then the volume rises from 0 to what it was.
        if (GetRegister(hit::kFadeOn)) SetRegister(hit::kVolume, GetRegister(hit::kFadeDestination), true);
        SetRegister(hit::kFadeRegister, hit::kVolume, true);
        SetRegister(hit::kFadeDestination, GetRegister(hit::kVolume), true);
        SetRegister(hit::kVolume, 0, true);
        const int32_t distance = static_cast<int32_t>(GetRegister(hit::kFadeDestination)) * kTicksPerSecond;
        SetRegister(hit::kFadeSpeed, distance / static_cast<int32_t>(GetRegister(hit::kFadeInTime)), true);
        if (GetRegister(hit::kFadeSpeed)) SetRegister(hit::kFadeOn, 1, false);
    }

    mPaused = 0;
    SetRegister(hit::kPatch, GetRegister(hit::kPatch), false); // loads it
    UpdateChannel();
    if (!SetRegister(hit::kTrackDataSource, GetRegister(hit::kTrackDataSource), false)) return false; // finds the script

    mProgramCounter = mEntryPoint;
    mLoopPoint = mEntryPoint;
    mHitList = mDefaultHitList;
    if (const uint32_t list = GetRegister(hit::kHitList)) {
        const uint32_t listHigh = HasRegister(hit::kHitListHigh) ? GetRegister(hit::kHitListHigh) : 0;
        const HitManRef hitMan;
        void *found = nullptr;
        if (!hitMan->GetHitList(list, listHigh, cIHitList::kIid, &found)) return false;
        // ORIGINAL-BUG: the list found is written over the default one without giving back the reference just taken
        // (0xb36681), so every start of a track with a list of its own leaks one reference to its default list.
        if (mHitList) mHitList->AddRef();
        *mHitList.AsPPVoid() = found;
    }
    mWaitTicks = GetRegister(hit::kStartDelay);
    ApplyPitch();
    mRunning = true;
    AddRef(); // End gives it back
    SetRegister(hit::kIsPlaying, 1, false);
    return true;
}

void cHitTrackPlayer::SetFailed()
{
    mFailed = true;
}

bool cHitTrackPlayer::SingleStep()
{
    if (!IsPlaying()) Start();
    Pause(0);
    return ExecuteInstruction();
}

bool cHitTrackPlayer::GetProgramCounter(const uint8_t **out)
{
    *out = IsPlaying() ? mProgramCounter : mEntryPoint;
    return true;
}

void cHitTrackPlayer::Advance(uint32_t ticks)
{
    constexpr int kInstructionLimit = 100;
    if (mPaused) return;

    for (auto child = mChildren.begin(); child != mChildren.end();) {
        if ((*child)->IsPlaying()) ++child;
        else child = mChildren.erase(child);
    }
    if (!mRunning && mChildren.empty()) {
        Finish();
        return;
    }

    if (GetRegister(hit::kFadeOn)) AdvanceFade(ticks);
    if (mStoppingByFade && !GetRegister(hit::kFadeOn)) {
        mStoppingByFade = false;
        Finish();
        return;
    }

    if (mWaitTicks) mWaitTicks -= std::min(static_cast<int32_t>(ticks), mWaitTicks);
    // ORIGINAL-BUG: a script that never waits is reported after 100 instructions, and again for every one that follows, but
    // it is not stopped (0xb36010): the game hangs in this loop.
    for (int executed = 0; !mPaused && mRunning && mWaitTicks == 0; ++executed) {
        try {
            if (!ExecuteInstruction()) SetFailed();
        } catch (...) {
            ReportError("Unknown exception while executing instruction");
        }
        if (executed > kInstructionLimit) ReportError("Too many instructions executed without wait (infinite loop?)");
    }

    if (mNoteUpdates && --mNoteUpdates == 0) StopChannel();
}

// Moves the fade's register towards its destination, whatever the sign of the speed.
void cHitTrackPlayer::AdvanceFade(uint32_t ticks)
{
    const uint32_t faded = GetRegister(hit::kFadeRegister);
    int32_t value = static_cast<int32_t>(GetRegister(faded));
    const int32_t destination = static_cast<int32_t>(GetRegister(hit::kFadeDestination));
    int32_t speed = static_cast<int32_t>(GetRegister(hit::kFadeSpeed));
    if (speed == 0) SetRegister(hit::kFadeOn, 0, false);
    if ((value < destination) != (speed > 0)) speed = -speed;
    value += speed * static_cast<int32_t>(ticks) / kTicksPerSecond;
    if ((speed > 0 && value > destination) || (speed < 0 && value < destination)) {
        value = destination;
        SetRegister(hit::kFadeOn, 0, false);
    }
    SetRegister(faded, value, false);
}

bool cHitTrackPlayer::UnidentifiedSlot25(uint32_t, uint32_t)
{
    IsPlaying();
    return false;
}

bool cHitTrackPlayer::SetTrack(uint32_t id)
{
    const HitManRef hitMan;
    cIHitTrackDataBlock *block = nullptr;
    int32_t offset = 0;
    if (!hitMan->FindTrack(id, &block, &offset)) return false;
    mCodeBase = block->GetBase();
    mProgramCounter = mCodeBase + offset;
    mEntryPoint = mProgramCounter;
    mLoopPoint = mProgramCounter;
    return true;
}

bool cHitTrackPlayer::FinishChannel()
{
    if (mChannelRegisters && mChannel->IsPlaying()) mChannel->Finish();
    return true;
}

bool cHitTrackPlayer::SetFxType(uint32_t type)
{
    return SetRegister(hit::kRegFxType, type, false);
}

bool cHitTrackPlayer::SetFxLevel(uint32_t level)
{
    return SetRegister(hit::kRegFxLevel, level, false);
}

bool cHitTrackPlayer::SetPitchRegister(uint32_t pitch)
{
    return SetRegister(hit::kRegPitch, pitch, false);
}

// What a register's new value means for the channel. False only when the script it names is not found.
bool cHitTrackPlayer::OnRegisterChanged(uint32_t property)
{
    switch (property) {
    // The channel gets the same value, as a float...
    case hit::kDryLevel:
    case hit::kWetLevel:
    case hit::kPlaybackRate:
    case hit::kExtent:
    case hit::kExtentWidth:
    case hit::kExtentHeight:
    case hit::kExtentScaled:
    case hit::kPitchScale:
        if (mChannelRegisters) mChannelRegisters->SetRegisterFloat(property, GetRegisterFloat(property), false);
        break;
    // ... or as a word.
    case hit::kPriority:
    case hit::kFxType:
    case hit::kFxLevel:
    case hit::kUnidentified26:
    case hit::kLooped:
    case hit::kFadeInTime:
    case hit::kFadeOutTime:
    case hit::kLowPass:
    case hit::kHighPass:
        if (mChannelRegisters) mChannelRegisters->SetRegister(property, GetRegister(property), false);
        break;
    // The environment model works the channel's values out from these.
    case hit::kVolume:
    case hit::kExternalVolume:
    case hit::kExternalPan:
    case hit::kMinDistance:
    case hit::kMaxDistance:
    case hit::kPositionX:
    case hit::kPositionY:
    case hit::kPositionZ:
    case hit::kReferenceDistance:
    case hit::kVelocityX:
    case hit::kVelocityY:
    case hit::kVelocityZ:
    case hit::kUnidentified43:
    case hit::kUnidentified44:
    case hit::kUnidentified45: UpdateChannel(); break;
    case hit::kFadeDestination:
        if (GetRegister(property)) mStoppingByFade = false; // a fade to somewhere else than silence
        break;
    case hit::kPitch: ApplyPitch(); break;
    case hit::kTrackDataSource: return SetTrack(GetRegister(property));
    case hit::kPatch: LoadPatch(); break;
    case hit::kPaused:
        if (mChannelRegisters) {
            if (GetRegister(property)) mChannel->Pause(0);
            else mChannel->Resume();
        }
        break;
    case hit::kTarget: SelectTarget(); break;
    }
    return true;
}

// The child whose id the target register holds becomes the one the script's "set local target" writes to.
// ORIGINAL-BUG: the child is asked for a property set (0xb35dcb), but used as a register set. No track player answers that
// interface, so a target is never found and the script's writes to it are dropped.
void cHitTrackPlayer::SelectTarget()
{
    mTarget = nullptr;
    const uint32_t id = GetRegister(hit::kTarget);
    if (id == 0) return;
    const auto child = std::find_if(mChildren.begin(), mChildren.end(), [id](const auto &snd) { return snd->GetId() == id; });
    if (child == mChildren.end()) return;
    if (!(*child)->QueryInterface(kPropertySetIid, mTarget.AsPPVoid()))
        ReportError("Attempt to set target to object with no register interface");
}

// ---- cIGZSndRegisterSet ----

// Stores `value` in the player's own set, and `word` in every child whose definition does not set the property itself.
template <class AnyValue>
void cHitTrackPlayer::StoreInOwnAndChildren(uint32_t id, AnyValue value, uint32_t word, bool quiet)
{
    const PropertySetRef own = mPropertySets[0];
    own->SetProperty(&id, &value);
    for (const auto &child : mChildren) {
        const auto player = AsTrackPlayer(child.Get());
        if (!player) continue;
        PropertySetRef definition;
        player->QueryPropertySet(kPropertySetIid, definition.AsPPVoid());
        if (definition && !definition->HasProperty(&id)) player->GetRegisterSet()->SetRegister(id, word, quiet);
    }
}

bool cHitTrackPlayer::SetRegister(uint32_t id, uint32_t value, bool quiet)
{
    id = PropertyOf(id);
    CompareValues(value, 0);
    StoreInOwnAndChildren(id, gz::AnyUint32(value), value, quiet);
    return quiet || OnRegisterChanged(id);
}

uint32_t cHitTrackPlayer::GetRegister(uint32_t id)
{
    id = PropertyOf(id);
    gz::AnyUint32 value(0);
    for (const PropertySetRef &set : mPropertySets)
        if (set && set->GetPropertyValue(&id, &value)) return value.mValue;
    return 0;
}

void cHitTrackPlayer::NotifyRegisterChanged(uint32_t id, bool quiet)
{
    id = PropertyOf(id);
    for (const auto &child : mChildren)
        if (const auto player = AsTrackPlayer(child.Get())) player->GetRegisterSet()->NotifyRegisterChanged(id, false);
    if (!quiet) OnRegisterChanged(id);
}

bool cHitTrackPlayer::HasRegister(uint32_t id)
{
    id = PropertyOf(id);
    return mPropertySets[0]->HasProperty(&id) || mPropertySets[1]->HasProperty(&id);
}

// The float forms take property ids only: a register number is not looked up.
bool cHitTrackPlayer::SetRegisterFloat(uint32_t id, float value, bool quiet)
{
    CompareFloats(value, 0.0f);
    StoreInOwnAndChildren(id, gz::AnyFloat32(value), static_cast<int32_t>(value), quiet);
    return quiet || OnRegisterChanged(id);
}

float cHitTrackPlayer::GetRegisterFloat(uint32_t id)
{
    gz::AnyFloat32 value(0.0f);
    for (const PropertySetRef &set : mPropertySets)
        if (set && set->GetPropertyValue(&id, &value)) return value.mValue;
    return 0.0f;
}

void cHitTrackPlayer::CompareValues(int32_t a, int32_t b)
{
    mEqual = a == b;
    mGreater = a > b;
    mLess = a < b;
}

void cHitTrackPlayer::CompareFloats(float a, float b)
{
    mEqual = a == b;
    mGreater = a > b;
    mLess = a < b;
}

// ---- cIGZSnd3D ----

void cHitTrackPlayer::GetPosition(float *x, float *y, float *z)
{
    *x = static_cast<float>(static_cast<int32_t>(GetRegister(hit::kPositionX)));
    *y = static_cast<float>(static_cast<int32_t>(GetRegister(hit::kPositionY)));
    *z = static_cast<float>(static_cast<int32_t>(GetRegister(hit::kPositionZ)));
}

bool cHitTrackPlayer::SetPosition(float x, float y, float z)
{
    SetRegister(hit::kPositionX, static_cast<int32_t>(x), false);
    SetRegister(hit::kPositionY, static_cast<int32_t>(y), false);
    SetRegister(hit::kPositionZ, static_cast<int32_t>(z), false);
    return SetRegister(hit::kPlayIn3D, 0, false);
}

// ---- cIGZSnd ----

bool cHitTrackPlayer::Shutdown()
{
    if (mChannel) mChannel->Shutdown();
    mChannelRegisters = nullptr;
    mChannel = nullptr;
    return true;
}

bool cHitTrackPlayer::UnidentifiedSlot5(uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    if (IsPlaying()) {
        if (!GetRegister(hit::kInterruptible)) return true;
        Finish();
    }
    SetRegister(hit::kArgument0, a, true);
    SetRegister(hit::kArgument1, b, true);
    SetRegister(hit::kArgument2, c, true);
    SetRegister(hit::kArgument3, d, true);
    switch (GetRegister(hit::kArgumentsType)) {
    case hit::kVolumePan:
        SetRegister(hit::kExternalVolume, a, true);
        SetRegister(hit::kExternalPan, b, true);
        break;
    case hit::kObject: SetRegister(hit::kSourceObject, a, true); break;
    case hit::kObjectVolumePan:
        SetRegister(hit::kSourceObject, a, true);
        SetRegister(hit::kExternalVolume, b, true);
        SetRegister(hit::kExternalPan, c, true);
        break;
    case hit::kPosition:
        SetRegister(hit::kPositionX, a, true);
        SetRegister(hit::kPositionY, b, true);
        SetRegister(hit::kPositionZ, c, true);
        break;
    case hit::kObjectPosition:
        SetRegister(hit::kSourceObject, a, true);
        SetRegister(hit::kPositionX, b, true);
        SetRegister(hit::kPositionY, c, true);
        SetRegister(hit::kPositionZ, d, true);
        break;
    }

    const bool started = Start();
    if (uint32_t subtrack = GetRegister(hit::kSubtrack)) {
        // ORIGINAL-BUG: a high word replaces the subtrack's id instead of going with it (0xb3646a), and the high word that
        // is played is always 0.
        if (HasRegister(hit::kPatchHigh)) subtrack = GetRegister(hit::kPatchHigh);
        PlayTrack(subtrack, 0);
    }
    return started && Resume();
}

// ORIGINAL-BUG: only the first argument goes on (0xb3648b), so a track whose arguments are a volume and a pan plays with
// the pan 0.
bool cHitTrackPlayer::Play(uint32_t volume, uint32_t, uint32_t)
{
    return UnidentifiedSlot5(volume, 0, 0, 0);
}

bool cHitTrackPlayer::IsPlaying()
{
    return mRunning || std::any_of(mChildren.begin(), mChildren.end(), [](const auto &child) { return child->IsPlaying(); });
}

bool cHitTrackPlayer::Stop()
{
    for (const auto &child : mChildren) child->Stop();
    if (!IsPlaying()) return true;
    if (mChannelRegisters && mChannel->IsPlaying() && !mChannel->IsPaused() && GetRegister(hit::kFadeOutTime) &&
        !GetRegister(hit::kFadeOn)) {
        SetRegister(hit::kFadeRegister, hit::kVolume, true);
        SetRegister(hit::kFadeDestination, 0, true);
        const uint32_t time = GetRegister(hit::kFadeOutTime);
        SetRegister(hit::kFadeSpeed, GetRegister(hit::kVolume) * kTicksPerSecond / time, true);
        if (GetRegister(hit::kFadeSpeed)) SetRegister(hit::kFadeOn, 1, false);
        mStoppingByFade = true;
    } else {
        Finish();
    }
    return true;
}

bool cHitTrackPlayer::Finish()
{
    while (!mChildren.empty()) {
        mChildren.front()->Finish();
        mChildren.pop_front();
    }
    StopChannel();
    if (mChannelRegisters) mChannel->Finish();
    SetRegister(hit::kFadeOn, 0, false);
    mStoppingByFade = false;
    mTarget = nullptr;
    mProgramCounter = mEntryPoint;
    mWaitTicks = 0;

    AddRef(); // the sound system or the running script may hold the last reference
    GetCachedSoundSystem()->RemoveUpdateTarget(this);
    mReturnStack.clear();
    GetCachedHitMan()->Duck(this, 0);
    if (mCompletionFunction) mCompletionFunction->OnSoundComplete(static_cast<cIGZSnd *>(this));
    SetRegister(hit::kIsPlaying, 0, false);
    End();
    Release();
    return true;
}

bool cHitTrackPlayer::Load()
{
    if (++mLoadCount == 1 && mChannelRegisters) mChannel->Load();
    return true;
}

bool cHitTrackPlayer::Unload()
{
    if (--mLoadCount == 0 && mChannelRegisters) mChannel->Unload();
    return true;
}

bool cHitTrackPlayer::IsLoaded()
{
    return mLoadCount != 0;
}

// The script always pauses; the note that sounds only when asked.
bool cHitTrackPlayer::Pause(uint32_t pauseChannel)
{
    mPaused = 1;
    for (const auto &child : mChildren) child->Pause(pauseChannel);
    if (IsPlaying()) {
        if (static_cast<uint8_t>(pauseChannel) && mChannelRegisters) mChannel->Pause(pauseChannel);
        GetCachedSoundSystem()->RemoveUpdateTarget(this);
    }
    return true;
}

bool cHitTrackPlayer::Resume()
{
    const cRZAutoRefCount<cIHitTrackPlayer> keepAlive(this);
    mPaused = 0;
    for (const auto &child : mChildren) child->Resume();
    if (mChannelRegisters && mChannel->IsPaused()) mChannel->Resume();
    Advance(0);
    if (IsPlaying()) GetCachedSoundSystem()->AddUpdateTarget(this, kUpdatePeriod);
    return !HasFailed();
}

bool cHitTrackPlayer::IsPaused()
{
    return mPaused != 0;
}

uint32_t cHitTrackPlayer::GetVolume()
{
    return GetRegister(hit::kRegExternalVolume);
}

bool cHitTrackPlayer::SetVolume(uint32_t volume)
{
    return SetRegister(hit::kRegExternalVolume, volume, false);
}

bool cHitTrackPlayer::IsFading()
{
    return GetRegister(hit::kRegFadeOn) != 0;
}

uint32_t cHitTrackPlayer::GetPan()
{
    return GetRegister(hit::kRegExternalPan);
}

bool cHitTrackPlayer::SetPan(uint32_t pan)
{
    return SetRegister(hit::kRegExternalPan, pan, false);
}

uint32_t cHitTrackPlayer::UnidentifiedSlot26()
{
    return GetRegister(hit::kRegPitch);
}

bool cHitTrackPlayer::SetPitch(uint32_t pitch)
{
    SetRegister(hit::kPitch, pitch, false);
    return !mChannelRegisters || mChannelRegisters->SetRegister(hit::kPitch, pitch, false);
}

uint32_t cHitTrackPlayer::UnidentifiedSlot28()
{
    return GetRegister(hit::kRegUnidentified49);
}

uint32_t cHitTrackPlayer::UnidentifiedSlot31()
{
    return GetRegister(hit::kRegPriority);
}

void cHitTrackPlayer::UnidentifiedSlot32(uint32_t priority)
{
    SetRegister(hit::kRegPriority, priority, false);
}

// cIGZSnd declares the arguments of slots 33 and 34 as words until a lane types them for every sound class: they are the
// const cIGZString & and the cIGZString & the callers hand over.
bool cHitTrackPlayer::UnidentifiedSlot33(uint32_t name)
{
    mName.Copy(*reinterpret_cast<const cIGZString *>(name));
    return true;
}

bool cHitTrackPlayer::UnidentifiedSlot34(int32_t *name)
{
    reinterpret_cast<cIGZString *>(name)->Copy(mName);
    return true;
}

// ---- cIGZSndViewUpdateTarget ----

bool cHitTrackPlayer::UpdateForView()
{
    return UpdateChannel();
}

// ---- cIGZSndMultipleSources ----

cIGZSndMultipleSources::SourceIdSet cHitTrackPlayer::GetSources()
{
    return mSourceIds;
}

// ORIGINAL-BUG: the test is the wrong way round (0xb33827): an id is only inserted when it is there already, so no source
// is ever added.
bool cHitTrackPlayer::AddSource(uint32_t id)
{
    if (mSourceIds.find(id) != mSourceIds.end()) mSourceIds.insert(id);
    return UpdateSources();
}

bool cHitTrackPlayer::RemoveSource(uint32_t id)
{
    const auto source = mSourceIds.find(id);
    if (source == mSourceIds.end()) return false;
    mSourceIds.erase(source);
    return UpdateSources();
}

bool cHitTrackPlayer::ClearSources()
{
    mSourceIds.clear();
    return UpdateSources();
}

bool cHitTrackPlayer::UpdateSources()
{
    UpdateChannel();
    return true;
}

// ---- cIGZSndCompletionNotification ----

bool cHitTrackPlayer::SetCompletionFunction(cIGZSndCompletionFunctionObject *function)
{
    if (mCompletionFunction) mCompletionFunction->Release();
    mCompletionFunction = function;
    if (mCompletionFunction) mCompletionFunction->AddRef();
    return true;
}

bool cHitTrackPlayer::ClearCompletionFunction()
{
    if (mCompletionFunction) {
        mCompletionFunction->Release();
        mCompletionFunction = nullptr;
    }
    return true;
}

// ---- the channel ----

bool cHitTrackPlayer::PlayNote(uint32_t)
{
    if (!mChannelRegisters) {
        ReportError("Attempt to play note with no channel");
        return false;
    }
    LoadPatch();
    const bool playing = mChannel->Play(kFullVolume, 0, 1);
    UpdateChannel();
    ApplyPitch();
    return playing;
}

bool cHitTrackPlayer::StopChannel()
{
    return mChannelRegisters && mChannel->Stop();
}

// Makes the channel for the patch the registers name, unless it is the one there already.
bool cHitTrackPlayer::LoadPatch()
{
    const uint32_t patch = GetRegister(hit::kPatch);
    const uint32_t patchHigh = GetRegister(hit::kPatchHigh);
    const uint32_t own = GetRegister(hit::kOwnSound);
    const uint32_t ownHigh = GetRegister(hit::kOwnSoundHigh);
    if (own && patch == own && patchHigh == ownHigh) {
        ReportError("Recursive sound id");
        return false;
    }
    if (patch != mPatch) {
        mChannelRegisters = nullptr;
        mChannel = nullptr;
        mPatch = patch;
    }
    if (!mChannelRegisters && patch &&
        !mSoundManager->CreateObject(WideId(patch, patchHigh), 0, 0, cIGZSndRegisterSet::kIid, mChannelRegisters.AsPPVoid())) {
        ReportError("Sample file not found");
        return false;
    }
    if (mChannelRegisters) {
        mChannelRegisters->QueryInterface(cIGZSnd::kIid, mChannel.AsPPVoid());
        if (const uint32_t model = GetRegister(hit::kEnvironmentModel)) {
            mEnvironmentModel = mHitMan->GetEnvironmentModel(model);
            if (mEnvironmentModel) mEnvironmentModel->Initialize(this, mChannelRegisters.Get());
        }
        mChannelRegisters->SetRegister(hit::kLooped, GetRegister(hit::kLooped), false);
    }
    UpdateChannel();
    ApplyPitch();
    return true;
}

double __cdecl cHitTrackPlayer::Power(double base, int exponent)
{
    return std::pow(base, static_cast<double>(exponent));
}

// The channel's pitch: the track's, moved by a random part of its range in semitones. A track without one takes the
// patch's.
bool cHitTrackPlayer::ApplyPitch()
{
    if (!mChannelRegisters) return false;
    cRZAutoRefCount<cIGZSnd> channel;
    mChannelRegisters->QueryInterface(cIGZSnd::kIid, channel.AsPPVoid());
    if (!channel->IsLoaded()) return false;

    if (!HasRegister(hit::kPitch)) {
        constexpr uint32_t kPitchKey = hit::kPitch;
        gz::AnyUint32 pitch(channel->UnidentifiedSlot28());
        PropertySetRef definition;
        if (QueryPropertySet(kPropertySetIid, definition.AsPPVoid())) definition->GetPropertyValue(&kPitchKey, &pitch);
        SetRegister(hit::kPitch, pitch.mValue, false);
    }

    const int32_t down = static_cast<int32_t>(GetRegister(hit::kSemitonesDown));
    const int32_t up = static_cast<int32_t>(GetRegister(hit::kSemitonesUp));
    uint32_t pitch = GetRegister(hit::kPitch);
    if (down || up) {
        const double middle = static_cast<int32_t>(pitch);
        const double low = down ? Power(kSemitone, down) * middle : middle;
        const double high = up ? Power(kSemitone, up) * middle : middle;
        pitch = GetCachedHitMan()->Random(static_cast<int32_t>(high), static_cast<int32_t>(low));
        SetRegister(hit::kPitch, pitch, true);
    }
    mChannelRegisters->SetRegister(hit::kPitch, pitch, false);
    if (HasRegister(hit::kPitchScale)) OnRegisterChanged(hit::kPitchScale);
    if (HasRegister(hit::kPlaybackRate)) OnRegisterChanged(hit::kPlaybackRate);
    return true;
}

bool cHitTrackPlayer::UpdateChannel()
{
    if (!mChannelRegisters || !mEnvironmentModel) return false;
    mEnvironmentModel->Update(this, mChannelRegisters.Get());
    return true;
}

// Starts another track as a child, with this one's registers where the child has no value of its own.
bool cHitTrackPlayer::PlayTrack(uint32_t idLow, uint32_t idHigh)
{
    cRZAutoRefCount<cIGZSnd> child;
    GetCachedSoundManager()->CreateObject(WideId(idLow, idHigh), 0, 0, cIGZSnd::kIid, child.AsPPVoid());
    if (!child) return false;
    mChildren.push_back(child);

    const PropertySetRef own = mPropertySets[0];
    cRZAutoRefCount<cIGZSndRegisterSet> registers;
    if (child->QueryInterface(cIGZSndRegisterSet::kIid, registers.AsPPVoid())) {
        uint32_t property = 0;
        void *value = nullptr;
        for (bool more = own->GetFirst(&property, &value); more; more = own->GetNext(&property, &value))
            if (!registers->HasRegister(property))
                registers->SetRegister(property, static_cast<const gz::AnyUint32 *>(value)->mValue, true);
    }

    const uint32_t a = GetRegister(hit::kArgument0);
    const uint32_t b = GetRegister(hit::kArgument1);
    const uint32_t c = GetRegister(hit::kArgument2);
    const uint32_t d = GetRegister(hit::kArgument3);
    child->UnidentifiedSlot5(a, b, c, d);
    return true;
}
