#include "rz/RZMessageServer.h"
#include "ts/cTSEffectsManager.h"
#include "ts/cTSEffectCheats.h"
#include "ts/cTSOverlayManager.h"

#include "game/game.h"
#include "game/original.h"
#include "game/owned.h"
#include "gz/cFileParser.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertyManager.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cTSRenderTargetTextureManager.h"
#include "ts/cITSCheatSystem.h"
#include "ts/cTSCommonSystem.h"
#include "ts/EffectsPlaneCollider.h"
#include "ts/cTSEffectsParser.h"
#include "ts/cTSEffectsResource.h"
#include "world/WorldPlaneCollider.h"
#include "ifaces/cIGZCOM.h"
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cIGZMessage2Standard.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cIGZPersistResourceManager.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSOverlayManager.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPropertySet.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersB.h"
#include "rz/StaticGetters.h"
#include "rz/RZAutoRef.h"
#include "rz/RZMemory.h"
#include "rz/RZWildcard.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZCallbackTimer.h"
#include "rz/cRZFile.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cTSEffectsMaps.h"
#include "ts/cTSEffectsResourceFactory.h"
#include "ts/cTSVisualEffect.h"

#include <algorithm>
#include <bit>
#include <cctype>
#include <cstring>
#include <new>

TS2_OWNED_STATIC(gz::AnyFloat32, 107d500);
TS2_OWNED_STATIC(gz::AnyFloat32, 107d50c);
TS2_OWNED_STATIC(gz::AnyFloat32, 107d518);
TS2_OWNED_STATIC(gz::AnyUint32, 107d524);
TS2_OWNED_STATIC(gz::AnyFloat32, 107d530);
TS2_OWNED_STATIC(gz::AnyUint32, 107d53c);
TS2_OWNED_STATIC(gz::AnyUint32, 107d548);
TS2_OWNED_STATIC(gz::AnyBoolean, 107d554);
TS2_OWNED_STATIC(gz::AnyFloat32, 107d560);
TS2_OWNED_STATIC(gz::AnyBoolean, 107d56c);
TS2_OWNED_STATIC(gz::AnyBoolean, 107d578);

void fx::EffectsParserRef::Reset()
{
    auto *parser = mObject;
    mObject = nullptr;
    if (parser) parser->Release();
}

namespace {
gz::AnyFloat32 &ParticleSizeThreshold() { return ts2_rva_107d500; }
gz::AnyFloat32 &ParticleDensity() { return ts2_rva_107d50c; }
gz::AnyFloat32 &ParticleScale() { return ts2_rva_107d518; }
gz::AnyUint32 &MaxParticlesTarget() { return ts2_rva_107d524; }
gz::AnyFloat32 &ParticleDamping() { return ts2_rva_107d530; }
gz::AnyUint32 &ParticleLODOffset() { return ts2_rva_107d53c; }
gz::AnyUint32 &EffectPriorityLevel() { return ts2_rva_107d548; }
gz::AnyBoolean &EffectLODSoftChange() { return ts2_rva_107d554; }
gz::AnyFloat32 &EffectMaxTimeDelta() { return ts2_rva_107d560; }
gz::AnyBoolean &UseEffects() { return ts2_rva_107d56c; }
gz::AnyBoolean &EnableSnapshot() { return ts2_rva_107d578; }

template <int Index> class StatisticsPrefix : public StatisticsPrefix<Index - 1> {
    struct Unused;
    virtual void Unidentified(Unused *) = 0;
};
template <> class StatisticsPrefix<0> : public cIGZUnknown {};

class EffectsStatistics : public StatisticsPrefix<29> {
public:
    virtual void MissingName(cIGZString *name) = 0;
    virtual void CreatedName(cIGZString *name) = 0;
    virtual void MissingAlias(int32_t index) = 0;
    virtual void CreatedAlias(int32_t index) = 0;
};

// The original's float floor (an inlined helper): round (x - 0.5) to nearest through the 1.5 * 2^23 bias, then take the
// next integer when it equals x exactly.
int32_t FloorToInt(float x)
{
    const float biased = (x - 0.5f) + 12582912.0f;
    int32_t bits;
    std::memcpy(&bits, &biased, 4);
    int32_t result = bits - 0x4b400000;
    const int32_t next = result + 1;
    if (static_cast<float>(next) == x) result = next;
    return result;
}

// An unsigned count as a float the original's way: through a double (the signed conversion, 2^32 added when negative).
float UnsignedToFloat(uint32_t value)
{
    return static_cast<float>(static_cast<double>(value));
}

void LowerInPlace(std::string &text)
{
    for (char &c : text) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
}

// The cached message server (0x9c5a89, cdecl; not ours yet). Its slot 5 registers a target for a message id, slot 6
// unregisters it.
cIGZUnknown *MessageServer()
{
    return static_cast<cIGZUnknown *>(GetCachedMessageServer());
}

// Whether a component is shown at a detail and debug bits: inside its detail range (the top one open when the detail is the
// maximum) with the debug bits its mask (+0x78) selects equal to its value (+0x74).
bool Shown(const EffectComponent &component, int32_t detail, uint32_t detailIsMax, uint32_t debugBits)
{
    return static_cast<int32_t>(component.mMinDetail) <= detail &&
           detail < static_cast<int32_t>(component.mMaxDetail + detailIsMax) &&
           (debugBits & component.mDebugMask) == component.mDebugValue;
}

} // namespace

// ---- helpers of the members ----

// 0xbc4640: the name and the renderer's name empty, the index -1, the variant 1, no effect.
fx::EffectListEntry::EffectListEntry() : mIndex(-1), mVariant(1), mObject(nullptr) {}

// 0xbcc640: the copy takes the strings by data and size, the index and variant, and counts the effect (slot 1).
fx::EffectListEntry::EffectListEntry(const EffectListEntry &other)
    : mName(other.mName), mIndex(other.mIndex), mVariant(other.mVariant), mResolved(other.mResolved),
      mObject(other.mObject)
{
    if (mObject) mObject->AddRef();
}

// 0xbc5420: the effect released (slot 2), then the strings.
fx::EffectListEntry::~EffectListEntry()
{
    if (mObject) mObject->Release();
}

// ---- construction ----

// 0xbc4870: the collection, every member in order (the maps with 8 buckets, the random generator seeded 0x1105), the six
// message ids DoMessage handles, then MakeEffectCheats and MakeOverlayCheat receive &mCheats.
cTSEffectsManager::cTSEffectsManager()
    : mInitialized(false), mRefCount(0), mState(0), mFlags(0), mHasBaseEffects(0), mMaxDetail(true), mNoFlush(false),
      mSettingsDirty(false), mReloading(false), mMaxVariant(3), mTimeMode(1), mStopImmediately(0), mMaxElapsed(0.0f), mDetail(-1),
      mPreviousDetail(-1), mDetailLevel(-1.0f), mPreviousDetailLevel(-1.0f), mDetailIsMax(0), mDetailBias(0.0f),
      mDebugBits(0), mPreviousDebugBits(0), mWantedDebugBits(0), mUnidentifiedAF8(2), mParticleCount(0), mActiveCount(0), mCounters{},
      mParams{1.0f, 1.0f, 1000.0f, 0.0f}, mUnidentifiedB44{}, mShowBounds(false), mShowColliders(false),
      mNoAlpha(false), mUnidentifiedB54(0),
      mDebugValue{-1, -1}
{
    mRandom.Construct(0x1105);
    mMessageIds.insert(0x122ced69);
    mMessageIds.insert(0x322ced70);
    mMessageIds.insert(0xd23b7d7c);
    mMessageIds.insert(0xb23b7d66);
    mMessageIds.insert(0x522ced95);
    mMessageIds.insert(0xb23b7d6f);
    mDebugValue[0] = -1;
    MakeEffectCheats(&mCheats, static_cast<cITSEffectsManager *>(this));
    MakeOverlayCheat(&mCheats, static_cast<cITSEffectsManager *>(this));
}

// 0xbc5500: members in reverse order, then the collection.
cTSEffectsManager::~cTSEffectsManager() = default;

// 0xbc86f0 (cdecl): operator new(0xc2c) and the constructor; null when the allocation fails.
cTSEffectsManager *cTSEffectsManager::Create()
{
    return new (std::nothrow) cTSEffectsManager;
}

// ---- cIGZUnknown ----

// 0xbc9ea0 (ret 8): 1 and the manager's id give +0, the message target's id +4, the collection's id +8; counted through
// slot 1. The out pointer is not checked.
bool cTSEffectsManager::QueryInterface(uint32_t riid, void **out)
{
    if (riid == kInterfaceId || riid == 1) {
        *out = static_cast<cITSEffectsManager *>(this);
        AddRef();
        return true;
    }
    if (riid == kMessageTargetId) {
        *out = static_cast<cIGZMessageTarget2 *>(this);
        AddRef();
        return true;
    }
    if (riid == cTSEffectsCollection::kInterfaceId) {
        *out = static_cast<cTSEffectsCollection *>(this);
        AddRef();
        return true;
    }
    return false;
}

// Folded 0x207d70: ++count.
uint32_t cTSEffectsManager::AddRef()
{
    return ++mRefCount;
}

// 0xbca210: above 1 the count drops; otherwise the manager is deleted (slot 12 of the collection face) and 0 returned, the
// count left as it was.
uint32_t cTSEffectsManager::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

// ---- start and stop ----

namespace {

// The settings the manager follows (Init registers for each, Shutdown withdraws): the name, the message the settings service
// sends on a change, and the cell of the option global (0x107d500 and on: a vtable word, then the value).
struct SettingsOption {
    const char *name;
    uint32_t message;
    void *(*cell)();
};
const SettingsOption kSettingsOptions[] = {
    {"particleSizeThreshold", 0x6bf17c99, []() -> void * { return &ParticleSizeThreshold(); }}, {"particleDensity", 0x6bf17c9a, []() -> void * { return &ParticleDensity(); }},
    {"particleScale", 0x6bf17c9b, []() -> void * { return &ParticleScale(); }},         {"maxParticlesTarget", 0x6bf17c9c, []() -> void * { return &MaxParticlesTarget(); }},
    {"particleDamping", 0x6bf17c9d, []() -> void * { return &ParticleDamping(); }},       {"particleLODOffset", 0x6bf17c9e, []() -> void * { return &ParticleLODOffset(); }},
    {"effectPriorityLevel", 0x6bf17c9f, []() -> void * { return &EffectPriorityLevel(); }},   {"effectLODSoftChange", 0x6bf17ca0, []() -> void * { return &EffectLODSoftChange(); }},
    {"effectMaxTimeDelta", 0x6bf17ca1, []() -> void * { return &EffectMaxTimeDelta(); }},    {"useEffects", 0x6bf17ca2, []() -> void * { return &UseEffects(); }},
    {"enableSnapshot", 0x6bf17ca3, []() -> void * { return &EnableSnapshot(); }},
};

// A service of the framework (RZFramework's slot 5): the object, counted, or null.
void *QueryService(uint32_t classId, uint32_t interfaceId)
{
    void *object = nullptr;
    if (cIGZFrameWork *framework = RZFramework())
        framework->GetSystemService(classId, interfaceId, reinterpret_cast<void **>(&object));
    return object;
}

// The framework's CreateInstance (the director's framework object, slot 3): an object of a class into `out`.
void CreateInstance(void *framework, uint32_t classId, uint32_t interfaceId, void **out)
{
    As<ifaces::cIGZCOM>(framework)->GetClassObject(classId, interfaceId, out);
}

} // namespace

// 0xbc7350 (cdecl): the once-a-second message to the message server, when there is one (the message handed over with no
// reference of ours).
void __cdecl cTSEffectsManager::OnTimer(void *)
{
    void *server = GetCachedMessageServer();
    if (!server) return;
    cRZMessage2Standard *message = new cRZMessage2Standard;
    As<ifaces::cIGZMessage2Standard>(message)->SetType(0x697d01ed);
    As<ifaces::cIGZMessageServer2>(server)->MessagePost(message, false);
}

// 0xbc8fa0 (slot 3): once. The message ids registered, the counters cleared, the maps object and two overlay managers
// made and started, the parser and renderer created and joined, the resource factory registered
// with the resource service, the settings service told to notify this of each option, the settings read, the plane collider
// made, the one-second timer started, the cheats registered and the debug object kept. Always true.
bool cTSEffectsManager::Init()
{
    if (mInitialized) return true;
    mInitialized = true;
    cIGZMessageTarget2 *const target = this;
    mMessageIds.AddNotifications(target, nullptr);
    std::memset(mCounters, 0, sizeof(mCounters));

    mMaps.Assign(static_cast<cITSEffectsMaps *>(new (std::nothrow) cTSEffectsMaps));
    static_cast<cITSEffectsMaps *>(mMaps.Get())->Init();
    for (int i = 0; i < 2; ++i) {
        void *memory = ::operator new(0x78, std::nothrow);
        cIGZUnknown *overlay = memory ? static_cast<cITSOverlayManager *>(cTSOverlayManager::Construct(memory, nullptr)) : nullptr;
        mSlotObjects[i].Assign(overlay);
        As<ifaces::cITSOverlayManager>(mSlotObjects[i].Get())->Init();
    }

    cIGZCOM *framework = GZCOM();
    mParser.Reset();
    CreateInstance(framework, 0x5cf9459a, 0x1cf94583, reinterpret_cast<void **>(mParser.Address()));
    framework = GZCOM();
    mRenderer.Reset();
    void *effectsParser = nullptr;
    CreateInstance(framework, 0xa956ad14, 0x6956babc, &effectsParser);
    mRenderer.mObject = static_cast<cITSEffectsParser *>(effectsParser);
    {
        auto *parser = static_cast<nGZCommandParser::cIFileParser *>(mParser.Get());
        parser->Init();
    }
    {
        auto *renderer = mRenderer.mObject;
        renderer->SetManager(static_cast<cITSEffectsManager *>(this));
        cTSEffectsCollection *const collection = this;
        mRenderer.mObject->SetDescriptions(collection);
        auto *parser = static_cast<nGZCommandParser::cIFileParser *>(mParser.Get());
        auto *base = static_cast<nGZCommandParser::cIBaseParser *>(mRenderer.mObject);
        parser->SetParser(base, 1);
    }

    RZAutoRef resourceService{QueryService(0x056b906e, 0x656b8efc)};
    if (resourceService.mObject) {
        cTSEffectsResourceFactory *factory = new (std::nothrow) cTSEffectsResourceFactory;
        if (factory) factory->AddRef();
        As<ifaces::cIGZPersistResourceManager>(resourceService.mObject)->RegisterFactory(0xea5118b5, 0xea5118b0, factory);
        if (factory) factory->Release();
    }

    ScopedRef settings{QueryService(0x0ac1887e, 0x6bb22f38)};
    if (settings.mObject) {
        for (const SettingsOption &option : kSettingsOptions) {
            const GZServiceString key(option.name);
            static_cast<cIGZPropertyManagerString *>(settings.mObject)->AddNotification(target, option.message, &key, option.cell());
        }
    }

    ApplySettings();
    if (void *server = GetCachedMessageServer())
        As<ifaces::cIGZMessageServer2>(server)->AddNotification(reinterpret_cast<ifaces::cIGZMessageTarget2 *>(target), 0x697d01ed);

    SetNamedA("plane", static_cast<common_system::cITSEffectsCollider *>(new (std::nothrow) fx::PlaneCollider));

    mTimer.SetCallback(&OnTimer, nullptr);
    mTimer.StartRepeating(1000, static_cast<cITSEffectsManager *>(this));

    ScopedRef cheats{QueryService(0x2a4915ea, 0x4a490e00)};
    if (cheats.mObject) {
        for (size_t i = 0; i < mCheats.size(); ++i)
            static_cast<cITSCheatSystem *>(cheats.mObject)->AddCommand(static_cast<nGZCommandParser::cICommand *>(mCheats[i].Get()));
    }
    cheats.ReleaseObject();

    constexpr uint32_t windowManagerIid = 0x5a4;
    ScopedRef debug{QueryService(0xa417445e, windowManagerIid)};
    mViewportService.Assign(static_cast<cIGZUnknown *>(debug.mObject));
    debug.ReleaseObject();
    settings.ReleaseObject();
    resourceService.ReleaseObject();
    return true;
}

// 0xbcaa00 (slot 4): once. The reverse: the cheats withdrawn from their service, the scene, camera and debug value dropped,
// the option notifications withdrawn, the timer stopped, the message registrations withdrawn, the aliases, triggers, maps
// object, named objects, renderer, parser and pooled effects released, then the collection's descriptions, effects and name
// index emptied (its message aliases and triggers stay). Always true.
bool cTSEffectsManager::Shutdown()
{
    if (!mInitialized) return true;
    mInitialized = false;
    mHasBaseEffects = 0;
    mViewportService.Reset();
    {
        ScopedRef cheats{QueryService(0x2a4915ea, 0x4a490e00)};
        if (cheats.mObject) {
            for (size_t i = 0; i < mCheats.size(); ++i)
                static_cast<cITSCheatSystem *>(cheats.mObject)->RemoveCommand(static_cast<nGZCommandParser::cICommand *>(mCheats[i].Get()));
        }
        cheats.ReleaseObject();
    }
    mScene.Reset();
    mCamera.Reset();
    mDebugValue[0] = -1;

    cIGZMessageTarget2 *const target = this;
    ScopedRef settings{QueryService(0x0ac1887e, 0x6bb22f38)};
    if (settings.mObject) {
        for (const SettingsOption &option : kSettingsOptions) {
            const GZServiceString key(option.name);
            static_cast<cIGZPropertyManagerString *>(settings.mObject)->RemoveNotification(target, option.message, &key);
        }
    }

    mTimer.Stop();
    if (void *server = GetCachedMessageServer()) {
        As<ifaces::cIGZMessageServer2>(server)->RemoveNotification(reinterpret_cast<ifaces::cIGZMessageTarget2 *>(target), 0x697d01ed);
        for (size_t i = 0; i < mMessageTriggers.size(); ++i)
            As<ifaces::cIGZMessageServer2>(server)->RemoveNotification(reinterpret_cast<ifaces::cIGZMessageTarget2 *>(target), mMessageTriggers[i].mMessage);
    }
    mAliases.clear();
    mTriggers.clear();
    if (mMaps.Get()) {
        static_cast<cITSEffectsMaps *>(mMaps.Get())->Shutdown();
        mMaps.Reset();
    }
    mNamedA.clear();
    mRenderer.Reset();
    {
        auto *parser = static_cast<nGZCommandParser::cIFileParser *>(mParser.Get());
        parser->Shutdown();
        mParser.Reset();
    }
    for (auto it = mPool.begin(); it != mPool.end(); ++it) {
        static_cast<cTSVisualEffect *>(it->Get())->Detach();
        it->Reset();
    }
    mPool.clear();
    mTables.clear();
    mEffects.clear();
    mEffectsByName.clear();
    mMessageIds.RemoveNotifications(target, nullptr);
    settings.ReleaseObject();
    return true;
}

// ---- pool and lookups ----

// 0xbca590 (stdcall, ret 4): a message 0x4ba66b69 carrying the text (an empty string for none) posted to the message server, when
// there is one. The message and the string are handed over with no reference of ours (the server counts the message).
void __stdcall cTSEffectsManager::SendText(const char *text)
{
    void *server = GetCachedMessageServer();
    if (!server) return;
    cRZMessage2Standard *message = new cRZMessage2Standard;
    As<ifaces::cIGZMessage2Standard>(message)->SetType(0x4ba66b69);
    cRZString *string = static_cast<cRZString *>(::operator new(sizeof(cRZString), std::nothrow));
    if (string) {
        if (text)
            string->Construct(text);
        else
            string->Construct();
    }
    As<ifaces::cIGZMessage2Standard>(message)->SetObject(string);
    As<ifaces::cIGZMessageServer2>(server)->MessagePost(message, false);
}

// The pool's new effect: operator new(400), then the constructor (0xbe86a0). Out of line so a test can stand in for it.
__declspec(noinline) cITSVisualEffect *cTSEffectsManager::NewVisualEffect()
{
    return new (std::nothrow) cTSVisualEffect;
}

// 0xbc9ab0: a free effect is taken back (its index moves from the free list to the pending list); otherwise a new one is made,
// its index (the pool's size) queued as pending and the effect put into the pool, counted.
cITSVisualEffect *cTSEffectsManager::AcquireEffect()
{
    if (!mFree.empty()) {
        mPending.push_back(mFree.back());
        mFree.pop_back();
        return mPool[mPending.back()].Get();
    }
    cITSVisualEffect *effect = NewVisualEffect();
    mPending.push_back(static_cast<uint32_t>(mPool.size()));
    const EffectRef held(effect);
    mPool.push_back(held);
    return effect;
}

// 0xbc8590: of the effects under the name (the key is lower case), the one with the highest variant the detail level allows
// (1 to mMaxVariant); -1 when none.
int32_t cTSEffectsManager::FindEffectIndex(const std::string &key)
{
    const auto range = mEffectsByName.equal_range(key);
    uint32_t best = 0;
    int32_t index = -1;
    for (auto it = range.first; it != range.second; ++it) {
        const uint32_t variant = mEffects[it->second].mVariant;
        if (variant <= static_cast<uint32_t>(mMaxVariant) && best < variant) {
            index = static_cast<int32_t>(it->second);
            best = variant;
        }
    }
    return index;
}

// 0xbc8620: the same for the effect a message-alias pair maps to (one effect per pair); -1 when the pair has none.
int32_t cTSEffectsManager::FindAliasIndex(uint32_t first, uint32_t second)
{
    const auto found = mAliases.find(fx::AliasKey{first, second});
    if (found == mAliases.end()) return -1;
    const uint32_t variant = mEffects[found->second].mVariant;
    if (variant <= static_cast<uint32_t>(mMaxVariant) && 0 < variant) return static_cast<int32_t>(found->second);
    return -1;
}

// 0xbc9e20: the renderer told whether the flag bit 1 is set (its slot 4), then the parser's message sent: its text when the
// parser (slot 7) has no changes, else none.
__declspec(noinline) void cTSEffectsManager::ApplyParserState()
{
    auto *renderer = mRenderer.mObject;
    renderer->SetFlag1d0((mFlags >> 1) & 1);
    auto *parser = static_cast<nGZCommandParser::cIFileParser *>(mParser.Get());
    if (!parser->RunFiles()) {
        auto *object = parser->GetParser();
        SendText(object->GetText());
        return;
    }
    SendText(nullptr);
}

// ---- creation ----

// 0xbc61e0 (ret 0xc): an effect for a message-alias pair (not in a bad state). A pair mapping to no usable effect (-1) that
// has no entry at all is reported to the effects service (slot 0x22 with -1) and fails; otherwise an effect is taken from the
// pool, attached, given the pair and the index, and for a real index described (0xbe9670), the pending ones activated and
// the service told (slot 0x23). The effect is handed out counted.
bool cTSEffectsManager::CreateEffect(uint32_t first, uint32_t second, void **out)
{
    if (!out || mState == 1) return 0;
    const int32_t index = FindAliasIndex(first, second);
    if (index < 0 && mAliases.find(fx::AliasKey{first, second}) == mAliases.end()) {
        ScopedRef service{nullptr};
        if (cIGZFrameWork *framework = RZFramework())
            framework->GetSystemService(0x8d127822, 0x6d1922a7, reinterpret_cast<void **>(&service.mObject));
        if (service.mObject) static_cast<EffectsStatistics *>(service.mObject)->MissingAlias(index);
        service.ReleaseObject();
        return 0;
    }
    cITSVisualEffect *effect = AcquireEffect();
    auto *visual = static_cast<cTSVisualEffect *>(effect);
    visual->Attach(static_cast<cITSEffectsManager *>(this));
    visual->mFirstAlias = first;
    visual->mSecondAlias = second;
    visual->mEffectIndex = index;
    if (index >= 0) {
        visual->Describe(&mEffects[index]);
        FlushPending();
        ScopedRef service{nullptr};
        if (cIGZFrameWork *framework = RZFramework())
            framework->GetSystemService(0x8d127822, 0x6d1922a7, reinterpret_cast<void **>(&service.mObject));
        if (service.mObject) static_cast<EffectsStatistics *>(service.mObject)->CreatedAlias(index);
        service.ReleaseObject();
    }
    *out = effect;
    effect->AddRef();
    return 1;
}

// 0xbc6360 (ret 8): an effect by name (not in a bad state, the name given and the output wanted). The name goes lower case
// into the scratch key; with no usable variant the creation fails when the name is not known at all (the effects service told,
// slot 0x20, with the name) and goes on with index -1 when it is. Otherwise as CreateEffect: a pool effect, attached, named,
// indexed, and for a real index described, the pending ones activated and the service told (slot 0x21, the name).
bool cTSEffectsManager::CreateVisualEffect(const char *name, void **out)
{
    if (mState == 1 || !name || *name == 0 || !out) return 0;
    SetScratchLower(name);
    const int32_t index = FindEffectIndex(mScratch);
    bool failed = false;
    if (index < 0) {
        const std::string copy(mScratch.c_str());
        failed = !HasEffectName(copy);
    }
    if (failed) {
        ScopedRef service{nullptr};
        if (cIGZFrameWork *framework = RZFramework())
            framework->GetSystemService(0x8d127822, 0x6d1922a7, reinterpret_cast<void **>(&service.mObject));
        if (service.mObject) {
            cRZString text(name);
            static_cast<EffectsStatistics *>(service.mObject)->MissingName(&text);
        }
        service.ReleaseObject();
        return 0;
    }
    cITSVisualEffect *effect = AcquireEffect();
    auto *visual = static_cast<cTSVisualEffect *>(effect);
    visual->Attach(static_cast<cITSEffectsManager *>(this));
    std::string &effectName = visual->mName;
    effectName.assign(mScratch.c_str(), mScratch.size());
    visual->mEffectIndex = index;
    if (index >= 0) {
        visual->Describe(&mEffects[index]);
        FlushPending();
        ScopedRef service{nullptr};
        if (cIGZFrameWork *framework = RZFramework())
            framework->GetSystemService(0x8d127822, 0x6d1922a7, reinterpret_cast<void **>(&service.mObject));
        if (service.mObject) {
            cRZString text(name);
            static_cast<EffectsStatistics *>(service.mObject)->CreatedName(&text);
        }
        service.ReleaseObject();
    }
    *out = effect;
    effect->AddRef();
    return 1;
}

// ---- loading ----

// 0xbc9840: the collection emptied, then every effects resource the resource manager lists (its slot 19 for the keys of type
// 0xea5118b0, sorted by instance) loaded into it (an instance 1 sets the byte at +0x8c), the parser given the files of the
// first path list (type 5; the byte set) and the existing ones of the second (type 4), the parser's state applied, its message
// sent, the renderer told (slot 6) and the collection linked.
void cTSEffectsManager::LoadEffects()
{
    Clear();
    RZAutoRef manager{nullptr};
    if (cIGZFrameWork *framework = RZFramework())
        framework->GetSystemService(0x56b906e, 0x656b8efc, reinterpret_cast<void **>(&manager.mObject));
    if (manager.mObject) {
        struct Key {
            uint32_t word[4];
        };
        ServiceBlockVector keys{};
        void *resource = nullptr;
        if (As<ifaces::cIGZPersistResourceManager>(manager.mObject)->GetResourceKeyListOfType(&keys, 0xea5118b0)) {
            auto *first = static_cast<Key *>(keys.mFirst);
            auto *last = static_cast<Key *>(keys.mLast);
            std::sort(first, last, [](const Key &a, const Key &b) { return a.word[2] < b.word[2]; });
            for (uint32_t i = 0; i < static_cast<uint32_t>(last - first); ++i) {
                const Key *key = first + i;
                if (resource) {
                    void *old = resource;
                    resource = nullptr;
                    static_cast<cIGZUnknown *>(old)->Release();
                }
                // The callee answers in al only (its declaration says a word): test the low byte, as the original does.
        if (static_cast<uint8_t>(As<ifaces::cIGZPersistResourceManager>(manager.mObject)->GetPrivateResource(reinterpret_cast<const struct cGZPersistResourceKey *>(key), 0xca51189b, &resource, 0, 0))) {
                    cTSEffectsCollection *collection = this;
                    static_cast<cITSEffectsResource *>(resource)->MergeInto(collection);
                    if (key->word[2] == 1) mHasBaseEffects = 1;
                }
            }
        }
        keys.FreeBlock();
        if (resource) static_cast<cIGZUnknown *>(resource)->Release();
    }
    auto *parser = static_cast<nGZCommandParser::cIFileParser *>(mParser.Get());
    if (!mPathsA.empty()) {
        for (const fx::PathString &path : mPathsA)
            parser->AddFile(path.mString.c_str(), 5);
        mHasBaseEffects = 1;
    }
    for (const fx::PathString &path : mPathsB)
        if (cRZFile::PathExists(reinterpret_cast<const cIGZString &>(path)))
            parser->AddFile(path.mString.c_str(), 4);
    ApplyParserState();
    auto *object = parser->GetParser();
    SendText(object->GetText());
    mRenderer.mObject->Apply();
    Link();
    manager.ReleaseObject();
}

// ---- lists ----

// 0xbc8760 (ret 8): the list emptied, then a row for each live, shown active effect that has an effect description (the byte
// at +0x38 clear, the one at +0x3b set, an index) and matches the filter (a wildcard on its name; none: all): its name, its
// description's variant and the effect, counted.
void cTSEffectsManager::ListActive(void *out, const char *filter)
{
    auto &list = *static_cast<std::vector<fx::EffectListEntry> *>(out);
    list.clear();
    for (uint32_t i = 0; i < mActive.size(); ++i) {
        auto *effect = static_cast<cTSVisualEffect *>(mPool[mActive[i]].Get());
        if (effect->mIsChild != 0 || effect->mRunning == 0 ||
            effect->mEffectIndex < 0)
            continue;
        const std::string &name = effect->mName;
        if (filter && !RZWildcard::MatchCase(name.c_str(), filter, 0)) continue;
        fx::EffectListEntry entry;
        entry.mName.mString.assign(name.c_str(), name.size());
        entry.mVariant = mEffects[effect->mEffectIndex].mVariant;
        if (entry.mObject != effect) {
            effect->AddRef();
            cIGZUnknown *old = entry.mObject;
            entry.mObject = effect;
            if (old) old->Release();
        }
        list.push_back(entry);
    }
}

// 0xbc8900 (ret 8): the list emptied, then a row for each named effect description (in the name map's order) matching the
// filter: the name, the description's index and variant, and with the flag bit 1 the name the renderer (its slot 5) gives it.
void cTSEffectsManager::ListEffects(void *out, const char *filter)
{
    auto &list = *static_cast<std::vector<fx::EffectListEntry> *>(out);
    list.clear();
    for (const auto &named : mEffectsByName) {
        if (filter && !RZWildcard::MatchCase(named.first.c_str(), filter, 0)) continue;
        fx::EffectListEntry entry;
        entry.mName.mString.assign(named.first.c_str(), named.first.size());
        entry.mIndex = static_cast<int32_t>(named.second);
        entry.mVariant = mEffects[named.second].mVariant;
        if ((mFlags >> 1) & 1) {
            auto *renderer = mRenderer.mObject;
            const char *resolved = renderer->FindLocation(entry.mName.mString.c_str(), entry.mVariant);
            if (resolved) entry.mResolved.mString.assign(resolved, std::strlen(resolved));
        }
        list.push_back(entry);
    }
}

// ---- messages ----

namespace {

// The option messages' target: the word (or byte) the options' value is stored to, and whether the message carried one.
template <class T> bool StoreOption(cIGZMessage2Standard *message, T &value, bool &changed)
{
    if (message->HasData2()) {
        if (const uint8_t *data = static_cast<const uint8_t *>(message->GetVoid2())) {
            std::memcpy(&value, data + sizeof(void *), sizeof(value));
            changed = true;
        }
    }
    return false;
}

} // namespace

// 0xbc66d0 (this = the message target face): a message with a trigger starts its effect (a message trigger names an effect: made
// with CreateVisualEffect, placed at the centre of the first view's rectangle on its ground height (translation only) and
// started) and is then handled by id: 0x697d01ed reloads; the debug messages set their group of debug bits from the data word
// (one bit for each value); the option messages (0x6bf17c99 to 0x6bf17ca3) store the value they carry in the option's global
// and flag the options changed (for Update). 1 when handled as reload or debug bits, else 0.
bool cTSEffectsManager::DoMessage(void *messagePointer)
{
    auto *message = static_cast<cIGZMessage2Standard *>(messagePointer);
    const uint32_t id = message->GetType();
    if (!mTriggers.empty()) {
        const auto trigger = mTriggers.find(id);
        if (trigger != mTriggers.end()) {
            void *effect = nullptr;
            if (CreateVisualEffect(mMessageTriggers[trigger->second].mEffect.c_str(), &effect)) {
                auto *view = static_cast<cITSEffectsMaps *>(GetBCC());
                auto *object = static_cast<cITSEffectMap *>(view->GetMap(0));
                float x = 0.0f, y = 0.0f, z = 0.0f;
                if (object) {
                    float first = 0.0f, second = 0.0f, third = 0.0f, fourth = 0.0f;
                    object->GetBounds(&first, &second, &third, &fourth);
                    y = (second + fourth) * 0.5f;
                    x = (first + third) * 0.5f;
                    z = object->GetHeight(x, y);
                }
                fx::EffectsTransform placement{};
                placement.Reset();
                placement.flags |= fx::EffectsTransform::kTranslated;
                ++placement.Version();
                placement.translation.x = x;
                placement.translation.y = y;
                placement.translation.z = z;
                static_cast<cITSVisualEffect *>(effect)->UpdateFrom(&placement);
                static_cast<cITSVisualEffect *>(effect)->StartEffect(0);
            }
            if (effect) static_cast<cIGZUnknown *>(effect)->Release();
        }
    }
    switch (id) {
    case 0x697d01ed:
        Reload();
        return true;
    case 0x122ced69:
        SetDebugBit(4, message->GetData1() == 1);
        SetDebugBit(5, message->GetData1() == 2);
        SetDebugBit(6, message->GetData1() == 3);
        return true;
    case 0x322ced70:
        SetDebugBit(7, message->GetData1() == 1);
        SetDebugBit(8, message->GetData1() == 2);
        SetDebugBit(9, message->GetData1() == 3);
        return true;
    case 0x522ced95:
        SetDebugBit(0x10, message->GetData1() == 1);
        SetDebugBit(0x11, message->GetData1() == 2);
        return true;
    case 0xb23b7d6f:
        SetDebugBit(0x12, message->GetData1() == 1);
        return true;
    case 0xd23b7d7c:
        SetDebugBit(10, message->GetData1() == 1);
        return true;
    case 0xb23b7d66:
        SetDebugBit(0xc, message->GetData1() == 0);
        SetDebugBit(0xd, message->GetData1() == 1);
        SetDebugBit(0xe, message->GetData1() == 2);
        SetDebugBit(0xf, message->GetData1() == 3);
        return true;
    case 0x6bf17c99: return StoreOption(message, ParticleSizeThreshold().mValue, mSettingsDirty);
    case 0x6bf17c9a: return StoreOption(message, ParticleDensity().mValue, mSettingsDirty);
    case 0x6bf17c9b: return StoreOption(message, ParticleScale().mValue, mSettingsDirty);
    case 0x6bf17c9c: return StoreOption(message, MaxParticlesTarget().mValue, mSettingsDirty);
    case 0x6bf17c9d: return StoreOption(message, ParticleDamping().mValue, mSettingsDirty);
    case 0x6bf17c9e: return StoreOption(message, ParticleLODOffset().mValue, mSettingsDirty);
    case 0x6bf17c9f: return StoreOption(message, EffectPriorityLevel().mValue, mSettingsDirty);
    case 0x6bf17ca0: return StoreOption(message, EffectLODSoftChange().mValue, mSettingsDirty);
    case 0x6bf17ca1: return StoreOption(message, EffectMaxTimeDelta().mValue, mSettingsDirty);
    case 0x6bf17ca2: return StoreOption(message, UseEffects().mValue, mSettingsDirty);
    case 0x6bf17ca3: return StoreOption(message, EnableSnapshot().mValue, mSettingsDirty);
    default: return false;
    }
}

// ---- cITSEffectsManager ----

// 0xbca680 (ret 8): both path lists emptied, then each non-null path put into its list.
void cTSEffectsManager::SetPaths(const char *first, const char *second)
{
    mPathsA.clear();
    mPathsB.clear();
    cTSEffectsManager::AddPaths(first, second);
}

// 0xbc5c10 (ret 8): each non-null path put at the front of its list (a cRZString of it copied in, 0xbcc740).
void cTSEffectsManager::AddPaths(const char *first, const char *second)
{
    if (first) {
        const fx::PathString path(first);
        mPathsA.push_front(path);
    }
    if (second) {
        const fx::PathString path(second);
        mPathsB.push_front(path);
    }
}

// 0xbca7c0 (ret 8): bits 0-2 of the flags.
void cTSEffectsManager::SetFlag(uint32_t bit, bool on)
{
    if (bit >= 3) return;
    const uint32_t mask = 1u << (bit & 31);
    if (on)
        mFlags |= mask;
    else
        mFlags &= ~mask;
}

// 0xbc86c0 (ret 4)
bool cTSEffectsManager::GetFlag(uint32_t bit)
{
    if (bit >= 3) return false;
    return (mFlags & (1u << (bit & 31))) != 0;
}

// 0xbc5b20 (ret 4): every resource key's resource (the resource manager's slot 5, interface 0xca51189b) parses itself into
// the collection face (its slot 5).
void cTSEffectsManager::ParseResources(const void *keys)
{
    struct KeyVector {
        const uint8_t *first;
        const uint8_t *last;
    };
    const auto *vector = static_cast<const KeyVector *>(keys);
    uint32_t count = static_cast<uint32_t>((vector->last - vector->first) >> 4);
    if (count == 0) return;
    RZAutoRef manager{nullptr};
    if (cIGZFrameWork *framework = RZFramework())
        framework->GetSystemService(0x56b906e, 0x656b8efc, reinterpret_cast<void **>(&manager.mObject));
    uint32_t offset = 0;
    do {
        void *resource = nullptr;
        // The callee answers in al only (its declaration says a word): test the low byte, as the original does.
        if (static_cast<uint8_t>(As<ifaces::cIGZPersistResourceManager>(manager.mObject)->GetPrivateResource(reinterpret_cast<const struct cGZPersistResourceKey *>(vector->first + offset), 0xca51189b, &resource, 0, 0))) {
            cTSEffectsCollection *collection = this;
            static_cast<cITSEffectsResource *>(resource)->MergeInto(collection);
        }
        if (resource) static_cast<cIGZUnknown *>(resource)->Release();
        offset += 0x10;
    } while (--count != 0);
    manager.ReleaseObject();
}

// 0xbc8e20 (ret 4): whether an effect of the name (lower-cased into the scratch key) has the 16-bit variant.
bool cTSEffectsManager::HasEffectVariant(const void *nameAndVariant)
{
    const auto &key = *static_cast<const EffectNameAndVariant *>(nameAndVariant);
    const auto *name = &key.name;
    if (&mScratch != &name->mString) mScratch.assign(name->mString.data(), name->mString.size());
    LowerInPlace(mScratch);
    const int16_t variant = key.variant;
    const auto range = mEffectsByName.equal_range(mScratch);
    int32_t index = -1;
    for (auto it = range.first; it != range.second; ++it) {
        if (static_cast<int16_t>(mEffects[it->second].mVariant) == variant) {
            index = static_cast<int32_t>(it->second);
            break;
        }
    }
    return index != -1;
}

// 0xbc8f00 (ret 4): false for a null or empty name; else whether an effect has the name (lower-cased).
bool cTSEffectsManager::HasEffect(const char *name)
{
    if (!name || *name == 0) return false;
    SetScratchLower(name);
    return HasEffectName(mScratch);
}

// 0xbc8d90 (this = the collection face): whether the effects map has the key.
bool cTSEffectsManager::HasEffectName(const std::string &name)
{
    return mEffectsByName.find(name) != mEffectsByName.end();
}

// 0xbca860 (ret 4): state 1 drops every effect; entering or leaving 3 hides and suspends (slots 8, 7) every pool effect,
// entering or leaving 2 suspends them.
void cTSEffectsManager::SetState(int32_t state)
{
    if (state == mState) return;
    if (state == 1) {
        ReleaseAllEffects();
        mState = 1;
        return;
    }
    if (state == 3 || mState == 3) {
        for (auto it = mPool.begin(); it != mPool.end(); ++it) {
            it->Get()->SetHidden(state == 3);
            it->Get()->SetSuspended(state == 3);
        }
    }
    if (state == 2 || mState == 2) {
        for (auto it = mPool.begin(); it != mPool.end(); ++it) it->Get()->SetSuspended(state == 2);
    }
    mState = state;
}

// 0xbca380 (ret 4): the detail from a maximum: the first call after SetDetail (or construction) jumps to 5 when the level
// was at the top; the level becomes the maximum less the bias (at least 1), truncated.
void cTSEffectsManager::SetMaxDetail(uint32_t detail)
{
    bool forced = false;
    if (!mMaxDetail && static_cast<double>(mDetailLevel) + 1e-05 >= static_cast<double>(4.9999f)) {
        mDetail = 5;
        forced = true;
        mDetailLevel = 5.0f;
    }
    mMaxDetail = true;
    mDetailIsMax = 1;
    float level = static_cast<float>(detail) - mDetailBias;
    level = level > 1.0f ? level : 1.0f;
    const int32_t value = static_cast<int32_t>(static_cast<int64_t>(level));
    const int32_t previous = mDetail;
    if (value != previous || forced) {
        mPreviousDetailLevel = mDetailLevel;
        mPreviousDetail = previous;
        mDetail = value;
        mParams.mDetailFraction = 0.0f;
        mDetailLevel = static_cast<float>(static_cast<uint32_t>(value));
        if (value != previous) RefreshDetail();
    }
}

// 0xbca470 (ret 4): the detail level (less the bias) clamped to [1, 4.9999]; its floor is the detail, the rest the fraction.
void cTSEffectsManager::SetDetail(float detail)
{
    const float kTop = 4.9999f;
    bool forced = false;
    if (mMaxDetail && mDetailLevel > kTop) {
        mDetailLevel = kTop;
        mDetail = 4;
        forced = true;
    }
    const float value = detail - mDetailBias;
    mMaxDetail = false;
    mDetailIsMax = 0;
    float level = 1.0f;
    if (!(1.0f > value)) level = kTop < value ? kTop : value;
    if (level != mDetailLevel || forced) {
        mPreviousDetailLevel = mDetailLevel;
        const int32_t previous = mDetail;
        mDetailLevel = level;
        mPreviousDetail = previous;
        const int32_t floor = FloorToInt(level);
        mDetail = floor;
        mParams.mDetailFraction = level - static_cast<float>(floor);
        if (floor != previous) RefreshDetail();
    }
}

// 0xbca580 (ret 4)
void cTSEffectsManager::SetTimeMode(int32_t mode)
{
    mTimeMode = mode;
}

// 0xbc6f80 (ret 8): Update (slot 19) with the milliseconds in seconds.
void cTSEffectsManager::UpdateMs(uint32_t elapsedMs, uint32_t simElapsedMs)
{
    Update(static_cast<float>(elapsedMs) * 0.001f, static_cast<float>(simElapsedMs) * 0.001f);
}

// 0xbc8d80 (slots 21 and 22)
EffectsParameters *cTSEffectsManager::GetParams()
{
    return &mParams;
}

EffectsParameters *cTSEffectsManager::GetParams2()
{
    return &mParams;
}

// Folded 0x238f10: +0x84.
int32_t cTSEffectsManager::GetState()
{
    return mState;
}

// 0xbc7340
void *cTSEffectsManager::GetBCC()
{
    return mMaps.Get();
}

// 0xbca1d0 (ret 8)
void cTSEffectsManager::SetSlotObject(int32_t index, cIGZUnknown *object)
{
    mSlotObjects[index].Assign(object);
}

// 0xbc9e10 (ret 4)
cIGZUnknown *cTSEffectsManager::GetSlotObject(int32_t index)
{
    return mSlotObjects[index].Get();
}

// 0xbc9f10 (ret 8): the object under the lower-cased name (an entry made when missing), counted.
void cTSEffectsManager::SetNamedA(const char *name, cIGZUnknown *object)
{
    SetScratchLower(name);
    std::string key(mScratch.c_str());
    mNamedA[std::move(key)].Assign(object);
}

// 0xbc5df0 (ret 4): the object under the lower-cased name, null when there is none (not counted).
cIGZUnknown *cTSEffectsManager::GetNamedA(const char *name)
{
    SetScratchLower(name);
    const std::string key(mScratch.c_str());
    const auto found = mNamedA.find(key);
    if (found != mNamedA.end()) return found->second.Get();
    return nullptr;
}

// 0xbca070 (ret 8): as SetNamedA, the second map.
void cTSEffectsManager::SetNamedB(const char *name, cIGZUnknown *object)
{
    SetScratchLower(name);
    std::string key(mScratch.c_str());
    mNamedB[std::move(key)].Assign(object);
}

// 0xbc5f20 (ret 4): as GetNamedA, the second map.
cIGZUnknown *cTSEffectsManager::GetNamedB(const char *name)
{
    SetScratchLower(name);
    const std::string key(mScratch.c_str());
    const auto found = mNamedB.find(key);
    if (found != mNamedB.end()) return found->second.Get();
    return nullptr;
}

// 0xbca340 (ret 8): the wanted debug bits (Update applies them).
void cTSEffectsManager::SetDebugBit(uint32_t bit, bool on)
{
    if (bit >= 32) return;
    const uint32_t mask = 1u << bit;
    if (on)
        mWantedDebugBits |= mask;
    else
        mWantedDebugBits &= ~mask;
}

// 0xbc5d20 (ret 4): the applied debug bits.
bool cTSEffectsManager::GetDebugBit(uint32_t bit)
{
    if (bit >= 32) return false;
    return (mDebugBits & (1u << bit)) != 0;
}

// 0xbc9e80: the renderer's second virtual base, null without a renderer.
void *cTSEffectsManager::GetRendererBase()
{
    if (!mRenderer.mObject) return nullptr;
    return static_cast<nGZCommandParser::cIBaseParser *>(mRenderer.mObject);
}

// Folded 0x148ba0: +0x18, the effects map's size.
uint32_t cTSEffectsManager::GetEffectNameCount()
{
    return static_cast<uint32_t>(mEffectsByName.size());
}

// 0xbc8cb0 (ret 4): one line of statistics through the output's slot 31 (a printf).
void cTSEffectsManager::PrintStats(void *out)
{
    const int32_t freeCount = static_cast<int32_t>(mFree.size());
    const int32_t activeCount = static_cast<int32_t>(mActive.size());
    const int32_t detail = FloorToInt(static_cast<float>(mDetail) + mParams.mDetailFraction + 0.5f);
    static_cast<cIGZString *>(out)->Sprintf(
        "Effects: LOD: %d Active:%d Live:%d Free:%d, tex pts: %d/%d, model pts: %d/%d, meta pts: %d, density: %f, decals: %d\n",
        detail, mActiveCount, activeCount, freeCount, mCounters[3], mCounters[2], mCounters[5], mCounters[4], mCounters[6],
        static_cast<double>(mParams.mParticleDensity), mCounters[7]);
}

// 0xbc8c20 (ret 0x10): up to `count` effect names (map order; those matching `filter` when given, RZWildcard::MatchCase) copied into
// consecutive `size`-byte slots of *buffer, each cut to size - 1 and terminated. Returns how many.
int32_t cTSEffectsManager::CopyEffectNames(char **buffer, int32_t count, int32_t size, const char *filter)
{
    int32_t copied = 0;
    char *out = *buffer;
    for (auto it = mEffectsByName.begin(); it != mEffectsByName.end(); ++it) {
        if (count <= copied) return copied;
        if (filter &&
            !RZWildcard::MatchCase(it->first.c_str(), filter, 0))
            continue;
        strncpy(out, it->first.c_str(), static_cast<size_t>(size - 1));
        out += size;
        ++copied;
        out[-1] = 0;
    }
    return copied;
}

// 0xbca810 (ret 4): a different scene drops every effect first.
void cTSEffectsManager::SetScene(cIGZUnknown *scene)
{
    if (mScene.Get() && mScene.Get() != scene) ReleaseAllEffects();
    mScene.Assign(scene);
}

// 0xbca920 (ret 4)
void cTSEffectsManager::SetCamera(cIGZUnknown *camera)
{
    mCamera.Assign(camera);
}

// 0xbca960 (ret 4): the camera, then (with one) every live, shown active effect re-attached (cTSVisualEffect::Follow).
void cTSEffectsManager::SetCameraAndRefresh(cIGZUnknown *camera)
{
    mCamera.Assign(camera);
    if (!mCamera.Get()) return;
    for (uint32_t i = 0; i < mActive.size(); ++i) {
        auto *effect = static_cast<cTSVisualEffect *>(mPool[mActive[i]].Get());
        if (effect->mIsChild == 0 && effect->mRunning != 0 &&
            (effect->mFlags & 1) == 0 && ((effect->mFlags >> 1) & 1) == 0)
            effect->Follow();
    }
}

// 0xbca330
cIGZUnknown *cTSEffectsManager::GetScene()
{
    return mScene.Get();
}

// 0xbcbde0
cIGZUnknown *cTSEffectsManager::GetCamera()
{
    return mCamera.Get();
}

// 0xbca250: with the debug setting at 0x107d57c on, a value from the service 0x8af76dc8 (its object's slot 7 for the pair
// its slot 5 gave once); else -1.
int32_t cTSEffectsManager::GetDebugValue()
{
    ScopedRef service{nullptr};
    if (cIGZFrameWork *framework = RZFramework())
        framework->GetSystemService(0x8af76dc8, 0x4af76d8c, reinterpret_cast<void **>(&service.mObject));
    auto *object = static_cast<nTSSG::cITSRenderTargetTextureManager *>(
        static_cast<cITSCommonSystem *>(service.mObject)->GetRenderTargetTextureManager());
    service.ReleaseObject();
    if (EnableSnapshot().mValue != 0 && object) {
        if (mDebugValue[0] == -1) {
            const auto region = object->Allocate(1, 1, 4);
            mDebugValue[0] = region.page;
            mDebugValue[1] = region.region;
        }
        return static_cast<int32_t>(object->GetTextureId(mDebugValue[0], mDebugValue[1]));
    }
    return -1;
}

// ---- the collection face ----

// 0xbc5d50: the message triggers unregistered (the server's slot 6), the alias and trigger maps emptied, then the
// collection's Clear.
void cTSEffectsManager::Clear()
{
    cIGZUnknown *server = MessageServer();
    if (server && !mMessageTriggers.empty()) {
        cIGZMessageTarget2 *target = this;
        for (uint32_t i = 0; i < mMessageTriggers.size(); ++i)
            As<ifaces::cIGZMessageServer2>(server)->RemoveNotification(reinterpret_cast<ifaces::cIGZMessageTarget2 *>(target), mMessageTriggers[i].mMessage);
    }
    mAliases.clear();
    mTriggers.clear();
    cTSEffectsCollection::Clear();
}

// 0xbc73d0: each alias's message pair maps to every effect of its name (the first mapping kept); each trigger's message to
// its index (the last kept); then every trigger's message registered with the server (slot 5).
void cTSEffectsManager::Link()
{
    cTSEffectsCollection::Link();
    for (uint32_t i = 0; i < mMessageAliases.size(); ++i) {
        const EffectMessageAlias &alias = mMessageAliases[i];
        const auto range = mEffectsByName.equal_range(alias.mEffect);
        for (auto it = range.first; it != range.second; ++it)
            mAliases.emplace(fx::AliasKey{alias.mFirst, alias.mSecond}, it->second);
    }
    for (uint32_t i = 0; i < mMessageTriggers.size(); ++i) mTriggers[mMessageTriggers[i].mMessage] = i;
    cIGZUnknown *server = MessageServer();
    if (server && !mMessageTriggers.empty()) {
        cIGZMessageTarget2 *target = this;
        for (uint32_t i = 0; i < mMessageTriggers.size(); ++i)
            As<ifaces::cIGZMessageServer2>(server)->AddNotification(reinterpret_cast<ifaces::cIGZMessageTarget2 *>(target), mMessageTriggers[i].mMessage);
    }
}

// ---- non-virtual members ----

// 0xbcb1a0: every pool effect told (its +4 face's slot 1) and released, the active and free lists and the pool emptied.
void cTSEffectsManager::ReleaseAllEffects()
{
    for (auto it = mPool.begin(); it != mPool.end(); ++it) {
        static_cast<cTSVisualEffect *>(it->Get())->Detach();
        it->Reset();
    }
    mActive.clear();
    mFree.clear();
    mPool.clear();
}

void cTSEffectsManager::SendChildBlend(const EffectComponent &component, cTSVisualChild &child)
{
    using fx::Add;
    using fx::Mul;
    using fx::Sub;
    float values[6];
    const int32_t low = component.mMinDetail;
    const int32_t high = component.mMaxDetail;
    if (low < high - 1) {
        const float start[3] = {component.mBlend[0], component.mBlend[2], component.mBlend[4]};
        const float end[3] = {component.mBlend[1], component.mBlend[3], component.mBlend[5]};
        const int32_t level = mDetail - low;
        const float span = static_cast<float>(high - low);
        const float here = static_cast<float>(level) / span;
        const float next = static_cast<float>(level + 1) / span;
        for (int i = 0; i < 3; ++i) {
            const float range = Sub(end[i], start[i]);
            values[i] = Add(Mul(range, here), start[i]);
            values[3 + i] = mMaxDetail ? values[i] : Add(Mul(range, next), start[i]);
        }
    } else {
        values[0] = component.mBlend[0];
        values[1] = component.mBlend[2];
        values[2] = component.mBlend[4];
        values[3] = component.mBlend[1];
        values[4] = component.mBlend[3];
        values[5] = component.mBlend[5];
    }
    child.effect->HandleEvent(0x101, values, 6);
}

void cTSEffectsManager::MakeChild(const EffectComponent &component, cTSVisualChild &child, cITSComponentEffect **link)
{
    const auto assign = [&child](cITSComponentEffect *effect) {
        cITSComponentEffect *const old = child.effect;
        if (effect == old) return;
        if (effect) effect->AddRef();
        child.effect = effect;
        if (old) old->Release();
    };
    auto *const owner = static_cast<cIGZUnknown *>(static_cast<cITSEffectsManager *>(this));
    if (component.mType == 0) {
        auto *const visual = static_cast<cTSVisualEffect *>(AcquireEffect());
        cITSComponentEffect *const face = visual;
        face->Attach(owner);
        visual->mName = component.mName;
        const int32_t index = FindEffectIndex(component.mName);
        visual->mEffectIndex = index;
        if (index >= 0) visual->Describe(&mEffects[index]);
        visual->mIsChild = 1;
        assign(face);
    } else if (component.mType >= 1) {
        const int32_t index = component.mIndex;
        if (index < 0) return;
        const auto &descriptions = mTables.data()[component.mType - 1].mDescriptions;
        if (static_cast<size_t>(index) >= descriptions.size()) return;
        assign(descriptions[index].Get()->CreateEffect());
        if (child.effect) {
            child.effect->Attach(owner);
            if (component.mComponentFlags & 2) {
                if (*link) (*link)->SetFollower(child.effect);
                *link = (component.mComponentFlags & 4) ? nullptr : child.effect;
            } else {
                *link = nullptr;
            }
        }
    }
    child.flags = component.mComponentFlags;
}

void cTSEffectsManager::ApplyDetail(cITSVisualEffect *effectFace, bool activate, uint32_t changedBits)
{
    auto *const effect = static_cast<cTSVisualEffect *>(effectFace);
    std::vector<cTSVisualChild> &children = effect->mChildren;
    bool changed = false;

    if (mReloading) {
        for (size_t i = 0; i < children.size(); ++i) {
            cTSVisualChild &child = children.data()[i];
            child.effect->Stop(1);
            child.effect->Detach();
            if (cITSComponentEffect *const old = child.effect) {
                child.effect = nullptr;
                old->Release();
            }
        }
        children.clear();
        const int32_t index = effect->mName.empty() ? FindAliasIndex(effect->mFirstAlias, effect->mSecondAlias)
                                                    : FindEffectIndex(effect->mName);
        effect->mEffectIndex = index;
        if (index >= 0) effect->mDescription = &mEffects[index];
    }
    if (effect->mEffectIndex < 0) return;

    const uint32_t stopNow = (changedBits & 0x80800) ? 1 : mStopImmediately;
    const EffectEntry *const entry = &mEffects.data()[effect->mEffectIndex];

    // The children that stay move down over those dropped.
    if (!children.empty()) {
        size_t kept = 0;
        for (size_t i = 0; i < children.size(); ++i) {
            cTSVisualChild &child = children.data()[i];
            const EffectComponent &component = entry->mComponents.data()[child.componentIndex];
            bool keep = Shown(component, mDetail, mDetailIsMax, mDebugBits);
            if (!keep) {
                child.effect->Stop(stopNow);
                keep = stopNow == 0 && child.effect->IsRunning();
            }
            if (!keep) {
                child.effect->Detach();
                if (cITSComponentEffect *const old = child.effect) {
                    child.effect = nullptr;
                    old->Release();
                }
                changed = true;
                continue;
            }
            if (mDetailLevel != mPreviousDetailLevel) SendChildBlend(component, child);
            if (i != kept) children.data()[kept] = child;
            ++kept;
        }
        children.erase(children.begin() + kept, children.end());
    }

    // The components to make. Those of one random group (+0x7c, consecutive) share a roll out of 0x10000, each taking its
    // weight (+0x7e) of the range; once one is reached the roll is out of range for the rest of the group.
    const size_t count = entry->mComponents.size();
    uint32_t group = 0;
    uint32_t roll = 0;
    uint32_t sum = 0;
    cITSComponentEffect *link = nullptr;
    bool skipNext = false;
    for (size_t i = 0; i < count; ++i) {
        const EffectComponent &component = entry->mComponents.data()[i];
        const bool shownNow = Shown(component, mDetail, mDetailIsMax, mDebugBits);
        const bool shownBefore = Shown(component, mPreviousDetail, mDetailIsMax, mPreviousDebugBits);
        if (component.mIndex < 0) continue;
        if (!(!shownBefore && shownNow) && !activate && !mReloading) continue;
        if (component.mChoiceGroup == 0) {
            group = 0;
        } else {
            if (component.mChoiceGroup != group) {
                roll = mRandom.RandomUint32Uniform(0x10000);
                sum = 0;
            }
            sum += component.mChoiceWeight;
            group = component.mChoiceGroup;
            if (sum < roll) continue;
            roll = 0x10000;
        }
        if (!shownNow) continue;

        changed = true;
        const bool takesEvents = (component.mComponentFlags & 8) != 0;
        if (!skipNext) {
            cTSVisualChild child;
            child.componentIndex = static_cast<uint32_t>(i);
            MakeChild(component, child, &link);
            if (child.effect) {
                SendChildBlend(component, child);
                std::memcpy(&child.placement, &component.mPlacement, sizeof(child.placement));
                child.weight = component.mWeight;
                const fx::EffectsTransform local = fx::ComposedPlacement(component.mPlacement, effect->mBlockD);
                child.effect->Update(&local, &effect->mBlockC);
                if (effect->mFlags & 2) child.effect->SetFlagged(false);
                if (effect->mRunning && !effect->mStopping) {
                    if (activate) {
                        child.effect->Start(0);
                    } else if (mReloading) {
                        child.effect->Start(1);
                        effect->mPendingSceneAdd = 1;
                    } else {
                        child.effect->Start(stopNow);
                    }
                }
                children.push_back(child);
            }
        }
        if (takesEvents) {
            // ORIGINAL-BUG: with no child yet this writes through the element before the vector's storage.
            (children.end() - 1)->indexes.push_back(static_cast<int32_t>(i));
            skipNext = (component.mComponentFlags & 0x10) == 0;
        }
    }

    if (changed && (!effect->mEntries.empty() || !effect->mResources.empty())) effect->ReplayEvents();
}

// 0xbcb210: with a scene, the detail applied to every active effect (0xbcb4c0), then the pending effects activated.
void cTSEffectsManager::RefreshDetail()
{
    if (!mScene.Get()) return;
    for (auto it = mActive.begin(); it != mActive.end(); ++it) ApplyDetail(mPool[*it].Get(), false, 0);
    FlushPending();
}

// 0xbc59d0: unless held, the pending effects move to the active list (at most 10 rounds), each activated (0xbcb4c0).
void cTSEffectsManager::FlushPending()
{
    if (mNoFlush) return;
    int32_t rounds = 10;
    while (!mPending.empty()) {
        if (rounds < 1) return;
        const size_t start = mActive.size();
        mActive.insert(mActive.end(), mPending.begin(), mPending.end());
        mPending.clear();
        for (auto it = mActive.begin() + start; it != mActive.end(); ++it) ApplyDetail(mPool[*it].Get(), true, 0);
        --rounds;
    }
}

// 0xbc6670: when the parser has changes (its slot 10), the effects are cleared, reloaded (ApplyParserState) and
// linked, the detail refreshed, and the renderer told (its slot 6).
void cTSEffectsManager::Reload()
{
    if (!mParser.Get()) return;
    if (!static_cast<nGZCommandParser::cIFileParser *>(mParser.Get())->IsDirty()) return;
    Clear();
    ApplyParserState();
    Link();
    mReloading = true;
    RefreshDetail();
    mReloading = false;
    mRenderer.mObject->Apply();
}

// 0xbc6e10: the settings read again from the game's option globals (the parameters, the detail bias, the mode word, the
// elapsed-time cap), the state followed from the 0x107d570 option, the detail refreshed when the mode word changed, and
// a pending debug value handed back to its service (slot 6) when the 0x107d57c option is off.
void cTSEffectsManager::ApplySettings()
{
    mParams.mParticleDensity = ParticleDensity().mValue;
    mParams.mParticleScale = ParticleScale().mValue;
    mParams.mLimit = 10000.0f;
    const int32_t previous = mMaxVariant;
    mDetailBias = UnsignedToFloat(ParticleLODOffset().mValue);
    mMaxVariant = std::bit_cast<int32_t>(EffectPriorityLevel().mValue);
    mStopImmediately = EffectLODSoftChange().mValue == 0 ? 1 : 0;
    mMaxElapsed = EffectMaxTimeDelta().mValue;
    if (UseEffects().mValue == 0)
        SetState(1);
    else if (mState == 1)
        SetState(0);
    if (previous != mMaxVariant) {
        mReloading = true;
        RefreshDetail();
        mReloading = false;
    }
    if (mDebugValue[0] != -1 && EnableSnapshot().mValue == 0) {
        ScopedRef service{nullptr};
        if (cIGZFrameWork *framework = RZFramework())
            framework->GetSystemService(0x8af76dc8, 0x4af76d8c, reinterpret_cast<void **>(&service.mObject));
        auto *object = static_cast<nTSSG::cITSRenderTargetTextureManager *>(
        static_cast<cITSCommonSystem *>(service.mObject)->GetRenderTargetTextureManager());
        service.ReleaseObject();
        if (object)
            object->Free(mDebugValue[0], mDebugValue[1]);
        mDebugValue[0] = -1;
    }
    mSettingsDirty = false;
}

// 0xbcb3f0: the first parameter follows the ratio of a target (0x107d528) to the measured count (mParticleCount): above the
// target it shrinks by the blend (0x107d534); below, it grows toward the cap (0x107d510) by the same blend.
void cTSEffectsManager::CounterBlend()
{
    const float target = UnsignedToFloat(MaxParticlesTarget().mValue);
    const float measured = UnsignedToFloat(mParticleCount);
    const float blend = ParticleDamping().mValue;
    const float cap = ParticleDensity().mValue;
    if (target < measured) {
        mParams.mParticleDensity = (((1.0f - blend) * target) / measured + blend) * mParams.mParticleDensity;
        return;
    }
    if (mParams.mParticleDensity < cap) {
        const float next = ((1.0f - blend) * target + measured * blend) * mParams.mParticleDensity;
        if (next < measured * cap)
            mParams.mParticleDensity = next / measured;
        else
            mParams.mParticleDensity = cap;
    }
}

// 0xbc6560: with flushing held, the active effects that are not done (0xbe8de0, not ours yet) are kept and counted in
// mActiveCount; a done effect held by the pool alone (count 1) is told (its +4 face's slot 1) and its index goes to the free
// list; one held elsewhere stays active, uncounted. Then the pending effects are activated.
void cTSEffectsManager::ActivityWalk()
{
    mActiveCount = 0;
    mNoFlush = true;
    size_t kept = 0;
    for (size_t i = 0; i < mActive.size(); ++i) {
        auto *effect = static_cast<cTSVisualEffect *>(mPool[mActive[i]].Get());
        if (!effect->IsDone()) {
            ++mActiveCount;
            mActive[kept++] = mActive[i];
            continue;
        }
        effect = static_cast<cTSVisualEffect *>(mPool[mActive[i]].Get());
        if (effect->mRefs != 1) {
            mActive[kept++] = mActive[i];
            continue;
        }
        effect->Detach();
        mFree.push_back(mActive[i]);
    }
    if (kept != mActive.size()) mActive.erase(mActive.begin() + kept, mActive.end());
    mNoFlush = false;
    FlushPending();
}

// 0xbc6fe0 (ret 8): the settings re-read when flagged; the elapsed time capped (a positive mMaxElapsed); changed debug bits
// applied to the active effects whose description uses them (then the pending ones activated); with a camera and the
// renderer object, the camera's view vector (from the renderer's size) given to the effects that want it; each shown,
// live active effect updated with the time its flags choose (the capped one, the simulation's, or the mode's), the counters
// collected; then the counter blend and the activity walk.
// The original also normalises the view vector (unless its squared length is tiny) and never uses the result: effects get
// the raw one. The dead normalisation is not reproduced (it has no effect).
void cTSEffectsManager::Update(float elapsed, float simElapsed)
{
    if (mSettingsDirty) ApplySettings();
    float capped;
    if (mMaxElapsed > 0.0f)
        capped = mMaxElapsed < elapsed ? mMaxElapsed : elapsed;
    else
        capped = elapsed;
    const uint32_t changed = mDebugBits ^ mWantedDebugBits;
    if (changed != 0) {
        const uint32_t previousBits = mDebugBits;
        mDebugBits = mWantedDebugBits;
        mPreviousDebugBits = previousBits;
        const size_t count = mActive.size();
        for (size_t i = 0; i < count; ++i) {
            auto *effect = static_cast<cTSVisualEffect *>(mPool[mActive[i]].Get());
            const int32_t index = effect->mEffectIndex;
            if (index != -1 && (mEffects[index].mParams[0] & changed) != 0) ApplyDetail(effect, false, changed);
        }
        mPreviousDebugBits = mDebugBits;
        if (!mPending.empty()) FlushPending();
    }
    bool haveView = false;
    float view[3] = {0.0f, 0.0f, 0.0f};
    if (void *sizeSource = mViewportService.Get()) {
        int32_t width, height;
        As<ifaces::cIGZWinMgr>(sizeSource)->GetCursorPos(&width, &height);
        if (void *camera = mCamera.Get()) {
            const float point[3] = {static_cast<float>(width), static_cast<float>(height), 0.0f};
            float result[3];
            const float *got = static_cast<nGZSceneGraph::cIViewerRefNode *>(camera)->ScreenToWorld(result, point, 0);
            view[0] = got[0];
            view[1] = got[1];
            view[2] = got[2];
            haveView = true;
        }
    }
    const float timeValue = mTimeMode == 1 ? capped : simElapsed;
    std::memset(mCounters, 0, sizeof(mCounters));
    for (size_t i = 0; i < mActive.size(); ++i) {
        const uint32_t poolIndex = mActive[i];
        auto *effect = static_cast<cTSVisualEffect *>(mPool[poolIndex].Get());
        if (effect->mIsChild != 0 || effect->mRunning == 0) continue;
        if ((effect->mFlags & 1) == 0) {
            if (haveView && ((effect->mDescription->mFlags >> 7) & 1) != 0)
                effect->EventAlias(9, view, 2);
            effect = static_cast<cTSVisualEffect *>(mPool[poolIndex].Get());
            const uint32_t descriptionFlags = effect->mDescription->mFlags;
            float used;
            if (((descriptionFlags >> 11) & 1) != 0)
                used = capped;
            else if (((descriptionFlags >> 12) & 1) != 0)
                used = simElapsed;
            else
                used = timeValue;
            effect->AddToScene(std::bit_cast<void *>(used), mCounters);
        } else if (effect->mPendingSceneAdd != 0) {
            effect->AddToScene(std::bit_cast<void *>(0.0f), mCounters);
        }
    }
    mParticleCount = mCounters[4] + mCounters[2];
    CounterBlend();
    ActivityWalk();
}

// ---- adapters (RVA hooks) ----

using Adapters = cTSEffectsManagerAdapters;
using Mgr = cTSEffectsManager;

Mgr *__fastcall Adapters::Construct(Self *memory, void *)
{
    return ::new (memory) cTSEffectsManager;
}

void __fastcall Adapters::Destruct(Self *self, void *)
{
    self->Mgr::~Mgr();
}

#define IT_ADAPT(ret, name, params, args)                                                                                   \
    ret __fastcall Adapters::name params { [[msvc::forceinline_calls]] return self->Mgr::name args; }

IT_ADAPT(void, ReleaseAllEffects, (Self * self, void *), ())
IT_ADAPT(void, RefreshDetail, (Self * self, void *), ())
IT_ADAPT(void, FlushPending, (Self * self, void *), ())
IT_ADAPT(void, Reload, (Self * self, void *), ())
IT_ADAPT(void, ApplySettings, (Self * self, void *), ())
IT_ADAPT(void, CounterBlend, (Self * self, void *), ())
IT_ADAPT(void, ActivityWalk, (Self * self, void *), ())
IT_ADAPT(cITSVisualEffect *, AcquireEffect, (Self * self, void *), ())
IT_ADAPT(int32_t, FindEffectIndex, (Self * self, void *, const std::string &key), (key))
IT_ADAPT(int32_t, FindAliasIndex, (Self * self, void *, uint32_t first, uint32_t second), (first, second))
IT_ADAPT(void, ApplyParserState, (Self * self, void *), ())
#undef IT_ADAPT

bool __fastcall Adapters::HasEffectName(Face8 *face, void *, const std::string &name)
{
    [[msvc::forceinline_calls]] return static_cast<Mgr *>(face)->Mgr::HasEffectName(name);
}
