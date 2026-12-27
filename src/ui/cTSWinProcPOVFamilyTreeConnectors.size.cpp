// cTSWinProcPOVFamilyTree: the lines between the portraits (src/ui/cTSWinProcPOVFamilyTree.h).
#include "ui/cTSWinProcPOVFamilyTree.h"

#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZWin.h"
#include "rz/StaticGetters.h"
#include "ui/FamilyTreeParts.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIPaintingService.h"

using family_tree::AreaOf;
using family_tree::Overlap;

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
    return bitmap;
}

int32_t Width(const cGZRect &area) { return area.right - area.left; }

ifaces::cIGZWin *WindowOf(const BitmapRef &bitmap) { return As<ifaces::cIGZWin>(bitmap->GetWindow()); }

} // namespace

bool cTSWinProcPOVFamilyTree::CreateCornerImage(uint32_t iid, void **out, uint32_t imageId)
{
    const BitmapRef bitmap = CreateImageWindow(imageId, false);
    return bitmap && bitmap->QueryInterface(iid, out);
}

bool cTSWinProcPOVFamilyTree::CreateLineImage(uint32_t iid, void **out, uint32_t imageId)
{
    const BitmapRef bitmap = CreateImageWindow(imageId, true);
    return bitmap && bitmap->QueryInterface(iid, out);
}

// 0x5d3e20
cGZRect cTSWinProcPOVFamilyTree::ConnectPeople(const Person *a, const Person *b, bool above, bool centerA, bool centerB)
{
    // DEVIATION(uninitialized): without a line the original answers what is on its stack (0x5d4490); ours is empty.
    if (!a->mWindow || !b->mWindow || !mCanvas) return {};
    const cGZRect areaA = AreaOf(a->mWindow.Get());
    const cGZRect areaB = AreaOf(b->mWindow.Get());
    if (areaB.top < areaA.top || (areaB.top == areaA.top && areaB.left < areaA.left)) {
        return ConnectPeople(b, a, above, centerB, centerA);
    }
    if (areaB.top > areaA.top) return ConnectUpperToLower(areaA, areaB, centerA, centerB);
    return ConnectSideBySide(areaA, areaB, above, centerA, centerB);
}

// Out of the bottom of the upper area, along, and into the top of the lower one.
cGZRect cTSWinProcPOVFamilyTree::ConnectUpperToLower(const cGZRect &upper, const cGZRect &lower, bool centerUpper,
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
    if (!CreateCornerImage(cIGZWinBitmap::kIID, upperCorner.AsPPVoid(), toRight ? kUpperToRight : kUpperToLeft) ||
        !CreateCornerImage(cIGZWinBitmap::kIID, lowerCorner.AsPPVoid(), toRight ? kLowerToLeft : kLowerToRight)) {
        return {};
    }
    ifaces::cIGZWin *const upperWindow = WindowOf(upperCorner);
    ifaces::cIGZWin *const lowerWindow = WindowOf(lowerCorner);
    upperWindow->MoveTo(upperX - upperWindow->GetWidth() / 2, upper.bottom);
    mCanvas->InsertChild(upperWindow);
    // The pictures share the thickness of the line.
    lowerWindow->MoveTo(lowerX - lowerWindow->GetWidth() / 2, upperWindow->GetBottom() - 2);
    mCanvas->InsertChild(lowerWindow);
    ConnectVertically(AreaOf(lowerWindow), lower);

    cGZRect from = AreaOf(upperWindow);
    from.top = from.bottom;
    cGZRect to = AreaOf(lowerWindow);
    to.bottom = to.top;
    return ConnectHorizontally(from, to, !toRight);
}

// Out of both areas by the same edge.
cGZRect cTSWinProcPOVFamilyTree::ConnectSideBySide(const cGZRect &left, const cGZRect &right, bool above,
                                                   bool centerLeft, bool centerRight)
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
    mCanvas->InsertChild(leftWindow);
    mCanvas->InsertChild(rightWindow);
    return ConnectHorizontally(AreaOf(leftWindow), AreaOf(rightWindow), above);
}

// 0x5d3b74
cGZRect cTSWinProcPOVFamilyTree::ConnectHorizontally(const cGZRect &a, const cGZRect &b, bool above)
{
    if (!mCanvas || Overlap(a, b)) return {};
    if (b.left < a.left) return ConnectHorizontally(b, a, above);
    BitmapRef line;
    if (!CreateLineImage(cIGZWinBitmap::kIID, line.AsPPVoid(), above ? kLineAbove : kLineBelow)) return {};
    ifaces::cIGZWin *const window = WindowOf(line);
    window->MoveTo(a.right, above ? a.top : a.bottom - window->GetHeight());
    const int32_t width = b.left - a.right;
    if (width <= 0) return {};
    window->SetWidth(width);
    mCanvas->InsertChild(window);
    return AreaOf(window);
}

// 0x5d3cd0
cGZRect cTSWinProcPOVFamilyTree::ConnectVertically(const cGZRect &a, const cGZRect &b)
{
    if (!mCanvas || Overlap(a, b)) return {};
    if (b.top < a.bottom) return ConnectVertically(b, a);
    BitmapRef line;
    if (!CreateLineImage(cIGZWinBitmap::kIID, line.AsPPVoid(), kVerticalLine)) return {};
    ifaces::cIGZWin *const window = WindowOf(line);
    window->MoveTo(a.left + (Width(a) - window->GetWidth()) / 2, a.bottom);
    const int32_t height = b.top - a.bottom;
    if (height <= 0) return {};
    window->SetHeight(height);
    mCanvas->InsertChild(window);
    return AreaOf(window);
}

// A line straight down to the middle of a portrait.
void cTSWinProcPOVFamilyTree::ConnectDown(int32_t fromY, const Person &person)
{
    const cGZRect area = AreaOf(person.mWindow.Get());
    ConnectVertically({area.left, fromY, area.right, fromY}, area);
}

// A line that comes out over a half sibling's portrait and ends there: the other parent is not in this tree.
void cTSWinProcPOVFamilyTree::MarkHalfSibling(const Person &person)
{
    BitmapRef corner;
    BitmapRef end;
    // DEVIATION(guard): without the pictures the original crashes (0x5d5412).
    if (!CreateCornerImage(cIGZWinBitmap::kIID, corner.AsPPVoid(), kLowerToRight) ||
        !CreateCornerImage(cIGZWinBitmap::kIID, end.AsPPVoid(), kHalfSiblingEnd)) {
        return;
    }
    const cGZRect area = AreaOf(person.mWindow.Get());
    ifaces::cIGZWin *const cornerWindow = WindowOf(corner);
    ifaces::cIGZWin *const endWindow = WindowOf(end);
    cornerWindow->MoveTo(area.left + (Width(area) - cornerWindow->GetWidth()) / 2,
                         area.top - cornerWindow->GetHeight());
    endWindow->MoveTo(cornerWindow->GetRight(), cornerWindow->GetTop());
    mCanvas->InsertChild(cornerWindow);
    mCanvas->InsertChild(endWindow);
}
