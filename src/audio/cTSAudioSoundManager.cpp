// cTSAudioSoundManager (lane IY): the whole class in the standalone shape (src/audio/cTSAudioSoundManager.h).
#include "audio/cTSAudioSoundManager.h"

#include "app/AppServices2.h" // AcquireTestingService
#include "audio/cTSAudioEvent.h"
#include "audio/cTSAudioSoundInstance.h"
#include "audio/cTSAudioSoundManagerEvents.h"
#include "audio/cTSAudioTSObjectUpdateDemon.h"
#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "gz/cAbstractBehaviorTypeMT.h" // behavior_mt: the id list, the listener range
#include "gz/cGZAny.h"           // gz::AnyUint32
#include "gz/cGZSndMgr.h"
#include "gz/cGZSndSys.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cGZPropertySet.h"
#include "gz/cIGZPropertySet.h"  // GZServiceString
#include "gz/cIGZSndEventStd.h"
#include "gz/cIGZString.h"
#include "gz/cIGZFrameWork.h"
#include "ifaces/cIGZPropertySetString.h"
#include "ifaces/cITSPersistSystem.h"
#include "misc/X87.h"
#include "rz/MiscHelpersB.h"     // MessageIdSet
#include "rz/Singleton_20ddfb.h" // RZFramework, TSGlobals, ScopedRef
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/StaticGetters2.h"   // GetGameStateController
#include "rz/ServiceGetters.h" // CachedServiceGetter
#include "rz/StringKeyParser.h"
#include "rz/cTSIniFile.h" // cRZStringTokenizer
#include "rz/nGZLog.h" // StoreCurrentThreadId
#include "rz/RZTextParse.h"
#include "ts/cITSGameStateController.h"
#include "ts/cTSPersistSystem.h" // CachedFrameworkService

#include <bit>
#include <algorithm>
#include <cstdlib>
#include <new>
#include <xmmintrin.h>
#include <vector>
#include "ifaces/cIGZThreadSignal.h"

TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10cc528);   // the behaviour connection manager, once the event system gave one
TS2_OWNED_STATIC(uint32_t, ff4af8);  // the last instance id handed out
TS2_OWNED_STATIC(uint32_t, 10cc4c8); // the tuning resource's instance words, "SoundManager" hashed (XC slot 120)
TS2_OWNED_STATIC(uint32_t, 10cc4cc);

namespace {

using namespace sound_manager;

// Where the renderer's thread writes its answer, as the event's kOutKey property (a uint32) carries it.
uint32_t OutAddress(void *out) { return std::bit_cast<uint32_t>(out); }

// A service looked up through the framework's slot 5 (the 37-byte getters 0x20db8e, 0x212e8c, 0x20e122, 0x18ae10),
// released at scope end.
template <class T> cRZAutoRefCount<T> GetService(uint32_t id, uint32_t iid)
{
    cRZAutoRefCount<T> service;
    if (cIGZFrameWork *const framework = RZFramework()) framework->GetSystemService(id, iid, service.AsPPVoid());
    return service;
}
constexpr uint32_t kRendererId = 0x23cecba0;                              // 0x20db8e
constexpr uint32_t kEngineSoundManagerId = 0x1af85bfb, kEngineSoundManagerIid = 0x3af85bb7; // 0x212e8c
constexpr uint32_t kVoiceId = 0xe99b3207;                                 // 0x20e122
constexpr uint32_t kWindowId = 0xfb6372ee, kWindowBehaviorIid = 0x5b637209; // 0x18ae10: the game window
cRZAutoRefCount<cIGZSndEaRenderer> GetVoiceService()
{
    return GetService<cIGZSndEaRenderer>(kVoiceId, cIGZSndEaRenderer::kIid);
}

// The framework service cached at 0x10f5194 (0x211051).
cIGZFrameWork *CachedFramework()
{
    void *&framework = CachedFrameworkService();
    if (!framework) framework = RZFramework();
    return static_cast<cIGZFrameWork *>(framework);
}

// The app's slot 31 (the testing-cheats switch).
bool CheatsEnabled() { return TSGlobals()->TestingCheatsEnabled(); }

// The sound registry 0x21ac34: the class's events with no new one.
nGZEvent::cEventAttributeMap *Registry()
{
    const nGZEvent::cEventAttribute none = nGZEvent::behavior_mt::DefaultAttribute();
    return cTSAudioSoundManager::RegistryFor(0, &none);
}

// The behaviour events the manager hears.
constexpr uint32_t kActiveEvent = 0x5b51e806;
constexpr uint32_t kGameStateEvent = 0x1b637474;
// The message the property manager sends when "ShowMissingSounds" changes.
constexpr uint32_t kShowMissingSoundsMessage = 0x6d21507b;

} // namespace

// ---- helpers of the class ----

// 0x21d114.
bool AudioRamp::Step(float elapsed)
{
    if (target == value) return false;
    // The step is clamped to the distance left (minss / maxss with the step first: a NaN step gives the distance; MSVC
    // swaps the operands of a plain `?:`).
    const __m128 step = _mm_set_ss(rate * elapsed);
    const __m128 diff = _mm_set_ss(target - value);
    const __m128 clamped = rate > 0.0f ? _mm_min_ss(step, diff) : _mm_max_ss(step, diff);
    value += _mm_cvtss_f32(clamped);
    return true;
}

// ---- construction ----

// 0x2188d6 (1062 B): the members in order (see the header), then the categories: master fade {1, 1}, each category's
// volume 1, enabled, fade {1, 1} and the word at +0x74 0.
cTSAudioSoundManager::cTSAudioSoundManager() : mMasterFade{0, 0, 0}, mCategoryFades{}
{
    mMasterFade.value = 1.0f;
    mMasterFade.target = 1.0f;
    for (int i = 0; i < 9; ++i) {
        mCategoryVolumes[i] = 1.0f;
        mCategoryEnabled[i] = 1;
        mCategoryFades[i].value = 1.0f;
        mCategoryFades[i].target = 1.0f;
        mPlayingCountsByCategory[i] = 0;
    }
}

// 0x218cf9: the members in reverse order.
cTSAudioSoundManager::~cTSAudioSoundManager() = default;

// 0x21a182.
cTSAudioSoundManager *__cdecl cTSAudioSoundManager::Create() { return new cTSAudioSoundManager; }

cTSAudioSoundManager *__fastcall cTSAudioSoundManagerAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSAudioSoundManager;
}

// ---- cIGZUnknown ----

// 0x21b144: the faces by interface (counted through the primary), else the behaviour base's 0x1aa007.
bool cTSAudioSoundManager::QueryInterface(uint32_t riid, void **out)
{
    void *face;
    switch (riid) {
    case 1:
    case kEventHandlerIid: face = static_cast<cIGZSndEventHandler *>(this); break;
    case cITSAudioSoundManager::kIid: face = static_cast<cITSAudioSoundManager *>(this); break;
    case cIGZSndUpdateTarget::kIid: face = static_cast<cIGZSndUpdateTarget *>(this); break;
    case cIGZSndCompletionFunctionObject::kIid: face = static_cast<cIGZSndCompletionFunctionObject *>(this); break;
    case kMessageTargetIid: face = static_cast<cIGZMessageTarget2 *>(this); break;
    case 0x287fb697: face = static_cast<cIGZSystemService *>(this); break;
    default:
        if (!out) return false;
        if (riid == 0x3b253dc7) {
            *out = static_cast<cITSAudioSoundManager *>(this);
            AddRef();
            return true;
        }
        if (riid == 0xfb859324) {
            *out = static_cast<cITSAudioSoundManager *>(this);
            return true;
        }
        return false;
    }
    *out = face;
    AddRef();
    return true;
}

uint32_t cTSAudioSoundManager::AddRef() { return ++mRefCount & 0x7fffffff; }

// 0x21b4fb: the last reference makes the event manager forget the manager, then deletes it.
uint32_t cTSAudioSoundManager::Release()
{
    if ((mRefCount & 0x7fffffff) == 1) {
        if (GetEventManager()) GetEventManager()->DisconnectAll(static_cast<cITSAudioSoundManager *>(this));
        delete this;
        return 0;
    }
    --mRefCount;
    return mRefCount & 0x7fffffff;
}

// ---- the behaviour type ----

// 0x2190da.
nGZEvent::cIConnectionManager *cTSAudioSoundManager::GetEventManager()
{
    nGZEvent::cIConnectionManager *&cell = ts2_rva_10cc528;
    if (!cell) {
        nGZEvent::cEventServiceRef service;
        if (service.mRef.mObject) cell = service.GetConnectionManager();
    }
    return cell;
}

// 0x21a4f8: the base's active switch (0x21a4cb), then the game state's run / pause (kinds 1, 2 and 9) passed to the
// renderer as event 0x6a95cba2.
void cTSAudioSoundManager::OnEvent(uint32_t event, uint32_t, void *data, uint32_t)
{
    if (event == kActiveEvent) {
        const bool active = GetEventManager()->HasConnectionsFrom(static_cast<cITSAudioSoundManager *>(this));
        if (IsActive() != static_cast<uint32_t>(active)) mRefCount -= 0x80000000u;
    }
    if (event != kGameStateEvent) return;
    const uint32_t kind = static_cast<const uint32_t *>(data)[1];
    uint32_t value;
    if (kind == 1)
        value = 1;
    else if (kind == 2 || kind == 9)
        value = 0;
    else
        return;
    if (!mRenderer || !mForwardEventsToRenderer) return;
    cITSAudioEvent *const e = NewEvent(kGameActiveRequest);
    e->SetUint32(kFlagKey, value);
    mRenderer->QueueEvent(e);
    e->Release();
}

bool cTSAudioSoundManager::AskListenersAlias(uint32_t kind, uint32_t a, uint32_t b) { return AskListeners(kind, a, b); }

// 0x21b5c4.
void cTSAudioSoundManager::NotifyListeners(uint32_t kind, uint32_t a, uint32_t b)
{
    if (static_cast<int32_t>(mRefCount) >= 0) return;
    cITSAudioSoundManager *const source = this;
    nGZEvent::behavior_mt::ListenerRange range(GetEventManager(), source, kind);
    while (!range.AtEnd()) {
        nGZEvent::cIAbstractBehavior *const listener = range.Listener();
        listener->OnEvent(range.ListenerEvent(), a, std::bit_cast<void *>(b), source);
        range.Next();
    }
}

// 0x219fff: every listener says yes, and there is one.
bool cTSAudioSoundManager::AskListeners(uint32_t kind, uint32_t a, uint32_t b)
{
    if (static_cast<int32_t>(mRefCount) >= 0) return false;
    bool every = true, any = false;
    {
        nGZEvent::behavior_mt::ListenerRange range(GetEventManager(), static_cast<cITSAudioSoundManager *>(this), kind);
        while (!range.AtEnd()) {
            any = true;
            nGZEvent::cIAbstractBehavior *const listener = range.Listener();
            const bool yes = listener->OnQuery(range.ListenerEvent(), a, std::bit_cast<void *>(b));
            every = yes && every;
            range.Next();
        }
    }
    return every && any;
}

void cTSAudioSoundManager::UnidentifiedEventManagerSlot3(uint32_t a, uint32_t b, uint32_t c)
{
    GetEventManager()->Connect(static_cast<cITSAudioSoundManager *>(this), a, std::bit_cast<cIGZUnknown *>(b), c);
}

void cTSAudioSoundManager::UnidentifiedEventManagerSlot4(uint32_t a, uint32_t b, uint32_t c)
{
    GetEventManager()->Disconnect(static_cast<cITSAudioSoundManager *>(this), a, std::bit_cast<cIGZUnknown *>(b), c);
}

// 0x21aebf.
uint32_t cTSAudioSoundManager::GetRegisteredCount() { return static_cast<uint32_t>(Registry()->size()); }

// 0x218f78: the registry's ids into a new counted vector, handed out as a range of two iterators over it (the original's
// iterator constructor 0x1a9942 and range constructor 0x1a98e0, both ours).
nGZEvent::cAttributeIDRange cTSAudioSoundManager::GetRegisteredIds()
{
    auto *const ids = new nGZEvent::behavior_mt::EventIdList;
    ids->AddRef();
    for (auto it = Registry()->begin(); it != Registry()->end(); ++it) ids->mIds.push_back(it->first);
    nGZEvent::cIAttributeIDIterator *const last =
        nGZEvent::behavior_mt::NewIdIterator(ids, ids->mIds.data() + ids->mIds.size());
    nGZEvent::cIAttributeIDIterator *const first = nGZEvent::behavior_mt::NewIdIterator(ids, ids->mIds.data());
    nGZEvent::cAttributeIDRange range = nGZEvent::MakeIteratorRange(first, last);
    ids->Release();
    return range;
}

// 0x219082: the id's record, or an empty one (the original's static at 0xff45fc, never written).
nGZEvent::cEventAttribute cTSAudioSoundManager::GetRegisteredInfo(uint32_t id)
{
    const auto found = Registry()->find(id);
    if (found != Registry()->end()) return found->second;
    return nGZEvent::behavior_mt::DefaultAttribute();
}

// ---- the manager ----

// 0x21a649 (1002 B).
bool cTSAudioSoundManager::Init()
{
    const auto renderer = GetService<cIGZSndSys>(kRendererId, cIGZSndSys::kIid);
    if (!renderer) return false;
    mRenderer = renderer;
    const auto engineSounds = GetService<cIGZSndMgr>(kEngineSoundManagerId, kEngineSoundManagerIid);
    if (!engineSounds) return false;
    mEngineSoundManager = engineSounds;
    const auto voice = GetVoiceService();
    if (!voice) return false;
    mVoiceService = voice;

    cRZAutoRefCount<cITSAudioTSObjectUpdateDemon> demon;
    GZCOM()->GetClassObject(0x8d5812a4, cITSAudioTSObjectUpdateDemon::kIid, demon.AsPPVoid());
    if (!demon || !demon->Init()) {
        Log(0x131, 2, "Failed to create/init TSObject update demon.\n");
        return false;
    }
    mUpdateDemon = demon;
    if (CheatsEnabled()) LoadNameMaps();

    cRZAutoRefCount<cIGZSndEaRendererEffects> reverb;
    if (mVoiceService->QueryInterface(cIGZSndEaRendererEffects::kIid, reverb.AsPPVoid())) {
        const char *const name = "expverbtest3";
        const uint32_t instance = StringKeyParser::Crc24(name, 0) | 0xff000000u;
        const uint32_t high = StringKeyParser::Crc32(name, 1);
        const cGZPersistResourceKey key{0x8db5e4c2, 0xadb5e4c8, instance, high};
        if (mReverbSettings.Load(key)) {
            reverb->SetMaxVoices(1);
            reverb->OpenVoice(0, std::bit_cast<uint32_t>(mReverbSettings.GetData()));
            reverb->SetVoiceLevel(0, 1.0f);
            mReverbEnabled = 1;
        }
    }
    LoadSoundDefaults();
    uint32_t voices;
    if (mVoiceService->GetDeviceMaxVoices(0, &voices)) Log(0x14d, 5, "SND supports %d voices on device main.\n", voices);
    if (mRenderer) {
        mRenderer->AddEventHandler(this);
        mRenderer->AddUpdateTarget(this, 20);
    }
    const auto window = GetService<nGZEvent::cIAbstractBehavior>(kWindowId, kWindowBehaviorIid);
    if (window) window->Connect(kGameStateEvent, static_cast<cITSAudioSoundManager *>(this), kGameStateEvent);
    for (uint32_t id : {0xcbccdeceu, 0xb6u, 0xb2u, 0xb3u, 0xb4u, 0xb5u, 0xcdafda21u, 0xece20be8u, 0xcbea26d7u, 0x4d213401u})
        mMessageIds.insert(id);
    cIGZMessageTarget2 *const target = this;
    mMessageIds.AddNotifications(target, nullptr);
    cIGZSystemService *const service = this;
    CachedFramework()->AddSystemService(service);
    CachedFramework()->AddToTick(service);
    service->SetServiceRunning(true);
    {
        ScopedRef testing;
        as2::AcquireTestingService(testing);
        if (testing.mObject) {
            GZServiceString text("ShowMissingSounds");
            static_cast<cIGZPropertyManagerString *>(testing.mObject)->AddNotification(target, kShowMissingSoundsMessage, &text, 0);
        }
        ApplySettings();
        testing.ReleaseObject(); // the original holds the testing service to the end
    }
    return true;
}

// 0x21c8df (520 B).
bool cTSAudioSoundManager::Shutdown()
{
    FlushPendingEvents();
    cIGZSystemService *const service = this;
    CachedFramework()->RemoveFromTick(service);
    CachedFramework()->RemoveSystemService(service);
    const auto window = GetService<nGZEvent::cIAbstractBehavior>(kWindowId, kWindowBehaviorIid);
    if (window) window->Disconnect(kGameStateEvent, static_cast<cITSAudioSoundManager *>(this), kGameStateEvent);
    cIGZMessageTarget2 *const target = this;
    mMessageIds.RemoveNotifications(target, nullptr);
    if (mRenderer) {
        cITSAudioEvent *const stop = NewEvent(kStopAllSoundsRequest);
        stop->SetUint32(kFlagKey, 1);
        stop->SetUint32(kCategoriesKey, 0xffffffff);
        mRenderer->DispatchEvent(stop);
        AudioRef held;
        *reinterpret_cast<void **>(&held) = stop; // the reference NewEvent took
        held.Assign(static_cast<cITSAudioEvent *>(new cTSAudioEvent(kFinalEvent)));
        mRenderer->QueueEvent(held.Get());
        As<ifaces::cIGZThreadSignal>(&mFinalEventSignal)->Wait(100000u);
        // ORIGINAL-BUG: "mThreadFinalEventSignal was not signaled" is logged whether or not the wait was signalled.
        Log(0x1b4, 6, "mThreadFinalEventSignal was not signaled. Sound events may be lost on shutdown.\n");
        mRenderer->StopAllSounds();
        mRenderer->RemoveUpdateTarget(this);
        mRenderer->RemoveEventHandler(this);
    }
    if (mUpdateDemon) {
        mUpdateDemon->Shutdown();
        mUpdateDemon.Assign(nullptr);
    }
    mRenderer.Assign(nullptr);
    mEngineSoundManager.Assign(nullptr);
    mVoiceService.Assign(nullptr);
    mDefaultsPropertySet.Assign(nullptr);
    return true;
}

// ---- the thread proxies ----

bool cTSAudioSoundManager::OnRendererThread()
{
    uint32_t thread;
    nGZLog::StoreCurrentThreadId(&thread);
    return mRenderer->GetTimerThreadId() == thread;
}

cITSAudioEvent *cTSAudioSoundManager::NewEvent(uint32_t id)
{
    cITSAudioEvent *const e = new cTSAudioEvent(id);
    e->AddRef();
    return e;
}

// A request for the renderer's thread: the event, filled, posted through slot 17.
template <class Fill> void cTSAudioSoundManager::Post(uint32_t id, Fill fill)
{
    cITSAudioEvent *const e = NewEvent(id);
    fill(e);
    PostEvent(e);
    e->Release();
}

// A query: the event, filled, sent through the renderer's slot 8; its answer.
template <class Fill> bool cTSAudioSoundManager::Send(uint32_t id, Fill fill)
{
    cITSAudioEvent *const e = NewEvent(id);
    fill(e);
    const bool sent = mRenderer->DispatchEvent(e);
    e->Release();
    return sent;
}

// 0x21b0a9: on the renderer's thread to it directly, else onto the pending list.
void cTSAudioSoundManager::PostEvent(cITSAudioEvent *event)
{
    // DEVIATION(ub-fix): 0x21b0c1 dereferences mRenderer without a null check, crashing during shutdown when
    // cTSAudioAmbienceSystem::Shutdown -> ClearLayers posts stop events after cTSAudioSoundManager::Shutdown has run.
    if (!mRenderer) return;
    if (OnRendererThread()) {
        mRenderer->QueueEvent(event);
        return;
    }
    AudioRef held(event);
    mPending.push_back(held);
}

void cTSAudioSoundManager::Request18(float a, float b)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        FadeMasterVolume(a, b);
        return;
    }
    Post(kFadeMasterVolumeRequest, [&](cITSAudioEvent *e) {
        e->SetFloat(kVolumeKey, a);
        e->SetFloat(kFadeSecondsKey, b);
    });
}

void cTSAudioSoundManager::Request19(uint32_t a, float b)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        SetCategoryVolume(a, b);
        return;
    }
    Post(kSetCategoryVolumeRequest, [&](cITSAudioEvent *e) {
        e->SetUint32(kCategoryKey, a);
        e->SetFloat(kVolumeKey, b);
    });
}

void cTSAudioSoundManager::Request20(uint32_t a, float b, float c)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        FadeCategoryVolume(a, b, c);
        return;
    }
    Post(kFadeCategoryVolumeRequest, [&](cITSAudioEvent *e) {
        e->SetUint32(kCategoryKey, a);
        e->SetFloat(kVolumeKey, b);
        e->SetFloat(kFadeSecondsKey, c);
    });
}

bool cTSAudioSoundManager::Request21(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f)
{
    if (!mRenderer) return false;
    if (OnRendererThread()) return CreateSoundOfClass(a, b, c, d, e, std::bit_cast<void **>(f));
    return Send(kCreateSoundOfClassRequest, [&](cITSAudioEvent *ev) {
        ev->SetUint32(kSoundIdLowKey, a);
        ev->SetUint32(kSoundIdHighKey, b);
        ev->SetUint32(kInstanceKey, c);
        ev->SetUint32(kClassKey, d);
        ev->SetUint32(kInterfaceKey, e);
        ev->SetUint32(kOutKey, f);
    });
}

bool cTSAudioSoundManager::Request22(uint32_t a, uint32_t b, uint32_t c, cIGZUnknown *object)
{
    if (!mRenderer) return false;
    if (OnRendererThread()) return CreateSoundWithDefinition(a, b, c, object);
    return Send(kCreateSoundWithDefinitionRequest, [&](cITSAudioEvent *e) {
        e->SetUint32(kSoundIdLowKey, a);
        e->SetUint32(kSoundIdHighKey, b);
        e->SetUint32(kInstanceKey, c);
        e->AsMessage()->SetIGZUnknown(object);
    });
}

void cTSAudioSoundManager::Request23(uint32_t a, cIGZUnknown *object)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        SetSoundPlaylist(a, static_cast<cITSAudioSoundPlaylist *>(object));
        return;
    }
    Post(kSetPlaylistRequest, [&](cITSAudioEvent *e) {
        e->SetUint32(kInstanceKey, a);
        e->AsMessage()->SetIGZUnknown(object);
    });
}

void cTSAudioSoundManager::Request24(uint32_t a, cIGZUnknown *object)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        SetSoundDataSource(a, static_cast<cIGZSndDataSource *>(object));
        return;
    }
    Post(kSetDataSourceRequest, [&](cITSAudioEvent *e) {
        e->SetUint32(kInstanceKey, a);
        e->AsMessage()->SetIGZUnknown(object);
    });
}

void cTSAudioSoundManager::Request25(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, bool flag)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        PlayNewSound(a, b, c, d, e, flag);
        return;
    }
    Post(kPlaySoundRequest, [&](cITSAudioEvent *ev) {
        ev->SetUint32(kSoundIdLowKey, a);
        ev->SetUint32(kSoundIdHighKey, b);
        ev->SetUint32(kInstanceKey, c);
        ev->SetUint32(kObjectKey, d);
        ev->SetUint32(kCategoryKey, e);
        ev->SetUint32(kFlagKey, flag);
    });
}

void cTSAudioSoundManager::Request26(uint32_t a, uint32_t b, uint32_t c, bool flag)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        StartSound(a, b, c, flag);
        return;
    }
    Post(kStartSoundRequest, [&](cITSAudioEvent *e) {
        e->SetUint32(kInstanceKey, a);
        e->SetUint32(kCategoryKey, c);
        e->SetUint32(kObjectKey, b);
        e->SetUint32(kFlagKey, flag);
    });
}

void cTSAudioSoundManager::Request27(uint32_t a, bool flag)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        StopSound(a, flag, false);
        return;
    }
    Post(kStopSoundRequest, [&](cITSAudioEvent *e) {
        e->SetUint32(kInstanceKey, a);
        e->SetUint32(kFlagKey, flag);
    });
}

void cTSAudioSoundManager::Request28(uint32_t a, bool flag)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        StopPlayback(a, flag);
        return;
    }
    Post(kStopPlaybackRequest, [&](cITSAudioEvent *e) {
        e->SetUint32(kInstanceKey, a);
        e->SetUint32(kFlagKey, flag);
    });
}

// ORIGINAL-BUG: off the renderer's thread the request is slot 28's, whose handler reads an instance id and finds none, so
// nothing stops (kStopSoundsForObjectRequest has a handler, but this slot does not send it).
void cTSAudioSoundManager::Request29(uint32_t a, bool flag)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        StopSoundsForObject(a, flag);
        return;
    }
    Post(kStopPlaybackRequest, [&](cITSAudioEvent *e) {
        e->SetUint32(kObjectKey, a);
        e->SetUint32(kFlagKey, flag);
    });
}

void cTSAudioSoundManager::Request30(uint32_t a, bool flag, float b)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        PauseSound(a, flag, b);
        return;
    }
    Post(kPauseSoundRequest, [&](cITSAudioEvent *e) {
        e->SetUint32(kInstanceKey, a);
        e->SetUint32(kFlagKey, flag);
        e->SetFloat(kFadeSecondsKey, b);
    });
}

// Slot 31: sent through the renderer's slot 8 (its answer dropped).
void cTSAudioSoundManager::Request31(bool flag, uint32_t a)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        StopAllSounds(flag, a);
        return;
    }
    Send(kStopAllSoundsRequest, [&](cITSAudioEvent *e) {
        e->SetUint32(kFlagKey, flag);
        e->SetUint32(kCategoriesKey, a);
    });
}

void cTSAudioSoundManager::Request32(bool flag, uint32_t a)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        PauseCategories(flag, a);
        return;
    }
    Post(kPauseCategoriesRequest, [&](cITSAudioEvent *e) {
        e->SetUint32(kFlagKey, flag);
        e->SetUint32(kCategoriesKey, a);
    });
}

void cTSAudioSoundManager::Request33(uint32_t a)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        RemoveSound(a);
        return;
    }
    Post(kRemoveSoundRequest, [&](cITSAudioEvent *e) { e->SetUint32(kInstanceKey, a); });
}

void cTSAudioSoundManager::Request34(uint32_t a, const float *position)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        SetSoundPosition(a, position);
        return;
    }
    Post(kSetPositionRequest, [&](cITSAudioEvent *e) {
        e->SetUint32(kInstanceKey, a);
        e->SetVector3(kPositionKey, position);
    });
}

// ORIGINAL-BUG: HandleEvent (0x219430) has no case for the request, so off the renderer's thread nothing turns.
void cTSAudioSoundManager::Request35(uint32_t a, const float *position)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        SetSoundDirection(a, position);
        return;
    }
    Post(kSetDirectionRequest, [&](cITSAudioEvent *e) {
        e->SetUint32(kInstanceKey, a);
        e->SetVector3(kDirectionKey, position);
    });
}

void cTSAudioSoundManager::Request36(uint32_t a, float b, float c)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        SetSoundVolume(a, b, c);
        return;
    }
    Post(kSetVolumeRequest, [&](cITSAudioEvent *e) {
        e->SetUint32(kInstanceKey, a);
        e->SetFloat(kVolumeKey, b);
        e->SetFloat(kFadeSecondsKey, c);
    });
}

void cTSAudioSoundManager::Request37()
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        UpdateSounds(0);
        return;
    }
    Post(kUpdateSoundsRequest, [](cITSAudioEvent *) {});
}

// 0x21a1bd: the next instance id (0xff4af8), wrapping to 0x10001 at 0x20000000.
uint32_t cTSAudioSoundManager::NewInstanceId()
{
    uint32_t &next = ts2_rva_ff4af8;
    uint32_t id = next;
    if (id >= 0x20000000) id = 0x10000;
    next = id + 1;
    return id + 1;
}

// 0x21a252: on another thread the renderer writes the time into the local through the event's out key.
float cTSAudioSoundManager::GetSoundCompletionTime(uint32_t instance)
{
    if (!mRenderer) return 0.0f;
    if (OnRendererThread()) return GetSoundDuration(instance);
    float time = 0.0f;
    cITSAudioEvent *const e = NewEvent(kGetDurationRequest);
    e->SetUint32(kInstanceKey, instance);
    e->SetUint32(kOutKey, OutAddress(&time));
    float result;
    if (mRenderer->DispatchEvent(e)) {
        result = time;
    } else {
        Log(0x38e, 2, "GetSoundCompletionTime failed. instanceId(%08x)\n", instance);
        result = 0.0f;
    }
    e->Release();
    return result;
}

// 0x21a36d.
bool cTSAudioSoundManager::GetSoundEmitter(uint32_t instance, bool master, void **out)
{
    if (!mRenderer) return false;
    if (OnRendererThread()) return FindSoundEmitter(instance, master, out);
    cITSAudioEvent *const e = NewEvent(kGetEmitterRequest);
    e->SetUint32(kInstanceKey, instance);
    e->SetUint32(kOutKey, OutAddress(out));
    e->SetUint32(kFlagKey, master);
    bool found = true;
    if (!mRenderer->DispatchEvent(e)) {
        Log(0x3a9, 2, "GetSoundEmitter failed. instanceId(%08x) bMaster(%d)\n", instance, uint32_t(master));
        found = false;
    }
    e->Release();
    return found;
}

// 0x21caef: the answer byte written through the out key (false when the renderer leaves it).
bool cTSAudioSoundManager::Query41(uint32_t a)
{
    if (!mRenderer) return false;
    if (OnRendererThread()) return IsSoundPlaying(a);
    uint8_t answer = 0;
    Send(kIsSoundPlayingRequest, [&](cITSAudioEvent *e) {
        e->SetUint32(kInstanceKey, a);
        e->SetUint32(kOutKey, OutAddress(&answer));
    });
    return answer != 0; // the renderer's handler 0x21e675 stores 0x220c98's bool, or leaves the 0
}

void cTSAudioSoundManager::Request42(uint32_t a, uint32_t b, uint32_t c, bool flag)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        SetSoundUint32Property(a, b, c, flag);
        return;
    }
    Post(kSetUint32PropertyRequest, [&](cITSAudioEvent *e) {
        e->SetUint32(kInstanceKey, a);
        e->SetUint32(kPropertyKeyKey, b);
        e->SetUint32(kPropertyValueKey, c);
        e->SetUint32(kFlagKey, flag);
    });
}

void cTSAudioSoundManager::Request43(uint32_t a, uint32_t b, float c, bool flag)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        SetSoundFloatProperty(a, b, c, flag);
        return;
    }
    Post(kSetFloatPropertyRequest, [&](cITSAudioEvent *e) {
        e->SetUint32(kInstanceKey, a);
        e->SetUint32(kPropertyKeyKey, b);
        e->SetFloat(kPropertyValueKey, c);
        e->SetUint32(kFlagKey, flag);
    });
}

void cTSAudioSoundManager::Request44(uint32_t a, float b)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        SetSoundPitchScale(a, b);
        return;
    }
    Post(kSetPitchScaleRequest, [&](cITSAudioEvent *e) {
        e->SetUint32(kInstanceKey, a);
        e->SetFloat(kPitchScaleKey, b);
    });
}

void cTSAudioSoundManager::Request45(uint32_t a, float b, float c)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        SetSoundDistances(a, b, c);
        return;
    }
    Post(kSetDistancesRequest, [&](cITSAudioEvent *e) {
        e->SetUint32(kInstanceKey, a);
        e->SetFloat(kMinDistanceKey, b);
        e->SetFloat(kMaxDistanceKey, c);
    });
}

void cTSAudioSoundManager::Request46(uint32_t a, float b)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        SetSoundLowPassLevel(a, b);
        return;
    }
    Post(kSetLowPassLevelRequest, [&](cITSAudioEvent *e) {
        e->SetUint32(kInstanceKey, a);
        e->SetFloat(kFilterLevelKey, b);
    });
}

void cTSAudioSoundManager::Request47(uint32_t a, float b)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        SetSoundHighPassLevel(a, b);
        return;
    }
    Post(kSetHighPassLevelRequest, [&](cITSAudioEvent *e) {
        e->SetUint32(kInstanceKey, a);
        e->SetFloat(kFilterLevelKey, b);
    });
}

void cTSAudioSoundManager::Request48(uint32_t a, float b)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        SetObjectLowPassLevel(a, b);
        return;
    }
    Post(kSetObjectLowPassLevelRequest, [&](cITSAudioEvent *e) {
        e->SetUint32(kInstanceKey, a);
        e->SetFloat(kFilterLevelKey, b);
    });
}

void cTSAudioSoundManager::Request49(uint32_t a, float b)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        SetObjectHighPassLevel(a, b);
        return;
    }
    Post(kSetObjectHighPassLevelRequest, [&](cITSAudioEvent *e) {
        e->SetUint32(kInstanceKey, a);
        e->SetFloat(kFilterLevelKey, b);
    });
}

void cTSAudioSoundManager::Request50(uint32_t a, uint32_t b, int32_t c)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        SetSoundRoom(a, b, c);
        return;
    }
    Post(kSetRoomRequest, [&](cITSAudioEvent *e) {
        e->SetUint32(kInstanceKey, a);
        e->SetUint32(kRoomKey, b);
        e->SetSint32(kLevelKey, c);
    });
}

void cTSAudioSoundManager::Request51(uint32_t a, bool flag)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        EnableCategory(a, flag);
        return;
    }
    Post(kEnableCategoryRequest, [&](cITSAudioEvent *e) {
        e->SetUint32(kCategoryKey, a);
        e->SetUint32(kFlagKey, flag);
    });
}

void cTSAudioSoundManager::Request52(uint32_t a)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        SetPerformanceLevel(a);
        return;
    }
    Post(kSetPerformanceLevelRequest, [&](cITSAudioEvent *e) { e->SetUint32(kPerformanceLevelKey, a); });
}

void cTSAudioSoundManager::Request53(bool flag)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        SetIgnoreGameSpeed(flag);
        return;
    }
    Post(kIgnoreGameSpeedRequest, [&](cITSAudioEvent *e) { e->SetUint32(kFlagKey, flag); });
}

// Slot 54: the value goes in as a property under the key (the argument's own address).
void cTSAudioSoundManager::Request54(uint32_t a, uint32_t key, void *value)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        SetConfigProperty(a, key, value);
        return;
    }
    Post(kSetConfigPropertyRequest, [&](cITSAudioEvent *e) {
        e->SetUint32(kInstanceKey, a);
        e->SetUint32(kConfigPropertyKey, key);
        e->SetProperty(&key, value);
    });
}

bool cTSAudioSoundManager::Query55(uint32_t a)
{
    if (!mRenderer) return false;
    if (OnRendererThread()) return IsInstancePlaying(a);
    uint8_t answer = 0;
    Send(kIsInstancePlayingRequest, [&](cITSAudioEvent *e) {
        e->SetUint32(kInstanceKey, a);
        e->SetUint32(kOutKey, OutAddress(&answer));
    });
    return answer != 0; // the renderer's handler stores 0x21e9e5's bool, or leaves the 0
}

// 0x21aa95: the voice service's slot 11.
bool cTSAudioSoundManager::UnidentifiedVoiceServiceSlot11(uint32_t a)
{
    const auto voice = GetVoiceService();
    return voice && voice->SupportsOutputMode(a);
}

// 0x21beb3: modes 0..3 (mono, stereo, 4.0, 5.1); nothing for the current mode. The renderer's lock is held
// while the voice service switches and the renderer is told (kOutputChangedNotice, which comes back to HandleEvent).
bool cTSAudioSoundManager::SetSpeakerMode(uint32_t mode)
{
    if (mode > 3) return false;
    cIGZCriticalSection *const lock = mRenderer->GetLock();
    if (!lock) return false;
    const auto voice = GetVoiceService();
    if (!voice) return false;
    uint32_t current;
    if (voice->GetOutputMode(&current) && current == mode) return false;
    lock->Lock();
    voice->Shutdown();
    voice->SetOutputMode(mode);
    voice->Init();
    mRenderer->PostEvent(kOutputChangedNotice, 0, 0, 0, 0);
    lock->Unlock();
    return true;
}

// 0x21be44: the name (case-insensitive) to the mode, stereo when unknown.
bool cTSAudioSoundManager::SetSpeakerModeByName(const cIGZString *name)
{
    uint32_t mode = 1;
    if (name->IsEqual("mono", false))
        mode = 0;
    else if (name->IsEqual("stereo", false))
        mode = 1;
    else if (name->IsEqual("4.0", false))
        mode = 2;
    else if (name->IsEqual("5.1", false))
        mode = 3;
    return SetSpeakerMode(mode);
}

void cTSAudioSoundManager::Request59(const cIGZString *text, uint32_t a, uint32_t b)
{
    if (!mRenderer) return;
    if (OnRendererThread()) {
        RegisterName(text, a, b);
        return;
    }
    Post(kRegisterNameRequest, [&](cITSAudioEvent *e) {
        e->SetUint32(kSoundIdLowKey, a);
        e->SetUint32(kSoundIdHighKey, b);
        e->SetText(kNameKey, text);
    });
}

// 0x21ac60 (607 B): a sound's display name, in a static string: with the testing cheats, the name it was registered
// under, else the name maps (by id, then by either word) or the file name of the id or of the sound that has it as its
// instance id; "0x%llx" otherwise.
const char *cTSAudioSoundManager::GetSoundName(uint32_t instance, uint32_t resource)
{
    static AudioResourceString name;
    cRZString &text = name.s;
    const uint64_t id = uint64_t(resource) << 32 | instance;
    const auto hex = [&]() {
        text.Sprintf("0x%llx", id);
        return text.ToChar();
    };
    if (!CheatsEnabled()) return hex();
    if (FindRegisteredName(instance, resource, &text)) return text.ToChar();
    if (mUseNameMaps) {
        auto found = mTrackNames.find(id);
        if (found != mTrackNames.end()) return found->second.s.ToChar();
        found = mSampleNames.find(id);
        if (found != mSampleNames.end()) return found->second.s.ToChar();
        for (AudioNameMap *names : {&mTrackNames, &mSampleNames})
            for (auto &entry : *names) {
                const uint32_t low = uint32_t(entry.first), high = uint32_t(entry.first >> 32);
                if ((low && low == instance) || (high && high == resource)) return entry.second.s.ToChar();
            }
        return hex();
    }
    // ORIGINAL-BUG: a file name found for the id itself is thrown away.
    if (FindFileName(instance, resource, &text)) return hex();
    bool named = false;
    if (const cRZAutoRefCount<cITSAudioSoundInstance> sound = FindSound(instance)) {
        const uint32_t soundIdHigh = sound->GetSoundIdHigh();
        named = FindFileName(sound->GetSoundIdLow(), soundIdHigh, &text);
    } // the sound is released before the fallback text is formatted
    return named ? text.ToChar() : hex();
}

// 0x21abb8: the log channel of a sound category.
const char *cTSAudioSoundManager::GetCategoryLogChannel(uint32_t category)
{
    static constexpr const char *kChannels[9] = {"TSAudioSfx       ", "TSAudioVoice     ", "TSAudioAmbience  ",
                                                 "TSAudioStereo    ", "TSAudioMusic     ", "TSAudioUI        ",
                                                 "TSAudioCinematic ", "TSAudioTelevision", "TSAudioStitcher  "};
    return category < 9 ? kChannels[category] : ts2_rva_ff5f10;
}

namespace {
// The curve's value, in the double the original leaves in st0.
double EvaluateCurve(AudioCurve *curve, float x) { return curve->v.Evaluate(x); }
} // namespace

float cTSAudioSoundManager::EvaluateCurve1B0(float x)
{
    return static_cast<float>(EvaluateCurve(&mCurves[5], x) * mReverbWetLevel);
}
float cTSAudioSoundManager::EvaluateCurve160(float x) { return static_cast<float>(EvaluateCurve(&mCurves[0], x)); }
float cTSAudioSoundManager::EvaluateCurve170(float x) { return static_cast<float>(EvaluateCurve(&mCurves[1], x)); }
float cTSAudioSoundManager::EvaluateCurve180(float x) { return static_cast<float>(EvaluateCurve(&mCurves[2], x)); }
float cTSAudioSoundManager::EvaluateCurve190(float x) { return static_cast<float>(EvaluateCurve(&mCurves[3], x)); }
float cTSAudioSoundManager::EvaluateCurve1A0(float x) { return static_cast<float>(EvaluateCurve(&mCurves[4], x)); }

// 0x21a1d5: the enabled category's volume times its fade and the master fade (two x87 products in double, at the
// calling thread's x87 precision: src/misc/X87.h). The second rounding is the x87's step as written; the float
// conversion after it rounds the same way, so only the first changes the result.
float cTSAudioSoundManager::GetCategoryVolume(uint32_t category)
{
    if (category >= 9 || !mCategoryEnabled[category]) return 0.0f;
    const double faded = x87::Rounded(double(mCategoryVolumes[category]) * mCategoryFades[category].value);
    return static_cast<float>(x87::Rounded(faded * mMasterFade.value));
}

// 0x21a206: the listener's factor length.
float cTSAudioSoundManager::GetRendererFloat()
{
    float value;
    mRenderer->AsListenerEx()->GetFactorLength(&value);
    return value;
}

// ---- the faces ----

// 0x219430 (1795 B): the renderer's own events (1: a sound to start from a message, 2: one to stop, 0x6ebaf256: the
// device changed), else a cTSAudioEvent run by its id's worker.
bool cTSAudioSoundManager::HandleEvent(cIGZUnknown *event)
{
    auto *const soundEvent = static_cast<cIGZSndEventStd *>(event);
    switch (soundEvent->GetEventId()) {
    case 1: {
        cIGZMessage2Standard *const first = soundEvent->AsMessage();
        cIGZMessage2Standard *const second = soundEvent->AsMessage();
        const uint32_t instance = first->GetData2();
        return PlayNewSound(second->GetData1(), 0, instance, 0, 5, false);
    }
    case 2: return StopSound(soundEvent->AsMessage()->GetData1(), false, true);
    case kOutputChangedNotice: RestartSounds(); return true;
    default: break;
    }
    cRZAutoRefCount<cITSAudioEvent> held;
    if (!event->QueryInterface(cITSAudioEvent::kIid, held.AsPPVoid())) return false;
    cITSAudioEvent *const ev = held.Get();
    switch (ev->GetEventId()) {
    case kSetPlaylistRequest: return OnSetPlaylist(ev);
    case kSetRoomRequest: return OnSetRoom(ev);
    case kMoveListenerRequest: return OnMoveListener(ev);
    case kStopSoundRequest2:
    case kStopSoundRequest: return OnStopSound(ev);
    case kSetDataSourceRequest: return OnSetDataSource(ev);
    case kFadeMasterVolumeRequest: return OnFadeMasterVolume(ev);
    case kSetObjectLowPassLevelRequest: return OnSetObjectLowPassLevel(ev);
    case kSetObjectHighPassLevelRequest: return OnSetObjectHighPassLevel(ev);
    case kSetVolumeRequest: return OnSetVolume(ev);
    case kCreateSoundOfClassRequest: return OnCreateSoundOfClass(ev);
    case kGetEmitterRequest: return OnGetEmitter(ev);
    case kStartSoundRequest: return OnStartSound(ev);
    case kRemoveSoundRequest: return OnRemoveSound(ev);
    case kPauseSoundRequest: return OnPauseSound(ev);
    case kSetUint32PropertyRequest: return OnSetUint32Property(ev);
    case kSetCategoryVolumeRequest: return OnSetCategoryVolume(ev);
    case kGetDurationRequest: return OnGetDuration(ev);
    case kSetFloatPropertyRequest: return OnSetFloatProperty(ev);
    case kStopSoundsPlayingRequest: return OnStopSoundsPlaying(ev);
    case kPauseCategoriesRequest: return OnPauseCategories(ev);
    case kSetLowPassLevelRequest: return OnSetLowPassLevel(ev);
    case kSetHighPassLevelRequest: return OnSetHighPassLevel(ev);
    case kFadeCategoryVolumeRequest: return OnFadeCategoryVolume(ev);
    case kSetPositionRequest: return OnSetPosition(ev);
    case kIsSoundPlayingRequest: return OnIsSoundPlaying(ev);
    case kStopPlaybackRequest: return OnStopPlayback(ev);
    case kSetPitchScaleRequest: return OnSetPitchScale(ev);
    case kSetDistancesRequest: return OnSetDistances(ev);
    case kPlaySoundRequest: return OnPlaySound(ev);
    case kCreateSoundWithDefinitionRequest: return OnCreateSoundWithDefinition(ev);
    case kPlaceSoundRequest: return OnPlaceSound(ev);
    // Run, then false.
    case kStopSoundsForObjectRequest: OnStopSoundsForObject(ev); return false;
    case kGameActiveRequest: OnGameActive(ev); return false;
    case kUpdateSoundsRequest2:
    case kUpdateSoundsRequest: UpdateSounds(0); return false;
    case kStopAllSoundsRequest: {
        const uint32_t categories = ev->GetUint32(kCategoriesKey);
        StopAllSounds(ev->GetUint32(kFlagKey) != 0, categories);
        return false;
    }
    // Run, then true.
    case kIgnoreGameSpeedRequest: SetIgnoreGameSpeed(ev->GetUint32(kFlagKey) != 0); return true;
    case kEnableCategoryRequest: {
        const bool enabled = ev->GetUint32(kFlagKey) != 0;
        EnableCategory(ev->GetUint32(kCategoryKey), enabled);
        return true;
    }
    case kSetPerformanceLevelRequest: SetPerformanceLevel(ev->GetUint32(kPerformanceLevelKey)); return true;
    case kRegisterNameRequest:
        if (CheatsEnabled()) {
            cRZString name;
            ev->GetText(kNameKey, &name);
            const uint32_t idHigh = ev->GetUint32(kSoundIdHighKey);
            RegisterName(&name, ev->GetUint32(kSoundIdLowKey), idHigh);
        }
        return true;
    case kIsInstancePlayingRequest: {
        const uint32_t instance = ev->GetUint32(kInstanceKey);
        auto *const answer = std::bit_cast<bool *>(ev->GetUint32(kOutKey));
        if (answer) *answer = IsInstancePlaying(instance);
        return true;
    }
    case kSetLotLoadedRequest: SetLotLoaded(ev->GetUint32(kFlagKey) != 0); return true;
    case kFinalEvent:
        Log(0x6ba, 6, "Final event received... mThreadFinalEventSignal signaled.\n");
        As<ifaces::cIGZThreadSignal>(&mFinalEventSignal)->Signal();
        return true;
    case kSetLevelsRequest:
        mShownLevel = ev->GetSint32(kShownLevelKey);
        mLastLevel = ev->GetSint32(kLastLevelKey);
        return true;
    case kSetConfigPropertyRequest: {
        const uint32_t key = ev->GetUint32(kConfigPropertyKey);
        void *const value = ev->GetProperty(&key);
        SetConfigProperty(ev->GetUint32(kInstanceKey), key, value);
        return true;
    }
    case kSetSoundObjectRequest: {
        const uint32_t object = ev->GetUint32(kObjectKey);
        SetSoundObject(ev->GetUint32(kInstanceKey), object);
        return true;
    }
    default: return false;
    }
}

// 0x21d15c: the per-update work (UpdateSpeakerConfig, UpdateSounds), the elapsed total, then the master and category fades.
void cTSAudioSoundManager::Update(uint32_t elapsed)
{
    UpdateSpeakerConfig();
    mElapsed += elapsed;
    UpdateSounds(elapsed);
    mMasterFade.Step(static_cast<float>(static_cast<int32_t>(elapsed)));
    for (AudioRamp &fade : mCategoryFades) fade.Step(static_cast<float>(static_cast<int32_t>(elapsed)));
}

// 0x219385: the finished sound's id to the renderer as event kStopSoundRequest (renderer not checked).
void cTSAudioSoundManager::OnSoundComplete(cIGZUnknown *sound)
{
    cITSAudioEvent *const e = NewEvent(kStopSoundRequest);
    e->SetUint32(kInstanceKey, static_cast<cIGZSnd *>(sound)->GetId());
    e->SetUint32(kFlagKey, 1);
    e->SetUint32(kFinishedKey, 1);
    mRenderer->QueueEvent(e);
    e->Release();
}

// 0x219b33 (964 B): always true.
bool cTSAudioSoundManager::DoMessage(void *message)
{
    auto *const base = static_cast<cIGZMessage2 *>(message);
    switch (base->GetType()) {
    case kShowMissingSoundsMessage: {
        cRZAutoRefCount<cIGZMessage2Standard> standard;
        base->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid());
        if (standard) mShowMissingSounds = static_cast<const gz::AnyBoolean *>(standard->GetVoid2())->mValue;
        break;
    }
    case 0xb6:
        mCurves[0].v.ParseFromString(mNeighborhoodLowPassCurve.s);
        Request32(false, 0xffffffffu);
        break;
    case 0xb3: {
        cITSAudioEvent *const e = NewEvent(kSetLotLoadedRequest);
        e->SetUint32(kFlagKey, 1);
        mRenderer->QueueEvent(e);
        Request53(false);
        Request32(false, 0xffffffffu);
        e->Release();
        break;
    }
    case 0xb2:
        mCurves[0].v.ParseFromString(mPrimaryLowPassCurve.s);
        Request53(true);
        break;
    case 0x4d213401: {
        cRZAutoRefCount<cIGZMessage2Standard> standard;
        base->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid());
        if (standard) ShowMissingSound(standard->GetData1());
        break;
    }
    case 0xcbccdece: {
        cRZAutoRefCount<cIGZMessage2Standard> standard;
        base->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid());
        gz::AnyUint32 value(standard->GetData1());
        Request54(0xedc89ac8, 0xcd201058, &value);
        break;
    }
    case 0xcdafda21: {
        auto *const state = static_cast<cITSGameStateController *>(GetGameStateController());
        if (!state) break;
        const uint32_t mode = state->GetModeId();
        if (mode != 0xcc18133f && mode != 0xcc181346 && mode != 0xcc18134a && mode != 0xbec20c2 && mode != 0xc18069d) break;
        Request53(true);
        cITSAudioEvent *const e = NewEvent(kSetLotLoadedRequest);
        e->SetUint32(kFlagKey, 0);
        mRenderer->QueueEvent(e);
        Request32(true, uint32_t(-0x11));
        Request31(false, uint32_t(-0x11));
        e->Release();
        break;
    }
    case 0xece20be8: {
        cRZAutoRefCount<cIGZMessage2Standard> standard;
        base->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid());
        if (!standard) break;
        cITSAudioEvent *const e = NewEvent(kSetLevelsRequest);
        e->SetSint32(kShownLevelKey, standard->GetData1());
        e->SetSint32(kLastLevelKey, standard->GetData3());
        mRenderer->QueueEvent(e);
        e->Release();
        break;
    }
    default: break;
    }
    return true;
}

// 0x21aedd.
bool cTSAudioSoundManager::OnTick(uint32_t)
{
    FlushPendingEvents();
    return true;
}

// 0x21d5e9: the pending events dispatched in order under the renderer's lock.
void cTSAudioSoundManager::FlushPendingEvents()
{
    if (mPending.empty()) return;
    cIGZCriticalSection *const lock = mRenderer->GetLock();
    if (!lock) return;
    lock->Lock();
    while (!mPending.empty()) {
        mRenderer->DispatchEvent(mPending.front().Get());
        mPending.pop_front();
    }
    lock->Unlock();
}

// ---------------------------------------------------------------------------------------------
// The startup workers (lane IY part 2)

namespace {

// The string-keyed set's slot 9 (GetPropertyValue) for a name (a C string of the game's), the key string gone after.
bool GetNamedProperty(void *set, const char *name, void *out)
{
    GZServiceString key(name);
    return As<ifaces::cIGZPropertySetString>(set)->GetPropertyValue(&key, out);
}

} // namespace

// 0x217fbb (cdecl): the float property `name` of the set, `fallback` without a set or when the set lacks it.
float __cdecl SoundDefaults::GetFloat(void *set, const GZServiceString *name, float fallback)
{
    if (!set) return fallback;
    gz::AnyFloat32 value(0.0f);
    auto *const strings = As<ifaces::cIGZPropertySetString>(set);
    return strings->GetPropertyValue(const_cast<GZServiceString *>(name), static_cast<cIGZAny *>(&value)) ? value.mValue
                                                                                                          : fallback;
}

// 0x218012 (cdecl): the same for a uint32 property.
uint32_t __cdecl SoundDefaults::GetUint(void *set, const GZServiceString *name, uint32_t fallback)
{
    if (!set) return fallback;
    gz::AnyUint32 value(0);
    auto *const strings = As<ifaces::cIGZPropertySetString>(set);
    return strings->GetPropertyValue(const_cast<GZServiceString *>(name), static_cast<cIGZAny *>(&value)) ? value.mValue
                                                                                                          : fallback;
}

// 0x23b687 (cdecl): a token as an unsigned number (strtoul, base 0); always true.
bool __cdecl SoundDefaults::ParseUint(const cIGZString *token, uint32_t *out)
{
    char *end = nullptr;
    const char *const text = token->ToChar();
    *out = std::strtoul(text, &end, 0);
    return true;
}

// 0x23b6af (cdecl): a token as a float (the game's number reader 0x1b1ab5, rounded to float); always true.
bool __cdecl SoundDefaults::ParseFloat(const cIGZString *token, float *out)
{
    const char *end = nullptr;
    const char *const text = token->ToChar();
    *out = static_cast<float>(rztext::ReadDouble(text, &end));
    return true;
}

// 0x2180f2 (cdecl): the comma-separated numbers of text appended to out; false only if a token does not parse (never:
// ParseUint is always true).
bool __cdecl SoundDefaults::ParseUintList(std::vector<uint32_t> *out, const cIGZString *text)
{
    cRZString rest(*text);
    cRZString token;
    uint32_t value;
    while (reinterpret_cast<cRZStringTokenizer *>(&rest)->NextToken(',', &token)) {
        if (!ParseUint(token.AsInterface(), &value)) return false;
        out->push_back(value);
    }
    return true;
}

// 0x21817d (cdecl): the same for floats.
bool __cdecl SoundDefaults::ParseFloatList(std::vector<float> *out, const cIGZString *text)
{
    cRZString rest(*text);
    cRZString token;
    float value;
    while (reinterpret_cast<cRZStringTokenizer *>(&rest)->NextToken(',', &token)) {
        if (!ParseFloat(token.AsInterface(), &value)) return false;
        out->push_back(value);
    }
    return true;
}

// 0x218208 (cdecl): each float truncated (to 64 bits, __ftol3, the low word kept) into out; returns the end.
uint32_t *__cdecl SoundDefaults::CopyTruncated(const float *first, const float *last, uint32_t *out)
{
    for (; first != last; ++first) *out++ = static_cast<uint32_t>(static_cast<int64_t>(*first));
    return out;
}

// 0x21f164 (2629 B). The original's inlined names, curve strings and list copies in its order.
bool cTSAudioSoundManager::LoadSoundDefaults()
{
    uint32_t key[4] = {0xebfee33f, 0x4c1940c5, ts2_rva_10cc4c8, ts2_rva_10cc4cc};
    void *const resources = CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
    if (!As<ifaces::cITSPersistSystem>(resources)->GetResource(reinterpret_cast<const Key16 *>(key), 0x4bb0d269u,
                                                               mDefaultsPropertySet.AsPPVoid(), 0u, 0u)) {
        Log(0x1096, 2, "Failed to load sound manager tuning values property set resource.\n");
        return false;
    }
    auto getFloat = [&](const char *name, float fallback) {
        GZServiceString text(name);
        return SoundDefaults::GetFloat(mDefaultsPropertySet.Get(), &text, fallback);
    };
    auto getUint = [&](const char *name) {
        GZServiceString text(name);
        return SoundDefaults::GetUint(mDefaultsPropertySet.Get(), &text, 0);
    };
    const float scale = 65535.0f;
    mSecondaryListenerInfluence = getFloat("SecondaryListenerInfluence", 0.6f);
    mRolloffAspectRatio = getFloat("RolloffAspectRatio", 1.0f);
    mRoomObstructionFilterLevel = getFloat("RoomObstructionFilterLevel", 2000.0f) / scale;
    mLevelObstructionFilterLevel = getFloat("LevelObstructionFilterLevel", 400.0f) / scale;
    mLevelObstructionVolumeLevel = getFloat("LevelObstructionVolumeLevel", 1.0f);
    mReverbWetLevel = getFloat("ReverbWetLevel", 1.0f);
    mForceSampleRates[0] = getUint("ForceSfxSampleRate");
    mForceSampleRates[1] = getUint("ForceVoxSampleRate");
    mForceSampleRates[2] = getUint("ForceMusicSampleRate");
    mForceSampleRates[3] = getUint("ForceAmbienceSampleRate");
    mAdjustSampleRates[0] = getFloat("AdjustSfxSampleRate", 0.0f);
    mAdjustSampleRates[1] = getFloat("AdjustVoxSampleRate", 0.0f);
    mListenerAttenuationPositionsScalar = getFloat("ListenerAttenuationPositionsScalar", 1.0f);

    gz::AnyString value;
    cRZString curve;
    auto lookup = [&](const char *name) { return GetNamedProperty(mDefaultsPropertySet.Get(), name, &value); };
    // The filter curves: the two listener curve strings, then the six curves.
    const char *const curveDefault = "0,400,0.9,22050,1,65535";
    mNeighborhoodLowPassCurve.s.Sprintf(curveDefault);
    mPrimaryLowPassCurve.s.Sprintf(curveDefault);
    if (lookup("NeighborhoodListenerLowPassFilterCurve")) mNeighborhoodLowPassCurve.s = *value.mString;
    if (lookup("PrimaryListenerLowPassFilterCurve")) mPrimaryLowPassCurve.s = *value.mString;
    mCurves[0].v.ParseFromString(mNeighborhoodLowPassCurve.s);
    static constexpr const char *kCurveNames[5] = {"SecondaryListenerLowPassFilterCurve", "DirectionLowPassFilterCurve",
                                                  "GlobalLowPassFilterCurve", "GlobalHighPassFilterCurve",
                                                  "RoomSizeReverbWetLevel"};
    for (uint32_t i = 0; i < 5; ++i) {
        curve.Sprintf(i == 4 ? "0,1,1,0.25" : curveDefault);
        if (lookup(kCurveNames[i])) curve = *value.mString;
        mCurves[i + 1].v.ParseFromString(curve);
    }

    mTimerPeriods[0] = 50;
    mTimerPeriods[1] = 35;
    mTimerPeriods[2] = 20;
    if (lookup("CallbackTimerPeriods")) {
        std::vector<float> list;
        SoundDefaults::ParseFloatList(&list, value.mString);
        SoundDefaults::CopyTruncated(list.data(), list.data() + (std::min)(list.size(), size_t(3)), mTimerPeriods);
    }
    const float pitch[5] = {0.0f, 0.0f, 1.0f, 1.2f, 2.0f};
    std::copy(pitch, pitch + 5, mPitchBySpeed);
    if (lookup("SimSpeedPitchMultipliers")) {
        std::vector<float> list;
        SoundDefaults::ParseFloatList(&list, value.mString);
        std::copy(list.begin(), list.begin() + (std::min)(list.size(), size_t(5)), mPitchBySpeed);
    }
    const float volume[5] = {0.0f, 0.0f, 1.0f, 0.9f, 0.66f};
    std::copy(volume, volume + 5, mVolumeBySpeed);
    if (lookup("SimSpeedVolumeMultipliers")) {
        std::vector<float> list;
        SoundDefaults::ParseFloatList(&list, value.mString);
        std::copy(list.begin(), list.begin() + (std::min)(list.size(), size_t(5)), mVolumeBySpeed);
    }
    mMaxSounds[0] = 8;
    mMaxSounds[1] = 16;
    mMaxSounds[2] = 24;
    if (lookup("MaxPlayingSoundsPerPerformanceLevel")) {
        std::vector<uint32_t> list;
        SoundDefaults::ParseUintList(&list, value.mString);
        std::copy(list.begin(), list.begin() + (std::min)(list.size(), size_t(3)), mMaxSounds);
    }
    std::fill(&mMaxSoundsByGroup[0][0], &mMaxSoundsByGroup[0][0] + 27, 0xffffffffu);
    if (lookup("MaxPlayingSoundsPerPerformanceLevelByGroup")) {
        std::vector<uint32_t> list;
        SoundDefaults::ParseUintList(&list, value.mString);
        size_t next = 0;
        for (uint32_t group = 0; group < 9 && next < list.size(); ++group)
            for (uint32_t level = 0; level < 3 && next < list.size(); ++level) {
                const uint32_t n = list[next++];
                mMaxSoundsByGroup[level][group] = n ? n : 0xffffffffu;
            }
    }
    Log(0x1133, 5, "Read sound manager tuning values.\n");
    return true;
}

// 0x220320.
void cTSAudioSoundManager::ApplySettings()
{
    const auto settings = GetService<cIGZPropertySetString>(0x0ac1887e, 0x4bb0d269); // 0x1cbaf3
    gz::AnyUint32 vox(100), fx(100), music(100), ambience(100);
    gz::AnyBoolean voxOn(1), fxOn(1), musicOn(1), ambienceOn(1);
    gz::AnyUint32 performance(0);
    gz::AnyString mode("stereo");
    if (settings) {
        GetNamedProperty(settings.Get(), "FXVolume", &fx);
        GetNamedProperty(settings.Get(), "AmbienceVolume", &ambience);
        GetNamedProperty(settings.Get(), "VOXVolume", &vox);
        GetNamedProperty(settings.Get(), "MusicVolume", &music);
        GetNamedProperty(settings.Get(), "AudioPerformance", &performance);
        GetNamedProperty(settings.Get(), "SoundMasterGroupVoxEnabled", &voxOn);
        GetNamedProperty(settings.Get(), "SoundMasterGroupMusicEnabled", &musicOn);
        GetNamedProperty(settings.Get(), "SoundMasterGroupAmbienceEnabled", &ambienceOn);
        GetNamedProperty(settings.Get(), "SoundMasterGroupFXEnabled", &fxOn);
        GetNamedProperty(settings.Get(), "SoundOutputMode", &mode);
    }
    // The percentages through double, as the original converts them (0x220571: cvtdq2pd with the unsigned fix-up).
    const float percent = 100.0f;
    auto level = [&](const gz::AnyUint32 &v) { return static_cast<float>(static_cast<double>(v.mValue)) / percent; };
    Request19(0, level(fx));
    Request19(1, level(vox));
    Request19(4, level(music));
    Request19(2, level(ambience));
    Request51(0, fxOn.mValue);
    Request51(1, voxOn.mValue);
    Request51(4, musicOn.mValue);
    Request51(2, ambienceOn.mValue);
    Request52(performance.mValue);
    SetSpeakerModeByName(mode.mString);
}

// 0x21e9ab.
bool cTSAudioSoundManager::HasConfigProperty(uint32_t key, uint32_t id)
{
    const auto it = mConfigSets.find(key);
    if (it == mConfigSets.end()) return false;
    return it->second->HasProperty(&id);
}

// 0x21dc23.
bool cTSAudioSoundManager::GetConfigProperty(uint32_t key, uint32_t id, cIGZAny *out)
{
    const auto it = mConfigSets.find(key);
    if (it == mConfigSets.end()) return false;
    return it->second->GetPropertyValue(&id, out);
}

// 0x2221e8: 0xcd201058 set (non-zero) turns the speaker mode off (0); otherwise the mode 0xac19638c (2 and volume 1 when
// absent; modes 2..4 take their pitch and volume multipliers, others 1 and 1), then 0xdc99afb into +0x344.
void cTSAudioSoundManager::UpdateSpeakerConfig()
{
    constexpr uint32_t kConfig = 0xedc89ac8;
    gz::AnyUint32 value(0);
    if (HasConfigProperty(kConfig, 0xcd201058)) {
        GetConfigProperty(kConfig, 0xcd201058, &value);
        if (value.mValue) {
            mSimSpeedMode = 0;
            return;
        }
    }
    if (!HasConfigProperty(kConfig, 0xac19638c)) {
        mSimSpeedMode = 2;
        mSimSpeedPitchMultiplier = 1.0f;
    } else {
        GetConfigProperty(kConfig, 0xac19638c, &value);
        const uint32_t mode = value.mValue;
        mSimSpeedMode = mode;
        if (mode - 2 < 3) {
            mSimSpeedPitchMultiplier = mPitchBySpeed[mode];
            mSimSpeedVolumeMultiplier = mVolumeBySpeed[mode];
        } else {
            mSimSpeedPitchMultiplier = 1.0f;
            mSimSpeedVolumeMultiplier = 1.0f;
        }
    }
    if (HasConfigProperty(kConfig, 0xdc99afb)) {
        GetConfigProperty(kConfig, 0xdc99afb, &value);
        mSimSpeedDurationDivisor = value.mValue;
    }
}

// 0x222147: every sound updated; one that is nobody's child, plays and is not paused counts as playing: a looping one as
// special, any other in its category.
void cTSAudioSoundManager::UpdateSounds(uint32_t elapsed)
{
    ++mUpdateSoundsDepth;
    mPlayingSoundCount = 0;
    mPlayingGroupSoundCount = 0;
    mPlayingSpecialSoundCount = 0;
    for (uint32_t &n : mPlayingCountsByCategory) n = 0;
    for (const cRZAutoRefCount<cITSAudioSoundInstance> &sound : mSounds) {
        sound->Update(elapsed);
        if (sound->GetMaster() || !sound->IsPlaying() || sound->IsPaused(cTSAudioSoundInstance::kPausedForAnyReason)) continue;
        ++mPlayingSoundCount;
        if (sound->HasFlag(cTSAudioSoundInstance::kLooping)) {
            ++mPlayingSpecialSoundCount;
        } else {
            ++mPlayingGroupSoundCount;
            ++mPlayingCountsByCategory[sound->GetCategory()];
        }
    }
    --mUpdateSoundsDepth;
}
