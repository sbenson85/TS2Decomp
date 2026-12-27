#include "ui/cGZWinGen.h"

#include <algorithm>
#include <bit>

#include "game/vtable.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZCOM.h"
#include "gz/cRZCursor.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h"
#include "rz/StaticGetters.h"
#include "ui/GZWinHelpers.h"

#pragma comment(linker, "/alternatename:_cGZWinGen_Constructor=??0cGZWinGen@@QAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cGZWinGen_vftable=??_7cGZWinGen@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinGen_cIGZWinGen_vftable=??_7cGZWinGen@@6BcIGZWinGen@@@")

namespace {

constexpr uint32_t kCommandButtonClick = 0x287259f6;
constexpr uint32_t kInputEventEndModal = 0xf;
constexpr uint32_t kKeyEscape = 0x1b;
constexpr uint32_t kKeyF4 = 0x73;
constexpr uint32_t kModifierAlt = 0x4;
constexpr uint32_t kFlagModal = 0x1000; // a bit of cGZWin's flags: keys go no further, and closing ends the modal loop

// The control manager's image and colours this window takes by default.
constexpr uint32_t kDefaultBackImage = 0xe2b14588;
constexpr uint32_t kBarBackgroundColor = 0xbb5b2ec6;
constexpr uint32_t kBarBorderColor = 0xbb5b2ec7;

// The cursor manager's cursors for the window's edges.
constexpr uint32_t kCursorTopRightBottomLeft = 7;
constexpr uint32_t kCursorTopBottom = 8;
constexpr uint32_t kCursorTopLeftBottomRight = 9;
constexpr uint32_t kCursorLeftRight = 10;
constexpr uint32_t kCursorAnyEdge = 0x11; // when the manager lacks the one wanted

constexpr int32_t kSideBarWidth = 8;
constexpr int32_t kDividerHeight = 8;
constexpr uint8_t kTitleBarStyle = cIGZWinFlatRect::kBorderLeft | cIGZWinFlatRect::kBorderTop |
                                   cIGZWinFlatRect::kBorderRight | cIGZWinFlatRect::kBorderBottom;
constexpr uint8_t kSideBarStyle = // open at the top, where it meets the title bar
    cIGZWinFlatRect::kBorderLeft | cIGZWinFlatRect::kBorderRight | cIGZWinFlatRect::kBorderBottom;
constexpr uint8_t kDividerStyle = // open at the left, where it meets the side bar
    cIGZWinFlatRect::kBorderTop | cIGZWinFlatRect::kBorderRight | cIGZWinFlatRect::kBorderBottom;

// What the title bar (0x93910d) calls its buttons: it shows or hides the first three and disables or enables the others.
constexpr uint32_t kTitleButtonClose = 0x1;
constexpr uint32_t kTitleButtonMinMax = 0x2;
constexpr uint32_t kTitleButtonGoBack = 0x4;
constexpr uint32_t kTitleButtonCloseDisabled = 0x100;
constexpr uint32_t kTitleButtonMinMaxDisabled = 0x200;
constexpr uint32_t kTitleButtonGoBackDisabled = 0x400;

const cGZRect *AsRect(const int32_t *rect) { return reinterpret_cast<const cGZRect *>(rect); }
int32_t WidthOf(const cGZRect &rect) { return rect.right - rect.left; }
int32_t HeightOf(const cGZRect &rect) { return rect.bottom - rect.top; }

WindowMessage GenMessage(uint32_t id, void *object = nullptr, void *object2 = nullptr)
{
    WindowMessage message;
    message.id = id;
    message.object = object;
    message.object2 = object2;
    message.param3 = 0;
    return message;
}

// The title bar button a cGZWinGen flag is about; 0 for the other flags.
uint32_t TitleButtonOf(uint32_t flag)
{
    switch (flag) {
    case cIGZWinGen::kFlagCloseVisible:
        return kTitleButtonClose;
    case cIGZWinGen::kFlagGoBackVisible:
        return kTitleButtonGoBack;
    case cIGZWinGen::kFlagMinMaxVisible:
        return kTitleButtonMinMax;
    case cIGZWinGen::kFlagCloseDisabled:
        return kTitleButtonCloseDisabled;
    case cIGZWinGen::kFlagGoBackDisabled:
        return kTitleButtonGoBackDisabled;
    case cIGZWinGen::kFlagMinMaxDisabled:
        return kTitleButtonMinMaxDisabled;
    default:
        return 0;
    }
}

void ApplyLimits(const cGZWinGen::SizeLimits &limits, cGZRect *rect)
{
    if (WidthOf(*rect) < limits.minWidth)
        rect->right = rect->left + limits.minWidth;
    else if (WidthOf(*rect) > limits.maxWidth)
        rect->right = rect->left + limits.maxWidth;
    if (HeightOf(*rect) < limits.minHeight)
        rect->bottom = rect->top + limits.minHeight;
    else if (HeightOf(*rect) > limits.maxHeight)
        rect->bottom = rect->top + limits.maxHeight;
}

// The control manager's colours for the title bar, side bar and dividers; 0 when there is no manager.
struct BarColors {
    uint32_t background = 0;
    uint32_t border = 0;

    explicit BarColors(cIGZWinCtrlMgr *controls)
    {
        if (!controls) return;
        background = controls->GetColor(kBarBackgroundColor);
        border = controls->GetColor(kBarBorderColor);
    }
};

// 0x939f7f, UpdateDividers' visitor: fits a flat rectangle child to the area inside the border. `context` points at the
// border's width (high half) and height (low half).
bool __cdecl FitFlatRect(cIGZWin *window, uint32_t, void *child, void *context)
{
    const uint32_t gutters = *static_cast<const uint32_t *>(context);
    const int32_t gutterX = static_cast<int32_t>(gutters >> 16);
    const int32_t gutterY = static_cast<int32_t>(gutters & 0xffff);
    cGZRect inside;
    inside.left = gutterX;
    inside.top = gutterY;
    inside.bottom = window->GetHeight() - gutterY;
    inside.right = window->GetWidth() - gutterX;
    return static_cast<cIGZWinFlatRect *>(child)->FitToArea(&inside);
}

} // namespace

// 0x937b4c
cGZWinGen::cGZWinGen()
    : mGenFlags(0), mDraggedRegion(kRegionNone), mHoveredRegion(kRegionNone), mMinWidth(0), mMinHeight(0),
      mTitleBar(nullptr), mBackImageType(kBackImageEdge), mBackImage(nullptr), mWinProc(nullptr), mGenUserData(0),
      mGutterX(4), mGutterY(4)
{
    cGZWinGen::SetGenFlag(kFlagCloseVisible, true);
    cGZWinGen::SetGenFlag(kFlagDefaultKeys, true);
    cGZWinGen::SetGenFlag(kFlagMoveable, true);
}

// 0x937c98
cGZWinGen::~cGZWinGen() noexcept { cGZWinGen::Teardown(); }

// 0x938d02
bool cGZWinGen::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cIGZWinGen::kIID) {
        *ppv = static_cast<cIGZWinGen *>(this);
        AddRef();
        return true;
    }
    return cGZWin::QueryInterface(riid, ppv);
}

bool cGZWinGen::NotifyWinProc(WindowMessage &message)
{
    if (!mWinProc) return false;
    if (mWinProc->DoWinProcMessage(Self(), &message)) return true;
    // DoWinProcMessage may have taken the procedure out.
    return mWinProc && mWinProc->HandlesMessage(Self(), message.id, static_cast<uint32_t>(message.param1),
                                                static_cast<uint32_t>(message.param2), message.param3);
}

bool cGZWinGen::AskWinProc(WindowMessage &message)
{
    if (!mWinProc) return false;
    if (mWinProc->DoWinProcMessage(Self(), &message)) return true;
    return mWinProc && mWinProc->HandlesMessage(Self(), message.id, static_cast<uint32_t>(message.param1),
                                                static_cast<uint32_t>(message.param2), 0);
}

bool cGZWinGen::AskClientArea(cGZRect *client, cGZRect *windowArea)
{
    SizeLimits limits;
    WindowMessage question = GenMessage(kClientAreaMessage, &limits, client);
    if (!AskWinProc(question)) return false;
    ApplyLimits(limits, client);
    AreaAroundClient(client, windowArea);
    return true;
}

// 0x937fb7: the window procedure sees mouse messages but cannot stop them; it can stop the others, after the message
// hooks.
bool cGZWinGen::DoMessage(cGZMessage *message)
{
    WindowMessage *windowMessage = AsWindowMessage(message);
    if (windowMessage->id == kUpdateLayoutMessage) {
        if (static_cast<uint32_t>(windowMessage->param1) != mID) return false;
        UpdateLayout();
        return true;
    }
    if (windowMessage->id >= WindowMessage::kMouseDown && windowMessage->id <= WindowMessage::kMouseWheel) {
        if (mWinProc) {
            const cRZAutoRefCount<cGZWinGen> keepAlive(this);
            NotifyWinProc(*windowMessage);
        }
        return cGZWin::DoMessage(message);
    }
    if (cGZWin::CallMessageHooks(windowMessage)) return true;
    if (mWinProc) {
        const cRZAutoRefCount<cGZWinGen> keepAlive(this);
        if (NotifyWinProc(*windowMessage)) return true;
    }
    return cGZWin::HandleMessage(windowMessage);
}

// 0x938841
bool cGZWinGen::Activate()
{
    if (cGZWin::IsActivated()) return true;
    cGZWin::Activate();

    ServiceQueryHolder service;
    service.QueryWithIdsC();
    cIGZWinCtrlMgr *controls = static_cast<cIGZWinCtrlMgr *>(service.mObject);
    if (controls && !mBackImage) {
        if (cIGZUnknown *image = controls->GetImage(kDefaultBackImage))
            SetBackImage(kBackImageTiled, static_cast<cIGZLegacyImage *>(image));
    }
    if (!IsGenFlagSet(kFlagNoTitleBar)) CreateTitleBar();
    UpdateDividers();
    ComputeClientArea(GetWidth(), GetHeight(), &mClientArea);

    // A procedure that takes the message neither way stops the activation; one that removes itself does not.
    WindowMessage activate = GenMessage(kActivateMessage);
    if (mWinProc && !mWinProc->DoWinProcMessage(Self(), &activate) && mWinProc &&
        !mWinProc->HandlesMessage(Self(), activate.id, 0, 0, 0)) {
        service.ReleaseObject();
        return false;
    }
    UpdateLayout();
    service.ReleaseObject();
    return true;
}

// 0x9394a0
bool cGZWinGen::Teardown()
{
    if (!cGZWin::IsActivated()) return true;

    const cRZAutoRefCount<cGZWinGen> keepAlive(this);
    Hide();
    if (mTitleBar) {
        RemoveChild(mTitleBar->Self());
        mTitleBar->Teardown();
        mTitleBar->Release();
        mTitleBar = nullptr;
    }
    if (mBackImage) {
        mBackImage->Release();
        mBackImage = nullptr;
    }
    WindowMessage teardown = GenMessage(kTeardownMessage);
    NotifyWinProc(teardown);
    SetWinProc(nullptr);
    mAttachments.clear();
    return cGZWin::Teardown();
}

// 0x938dc9
void cGZWinGen::SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    int32_t width = std::max(mMinWidth, right - left);
    int32_t height = std::max(mMinHeight, bottom - top);
    if (width == GetWidth() && height == GetHeight()) {
        cGZWin::SetArea(left, top, left + width, top + height);
    } else {
        if (mWinProc) {
            cGZRect client;
            cGZRect area;
            ComputeClientArea(width, height, &client);
            if (AskClientArea(&client, &area)) {
                width = WidthOf(area);
                height = HeightOf(area);
            }
        }
        cGZWin::SetArea(left, top, left + width, top + height);
        UpdateDividers();
        ComputeClientArea(width, height, &mClientArea);
    }
    if (mWinProc) {
        WindowMessage layout = GenMessage(kLayoutMessage, &mClientArea, GetAreaPtr());
        NotifyWinProc(layout);
    }
}

// 0x938c51
bool cGZWinGen::ContainsScreenPoint(int32_t x, int32_t y)
{
    ScreenToWindow(&x, &y);
    return ContainsPoint(static_cast<uint32_t>(x), static_cast<uint32_t>(y));
}

// 0x938c7e
bool cGZWinGen::ContainsPoint(uint32_t x, uint32_t y)
{
    uint8_t inside = 0;
    WindowMessage hitTest = GenMessage(kHitTestMessage, nullptr, &inside);
    hitTest.param1 = static_cast<int32_t>((x << 16) | (y & 0xffff));
    if (AskWinProc(hitTest)) return inside != 0;
    return cGZWin::ContainsPoint(x, y);
}

// 0x939083
bool cGZWinGen::SetCaption(const cIGZString *text)
{
    const bool set = cGZWin::SetCaption(text);
    return mTitleBar ? mTitleBar->SetCaption(text) : set;
}

// 0x9390bc
void cGZWinGen::SetCursor(cIGZCursor *cursor, bool apply)
{
    mDefaultCursor = cursor;
    if (mHoveredRegion == kRegionNone) cGZWin::SetCursor(cursor, apply);
}

// 0x938397
bool cGZWinGen::Draw()
{
    if (mGenFlags & kFlagNoPaint) return true;

    constexpr uint32_t kLight = 0xffffffff;
    constexpr uint32_t kDark = 0xff000000;
    const cGZRect *area = AsRect(mLocalArea);
    WindowMessage paint = GenMessage(kPaintMessage, mLocalArea);
    if (!AskWinProc(paint)) {
        if (mBackImage) {
            if (!(mGenFlags & kFlagNoFill)) {
                if (mBackImageType == kBackImageTiled) {
                    mDrawContext->DrawTextureClipped(mBackImage, AsRect(mBackImage->GetRect()), area, 0, 0);
                } else if (mBackImageType == kBackImageStretched) {
                    mDrawContext->DrawTextureStretched(mBackImage, AsRect(mBackImage->GetRect()), area);
                } else if (mBackImageType == kBackImageEdge) {
                    cGZRect corner = {};
                    corner.bottom = static_cast<int32_t>(static_cast<uint32_t>(mBackImage->GetHeight()) / 3);
                    corner.right = static_cast<int32_t>(static_cast<uint32_t>(mBackImage->GetWidth()) / 3);
                    GZWinDraw9SliceImage(mDrawContext, mBackImage, &corner, area, true);
                }
            }
            if (!(mGenFlags & kFlagNoOutline)) GZWinDrawBevelRect(mDrawContext, area, kLight, kDark);
        } else if (mGenFlags & kFlagNoOutline) {
            if (!(mGenFlags & kFlagNoFill)) {
                mDrawContext->SetColor(GetBackgroundColor());
                mDrawContext->FillRect(area);
            }
        } else if (mGenFlags & kFlagNoFill) {
            GZWinDrawBevelRect(mDrawContext, area, kLight, kDark);
        } else {
            GZWinDrawBevel(mDrawContext, mLocalArea, GetBackgroundColorRaw(), true);
        }
    }

    WindowMessage painted = GenMessage(kPaintedMessage, mLocalArea);
    NotifyWinProc(painted);
    painted.id = kPaintFinishedMessage;
    NotifyWinProc(painted);
    return true;
}

// 0x9380d2
bool cGZWinGen::OnKeyDown(uint32_t key, uint32_t modifiers)
{
    if ((mGenFlags & kFlagDefaultKeys) && (key == kKeyEscape || (key == kKeyF4 && (modifiers & kModifierAlt)))) {
        Close(kResultClose);
        return true;
    }
    if (IsFlagSet(kFlagModal)) return false;
    return SendWindowMessage(FocusFallback(), WindowMessage::kKeyDown, key, modifiers, 0);
}

// 0x938132
bool cGZWinGen::OnKeyUp(uint32_t key, uint32_t modifiers)
{
    if (IsFlagSet(kFlagModal)) return false;
    return SendWindowMessage(FocusFallback(), WindowMessage::kKeyUp, key, modifiers, 0);
}

// 0x938167
bool cGZWinGen::OnMouseDown(int32_t x, int32_t y, uint32_t)
{
    mDraggedRegion = RegionAt(x, y);
    if (mDraggedRegion != kRegionNone) {
        if (SetCapture()) {
            mDragOrigin[0] = x;
            mDragOrigin[1] = y;
        } else {
            mDraggedRegion = kRegionNone;
        }
    }
    return true;
}

// 0x938379
bool cGZWinGen::OnMouseUp(int32_t, int32_t, uint32_t)
{
    if (mDraggedRegion == kRegionNone) return false;
    mDraggedRegion = kRegionNone;
    ReleaseCapture();
    return true;
}

// 0x9381ad: moves or sizes the window by the part being dragged; with nothing dragged, shows the cursor for the part
// under the mouse.
bool cGZWinGen::OnMouseMove(int32_t x, int32_t y, uint32_t)
{
    if (mDraggedRegion == kRegionNone)
        ShowRegionCursor(RegionAt(x, y));
    else
        DragTo(x, y);
    return true;
}

void cGZWinGen::ShowRegionCursor(Region region)
{
    if (!(mGenFlags & kFlagSizeable) || !(mGenFlags & kFlagMoveable) || region == mHoveredRegion) return;
    cIGZCursorManager *cursors = static_cast<cIGZCursorManager *>(mWinMgr->GetCursorManager());
    if (!cursors) return;
    mHoveredRegion = region;

    uint32_t edgeCursor = 0;
    switch (region) {
    case kRegionLeft:
    case kRegionRight:
        edgeCursor = kCursorLeftRight;
        break;
    case kRegionTop:
    case kRegionBottom:
        edgeCursor = kCursorTopBottom;
        break;
    case kRegionTopLeft:
    case kRegionBottomRight:
        edgeCursor = kCursorTopLeftBottomRight;
        break;
    case kRegionTopRight:
    case kRegionBottomLeft:
        edgeCursor = kCursorTopRightBottomLeft;
        break;
    default:
        break;
    }

    cIGZCursor *cursor = nullptr;
    if (edgeCursor) {
        cursor = cursors->GetCursor(edgeCursor);
        if (!cursor) cursor = cursors->GetCursor(kCursorAnyEdge);
    } else {
        if (region == kRegionNone) cursor = mDefaultCursor.Get();
        if (!cursor) cursor = cursors->GetCursor(cRZCursorManager::kArrow);
    }
    if (cursor) cGZWin::SetCursor(cursor, true);
}

// The point is in window coordinates, so the drag's origin has to follow the right and bottom edges; the left and top
// edges take the coordinates with them.
void cGZWinGen::DragTo(int32_t x, int32_t y)
{
    const int32_t dx = x - mDragOrigin[0];
    const int32_t dy = y - mDragOrigin[1];
    cGZRect area = *AsRect(GetAreaPtr());
    switch (mDraggedRegion) {
    case kRegionMove:
        area.left += dx;
        area.top += dy;
        area.right += dx;
        area.bottom += dy;
        break;
    case kRegionLeft:
        area.left += dx;
        break;
    case kRegionRight:
        area.right += dx;
        mDragOrigin[0] += dx;
        break;
    case kRegionTop:
        area.top += dy;
        break;
    case kRegionBottom:
        area.bottom += dy;
        mDragOrigin[1] += dy;
        break;
    case kRegionTopLeft:
        area.left += dx;
        area.top += dy;
        break;
    case kRegionTopRight:
        area.top += dy;
        area.right += dx;
        mDragOrigin[0] += dx;
        break;
    case kRegionBottomLeft:
        area.left += dx;
        area.bottom += dy;
        mDragOrigin[1] += dy;
        break;
    case kRegionBottomRight:
        area.right += dx;
        mDragOrigin[0] += dx;
        area.bottom += dy;
        mDragOrigin[1] += dy;
        break;
    default:
        return;
    }
    cGZWin::SetAreaRect(&area.left);
    if (mDraggedRegion == kRegionMove)
        cGZWin::InvalidateParents();
    else
        Invalidate();
}

// 0x9380a0: the title bar's close and go-back buttons close the window.
bool cGZWinGen::OnCommand(uint32_t commandId, uint32_t buttonId)
{
    if (commandId != kCommandButtonClick) return false;
    if (buttonId != kResultClose && buttonId != kResultGoBack) return false;
    Close(buttonId);
    return true;
}

// 0x939288
bool cGZWinGen::InstallWinProc(cIGZWinProc *proc) { return SetWinProc(proc); }

// 0x939293
bool cGZWinGen::SetGenFlag(uint32_t mask, bool on)
{
    if (on)
        mGenFlags |= mask;
    else
        mGenFlags &= ~mask;

    const uint32_t button = TitleButtonOf(mask);
    if (mTitleBar && button) {
        mTitleBar->SetButtonFlags(button, on);
        return true;
    }
    if (mask == kFlagNoTitleBar) {
        if (on)
            DestroyTitleBar();
        else
            CreateTitleBar();
    } else if (mask == kFlagSideBar) {
        if (on)
            CreateSideBar();
        else
            DestroySideBar();
    } else {
        return true;
    }
    ComputeClientArea(GetWidth(), GetHeight(), &mClientArea);
    UpdateLayout();
    return true;
}

// 0x939392
bool cGZWinGen::SetWinProc(cIGZWinProc *proc)
{
    if (proc == mWinProc) return true;
    if (mWinProc) {
        WindowMessage detached = GenMessage(kDetachedMessage);
        NotifyWinProc(detached);
        if (mWinProc) mWinProc->Release();
    }
    mWinProc = proc;
    if (proc) {
        proc->AddRef();
        WindowMessage attached = GenMessage(kAttachedMessage);
        NotifyWinProc(attached);
        attached.id = kUpdateLayoutMessage;
        NotifyWinProc(attached);
    }
    return true;
}

// 0x938831
bool cGZWinGen::GetWinProcInterface(uint32_t iid, void **out)
{
    return mWinProc ? mWinProc->QueryInterface(iid, out) : false;
}

// 0x9387ca
bool cGZWinGen::GetClientArea(cGZRect *out)
{
    *out = mClientArea;
    return true;
}

// 0x93920a
bool cGZWinGen::SetClientArea(const cGZRect *area)
{
    mClientArea = *area;
    return true;
}

// 0x939017
bool cGZWinGen::ReplaceBackImage(cIGZLegacyImage *image)
{
    if (image != mBackImage) {
        if (image) image->AddRef();
        if (mBackImage) mBackImage->Release();
        mBackImage = image;
    }
    return true;
}

// 0x939045
bool cGZWinGen::SetBackImage(int32_t type, cIGZLegacyImage *image)
{
    if (image != mBackImage || type != mBackImageType) {
        if (image) image->AddRef();
        if (mBackImage) mBackImage->Release();
        mBackImage = image;
        mBackImageType = type;
    }
    return true;
}

// 0x9386a7: the caller owns a reference to the image it gets. There must be an image.
bool cGZWinGen::GetBackImage(cIGZLegacyImage **out)
{
    if (out) {
        *out = mBackImage;
        mBackImage->AddRef();
    }
    return true;
}

// 0x938690: unlike GetBackImage, without a reference.
bool cGZWinGen::GetBackImageInfo(int32_t *type, cIGZLegacyImage **image)
{
    *type = mBackImageType;
    *image = mBackImage;
    return true;
}

bool cGZWinGen::SetBackImageType(int32_t type)
{
    mBackImageType = type;
    return true;
}

// 0x9386c1
bool cGZWinGen::GetBackImageType(int32_t *out)
{
    *out = mBackImageType;
    return true;
}

// 0x93921e: replaces what is attached under `id`; null only removes it.
void cGZWinGen::SetAttachment(uint32_t id, cIGZUnknown *object)
{
    // Counted first: removing the old one may release the last other reference.
    const decltype(mAttachments)::value_type attachment(id, object);
    RemoveAttachment(id);
    if (object) mAttachments.insert(attachment);
}

bool cGZWinGen::SetGenUserData(uint32_t value)
{
    mGenUserData = value;
    return true;
}

// 0x939271: only key 0 exists.
bool cGZWinGen::SetKeyedUserData(uint32_t key, uint32_t value) { return key == 0 ? SetGenUserData(value) : false; }

// 0x9387de
bool cGZWinGen::GetAttachment(uint32_t id, uint32_t iid, void **out)
{
    const auto found = mAttachments.find(id);
    return found != mAttachments.end() ? found->second->QueryInterface(iid, out) : false;
}

// 0x938809
bool cGZWinGen::GetKeyedUserData(uint32_t key, uint32_t *out)
{
    if (key != 0) return false;
    *out = GetGenUserData();
    return true;
}

// 0x938da9
void cGZWinGen::RemoveAttachment(uint32_t id)
{
    const auto found = mAttachments.find(id);
    if (found != mAttachments.end()) mAttachments.erase(found);
}

// 0x9390ea: the border has one width and one height, so the right and bottom are not used.
bool cGZWinGen::SetGutterRect(int32_t left, int32_t top, int32_t, int32_t) { return SetGutters(left, top); }

// 0x9390fa
bool cGZWinGen::SetGutters(int32_t x, int32_t y)
{
    mGutterX = static_cast<uint8_t>(x);
    mGutterY = static_cast<uint8_t>(y);
    return true;
}

// 0x938709
bool cGZWinGen::GetGutterRect(int32_t *left, int32_t *top, int32_t *right, int32_t *bottom)
{
    *left = mGutterX;
    *top = mGutterY;
    *right = mGutterX;
    *bottom = mGutterY;
    return true;
}

// 0x9386f0
bool cGZWinGen::GetGutters(int32_t *x, int32_t *y)
{
    *x = mGutterX;
    *y = mGutterY;
    return true;
}

// 0x937d50: a flat rectangle as a child window, in the control manager's bar colours.
bool cGZWinGen::AddBar(uint32_t id, uint8_t fitMode, uint8_t style, const cGZRect *area)
{
    if (HasChildWithID(id)) return false;
    cIGZWinFlatRect *bar = nullptr;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(cIGZWinFlatRect::kClassID, cIGZWinFlatRect::kIID, &bar)))
        return true;
    ifaces::cIGZWin *window = As<ifaces::cIGZWin>(bar->GetWindow());
    window->SetID(id);
    window->SetArea(area->left, area->top, area->right, area->bottom);

    ServiceQueryHolder service;
    service.QueryWithIdsC();
    const BarColors colors(static_cast<cIGZWinCtrlMgr *>(service.mObject));
    window->SetFlag(kFlagRaisable, false);
    window->SetNativeBackgroundColor(colors.background);
    bar->SetNativeBorderColor(colors.border & 0xffff);
    bar->SetFitMode(fitMode);
    bar->SetStyle(style);

    const bool inserted = InsertChild(window);
    if (!inserted) GetWinMgr()->DestroyWindow(window);
    bar->Release();
    service.ReleaseObject();
    return inserted;
}

// 0x937ea5: a horizontal bar across the window at `y`, from the side bar (if any) to the right border.
bool cGZWinGen::AddDivider(uint32_t id, int32_t y)
{
    cGZRect area;
    area.left = (mGenFlags & kFlagSideBar) ? mGutterX + kSideBarWidth - 1 : mGutterX - 1;
    area.top = y;
    area.right = GetWidth() - mGutterX;
    area.bottom = y + kDividerHeight;
    return AddBar(id, cIGZWinFlatRect::kFitRight, kDividerStyle, &area);
}

// 0x938d7e
bool cGZWinGen::DestroyChildWithID(uint32_t id)
{
    ifaces::cIGZWin *child = GetChildWindowFromID(id);
    if (!child) return false;
    DestroyWindow(child);
    return true;
}

// 0x9397d0
cGZWinGen::Region cGZWinGen::RegionAt(int32_t x, int32_t y)
{
    const cGZPoint point{x, y};
    if (mClientArea.Contains(point)) return kRegionNone;

    Region region = kRegionNone;
    if (mGenFlags & kFlagSizeable) {
        const bool atTop = y < mGutterY;
        if (x < mGutterX) {
            const bool atBottom = y > GetHeight() - mGutterY;
            region = atTop ? kRegionTopLeft : atBottom ? kRegionBottomLeft : kRegionLeft;
        } else {
            const bool atRight = x > GetWidth() - mGutterX;
            const bool atBottom = y > GetHeight() - mGutterY;
            if (atRight)
                region = atTop ? kRegionTopRight : atBottom ? kRegionBottomRight : kRegionRight;
            else
                region = atTop ? kRegionTop : atBottom ? kRegionBottom : kRegionNone;
        }
    }
    // A moveable window is dragged by its title bar, or without one by the whole border, even if that is sizeable.
    if ((mGenFlags & kFlagMoveable) && (!mTitleBar || AsRect(mTitleBar->GetAreaPtr())->Contains(point)))
        return kRegionMove;
    return region;
}

// 0x9398c1: the client area of a window of this size: inside the border, below the title bar, right of the side bar.
bool cGZWinGen::ComputeClientArea(int32_t width, int32_t height, cGZRect *out)
{
    out->left = mGutterX;
    if (mGenFlags & kFlagSideBar) out->left += kSideBarWidth + mGutterX;
    out->top = mGutterY;
    if (mTitleBar) out->top += mTitleBar->GetBottom();
    out->right = std::max(out->left, width - mGutterX);
    out->bottom = std::max(out->top, height - mGutterY);
    return true;
}

// 0x93994b: the window area around a client area: the reverse of ComputeClientArea.
bool cGZWinGen::AreaAroundClient(const cGZRect *client, cGZRect *out)
{
    out->left = client->left - mGutterX;
    if (mGenFlags & kFlagSideBar) out->left -= kSideBarWidth + mGutterX;
    out->top = client->top - mGutterY;
    if (mTitleBar) out->top -= mTitleBar->GetHeight() + mGutterY;
    out->right = client->right + mGutterX;
    out->bottom = client->bottom + mGutterY;
    return true;
}

// 0x939a9e
bool cGZWinGen::CreateSideBar()
{
    if (HasChildWithID(kSideBarId)) return true;
    cGZRect area;
    area.left = mGutterX;
    area.top = mTitleBar ? mTitleBar->GetBottom() - 1 : mGutterY;
    area.right = mGutterX + kSideBarWidth;
    area.bottom = GetHeight() - mGutterY;
    if (!AddBar(kSideBarId, cIGZWinFlatRect::kFitBottom, kSideBarStyle, &area)) return false;

    // Moves the side bar, then the title bar, to the end of the children; only raisable windows can be moved.
    if (ifaces::cIGZWin *sideBar = GetChildWindowFromID(kSideBarId)) {
        sideBar->SetFlag(kFlagRaisable, true);
        MoveChildToEnd(sideBar);
        sideBar->SetFlag(kFlagRaisable, false);
        if (mTitleBar) {
            mTitleBar->SetFlag(kFlagRaisable, true);
            MoveChildToEnd(mTitleBar->Self());
            mTitleBar->SetFlag(kFlagRaisable, false);
        }
    }
    return true;
}

// 0x939b93
bool cGZWinGen::CreateTitleBar()
{
    if (mTitleBar) return true;

    ServiceQueryHolder service;
    service.QueryWithIdsC();
    const BarColors colors(static_cast<cIGZWinCtrlMgr *>(service.mObject));

    mTitleBar = new cGZWinGenTitleBar();
    mTitleBar->AddRef();
    mTitleBar->SetID(kTitleBarId);
    mTitleBar->MoveTo(mGutterX, mGutterY);
    mTitleBar->SetFlag(kFlagRaisable, false);
    // Sets each button flag to what it already is, now that there is a title bar to pass it to.
    for (const uint32_t flag : {kFlagCloseVisible, kFlagMinMaxVisible, kFlagGoBackVisible, kFlagCloseDisabled,
                                kFlagMinMaxDisabled, kFlagGoBackDisabled})
        SetGenFlag(flag, IsGenFlagSet(flag));

    cIGZWinFlatRect *titleRect = mTitleBar;
    titleRect->SetStyle(kTitleBarStyle);
    titleRect->SetFitMode(cIGZWinFlatRect::kFitLeftRight);
    mTitleBar->SetNativeBackgroundColor(colors.background);
    titleRect->SetNativeBorderColor(colors.border & 0xffff);
    if (!InsertChild(mTitleBar->Self())) {
        mTitleBar->Release();
        mTitleBar = nullptr;
        service.ReleaseObject();
        return false;
    }
    SetCaption(GetCaption());

    cGZRect inside;
    inside.left = mGutterX;
    inside.top = mGutterY;
    inside.bottom = GetHeight() - mGutterY;
    inside.right = GetWidth() - mGutterX;
    titleRect->FitToArea(&inside);

    // The title bar's own smallest size (0x93875a), and the border around it.
    mTitleBar->GetMinSize(&mMinWidth, &mMinHeight);
    mMinWidth += 2 * mGutterX;
    mMinHeight += 2 * mGutterY;
    if (GetWidth() < mMinWidth || GetHeight() < mMinHeight) SetSize(mMinWidth, mMinHeight);

    if (ifaces::cIGZWin *sideBar = GetChildWindowFromID(kSideBarId)) {
        sideBar->SetFlag(kFlagRaisable, true);
        BringChildToFront(sideBar);
        sideBar->SetFlag(kFlagRaisable, false);
        sideBar->SetArea(mGutterX, mTitleBar->GetBottom() - 1, mGutterX + kSideBarWidth, GetHeight() - mGutterY);
    }
    service.ReleaseObject();
    return true;
}

// 0x939ec3
bool cGZWinGen::DestroySideBar()
{
    if (ifaces::cIGZWin *sideBar = GetChildWindowFromID(kSideBarId)) DestroyWindow(sideBar);
    return true;
}

// 0x939ee3
bool cGZWinGen::DestroyTitleBar()
{
    if (!mTitleBar) return true;
    RemoveChild(mTitleBar->Self());
    mTitleBar->Release();
    mTitleBar = nullptr;
    mMinWidth = 2 * mGutterX;
    mMinHeight = 2 * mGutterY;
    if (ifaces::cIGZWin *sideBar = GetChildWindowFromID(kSideBarId))
        sideBar->SetArea(mGutterX, mGutterY, mGutterX + kSideBarWidth, GetHeight() - mGutterY);
    return true;
}

// 0x939fd8: a modal window ends its loop with `result`; any other asks its parent to destroy it.
bool cGZWinGen::Close(uint32_t result)
{
    const uint32_t window = std::bit_cast<uint32_t>(GetWindow());
    if (IsFlagSet(kFlagModal))
        mWinMgr->SendInputEvent(kInputEventEndModal, window, result);
    else
        PostWindowMessage(mParent, WindowMessage::kDestroy, window, 0, 0);
    return true;
}

// 0x93a030: the window procedure may ask for another client area, and the window is then sized around it.
bool cGZWinGen::UpdateLayout()
{
    if (!mWinProc) return false;
    cGZRect client = mClientArea;
    cGZRect area;
    if (AskClientArea(&client, &area) && (WidthOf(area) != GetWidth() || HeightOf(area) != GetHeight())) {
        SetSize(WidthOf(area), HeightOf(area)); // SetArea sends kLayoutMessage
        return true;
    }
    WindowMessage layout = GenMessage(kLayoutMessage, &mClientArea, GetAreaPtr());
    NotifyWinProc(layout);
    return true;
}

// 0x93a1b2: fits the flat rectangles among the children (the title bar, side bar and dividers) to the window's size.
bool cGZWinGen::UpdateDividers()
{
    uint32_t gutters = (static_cast<uint32_t>(mGutterX) << 16) | mGutterY;
    return VisitChildren(cIGZWinFlatRect::kIID, &FitFlatRect, &gutters);
}
