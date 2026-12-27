// cTSWinProcFamilyTree: the Sims' ties, and what the player makes of them (src/ui/cTSWinProcFamilyTree.h).
#include "ui/cTSWinProcFamilyTree.h"

#include "gz/LoadUIScript.h"
#include "gz/cGZScriptableControlSet.h"
#include "ui/FamilyTreeParts.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSWinProcFamilyTreeRelDialog.h"

namespace {

using namespace family_tree;

using Person = cTSWinProcFamilyTree::Person;

// The species masks (cITSNeighbor::GetSpeciesMask) that can have each other in the family.
constexpr uint32_t kLargeDog = 2;
constexpr uint32_t kSmallDog = 4;

bool AreSameSpecies(uint32_t a, uint32_t b)
{
    return a == b || (a == kLargeDog && b == kSmallDog) || (a == kSmallDog && b == kLargeDog);
}

uint16_t SimId(const Person &person) { return static_cast<uint16_t>(person.mId); }

// What the first Sim of a pair is to the second, given how the second has the first in their ties.
uint32_t RelationOf(uint16_t type)
{
    switch (type) {
    case kFamilyTieMother:
    case kFamilyTieFather:
        return kParentOf;
    case kFamilyTieSpouse:
        return kSpouseOf;
    case kFamilyTieSibling:
        return kSiblingOf;
    case kFamilyTieChild:
        return kChildOf;
    default:
        return kNoRelation;
    }
}

// What the first Sim most likely is to the second, by their ages.
uint32_t GuessRelation(int32_t firstBand, int32_t secondBand)
{
    if (firstBand != secondBand && (firstBand == kAdult || secondBand == kAdult)) {
        return firstBand > secondBand ? kParentOf : kChildOf;
    }
    return firstBand < kAdult && secondBand < kAdult ? kSiblingOf : kUnrelated;
}

// The two Sims' ties to each other, both ways.
void Relate(Person &first, FamilyTieType firstHasSecondAs, Person &second, FamilyTieType secondHasFirstAs)
{
    second.mTies->SetTie(secondHasFirstAs, SimId(first));
    first.mTies->SetTie(firstHasSecondAs, SimId(second));
}

void Unrelate(Person &first, Person &second)
{
    first.mTies->RemoveSim(SimId(second));
    second.mTies->RemoveSim(SimId(first));
}

SimIdVector ChildrenOf(const Person &person)
{
    SimIdVector children;
    person.mTies->GetChildren(&children);
    return children;
}

SimIdVector SiblingsOf(const Person &person)
{
    SimIdVector siblings;
    person.mTies->GetSiblings(&siblings);
    return siblings;
}

} // namespace

cTSWinProcFamilyTree::Person *cTSWinProcFamilyTree::FindPerson(uint32_t id)
{
    const auto found = mPeople.find(id);
    return found != mPeople.end() ? &found->second : nullptr;
}

cTSWinProcFamilyTree::Person *cTSWinProcFamilyTree::FindTied(uint32_t id, FamilyTieType type)
{
    const Person *const person = FindPerson(id);
    uint16_t tied = 0;
    return person && person->mTies->GetTie(type, &tied) ? FindPerson(tied) : nullptr;
}

uint32_t cTSWinProcFamilyTree::GetSpouseId(uint32_t id)
{
    const Person *const person = FindPerson(id);
    uint16_t spouse = 0;
    return person && person->mTies->GetTie(kFamilyTieSpouse, &spouse) ? spouse : kNobody;
}

int32_t cTSWinProcFamilyTree::CountChildren(uint32_t id)
{
    const Person *const person = FindPerson(id);
    SimIdVector children;
    return person && person->mTies->GetChildren(&children) ? static_cast<int32_t>(children.size()) : 0;
}

void cTSWinProcFamilyTree::RemoveAllTies(uint32_t id)
{
    Person *const person = FindPerson(id);
    if (!person) return;
    for (auto &[otherId, other] : mPeople) {
        person->mTies->RemoveSim(static_cast<uint16_t>(otherId));
        other.mTies->RemoveSim(static_cast<uint16_t>(id));
    }
}

bool cTSWinProcFamilyTree::GetTieBetween(uint32_t first, uint32_t second, uint16_t *type)
{
    const Person *const a = FindPerson(first);
    const Person *const b = FindPerson(second);
    if (!a || !b || !a->mTies || !b->mTies) return false;
    int32_t tie = 0;
    if (!a->mTies->GetTieType(SimId(*b), &tie) || !b->mTies->GetTieType(SimId(*a), &tie)) return false;
    // DEVIATION(out-param): 0x5ce136 stores the word it has here (one side's tie, or part of `first`) before it answers
    // false as well; the one caller reads it after true only.
    *type = static_cast<uint16_t>(tie);
    return true;
}

// 0x5d15f2
void cTSWinProcFamilyTree::EditRelationship(uint32_t first, uint32_t second)
{
    const cRZAutoRefCount<cTSWinProcFamilyTreeRelDialog> dialog(new cTSWinProcFamilyTreeRelDialog);
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    if (!LoadUIScript(kRelationScript, nullptr, nullptr, controls.AsOut(), true)) return;

    Person &a = mPeople[first];
    Person &b = mPeople[second];
    if (AreSameSpecies(a.mSpecies, b.mSpecies)) {
        uint16_t tie = 0;
        const uint32_t current = GetTieBetween(first, second, &tie) ? RelationOf(tie) : kNoRelation;
        dialog->Init(a.mName, a.mAge, b.mName, b.mAge, GuessRelation(GetAgeBand(a.mAge), GetAgeBand(b.mAge)),
                     a.mSpecies, b.mSpecies);
        const uint32_t chosen = RunRelationDialog(dialog.Get(), As<ifaces::cIGZWin>(controls->GetWindowAt(0)));
        if (chosen == kNoRelation || chosen == current) return;
        ApplyRelation(chosen, a, b);
    }
    const WindowManagerRef windows;
    windows->PostWinMessage(mWindow, WindowMessage::kCommand, kRebuildTree, 0, 0);
}

// Shows the dialog in the middle of the main window until the player is done; the relation they picked.
uint32_t cTSWinProcFamilyTree::RunRelationDialog(cIGZWinProc *dialog, ifaces::cIGZWin *window)
{
    cRZAutoRefCount<cIGZWinGen> host;
    if (window->QueryInterface(cIGZWinGen::kIID, host.AsPPVoid())) host->SetWinProc(dialog);

    const WindowManagerRef windows;
    const cGZRect screen = AreaOf(As<ifaces::cIGZWin>(mWindow->GetMainWindow()));
    window->MoveTo((screen.right - screen.left - window->GetWidth()) / 2,
                   (screen.bottom - screen.top - window->GetHeight()) / 2);
    const uint32_t result = windows->DoModal(window);
    window->Teardown();
    windows->SetFocus(mWindow);
    return result;
}

void cTSWinProcFamilyTree::ApplyRelation(uint32_t relation, Person &first, Person &second)
{
    switch (relation) {
    case kUnrelated:
        RemoveAllTies(first.mId);
        break;
    case kSiblingOf:
        MakeSibling(first, second);
        break;
    case kSpouseOf:
        MakeSpouse(first, second);
        break;
    case kChildOf:
        MakeChild(first, second);
        break;
    case kParentOf:
        MakeParent(first, second);
        break;
    default:
        break;
    }
}

// The first Sim leaves their family and joins the second's as one more child of the same parents.
void cTSWinProcFamilyTree::MakeSibling(Person &first, Person &second)
{
    RemoveAllTies(first.mId);
    JoinParentsOf(second.mId, first);
    for (const uint16_t id : SiblingsOf(second)) {
        if (Person *const sibling = FindPerson(id)) Relate(first, kFamilyTieSibling, *sibling, kFamilyTieSibling);
    }
    Relate(first, kFamilyTieSibling, second, kFamilyTieSibling);
}

// Makes `child` a child of the parents `sibling` has; false when there are none.
bool cTSWinProcFamilyTree::JoinParentsOf(uint32_t sibling, Person &child)
{
    Person *const mother = FindTied(sibling, kFamilyTieMother);
    Person *const father = FindTied(sibling, kFamilyTieFather);
    if (mother) Relate(child, kFamilyTieMother, *mother, kFamilyTieChild);
    if (father) Relate(child, kFamilyTieFather, *father, kFamilyTieChild);
    return mother || father;
}

// The first Sim takes the place of the second's spouse, as a parent of the second's children too.
void cTSWinProcFamilyTree::MakeSpouse(Person &first, Person &second)
{
    RemoveAllTies(first.mId);
    const SimIdVector children = ChildrenOf(second);
    if (Person *const former = FindPerson(GetSpouseId(second.mId))) {
        Unrelate(*former, second);
        for (const uint16_t id : children) {
            if (Person *const child = FindPerson(id)) Unrelate(*former, *child);
        }
    }
    Relate(first, kFamilyTieSpouse, second, kFamilyTieSpouse);
    for (const uint16_t id : children) {
        Person *const child = FindPerson(id);
        if (!child) continue;
        const FamilyTieType role = FindTied(id, kFamilyTieMother) ? kFamilyTieFather : kFamilyTieMother;
        Relate(first, kFamilyTieChild, *child, role);
    }
}

// The first Sim becomes one more child of the second and spouse, a sibling of the children they have.
void cTSWinProcFamilyTree::MakeChild(Person &first, Person &second)
{
    RemoveAllTies(first.mId);
    bool hasParents = false;
    for (const uint16_t id : ChildrenOf(second)) {
        Person *const sibling = FindPerson(id);
        if (!sibling) continue;
        Relate(first, kFamilyTieSibling, *sibling, kFamilyTieSibling);
        if (!hasParents) hasParents = JoinParentsOf(id, first);
    }
    if (hasParents) return;
    Person *const spouse = FindPerson(GetSpouseId(second.mId));
    Relate(second, kFamilyTieChild, first, kFamilyTieMother);
    if (spouse) Relate(*spouse, kFamilyTieChild, first, kFamilyTieFather);
}

// The first Sim becomes a parent of the second and the second's siblings, and the spouse of the parent they have. Of two
// parents the father makes room.
void cTSWinProcFamilyTree::MakeParent(Person &first, Person &second)
{
    RemoveAllTies(first.mId);
    const SimIdVector siblings = SiblingsOf(second);
    Person *const mother = FindTied(second.mId, kFamilyTieMother);
    Person *const father = FindTied(second.mId, kFamilyTieFather);
    if (mother && father) {
        Unrelate(*mother, *father);
        Unrelate(*father, second);
        for (const uint16_t id : siblings) {
            if (Person *const sibling = FindPerson(id)) Unrelate(*father, *sibling);
        }
    }
    if (Person *const partner = mother ? mother : father) {
        Relate(first, kFamilyTieSpouse, *partner, kFamilyTieSpouse);
    }
    const FamilyTieType role = mother ? kFamilyTieFather : kFamilyTieMother;
    Relate(first, kFamilyTieChild, second, role);
    for (const uint16_t id : siblings) {
        if (Person *const sibling = FindPerson(id)) Relate(first, kFamilyTieChild, *sibling, role);
    }
}
