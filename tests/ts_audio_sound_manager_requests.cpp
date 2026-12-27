// Differential tests for cTSAudioSoundManager's request workers and the renderer's event handlers (lane 261224l,
// src/audio/cTSAudioSoundManagerRequests.cpp).
//
// SoundRequests_Run: the originals 0x21b370..0x2222ec against ours on managers built by our constructor on both sides (the
// workers reach the manager's own slots through its vtable only, so both sides share them), with up to six sounds
// (FakeSound: every slot that changes a sound records its call, with the manager's walk depth; the
// questions, which change nothing, are not logged: their order and number are the compiler's) and random operations: a
// worker, or a handler with an event of ours carrying the arguments. No worker is stood in for, so each side runs its own
// down to the sounds, the renderer, the voice service and the message server (recording fakes). Stood in for on both
// sides: rand (0x83c90a), the message server getter 0x9c5a89, GetSoundName (slot 60: fixed names by id, footsteps among
// them), the log line. Compared after each operation: the answer, the log, the manager's fields, maps and lists (in order),
// each sound's state and count.
// Narrowings: a sound category is 0..8 (the count tables have nine entries: 0x2214fd and 0x21dc6e index them unchecked);
// CreateSoundOfClass' new sound has an emitter once CreateSound succeeds (0x21d4b4 calls through it unchecked); the
// performance level is 0..2 (0x21ff2c indexes the three timer periods unchecked); sounds' names have no '%' (0x221b12
// passes the made-up text as the log line's format: a '%' would read arguments nobody passed); a kept looping sound that
// can't be initialized or played stops being kept after four tries (0x221e48 calls StopSound again without end). The
// sounds' reference counts are compared after an operation, not within it: ours holds a sound where 0x2209f1 does not. 0x22001a,
// 0x22011e and 0x220828 read a bool argument's low byte only (0x22001a: mov dl, byte ptr [esp + 8]): the upper bytes the
// callers pass are not compared.
//
// SoundRequests_NameMaps: LoadNameMaps 0x21ea18 on real lookup.txt files in a temporary folder.
// SoundRequests_FileName: FindFileName 0x21fd55. SoundRequests_MissingSound: ShowMissingSound 0x21d654.
// The event registry 0x21b370 with its registrar: tests/gz_behavior_registry.cpp.
#include "difftest.h"
#include "impfx.h"
#include "ts_audio_sound_manager_fx.h"
#include "wide_file_functions.h"

#include "app/AppInit.h"
#include "audio/cTSAudioSoundInstance.h"
#include "gz/cGZEventReflector.h"
#include "gz/cGZPropertySet.h"
#include "gz/cHitTrackPlayerServices.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPersistDBSegmentDirectoryFiles.h"
#include "rz/RZMessageServer.h"
#include "sg/SGUtilities.h"
#include "ts/cTSCatalog.h"

#include <bitset>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace audioreq_test {
using namespace audiosnd_fx;
using Sound = cITSAudioSoundInstance;
using Vec3 = Sound::Vec3;

enum : unsigned { kCom = 0, kRenderer, kVoice, kServer, kEmitter, kObject, kFace, kDefinition, kApp };

constexpr uint32_t kSoundTag = 0x7b000000;
constexpr uint32_t kListed = 6; // sounds the manager may start with
constexpr uint32_t kSounds = 16; // and those GetClassObject hands out

Mgr *gMgr;
bool gOurs;
// For the two members that read nothing of the manager.
struct NoManager {
    alignas(Mgr) uint8_t memory[sizeof(Mgr)];
    Mgr &Get() { return *static_cast<Mgr *>(static_cast<void *>(memory)); }
} gNoManager;
difftest::Context *gCtx;

struct SoundData {
    uint32_t idLow, idHigh, instance, user, category, start, end, playLow, playHigh, priority, nextPriority;
    float min, max, extent, duration;
    std::bitset<16> flags;
    std::map<uint32_t, uint32_t> props;
    bool playing, paused, silenced, initOk, playOk, createOk, definitionOk, children, emitter, answer;
    int master, inits;
};

void LogVec(const void *v)
{
    for (int i = 0; i < 3; ++i) Ev(Word(v, 4 * i));
}

struct FakeSound final : Sound {
    uint32_t id = 0;
    int32_t refs = 0;
    SoundData d;

    template <class... A> void Call(unsigned slot, A... a)
    {
        Ev(0x50d00000 | slot);
        Ev(id);
        Ev(gMgr->mUpdateSoundsDepth);
        Ev(uint32_t(gMgr->mSoundsById.size()));
        Ev(uint32_t(gMgr->mSounds.size()));
        (Ev(a), ...);
    }
    // The questions change nothing and are not logged.
    bool QueryInterface(uint32_t, void **) override { std::abort(); }
    uint32_t AddRef() override { return uint32_t(++refs); }
    uint32_t Release() override
    {
        if (--refs == 0) Call(2);
        return uint32_t(refs);
    }
    void SetSoundManager(cITSAudioSoundManager *manager) override { Call(3, manager == gMgr); }
    bool Init() override
    {
        // A kept loop that never starts recurses without end in both: not kept any more after a few tries.
        if (++d.inits == 4) d.props.erase(0xfffbd55d);
        return Call(4), d.initOk;
    }
    bool Shutdown() override { return Call(5), d.answer; }
    void SetSoundIdLow(uint32_t v) override { Call(6, v), d.idLow = v; }
    void SetSoundIdHigh(uint32_t v) override { Call(7, v), d.idHigh = v; }
    void SetInstanceId(uint32_t v) override { Call(8, v), d.instance = v; }
    void SetMinDistance(float v) override { Call(9, Bits(v)), d.min = v; }
    void SetMaxDistance(float v) override { Call(10, Bits(v)), d.max = v; }
    void SetStartTime(uint32_t v) override { Call(11, v), d.start = v; }
    void SetEndTime(uint32_t v) override { Call(12, v), d.end = v; }
    void SetCategory(uint32_t v) override { Call(13, v), d.category = v; }
    void SetUserData(uint32_t v) override { Call(14, v), d.user = v; }
    void SetExtent(float v) override { Call(15, Bits(v)), d.extent = v; }
    void SetUint32Property(uint32_t key, uint32_t v, bool quiet) override { Call(16, key, v, quiet), d.props[key] = v; }
    void SetFloatProperty(uint32_t key, float v, bool quiet) override { Call(17, key, Bits(v), quiet), d.props[key] = Bits(v); }
    void SetPosition(const Vec3 *v) override { Call(18), LogVec(v); }
    void SetDirection(const Vec3 *v) override { Call(19), LogVec(v); }
    void SetVolume(float v, float fade) override { Call(20, Bits(v), Bits(fade)); }
    void FadeVolumeTo(float v, uint32_t ms) override { Call(21, Bits(v), ms); }
    void FadeVolume(float a, float b, uint32_t ms) override { Call(22, Bits(a), Bits(b), ms); }
    void SetLowPassLevel(float v) override { Call(23, Bits(v)); }
    void SetHighPassLevel(float v) override { Call(24, Bits(v)); }
    void SetRoom(uint32_t room, uint32_t level) override { Call(25, room, level); }
    void SetOnListenerLevel(bool on) override { Call(26, on); }
    void SetPlaylist(cITSAudioSoundPlaylist *v) override { Call(27, svcfx::Norm(P(v))); }
    void SetDataSource(cIGZSndDataSource *v) override { Call(28, svcfx::Norm(P(v))); }
    void SetPitch(uint32_t v) override { Call(29, v); }
    uint32_t GetSoundIdLow() override { return d.idLow; }
    uint32_t GetSoundIdHigh() override { return d.idHigh; }
    uint32_t GetInstanceId() override { return d.instance; }
    uint32_t GetUserData() override { return d.user; }
    uint32_t GetStartTime() override { return d.start; }
    uint32_t GetEndTime() override { return d.end; }
    uint32_t GetCategory() override { return d.category; }
    float GetExtent() override { return d.extent; }
    uint32_t GetPlayingSoundIdLow() override { return d.playLow; }
    uint32_t GetPlayingSoundIdHigh() override { return d.playHigh; }
    float GetMinDistance() override { return d.min; }
    float GetMaxDistance() override { return d.max; }
    uint32_t Prop(uint32_t key)
    {
        const auto it = d.props.find(key);
        return it == d.props.end() ? 0 : it->second;
    }
    uint32_t GetUint32Property(uint32_t key) override { return Prop(key); }
    float GetFloatProperty(uint32_t key) override { return Float(Prop(key)); }
    bool HasProperty(uint32_t key) override { return d.props.contains(key); }
    void GetPosition(Vec3 *) override { }
    void GetDirection(Vec3 *) override { }
    float GetVolume() override { return 1.0f; }
    float GetCategoryVolume() override { return 1.0f; }
    bool IsOnListenerLevel() override { return false; }
    bool IsOutside() override { return false; }
    Vec3 GetOwnPosition() override { return Vec3{}; }
    Vec3 GetOwnDirection() override { return Vec3{}; }
    float GetLowPass() override { return 1.0f; }
    float GetHighPass() override { return 1.0f; }
    float GetDryLevel() override { return 1.0f; }
    float GetWetLevel() override { return 1.0f; }
    bool HasFlag(uint32_t flag) override { return d.flags.test(flag); }
    void SetFlag(uint32_t flag) override { Call(58, flag), d.flags.set(flag); }
    void ClearFlag(uint32_t flag) override { Call(59, flag), d.flags.reset(flag); }
    bool Play() override { return Call(60), d.playing = d.playOk; }
    bool Stop(bool now) override { return Call(61, now), d.playing = false, d.answer; }
    bool IsPlaying() override { return d.playing; }
    uint32_t Pause(uint32_t reason, float fade) override { return Call(63, reason, Bits(fade)), d.paused = true, 1; }
    uint32_t Resume(uint32_t reason, float fade) override { return Call(64, reason, Bits(fade)), d.paused = !d.answer, 0; }
    bool IsPaused(uint32_t reason) override { return reason == cTSAudioSoundInstance::kPausedForAnyReason ? d.paused : !d.paused; }
    bool IsOutOfRange() override { return false; }
    bool IsSilencedByGameSpeed() override { return d.silenced; }
    bool SetDefinition(cIGZUnknown *definition) override { return Call(68, svcfx::Norm(P(definition))), d.definitionOk; }
    bool CreateSound(uint32_t classId) override { return Call(69, classId), d.createOk; }
    bool HasChildren() override { return d.children; }
    Sound *GetMaster() override;
    void SetMaster(Sound *) override { Call(72); }
    bool AddChild(Sound *child) override { return Call(73, static_cast<FakeSound *>(child)->id), true; }
    bool RemoveChild(Sound *child) override { return Call(74, static_cast<FakeSound *>(child)->id), true; }
    void HandOverToFirstChild() override { Call(75); }
    void StopChildren(bool now) override { Call(76, now); }
    void TakeOver(Sound *) override { Call(77); }
    ChildList *GetChildren() override { return nullptr; }
    cIGZSnd *GetSound() override { return nullptr; }
    cIGZPropertySetUint32 *GetDefinition() override { return nullptr; }
    cIGZPropertySetUint32 *GetOwnProperties() override { return nullptr; }
    cIGZSnd *GetSoundEmitter() override { return d.emitter ? reinterpret_cast<cIGZSnd *>(&F(kEmitter)) : nullptr; }
    void Update(uint32_t elapsed) override { Call(83, elapsed); }
    bool SetCompletionNotify(bool notify) override { return Call(84, notify), true; }
    uint32_t GetTimeLeft() override { return 0; }
    float GetDuration() override { return d.duration; }
    void UpdatePriority(uint32_t elapsed) override { Call(87, elapsed), d.priority = d.nextPriority; }
    uint32_t GetPriority() override { return d.priority; }
    void PostStopEvent(bool now) override { Call(89, now); }
};

FakeSound gSounds[kSounds];
uint32_t gNextSound;
Sound *FakeSound::GetMaster() { return d.master < 0 ? nullptr : &gSounds[d.master]; }

// ---- the world ----

constexpr uint32_t kKeep = 0xfffbd55d, kLoop = 0xfff7b8df, k3D = 0xffcc156f, kRetrigger = 0xff303b1b, kChance = 0xffe1cf85,
                   kExtent = 0xff0150f2, kNear = 0xffaab623, kFar = 0xffa6a614, kPitch = 0xff099db2, kSurvives = 0x4edbf805,
                   kStartFlag = 0x0dcc3083, kLevelSetting = 0xed7ea743;
const float kFloats[] = {0.0f, 1.0f, -2.5f, 0.75f, 33.0f, 1e30f, -0.0f};
float FloatArg() { return kFloats[Draw(7)]; }
bool FlagArg() { return Draw(2) != 0; }
uint32_t UserArg() { return Draw(4) ? 0x500 + Draw(2) : 0; }

SoundData DrawSound(uint32_t index)
{
    SoundData d;
    d.inits = 0;
    d.idLow = 0x40 + Draw(3);
    d.idHigh = Draw(4) == 0;
    d.instance = 0x100 + index;
    d.user = UserArg();
    d.category = Draw(3) ? Draw(3) : Draw(9);
    d.start = gRng();
    d.end = gRng();
    d.playLow = 0x40 + Draw(2);
    d.playHigh = Draw(3) == 0;
    d.priority = Draw(4);
    d.nextPriority = Draw(3) ? Draw(5) : 0xffffffff;
    d.min = float(Draw(50));
    d.max = float(50 + Draw(50));
    d.extent = 1.0f;
    static const float kDurations[] = {0.0f, 0.5f, 1.2345f, 3.9999f, -1.0f, 100000.0f, 5000000.0f};
    d.duration = kDurations[Draw(7)];
    for (unsigned f = 0; f < 14; ++f) d.flags[f] = Draw(4) == 0;
    auto maybe = [&](uint32_t key, uint32_t odds, uint32_t value) {
        if (Draw(odds) == 0) d.props[key] = value;
    };
    maybe(kKeep, 5, Draw(3));
    maybe(kLoop, 4, Draw(3));
    maybe(k3D, 3, Draw(3));
    maybe(kRetrigger, 2, Draw(5));
    static const uint32_t kChances[] = {0, 1, 40, 41, 100, 0xffffffff};
    maybe(kChance, 4, kChances[Draw(6)]);
    maybe(kExtent, 2, Bits(kFloats[Draw(7)]));
    maybe(kNear, 2, Draw(3) ? Draw(1000) : gRng());
    maybe(kFar, 2, Draw(3) ? Draw(1000) : gRng());
    maybe(kPitch, 2, Draw(3) ? 22050 + Draw(30000) : gRng() >> Draw(2));
    maybe(kSurvives, 3, Draw(2));
    maybe(kStartFlag, 3, Draw(2));
    d.playing = Draw(3) != 0;
    d.paused = Draw(4) == 0;
    d.silenced = Draw(4) == 0;
    d.initOk = Draw(6) != 0;
    d.playOk = Draw(6) != 0;
    d.createOk = Draw(3) != 0;
    d.definitionOk = Draw(3) != 0;
    d.children = Draw(4) == 0;
    d.emitter = index >= kListed || Draw(3) != 0;
    d.answer = Draw(4) != 0;
    d.master = Draw(4) == 0 ? int(Draw(kListed)) : -1;
    return d;
}

// A pointer handed out through an out parameter.
void StoreAt(uint32_t address, void *pointer) { *static_cast<void **>(reinterpret_cast<void *>(uintptr_t(address))) = pointer; }

uint32_t gComOk;
uint32_t GetClassObject(Obj *, uint32_t *a)
{
    if (gComOk == 0 || gNextSound >= kSounds) return 0x100u;
    FakeSound &sound = gSounds[gNextSound++];
    ++sound.refs;
    StoreAt(a[2], static_cast<Sound *>(&sound));
    return 1;
}
uint32_t Post(Obj *, uint32_t *a)
{
    auto *const message = reinterpret_cast<cIGZMessage2Standard *>(uintptr_t(a[0]));
    void *event = nullptr;
    if (!message->QueryInterface(cITSAudioEvent::kIid, &event)) std::abort();
    Ev(message->GetType());
    DumpEvent(svcfx::gEv, static_cast<cITSAudioEvent *>(event));
    static_cast<cITSAudioEvent *>(event)->Release();
    Ev(a[1] & 0xff);
    return 1;
}
uint32_t EmitterQuery(Obj *, uint32_t *a)
{
    if (a[0] == 0) return 0x100u;
    ++F(kFace).refs;
    StoreAt(a[1], &F(kFace));
    return 0x101u;
}
uint32_t ObjectQuery(Obj *self, uint32_t *a)
{
    if (!self->value[0]) return 0x100u;
    ++F(kFace).refs;
    StoreAt(a[1], &F(kFace));
    return 1;
}
uint32_t VoicePosition(Obj *, uint32_t *a) { return LogVec(reinterpret_cast<void *>(uintptr_t(a[0]))), 0; }
uint32_t VoiceListener(Obj *, uint32_t *a)
{
    for (int i = 0; i < 3; ++i) LogVec(reinterpret_cast<void *>(uintptr_t(a[i])));
    return 0;
}
int __cdecl StandRand()
{
    static const int kRolls[] = {0, 1, 13106, 13107, 13434, 13435, 13436, 32766, 32767};
    Ev(0x83c90a);
    return Draw(3) ? kRolls[Draw(9)] : int(gRng() & 0x7fff);
}
void *__cdecl StandServer() { return &F(kServer); }
cTSAudioEvent *__fastcall DefaultEvent(void *memory, void *) { return cTSAudioEventAdapters::ConstructDefault(memory, nullptr); }
const char *__fastcall StandSoundName(Mgr *, void *, uint32_t low, uint32_t high)
{
    static const char *const kNames[] = {"vox_hello", "foot_left_grass", "Foot_right", "foo", "music"};
    Ev(0x21ac60);
    Ev(low);
    Ev(high);
    return kNames[(low + 2 * high) % 5];
}

void BuildWorld(uint32_t seed)
{
    svcfx::ResetAll();
    BuildPool();
    svcfx::AddRange(gPages, kPageSize * kPages, kPageTag);
    svcfx::AddRange(gSounds, sizeof(gSounds), kSoundTag);
    svcfx::gFrameworkIndex = kCom;
    F(kCom).Set(3, "ddx", 0, &GetClassObject);
    F(kRenderer).Set(11, "ddddd", 1);
    F(kRenderer).Set(52, "d", 1);
    F(kVoice).Set(21, "x", 0, &VoicePosition);
    F(kVoice).Set(22, "xxx", 0, &VoiceListener);
    F(kServer).Set(4, "xx", 0, &Post);
    F(kEmitter).Set(0, "dx", 0, &EmitterQuery);
    F(kObject).Set(0, "dx", 0, &ObjectQuery);

    gRng.seed(seed);
    gComOk = Draw(8);
    F(kObject).value[0] = Draw(3);
    F(kObject).Values("d");
    gNextSound = kListed;
    for (uint32_t i = 0; i < kSounds; ++i) {
        gSounds[i].id = i;
        gSounds[i].refs = 0;
        gSounds[i].d = DrawSound(i);
    }
    *GameAddress<uint32_t>(0xff4af8) = 0x10000 + Draw(3);

    gMgr = new Mgr;
    Mgr &m = *gMgr;
    svcfx::AddRange(gMgr, sizeof(Mgr), 0x7e000000);
    const uint32_t listed = Draw(kListed + 1);
    for (uint32_t i = 0; i < listed; ++i) {
        gSounds[i].refs = 1;
        m.mSoundsById[gSounds[i].d.instance] = &gSounds[i];
        m.mSounds.emplace_back(&gSounds[i]);
    }
    if (listed && Draw(10) == 0) m.mSoundsById.erase(gSounds[Draw(listed)].d.instance); // in the list but not the map
    m.mElapsed = Draw(2) ? Draw(5000) : gRng();
    std::memset(m.mPaddingF1, 0xa5, sizeof m.mPaddingF1);
    m.mUpdateSoundsDepth = Draw(3);
    m.mPlayingGroupSoundCount = Draw(4);
    m.mPlayingSpecialSoundCount = Draw(3);
    for (uint32_t &n : m.mPlayingCountsByCategory) n = Draw(4);
    m.mPerformanceLevel = Draw(3);
    for (uint32_t &n : m.mMaxSounds) n = Draw(3) ? 1 + Draw(7) : 100;
    for (auto &level : m.mMaxSoundsByGroup)
        for (uint32_t &n : level) n = Draw(3) ? Draw(4) : 100;
    for (uint32_t &n : m.mTimerPeriods) n = Draw(100);
    m.mPausedCategories = Draw(3) ? 0 : gRng() & 0x1ff;
    for (float &v : m.mCategoryVolumes) v = Draw(5) ? 1.0f : 0.0f;
    for (AudioRamp &r : m.mCategoryFades) r.value = kFloats[1 + Draw(4)];
    m.mMasterFade.value = kFloats[1 + Draw(4)];
    for (uint32_t &n : m.mForceSampleRates) n = Draw(3) ? 0 : 11025 * (1 + Draw(3));
    static const float kPercents[] = {0.0f, 10.0f, -7.5f, 33.3f, -0.0f, 250.0f};
    for (float &v : m.mAdjustSampleRates) v = kPercents[Draw(6)];
    m.mSimSpeedMode = Draw(5);
    m.mIgnoreGameSpeed = Draw(3) == 0;
    m.mGameActive = FlagArg();
    m.mFiltersEnabled = uint8_t(Draw(2));
    m.mReverbEnabled = uint8_t(Draw(2));
    m.mListenerAttenuationPositionsScalar = kFloats[Draw(5)];
    for (uint32_t user : {0u, 0x500u, 0x501u})
        if (Draw(2)) {
            const cRZAutoRefCount<cIGZPropertySetUint32> set(new cGZPropertySetUint32);
            uint32_t key = Draw(3) ? kLevelSetting : 0x77;
            gz::AnyFloat32 value(kFloats[Draw(4)]);
            set->SetProperty(&key, &value);
            m.mConfigSets[user] = set;
        }
    for (uint32_t i = Draw(3); i-- > 0;) m.mRegisteredNames[uint64_t(Draw(2)) << 32 | (0x40 + Draw(3))].s.mString = "known";
    if (Draw(12)) m.mRenderer.Assign(reinterpret_cast<cIGZSndSys *>(&F(kRenderer)));
    m.mVoiceService.Assign(reinterpret_cast<cIGZSndEaRenderer *>(&F(kVoice)));
}
void DropWorld()
{
    gMgr->mPending.clear();
    delete gMgr;
    gMgr = nullptr;
    svcfx::gEv.clear();
    svcfx::gRanges.clear();
}

void DumpWorld(Blob &b)
{
    const Mgr &m = *gMgr;
    const auto text = [&](const AudioResourceString &s) {
        b.push_back(uint32_t(s.s.mString.size()));
        for (char c : s.s.mString) b.push_back(uint8_t(c));
    };
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    svcfx::gEv.clear();
    b.push_back(m.mServiceWord);
    b.push_back(m.mUpdateSoundsDepth);
    b.push_back(uint32_t(m.mSoundsById.size()));
    for (const auto &[id, sound] : m.mSoundsById) b.push_back(id), b.push_back(static_cast<const FakeSound *>(sound)->id);
    b.push_back(uint32_t(m.mSounds.size()));
    for (const auto &sound : m.mSounds) b.push_back(static_cast<const FakeSound *>(sound.Get())->id);
    b.push_back(m.mPlayingSoundCount);
    b.push_back(m.mPlayingGroupSoundCount);
    b.push_back(m.mPlayingSpecialSoundCount);
    b.insert(b.end(), std::begin(m.mPlayingCountsByCategory), std::end(m.mPlayingCountsByCategory));
    b.push_back(m.mPausedCategories);
    b.push_back(m.mPerformanceLevel);
    for (float v : m.mCategoryVolumes) b.push_back(Bits(v));
    b.insert(b.end(), std::begin(m.mCategoryEnabled), std::end(m.mCategoryEnabled));
    b.insert(b.end(), std::begin(m.mPaddingF1), std::end(m.mPaddingF1)); // a category past the last
    const auto ramp = [&](const AudioRamp &r) { b.push_back(Bits(r.value)), b.push_back(Bits(r.target)), b.push_back(Bits(r.rate)); };
    ramp(m.mMasterFade);
    for (const AudioRamp &r : m.mCategoryFades) ramp(r);
    for (uint32_t flag : {uint32_t(m.mGameActive), uint32_t(m.mFiltersEnabled), uint32_t(m.mLevelObstructionEnabled), uint32_t(m.mReverbEnabled),
                          uint32_t(m.mLotLoaded), uint32_t(m.mIgnoreGameSpeed), uint32_t(m.mUseNameMaps)})
        b.push_back(flag);
    b.push_back(uint32_t(m.mConfigSets.size()));
    for (const auto &[id, set] : m.mConfigSets) {
        b.push_back(id);
        for (uint32_t key : {kLevelSetting, 0x77u, 0x78u}) DumpAny(b, set->GetProperty(&key));
    }
    for (const AudioNameMap *names : {&m.mRegisteredNames, &m.mTrackNames, &m.mSampleNames}) {
        b.push_back(uint32_t(names->size()));
        for (const auto &[id, name] : *names) b.push_back(uint32_t(id)), b.push_back(uint32_t(id >> 32)), text(name);
    }
    for (const FakeSound &s : gSounds) b.push_back(uint32_t(s.refs));
    svcfx::CaptureFakes(b);
}

// ---- the operations ----

// A worker: the original at `rva`, or ours.
template <class R, class... P2, class... A> R Run(uint32_t rva, R (Mgr::*worker)(P2...), A... a)
{
    if (gOurs) return (gMgr->*worker)(a...);
    return gCtx->Original<R(__thiscall *)(Mgr *, P2...)>(rva)(gMgr, a...);
}

uint32_t InstanceArg()
{
    if (Draw(6) == 0) return Draw(2) ? 0 : 0x999;
    return 0x100 + Draw(kListed);
}
uint32_t CategoryArg() { return Draw(9); }
uint32_t CategoryAnyArg() { return Draw(8) ? Draw(9) : 9 + Draw(3); } // the volume workers refuse 9 and up

constexpr unsigned kWorkers = 45;
void Worker(Blob &b, unsigned kind)
{
    const auto answer = [&](bool r) { b.push_back(r); };
    switch (kind) {
    case 0: {
        Sound *out = nullptr;
        const uint32_t id = Draw(3) ? 0x200 + Draw(2) : InstanceArg();
        const bool null = Draw(8) == 0;
        answer(Run(0x21d262, &Mgr::AllocateSound, id, null ? nullptr : &out));
        b.push_back(out ? static_cast<FakeSound *>(out)->id : 0xffffffff);
        break;
    }
    case 1: {
        void *out = nullptr;
        const uint32_t low = 0x40 + Draw(3), high = Draw(2), id = InstanceArg(), iid = Draw(4) ? 0x44 : 0;
        answer(Run(0x21d3ff, &Mgr::CreateSoundOfClass, low, high, id, 0x5555u, iid, &out));
        b.push_back(svcfx::Norm(P(out)));
        break;
    }
    case 2: {
        const uint32_t low = 0x40 + Draw(3), high = Draw(2), id = InstanceArg();
        answer(Run(0x21d4ff, &Mgr::CreateSoundWithDefinition, low, high, id, reinterpret_cast<cIGZUnknown *>(&F(kDefinition))));
        break;
    }
    case 3: answer(Run(0x21db90, &Mgr::RemoveSound, InstanceArg())); break;
    case 4: Run(0x21fc5a, &Mgr::ForgetSound, static_cast<Sound *>(&gSounds[Draw(kListed)])); break;
    case 5: case 6: case 7: {
        const uint32_t low = 0x40 + Draw(3), high = Draw(2), id = InstanceArg(), user = UserArg(), category = CategoryArg();
        answer(Run(0x220d0a, &Mgr::PlayNewSound, low, high, id, user, category, FlagArg()));
        break;
    }
    case 8: case 9: case 10: case 11: case 12: {
        const uint32_t id = InstanceArg(), user = UserArg(), category = CategoryArg();
        answer(Run(0x220eec, &Mgr::StartSound, id, user, category, FlagArg()));
        break;
    }
    case 13: case 14: {
        const uint32_t id = InstanceArg();
        const bool now = FlagArg();
        answer(Run(0x221c1e, &Mgr::StopSound, id, now, FlagArg()));
        break;
    }
    case 15: {
        const uint32_t id = InstanceArg();
        answer(Run(0x222000, &Mgr::StopPlayback, id, FlagArg()));
        break;
    }
    case 16: {
        const bool now = FlagArg();
        const uint32_t mask = Draw(3) ? gRng() : 0xffffffff;
        // A sound that starts again after its stop (it keeps its place) would be stopped for ever.
        for (FakeSound &s : gSounds) s.d.props.erase(kKeep);
        Run(0x221a18, &Mgr::StopAllSounds, now, mask);
        break;
    }
    case 17: {
        const uint32_t user = UserArg();
        answer(Run(0x221b59, &Mgr::StopSoundsForObject, user, FlagArg()));
        break;
    }
    case 18: {
        const uint32_t id = InstanceArg();
        const bool pause = FlagArg();
        answer(Run(0x21f0cc, &Mgr::PauseSound, id, pause, FloatArg()));
        break;
    }
    case 19: {
        const bool pause = FlagArg();
        answer(Run(0x21f000, &Mgr::PauseCategories, pause, Draw(3) ? uint32_t(gRng()) : 0xffffffffu));
        break;
    }
    case 20: Run(0x21fc9e, &Mgr::RestartSounds); break;
    case 21: b.push_back(Run(0x21dc60, &Mgr::GetMaxSounds)); break;
    case 22: b.push_back(Run(0x21dc6e, &Mgr::GetMaxSoundsInCategory, CategoryArg())); break;
    case 23: case 24: {
        auto *const found = static_cast<FakeSound *>(Run(0x21dc83, &Mgr::FindLeastImportantSound, Draw(3) ? 0xffffffffu : Draw(3)));
        b.push_back(found ? found->id : 0xffffffff);
        break;
    }
    case 25: {
        const uint32_t category = Draw(3) ? 0xffffffffu : Draw(3);
        answer(Run(0x21d7ab, &Mgr::MakeRoomFor, category, static_cast<Sound *>(&gSounds[Draw(kSounds)])));
        break;
    }
    case 26: {
        Sound *const sound = &gSounds[Draw(kListed)];
        answer(Run(0x21d99a, &Mgr::ObjectHasSound, sound, FlagArg()));
        break;
    }
    case 27: {
        Sound *out = &gSounds[0];
        Sound *const sound = Draw(8) ? &gSounds[Draw(kListed)] : nullptr;
        answer(Run(0x21d8ca, &Mgr::FindPlayingTwin, sound, 0x55u, Draw(8) ? &out : nullptr));
        b.push_back(out ? static_cast<FakeSound *>(out)->id : 0xffffffff);
        break;
    }
    case 28: case 29: {
        const uint32_t id = InstanceArg();
        const float vector[3] = {FloatArg(), FloatArg(), FloatArg()}, other[3] = {4, 5, 6};
        const uint32_t which = Draw(3);
        if (which == 0) answer(Run(0x220af9, &Mgr::SetSoundPosition, id, static_cast<const float *>(vector)));
        else if (which == 1) answer(Run(0x2208dc, &Mgr::SetSoundDirection, id, static_cast<const float *>(vector)));
        else Run(0x2222ec, &Mgr::PlaceSound, id, static_cast<const float *>(vector), static_cast<const float *>(other), 0x31u, 0x32u, FlagArg());
        break;
    }
    case 30: Run(0x220741, &Mgr::SetSoundRoom, InstanceArg(), 0x31u, -3); break;
    case 31: {
        const uint32_t id = InstanceArg();
        const float v = FloatArg();
        answer(Run(0x220b67, &Mgr::SetSoundVolume, id, v, FloatArg()));
        break;
    }
    case 32: {
        const uint32_t id = Draw(2) ? InstanceArg() : UserArg();
        const float v = FloatArg();
        switch (Draw(6)) {
        case 0: Run(0x2206ca, &Mgr::SetSoundPitchScale, id, v); break;
        case 1: Run(0x22029e, &Mgr::SetSoundDistances, id, v, FloatArg()); break;
        case 2: Run(0x2201f9, &Mgr::SetSoundLowPassLevel, id, v); break;
        case 3: Run(0x2200ae, &Mgr::SetSoundHighPassLevel, id, v); break;
        case 4: Run(0x2207ea, &Mgr::SetObjectLowPassLevel, UserArg(), v); break;
        default: Run(0x2207ac, &Mgr::SetObjectHighPassLevel, UserArg(), v); break;
        }
        break;
    }
    case 33: {
        const uint32_t id = InstanceArg();
        const bool quiet = FlagArg();
        switch (Draw(3)) {
        case 0: answer(Run(0x220bf5, &Mgr::SetSoundUint32Property, id, 0x71u, 0x72u, quiet)); break;
        case 1: answer(Run(0x21ff8d, &Mgr::SetSoundFloatProperty, id, 0x71u, FloatArg(), quiet)); break;
        default: answer(Run(0x21fef0, &Mgr::SetFloatPropertyOnAll, 0x71u, FloatArg(), quiet)); break;
        }
        break;
    }
    case 34: answer(Run(0x22094a, &Mgr::SetSoundPlaylist, InstanceArg(), reinterpret_cast<cITSAudioSoundPlaylist *>(&F(kFace)))); break;
    case 35: answer(Run(0x220835, &Mgr::SetSoundDataSource, InstanceArg(), reinterpret_cast<cIGZSndDataSource *>(&F(kFace)))); break;
    case 36: Run(0x2209f1, &Mgr::SetSoundObject, InstanceArg(), UserArg()); break;
    case 37: b.push_back(Bits(Run(0x21dd75, &Mgr::GetSoundDuration, InstanceArg()))); break;
    case 38: {
        void *out = nullptr;
        const uint32_t id = InstanceArg();
        answer(Run(0x21dde7, &Mgr::FindSoundEmitter, id, FlagArg(), &out));
        b.push_back(svcfx::Norm(P(out)));
        break;
    }
    case 39: answer(Run(0x220c98, &Mgr::IsSoundPlaying, InstanceArg())); break;
    case 40: answer(Run(0x21e9e5, &Mgr::IsInstancePlaying, InstanceArg())); break;
    case 41: {
        const uint32_t category = CategoryAnyArg();
        const float v = FloatArg();
        switch (Draw(4)) {
        case 0: answer(Run(0x220269, &Mgr::FadeMasterVolume, v, FloatArg())); break;
        case 1: answer(Run(0x21d882, &Mgr::FadeCategoryVolume, category, v, FloatArg())); break;
        case 2: answer(Run(0x220062, &Mgr::SetCategoryVolume, category, v)); break;
        default: Run(0x22001a, &Mgr::EnableCategory, category, FlagArg()); break;
        }
        break;
    }
    case 42: {
        switch (Draw(3)) {
        case 0: Run(0x21ff2c, &Mgr::SetPerformanceLevel, Draw(3)); break;
        case 1: Run(0x22011e, &Mgr::SetLotLoaded, FlagArg()); break;
        default: Run(0x220828, &Mgr::SetIgnoreGameSpeed, FlagArg()); break;
        }
        break;
    }
    case 43: {
        gz::AnyUint32 value(gRng());
        const uint32_t set = Draw(2) ? UserArg() : 0x700;
        Run(0x22012b, &Mgr::SetConfigProperty, set, 0x77u + Draw(2), static_cast<void *>(&value));
        break;
    }
    default: {
        cRZString name;
        name.mString = "a name";
        const uint32_t low = 0x40 + Draw(4), high = Draw(2);
        if (Draw(2)) answer(Run(0x21fba9, &Mgr::RegisterName, static_cast<const cIGZString *>(&name), low, high));
        else answer(Run(0x21efa5, &Mgr::FindRegisteredName, low, high, &name));
        b.push_back(uint32_t(name.mString.size()));
        break;
    }
    }
}

struct Handler {
    uint32_t rva;
    bool (Mgr::*ours)(cITSAudioEvent *);
};
const Handler kHandlers[] = {
    {0x21de95, &Mgr::OnCreateSoundOfClass}, {0x21def7, &Mgr::OnCreateSoundWithDefinition}, {0x21dfae, &Mgr::OnFadeCategoryVolume},
    {0x21dff1, &Mgr::OnGameActive}, {0x21e02d, &Mgr::OnRemoveSound}, {0x21e04a, &Mgr::OnGetDuration},
    {0x21e087, &Mgr::OnGetEmitter}, {0x21e0ca, &Mgr::OnMoveListener}, {0x21e1ac, &Mgr::OnPauseCategories},
    {0x21e1e2, &Mgr::OnPauseSound}, {0x21e228, &Mgr::OnSetFloatProperty}, {0x21e27d, &Mgr::OnSetCategoryVolume},
    {0x21e2b0, &Mgr::OnSetHighPassLevel}, {0x21e2e3, &Mgr::OnSetLowPassLevel}, {0x21e316, &Mgr::OnFadeMasterVolume},
    {0x21e34c, &Mgr::OnSetDistances}, {0x21e38f, &Mgr::OnSetPitchScale}, {0x21e3c2, &Mgr::OnSetRoom},
    {0x21e3ff, &Mgr::OnSetObjectHighPassLevel}, {0x21e432, &Mgr::OnSetObjectLowPassLevel}, {0x21e465, &Mgr::OnSetDataSource},
    {0x21e502, &Mgr::OnSetPlaylist}, {0x21e59f, &Mgr::OnSetPosition}, {0x21e5e2, &Mgr::OnSetVolume},
    {0x21e623, &Mgr::OnSetUint32Property}, {0x21e675, &Mgr::OnIsSoundPlaying}, {0x21e6b2, &Mgr::OnPlaySound},
    {0x21e751, &Mgr::OnStartSound}, {0x21e7c1, &Mgr::OnStopSoundsForObject}, {0x21e80e, &Mgr::OnStopSound},
    {0x21e870, &Mgr::OnStopSoundsPlaying}, {0x21e8f5, &Mgr::OnStopPlayback}, {0x21e92b, &Mgr::OnPlaceSound},
};

// The event keys as the handlers read them (src/audio/cTSAudioSoundManagerEvents.h names them).
void HandlerOp(Blob &b, unsigned index)
{
    const Handler &handler = kHandlers[index];
    const bool noOut = (handler.rva == 0x21e04a || handler.rva == 0x21e675) && Draw(5) == 0; // the others write through it
    uint32_t answer = 0x77777777;
    cITSAudioEvent *const e = new cTSAudioEvent(0x1234);
    e->AddRef();
    e->SetUint32(0x0bd63077, 0x40 + Draw(3));
    if (Draw(3)) e->SetUint32(0xedd18e72, Draw(2));
    e->SetUint32(0x6bd63081, handler.rva == 0x21e3ff || handler.rva == 0x21e432 ? UserArg() : InstanceArg());
    e->SetUint32(0xac5b5b4f, UserArg());
    e->SetUint32(0x8bd63087, CategoryArg());
    e->SetUint32(0x6d03f57a, gRng());
    if (Draw(3)) e->SetUint32(0x8bd63096, Draw(3)); // 2 is a set flag too
    if (Draw(3)) e->SetUint32(0x2d0d0fac, Draw(3));
    e->SetUint32(0x0bd63091, noOut ? 0 : P(&answer));
    e->SetUint32(0xabd6308b, 0x5555);
    e->SetUint32(0x2bd6308e, Draw(4) ? 0x44 : 0);
    e->SetUint32(0x8c2b9401, 0x71);
    if (handler.rva == 0x21e228) e->SetFloat(0xac2b940c, FloatArg());
    else e->SetUint32(0xac2b940c, gRng());
    for (uint32_t key : {0x0bd63084u, 0x8bd63940u, 0xec488a52u, 0xec488a56u, 0x8c488fefu, 0x8c5a463du}) e->SetFloat(key, FloatArg());
    const float vectors[6][3] = {{FloatArg(), FloatArg(), 3}, {FloatArg(), 5, 6}, {FloatArg(), 8, 9},
                                 {FloatArg(), 11, 12},        {13, 14, FloatArg()}, {16, 17, FloatArg()}};
    const uint32_t vectorKeys[6] = {0x6bd63530, 0x8c3f9e02, 0x8bd87d9f, 0x6bd87da2, 0xabd87da5, 0x6d9e30f4};
    const bool allVectors = handler.rva == 0x21e0ca || handler.rva == 0x21e92b; // they do not ask whether one is there
    for (int i = 0; i < 6; ++i)
        if (allVectors || Draw(2)) e->SetVector3(vectorKeys[i], vectors[i]);
    e->SetUint32(0x0c683d79, 0x31);
    e->SetSint32(0x0c683d7d, -3);
    e->SetUint32(0x2d7eae6e, 0x33);
    e->SetSint32(0xcd7eb01b, -4);
    e->SetUint32(0xed7ea743, Draw(3));
    e->AsMessage()->SetIGZUnknown(reinterpret_cast<cIGZUnknown *>(&F(kObject)));
    const bool r = gOurs ? (gMgr->*handler.ours)(e) : gCtx->Original<bool(__thiscall *)(Mgr *, cITSAudioEvent *)>(handler.rva)(gMgr, e);
    b.push_back(r);
    if (handler.rva == 0x21de95 || handler.rva == 0x21e087) b.push_back(answer == 0x77777777 ? answer : svcfx::Norm(answer));
    else b.push_back(answer);
    e->Release();
}

cRZThreadSignal *__fastcall QuietSignal(cRZThreadSignal *self, void *, uint32_t) { return self; }
void __fastcall QuietSignalEnd(cRZThreadSignal *, void *) {}

struct Stands {
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    std::vector<std::unique_ptr<shape::CodePatch>> patches;
    shape::StandIn rand{0x83c90a, &std::rand, &StandRand};
    shape::StandIn server{0x9c5a89, &GetCachedMessageServer, &StandServer};
    shape::StandIn signal{0x9ccaa9, const_cast<uint8_t *>(&cRZThreadSignal_Constructor), &QuietSignal}; // the manager's member
    shape::StandIn signalEnd{0x9ccb13, const_cast<uint8_t *>(&cRZThreadSignal_Destructor), &QuietSignalEnd};
    VtablePatch logLine{cRZStd::kVTable, 2, reinterpret_cast<void *>(&LogLine)};
    vtpair::MirrorSlots ourLogLine{cRZStd::kVTable, GameAddress<void *>(cRZStd::kVTable), {2}};

    void Patch(uint32_t rva, void *code) { patches.push_back(std::make_unique<shape::CodePatch>(rva, code)); }
    Stands()
    {
        for (uint32_t cell : {0xff4af8u, cTSAudioEvent::kPool, cTSAudioEvent::kPool + 4, cTSAudioEvent::kPool + 8, cTSAudioEvent::kPoolLock})
            globals.SetWord(cell, 0);
        globals.SetWord(0xff5f10, kDefaultChannel);
        Patch(0x824632, shape::CodeOf(&GameNew));
        Patch(0x824624, shape::CodeOf(&GameDelete));
        Patch(0x210087, reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&cTSAudioEvent::operator new)));
        Patch(0x20ff8d, shape::CodeOf(&DefaultEvent));
        const std::unique_ptr<Mgr> manager(new Mgr);
        void *const name = shape::VirtualMemberCode(&Mgr::GetSoundName, *static_cast<void ***>(static_cast<void *>(manager.get())));
        patches.push_back(std::make_unique<shape::CodePatch>(name, shape::CodeOf(&StandSoundName)));
    }
};

bool Compare(difftest::Context &ctx, const std::vector<Blob> (&results)[2], const char *test, uint32_t seed, const std::vector<unsigned> &kinds)
{
    for (size_t i = 0; i < results[0].size(); ++i) {
        if (svcfx::Same(ctx, results[0][i], results[1][i], test, seed)) continue;
        if (svcfx::gTrace)
            for (size_t w = 0; w < results[0][i].size() || w < results[1][i].size(); ++w)
                fprintf(stderr, "%3u %08x %08x\n", unsigned(w), w < results[0][i].size() ? results[0][i][w] : 0,
                        w < results[1][i].size() ? results[1][i][w] : 0);
        ctx.Fail("  at op %u of %u (kind %u)", unsigned(i), unsigned(kinds.size()), kinds[i]);
        return false;
    }
    return true;
}

} // namespace audioreq_test

using namespace audioreq_test;

DIFF_TEST(SoundRequests_Run, 0x220eec)
{
    svcfx::gTrace = std::getenv("TS2_TEST_TRACE") != nullptr;
    gCtx = &ctx;
    Stands stands;
    for (uint32_t seed = 1; seed <= 40000; ++seed) {
        difftest::X87Precision precision(seed % 2 ? difftest::X87Pc::Bits53 : difftest::X87Pc::Bits24);
        std::mt19937 rng(seed * 31 + 7);
        std::vector<unsigned> kinds(1 + rng() % 4);
        for (unsigned &kind : kinds) kind = rng() % (kWorkers + unsigned(std::size(kHandlers)));
        std::vector<Blob> results[2];
        for (int side = 0; side < 2; ++side) {
            gOurs = side == 1;
            BuildWorld(seed);
            for (size_t i = 0; i < kinds.size(); ++i) {
                if (svcfx::gTrace) fprintf(stderr, "seed %u side %d op %u kind %u\n", seed, side, unsigned(i), kinds[i]);
                Blob b;
                gRng.seed(seed * 1000 + uint32_t(i) + 17);
                // The renderer is there whenever a request comes: only SetPerformanceLevel asks (0x21ff40).
                if (!gMgr->mRenderer && kinds[i] != 42) gMgr->mRenderer.Assign(reinterpret_cast<cIGZSndSys *>(&F(kRenderer)));
                if (kinds[i] < kWorkers) Worker(b, kinds[i]);
                else HandlerOp(b, kinds[i] - kWorkers);
                DumpWorld(b);
                results[side].push_back(std::move(b));
            }
            DropWorld();
        }
        if (!Compare(ctx, results, "SoundRequests_Run", seed, kinds)) return;
    }
}

// IsFootstep 0x21aa3b: names with the prefix in either case, shorter ones, and the prefix alone.
DIFF_TEST(SoundRequests_IsFootstep, 0x21aa3b)
{
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&GameDelete)};
    for (const char *name : {"", "f", "foot", "foot_", "foot_left", "Foot_left", "FOOT_", "afoot_", "food_left", "foot-left"}) {
        ++ctx.cases;
        const bool original = ctx.Original<bool(__thiscall *)(void *, const char *)>(0x21aa3b)(nullptr, name);
        if (original != gNoManager.Get().IsFootstep(name)) ctx.Fail("IsFootstep(\"%s\"): original %d", name, original);
    }
}

// ---- the name maps ----
namespace audioreq_test {
std::vector<std::string> gDirectories;
// cRZFileName's constructor completes a relative path (the names in a lookup file) with these. They only read.
struct RealImport {
    void **at;
    void *saved;
    explicit RealImport(const char *name) : at(GameAddress<void *>(impfx::FindImport(name))), saved(*at)
    {
        *at = reinterpret_cast<void *>(GetProcAddress(GetModuleHandleA("kernel32.dll"), name));
    }
    ~RealImport() { *at = saved; }
    RealImport(const RealImport &) = delete;
    RealImport &operator=(const RealImport &) = delete;
};
bool __cdecl StandOptionList(uint32_t id, void *list, uint32_t a, uint32_t b, int32_t mask)
{
    for (uint32_t w : {0x1d0c60u, id, a, b, uint32_t(mask)}) Ev(w);
    for (const std::string &directory : gDirectories) static_cast<GZStringList *>(list)->emplace_back(directory.c_str());
    return true;
}
void WriteFile(const std::string &name, const std::string &text)
{
    std::ofstream(std::filesystem::path(difftest::SandboxDir()) / name, std::ios::binary) << text;
}
std::string DrawLookup()
{
    static const char *const kNames[] = {"one.xml", "TWO.XML", "three.mp3", "four.xa", "five.spx", "six.wav", "Seven.WAV", "eight.txt",
                                         "nine", "ten.xml.wav", "eleven.wav.xml", "path\\twelve.xa", ""};
    static const char *const kIds[] = {"0x1", "0x2", "0X1", "0x0000000100000001", " 0x3 ", "0x", "0xffffffffffffffff", "\t0x2"};
    std::string text;
    for (uint32_t i = Draw(9); i-- > 0;) {
        if (Draw(25) == 0) text += Draw(2) ? "17 = legacy.wav" : "no id at all.wav"; // the old key form ends the load
        else text += std::string(kIds[Draw(8)]) + (Draw(2) ? "=" : " = ") + kNames[Draw(13)] + (Draw(4) ? "" : " ");
        text += Draw(3) ? "\r\n" : "\n";
    }
    if (Draw(4) == 0 && !text.empty()) text.pop_back();
    return text;
}
} // namespace audioreq_test

// LoadNameMaps 0x21ea18: up to three folders (the option list, stood in for on both sides) with a lookup.txt or none, or one
// that is there but cannot be opened (held without sharing): lines with ids in either word, blanks, repeated ids across the
// two maps, every extension (in either case) and others, a legacy key. Compared: the answer, the log, the maps in order.
DIFF_TEST(SoundRequests_NameMaps, 0x21ea18)
{
    gCtx = &ctx;
    Stands stands;
    testhelp::ScopedWideFileFunctions wide;
    RealImport currentDirectory{"GetCurrentDirectoryW"}, driveType{"GetDriveTypeW"}, fullPath{"GetFullPathNameW"};
    shape::StandIn options{0x1d0c60, &appinit::GetAppOptionList, &StandOptionList};
    uint32_t loaded = 0, refused = 0;
    for (uint32_t seed = 1; seed <= 400; ++seed) {
        gRng.seed(seed);
        gDirectories.clear();
        void *held = nullptr;
        difftest::EmptySandbox();
        for (uint32_t i = Draw(4); i-- > 0;) {
            const std::string prefix = "d" + std::to_string(i) + "_";
            gDirectories.push_back((std::filesystem::path(difftest::SandboxDir()) / prefix).string());
            if (Draw(5)) WriteFile(prefix + "lookup.txt", DrawLookup());
            if (!held && Draw(12) == 0) {
                const std::string name = prefix + "lookup.txt";
                held = difftest::SandboxCreateFile(std::wstring(name.begin(), name.end()), GENERIC_READ | GENERIC_WRITE, OPEN_ALWAYS, 0);
            }
        }
        const bool before = Draw(2) != 0;
        std::vector<Blob> results[2];
        for (int side = 0; side < 2; ++side) {
            gOurs = side == 1;
            BuildWorld(seed);
            gMgr->mUseNameMaps = before;
            gMgr->mTrackNames[1].s.mString = "old";
            gMgr->mSampleNames[7].s.mString = "old";
            Blob b;
            const bool r = Run(0x21ea18, &Mgr::LoadNameMaps);
            (r ? loaded : refused) += side;
            b.push_back(r);
            DumpWorld(b);
            results[side].push_back(std::move(b));
            DropWorld();
        }
        if (held) difftest::SandboxCloseFile(held);
        if (!Compare(ctx, results, "SoundRequests_NameMaps", seed, {0})) return;
    }
    if (loaded < 30 || refused < 30) ctx.Fail("only %u loads and %u refusals", loaded, refused);
}

// ---- the file name of a sound ----
namespace audioreq_test {
enum : unsigned { kHitMan = 0, kResources, kSegment, kDirectory, kService, kGroupA, kGroupB };
bool gWithHitMan;
cIHitMan *__cdecl StandHitMan() { return gWithHitMan ? reinterpret_cast<cIHitMan *>(&F(kHitMan)) : nullptr; }
uint32_t SegmentGroup(Obj *, uint32_t *a) { return a[0] == P(&F(kGroupA)) ? 0x1a : 0x1b; }
void LogKey(uint32_t key)
{
    for (int i = 0; i < 4; ++i) Ev(Word(reinterpret_cast<void *>(uintptr_t(key)), 4 * i));
}
uint32_t FindSegment(Obj *self, uint32_t *a)
{
    LogKey(a[0]);
    if (self->value[0]-- != 0) return 0x100u;
    ++F(kSegment).refs;
    StoreAt(a[1], &F(kSegment));
    self->value[0] = self->value[1];
    return 1;
}
uint32_t SegmentQuery(Obj *self, uint32_t *a)
{
    if (self->value[0]-- != 0) return 0x100u;
    ++F(kDirectory).refs;
    StoreAt(a[1], &F(kDirectory));
    return 1;
}
uint32_t DirectoryName(Obj *self, uint32_t *a)
{
    LogKey(a[0]);
    reinterpret_cast<cRZString *>(uintptr_t(a[1]))->mString = "file.wav";
    return self->value[0];
}
} // namespace audioreq_test

// FindFileName 0x21fd55: the HIT manager there or not, the resource manager there (its cell 0x10f51a8) or not, 0..2 segments
// in its map; the n-th key found, the m-th found segment with a directory face (refused before), its answer.
DIFF_TEST(SoundRequests_FileName, 0x21fd55)
{
    Stands stands;
    shape::StandIn hitMan{0x9c5a31, &GetCachedHitMan, &StandHitMan};
    stands.globals.SetWord(0x10f51a8, 0);
    stands.globals.SetWord(0x10c9378, 0);
    for (uint32_t seed = 1; seed <= 2000; ++seed) {
        Blob results[2];
        for (int side = 0; side < 2; ++side) {
            svcfx::ResetAll();
            gRng.seed(seed);
            gWithHitMan = Draw(6) != 0;
            *GameAddress<void *>(0x10f51a8) = Draw(6) ? &F(kResources) : nullptr;
            *GameAddress<void *>(0x10c9378) = &F(kService);
            F(kService).Set(5, "ddx", 0x100);
            cIHitMan::SegmentMap segments;
            const uint32_t count = Draw(3);
            if (count > 0) segments[5].Assign(reinterpret_cast<cIGZUnknown *>(&F(kGroupA)));
            if (count > 1) segments[9].Assign(reinterpret_cast<cIGZUnknown *>(&F(kGroupB)));
            F(kHitMan).Set(48, 0, &segments);
            F(kHitMan).Set(47, "p", 0, &SegmentGroup);
            F(kResources).Set(34, "xx", 0, &FindSegment);
            F(kResources).value[0] = Draw(8);
            F(kResources).value[1] = Draw(3);
            F(kResources).Values("dd");
            F(kSegment).Set(0, "dx", 0, &SegmentQuery);
            F(kSegment).value[0] = Draw(3);
            F(kSegment).Values("d");
            F(kDirectory).Set(17, "xx", 0, &DirectoryName);
            F(kDirectory).value[0] = Draw(2);
            F(kDirectory).Values("d");
            cRZString name;
            const uint32_t low = gRng(), high = gRng();
            const bool r = side ? gNoManager.Get().FindFileName(low, high, &name)
                                : ctx.Original<bool(__thiscall *)(void *, uint32_t, uint32_t, cIGZString *)>(0x21fd55)(nullptr, low, high, &name);
            Blob &b = results[side];
            b.push_back(r);
            b.push_back(uint32_t(name.mString.size()));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            svcfx::CaptureFakes(b);
        }
        if (!svcfx::Same(ctx, results[0], results[1], "SoundRequests_FileName", seed)) return;
    }
}

// ---- the headline of a missing sound ----
namespace audioreq_test {
enum : unsigned { kGlobals = 0, kTable, kGameObject, kModel, kHead, kRoot, kCommon, kEffects, kEffect, kServices };
struct FakeModel { // its counted base is reached through the table at +4, as QueryModelInterface's product has it
    void *vtable;
    const uint32_t *baseTable;
} gModel;
uint32_t gModelBase[2];
uint32_t gNode; // 0: neither node, 1: the root one, 2: both
uint32_t ModelOf(Obj *self, uint32_t *a)
{
    if (!self->value[0]) return 0x100u;
    ++F(kModel).refs;
    StoreAt(a[2], &gModel);
    return 1;
}
uint32_t CommonSystem(Obj *, uint32_t *a)
{
    if (a[0] != 0x8af76dc8 || a[1] != 0x4af76d8c) return 0x100u;
    ++F(kCommon).refs;
    StoreAt(a[2], &F(kCommon));
    return 1;
}
uint32_t MakeEffect(Obj *self, uint32_t *a)
{
    LogText(reinterpret_cast<const char *>(uintptr_t(a[0])));
    Ev(uint32_t(F(kCommon).refs));
    if (!self->value[0]) return 0x100u;
    ++F(kEffect).refs;
    StoreAt(a[1], &F(kEffect));
    return 1;
}
void *__cdecl StandFindNode(const char *name, void *node, int32_t skipFlag)
{
    Ev(0xae7490);
    LogText(name);
    Ev(node == &gModel);
    Ev(uint32_t(skipFlag));
    if (std::strcmp(name, "head") == 0) return gNode == 2 ? &F(kHead) : nullptr;
    return gNode >= 1 ? &F(kRoot) : nullptr;
}
} // namespace audioreq_test

// ShowMissingSound 0x21d654: the cheat on or off, the object there or not, a model or none, the "head" node, the
// "root_trans" one or neither, the effect made or not. The common system is always there (0x21d707 uses it unchecked).
DIFF_TEST(SoundRequests_MissingSound, 0x21d654)
{
    gCtx = &ctx;
    Stands stands;
    shape::StandIn findNode{0xae7490, &nGZSceneGraph::FindNodeByName, &StandFindNode};
    stands.globals.Set(svcfx::kAppCell, &F(kGlobals));
    stands.globals.Set(0x10c9378, &F(kServices));
    for (uint32_t seed = 1; seed <= 600; ++seed) {
        Blob results[2];
        for (int side = 0; side < 2; ++side) {
            gOurs = side == 1;
            svcfx::ResetAll();
            gRng.seed(seed);
            gMgr = new Mgr;
            gMgr->mShowMissingSounds = Draw(6) != 0;
            gNode = Draw(3);
            gModel.baseTable = gModelBase;
            gModelBase[1] = P(&F(kModel)) - P(&gModel.baseTable);
            svcfx::AddRange(&gModel, sizeof(gModel), 0x79000000);
            F(kGlobals).Set(26, 0, &F(kTable));
            F(kTable).Set(29, "d", Draw(6) ? P(&F(kGameObject)) : 0u);
            F(kGameObject).Set(12, "ddx", 0, &ModelOf);
            F(kGameObject).value[0] = Draw(6);
            F(kGameObject).Values("d");
            F(kServices).Set(5, "ddx", 0, &CommonSystem);
            F(kCommon).Set(4, 0, &F(kEffects));
            F(kEffects).Set(14, "xx", 0, &MakeEffect);
            F(kEffects).value[0] = Draw(4);
            F(kEffects).Values("d");
            F(kEffect).Set(14, "dp", 1);
            F(kEffect).Set(3, "d", 1);
            Run(0x21d654, &Mgr::ShowMissingSound, 0x4321u);
            Blob &b = results[side];
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            svcfx::CaptureFakes(b);
            delete gMgr;
            gMgr = nullptr;
            svcfx::gRanges.clear();
            svcfx::gEv.clear();
        }
        if (!svcfx::Same(ctx, results[0], results[1], "SoundRequests_MissingSound", seed)) return;
    }
}
