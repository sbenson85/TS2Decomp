// cTSUIThumbnailFactoryFamily (src/ui/cTSUIThumbnailFactoryFamily.h): who of the family belongs together, who stands
// where in the picture, and in which pose. Built /O1 as the game's.
#include "game/vtable.h"
#include "rz/RZAutoRef.h"
#include "rz/Singleton_20ddfb.h"
#include "sg/SGUtilities.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cIAnimManager.h"
#include "sg/cIChoreoQueue.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSFamilyRelationship.h"
#include "ts/cTSFamilyRelationshipArray.h"
#include "ts/cTSNeighbor.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSUIBridgeRelationshipInfo.h"
#include "ui/cTSUIThumbnailFactoryFamily.h"
#include "ui/cTSUIThumbnailFactoryObjPhotoInternal.h"

#include <algorithm>
#include <iterator>

using nGZSceneDBAnim::cIAnimResource;
using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cITransformNode;
using nGZSceneGraph::cRigidTransform;
using Person = cTSUIThumbnailFactoryFamily::cPerson;

namespace {

// Neighbour attributes.
constexpr int32_t kAgeAttribute = 0x3a;
constexpr int32_t kGenderAttribute = 0x41;
constexpr uint16_t kFemale = 1;
constexpr int16_t kYoungestAdultAge = 19; // one half of a couple is of an adult's age: neither a teen nor an elder
constexpr int16_t kOldestAdultAge = 50;
constexpr int16_t kOldestChildAge = 15;

// The backdrop's spots. 1 to 8 are in rows; pets may sit on 9 and 10, at the back.
constexpr char kSpotFormat[] = "simMark_%d";
constexpr uint32_t kFirstBackSpot = 9;
constexpr uint32_t kLastSpot = 10;
constexpr uint32_t kSpotsOfOneCouple[] = {2, 3};
constexpr uint32_t kSpotsOfCouples[] = {1, 2, 3, 4, 7, 8, 5, 6}; // by pairs
constexpr uint32_t kAdultSpotOrder[] = {2, 3, 1, 4, 5, 6, 8, 7};
constexpr uint32_t kPetSpotOrder[] = {7, 6, 8, 5, 9, 10};
constexpr uint32_t kChildSpotOrder[] = {7, 8, 6, 4, 5, 1, 3, 2};

// The cameras the artists put in the backdrop, by what they show.
constexpr char kCrowdCamera[] = "camera_thumbnail_casNeighborhoodPose_D";
constexpr char kFamilyCamera[] = "camera_thumbnail_casNeighborhoodPose_F";
constexpr char kPetsCamera[] = "camera_thumbnail_casNeighborhoodPose_H";
constexpr char kBackSpotsCamera[] = "camera_thumbnail_casNeighborhoodPose_G";
constexpr const char *kCameraByCount[] = {
    "camera_thumbnail_casNeighborhoodPose_E",
    "camera_thumbnail_casNeighborhoodPose_A",
    "camera_thumbnail_casNeighborhoodPose_A",
    "camera_thumbnail_casNeighborhoodPose_A",
    "camera_thumbnail_casNeighborhoodPose_B",
    "camera_thumbnail_casNeighborhoodPose_C",
    kCrowdCamera,
    kCrowdCamera,
    kCrowdCamera,
    kBackSpotsCamera,
    kBackSpotsCamera,
};

// The poses' animations. The letters in front are the life stages: a(dult), t(een), c(hild), p (toddler), b(aby).
constexpr char kStandingPose[] = "%s-solo-%sportraitPose-slot0%d_anim"; // stage, gender, spot
constexpr char kPetPose[] = "%s-solo-portraitPose-slot%02d_anim";
constexpr char kDisgruntledPose[] = "%s-solo-portraitPoseDisgruntled-slot0%d_anim";
constexpr char kCouplePose[] = "a2a-couple-sim%s-portraitPose%s-%s_anim"; // side, mood, name
constexpr const char *kCoupleSides[] = {"A", "B"};
constexpr const char *kClosePoses[] = {"bunnyEars", "kissCheek"};

const char *GenderPrefix(cITSNeighbor &neighbor)
{
    return neighbor.GetAttribute(kGenderAttribute) == kFemale ? "female-" : "male-";
}

const char *StageLetter(int32_t stage)
{
    using Family = cTSUIThumbnailFactoryFamily;
    switch (stage) {
    case Family::kAdult:
    case Family::kTeen:
    case Family::kElder: return "a";
    case Family::kChild: return "c";
    case Family::kToddler:
    case Family::kBaby: return "p";
    case Family::kLargeDog:
    case Family::kLargeDogElder: return "d";
    case Family::kSmallDog:
    case Family::kSmallDogElder: return "l";
    case Family::kCat:
    case Family::kCatElder: return "f";
    case Family::kPuppy: return "w";
    case Family::kKitten: return "k";
    default: return "";
    }
}

// The front rows, but for the sixth spot. Someone alone gets a pose made for a spot of the same sort.
bool IsStandingSpot(uint32_t spot) { return spot >= 1 && spot <= 7 && spot != 6; }

// The pose of the couple for the spot of the first of them.
const char *SidePoseName(uint32_t spot)
{
    switch (spot) {
    case 3: return "armOnShoulder";
    case 5: return "kneelingArmOnShoulder";
    case 7: return "kneelingSquatBeside";
    default: return "armBehindBack";
    }
}

cITSFamilyRelationshipArray *FamilyTree()
{
    // The globals' member without a name is the neighbourhood's cTSFamilyRelationshipArray: slot 7 takes a neighbour id
    // and gives an object that answers cITSFamilyRelationship's slots.
    return static_cast<cITSFamilyRelationshipArray *>(TSGlobals()->GetUnidentified84());
}

cITSFamilyRelationship *RelationshipOf(cITSFamilyRelationshipArray *tree, uint16_t id)
{
    return As<cITSFamilyRelationship>(tree->GetRelationship(id));
}

// What `person` thinks of `other`.
bool GetOpinion(const Person &person, const Person &other, cRZAutoRefCount<cITSUIBridgeRelationshipInfo> &opinion)
{
    return static_cast<cITSUIBridge *>(TSGlobals()->GetUIBridge())
        ->GetRelationshipInfo(person.mNeighbor.Get(), other.mNeighbor.Get(), cITSUIBridgeRelationshipInfo::kIid,
                              opinion.AsPPVoid());
}

} // namespace

// ---- who belongs together ----

cTSUIThumbnailFactoryFamily::cPerson *cTSUIThumbnailFactoryFamily::FindPerson(uint16_t id)
{
    const auto found = mPeople.find(id);
    return found == mPeople.end() ? nullptr : &found->second;
}

cTSUIThumbnailFactoryFamily::cFamilyUnit *cTSUIThumbnailFactoryFamily::FindUnit(uint16_t id)
{
    const auto found = mUnitOf.find(id);
    return found == mUnitOf.end() ? nullptr : found->second;
}

void cTSUIThumbnailFactoryFamily::BuildUnits()
{
    AddUnits(kElder);
    AddUnits(kAdult);
    FindCouples();
    for (const Couple &couple : mCouples) {
        cFamilyUnit *const unit = FindUnit(couple.first->mNeighbor->GetId());
        if (!unit) continue;
        unit->mParents[0] = couple.first;
        unit->mParents[1] = couple.second;
    }
    for (cPerson *const adult : mByAge[kAdult]) {
        cFamilyUnit *const unit = FindUnit(adult->mNeighbor->GetId());
        if (unit && !unit->mParents[0]) unit->mParents[0] = adult;
    }
    AddUnits(kTeen);
    AddUnits(kToddler);
    AddUnits(kChild);
    AddUnits(kBaby);
    for (int32_t pet = kLargeDog; pet <= kKitten; ++pet) AddUnits(pet);
}

void cTSUIThumbnailFactoryFamily::AddUnits(int32_t age)
{
    for (cPerson *const person : mByAge[age])
        if (person && !person->mInUnit) AddUnit(person->mNeighbor->GetId());
}

void cTSUIThumbnailFactoryFamily::AddUnit(uint16_t id)
{
    cITSFamilyRelationshipArray *const tree = FamilyTree();
    cFamilyUnit *unit = FindUnit(id);
    if (!unit) {
        unit = NewUnit();
        AddToUnit(FindPerson(id), unit);
    }
    const cRZAutoRefCount<cITSFamilyRelationship> ties(RelationshipOf(tree, id));
    if (!ties) return;

    uint16_t spouse = 0;
    SimIdVector children;
    SimIdVector siblings;
    if (ties->GetTie(kFamilyTieSpouse, &spouse)) {
        if (cPerson *const person = FindPerson(spouse)) unit->mParents[1] = person;
        AddRelative(spouse, unit);
    }
    if (ties->GetChildren(&children))
        for (const uint16_t child : children) AddRelative(child, unit);
    if (ties->GetSiblings(&siblings))
        for (const uint16_t sibling : siblings) AddRelative(sibling, unit);
}

void cTSUIThumbnailFactoryFamily::AddRelative(uint16_t id, cFamilyUnit *unit)
{
    if (AddToUnit(FindPerson(id), unit)) AddUnit(id);
}

cTSUIThumbnailFactoryFamily::cFamilyUnit *cTSUIThumbnailFactoryFamily::NewUnit() { return &mUnits.emplace_back(); }

bool cTSUIThumbnailFactoryFamily::AddToUnit(cPerson *person, cFamilyUnit *unit)
{
    if (!person || !unit || person->mInUnit) return false;
    mUnitOf[person->mNeighbor->GetId()] = unit;
    person->mInUnit = true;
    unit->mByAge[person->GetAge()].insert(person);
    return true;
}

// Everybody of an adult's age whose spouse is here too, each couple once.
// DEVIATION(ub-fix): 0x73067a goes on from the node it has just erased when the spouse is no longer in `left` (somebody
// with two people who call them their spouse); ours goes on from the one that followed.
void cTSUIThumbnailFactoryFamily::FindCouples()
{
    mCouples.clear();
    cITSFamilyRelationshipArray *const tree = FamilyTree();
    PersonMap left(mPeople);
    for (auto it = left.begin(); it != left.end();) {
        cITSNeighbor *const neighbor = it->second.mNeighbor.Get();
        const auto age = static_cast<int16_t>(neighbor->GetAttribute(kAgeAttribute));
        if (!neighbor->IsHuman() || age < kYoungestAdultAge || age > kOldestAdultAge) {
            ++it;
            continue;
        }
        const cRZAutoRefCount<cITSFamilyRelationship> ties(RelationshipOf(tree, neighbor->GetId()));
        uint16_t spouseId = 0;
        cPerson *spouse = nullptr;
        if (ties && ties->GetTie(kFamilyTieSpouse, &spouseId)) spouse = FindPerson(spouseId);
        if (!spouse) {
            ++it;
            continue;
        }
        AddCouple(FindPerson(neighbor->GetId()), spouse);
        it = left.erase(it);
        if (left.erase(spouseId) != 0) it = left.begin();
    }
}

void cTSUIThumbnailFactoryFamily::AddCouple(cPerson *first, cPerson *second) { mCouples.emplace_back(first, second); }

// ---- who stands where ----

uint32_t cTSUIThumbnailFactoryFamily::CountAdults() const
{
    return static_cast<uint32_t>(mByAge[kElder].size() + mByAge[kTeen].size() + mByAge[kAdult].size());
}

uint32_t cTSUIThumbnailFactoryFamily::CountChildren() const
{
    return static_cast<uint32_t>(mByAge[kToddler].size() + mByAge[kChild].size());
}

uint32_t cTSUIThumbnailFactoryFamily::CountPets() const
{
    size_t count = 0;
    for (int32_t pet = kLargeDog; pet <= kKitten; ++pet) count += mByAge[pet].size();
    return static_cast<uint32_t>(count);
}

void cTSUIThumbnailFactoryFamily::ReserveSpots()
{
    for (std::deque<uint32_t> &spots : mFreeSpots) spots.clear();

    const auto couples = static_cast<uint32_t>(mCouples.size()); // four at most: a household has eight sims
    const uint32_t *const coupleSpots = couples == 1 ? kSpotsOfOneCouple : kSpotsOfCouples;
    for (uint32_t i = 0; i < 2 * couples; ++i) mFreeSpots[kCoupleSpots].push_back(coupleSpots[i]);

    ReserveFreeSpots(kAdultSpots, CountAdults() - 2 * couples, kAdultSpotOrder);
    ReserveFreeSpots(kPetSpots, CountPets(), kPetSpotOrder);
    const uint32_t children = CountChildren();
    for (uint32_t i = ReserveFreeSpots(kChildSpots, children, kChildSpotOrder); i < children; ++i)
        if (const uint32_t spot = TakePetSpot()) mFreeSpots[kChildSpots].push_back(spot);
}

uint32_t cTSUIThumbnailFactoryFamily::ReserveFreeSpots(SpotKind kind, uint32_t count, std::span<const uint32_t> order)
{
    uint32_t reserved = 0;
    for (const uint32_t spot : order) {
        if (reserved == count) break;
        if (!IsSpotFree(spot)) continue;
        mFreeSpots[kind].push_back(spot);
        ++reserved;
    }
    return reserved;
}

bool cTSUIThumbnailFactoryFamily::IsSpotFree(uint32_t spot) const
{
    return std::none_of(std::begin(mFreeSpots), std::end(mFreeSpots), [spot](const std::deque<uint32_t> &spots) {
        return std::find(spots.begin(), spots.end(), spot) != spots.end();
    });
}

uint32_t cTSUIThumbnailFactoryFamily::TakePetSpot()
{
    std::deque<uint32_t> &petSpots = mFreeSpots[kPetSpots];
    if (petSpots.empty()) return 0;
    for (uint32_t back = kFirstBackSpot; back <= kLastSpot; ++back) {
        if (!IsSpotFree(back)) continue;
        const uint32_t taken = petSpots.back();
        petSpots.pop_back();
        petSpots.push_front(back);
        return taken;
    }
    return 0;
}

uint32_t cTSUIThumbnailFactoryFamily::TakeSpot(SpotKind kind)
{
    std::deque<uint32_t> &spots = mFreeSpots[kind];
    if (spots.empty()) return 0;
    const uint32_t spot = spots.front();
    spots.pop_front();
    return spot;
}

void cTSUIThumbnailFactoryFamily::AssignSpot(cPerson *person)
{
    if (!person || person->mSpot != 0) return;
    const auto age = static_cast<int16_t>(person->mNeighbor->GetAttribute(kAgeAttribute));
    SpotKind kind = kAdultSpots;
    if (!person->mNeighbor->IsHuman())
        kind = kPetSpots;
    else if (age <= kOldestChildAge)
        kind = kChildSpots;
    person->mSpot = TakeSpot(kind);
}

void cTSUIThumbnailFactoryFamily::AssignCoupleSpots(cPerson *first, cPerson *second)
{
    if (!first || !second || first->mSpot != 0) return;
    first->mSpot = TakeSpot(kCoupleSpots);
    second->mSpot = TakeSpot(kCoupleSpots);
}

bool cTSUIThumbnailFactoryFamily::IsAnyoneAt(uint32_t spot) const
{
    return std::any_of(mPeople.begin(), mPeople.end(),
                       [spot](const PersonMap::value_type &entry) { return entry.second.mSpot == spot; });
}

// ---- the poses ----

__declspec(noinline) void cTSUIThumbnailFactoryFamily::PoseEveryone()
{
    if (!mBackdrop) return;
    BuildUnits();
    AssignSpots();
    for (auto &[id, person] : mPeople) {
        ChoosePose(&person);
        PlacePerson(&person);
    }
    LoadViewer(mBackdrop.Get(), ChooseCamera(), nullptr);
}

void cTSUIThumbnailFactoryFamily::AssignSpots()
{
    ReserveSpots();
    for (const Couple &couple : mCouples) {
        const cFamilyUnit *const unit = FindUnit(couple.first->mNeighbor->GetId());
        if (!unit) continue;
        AssignCoupleSpots(couple.first, couple.second);
        HoldBabies(unit->mParents[0], unit->mParents[1], unit->mByAge[kBaby]);
        if (!couple.first->HasPose() && !couple.second->HasPose()) PoseCouple(couple.first, couple.second);
    }
    for (auto &[id, person] : mPeople)
        if (person.mNeighbor->IsPet()) AssignSpot(&person);
    for (cFamilyUnit &unit : mUnits) AssignHolders(unit);
    for (auto &[id, person] : mPeople) AssignSpot(&person);
}

// The babies of a unit whose parents have not both got a spot yet, and the toddlers.
void cTSUIThumbnailFactoryFamily::AssignHolders(cFamilyUnit &unit)
{
    const auto waits = [](const cPerson *parent) { return parent && parent->mSpot == 0; };
    if (!unit.mByAge[kBaby].empty() && (waits(unit.mParents[0]) || waits(unit.mParents[1]))) {
        cPerson *const parent = unit.mParents[0] ? unit.mParents[0] : unit.mParents[1];
        AssignSpot(parent);
        HoldBabies(parent, nullptr, unit.mByAge[kBaby]);
    }
    for (cPerson *const toddler : unit.mByAge[kToddler]) HoldToddler(unit, toddler);
}

// In the arms of the first who has no spot yet; without one the toddler gets a spot of its own later.
void cTSUIThumbnailFactoryFamily::HoldToddler(cFamilyUnit &unit, cPerson *toddler)
{
    for (const LifeStage age : {kAdult, kElder, kTeen}) {
        for (cPerson *const holder : unit.mByAge[age]) {
            if (holder->mSpot != 0) continue;
            AssignSpot(holder);
            HoldChildren(holder, toddler, nullptr, false);
            return;
        }
    }
}

void cTSUIThumbnailFactoryFamily::HoldBabies(cPerson *first, cPerson *second, const Babies &babies)
{
    if (!first || babies.empty()) return;
    auto next = babies.begin();
    cPerson *held[4] = {};
    for (size_t i = 0; i < std::size(held) && next != babies.end(); ++i) held[i] = *next++;

    if (!second) {
        HoldChildren(first, held[0], held[1], false);
        return;
    }
    switch (babies.size()) {
    case 1:
        first->mPose = "a2a-couple-simA-portraitPose-coupleHoldingBaby_anim";
        second->mPose = "a2b-couple-simB-portraitPose-coupleHoldingBaby_anim";
        held[0]->mPose = "b2a-couple-simB-portraitPose-coupleHoldingBaby_anim";
        held[0]->mSpot = second->mSpot;
        break;
    case 2:
        HoldChildren(first, held[0], nullptr, false);
        HoldChildren(second, held[1], nullptr, true);
        break;
    case 3:
    case 4:
        HoldChildren(first, held[0], held[1], false);
        HoldChildren(second, held[2], held[3], false);
        break;
    }
}

void cTSUIThumbnailFactoryFamily::HoldChildren(cPerson *holder, cPerson *first, cPerson *second, bool rightArm)
{
    if (!holder || holder->mSpot == 0) return;
    bool babies = first->mNeighbor->IsBaby() != 0;
    first->mSpot = holder->mSpot;
    if (second) {
        babies = second->mNeighbor->IsBaby() != 0 && babies;
        second->mSpot = holder->mSpot;
    }
    if (!babies) {
        holder->mPose = "a2p-portraitPose-holdInArms_anim";
        first->mPose = "p2a-portraitPose-holdInArms_anim";
    } else if (second) {
        holder->mPose = "A2b-portraitPose-holdTwoBabies_anim";
        first->mPose = "b2a-portraitPose-holdTwoBabies-left_anim";
        second->mPose = "b2a-portraitPose-holdTwoBabies-right_anim";
    } else if (rightArm) {
        holder->mPose = "A2b-portraitPose-holdRightArm_anim";
        first->mPose = "b2a-portraitPose-holdRightArm_anim";
    } else {
        holder->mPose = "A2b-portraitPose-holdLeftArm_anim";
        first->mPose = "b2a-portraitPose-holdLeftArm_anim";
    }
}

void cTSUIThumbnailFactoryFamily::PoseCouple(cPerson *first, cPerson *second)
{
    if (!first || first->mSpot == 0 || !second || second->mSpot == 0) return;
    CheckCouple(first, second);
    const bool bothDisgruntled = first->mDisgruntled && second->mDisgruntled;
    if (first->mSpot + 1 == second->mSpot) {
        const uint32_t which = first->mNeighbor->GetPersonDataId() % 3;
        if (first->mSpot <= 3 && which < std::size(kClosePoses)) {
            first->mPose.mString = ClosePose(which, 0).mString;
            second->mPose.mString = ClosePose(which, 1).mString;
        } else {
            first->mPose.mString = SidePose(first->mSpot, 0, bothDisgruntled).mString;
            second->mPose.mString = SidePose(first->mSpot, 1, bothDisgruntled).mString;
        }
    }
    if (first->mDisgruntled == second->mDisgruntled) return;
    cPerson *const sulking = first->mDisgruntled ? first : second;
    cPerson *const other = first->mDisgruntled ? second : first;
    sulking->mPose.Sprintf(kDisgruntledPose, "a", sulking->mSpot);
    other->mPose.Sprintf(kStandingPose, "a", GenderPrefix(*other->mNeighbor.Get()), other->mSpot);
}

cRZString cTSUIThumbnailFactoryFamily::ClosePose(uint32_t which, uint32_t side)
{
    cRZString pose;
    pose.Sprintf(kCouplePose, kCoupleSides[side], "", kClosePoses[which]);
    return pose;
}

cRZString cTSUIThumbnailFactoryFamily::SidePose(uint32_t firstSpot, uint32_t side, bool disgruntled)
{
    cRZString pose;
    pose.Sprintf(kCouplePose, kCoupleSides[side], disgruntled ? "Disgruntled" : "", SidePoseName(firstSpot));
    return pose;
}

void cTSUIThumbnailFactoryFamily::CheckCouple(cPerson *first, cPerson *second)
{
    if (!first || !second || !first->mNeighbor || !second->mNeighbor) return;
    cRZAutoRefCount<cITSUIBridgeRelationshipInfo> ofSecond;
    cRZAutoRefCount<cITSUIBridgeRelationshipInfo> ofFirst;
    if (!GetOpinion(*first, *second, ofSecond) || !GetOpinion(*second, *first, ofFirst)) return;
    first->mDisgruntled = !ofSecond->IsInLove();
    second->mDisgruntled = !ofFirst->IsInLove();
}

void cTSUIThumbnailFactoryFamily::CheckParents(cPerson *person)
{
    if (!person) return;
    cITSFamilyRelationship *const ties = RelationshipOf(FamilyTree(), person->mNeighbor->GetId());
    if (!ties) return;
    uint16_t motherId = 0;
    uint16_t fatherId = 0;
    const cPerson *const mother = ties->GetTie(kFamilyTieMother, &motherId) ? FindPerson(motherId) : nullptr;
    const cPerson *const father = ties->GetTie(kFamilyTieFather, &fatherId) ? FindPerson(fatherId) : nullptr;
    for (const cPerson *const parent : {mother, father}) {
        cRZAutoRefCount<cITSUIBridgeRelationshipInfo> opinion;
        if (parent && GetOpinion(*person, *parent, opinion) && opinion->GetDailyScore() <= 0) person->mDisgruntled = true;
    }
}

void cTSUIThumbnailFactoryFamily::ChoosePose(cPerson *person)
{
    if (!person || person->HasPose() || person->mSpot == 0) return;
    cITSNeighbor &neighbor = *person->mNeighbor.Get();
    const int32_t age = person->GetAge();
    const char *const letter = StageLetter(age);
    const bool grown = age == kAdult || age == kTeen || age == kElder;
    const char *const gender = grown ? GenderPrefix(neighbor) : "";

    uint32_t poseSpot = person->mSpot;
    if (mPeople.size() == 1 && neighbor.IsHuman()) {
        // Any pose will do for somebody alone, as long as it fits the spot; the sim's id picks one.
        uint32_t tries = 0;
        do {
            ++tries;
            poseSpot = (neighbor.GetPersonDataId() + tries) % kLastSpot + 1;
        } while (IsStandingSpot(poseSpot) != IsStandingSpot(person->mSpot));
    }
    if (poseSpot > kLastSpot) poseSpot = 1;
    if (neighbor.IsHuman())
        person->mPose.Sprintf(kStandingPose, letter, gender, poseSpot);
    else
        person->mPose.Sprintf(kPetPose, letter, poseSpot);

    // Some children and teens do something else.
    const uint32_t spot = person->mSpot;
    if (age == kChild) {
        if (spot > 7 || spot == 4) return;
        switch (neighbor.GetPersonDataId() % 3) {
        case 0: person->mPose = "c-solo-portraitPose-handsOnHead_anim"; break;
        case 1: person->mPose = "c-solo-portraitPose-handsInAir_anim"; break;
        }
    } else if (age == kTeen) {
        CheckParents(person);
        if (person->mDisgruntled) {
            person->mPose.Sprintf(kDisgruntledPose, "t", spot);
            return;
        }
        const bool roomToPoint = spot == 1 || spot == 2 || spot == 5 || spot == 6;
        switch (neighbor.GetPersonDataId() % 3) {
        case 0:
            if (roomToPoint) person->mPose = "t-solo-portraitPose-pointFront_anim";
            break;
        case 1:
            if (roomToPoint || spot == 7) person->mPose = "t-solo-portraitPose-armsCrossedCool_anim";
            break;
        }
    }
}

// Moves the person to the spot and starts the pose. Somebody without either is taken out of the picture.
void cTSUIThumbnailFactoryFamily::PlacePerson(cPerson *person)
{
    const cRZAutoRefCount<cITransformNode> transform(person->mTransform);
    const cRZAutoRefCount<cIChoreoQueue> queue(person->mQueue);
    cRZString spotName;
    spotName.Sprintf(kSpotFormat, person->mSpot);
    cITransformNode *const spot =
        nGZSceneGraph::FindNodeByName(spotName.ToChar(), mBackdrop.Get(), thumbfactory::kSkipFlag);
    if (!spot || !transform || !queue || !mAnimManager || !person->HasPose()) {
        person->mTransform->RemoveChild(person->mModel.Get());
        return;
    }

    transform->SetTranslation(spot->GetWorldTransform().Translation());
    transform->SetRotation(spot->GetWorldTransform().Rotation());
    queue->RefreshNodes();
    mAnimManager->AddQueue(queue.Get());
    cRZAutoRefCount<cIAnimResource> animation;
    thumbfactory::StateService()->FindAnimation(person->mPose.ToChar(), animation.AsPPVoid(), 0);
    if (!animation) return;

    constexpr uint32_t kAnimNow = 0x80000100; // AttachAnimation: start right away
    const uint32_t priority = animation->RecordField8Bits8To11();
    RZAutoRef instance{nullptr};
    cICompositionTreeNode *const parent = transform->GetParent();
    const cRigidTransform placement = transform->GetLocalTransform();
    // Half way into the animation: that is the pose.
    nGZSceneGraph::AttachAnimation(&instance.mObject, queue.Get(), nullptr, nullptr, animation.Get(),
                                   static_cast<int32_t>(kAnimNow), 0, 0.5f, 1.0f, 5, priority, 1.0f, nullptr, 0, 1, 1.0f,
                                   0.0f, reinterpret_cast<const nGZCompGeom::RigidTransform3 *>(&placement), parent,
                                   nullptr, 0, 1);
    if (instance.mObject != nullptr) instance.ReleaseVirtualBase(); // the queue keeps it
}

const char *cTSUIThumbnailFactoryFamily::ChooseCamera() const
{
    const size_t people = mPeople.size();
    if (people >= std::size(kCameraByCount)) return kCrowdCamera;
    const uint32_t pets = CountPets();
    if (pets == 0) return people <= 8 && CountAdults() <= 4 && CountChildren() != 0 ? kFamilyCamera : kCameraByCount[people];
    if (pets == people) return kPetsCamera;
    return IsAnyoneAt(9) || IsAnyoneAt(10) ? kBackSpotsCamera : kCrowdCamera;
}
