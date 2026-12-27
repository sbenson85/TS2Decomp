// The audio event modifiers (audio/cEventModifiers.h).
#include "audio/cEventModifiers.h"

#include "audio/cEventModifierSupport.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertySet.h"
#include "ifaces/GscObjectDefTable.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StringKeyParser.h"
#include "rz/cTSIniFile.h" // cRZStringTokenizer
#include "ts/cITSGlobals.h"

using namespace eventmodifier;

namespace {

// The strings of an object's sound table (GetSoundInfo's index is one less).
enum SoundString : uint16_t {
    kDestSurfaceString = 1,
    kSourceSurfaceString = 2,
};
constexpr uint16_t kQualityInfo = 2, kVoiceInfo = 2;

bool IsNoObject(uint16_t objectId) { return objectId == 0xffff || objectId == 0; }

cITSObjectSelector *FindSelector(uint32_t guid)
{
    return static_cast<cITSObjectSelector *>(TSGlobals()->GetObjectDefTable()->FindRecord(guid));
}

uint32_t FindContainerGUID(cEventModifierBase &modifier, cITSPerson *person)
{
    const uint32_t guid = modifier.GetContainerSelectorGUID(person);
    return guid ? guid : modifier.GetUnidentified5B6SelectorGUID(person);
}

// The surface string becomes the name's suffix.
bool AppendSurface(cITSAudioEvent &event, const cRZString &name, cITSObjectSelector &selector, SoundString entry,
                   const char *missing, uint32_t line)
{
    const cRZString surface = ReadSoundString(selector, entry);
    if (surface.IsEmpty()) {
        cRZString text;
        text.Sprintf(missing, selector.GetNameText(), name.ToChar());
        ReportMissingSound(line, text);
        return false;
    }
    SetSuffixedName(event, name, surface);
    return true;
}

} // namespace

// ---- construction of those without members of their own ----

cEMDestFootstep::cEMDestFootstep() = default;
cEMDestSurfaceType::cEMDestSurfaceType() = default;
cEMObjectQuality::cEMObjectQuality() = default;
cEMSourceFootstep::cEMSourceFootstep() = default;
cEMSourceSurfaceType::cEMSourceSurfaceType() = default;
cEMStitcherModifier::cEMStitcherModifier() = default;
cEMVoxModifier::cEMVoxModifier() = default;

// ---- cEMAliasModifier ----

bool __cdecl ConvertAliasPropertySet(cIGZPropertySetString *source, cIGZPropertySetUint32 *converted)
{
    return ConvertKeys(source, converted, [](const char *key) -> uint32_t { return StringKeyParser::Crc32(key, true); });
}

cEMAliasModifier::cEMAliasModifier() = default;
cEMAliasModifier::~cEMAliasModifier() noexcept = default;

bool cEMAliasModifier::Init()
{
    if (!cEventModifierBase::Init()) return false;
    const cRZAutoRefCount<cIGZPersistResourceManager> manager = audioambience::GetResourceManager();
    if (!manager) return false;
    audioambience::PropertySetRef aliases;
    if (!audioambience::LoadPropertySet(*manager.Get(), audioambience::PropertySetKey(ts2_rva_10cc6d8), aliases)) {
        Log(0x522, "Failed to load alias property set.\n");
        return false;
    }
    if (!aliases) return true;
    audioambience::ForgetResource(*aliases.Get());
    mAliases.Assign(new cGZPropertySetUint32);
    if (!ConvertAliasPropertySet(aliases.Get(), mAliases.Get())) {
        Log(0x52e, "Failed to convert alias property set.\n");
        return false;
    }
    return true;
}

bool cEMAliasModifier::Shutdown()
{
    mAliases.Assign(nullptr);
    return cEventModifierBase::Shutdown();
}

bool cEMAliasModifier::ModifyEvent(cITSAudioEvent *event, uint32_t *)
{
    cRZString name;
    if (!mAliases || !event->GetText(soundevent::kName, &name)) return false;
    const uint32_t key = StringKeyParser::Crc32(name.ToChar(), true);
    gz::AnyString alias;
    if (mAliases->GetPropertyValue(&key, &alias)) {
        const cRZString other(*alias.mString);
        event->SetText(soundevent::kName, &other);
    }
    return true;
}

// ---- the footsteps ----

bool cEMDestFootstep::ModifyEvent(cITSAudioEvent *event, uint32_t *)
{
    const ObjectRef object = FindEventObject(*event);
    if (!object || !AsPerson(*object.Get())) return false;
    cRZString surface;
    return GetGroundSurface(object.Get(), &surface) && AppendToName(*event, surface);
}

bool cEMSourceFootstep::ModifyEvent(cITSAudioEvent *event, uint32_t *)
{
    const ObjectRef object = FindEventObject(*event);
    if (!object) return false;
    const PersonRef person = AsPerson(*object.Get());
    cRZString shoe;
    return GetShoeSuffix(person.Get(), &shoe) && AppendToName(*event, shoe);
}

// ---- the surfaces ----

bool cEMDestSurfaceType::ModifyEvent(cITSAudioEvent *event, uint32_t *flags)
{
    const ObjectRef object = FindEventObject(*event);
    if (!object) return false;
    cRZString name;
    if (!event->GetText(soundevent::kName, &name)) return false;
    if (!TSGlobals()->GetObjectDefTable()) return false;

    SelectorRef selector;
    if (const PersonRef person = AsPerson(*object.Get()); !person) {
        selector.Assign(object->GetObjectInfo());
    } else {
        const uint16_t containerId = person->GetTargetContainerId();
        if (IsNoObject(containerId)) {
            // Something put down with no container to take it is put on the ground.
            if (*flags & ModifierBit(kSourceSurfaceType)) {
                cRZString ground;
                if (!GetGroundSurface(object.Get(), &ground)) return false;
                SetSuffixedName(*event, name, ground);
                return true;
            }
            selector.Assign(FindSelector(FindContainerGUID(*this, person.Get())));
        }
        // ORIGINAL-BUG: the id 0 is looked up as well, and the selector just found given up.
        if (containerId != 0xffff) {
            const uint32_t guid = GetTargetGUID(person.Get(), containerId);
            if (guid == 0) {
                Log(0x297, "Failed to retrieve dest surface selector for event '%s'\n", name.ToChar());
                return false;
            }
            selector.Assign(FindSelector(guid));
        }
    }
    if (!selector) {
        Log(0x2a4, "No selector found to retrieve dest surface type for event '%s'\n", name.ToChar());
        return false;
    }
    return AppendSurface(*event, name, *selector.Get(), kDestSurfaceString,
                         "Object(%s) Modifier(destsurface) String does not exist. Event(%s)", 0x2ae);
}

bool cEMSourceSurfaceType::ModifyEvent(cITSAudioEvent *event, uint32_t *)
{
    const ObjectRef object = FindEventObject(*event);
    if (!object) return false;
    cRZString name;
    if (!event->GetText(soundevent::kName, &name)) return false;
    if (!TSGlobals()->GetObjectDefTable()) return false;

    SelectorRef selector;
    if (const PersonRef person = AsPerson(*object.Get()); !person) {
        selector.Assign(object->GetObjectInfo());
    } else {
        const uint16_t targetId = person->GetTargetObjectId();
        const bool noTarget = IsNoObject(targetId);
        const uint32_t guid = noTarget ? FindContainerGUID(*this, person.Get()) : GetTargetGUID(person.Get(), targetId);
        if (guid == 0 && !noTarget) {
            Log(0x2f3, "Failed to retrieve source surface selector for event '%s'\n", name.ToChar());
            return false;
        }
        if (guid != 0) selector.Assign(FindSelector(guid));
    }
    if (!selector) {
        Log(0x300, "No selector found to retrieve source surface type for event '%s'\n", name.ToChar());
        return false;
    }
    return AppendSurface(*event, name, *selector.Get(), kSourceSurfaceString,
                         "Object(%s) Modifier(sourcesurface) String does not exist. Event(%s)", 0x30a);
}

// ---- cEMObjectQuality ----

bool cEMObjectQuality::ModifyEvent(cITSAudioEvent *event, uint32_t *)
{
    const ObjectRef object = FindEventObject(*event);
    if (!object) return false;
    cRZString name;
    if (!event->GetText(soundevent::kName, &name)) return false;
    cRZString quality;
    if (!GetSoundInfo(object.Get(), kQualityInfo, &quality, true)) {
        cRZString text;
        text.Sprintf("Object(%s) Modifier(objectquality) Missing sound info table entry. Event(%s)", object->GetName(),
                     name.ToChar());
        ReportMissingSound(0x38c, text);
        return false;
    }
    SetSuffixedName(*event, name, quality);
    return true;
}

// ---- cEMSkillLevel ----

bool SkillLevelRanges::AcceptsNext(uint32_t) const
{
    // ORIGINAL-BUG: the new threshold is not looked at, only whether one of the others is below the first.
    for (const uint32_t threshold : mThresholds)
        if (threshold < mThresholds.front()) return false;
    return true;
}

void SkillLevelRanges::Add(uint32_t threshold, const char *label)
{
    if (!AcceptsNext(threshold)) return;
    mThresholds.push_back(threshold);
    mLabels.push_back(cRZString(label));
}

bool SkillLevelRanges::Find(uint32_t value, cRZString *label, bool clamp) const
{
    if (mThresholds.empty() || mThresholds.size() != mLabels.size() + 1) return false;
    if (value < mThresholds.front()) {
        if (clamp) label->mString = mLabels.front().mString;
        return clamp;
    }
    for (size_t i = 0; i < mLabels.size(); ++i) {
        if (mThresholds[i] <= value && value < mThresholds[i + 1]) {
            label->mString = mLabels[i].mString;
            return true;
        }
    }
    if (clamp) label->mString = mLabels.back().mString;
    return clamp;
}

cEMSkillLevel::cEMSkillLevel(int32_t personDataIndex, const cRZString &skill)
    : mPersonDataIndex(personDataIndex), mSkill(skill)
{
}
cEMSkillLevel::~cEMSkillLevel() noexcept = default;

bool cEMSkillLevel::Init()
{
    if (!cEventModifierBase::Init()) return false;
    // ORIGINAL-BUG: the property set is used unchecked.
    const GZServiceString key(mSkill.ToChar());
    gz::AnyString ranges;
    if (!mSkillLevelRanges->GetPropertyValue(&key, &ranges)) return true;

    // "threshold,label,threshold,label,...,threshold"
    cRZString rest(*ranges.mString);
    auto &tokens = reinterpret_cast<cRZStringTokenizer &>(rest);
    cRZString token;
    while (tokens.NextToken(',', &token)) {
        const uint32_t threshold = StringKeyParser::ParseNumber(token.ToChar());
        cRZString label;
        if (tokens.NextToken(',', &label)) mRanges.Add(threshold, label.ToChar());
        else if (mRanges.AcceptsNext(threshold)) mRanges.mThresholds.push_back(threshold);
    }
    return true;
}

bool cEMSkillLevel::ModifyEvent(cITSAudioEvent *event, uint32_t *)
{
    const ObjectRef object = FindEventObject(*event);
    if (!object) return false;
    const PersonRef person = AsPerson(*object.Get());
    if (!person) {
        cRZString text;
        text.Sprintf("Object(%s) Modifier(skilllevel) Object not a person.\n", object->GetName());
        ReportMissingSound(0x359, text);
        return false;
    }
    const int32_t level = PersonData(*person.Get(), static_cast<cTSPersonITS::PersonDataIndex>(mPersonDataIndex));
    cRZString label;
    if (!mRanges.Find(level, &label, true)) return true;
    return AppendToName(*event, label);
}

// ---- cEMStitcherModifier ----

bool cEMStitcherModifier::ModifyEvent(cITSAudioEvent *event, uint32_t *)
{
    if (event->GetEventId() == soundevent::kStart) event->SetEventId(kStitcherStart);
    return true;
}

// ---- cEMVoxModifier ----

namespace {

char GenderLetter(cITSPerson &person)
{
    enum Species { kHuman, kLargeDog, kSmallDog, kCat };
    switch (PersonData(person, cTSPersonITS::kPersonSpecies)) {
    case kHuman:
        switch (PersonData(person, cTSPersonITS::kPersonGender)) {
        case 0: return 'm';
        case 1: return 'f';
        default: return '?';
        }
    case kLargeDog: return 'd';
    case kSmallDog: return 'l';
    case kCat: return 'k';
    default: return '?';
    }
}

// Which of the voices for the age: 'a', 'b' and so on, and 'g' for a ghost.
char VoiceLetter(cITSPerson &person)
{
    constexpr auto kGhostFlags = static_cast<cTSPersonITS::PersonDataIndex>(0x44);
    // The low half of the id of the person's data (as in ts/cTSGeneticsManager.cpp): by it an adult keeps one voice of two.
    constexpr auto kPersonDataIdLow = static_cast<cTSPersonITS::PersonDataIndex>(0x58);
    struct AgeVoices {
        int32_t lastAge;
        uint32_t count;
    };
    static constexpr AgeVoices kVoices[] = {{1, 1}, {2, 1}, {15, 1}, {18, 1}, {50, 2}, {INT32_MAX, 1}};

    if (PersonData(person, kGhostFlags) & 1) return 'g';
    if (PersonData(person, cTSPersonITS::kPersonSpecies) != 0 || PersonData(person, cTSPersonITS::kPersonYoungAdult) != 0)
        return 'a';
    const int32_t age = PersonData(person, cTSPersonITS::kPersonAge);
    const auto choice = static_cast<uint32_t>(PersonData(person, kPersonDataIdLow));
    const AgeVoices *voices = kVoices;
    while (voices->lastAge < age) ++voices;
    return static_cast<char>('a' + choice % voices->count);
}

// "<age>", "<age><voice>" or "<age><gender><voice>".
void BuildVoiceSuffix(cEventModifierBase &modifier, cITSPerson &person, cRZString &suffix)
{
    const auto age = static_cast<uint16_t>(PersonData(person, cTSPersonITS::kPersonAge));
    const char ageLetter = modifier.GetAgeLetter(&person);
    if (age <= 2) suffix.Sprintf("%c", ageLetter);
    else if (age <= 15) suffix.Sprintf("%c%c", ageLetter, VoiceLetter(person));
    else suffix.Sprintf("%c%c%c", ageLetter, GenderLetter(person), VoiceLetter(person));
}

} // namespace

bool cEMVoxModifier::ModifyEvent(cITSAudioEvent *event, uint32_t *)
{
    const ObjectRef object = FindEventObject(*event);
    if (!object) return false;
    const PersonRef person = AsPerson(*object.Get());
    if (!person) {
        cRZString name;
        event->GetText(soundevent::kName, &name);
        Log(0x444, "Vox event %s called on non-person object %s\n", name.ToChar(), object->GetName());
        return false;
    }
    cRZString suffix;
    // Some have a voice of their own.
    if (!GetSoundInfo(object.Get(), kVoiceInfo, &suffix, false) || !person->PassesMarker0xCBCheck())
        BuildVoiceSuffix(*this, *person.Get(), suffix);
    return AppendToName(*event, suffix);
}
