// cGZWinHTML: the part of the page that is seen: layout, scroll bars, drawing, mouse and keys.
#include "gz/cGZWinHTML.h"

#include "gz/HTMLElements.h"
#include "gz/TiledBlit.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cGZWinGrid.h"
#include "gz/cHTMLDocument.h"
#include "gz/cIGZBuffer.h"
#include "ifaces/cIGZWin.h"
#include "rz/MiscHelpersB.h"
#include "ui/cGZWinToolTip.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinScrollbar.h"

#include <algorithm>
#include <cstdlib>

namespace {

enum Key : uint32_t {
    kKeyPageUp = 0x21,
    kKeyPageDown = 0x22,
    kKeyEnd = 0x23,
    kKeyHome = 0x24,
    kKeyLeft = 0x25,
    kKeyUp = 0x26,
    kKeyRight = 0x27,
    kKeyDown = 0x28,
};
enum Modifier : uint32_t { kShift = 1, kControl = 2, kAlt = 4 };

constexpr uint32_t kFillLock = 0x8001; // cIGZBuffer::Lock's flags
constexpr uint32_t kLineLock = 0x8008;
constexpr uint32_t kCopyLock = 0x8010;

constexpr uint32_t kScrollbarMoved = 0x887113a3; // a scroll bar's command; with it comes the number of its window
constexpr uint32_t kVerticalScrollbarId = 0, kHorizontalScrollbarId = 1;

constexpr int32_t kWheelStep = 100;
constexpr uint32_t kBlinkMilliseconds = 500;
constexpr uint32_t kMarkColor = 0x4080ffa0; // ARGB: a pale green, a quarter opaque
constexpr int32_t kElementHit = 2;          // cHTMLElement::HitTest's answer for an element that takes the mouse

int32_t Width(const cGZRect &rect) { return rect.right - rect.left; }
int32_t Height(const cGZRect &rect) { return rect.bottom - rect.top; }

void MoveLeftTo(cGZRect &rect, int32_t left)
{
    rect.right = left + Width(rect);
    rect.left = left;
}
void MoveTopTo(cGZRect &rect, int32_t top)
{
    rect.bottom = top + Height(rect);
    rect.top = top;
}

ifaces::cIGZWin *WindowOf(cIGZWinScrollbar *scrollbar) { return static_cast<ifaces::cIGZWin *>(scrollbar->GetWindow()); }

void SetImageOf(cIGZWinScrollbar *scrollbar, cIGZLegacyImage *image, const cGZRect &rect)
{
    if (!image) return;
    scrollbar->SetImage(wingrid::IsRectEmpty(rect) ? image->GetRect() : &rect.left, image, 0);
}

cIGZWinScrollbar *CreateScrollbar(uint32_t id, uint32_t direction)
{
    auto *const controls = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB());
    return static_cast<cIGZWinScrollbar *>(controls->CreateScrollbar(id, direction, 0, 100, 0));
}

} // namespace

// ---- the page's place ----

cHTMLBODY *cGZWinHTML::Body()
{
    return mPage ? mPage->GetBody() : nullptr;
}

void cGZWinHTML::ResetView()
{
    mLayout.mView = {0, 0, Width(mLayout.mArea), Height(mLayout.mArea)};
}

bool cGZWinHTML::UpdateLayoutArea()
{
    const cGZRect oldArea = mLayout.mArea;
    mLayout.mArea = {mLocalArea[0] + mMarginLeft, mLocalArea[1] + mMarginTop, mLocalArea[2] - mMarginRight,
                     mLocalArea[3] - mMarginBottom};
    mLayout.mView.right = mLayout.mView.left + Width(mLayout.mArea);
    mLayout.mView.bottom = mLayout.mView.top + Height(mLayout.mArea);
    return !(mLayout.mArea == oldArea);
}

void cGZWinHTML::SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    const int32_t oldWidth = mArea[2] - mArea[0];
    const int32_t oldHeight = mArea[3] - mArea[1];
    cGZWin::SetArea(left, top, right, bottom);
    UpdateLayoutArea();
    if (mArea[2] - mArea[0] != oldWidth || mArea[3] - mArea[1] != oldHeight) {
        InvalidateLayout();
    } else if (mParent) {
        mParent->Invalidate();
    }
}

void cGZWinHTML::GetMargins(int32_t *left, int32_t *top, int32_t *right, int32_t *bottom)
{
    *left = mMarginLeft;
    *top = mMarginTop;
    *right = mMarginRight;
    *bottom = mMarginBottom;
}

void cGZWinHTML::SetMargins(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    mMarginLeft = left;
    mMarginTop = top;
    mMarginRight = right;
    mMarginBottom = bottom;
    UpdateLayoutArea();
    InvalidateLayout();
}

void cGZWinHTML::InvalidateLayout()
{
    if (!mPage) return;
    mPage->SetLaidOut(false);
    Invalidate();
    PostPageLaidOut();
}

void cGZWinHTML::LayOutPage(cHTMLBODY *body)
{
    mLayout.Reset();
    body->Layout(&mLayout);
    body->FinishLayout();
    mPage->SetLaidOut(true);
    ChooseScrollbars();
}

void cGZWinHTML::GetContentSize(int32_t *size)
{
    if (!mPage) return;
    cHTMLBODY *const body = mPage->GetBody();
    if (!body) {
        size[0] = size[1] = 0;
        return;
    }
    if (!mPage->IsLaidOut()) LayOutPage(body);
    size[0] = body->mBounds.right;
    size[1] = body->mBounds.bottom;
}

// ---- scrolling ----

void cGZWinHTML::GetScrollPos(int32_t *left, int32_t *top)
{
    *left = mLayout.mView.left;
    *top = mLayout.mView.top;
}

void cGZWinHTML::SetScrollPos(int32_t left, int32_t top)
{
    int32_t contentSize[2];
    GetContentSize(contentSize); // lays the page out, so that its bounds are there
    int32_t oldLeft, oldTop;
    GetScrollPos(&oldLeft, &oldTop);

    cGZRect &view = mLayout.mView;
    const cGZRect &content = mPage->GetBody()->mBounds;
    left = std::max(std::min(left, content.right - Width(view)), 0);
    top = std::max(std::min(top, content.bottom - Height(view)), 0);
    if (left == oldLeft && top == oldTop) return;
    MoveLeftTo(view, left);
    MoveTopTo(view, top);
    if (mHorizontalScrollbar) mHorizontalScrollbar->SetValue(left);
    if (mVerticalScrollbar) mVerticalScrollbar->SetValue(top);
    Invalidate();
}

bool cGZWinHTML::GetAnchorBounds(const cRZString *name, cGZRect *bounds)
{
    const cHTMLAnchor *const anchor = mPage->FindAnchor(name);
    if (!anchor || !anchor->mLaidOut) return false;
    *bounds = anchor->mBounds;
    return true;
}

bool cGZWinHTML::ScrollToAnchor(const cRZString *name)
{
    const cHTMLAnchor *const anchor = mPage->FindAnchor(name);
    if (!anchor || !anchor->mLaidOut) return false;

    const cGZRect &place = anchor->mBounds;
    const int32_t width = mArea[2] - mArea[0] - mMarginLeft - mMarginRight;
    const int32_t height = mArea[3] - mArea[1] - mMarginTop - mMarginBottom;
    int32_t left, top;
    GetScrollPos(&left, &top);
    // ORIGINAL-BUG: a place beyond the view moves it on by its size less the place's, however far the place is
    // (0x97a4c0, 0x97a4e3).
    if (place.right > left + width) left += width - Width(place);
    if (place.left < left) left = place.left;
    if (place.bottom > top + height) top += height - Height(place);
    if (place.top < top) top = place.top;
    SetScrollPos(left, top);
    return true;
}

// ---- the scroll bars ----

bool cGZWinHTML::SetVerticalScrollbarImage(cIGZLegacyImage *image, const cGZRect *rect)
{
    if (image) image->AddRef();
    if (mVerticalScrollImage) mVerticalScrollImage->Release();
    mVerticalScrollImage = image;
    mVerticalScrollImageRect = *rect;
    if (mVerticalScrollbar) SetImageOf(mVerticalScrollbar, image, mVerticalScrollImageRect);
    return true;
}

bool cGZWinHTML::SetHorizontalScrollbarImage(cIGZLegacyImage *image, const cGZRect *rect)
{
    if (image) image->AddRef();
    if (mHorizontalScrollImage) mHorizontalScrollImage->Release();
    mHorizontalScrollImage = image;
    mHorizontalScrollImageRect = *rect;
    if (mHorizontalScrollbar) SetImageOf(mHorizontalScrollbar, image, mHorizontalScrollImageRect);
    return true;
}

bool cGZWinHTML::GetVerticalScrollbarImage(cIGZLegacyImage **image, cGZRect *rect)
{
    *image = mVerticalScrollImage;
    *rect = mVerticalScrollImageRect;
    return *image != nullptr;
}

bool cGZWinHTML::GetHorizontalScrollbarImage(cIGZLegacyImage **image, cGZRect *rect)
{
    *image = mHorizontalScrollImage;
    *rect = mHorizontalScrollImageRect;
    return *image != nullptr;
}

bool cGZWinHTML::ChooseScrollbars()
{
    const cHTMLBODY *const body = Body();
    if (!body) return true;
    const bool isTall = body->mBounds.bottom > Height(mLayout.mView);
    const bool isWide = body->mBounds.right > Width(mLayout.mView);
    const bool mayHaveVertical = mPageFlags & kVerticalScrollbar;
    const bool mayHaveHorizontal = mPageFlags & kHorizontalScrollbar;

    const bool removeVertical = mayHaveVertical && !isTall && mVerticalScrollbar;
    const bool removeHorizontal = mayHaveHorizontal && !isWide && mHorizontalScrollbar;
    const bool createVertical = mayHaveVertical && isTall && !mVerticalScrollbar;
    const bool createHorizontal = mayHaveHorizontal && isWide && !mHorizontalScrollbar;
    if (removeVertical || removeHorizontal) RemoveScrollbars(removeVertical, removeHorizontal);
    if (createVertical || createHorizontal) CreateScrollbars(createVertical, createHorizontal);
    return true;
}

bool cGZWinHTML::CreateScrollbars(bool vertical, bool horizontal)
{
    vertical = vertical && (mPageFlags & kVerticalScrollbar) && !mVerticalScrollbar;
    if (vertical) {
        mVerticalScrollbar = CreateScrollbar(kVerticalScrollbarId, cIGZWinScrollbar::kVertical);
        if (mVerticalScrollbar) {
            SetImageOf(mVerticalScrollbar, mVerticalScrollImage, mVerticalScrollImageRect);
            InsertChild(WindowOf(mVerticalScrollbar));
        } else {
            ClearPageFlag(kVerticalScrollbar);
        }
    }
    horizontal = horizontal && (mPageFlags & kHorizontalScrollbar) && !mHorizontalScrollbar;
    if (horizontal) {
        mHorizontalScrollbar = CreateScrollbar(kHorizontalScrollbarId, cIGZWinScrollbar::kHorizontal);
        if (mHorizontalScrollbar) {
            SetImageOf(mHorizontalScrollbar, mHorizontalScrollImage, mHorizontalScrollImageRect);
            InsertChild(WindowOf(mHorizontalScrollbar));
        } else {
            ClearPageFlag(kHorizontalScrollbar);
        }
    }
    if (vertical || horizontal) {
        InvalidateLayout();
        PlaceScrollbars();
        UpdateScrollbars(true);
    }
    return true;
}

void cGZWinHTML::RemoveScrollbars(bool vertical, bool horizontal)
{
    vertical = vertical && mVerticalScrollbar;
    if (vertical) {
        DestroyWindow(WindowOf(mVerticalScrollbar));
        mVerticalScrollbar->Release();
        mVerticalScrollbar = nullptr;
    }
    horizontal = horizontal && mHorizontalScrollbar;
    if (horizontal) {
        DestroyWindow(WindowOf(mHorizontalScrollbar));
        mHorizontalScrollbar->Release();
        mHorizontalScrollbar = nullptr;
    }
    if (vertical || horizontal) InvalidateLayout();
}

void cGZWinHTML::PlaceScrollbars()
{
    if (mVerticalScrollbar) {
        ifaces::cIGZWin *const window = WindowOf(mVerticalScrollbar);
        window->SetArea(GetWidth() + 1 - window->GetWidth(), 0, GetWidth(), GetHeight());
    }
    if (mHorizontalScrollbar) {
        ifaces::cIGZWin *const window = WindowOf(mHorizontalScrollbar);
        window->SetArea(0, GetHeight() - window->GetHeight(), GetWidth(), GetHeight());
    }
}

void cGZWinHTML::UpdateScrollbars(bool withRange)
{
    const cHTMLBODY *const body = Body();
    if (!body) return;
    const cGZRect &view = mLayout.mView;
    if (mVerticalScrollbar) {
        if (withRange) {
            const int32_t height = body->mBounds.bottom;
            mVerticalScrollbar->SetRange(0, std::max(height - Height(view), 0));
            mVerticalScrollbar->SetLinePageCount(height / 20, height / Height(view) + 1);
        }
        mVerticalScrollbar->SetValue(view.top);
    }
    // ORIGINAL-BUG: what belongs to the horizontal bar goes to the vertical one (0x97aa4d, 0x97aa62, 0x97aa85).
    // DEVIATION(ub-fix): 0x97aa4d takes the vertical one also when there is none.
    if (mHorizontalScrollbar && mVerticalScrollbar) {
        if (withRange) {
            const int32_t width = body->mBounds.right;
            mVerticalScrollbar->SetRange(0, std::max(width - Width(view), 0));
            mVerticalScrollbar->SetLinePageCount(width / 15, width / Width(view) + 1);
        }
        mVerticalScrollbar->SetValue(view.left);
    }
}

bool cGZWinHTML::OnCommand(uint32_t command, uint32_t windowId)
{
    if (command != kScrollbarMoved) return true;
    if (mVerticalScrollbar && WindowOf(mVerticalScrollbar)->GetID() == windowId) {
        MoveTopTo(mLayout.mView, mVerticalScrollbar->GetValue());
        Invalidate();
    } else if (mHorizontalScrollbar && WindowOf(mHorizontalScrollbar)->GetID() == windowId) {
        MoveLeftTo(mLayout.mView, mHorizontalScrollbar->GetValue());
        Invalidate();
    }
    return true;
}

// ---- drawing ----

void cGZWinHTML::SetBackgroundColor(uint8_t red, uint8_t green, uint8_t blue)
{
    cGZWin::SetBackgroundColor(red, green, blue);
    mLayout.mColor = ConvertRGBToNative(red, green, blue);
}

void cGZWinHTML::DrawBackground(cHTMLBODY *body)
{
    const cGZRect area = {mLocalArea[0], mLocalArea[1], mLocalArea[2], mLocalArea[3]};
    if (body && body->mImage) {
        if (!mTargetBuffer->Lock(kCopyLock)) return;
        cIGZBuffer *const image = body->mImage.Get();
        int32_t offset = 0;
        if (!body->mHasFixedBackground) {
            const auto imageHeight = static_cast<int32_t>(image->GetHeight());
            offset = imageHeight - mLayout.mView.top % imageHeight;
        }
        TileBlit(mTargetBuffer, image, image->GetBoundsPtr(), &area, 0, offset, nullptr);
        mTargetBuffer->Unlock(kCopyLock);
    } else if (mPageFlags & kFillsBackground) {
        if (!mTargetBuffer->Lock(kFillLock)) return;
        const bool hasOwnColor = body && body->mBackgroundColor;
        mTargetBuffer->FillRect(hasOwnColor ? *body->mBackgroundColor : GetNativeBackgroundColor(), &area, nullptr);
        mTargetBuffer->Unlock(kFillLock);
    }
}

bool cGZWinHTML::Draw()
{
    mLayout.mBuffer = mTargetBuffer;
    if (cIGZDrawContext *const context = GetDrawContext()) {
        context->SetBlendMode(cIGZDrawContext::kBlendDefault);
        context->SetTextureModulate(true);
        context->SetPremultipliedAlpha(false);
    }
    if (mState != kPageShown) return true;
    cHTMLBODY *const body = Body();
    if (!body) {
        DrawBackground(nullptr);
        return true;
    }

    if (UpdateLayoutArea()) mPage->SetLaidOut(false);
    DrawBackground(body);
    if ((mPageFlags & kOutline) && mTargetBuffer->Lock(kLineLock)) {
        const cGZRect area = {mLocalArea[0], mLocalArea[1], mLocalArea[2], mLocalArea[3]};
        GZWinDrawBufferRectOutline(mTargetBuffer, &area, mOutlineColor, 1);
        mTargetBuffer->Unlock(kLineLock);
    }
    if (!mPage->IsLaidOut()) {
        LayOutPage(body);
        PostPageLaidOut();
    }
    mLayout.Reset();
    body->Draw(&mLayout);

    if (!wingrid::IsRectEmpty(mMarkedRect)) {
        cGZRect place;
        mLayout.ToWindow(&mMarkedRect, &place);
        mDrawContext->SetBlendMode(cIGZDrawContext::kBlendDefault);
        mDrawContext->SetPremultipliedAlpha(false);
        mDrawContext->SetColor(kMarkColor);
        mDrawContext->FillRect(&place);
    }
    return true;
}

bool cGZWinHTML::OnTick(uint32_t time)
{
    const bool phase = time / kBlinkMilliseconds % 2 != 0;
    if (phase != mBlinkPhase) {
        mBlinkPhase = phase;
        Invalidate();
    }
    return true;
}

// ---- mouse and keys ----

bool cGZWinHTML::FindElementAt(cHTMLElement **element, int32_t x, int32_t y)
{
    cHTMLBODY *const body = Body();
    if (!body || !body->mLaidOut || !ContainsPoint(static_cast<uint32_t>(x), static_cast<uint32_t>(y))) return false;
    const cGZRect &area = mLayout.mArea, &view = mLayout.mView;
    return body->HitTest(element, x - area.left + view.left, y - area.top + view.top) == kElementHit;
}

bool cGZWinHTML::OnMouseDown(int32_t x, int32_t y, uint32_t)
{
    const cRZAutoRefCount<cGZWin> keep(this);
    cHTMLElement *element;
    if (FindElementAt(&element, x, y)) element->ShowActive(&mLayout);
    return true;
}

bool cGZWinHTML::OnMouseUp(int32_t x, int32_t y, uint32_t)
{
    const cRZAutoRefCount<cGZWin> keep(this); // the owner may close the window when it hears of the link
    cHTMLElement *element;
    if (!FindElementAt(&element, x, y)) return true;
    element->ShowVisited(&mLayout);
    if (element->mKind == cHTMLElement::kAnchor) {
        const auto *const anchor = static_cast<const cHTMLAnchor *>(element);
        if (const cRZString *const url = anchor->mURL ? anchor->mURL.Get() : anchor->mHref.Get()) FollowLink(url);
    }
    return true;
}

bool cGZWinHTML::OnMouseMove(int32_t x, int32_t y, uint32_t)
{
    if (!(mPageFlags & kFollowsLinks)) return true;
    cHTMLElement *element;
    bool isOverLink = false;
    if (FindElementAt(&element, x, y) && element->mKind == cHTMLElement::kAnchor) {
        const auto *const anchor = static_cast<const cHTMLAnchor *>(element);
        isOverLink = anchor->mHref || anchor->mURL;
    }
    SetCursor(isOverLink ? mLinkCursor : mPageCursor, true);
    return true;
}

bool cGZWinHTML::OnMouseWheel(int32_t, int32_t, uint32_t, int32_t delta)
{
    if (HasCapture()) return true;
    const uint32_t flags = mPageFlags | kKeysScroll;
    for (int32_t step = std::abs(delta) / kWheelStep; step > 0; --step) OnKeyDown(delta > 0 ? kKeyUp : kKeyDown, 0);
    // ORIGINAL-BUG: the flag comes after the keys that need it, and stays (0x9799c1).
    mPageFlags = flags;
    return true;
}

bool cGZWinHTML::OnKeyDown(uint32_t key, uint32_t modifiers)
{
    if (TellOwner(kKeyMessage, key, modifiers)) return true;
    const cHTMLBODY *const body = Body();
    if (!body) return true;
    if (key == 'R') {
        if ((modifiers & (kShift | kControl | kAlt)) != kControl) return true;
        cRZString url;
        GetURL(&url);
        Load(&url, true);
    } else if ((mPageFlags & kKeysScroll) && ScrollByKey(key, body->mBounds)) {
        UpdateScrollbars(true);
        Invalidate();
    }
    return true;
}

// Whether the key moves the view.
bool cGZWinHTML::ScrollByKey(uint32_t key, const cGZRect &content)
{
    cGZRect &view = mLayout.mView;
    const int32_t width = Width(view), height = Height(view);
    const int32_t areaHeight = Height(mLayout.mArea);
    const int32_t verticalStep = key == kKeyPageUp || key == kKeyPageDown ? areaHeight * 9 / 10 : areaHeight / 25;
    const int32_t horizontalStep = width / 25;
    switch (key) {
    case kKeyPageUp:
    case kKeyUp:
        if (view.top <= 0) return false;
        MoveTopTo(view, std::max(view.top - verticalStep, 0));
        return true;
    case kKeyPageDown:
    case kKeyDown:
        if (view.bottom >= content.bottom) return false;
        MoveTopTo(view, std::min(view.top + verticalStep, content.bottom - height));
        return true;
    case kKeyLeft:
        if (view.left <= 0) return false;
        MoveLeftTo(view, std::max(view.left - horizontalStep, 0));
        return true;
    case kKeyRight:
        if (view.right >= content.right) return false;
        MoveLeftTo(view, std::min(view.left + horizontalStep, content.right - width));
        return true;
    case kKeyHome:
        if (view.left == 0 && view.top == 0) return false;
        MoveLeftTo(view, 0);
        MoveTopTo(view, 0);
        return true;
    case kKeyEnd:
        if (view.bottom == content.bottom) return false;
        MoveTopTo(view, std::max(content.bottom - height, 0));
        view.left = 0;
        view.right = height; // ORIGINAL-BUG: the view is as wide as it is high from then on (0x9795a7)
        return true;
    default:
        return false;
    }
}
