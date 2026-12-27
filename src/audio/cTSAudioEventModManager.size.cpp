// cTSAudioEventModManager (src/audio/cTSAudioEventModManager.h).
#include "audio/cTSAudioEventModManager.h"

#include "audio/cEMObjectQualityEffect.h"
#include "audio/cEventModifiers.h"
#include "audio/cTSAudioAmbienceLog.h" // Report
#include "audio/cTSAudioMusicCommon.h" // IdOf
#include "audio/cTSAudioSoundEvents.h"
#include "audio/cTSAudioSoundManager.h" // cITSAudioSoundManager
#include "gz/cGZAny.h"
#include "gz/cGZPropertySet.h"
#include "gz/cHitTrackPlayerServices.h" // the sound system
#include "gz/cIGZMessage2Standard.h"
#include "misc/UtilitiesC.h"    // GetCachedServiceObjectC (the sound manager)
#include "rz/StringKeyParser.h" // rzstring::LowerCase
#include "rz/cRZIniFile.h"      // SplitOff
#include "rz/cRZString.h"

#include <new>

namespace {

constexpr uint32_t kMsgSoundEvent = 0xcc1533b9;

template <class... A> void Log(uint32_t line, const char *format, A... args)
{
    audioambience::Report("C:\\dev\\sims2remaster\\DL\\TS\\TSAudioD\\source\\TSAudioEventModifier.cpp", line,
                          audioambience::AudioLogChannel(), audioambience::kProblem, format, args...);
}

struct NamedModifier {
    const char *name;
    EventModifierId id;
};
constexpr NamedModifier kModifierNames[] = {
    {"destsurfacetype", kDestSurfaceType},
    {"sourcesurfacetype", kSourceSurfaceType},
    {"cleaningskill", kCleaningSkill},
    {"cookingskill", kCookingSkill},
    {"socialskill", kSocialSkill},
    {"repairskill", kRepairSkill},
    {"gardeningskill", kGardeningSkill},
    {"musicskill", kMusicSkill},
    {"creativeskill", kCreativeSkill},
    {"literacyskill", kLiteracySkill},
    {"physicalskill", kPhysicalSkill},
    {"logicskill", kLogicSkill},
    {"objectquality", kObjectQuality},
    {"objectqualityeffect", kObjectQualityEffect},
    {"destfootstep", kDestFootstep},
    {"sourcefootstep", kSourceFootstep},
    {"vox", kVox},
    {"stitcher", kStitcher},
    {"alias", kAlias},
};

EventModifierId FindModifier(const cRZString &name)
{
    for (const NamedModifier &modifier : kModifierNames)
        if (name.IsEqual(modifier.name, true)) return modifier.id;
    cRZString text;
    text.Sprintf("Unknown event modifier token (%s) in event modifier map.\nPlease fix this token immediately.\n",
                 name.ToChar());
    // ORIGINAL-BUG: the text is the format; a '%' in the name would read missing arguments.
    Log(0x1eb, text.ToChar());
    return kUnknownModifier;
}

// The skills' levels, by their Person Data words.
struct Skill {
    EventModifierId id;
    int32_t personDataIndex;
    const char *name;
};
constexpr Skill kSkills[] = {
    {kCleaningSkill, 0x09, "Cleaning"},
    {kCookingSkill, 0x0a, "Cooking"},
    {kSocialSkill, 0x0b, "Social"},
    {kRepairSkill, 0x0c, "Repair"},
    {kGardeningSkill, 0x0d, "Gardening"},
    {kMusicSkill, 0x0e, "Music"},
    {kCreativeSkill, 0x0f, "Creative"},
    {kLiteracySkill, 0x10, "Literacy"},
    {kPhysicalSkill, 0x11, "Physical"},
    {kLogicSkill, 0x12, "Logic"},
};

} // namespace

// ---- construction, cIGZUnknown ----

cTSAudioEventModManager::cTSAudioEventModManager() { mMessageIds.insert(kMsgSoundEvent); }

cTSAudioEventModManager::~cTSAudioEventModManager() noexcept = default;

cTSAudioEventModManager *__cdecl cTSAudioEventModManager::Create() { return new cTSAudioEventModManager; }

cTSAudioEventModManager *__fastcall cTSAudioEventModManagerAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSAudioEventModManager;
}

bool cTSAudioEventModManager::QueryInterface(uint32_t riid, void **out)
{
    if (riid == 1 || riid == kIid) *out = static_cast<cITSAudioEventModManager *>(this);
    else if (riid == kMessageTarget2Iid) *out = MessageTarget();
    else return false;
    AddRef();
    return true;
}

uint32_t cTSAudioEventModManager::AddRef() { return ++mRefs; }

uint32_t cTSAudioEventModManager::Release()
{
    const uint32_t refs = --mRefs;
    if (refs) return refs;
    delete this;
    return 0;
}

// ---- the modifiers ----

bool cTSAudioEventModManager::Init()
{
    const SoundSystemRef soundSystem;
    mSoundSystem.Assign(soundSystem.Get());
    if (!mSoundSystem) return false;
    // DEVIATION(leak-fix): the original writes zeros over the modifiers of an Init that had no Shutdown since.
    mModifiers.clear();
    mModifiers.resize(kEventModifierCount);
    mMessageIds.AddNotifications(MessageTarget(), nullptr);
    if (!LoadEventMap()) return false;

    // One whose Init fails is let go.
    const auto add = [this](EventModifierId id, cITSAudioEventModifier *modifier) {
        const cRZAutoRefCount<cITSAudioEventModifier> held(modifier);
        AddModifier(id, modifier);
    };
    add(kDestSurfaceType, new cEMDestSurfaceType);
    add(kSourceSurfaceType, new cEMSourceSurfaceType);
    for (const Skill &skill : kSkills) add(skill.id, new cEMSkillLevel(skill.personDataIndex, cRZString(skill.name)));
    add(kObjectQuality, new cEMObjectQuality);
    add(kObjectQualityEffect, new cEMObjectQualityEffect);
    add(kSourceFootstep, new cEMSourceFootstep);
    add(kDestFootstep, new cEMDestFootstep);
    add(kVox, new cEMVoxModifier);
    add(kStitcher, new cEMStitcherModifier);
    add(kAlias, new cEMAliasModifier);
    return true;
}

bool cTSAudioEventModManager::Shutdown()
{
    RemoveModifiers();
    mModifiers.clear();
    mMessageIds.RemoveNotifications(MessageTarget(), nullptr);
    mSoundSystem.Assign(nullptr);
    return true;
}

bool cTSAudioEventModManager::AddModifier(uint32_t id, cITSAudioEventModifier *modifier)
{
    if (id >= kEventModifierCount || mModifiers[id] || !modifier->Init()) return false;
    mModifiers[id].Assign(modifier);
    return true;
}

bool cTSAudioEventModManager::RemoveModifier(uint32_t id)
{
    if (id >= kEventModifierCount || !mModifiers[id]) return false;
    mModifiers[id]->Shutdown();
    mModifiers[id].Assign(nullptr);
    return true;
}

void cTSAudioEventModManager::RemoveModifiers()
{
    for (cRZAutoRefCount<cITSAudioEventModifier> &modifier : mModifiers) {
        if (!modifier) continue;
        modifier->Shutdown();
        modifier.Assign(nullptr);
    }
}

// ---- the event map ----

bool cTSAudioEventModManager::LoadEventMap() { return ReadEventMap(audioambience::PropertySetKey(ts2_rva_10cc570)); }

bool cTSAudioEventModManager::ReadEventMap(const cGZPersistResourceKey &key)
{
    const cRZAutoRefCount<cIGZPersistResourceManager> manager = audioambience::GetResourceManager();
    if (!manager) return false;
    audioambience::PropertySetRef events;
    if (!audioambience::LoadPropertySet(*manager.Get(), key, events)) {
        Log(0x190, "Failed to load event map property set resource.\n");
        return false;
    }
    if (events) audioambience::ForgetResource(*events.Get());

    mEventMap.clear();
    GZServiceString name;
    void *value = nullptr;
    // ORIGINAL-BUG: the property set is used unchecked, and its values taken for strings.
    for (bool found = events->GetFirst(&name, &value); found; found = events->GetNext(&name, &value)) {
        cRZString modifiers(*static_cast<const gz::AnyString *>(value)->mString);
        mEventMap[music::IdOf(name.c_str())] = ParseEventModifier(&modifiers);
    }
    return true;
}

uint32_t cTSAudioEventModManager::ParseEventModifier(cRZString *names)
{
    rzstring::LowerCase(*names);
    uint32_t modifiers = 0;
    cRZString name;
    // No name before a comma: what is left is taken for one name, the last.
    for (rzini::SplitOff(*names, ",", name); !name.IsEmpty(); rzini::SplitOff(*names, ",", name))
        modifiers |= ModifierBit(FindModifier(name));
    return modifiers | ModifierBit(FindModifier(*names));
}

// ---- the events ----

bool cTSAudioEventModManager::DoMessage(void *message)
{
    auto *const sent = static_cast<cIGZMessage2 *>(message);
    return sent->GetType() == kMsgSoundEvent && ModifyAndPost(sent);
}

bool cTSAudioEventModManager::ModifyAndPost(cIGZMessage2 *message)
{
    cRZAutoRefCount<cITSAudioEvent> event;
    if (!message->QueryInterface(cITSAudioEvent::kIid, event.AsPPVoid())) return false;
    if (!mEventMap.empty()) {
        const uint32_t eventId = event->GetEventId();
        if (eventId != soundevent::kStart && eventId != soundevent::kStop) return false;
        cRZString name;
        if (!event->GetText(soundevent::kName, &name)) return false;
        const uint64_t id = music::IdOf(name.ToChar());
        event->SetUint32(soundevent::kInstance, music::LowWord(id));
        event->SetUint32(soundevent::kNameWord, music::HighWord(id));

        uint32_t flags = mEventMap[id] | ModifierBit(kAlias);
        if (name.StartsWith("vox", 3, true)) flags |= ModifierBit(kVox);
        // A modifier may change the flags of those after it.
        for (uint32_t i = 0; i < kEventModifierCount; ++i)
            if (mModifiers[i] && (flags >> i & 1)) mModifiers[i]->ModifyEvent(event.Get(), &flags);
    }
    event->AsMessage()->SetType(cTSAudioEvent::kMessageType);
    static_cast<cITSAudioSoundManager *>(GetCachedServiceObjectC())->PostEvent(event.Get());
    return true;
}
