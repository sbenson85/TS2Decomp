// cTSWinProcFamilyTree: the lines between the portraits (src/ui/cTSWinProcFamilyTree.h).
#include "ui/cTSWinProcFamilyTree.h"

#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h"
#include "ui/FamilyTreeParts.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIPaintingService.h"

#include <algorithm>

using namespace family_tree;

namespace {

using BitmapRef = cRZAutoRefCount<cIGZWinBitmap>;

constexpr uint32_t kImageGroup = 0x499db772;

// A bitmap window with this picture, clicks passing through and the size the picture's; null without the class or the
// picture.
BitmapRef CreateImageWindow(uint32_t imageId, bool stretched)
{
    BitmapRef bitmap;
    GZCOM()->GetClassObject(cIGZWinBitmap::kClassID, cIGZWinBitmap::kIID, bitmap.AsPPVoid());
    if (!bitmap) return bitmap;
    cRZAutoRefCount<cIGZBuffer> image;
    if (!ui_image::LoadUIImageResource(imageId, cIGZBuffer::kIid, image.AsPPVoid(), kImageGroup)) {
        bitmap = nullptr;
        return bitmap;
    }
    auto *const window = As<cIGZWin>(bitmap->GetWindow());
    window->SetFlag(cGZWin::kFlagBlended, 1);
    window->SetAreaRect(As<int32_t>(image->GetBoundsPtr()));
    if (stretched) {
        window->SetFlag(cGZWin::kFlagTransparent, 1);
        window->SetFlag(cGZWin::kFlagOwnBuffer, 1);
    }
    bitmap->SetImage(As<cIGZLegacyImage>(image.Get()));
    if (stretched) bitmap->SetFlag(cIGZWinBitmap::kFlagEdgeImage, true);
    SetConnectorId(As<ifaces::cIGZWin>(bitmap->GetWindow()), imageId);
    return bitmap;
}

int32_t Width(const cGZRect &area) { return area.right - area.left; }

ifaces::cIGZWin *WindowOf(const BitmapRef &bitmap) { return As<ifaces::cIGZWin>(bitmap->GetWindow()); }

// The area so far with one more in it; the first one replaces the empty area.
void Include(cGZRect &all, const cGZRect &area)
{
    if (all.right == 0) {
        all = area;
    } else {
        Unite(all, area);
    }
}

} // namespace

bool cTSWinProcFamilyTree::CreateCornerImage(uint32_t iid, void **out, uint32_t imageId)
{
    const BitmapRef bitmap = CreateImageWindow(imageId, false);
    return bitmap && bitmap->QueryInterface(iid, out);
}

bool cTSWinProcFamilyTree::CreateLineImage(uint32_t iid, void **out, uint32_t imageId)
{
    const BitmapRef bitmap = CreateImageWindow(imageId, true);
    return bitmap && bitmap->QueryInterface(iid, out);
}

// 0x5d08f2: a line over each group of siblings, with a stem down to each.
cGZRect cTSWinProcFamilyTree::ConnectSiblings()
{
    IdList pending;
    for (const auto &[id, person] : mPeople) pending.push_back(id);

    cGZRect all{};
    while (!pending.empty()) {
        const Person *const person = FindPerson(pending.front());
        pending.pop_front();
        SimIdVector group;
        if (!person->mTies->GetSiblings(&group)) continue;
        group.push_back(static_cast<uint16_t>(person->mId));

        const Person *leftmost = person;
        const Person *rightmost = person;
        for (const uint16_t id : group) {
            const Person *const member = FindPerson(id);
            const int32_t left = member->mWindow->GetLeft();
            if (left < leftmost->mWindow->GetLeft()) {
                leftmost = member;
            } else if (left > rightmost->mWindow->GetLeft()) {
                rightmost = member;
            }
            pending.remove(id);
        }
        if (leftmost == rightmost) continue;

        const cGZRect line =
            ConnectAreas(AreaOf(leftmost->mWindow.Get()), AreaOf(rightmost->mWindow.Get()), true, true, true);
        cGZRect area = line;
        Unite(area, AreaOf(leftmost->mWindow.Get()));
        Unite(area, AreaOf(rightmost->mWindow.Get()));
        for (const uint16_t id : group) {
            Person *const member = FindPerson(id);
            member->mSiblingsArea = area;
            if (member == leftmost || member == rightmost) continue;
            cGZRect stemTop = AreaOf(member->mWindow.Get());
            stemTop.top = line.top;
            stemTop.bottom = line.bottom - 1;
            ConnectVertically(AreaOf(member->mWindow.Get()), stemTop);
        }
        Include(all, area);
    }
    return all;
}

// 0x5d074d: a line under each couple.
cGZRect cTSWinProcFamilyTree::ConnectCouples()
{
    IdList pending;
    for (const auto &[id, person] : mPeople) {
        if (Contains(pending, id)) continue;
        uint16_t spouse = 0;
        if (!person.mTies->GetTie(kFamilyTieSpouse, &spouse)) continue;
        pending.push_back(id);
        pending.push_back(spouse);
    }
    while (!pending.empty()) {
        Person *const person = FindPerson(pending.front());
        pending.pop_front();
        uint16_t spouseId = 0;
        person->mTies->GetTie(kFamilyTieSpouse, &spouseId);
        Person *const spouse = FindPerson(spouseId);
        EraseFirst(pending, spouseId);

        cGZRect area =
            ConnectAreas(AreaOf(person->mWindow.Get()), AreaOf(spouse->mWindow.Get()), false, true, true);
        Unite(area, AreaOf(person->mWindow.Get()));
        Unite(area, AreaOf(spouse->mWindow.Get()));
        person->mCoupleArea = area;
        spouse->mCoupleArea = area;
    }
    return {};
}

// 0x5d04d7: from each couple, or single parent, to the group of their children.
cGZRect cTSWinProcFamilyTree::ConnectParents()
{
    IdList connected;
    cGZRect all{};
    for (const auto &[id, parent] : mPeople) {
        SimIdVector children;
        if (!parent.mTies->GetChildren(&children)) continue;
        cGZRect below{};
        bool hasNew = false;
        for (const uint16_t childId : children) {
            if (Contains(connected, childId)) continue;
            connected.push_back(childId);
            below = FindPerson(childId)->mSiblingsArea;
            hasNew = true;
        }
        if (!hasNew) continue;

        // The line runs straight down inside the narrower of the two.
        cGZRect above = parent.mCoupleArea;
        if (Width(below) < Width(above)) {
            if (below.left >= above.left && below.right <= above.right) {
                above.left = below.left;
                above.right = below.right;
            }
            // From under the one parent of an only child, whose row has no line over it.
            if (Width(below) == mPersonWidth && children.size() == 1 &&
                !(FindTied(children.front(), kFamilyTieMother) && FindTied(children.front(), kFamilyTieFather))) {
                above.bottom = below.top - kGenerationGap;
                above.top = above.bottom - mPersonHeight;
            }
        } else {
            below.left = above.left;
            below.right = above.right;
            if (Width(above) == mPersonWidth) {
                below.top = above.bottom + kGenerationGap;
                below.bottom = below.top + mPersonHeight;
            }
        }
        Include(all, ConnectAreas(above, below, true, true, true));
    }
    return all;
}

// 0x5ce9f0
cGZRect cTSWinProcFamilyTree::ConnectAreas(const cGZRect &a, const cGZRect &b, bool above, bool centerA, bool centerB)
{
    if (!mTreeWindow) return {};
    if (b.top < a.top || (b.top == a.top && b.left < a.left)) return ConnectAreas(b, a, above, centerB, centerA);
    if (b.top > a.top) return ConnectUpperToLower(a, b, centerA, centerB);
    return ConnectSideBySide(a, b, above, centerA, centerB);
}

// Out of the bottom of the upper area, along, and into the top of the lower one.
cGZRect cTSWinProcFamilyTree::ConnectUpperToLower(const cGZRect &upper, const cGZRect &lower, bool centerUpper,
                                                  bool centerLower)
{
    if (upper.left == lower.left) return ConnectVertically(upper, lower);
    const bool toRight = upper.left < lower.left;
    // Off centre, the line leaves and arrives on the sides that face each other.
    const auto lineX = [](const cGZRect &area, bool center, bool onRight) {
        const int32_t width = Width(area);
        if (center) return area.left + width / 2;
        return area.left + (onRight ? width * 2 / 3 : width / 3);
    };
    const int32_t upperX = lineX(upper, centerUpper, toRight);
    const int32_t lowerX = lineX(lower, centerLower, !toRight);

    BitmapRef upperCorner;
    BitmapRef lowerCorner;
    // DEVIATION(uninitialized): without a picture the original answers what is on its stack (0x5ceccb); ours is empty.
    if (!CreateCornerImage(cIGZWinBitmap::kIID, upperCorner.AsPPVoid(), toRight ? kUpperToRight : kUpperToLeft) ||
        !CreateCornerImage(cIGZWinBitmap::kIID, lowerCorner.AsPPVoid(), toRight ? kLowerToLeft : kLowerToRight)) {
        return {};
    }
    ifaces::cIGZWin *const upperWindow = WindowOf(upperCorner);
    ifaces::cIGZWin *const lowerWindow = WindowOf(lowerCorner);
    lowerWindow->MoveTo(lowerX - lowerWindow->GetWidth() / 2, lower.top - lowerWindow->GetHeight());
    // The pictures share the thickness of the line.
    upperWindow->MoveTo(upperX - upperWindow->GetWidth() / 2, lowerWindow->GetTop() + 2 - upperWindow->GetHeight());
    mTreeWindow->InsertChild(lowerWindow);
    mTreeWindow->InsertChild(upperWindow);
    ConnectVertically(AreaOf(upperWindow), upper);

    cGZRect from = AreaOf(upperWindow);
    from.top = from.bottom;
    cGZRect to = AreaOf(lowerWindow);
    to.bottom = to.top;
    return ConnectHorizontally(from, to, !toRight, false);
}

// Out of both areas by the same edge.
cGZRect cTSWinProcFamilyTree::ConnectSideBySide(const cGZRect &left, const cGZRect &right, bool above, bool centerLeft,
                                                bool centerRight)
{
    BitmapRef leftCorner;
    BitmapRef rightCorner;
    CreateCornerImage(cIGZWinBitmap::kIID, leftCorner.AsPPVoid(), above ? kLowerToRight : kUpperToRight);
    CreateCornerImage(cIGZWinBitmap::kIID, rightCorner.AsPPVoid(), above ? kLowerToLeft : kUpperToLeft);
    if (!leftCorner || !rightCorner) return {};
    ifaces::cIGZWin *const leftWindow = WindowOf(leftCorner);
    ifaces::cIGZWin *const rightWindow = WindowOf(rightCorner);

    const int32_t leftX = left.left + (centerLeft ? (Width(left) - leftWindow->GetWidth()) / 2
                                                  : Width(left) * 2 / 3 - leftWindow->GetWidth() / 2);
    const int32_t rightX = right.left + (centerRight ? (Width(right) - rightWindow->GetWidth()) / 2
                                                     : Width(right) / 3 - rightWindow->GetWidth() / 2);
    const int32_t y = above ? left.top - leftWindow->GetHeight() : left.bottom;
    leftWindow->MoveTo(leftX, y);
    rightWindow->MoveTo(rightX, y);
    mTreeWindow->InsertChild(leftWindow);
    mTreeWindow->InsertChild(rightWindow);

    // Further down until the line crosses none of the earlier ones.
    cGZRect from = AreaOf(leftWindow);
    cGZRect to = AreaOf(rightWindow);
    int32_t offset = 0;
    while (CrossesBand(ConnectHorizontally(from, to, above, true))) {
        // DEVIATION(guard): a line over the areas runs along the corners' tops, which this does not move: the original
        // never gets out of its loop (0x5cef77). Ours lets the lines cross.
        if (above) break;
        offset += kBandStep;
        from.bottom += kBandStep;
        to.bottom += kBandStep;
    }
    if (offset != 0) {
        for (ifaces::cIGZWin *const window : {leftWindow, rightWindow}) window->MoveTo(window->GetLeft(), y + offset);
        for (ifaces::cIGZWin *const window : {leftWindow, rightWindow}) {
            cGZRect edge = AreaOf(window);
            edge.top = y;
            edge.bottom = y;
            ConnectVertically(edge, AreaOf(window));
        }
    }
    const cGZRect line = ConnectHorizontally(from, to, above, false);
    mBands.push_back(line);
    return line;
}

bool cTSWinProcFamilyTree::CrossesBand(const cGZRect &line) const
{
    return std::any_of(mBands.begin(), mBands.end(), [&line](const cGZRect &band) { return Overlap(line, band); });
}

// 0x5cf135
cGZRect cTSWinProcFamilyTree::ConnectHorizontally(const cGZRect &a, const cGZRect &b, bool above, bool measureOnly)
{
    if (!mTreeWindow || Overlap(a, b)) return {};
    if (b.left < a.left) return ConnectHorizontally(b, a, above, false);
    BitmapRef line;
    if (!CreateLineImage(cIGZWinBitmap::kIID, line.AsPPVoid(), above ? kLineAbove : kLineBelow)) return {};
    ifaces::cIGZWin *const window = WindowOf(line);
    window->MoveTo(a.right, above ? a.top : a.bottom - window->GetHeight());
    const int32_t width = b.left - a.right;
    if (width <= 0) return {};
    window->SetWidth(width);
    if (measureOnly) {
        line->SetImage(nullptr);
        window->SetActiveChain(false);
    } else {
        mTreeWindow->InsertChild(window);
    }
    return AreaOf(window);
}

// 0x5cf2b0
cGZRect cTSWinProcFamilyTree::ConnectVertically(const cGZRect &a, const cGZRect &b)
{
    if (!mTreeWindow || Overlap(a, b)) return {};
    if (b.top < a.bottom) return ConnectVertically(b, a);
    BitmapRef line;
    if (!CreateLineImage(cIGZWinBitmap::kIID, line.AsPPVoid(), kVerticalLine)) return {};
    ifaces::cIGZWin *const window = WindowOf(line);
    window->MoveTo(a.left + (Width(a) - window->GetWidth()) / 2, a.bottom);
    const int32_t height = b.top - a.bottom;
    if (height <= 0) return {};
    window->SetHeight(height);
    mTreeWindow->InsertChild(window);
    return AreaOf(window);
}
