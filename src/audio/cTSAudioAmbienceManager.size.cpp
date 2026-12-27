// cTSAudioAmbienceManager: the whole class in the standalone shape (src/audio/cTSAudioAmbienceManager.h).
#include "audio/cTSAudioAmbienceManager.h"

#include "audio/cTSAudioEvent.h"
#include "audio/cTSAudioSoundManager.h" // cITSAudioSoundManager
#include "game/vtable.h"
#include "gz/cGZSndSys.h"               // cIGZSndSys
#include "gz/cIGZCOM.h"
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cIGZSystemService.h"
#include "misc/UtilitiesC.h"            // GetCachedServiceObjectC: the sound manager
#include "rz/Singleton_20ddfb.h"        // RZFramework
#include "rz/StaticGetters.h"           // GZCOM
#include "rz/cRZRefCount.h"             // RZAtomicAdd
#include "rz/nGZLog.h"                  // StoreCurrentThreadId
#include "ts/cTSPersistSystem.h"        // ts2_rva_10f5194, cached framework

#include <bit>
#include <new>

namespace {

using fresh::cIFreshPlayer;

// The sound objects the manager loads (framework class 0x3c1cf59e) and the interface it keeps them by.
constexpr uint32_t kSoundClass = 0x3c1cf59e;
constexpr uint32_t kSoundResourceType = 0x2026960b; // the first word of the key a sound loads from (LoadResource)
// The renderer: framework service 0x23cecba0 queried for 0x106077d2 (the 37-byte getter 0x20db8e).
constexpr uint32_t kRendererId = 0x23cecba0, kRendererIid = 0x106077d2;

// The event ids (one per proxy) and the keys of their values.
enum : uint32_t {
    kLoadEvent = 0xabbd0bca,
    kIsLoadedEvent = 0x2bbd0bd1,
    kUnloadEvent = 0xebbd0bd6,
    kPlayEvent = 0x8bbd0bdc,
    kStopEvent = 0x8bbd0be1,
    kColumnSliderEvent = 0xcbbd0be6,
    kRowSliderEvent = 0x6bbd0bee,
    kVolumeEvent = 0x6bbd0c0b,
    kGridPointsEvent = 0xec487275,
    kDistancesEvent = 0x4c4887ad,
    kSoundManagerParam48Event = 0x8c5b5545,
    kSoundManagerParam49Event = 0xac5b5550,
    kUnloadAllEvent = 0x8bc2894d,
};
enum : uint32_t {
    kGroupKey = 0x4c3e66eb,
    kInstanceKey = 0x4c3e66e8,
    kHighKey = 0xedd1b848,
    kRelativeKey = 0x6cc65bad,
    kScaledValueKey = 0x4c3e65f3,
    kVolumeValueKey = 0x4c3e66ee,
    kCountKey = 0xac48771a,
    kFirstPointKey = 0xec487263,
    kMinDistanceKey = 0xcc488735,
    kMaxDistanceKey = 0xcc48873a,
    kParamValueKey = 0xac5b5564,
};
// External sound start event keys and fixed defaults.
enum : uint32_t {
    kExtIdLowKey = 0xffaec905,
    kExtIdHighKey = 0xff0d6bf5,
    kExtDurationKey = 0xff595ffd,
    kExtFadeInTimeKey = 0xffff4e79,
    kExtFlagsKey = 0xff050a94,
    kExtLoopKey = 0xffcc156f,
    kExtChannelKey = 0xffaab623,
    kExtPriorityKey = 0xffa6a614,
};
constexpr uint32_t kExtDefaultDuration = 2000;
constexpr uint32_t kExtDefaultFlags = 0x20;
constexpr uint32_t kExtDefaultLoop = 1;
constexpr uint32_t kExtDefaultChannel = 4;
constexpr uint32_t kExtDefaultPriority = 0x40;
constexpr uint32_t kMaxPoints = 9; // a 3 x 3 grid

// The framework service cached at 0x10f5194 (the original's 0x211051).
void *CachedFramework()
{
    void *&framework = ts2_rva_10f5194;
    if (!framework) framework = RZFramework();
    return framework;
}

cITSAudioSoundManager *SoundManager() { return static_cast<cITSAudioSoundManager *>(GetCachedServiceObjectC()); }
cIGZSndSys *Renderer(const AudioRef &ref) { return As<cIGZSndSys>(ref.Get()); }

// The sound manager names a sound by any 32-bit word; the ambience manager gives it the address of the cell that plays (and
// of the player that owns it), pushed as it is at 0x228518 to 0x228540.
uint32_t SoundIdOf(const void *owner) { return std::bit_cast<uint32_t>(owner); }

using EventRef = cRZAutoRefCount<cITSAudioEvent>;
using PlayerRef = cRZAutoRefCount<cIFreshPlayer>;

} // namespace

cTSAudioAmbienceManager::cTSAudioAmbienceManager() = default;

cTSAudioAmbienceManager::~cTSAudioAmbienceManager() noexcept = default;

cTSAudioAmbienceManager *__cdecl cTSAudioAmbienceManager::Create() { return new cTSAudioAmbienceManager; }

cTSAudioAmbienceManager *__fastcall cTSAudioAmbienceManagerAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSAudioAmbienceManager;
}

// ---- cIGZUnknown ----

// 0x227bbe: 1 -> the event handler face (+8), cITSAudioAmbienceManager -> this, cIGZSndEventHandler -> +8; counted
// through the primary face's AddRef.
bool cTSAudioAmbienceManager::QueryInterface(uint32_t riid, void **out)
{
    if (riid == 1) *out = Handler();
    else if (riid == kIid) *out = static_cast<cITSAudioAmbienceManager *>(this);
    else if (riid == kHandlerIid) *out = Handler();
    else return false;
    AddRef();
    return true;
}

// 0x22769d: the interlocked count's new value.
uint32_t cTSAudioAmbienceManager::AddRef() { return static_cast<uint32_t>(RZAtomicAdd(&mRefs, 1)); }

// 0x227c34: above 1, one less (the new value); at 1 or below, deleted (slot 17), 0.
uint32_t cTSAudioAmbienceManager::Release()
{
    if (static_cast<uint32_t>(mRefs) > 1) return static_cast<uint32_t>(RZAtomicAdd(&mRefs, -1));
    delete this;
    return 0;
}

// ---- the thread proxies ----

bool cTSAudioAmbienceManager::OnRendererThread()
{
    uint32_t thread;
    nGZLog::StoreCurrentThreadId(&thread);
    return Renderer(mRenderer)->GetTimerThreadId() == thread;
}

cITSAudioEvent *cTSAudioAmbienceManager::NewEvent(uint32_t id)
{
    cITSAudioEvent *const e = new cTSAudioEvent(id);
    if (e) e->AddRef();
    return e;
}

void cTSAudioAmbienceManager::PostEvent(cITSAudioEvent *event)
{
    SoundManager()->PostEvent(event);
    if (event) event->Release();
}

// 0x227887 (+4 face's slot 8: the thunk 0x2278f8): the renderer held, this registered with it as an event handler and
// with the framework as a service; false without a renderer (which drops one held before).
bool cTSAudioAmbienceManager::Init()
{
    bool ok = false;
    AudioRef renderer; // 0x20db8e
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kRendererId, kRendererIid, renderer.AsPPVoid());
    mRenderer.Assign(renderer.Get());
    if (mRenderer) {
        Renderer(mRenderer)->AddEventHandler(Handler());
        As<ifaces::cIGZFrameWork>(CachedFramework())->AddSystemService(As<ifaces::cIGZSystemService>(Service()));
        ok = true;
    }
    return ok;
}

// 0x2283ff (+4 face's slot 9: the thunk 0x228448): every sound unloaded (or the request posted), unregistered, the
// renderer dropped.
bool cTSAudioAmbienceManager::Shutdown()
{
    UnloadAll();
    if (mRenderer) Renderer(mRenderer)->RemoveEventHandler(Handler());
    As<ifaces::cIGZFrameWork>(CachedFramework())->RemoveSystemService(As<ifaces::cIGZSystemService>(Service()));
    mRenderer.Assign(nullptr);
    return true;
}

// 0x22864a: on the renderer's thread every sound unloaded, else the request sent to the renderer.
void cTSAudioAmbienceManager::UnloadAll()
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        DoUnloadAll();
        return;
    }
    cITSAudioEvent *const e = NewEvent(kUnloadAllEvent);
    Renderer(mRenderer)->DispatchEvent(e);
    if (e) e->Release();
}

// 0x2279f4
bool cTSAudioAmbienceManager::LoadSound(uint32_t group, uint32_t instance, uint32_t high)
{
    if (!mRenderer) return false;
    if (OnRendererThread()) return DoLoad(group, instance, high);
    cITSAudioEvent *const e = NewEvent(kLoadEvent);
    e->SetUint32(kGroupKey, group);
    e->SetUint32(kInstanceKey, instance);
    e->SetUint32(kHighKey, high);
    const bool sent = Renderer(mRenderer)->DispatchEvent(e);
    if (e) e->Release();
    return sent;
}

// 0x227900
bool cTSAudioAmbienceManager::IsSoundLoaded(uint32_t instance, uint32_t high)
{
    if (!mRenderer) return false;
    if (OnRendererThread()) return DoIsLoaded(instance, high);
    cITSAudioEvent *const e = NewEvent(kIsLoadedEvent);
    e->SetUint32(kInstanceKey, instance);
    e->SetUint32(kHighKey, high);
    const bool sent = Renderer(mRenderer)->DispatchEvent(e);
    if (e) e->Release();
    return sent;
}

// 0x2286e6
bool cTSAudioAmbienceManager::UnloadSound(uint32_t instance, uint32_t high)
{
    if (!mRenderer) return false;
    if (OnRendererThread()) return DoUnload(instance, high);
    cITSAudioEvent *const e = NewEvent(kUnloadEvent);
    e->SetUint32(kInstanceKey, instance);
    e->SetUint32(kHighKey, high);
    const bool sent = Renderer(mRenderer)->DispatchEvent(e);
    if (e) e->Release();
    return sent;
}

// 0x227ad8: true with a renderer, whatever the worker answers.
bool cTSAudioAmbienceManager::Play(uint32_t instance, uint32_t high, bool relative)
{
    if (!mRenderer) return false;
    if (OnRendererThread()) {
        DoPlay(instance, high, relative);
    } else {
        cITSAudioEvent *const e = NewEvent(kPlayEvent);
        e->SetUint32(kInstanceKey, instance);
        e->SetUint32(kHighKey, high);
        e->SetUint32(kRelativeKey, relative);
        PostEvent(e);
    }
    return true;
}

// 0x228564: true with a renderer, whatever the worker answers.
bool cTSAudioAmbienceManager::StopSound(uint32_t instance, uint32_t high)
{
    if (!mRenderer) return false;
    if (OnRendererThread()) {
        DoStop(instance, high);
    } else {
        cITSAudioEvent *const e = NewEvent(kStopEvent);
        e->SetUint32(kInstanceKey, instance);
        e->SetUint32(kHighKey, high);
        PostEvent(e);
    }
    return true;
}

// 0x228224
void cTSAudioAmbienceManager::SetColumnSlider(uint32_t instance, uint32_t high, float percent)
{
    if (!mRenderer) return;
    if (OnRendererThread()) return DoSetColumnSlider(instance, high, percent);
    cITSAudioEvent *const e = NewEvent(kColumnSliderEvent);
    e->SetUint32(kInstanceKey, instance);
    // ORIGINAL-BUG: the second word goes under the instance key too (overwriting the instance); the handler then reads
    // the second word as the instance and finds no second word (0).
    e->SetUint32(kInstanceKey, high);
    e->SetFloat(kScaledValueKey, percent);
    PostEvent(e);
}

// 0x228310
void cTSAudioAmbienceManager::SetRowSlider(uint32_t instance, uint32_t high, float percent)
{
    if (!mRenderer) return;
    if (OnRendererThread()) return DoSetRowSlider(instance, high, percent);
    cITSAudioEvent *const e = NewEvent(kRowSliderEvent);
    e->SetUint32(kInstanceKey, instance);
    e->SetUint32(kHighKey, high);
    e->SetFloat(kScaledValueKey, percent);
    PostEvent(e);
}

// 0x228066
void cTSAudioAmbienceManager::SetVolume(uint32_t instance, uint32_t high, float volume)
{
    if (!mRenderer) return;
    if (OnRendererThread()) return DoSetVolume(instance, high, volume);
    cITSAudioEvent *const e = NewEvent(kVolumeEvent);
    e->SetUint32(kInstanceKey, instance);
    e->SetUint32(kHighKey, high);
    e->SetFloat(kVolumeValueKey, volume);
    PostEvent(e);
}

// 0x227f5d: `count` points of three floats each.
void cTSAudioAmbienceManager::SetGridPoints(uint32_t instance, uint32_t high, const float *points, uint32_t count)
{
    if (!mRenderer) return;
    if (OnRendererThread()) return DoSetGridPoints(instance, high, points, count);
    cITSAudioEvent *const e = NewEvent(kGridPointsEvent);
    e->SetUint32(kInstanceKey, instance);
    e->SetUint32(kHighKey, high);
    e->SetUint32(kCountKey, count);
    for (uint32_t i = 0; i < count; ++i) e->SetVector3(kFirstPointKey + i, points + 3 * i);
    PostEvent(e);
}

// 0x227e4b
void cTSAudioAmbienceManager::SetDistances(uint32_t instance, uint32_t high, float minimum, float maximum)
{
    if (!mRenderer) return;
    if (OnRendererThread()) return DoSetDistances(instance, high, minimum, maximum);
    cITSAudioEvent *const e = NewEvent(kDistancesEvent);
    e->SetUint32(kInstanceKey, instance);
    e->SetUint32(kHighKey, high);
    e->SetFloat(kMinDistanceKey, minimum);
    e->SetFloat(kMaxDistanceKey, maximum);
    PostEvent(e);
}

// 0x227d5c
void cTSAudioAmbienceManager::SetSoundManagerParam48(uint32_t instance, uint32_t high, float value)
{
    if (!mRenderer) return;
    if (OnRendererThread()) return DoSetSoundManagerParam48(instance, high, value);
    cITSAudioEvent *const e = NewEvent(kSoundManagerParam48Event);
    e->SetUint32(kInstanceKey, instance);
    e->SetUint32(kHighKey, high);
    e->SetFloat(kParamValueKey, value);
    PostEvent(e);
}

// 0x227c6d
void cTSAudioAmbienceManager::SetSoundManagerParam49(uint32_t instance, uint32_t high, float value)
{
    if (!mRenderer) return;
    if (OnRendererThread()) return DoSetSoundManagerParam49(instance, high, value);
    cITSAudioEvent *const e = NewEvent(kSoundManagerParam49Event);
    e->SetUint32(kInstanceKey, instance);
    e->SetUint32(kHighKey, high);
    e->SetFloat(kParamValueKey, value);
    PostEvent(e);
}

// ---- the workers ----

// 0x22887c: the sound loaded under `instance` (the second word is not compared) queried for its interface.
bool cTSAudioAmbienceManager::FindSound(uint32_t instance, uint32_t, void **out)
{
    const auto it = mSounds.find(instance);
    if (it == mSounds.end()) return false;
    return it->second.sound->QueryInterface(cIFreshPlayer::kIid, out);
}

// 0x228bb5
bool cTSAudioAmbienceManager::DoIsLoaded(uint32_t instance, uint32_t high)
{
    PlayerRef sound;
    return FindSound(instance, high, sound.AsPPVoid());
}

// 0x228bfe: true when loaded already; else a new sound object loaded from {0x2026960b, group, instance, high} and kept.
bool cTSAudioAmbienceManager::DoLoad(uint32_t group, uint32_t instance, uint32_t high)
{
    if (DoIsLoaded(instance, high)) return true;
    bool loaded = false;
    PlayerRef sound;
    cIGZCOM *const com = GZCOM();
    if (static_cast<uint8_t>(com->GetClassObject(kSoundClass, cIFreshPlayer::kIid, sound.AsPPVoid()))) {
        const cGZPersistResourceKey key{kSoundResourceType, group, instance, high};
        if (sound->LoadResource(key)) loaded = AddSound(instance, high, sound.Get());
    }
    return loaded;
}

// 0x2287b5: the map's entry for `instance`, new or replaced, set to the sound (which is asked for its key first, for nothing).
bool cTSAudioAmbienceManager::AddSound(uint32_t instance, uint32_t high, cIFreshPlayer *sound)
{
    if (!sound) return false;
    sound->GetResourceKey();
    AmbientSound entry;
    entry.instance = instance;
    entry.high = high;
    entry.sound.Assign(sound);
    mSounds[instance] = entry;
    return true;
}

// 0x2290d3: the sound's Unload, then its entry erased.
bool cTSAudioAmbienceManager::DoUnload(uint32_t instance, uint32_t)
{
    const auto it = mSounds.find(instance);
    const bool found = it != mSounds.end();
    if (found) {
        it->second.sound->Unload();
        mSounds.erase(it);
    }
    return found;
}

// 0x22909b: from the first, each sound stopped, unloaded, its entry erased.
void cTSAudioAmbienceManager::DoUnloadAll()
{
    while (!mSounds.empty()) {
        const auto it = mSounds.begin();
        DoStop(it->second.instance, it->second.high);
        it->second.sound->Unload();
        mSounds.erase(it);
    }
}

// 0x228cc0: the player's cells are to sound through this manager, under the player as their owner.
bool cTSAudioAmbienceManager::DoPlay(uint32_t instance, uint32_t high, bool relative)
{
    bool played = false;
    PlayerRef sound;
    if (FindSound(instance, high, sound.AsPPVoid())) {
        sound->SetExternalSoundSystem(External(), sound.Get());
        sound->SetRelative(relative);
        played = sound->Play();
    }
    return played;
}

// 0x229039
bool cTSAudioAmbienceManager::DoStop(uint32_t instance, uint32_t high)
{
    PlayerRef sound;
    const bool found = FindSound(instance, high, sound.AsPPVoid());
    if (found) {
        sound->Stop();
        sound->SetExternalSoundSystem(nullptr, nullptr);
    }
    return found;
}

// 0x228f77
void cTSAudioAmbienceManager::DoSetColumnSlider(uint32_t instance, uint32_t high, float percent)
{
    PlayerRef sound;
    if (FindSound(instance, high, sound.AsPPVoid())) sound->SetColumnSlider(static_cast<int32_t>(percent * 10.0f));
}

// 0x228fd8
void cTSAudioAmbienceManager::DoSetRowSlider(uint32_t instance, uint32_t high, float percent)
{
    PlayerRef sound;
    if (FindSound(instance, high, sound.AsPPVoid())) sound->SetRowSlider(static_cast<int32_t>(percent * 10.0f));
}

// 0x228f16
void cTSAudioAmbienceManager::DoSetVolume(uint32_t instance, uint32_t high, float volume)
{
    PlayerRef sound;
    if (FindSound(instance, high, sound.AsPPVoid())) sound->SetVolume(static_cast<int32_t>(volume * 1024.0f));
}

// 0x228e3d: grid cell i (column i % 3, row i / 3) enabled with point i (truncated) for each point, remaining cells off.
void cTSAudioAmbienceManager::DoSetGridPoints(uint32_t instance, uint32_t high, const float *points, uint32_t count)
{
    PlayerRef sound;
    if (!FindSound(instance, high, sound.AsPPVoid())) return;
    uint32_t i = 0;
    for (; i < count; ++i, points += 3) {
        sound->SetGridPointEnabled(i % 3, i / 3, true);
        sound->SetGridPointPosition(i % 3, i / 3, static_cast<int32_t>(points[0]), static_cast<int32_t>(points[1]),
                                    static_cast<int32_t>(points[2]));
    }
    for (; i < kMaxPoints; ++i) sound->SetGridPointEnabled(i % 3, i / 3, false);
}

// 0x228dd2: both values through a 64-bit truncation (_ftol3), the low words to the player.
void cTSAudioAmbienceManager::DoSetDistances(uint32_t instance, uint32_t high, float minimum, float maximum)
{
    PlayerRef sound;
    if (FindSound(instance, high, sound.AsPPVoid()))
        sound->SetDistances(static_cast<uint32_t>(static_cast<int64_t>(minimum)),
                            static_cast<uint32_t>(static_cast<int64_t>(maximum)));
}

// 0x228d86: the value kept on the entry and handed to the sound manager (its slot 48) with the sound object address as key.
void cTSAudioAmbienceManager::DoSetSoundManagerParam48(uint32_t instance, uint32_t, float value)
{
    const auto it = mSounds.find(instance);
    if (it == mSounds.end()) return;
    it->second.param48 = value;
    // The sound manager indexes external ambience sounds by their object pointer value as a 32-bit key.
    const uint32_t soundKey = std::bit_cast<uint32_t>(it->second.sound.Get());
    SoundManager()->Request48(soundKey, value);
}

// 0x228d3a: as DoSetSoundManagerParam48, the sound manager's slot 49.
void cTSAudioAmbienceManager::DoSetSoundManagerParam49(uint32_t instance, uint32_t, float value)
{
    const auto it = mSounds.find(instance);
    if (it == mSounds.end()) return;
    it->second.param49 = value;
    // The sound manager indexes external ambience sounds by their object pointer value as a 32-bit key.
    const uint32_t soundKey = std::bit_cast<uint32_t>(it->second.sound.Get());
    SoundManager()->Request49(soundKey, value);
}

// ---- cIGZSndEventHandler (+8) ----

// 0x2276c3: the event queried for cITSAudioEvent, dispatched on its id (GetEventId); the workers that answer
// give the result, the others true; unknown ids, a null event or a failed query false.
bool cTSAudioAmbienceManager::HandleEvent(cIGZUnknown *event)
{
    bool handled = false;
    EventRef e;
    if (event && event->QueryInterface(cITSAudioEvent::kIid, e.AsPPVoid())) {
        switch (As<cITSAudioEvent>(event)->GetEventId()) {
        case kUnloadAllEvent: OnUnloadAllEvent(e.Get()); handled = true; break;
        case kIsLoadedEvent: handled = OnIsLoadedEvent(e.Get()); break;
        case kDistancesEvent: OnDistancesEvent(e.Get()); handled = true; break;
        case kRowSliderEvent: OnRowSliderEvent(e.Get()); handled = true; break;
        case kVolumeEvent: OnVolumeEvent(e.Get()); handled = true; break;
        case kPlayEvent: handled = OnPlayEvent(e.Get()); break;
        case kStopEvent: handled = OnStopEvent(e.Get()); break;
        case kSoundManagerParam48Event: OnSoundManagerParam48Event(e.Get()); handled = true; break;
        case kLoadEvent: handled = OnLoadEvent(e.Get()); break;
        case kSoundManagerParam49Event: OnSoundManagerParam49Event(e.Get()); handled = true; break;
        case kColumnSliderEvent: OnColumnSliderEvent(e.Get()); handled = true; break;
        case kUnloadEvent: handled = OnUnloadEvent(e.Get()); break;
        case kGridPointsEvent: OnGridPointsEvent(e.Get()); handled = true; break;
        default: break;
        }
    }
    return handled;
}

// The handlers read the event's values last argument first, as the original.

bool cTSAudioAmbienceManager::OnLoadEvent(cITSAudioEvent *event)
{
    const uint32_t high = event->GetUint32(kHighKey);
    const uint32_t instance = event->GetUint32(kInstanceKey);
    const uint32_t group = event->GetUint32(kGroupKey);
    return DoLoad(group, instance, high);
}

bool cTSAudioAmbienceManager::OnIsLoadedEvent(cITSAudioEvent *event)
{
    const uint32_t high = event->GetUint32(kHighKey);
    const uint32_t instance = event->GetUint32(kInstanceKey);
    return DoIsLoaded(instance, high);
}

bool cTSAudioAmbienceManager::OnUnloadEvent(cITSAudioEvent *event)
{
    const uint32_t high = event->GetUint32(kHighKey);
    const uint32_t instance = event->GetUint32(kInstanceKey);
    return DoUnload(instance, high);
}

bool cTSAudioAmbienceManager::OnPlayEvent(cITSAudioEvent *event)
{
    const bool relative = event->GetUint32(kRelativeKey) != 0;
    const uint32_t high = event->GetUint32(kHighKey);
    const uint32_t instance = event->GetUint32(kInstanceKey);
    return DoPlay(instance, high, relative);
}

bool cTSAudioAmbienceManager::OnStopEvent(cITSAudioEvent *event)
{
    const uint32_t high = event->GetUint32(kHighKey);
    const uint32_t instance = event->GetUint32(kInstanceKey);
    return DoStop(instance, high);
}

void cTSAudioAmbienceManager::OnColumnSliderEvent(cITSAudioEvent *event)
{
    const float value = event->GetFloat(kScaledValueKey);
    const uint32_t high = event->GetUint32(kHighKey);
    const uint32_t instance = event->GetUint32(kInstanceKey);
    DoSetColumnSlider(instance, high, value);
}

void cTSAudioAmbienceManager::OnRowSliderEvent(cITSAudioEvent *event)
{
    const float value = event->GetFloat(kScaledValueKey);
    const uint32_t high = event->GetUint32(kHighKey);
    const uint32_t instance = event->GetUint32(kInstanceKey);
    DoSetRowSlider(instance, high, value);
}

void cTSAudioAmbienceManager::OnVolumeEvent(cITSAudioEvent *event)
{
    const float value = event->GetFloat(kVolumeValueKey);
    const uint32_t high = event->GetUint32(kHighKey);
    const uint32_t instance = event->GetUint32(kInstanceKey);
    DoSetVolume(instance, high, value);
}

void cTSAudioAmbienceManager::OnGridPointsEvent(cITSAudioEvent *event)
{
    // ORIGINAL-BUG: the points go into a 9-point buffer on the stack whatever the count says; a count above 9 overruns it
    // (in the original, onto its return address). SetGridPoints never caps the count it posts.
    float points[kMaxPoints][3];
    const uint32_t count = event->GetUint32(kCountKey);
    for (uint32_t i = 0; i < count; ++i) event->GetVector3(kFirstPointKey + i, points[i]);
    const uint32_t high = event->GetUint32(kHighKey);
    const uint32_t instance = event->GetUint32(kInstanceKey);
    DoSetGridPoints(instance, high, points[0], count);
}

void cTSAudioAmbienceManager::OnDistancesEvent(cITSAudioEvent *event)
{
    const float maximum = event->GetFloat(kMaxDistanceKey);
    const float minimum = event->GetFloat(kMinDistanceKey);
    const uint32_t high = event->GetUint32(kHighKey);
    const uint32_t instance = event->GetUint32(kInstanceKey);
    DoSetDistances(instance, high, minimum, maximum);
}

void cTSAudioAmbienceManager::OnSoundManagerParam48Event(cITSAudioEvent *event)
{
    const float value = event->GetFloat(kParamValueKey);
    const uint32_t high = event->GetUint32(kHighKey);
    const uint32_t instance = event->GetUint32(kInstanceKey);
    DoSetSoundManagerParam48(instance, high, value);
}

void cTSAudioAmbienceManager::OnSoundManagerParam49Event(cITSAudioEvent *event)
{
    const float value = event->GetFloat(kParamValueKey);
    const uint32_t high = event->GetUint32(kHighKey);
    const uint32_t instance = event->GetUint32(kInstanceKey);
    DoSetSoundManagerParam49(instance, high, value);
}

// 0x228b7f: the event is not read.
void cTSAudioAmbienceManager::OnUnloadAllEvent(cITSAudioEvent *) { DoUnloadAll(); }

// ---- cIExternalSoundSystem (+0xc) ----

// 0x228450: a default event (id 0) naming the sound (and saying how it is heard, when it has a place of its own) starts it
// under the cell's address, which the sound manager is then told belongs to `owner`.
bool cTSAudioAmbienceManager::StartSound(void *owner, const char *, uint64_t id, cFreshCell *cell, bool relative, bool,
                                         float fadeInTime)
{
    const uint32_t idLow = static_cast<uint32_t>(id);
    const uint32_t idHigh = static_cast<uint32_t>(id >> 32);
    cITSAudioEvent *const e = new cTSAudioEvent();
    if (e) e->AddRef();
    e->SetUint32(kExtIdLowKey, idLow);
    e->SetUint32(kExtIdHighKey, idHigh);
    e->SetUint32(kExtDurationKey, kExtDefaultDuration);
    e->SetUint32(kExtFadeInTimeKey, static_cast<uint32_t>(static_cast<int64_t>(fadeInTime)));
    e->SetUint32(kExtFlagsKey, kExtDefaultFlags);
    if (!relative) {
        e->SetUint32(kExtLoopKey, kExtDefaultLoop);
        e->SetUint32(kExtChannelKey, kExtDefaultChannel);
        e->SetUint32(kExtPriorityKey, kExtDefaultPriority);
    }
    SoundManager()->Request22(idLow, idHigh, SoundIdOf(cell), e);
    SoundManager()->Request26(SoundIdOf(cell), SoundIdOf(owner), 2, 1);
    if (e) e->Release();
    return true;
}

// 0x228633
bool cTSAudioAmbienceManager::StopSound(void *, cFreshCell *cell, float)
{
    SoundManager()->Request27(SoundIdOf(cell), 0);
    return true;
}

// 0x2281aa
bool cTSAudioAmbienceManager::SetSoundPosition(void *, cFreshCell *cell, float x, float y, float z)
{
    const float position[3] = {x, y, z};
    SoundManager()->Request34(SoundIdOf(cell), position);
    return true;
}

// 0x2281fa
bool cTSAudioAmbienceManager::SetSoundVolume(void *, cFreshCell *cell, float volume)
{
    SoundManager()->Request36(SoundIdOf(cell), volume, 0.0f);
    return true;
}

// 0x228186
bool cTSAudioAmbienceManager::SetSoundPitch(void *, cFreshCell *cell, float ratio)
{
    SoundManager()->Request44(SoundIdOf(cell), ratio);
    return true;
}

// 0x228155
bool cTSAudioAmbienceManager::SetSoundDistances(void *, cFreshCell *cell, float minimum, float maximum)
{
    SoundManager()->Request45(SoundIdOf(cell), minimum, maximum);
    return true;
}

// 0x2279cf
bool cTSAudioAmbienceManager::IsSoundPlaying(void *, cFreshCell *cell) { return SoundManager()->Query41(SoundIdOf(cell)); }
