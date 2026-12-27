// nTSSG::cAnimatable's animation lookups from the string tables (lane 261127f): primary slot 40, the person's string
// table and prefix; slots 41 and 42, which load an animation spec from a string table entry into a name, parse it
// (slot 23) and ask the scene graph system for the animation of that name (its slot 26); and slot 43, which tries a
// person's tables and prefixes in turn through 42.
// See sg/cIAnimatable.h and sg/cAnimatableFaces.h.
#include "gz/cIGZUnknown.h"
#include "sg/cAnimatableFaces.h"

#include "game/vtable.h"
#include "gz/cIGZString.h"
#include "rz/cRZString.h"
#include "sg/AnimatableAnimPrefix.h"
#include "sg/AnimatablePlaybackCommon.h"
#include "sg/SgSystemService.h"
#include "sg/cIAnimatable.h"
#include "ts/cTSString.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSSGSystem.h"
#include "ts/cTSObjectFileRef.h"
#include "ifaces/cTSInteraction.h"
#include "ifaces/cTSObject.h"

namespace nTSSG {
namespace animatable_faces {
namespace {

using playback::FaceRef;
using playback::Unconstructed;

// Slot 41's string tables: the person's table for the base 0x81 (slot 40), in the group 0x7fd46cd0.
constexpr uint16_t kBaseTable = 0x81;
constexpr uint32_t kSimAnimationGroup = 0x7fd46cd0;
constexpr uint8_t kLoadFlags = 1;
constexpr uint8_t kFirstChoice = 0, kAlternate = 1;

// The names both slots fill are cRZStrings: the bodies assign into their text directly (the std::string at +4).
cRZString &TextOf(cIGZString *name) { return *reinterpret_cast<cRZString *>(name); }

// Entry `entry` of string table `table` in `group` (cTSString's loading constructor, flags 1), assigned to `name`'s
// text; the loader destroyed again.
void AssignFromTable(cRZString &name, uint16_t table, uint16_t entry, uint32_t group)
{
    Unconstructed<cTSString> loaded;
    cTSString *const s = loaded.mValue.Construct(table, entry, group, kLoadFlags, cTSString::kStringTableType);
    if (&name.mString != &s->mString.mString) name.mString.assign(s->mString.mString.data(), s->mString.mString.size());
    loaded.mValue.Destruct();
}

// The scene graph system's animation of that name (its slot 26: name, out reference, 0), its answer returned.
bool LookUpAnimation(const char *name, FaceRef &animation)
{
    void *const system = GetCachedStateService();
    return static_cast<ifaces::cITSSGSystem *>(system)->FindAnimation(const_cast<char *>(name), animation.Out(), 0);
}

// The group of a table source (slot 42's argument): that of its file reference.
// receiver: not established as a cITSObjectFileRef for GetBehavior()'s answer (slot 11, no arguments).
uint32_t GroupOf(void *file) { return static_cast<cITSObjectFileRef *>(file)->GetGroup(); }

// Slot 43's species fallback: the pet table, whose prefixes carry the species letter at index 2.
constexpr uint32_t kPetTable = 0x83;
constexpr uint8_t kAlternateTarget = 1; // slot 40's: the target's prefix made generic too (slot 41 passes 0)
constexpr char kStop = 'd';
constexpr char kKitten = 'k', kPuppy = 'w', kSmallDog = 'l', kCat = 'f';
constexpr char kLargeDogPrefix[] = "d-", kSmallDogPrefix[] = "l-", kCatPrefix[] = "f-"; // 0xdb117c, 0xdb11b4, 0xdb118c
constexpr uint32_t kLetterAt = 2;

// The species letter of a prefix copy (its third character; 0 when it is shorter, the copy's buffer being cleared).
char LetterOf(const cRZString &text) { return text.mString.size() > kLetterAt ? text.mString[kLetterAt] : 0; }

// The next species' prefix to try after `letter` (the one tried before it `previous`), or none.
const char *NextSpecies(char letter, char previous)
{
    switch (letter) {
    case kKitten: return kSmallDogPrefix;
    case kPuppy: return kCatPrefix;
    case kSmallDog: return previous == kCat ? kLargeDogPrefix : kCatPrefix;
    case kCat: return previous == kSmallDog ? kLargeDogPrefix : kSmallDogPrefix;
    default: return nullptr;
    }
}

} // namespace

// 0x26fea0 (primary 41)
bool __fastcall cAnimatableAdapters::LookUpSimAnimation(void *object, void *, cIGZString *name, uint32_t entry)
{
    cAnimatableOwnVirtuals *const self = static_cast<cAnimatableMembers *>(object)->Primary();
    bool found = true;
    cRZString suffix;
    playback::PlainRef person;
    // receiver: the owner's sim (cTSPerson's QueryInterface answers it); its answer is not read.
    static_cast<cAnimatable *>(object)->OwnerSim()->QueryInterface(playback::kIidSimObject, person.Out());
    const uint16_t index = uint16_t(entry + 1);
    cRZString &text = TextOf(name);
    AssignFromTable(text, self->AnimTableFor(As<ifaces::cITSPerson>(person.p), kBaseTable, suffix.AsInterface(),
        kFirstChoice, 0),
                    index, kSimAnimationGroup);
    cRZString parsed;
    self->ParseAnimSpec(name->ToChar(), parsed.AsInterface());
    FaceRef animation;
    if (!LookUpAnimation(parsed.ToChar(), animation)) {
        // Not found: the alternate table's entry, and when that is not found either and parses to no name, the
        // first text put back (0x1ad827, cRZString's assignment from a C string: the text itself, not a virtual).
        cRZString first;
        first.mString = text.mString;
        AssignFromTable(text, self->AnimTableFor(As<ifaces::cITSPerson>(person.p), kBaseTable, suffix.AsInterface(),
            kAlternate, 0),
                        index, kSimAnimationGroup);
        self->ParseAnimSpec(name->ToChar(), parsed.AsInterface());
        if (!LookUpAnimation(parsed.ToChar(), animation)) {
            found = false;
            if (parsed.Strlen() == 0) text.mString = first.ToChar();
        }
    }
    return found;
}

// 0x2702f0 (primary 42)
bool __fastcall cAnimatableAdapters::LookUpTableAnimation(void *object, void *, uint32_t entry, cIGZString *name,
                                                          const cIGZString *prefix, uint16_t table, void *source)
{
    cAnimatableOwnVirtuals *const self = static_cast<cAnimatableMembers *>(object)->Primary();
    const uint16_t index = uint16_t(entry + 1);
    cRZString &text = TextOf(name);
    AssignFromTable(text, table, index, GroupOf(static_cast<ifaces::cITSObjectSelector *>(source)->GetBehavior())); // receiver: not established
    if (text.Strlen() == 0) {
        if (reinterpret_cast<void *>(As<ifaces::cITSObjectSelector>(source)->GetFileRef())) // receiver: not established (asked twice, as the original does)
            AssignFromTable(text, table, index,
                GroupOf(reinterpret_cast<void *>(As<ifaces::cITSObjectSelector>(source)->GetFileRef())));
        if (text.Strlen() == 0) return false;
    }
    name->Insert(0, *prefix);
    cRZString parsed;
    self->ParseAnimSpec(name->ToChar(), parsed.AsInterface());
    FaceRef animation;
    LookUpAnimation(parsed.ToChar(), animation);
    return animation.p != nullptr;
}

// 0x26ec50 (primary 43)
bool __fastcall cAnimatableAdapters::LookUpPersonAnimation(void *object, void *, uint32_t table, cIGZString *prefix,
                                                           void *person, uint32_t entry, cIGZString *name, void *source)
{
    cAnimatableOwnVirtuals *const self = static_cast<cAnimatableMembers *>(object)->Primary();
    cRZString first;
    char species = 0;
    if (table == kPetTable) species = prefix->ToChar()[kLetterAt];
    if (self->LookUpTableAnimation(entry, name, prefix,
                                   self->AnimTableFor(As<ifaces::cITSPerson>(person), uint16_t(table), prefix,
                                       kFirstChoice, kAlternateTarget),
                                   As<ifaces::cITSObjectSelector>(source)))
        return true;
    first.mString = TextOf(prefix).mString;
    const uint16_t alternate = self->AnimTableFor(As<ifaces::cITSPerson>(person), uint16_t(table), prefix, kAlternate,
        kAlternateTarget);
    if (self->LookUpTableAnimation(entry, name, prefix, alternate, As<ifaces::cITSObjectSelector>(source))) return true;
    if (species == 0) return false;
    // Each prefix (the first choice's, then the alternate's unless it starts alike) with the species swapped along
    // the chain until a large dog's, the alternate table each time.
    for (int pass = 0; pass < 2; ++pass) {
        if (pass == 1 && prefix->ToChar()[0] == first.ToChar()[0]) break;
        cRZString tried;
        tried.mString = (pass == 0 ? first : TextOf(prefix)).mString;
        char previous = species;
        for (char letter = LetterOf(tried); letter != kStop;) {
            const char *const next = NextSpecies(letter, previous);
            if (!next) break;
            tried.Replace(kLetterAt, next, 2);
            if (self->LookUpTableAnimation(entry, name, tried.AsInterface(), alternate,
                As<ifaces::cITSObjectSelector>(source))) return true;
            previous = letter;
            letter = next[0];
        }
    }
    return false;
}

namespace {

// Slot 40's choice of string table. The person data fields it reads through the person's cITSPerson face (slot 10
// GetPersonData(field, 1), ret 8, a uint16; as sg/AnimatableAnimPrefix.cpp reads them): 0xba the species, 0x3a the age.
constexpr uint32_t kAttrSpecies = 0xba, kAttrAge = 0x3a;
enum Species : int16_t { kSpeciesHuman = 0, kSpeciesLargeDog = 1, kSpeciesSmallDog = 2, kSpeciesCat = 3 };
// The age bands (an age above the limit is in the band), as AnimPrefixFor's.
constexpr int16_t kElderAbove = 50, kAdultAbove = 18, kTeenAbove = 15, kChildAbove = 2, kToddlerAbove = 1;

// The tables asked for besides the sim table (kBaseTable) and the pet-to-sim table (kPetTable), and the ones answered.
constexpr uint16_t kCatTable = 0x8c, kDogTable = 0x8d;
constexpr uint32_t kElderTable = 0x8b, kTeenTable = 0x8a, kChildTable = 0x82, kToddlerTable = 0x89, kBabyTable = 0x91;
constexpr uint32_t kPuppyTable = 0x99, kElderDogTable = 0x9c, kSmallDogTable = 0x9b, kKittenTable = 0x9a,
                   kElderCatTable = 0x9e;
// What slot 40 throws (an int, as the original's type descriptor 0xf52a40 says): the dog table for a sim that is no
// pet, and the pet-to-sim table when the person's interaction target has no sim face.
constexpr int kNoPetError = 0x9e, kNoTargetError = 0x5a;

// The person's cITSPerson slots read here (cTSPerson's bodies, each no arguments): 38 0x51c090 is human (species 0),
// 42 0x51c190 is a human teen, 45 0x51c010 a human elder, 46 0x51bf20 a pet; 132 0x518d80 and 133 0x518da0 its objects
// at +0x2cc and +0x2d4.
bool IsHuman(void *person) { return static_cast<ifaces::cITSPerson *>(person)->IsHuman() != 0; }
bool IsTeen(void *person) { return static_cast<ifaces::cITSPerson *>(person)->IsTeen() != 0; }
bool IsElderHuman(void *person) { return static_cast<ifaces::cITSPerson *>(person)->IsElder() != 0; }
bool IsPet(void *person) { return static_cast<ifaces::cITSPerson *>(person)->IsPet() != 0; }

// The letters slot 40 puts in a prefix's letter place: "a" (an adult human) and the grown pets' "d", "l", "f"
// (0xdb1370, 0xdb1374, 0xdb1378, 0xdb137c).
constexpr char kAdultLetter[] = "a", kDogLetter[] = "d", kSmallDogLetter[] = "l", kCatLetter[] = "f";
// The pet prefixes the target's is swapped between (0xdb1194 "g-", 0xdb11a4 "j-", 0xdb119c "i-", 0xdb11ac "k-",
// 0xdb11d0 "w-"; "d-", "l-", "f-" as slot 43's).
constexpr char kElderCatPrefix[] = "g-", kElderSmallDogPrefix[] = "j-", kElderDogPrefix[] = "i-",
    kKittenPrefix[] = "k-",
               kPuppyPrefix[] = "w-";
constexpr uint32_t kPrefixLength = 2;
constexpr int32_t kNotFound = -1;

// The letter of the prefix last added to `prefix` (two characters from its end) replaced by `letter`.
void ReplaceLastLetter(cIGZString *prefix, const char *letter)
{
    prefix->Replace(prefix->Strlen() - kPrefixLength, letter, 1);
}

// The last of `pet` in `prefix`, or kNotFound.
int32_t FindLast(cIGZString *prefix, const char *pet) { return prefix->RFind(pet, uint32_t(kNotFound), true); }

// The target's pet prefix in `prefix` swapped for another species': the elder pets' for the grown ones' (cat, small
// dog, dog in turn), a cat's for a small dog's, else a small dog's for a dog's, a kitten's for a puppy's or a puppy's
// for a kitten's (the last three looked for before any is replaced).
void SwapTargetSpecies(cIGZString *prefix)
{
    int32_t at;
    if ((at = FindLast(prefix, kElderCatPrefix)) != kNotFound)
        prefix->Replace(at, kCatPrefix, kPrefixLength);
    else if ((at = FindLast(prefix, kElderSmallDogPrefix)) != kNotFound)
        prefix->Replace(at, kSmallDogPrefix, kPrefixLength);
    else if ((at = FindLast(prefix, kElderDogPrefix)) != kNotFound)
        prefix->Replace(at, kLargeDogPrefix, kPrefixLength);
    else if ((at = FindLast(prefix, kCatPrefix)) != kNotFound)
        prefix->Replace(at, kSmallDogPrefix, kPrefixLength);
    else {
        const int32_t smallDog = FindLast(prefix, kSmallDogPrefix);
        const int32_t kitten = FindLast(prefix, kKittenPrefix);
        const int32_t puppy = FindLast(prefix, kPuppyPrefix);
        if (smallDog != kNotFound) prefix->Replace(smallDog, kLargeDogPrefix, kPrefixLength);
        else if (kitten != kNotFound) prefix->Replace(kitten, kPuppyPrefix, kPrefixLength);
        else if (puppy != kNotFound) prefix->Replace(puppy, kKittenPrefix, kPrefixLength);
    }
}

// A pet's table by age band (the dog table asks for any pet, the sim and cat tables for one that is a pet of theirs):
// `alternate` picks the grown table for an elder.
uint32_t PetTable(int16_t species, int16_t age, uint8_t alternate)
{
    switch (species) {
    case kSpeciesLargeDog:
        if (age > kElderAbove) return alternate ? kDogTable : kElderDogTable;
        return age > kAdultAbove ? kDogTable : kPuppyTable;
    case kSpeciesSmallDog:
        // The elder small dog's table computed from the flag's byte: 0x9b for 1, 0x9d for 0 (other bytes, which no
        // caller passes, give other tables).
        if (age > kElderAbove) return (alternate ^ 1u) * 2u + kSmallDogTable;
        return age > kAdultAbove ? kSmallDogTable : kPuppyTable;
    default: // kSpeciesCat, the callers' only other case
        if (age > kElderAbove) return alternate ? kCatTable : kElderCatTable;
        return age > kAdultAbove ? kCatTable : kKittenTable;
    }
}

} // namespace

// 0x26e5d0 (primary 40)
uint32_t __fastcall cAnimatableAdapters::AnimTableFor(void *, void *, void *person, uint32_t table, cIGZString *prefix,
                                                      uint32_t alternate, uint32_t alternateTarget)
{
    cRZString &text = TextOf(prefix);
    text.mString.assign("", 0);
    const int16_t species = int16_t(As<ifaces::cITSPerson>(person)->GetPersonData(kAttrSpecies, 1u)); // receiver: cITSPerson
    const int16_t age = int16_t(As<ifaces::cITSPerson>(person)->GetPersonData(kAttrAge, 1u));         // receiver: cITSPerson
    const uint16_t asked = uint16_t(table);
    const uint8_t generic = uint8_t(alternate);
    if (asked == kBaseTable) {
        switch (species) {
        case kSpeciesHuman:
            if (generic) return kBaseTable;
            if (age > kElderAbove) return kElderTable;
            if (age > kAdultAbove) return kBaseTable;
            if (age > kTeenAbove) return kTeenTable;
            if (age > kChildAbove) return kChildTable;
            return age > kToddlerAbove ? kToddlerTable : kBabyTable;
        case kSpeciesLargeDog:
        case kSpeciesSmallDog:
        case kSpeciesCat: return PetTable(species, age, generic);
        default: break;
        }
    } else if (asked == kDogTable) {
        if (species < kSpeciesLargeDog || species > kSpeciesCat) throw int(kNoPetError);
        return PetTable(species, age, generic);
    } else if (asked == kCatTable) {
        if (species == kSpeciesCat) return PetTable(species, age, generic);
    } else if (asked == kPetTable) {
        // The person's object (the one at +0x2d4 when it has one, else +0x2cc), its slot 63's sim face the target.
        auto *const sim = static_cast<ifaces::cITSPerson *>(static_cast<void *>(person));
        auto *const holder = sim->GetSelectedInteraction() ? sim->GetSelectedInteraction() : sim->GetCurrentInteraction();
        void *const site = holder->GetGroupObject();
        playback::PlainRef target;
        if (!site || !static_cast<cIGZUnknown *>(site)->QueryInterface(playback::kIidSimObject, target.Out())) // cIGZUnknown
            throw int(kNoTargetError);
        // The person's "to" prefix, its letter made generic for `alternate`: "a" for a human teen or elder, the grown
        // pet's for an elder pet.
        text.mString.assign(AnimPrefixToFor(person));
        if (generic) {
            if (IsTeen(person) || IsElderHuman(person)) ReplaceLastLetter(prefix, kAdultLetter);
            else if (age > kElderAbove) {
                if (species == kSpeciesLargeDog) ReplaceLastLetter(prefix, kDogLetter);
                else if (species == kSpeciesSmallDog) ReplaceLastLetter(prefix, kSmallDogLetter);
                else if (species == kSpeciesCat) ReplaceLastLetter(prefix, kCatLetter);
            }
        }
        // The target's prefix, made generic for `alternateTarget`: "a" for a human teen or elder or a human with a
        // pet, another species' for a pet.
        text.mString.append(AnimPrefixFor(target.p));
        if (uint8_t(alternateTarget)) {
            if (IsTeen(target.p) || IsElderHuman(target.p) || IsHuman(target.p) && IsPet(person))
                ReplaceLastLetter(prefix, kAdultLetter);
            else if (IsPet(target.p))
                SwapTargetSpecies(prefix);
        }
    }
    return uint32_t(int32_t(int16_t(asked)));
}

} // namespace animatable_faces
} // namespace nTSSG
