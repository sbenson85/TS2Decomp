// cTSWinProcPOVFamilyTree: where each portrait goes (src/ui/cTSWinProcPOVFamilyTree.h).
//
// The generations are rows. The Sim whose tree it is comes with the ancestors, who stand over the middle of the Sims
// under them; then the spouse to the right and the siblings to the left, full ones first; then the descendants.
#include "ui/cTSWinProcPOVFamilyTree.h"

#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "ifaces/cITSNeighborManager.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cITSGlobals.h"
#include "ui/FamilyTreeParts.h"

#include <algorithm>

using family_tree::AreaOf;
using family_tree::Unite;

// 0x5d5059
void cTSWinProcPOVFamilyTree::Layout(int32_t x, int32_t y)
{
    PlaceAncestors(x, y, mPersonDataId, kGenerations);

    // With children of the Sim's own to the left, the line to the spouse leaves room for theirs.
    const uint32_t spouse = mSpouses.empty() ? kNobody : mSpouses.front();
    IdVector ownChildren;
    const bool hasOwnChildren = spouse != kNobody && CollectChildren(mPersonDataId, spouse, ownChildren, true);
    const cGZRect couple = PlaceCouple(x, y, mPersonDataId, spouse, !hasOwnChildren, true);
    PlaceSiblings(couple.left, y);

    const int32_t bottom = FindPerson(mPersonDataId)->mWindow->GetBottom();
    int32_t childrenX = couple.left;
    if (spouse != kNobody) childrenX += (couple.right - mPersonWidth - couple.left) / 2;
    PlaceDescendants(childrenX, bottom, mPersonDataId, spouse, kGenerations, true, false);
    if (spouse != kNobody) {
        PlaceDescendants(couple.left + mPersonWidth / 2, bottom, mPersonDataId, spouse, kGenerations, false, true);
    }

    for (const auto &[id, person] : mPeople) {
        if (person.mTies && !ShowsAllRelatives(person)) {
            SetChildFlagNotify(person.mWindow.Get(), kHasMoreRelatives, 1, 0);
        }
    }
}

void cTSWinProcPOVFamilyTree::PlacePerson(Person &person, int32_t x, int32_t y)
{
    person.mWindow = CreatePersonWindow(&person, x, y);
    person.mArea = AreaOf(person.mWindow.Get());
}

// The siblings of the Sim whose tree it is, from `x` to the left, and a line over them and the Sim.
void cTSWinProcPOVFamilyTree::PlaceSiblings(int32_t x, int32_t y)
{
    uint32_t mother = kNobody;
    uint32_t father = kNobody;
    const bool hasParents = GetParents(mPersonDataId, &mother, &father);
    IdVector full;
    IdVector half;
    for (const uint32_t sibling : mSiblings) {
        (IsFullSibling(sibling, hasParents, mother, father) ? full : half).push_back(sibling);
    }
    for (const IdVector *const group : {&full, &half}) {
        for (const uint32_t sibling : *group) {
            x -= mPersonWidth;
            PlacePerson(*FindPerson(sibling), x, y);
        }
    }

    if (!full.empty() && full.back() != mPersonDataId) {
        const cGZRect line =
            ConnectPeople(FindPerson(mPersonDataId), FindPerson(full.back()), true, true, true);
        for (const uint32_t sibling : full) {
            if (sibling != full.back() && sibling != mPersonDataId) ConnectDown(line.top, *FindPerson(sibling));
        }
    }
    for (const uint32_t sibling : half) MarkHalfSibling(*FindPerson(sibling));
}

// Whether a sibling has the same parents, or none here either. Those of parents who are not a couple count as half
// siblings: there is no line between the parents for one to start from.
bool cTSWinProcPOVFamilyTree::IsFullSibling(uint32_t sibling, bool hasParents, uint32_t mother, uint32_t father)
{
    uint32_t siblingMother = kNobody;
    uint32_t siblingFather = kNobody;
    const bool siblingHasParents = GetParents(sibling, &siblingMother, &siblingFather);
    if (!hasParents) return !siblingHasParents;
    const bool isSame = (mother == siblingMother && father == siblingFather) ||
                        (father == siblingMother && mother == siblingFather);
    if (!siblingHasParents || !isSame) return false;
    return mother == kNobody || father == kNobody || AreSpouses(mother, father);
}

// Whether everyone this Sim is tied to is in the tree.
bool cTSWinProcPOVFamilyTree::ShowsAllRelatives(const Person &person) const
{
    auto *const neighbors = TSGlobals()->GetNeighborManager();
    const auto isShown = [this, neighbors](uint16_t sim) {
        auto *const neighbor = As<cITSNeighbor>(neighbors->GetNeighbor(sim, 1));
        return neighbor && mPeople.count(neighbor->GetPersonDataId()) != 0;
    };
    for (const FamilyTieType type : {kFamilyTieMother, kFamilyTieFather, kFamilyTieSpouse}) {
        uint16_t relative = 0;
        if (person.mTies->GetTie(type, &relative) && !isShown(relative)) return false;
    }
    SimIdVector siblings;
    if (person.mTies->GetSiblings(&siblings) && !std::all_of(siblings.begin(), siblings.end(), isShown)) return false;
    SimIdVector children;
    return !person.mTies->GetChildren(&children) || std::all_of(children.begin(), children.end(), isShown);
}

// 0x5d4af9
cGZRect cTSWinProcPOVFamilyTree::PlaceCouple(int32_t x, int32_t y, uint32_t first, uint32_t second, bool centerFirst,
                                             bool centerSecond)
{
    Person *const left = FindPerson(first);
    Person *const right = FindPerson(second);
    for (Person *const person : {left, right}) {
        if (!person) continue;
        if (!person->mWindow) PlacePerson(*person, x, y);
        x = person->mWindow->GetRight();
    }
    if (AreSpouses(first, second)) {
        cGZRect area = ConnectPeople(left, right, false, centerFirst, centerSecond);
        Unite(area, AreaOf(left->mWindow.Get()));
        Unite(area, AreaOf(right->mWindow.Get()));
        Unite(left->mArea, area);
        Unite(right->mArea, area);
        return area;
    }
    if (!left && !right) return {x, y, x, y};
    cGZRect area = AreaOf((left ? left : right)->mWindow.Get());
    if (left && right) Unite(area, AreaOf(right->mWindow.Get()));
    return area;
}

// 0x5d5b4a
cGZRect cTSWinProcPOVFamilyTree::PlaceAncestors(int32_t x, int32_t y, uint32_t id, uint32_t generations)
{
    cGZRect area = {x, y, x, y};
    uint32_t mother = kNobody;
    uint32_t father = kNobody;
    if (GetParents(id, &mother, &father)) {
        const int32_t parentsY = y - mGenerationGap - mPersonHeight;
        if (generations > 1) {
            int32_t fatherX = x;
            if (mother != kNobody) fatherX = PlaceAncestors(x, parentsY, mother, generations - 1).right;
            if (father != kNobody) PlaceAncestors(fatherX, parentsY, father, generations - 1);
        }
        area = PlaceCouple(x, parentsY, mother, father, true, true);
    }

    // Under the middle of two parents, or of the space for two.
    Person *const person = FindPerson(id);
    int32_t personX = area.left;
    if (mother != kNobody && father != kNobody) personX += (area.right - mPersonWidth - area.left) / 2;
    PlacePerson(*person, personX, y);

    if (mother != kNobody && father != kNobody && AreSpouses(mother, father)) {
        ConnectVertically(area, AreaOf(person->mWindow.Get()));
    } else {
        for (const uint32_t parent : {mother, father}) {
            if (parent != kNobody) ConnectPeople(FindPerson(parent), person, false, true, false);
        }
    }
    Unite(area, AreaOf(person->mWindow.Get()));
    return area;
}

// 0x5d5884
cGZRect cTSWinProcPOVFamilyTree::PlaceDescendants(int32_t x, int32_t y, uint32_t id, uint32_t spouse,
                                                  uint32_t generations, bool toRight, bool notShared)
{
    IdVector children;
    if (generations == 0 || !CollectChildren(id, spouse, children, notShared)) return {x, y, x, y};

    const int32_t childrenY = y + mGenerationGap;
    cGZRect area = {x, childrenY, x, childrenY};
    for (const uint32_t childId : children) {
        Person &child = *FindPerson(childId);
        const int32_t childX = toRight ? area.right : area.left - mPersonWidth;
        PlacePerson(child, childX, childrenY);
        Unite(area, AreaOf(child.mWindow.Get()));
        Unite(area, PlaceDescendants(childX, child.mWindow->GetBottom(), childId, kNobody, generations - 1, toRight,
                                     false));
    }

    // From the parents to the first child, and from there over the others.
    const Person *const first = FindPerson(children.front());
    const Person *const last = FindPerson(children.back());
    const Person *const parent = FindPerson(id);
    const Person *const other = FindPerson(spouse);
    if (parent && other && !notShared) {
        ConnectDown(parent->mArea.bottom, *first);
    } else {
        ConnectPeople(parent, first, false, !other, notShared || !other);
    }
    if (first != last) {
        const cGZRect line = ConnectPeople(first, last, true, true, true);
        for (const uint32_t childId : children) {
            const Person *const child = FindPerson(childId);
            if (child != first && child != last) ConnectDown(line.top, *child);
        }
    }
    return area;
}
