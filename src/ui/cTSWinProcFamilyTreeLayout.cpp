// cTSWinProcFamilyTree: where each portrait goes (src/ui/cTSWinProcFamilyTree.h).
//
// The generations are rows. The tree is first built as wide as it gets: each Sim to place is put with spouse and
// descendants to the right of what is there. Then families, and Sims inside them, move left a portrait at a time while
// there is room.
#include "ui/cTSWinProcFamilyTree.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZVariant.h"
#include "ui/FamilyTreeParts.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinDragAndDropManager.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIThumbnailService.h"

#include <algorithm>

using namespace family_tree;

namespace {

uint32_t PopFront(cTSWinProcFamilyTree::IdList &ids)
{
    const uint32_t id = ids.front();
    ids.pop_front();
    return id;
}

} // namespace

// 0x5d2023
void cTSWinProcFamilyTree::Rebuild()
{
    mTreeWindow->DestroyChildren();
    mBands.clear();
    if (mPeople.empty()) return;

    IdList unplaced;
    for (auto &[id, person] : mPeople) {
        person.mWindow = nullptr;
        person.mSiblingsArea = {};
        person.mCoupleArea = {};
        if (Contains(unplaced, id)) continue;
        unplaced.push_back(id);
        uint16_t spouse = 0;
        if (person.mTies->GetTie(kFamilyTieSpouse, &spouse)) unplaced.push_back(spouse);
    }
    // One window for the size of a portrait.
    CreatePersonWindow(*FindPerson(PickNext(unplaced, true)), 0, 0);
    mTreeWindow->DestroyChildren();

    PlaceFamilies(unplaced);
    for (auto &[id, person] : mPeople) {
        if (!person.mWindow) continue;
        person.mSiblingsArea = AreaOf(person.mWindow.Get());
        person.mCoupleArea = person.mSiblingsArea;
    }
    ConnectSiblings();
    ConnectCouples();
    ConnectParents();
    FinishWindow();
}

// Places everyone, family by family from left to right, and closes the gaps.
void cTSWinProcFamilyTree::PlaceFamilies(IdList &unplaced)
{
    IdList roots;
    cGZRect area{};
    int32_t x = 0;
    while (!unplaced.empty()) {
        const uint32_t id = PickNext(unplaced, true);
        const Person &root = *FindPerson(id);
        EraseFirst(unplaced, id);
        if (root.mWindow) continue;
        roots.push_back(id);

        // Three rows for the generations of the elders, the adults, and the rest.
        const int32_t band = GetAgeBand(root.mAge);
        int32_t y = 0;
        if (band <= kTeen) {
            y = 2 * (mPersonHeight + kGenerationGap);
        } else if (band <= kAdult) {
            y = mPersonHeight + kGenerationGap;
        }
        Unite(area, PlacePerson(id, x, y));
        SimIdVector siblings;
        if (root.mTies->GetSiblings(&siblings)) Unite(area, PlaceRow(area.right, y, siblings));

        IdList generation{id};
        generation.insert(generation.end(), siblings.begin(), siblings.end());
        // Each move may make room for the others: start over after one.
        IdList toMove = generation;
        while (!toMove.empty()) {
            if (CompactLeft(root.mWindow->GetLeft(), PopFront(toMove), true)) toMove = generation;
        }
        area = AreaOf(root.mWindow.Get());
        for (const auto &[otherId, other] : mPeople) {
            if (other.mWindow) Unite(area, AreaOf(other.mWindow.Get()));
        }
        x = area.right;
    }

    IdList toMove = roots;
    while (!toMove.empty()) {
        if (CompactFamilyLeft(PopFront(toMove))) toMove = roots;
    }
}

// Moves the finished tree to its place in the window, which grows to hold it, and the lines in front.
void cTSWinProcFamilyTree::FinishWindow()
{
    auto *const tree = As<cIGZWin>(mTreeWindow);
    cGZRect area{};
    tree->VisitChildren(cIGZWin::kIid, &UniteChildArea, &area);
    tree->VisitChildren(cIGZWin::kIid, &MoveToOrigin, &area);
    if (mFitWindow) {
        if (tree->GetWidth() < area.right - area.left) tree->SetWidth(area.right - area.left);
        if (tree->GetHeight() < area.bottom - area.top) tree->SetHeight(area.bottom - area.top);
    }
    if (mCenter) tree->VisitChildren(cIGZWin::kIid, &CenterInParent, &area);
    for (uint32_t connector : {kCornerId, kVerticalLineId, kHorizontalLineId}) {
        tree->VisitChildren(cIGZWin::kIid, &RaiseWithId, &connector);
    }
}

// 0x5cf62b
ifaces::cIGZWin *cTSWinProcFamilyTree::CreatePersonWindow(const Person &person, int32_t x, int32_t y)
{
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    LoadUIScript(kPersonScript, nullptr, nullptr, controls.AsOut(), true);
    controls->SetOwnsWindows(false);
    auto *const button = As<ifaces::cIGZWin>(controls->FindWindowById(kPersonButton));
    auto *const window = As<ifaces::cIGZWin>(controls->GetWindowAt(0));
    mPersonWidth = window->GetWidth();
    mPersonHeight = window->GetHeight();

    As<cIGZWin>(button)->SetCaption(&person.mName);
    const cRZAutoRefCount<cRZVariant> id(new cRZVariant(static_cast<int32_t>(person.mId)));
    button->SetProperty(kPersonIdProperty, static_cast<cIGZVariant *>(id.Get()));
    if (x != -1 && y != -1) window->MoveTo(x, y);
    window->SetFlag(cGZWin::kFlagRaisable, 1);

    // The name is the tooltip: the button is under the portrait and shows no caption.
    cRZAutoRefCount<cIGZWinBtn> label;
    if (button->QueryInterface(cIGZWinBtn::kIID, label.AsPPVoid())) {
        label->SetTooltip(&person.mName);
        label->SetStyle(cIGZWinBtn::kStyleCaption, 0);
    }
    if (person.mPortrait)
        ShowPortrait(As<ifaces::cIGZWin>(controls->FindWindowById(kPersonPortrait)), person.mPortrait.Get());

    if (mDraggable) {
        ScopedRef service{};
        AcquireDragAndDropManager(&service);
        if (auto *const manager = As<cIGZWinDragAndDropManager>(service.mObject))
            manager->SetWindowDraggable(button, true);
        button->AddMessageHook(mDragFilter.Get());
        service.ReleaseObject();
    }
    mTreeWindow->InsertChild(window);
    return window;
}

// Shows a Sim's portrait in a bitmap window, cut to the picture the script gave the window.
void cTSWinProcFamilyTree::ShowPortrait(ifaces::cIGZWin *window, cIGZBuffer *portrait)
{
    cRZAutoRefCount<cIGZWinBitmap> bitmap;
    if (!window || !window->QueryInterface(cIGZWinBitmap::kIID, bitmap.AsPPVoid())) return;
    cRZAutoRefCount<cIGZBuffer> mask;
    bitmap->GetImage(cIGZBuffer::kIid, mask.AsPPVoid());
    cRZAutoRefCount<cIGZBuffer> fitted;
    auto *const frame = As<ifaces::cIGZWin>(bitmap->GetWindow());
    if (!ui_image::FitBuffer(portrait, frame->GetWidth(), frame->GetHeight(), cIGZBuffer::kIid, fitted.AsPPVoid()))
        return;
    if (mask) ui_image::ApplyAlphaMask(mask.Get(), fitted.Get());
    bitmap->SetImage(As<cIGZLegacyImage>(fitted.Get()));
}

// ---- the order ------------------------------------------------------------------------------------------------------

// 0x5d0d4a
uint32_t cTSWinProcFamilyTree::PickNext(const IdList &ids, bool rootsFirst)
{
    const Person *best = nullptr;
    for (const uint32_t id : ids) {
        const Person *const candidate = FindPerson(id);
        if (!candidate || candidate == best) continue;
        if (!best || GoesBefore(*candidate, *best, rootsFirst)) best = candidate;
    }
    return best->mId;
}

bool cTSWinProcFamilyTree::GoesBefore(const Person &candidate, const Person &best, bool rootsFirst)
{
    if (candidate.mWindow) return false;
    if (best.mWindow) return true;
    if (rootsFirst) {
        if (HasParent(candidate.mId)) return false;
        if (HasParent(best.mId)) return true;
    }
    // Someone whose family is there already.
    const bool candidateHasRelative = HasPlacedRelative(candidate.mId);
    const bool bestHasRelative = HasPlacedRelative(best.mId);
    if (candidateHasRelative != bestHasRelative) return candidateHasRelative;

    // Of the elders those with children, then those with siblings; an elder with neither has no advantage.
    const int32_t candidateBand = GetAgeBand(candidate.mAge);
    const int32_t bestBand = GetAgeBand(best.mAge);
    if (candidateBand > kAdult) {
        const bool bestIsElder = bestBand > kAdult;
        if (CountChildren(candidate.mId) && !(bestIsElder && CountChildren(best.mId))) return true;
        if (FindTied(candidate.mId, kFamilyTieSibling) && !(bestIsElder && FindTied(best.mId, kFamilyTieSibling))) {
            return true;
        }
    }
    if (candidateBand != bestBand || bestHasRelative) return false;
    if (CountChildren(candidate.mId) && !CountChildren(best.mId)) return true;
    return GetSpouseId(candidate.mId) != kNobody && GetSpouseId(best.mId) == kNobody;
}

bool cTSWinProcFamilyTree::HasParent(uint32_t id)
{
    return FindTied(id, kFamilyTieMother) || FindTied(id, kFamilyTieFather);
}

// 0x5d0be7
bool cTSWinProcFamilyTree::HasPlacedRelative(uint32_t id)
{
    const Person *const person = FindPerson(id);
    if (!person || HasParent(id)) return false;
    const auto isPlaced = [this](uint32_t relative) {
        const Person *const found = FindPerson(relative);
        return found && found->mWindow;
    };
    if (isPlaced(GetSpouseId(id))) return true;
    SimIdVector siblings;
    if (person->mTies->GetSiblings(&siblings) && std::any_of(siblings.begin(), siblings.end(), isPlaced)) return true;
    SimIdVector children;
    return person->mTies->GetChildren(&children) && std::any_of(children.begin(), children.end(), isPlaced);
}

// ---- the first places -----------------------------------------------------------------------------------------------

// 0x5d1357
cGZRect cTSWinProcFamilyTree::PlacePerson(uint32_t id, int32_t x, int32_t y)
{
    cGZRect area = {x, y, x, y};
    Person *const person = FindPerson(id);
    if (!person || person->mWindow) return area;
    person->mWindow = CreatePersonWindow(*person, x, y);
    area = AreaOf(person->mWindow.Get());
    if (GetSpouseId(id) != kNobody) Unite(area, PlaceSpouse(id, person->mWindow->GetRight(), y));
    if (CountChildren(id)) {
        SimIdVector children;
        person->mTies->GetChildren(&children);
        Unite(area, PlaceRow(x, y + mPersonHeight + kGenerationGap, children));
    }
    return area;
}

// 0x5cdf81
cGZRect cTSWinProcFamilyTree::PlaceSpouse(uint32_t id, int32_t x, int32_t y)
{
    const Person *const person = FindPerson(id);
    Person *const spouse = FindPerson(GetSpouseId(id));
    if (!person || !spouse || spouse->mWindow || !JoinsFamilyOf(*spouse, *person)) return {x, y, x, y};
    spouse->mWindow = CreatePersonWindow(*spouse, x, y);
    return AreaOf(spouse->mWindow.Get());
}

// Whether the spouse is shown beside this Sim, in their family: not when the spouse has a family of their own here.
bool cTSWinProcFamilyTree::JoinsFamilyOf(const Person &spouse, const Person &person)
{
    // ORIGINAL-BUG: a spouse with only a father counts as one without parents: the original asks for the mother twice
    // (0x5ce01b, and 0x5ce219 in CollectDescendants).
    uint16_t mother = 0;
    if (spouse.mTies->GetTie(kFamilyTieMother, &mother)) return false;
    SimIdVector siblings;
    person.mTies->GetSiblings(&siblings);
    if (siblings.empty()) return true;
    siblings.clear();
    return !spouse.mTies->GetSiblings(&siblings);
}

// 0x5d1492
cGZRect cTSWinProcFamilyTree::PlaceRow(int32_t x, int32_t y, const SimIdVector &ids)
{
    // An only child goes between the two parents.
    if (ids.size() == 1 && FindTied(ids.front(), kFamilyTieMother) && FindTied(ids.front(), kFamilyTieFather)) {
        return PlacePerson(ids.front(), x + mPersonWidth / 2, y);
    }
    cGZRect area = {x, y, x, y};
    IdList unplaced(ids.begin(), ids.end());
    while (!unplaced.empty()) {
        const uint32_t id = PickNext(unplaced, false);
        if (!FindPerson(id)->mWindow) Unite(area, PlacePerson(id, area.right, y));
        EraseFirst(unplaced, id);
    }
    return area;
}

// ---- moving together ------------------------------------------------------------------------------------------------

// 0x5ce1a2
void cTSWinProcFamilyTree::CollectDescendants(uint32_t id, IdList &out, bool withSpouse)
{
    const Person *const person = FindPerson(id);
    if (!person) return;
    if (withSpouse) {
        const uint32_t spouse = GetSpouseId(id);
        if (spouse != kNobody && JoinsFamilyOf(*FindPerson(spouse), *person)) out.push_back(spouse);
    }
    SimIdVector children;
    if (!person->mTies->GetChildren(&children)) return;
    for (const uint16_t child : children) {
        out.push_back(child);
        CollectDescendants(child, out, true);
    }
}

// 0x5cfae0
cGZRect cTSWinProcFamilyTree::GetSubtreeArea(uint32_t id, bool withSpouse)
{
    const Person *const person = FindPerson(id);
    if (!person) return {};
    IdList descendants;
    CollectDescendants(id, descendants, withSpouse);
    cGZRect area = AreaOf(person->mWindow.Get());
    for (const uint32_t descendantId : descendants) {
        const Person *const descendant = FindPerson(descendantId);
        if (!descendant || !descendant->mWindow) continue;
        // The spouse alone: the children are on the list already.
        if (descendantId == GetSpouseId(id)) {
            Unite(area, AreaOf(descendant->mWindow.Get()));
        } else {
            Unite(area, GetSubtreeArea(descendantId, withSpouse));
        }
    }
    return area;
}

// 0x5ce6cf
bool cTSWinProcFamilyTree::CompactLeft(int32_t minX, uint32_t id, bool withDescendants)
{
    const Person &person = *FindPerson(id);
    if (!person.mWindow) return false;

    IdList descendants;
    if (withDescendants) {
        CollectDescendants(id, descendants, false);
        for (auto it = descendants.begin(); it != descendants.end();) {
            const Person &descendant = *FindPerson(*it);
            // DEVIATION(guard): a Sim placed as a spouse waits for a place of their own family's for their children by
            // someone else. The original reads through the null window of such a child (0x5ce7c9).
            if (!descendant.mWindow) {
                ++it;
                continue;
            }
            const int32_t left = GetParentLeft(descendant, person);
            if (descendant.mWindow->GetLeft() < left) return false;
            // Each move may make room for the others: start over after one.
            it = CompactLeft(left, *it, true) ? descendants.begin() : std::next(it);
        }
        const uint32_t spouse = GetSpouseId(id);
        if (spouse != kNobody && CompactLeft(person.mWindow->GetLeft(), spouse, false)) return true;
    }

    cGZRect area = withDescendants ? GetSubtreeArea(id, false) : AreaOf(person.mWindow.Get());
    int32_t best = 0;
    area.left -= mPersonWidth;
    area.right -= mPersonWidth;
    for (int32_t distance = mPersonWidth; minX < area.left; distance += mPersonWidth) {
        bool isFree = true;
        bool hasNeighbor = false;
        for (const auto &[otherId, other] : mPeople) {
            if (otherId == id || !other.mWindow || Contains(descendants, otherId)) continue;
            hasNeighbor = true;
            if (Overlap(AreaOf(other.mWindow.Get()), area)) isFree = false;
        }
        // Past someone in the way there can be room again.
        if (isFree && hasNeighbor) best = distance;
        area.left -= mPersonWidth;
        area.right -= mPersonWidth;
    }
    if (best > 0) MoveLeft(person, descendants, best);
    return best > 0;
}

// The left edge of the parent a descendant of `ancestor` stays right of: the mother, or the father of one without a
// mother; the ancestor when neither has a place.
int32_t cTSWinProcFamilyTree::GetParentLeft(const Person &descendant, const Person &ancestor)
{
    uint16_t parentId = 0;
    if ((descendant.mTies->GetTie(kFamilyTieMother, &parentId) ||
         descendant.mTies->GetTie(kFamilyTieFather, &parentId)) &&
        parentId != 0) {
        const Person &parent = *FindPerson(parentId);
        if (parent.mWindow) return parent.mWindow->GetLeft();
    }
    return ancestor.mWindow->GetLeft();
}

// 0x5ce410
bool cTSWinProcFamilyTree::CompactFamilyLeft(uint32_t id)
{
    const Person &person = *FindPerson(id);
    IdList family;
    CollectDescendants(id, family, true);
    SimIdVector siblings;
    person.mTies->GetSiblings(&siblings);
    for (const uint16_t sibling : siblings) {
        if (FindPerson(sibling)) family.push_back(sibling);
    }

    cGZRect area = GetFamilyArea(person);
    int32_t distance = 0;
    area.left -= mPersonWidth;
    area.right -= mPersonWidth;
    while (area.left >= 0) {
        bool isFree = true;
        bool hasNeighbor = false;
        for (const auto &[otherId, other] : mPeople) {
            if (otherId == id || !other.mWindow || Contains(family, otherId)) continue;
            hasNeighbor = true;
            if (Overlap(GetFamilyArea(other), area)) isFree = false;
        }
        if (!isFree || !hasNeighbor) break;
        distance += mPersonWidth;
        area.left -= mPersonWidth;
        area.right -= mPersonWidth;
    }
    if (distance > 0) MoveLeft(person, family, distance);
    return distance > 0;
}

// The area of a Sim's family: spouse, descendants, and the siblings with theirs.
cGZRect cTSWinProcFamilyTree::GetFamilyArea(const Person &person)
{
    cGZRect area = GetSubtreeArea(person.mId, true);
    SimIdVector siblings;
    if (!person.mTies->GetSiblings(&siblings)) return area;
    for (const uint16_t sibling : siblings) {
        if (FindPerson(sibling)) Unite(area, GetSubtreeArea(sibling, true));
    }
    return area;
}

// Moves a Sim, and those of the others that have a place.
void cTSWinProcFamilyTree::MoveLeft(const Person &person, const IdList &others, int32_t distance)
{
    person.mWindow->MoveTo(person.mWindow->GetLeft() - distance, person.mWindow->GetTop());
    for (const uint32_t id : others) {
        const Person *const other = FindPerson(id);
        if (!other || !other->mWindow || other == &person) continue;
        other->mWindow->MoveTo(other->mWindow->GetLeft() - distance, other->mWindow->GetTop());
    }
}
