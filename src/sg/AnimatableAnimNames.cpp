// nTSSG::cAnimatable's animation name builders (lane 261127f): three of its own primary slots (sg/cIAnimatable.h,
// cAnimatableOwnVirtuals), called with `this` the object: the spec parser (23) and the sim's name parts and
// interaction prefixes (25, 26).
#include "sg/cAnimatableFaces.h"

#include "game/vtable.h"
#include "gz/cIGZString.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"
#include "sg/AnimatableAnimPrefix.h"
#include "sg/AnimatablePlaybackCommon.h"

#include <cstring>
#include "ifaces/cITSPerson.h"

namespace nTSSG {
namespace animatable_faces {
namespace {
using playback::Unconstructed;

// ParseAnimSpec: the spec's delimiters and its categories, each with the request kind it stands for.
constexpr char kCategoryClose[] = ")";
constexpr char kCategoryOpen[] = "(";
constexpr int32_t kNoCategory = 1;      // a spec without ")"
constexpr int32_t kUnknownCategory = 0; // a category not in the table
struct Category {
    const char *name;
    int32_t kind;
};
constexpr Category kCategories[] = {
    {"animation", 2}, {"carry", 3},       {"idle", 4},         {"gesture", 5},     {"reaction", 6},
    {"facial", 7},    {"facialidle", 8},  {"facial idle", 8},  {"receptivity", 9},
};

// `text` loses everything up to its first `delimiter` (and the delimiter); `into` gets what was before it.
void SplitInto(cRZString &text, const char *delimiter, cRZString &into)
{
    const size_t pos = text.mString.find(delimiter);
    if (pos == std::string::npos) {
        into.mString = text.mString;
        text.mString.clear();
        return;
    }
    into.mString.assign(text.mString, 0, pos);
    text.mString.erase(0, pos + std::strlen(delimiter));
}
void Trim(cRZString &text)
{
    const size_t first = text.mString.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        text.mString.clear();
        return;
    }
    const size_t last = text.mString.find_last_not_of(" \t\r\n");
    text.mString = text.mString.substr(first, last - first + 1);
}

// AnimNameParts: the sim's person face (QueryInterface on the owner's sim object) and the parts' texts.
constexpr char kObjectPrefix[] = "o-";
constexpr char kFemale[] = "female-", kMale[] = "male-";
constexpr char kAgedAdult[] = "a-";
constexpr char kLargeDogAge[] = "d-", kSmallDogAge[] = "l-", kCatAge[] = "f-";
constexpr int16_t kPetPartAbove = 50; // a pet's age part only above this age
constexpr uint32_t kAttrSpecies = 0xba, kAttrAge = 0x3a;
enum Species : int16_t { kLargeDog = 1, kSmallDog = 2, kCat = 3 };

// The person's queries (cITSPerson, the face QueryInterface 0x5a69d3d5 answers; cTSPerson's bodies in brackets), each
// answering al only: 37 the gender attribute is 1 (0x51c070); 42 / 44 / 45 a human teen (age 16-18, 0x51c190) / adult
// (19-50, 0x51bef0) / elder (above 50, 0x51c010); 10 GetPersonData(field, 1) (ret 8), a 16-bit answer.
bool IsFemale(ifaces::cITSPerson *person) { return person->IsFemale() != 0; }
bool IsTeen(ifaces::cITSPerson *person) { return person->IsTeen() != 0; }
bool IsAdult(ifaces::cITSPerson *person) { return person->IsAdult() != 0; }
bool IsElder(ifaces::cITSPerson *person) { return person->IsElder() != 0; }
int16_t PersonData(ifaces::cITSPerson *person, uint32_t field)
{
    return int16_t(person->GetPersonData(field, 1u));
}

// InteractionPrefixes: the formats (slot 31, Sprintf).
constexpr char kObjectToPart[] = "o2%s";
constexpr char kLetterToObject[] = "%c2o-";

} // namespace

// 0x26e2a0 (primary 23)
int32_t __fastcall cAnimatableAdapters::ParseAnimSpec(void *, void *, const char *spec, cIGZString *name)
{
    int32_t kind = kNoCategory;
    cRZString category;
    cRZString text(spec);
    if (text.RFind(kCategoryClose, uint32_t(-1), true) != -1) {
        kind = kUnknownCategory;
        SplitInto(text, kCategoryClose, category);
        if (category.RFind(kCategoryOpen, uint32_t(-1), true) != -1)
            SplitInto(category, kCategoryOpen, text);
        Trim(category);
    }
    Trim(text);
    name->FromChar(text.ToChar());
    for (const Category &c : kCategories)
        if (_stricmp(category.ToChar(), c.name) == 0) return c.kind;
    return kind;
}

// 0x26d150 (primary 25)
void __fastcall cAnimatableAdapters::AnimNameParts(void *object, void *, cIGZString *prefix, cIGZString *gender,
                                                   cIGZString *age)
{
    prefix->FromChar(kObjectPrefix);
    playback::PlainRef personRef;
    ifaces::cTSObject *const sim = static_cast<cAnimatable *>(object)->OwnerSim();
    if (sim->QueryInterface(playback::kIidSimObject, personRef.Out())) prefix->FromChar(AnimPrefixFor(personRef.p));
    auto *const person = static_cast<ifaces::cITSPerson *>(personRef.p);

    if (person && (IsTeen(person) || IsAdult(person) || IsElder(person)))
        gender->FromChar(IsFemale(person) ? kFemale : kMale);
    else
        gender->Erase(0, uint32_t(-1));

    if (!person) return;
    if (IsTeen(person) || IsElder(person)) {
        age->FromChar(kAgedAdult);
    } else if (PersonData(person, kAttrAge) <= kPetPartAbove) {
        age->Erase(0, uint32_t(-1));
    } else {
        switch (PersonData(person, kAttrSpecies)) {
        case kLargeDog: age->FromChar(kLargeDogAge); break;
        case kSmallDog: age->FromChar(kSmallDogAge); break;
        case kCat: age->FromChar(kCatAge); break;
        default: age->Erase(0, uint32_t(-1)); break;
        }
    }
}

// 0x26d320 (primary 26)
void __fastcall cAnimatableAdapters::InteractionPrefixes(void *object, void *, uint8_t objectFirst, cIGZString *first,
                                                         cIGZString *second)
{
    cRZString prefix, gender, age;
    static_cast<cAnimatable *>(object)->OwnFace()->AnimNameParts(prefix.AsInterface(), gender.AsInterface(),
                                                                 age.AsInterface());
    if (objectFirst) {
        first->Sprintf(kObjectToPart, prefix.ToChar());
        if (age.Strlen() != 0) second->Sprintf(kObjectToPart, age.ToChar());
    } else {
        first->Sprintf(kLetterToObject, int(prefix.ToChar()[0]));
        if (age.Strlen() != 0) second->Sprintf(kLetterToObject, int(age.ToChar()[0]));
    }
}

} // namespace animatable_faces
} // namespace nTSSG
