#include "ui/cTSToolTipManager.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZClipboardManagerClipboard.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZCOM.h"
#include "gz/cGZMessageServer.h"
#include "ifaces/cIGZVariant.h"
#include "ifaces/cIGZWin.h"
#include "misc/SmallVirtuals.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersB.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "rz/cRZVariant.h"
#include "ui/GZWinHelpers.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSUIPaintingService.h"

#include <algorithm>
#include <cstdio>

#pragma comment(linker, "/alternatename:_ts2_cTSToolTipManager_vftable=??_7cTSToolTipManager@@6B@")

extern "C" const OwnedVTable ts2_cTSToolTipManager_vftable;

namespace {

// Context passed to ShiftSiblingCallback (0x741b1e) by FitTextAndShiftSiblings (0x741a0c).
struct ShiftSiblingContext {
    int32_t deltaY;
    cGZRect origRect;
};

// 0x78a4cb: if str is non-empty, splits at '|' into out and returns true.
bool SplitPipeToken(cRZString &str, cRZString &out)
{
    if (str.IsEmpty()) return false;
    str.SplitAt('|', out);
    return true;
}

cIGZWinMgr *WinMgr() { return static_cast<cIGZWinMgr *>(GetCachedServiceObjectD()); }
cIGZWinCtrlMgr *WinCtrlMgr() { return static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB()); }

// Helper to load an optional bitmap image into a cIGZWinBitmap child window in custom script tooltips.
void ApplyCustomTooltipIcon(cIGZScriptableControlSet *scriptSet, uint32_t childId, uint32_t imageId)
{
    cIGZUnknown *const child = scriptSet->FindWindowById(childId);
    if (!child) return;
    cRZAutoRefCount<cIGZWinBitmap> bmp;
    if (child->QueryInterface(cIGZWinBitmap::kIID, bmp.AsPPVoid()) && imageId != 0) {
        cRZAutoRefCount<cIGZBuffer> img;
        if (ui_image::LoadUIImageResource(imageId, cIGZBuffer::kIid, img.AsPPVoid(), cTSToolTipManager::kImageGroupId)) {
            bmp->SetImage(reinterpret_cast<cIGZLegacyImage *>(img.Get()));
        }
    }
}

// Adapter deriving from cIGZWin::WindowFilter around cTSAnchorFilter (no virtual-dispatch type pun).
class AnchorTargetFilter : public cIGZWin::WindowFilter {
public:
    explicit AnchorTargetFilter(int32_t targetId) : mFilter(targetId) {}
    bool Matches(ifaces::cIGZWin *window) override { return mFilter.IsIncluded(window); }

private:
    cTSAnchorFilter mFilter;
};

// Local copy of 0x741b8f (owned/hooked by lane 261219bc cTSWinProcPopup::SnapWindowToAnchor; coordinator will wire to it
// after merge). Aligns win so its anchorId child matches the target ID encoded in anchorId's caption.
bool AnchorWindowToControl(cIGZWin *win, cIGZWin *searchRoot, uint32_t anchorId)
{
    if (!searchRoot) searchRoot = static_cast<cIGZWin *>(WinMgr()->GetMainWindow());
    ifaces::cIGZWin *const anchor = win->GetChildWindowFromIDRecursive(anchorId);
    if (!searchRoot || !anchor) return false;

    const cRZString caption(*static_cast<const cIGZString *>(anchor->GetCaption()));
    char alignH = 'c';
    char alignV = 'm';
    // DEVIATION(init): 0x741b8f leaves targetId uninitialised when caption matches ":%c%c" or fails sscanf.
    uint32_t targetId = 0;
    if (sscanf_s(caption.ToChar(), "%08x:%c%c", &targetId, &alignH, 1u, &alignV, 1u) != 3) {
        if (sscanf_s(caption.ToChar(), ":%c%c", &alignH, 1u, &alignV, 1u) != 2) {
            sscanf_s(caption.ToChar(), "%08x", &targetId);
        }
    }
    if (targetId == 0) return false;

    AnchorTargetFilter filter(static_cast<int32_t>(targetId));
    ifaces::cIGZWin *target = searchRoot->FindInTree(&filter);
    if (!target) {
        target = searchRoot->GetChildWindowFromIDRecursive(targetId);
        if (!target) return false;
    }

    int32_t targetX = 0;
    int32_t targetY = 0;
    int32_t anchorX = 0;
    int32_t anchorY = 0;
    target->AddOffset(&targetX, &targetY);
    anchor->AddOffset(&anchorX, &anchorY);
    win->MoveBy(targetX - anchorX, targetY - anchorY);
    return true;
}

} // namespace

// 0x741b1e: VisitChildren callback shifting siblings positioned below the expanded text control.
bool __cdecl ShiftSiblingCallback(cIGZWin *, uint32_t, void *childPtr, void *context)
{
    auto *const ctx = static_cast<ShiftSiblingContext *>(context);
    auto *const child = static_cast<ifaces::cIGZWin *>(childPtr);
    if (child->GetTop() <= ctx->origRect.bottom) return true;
    if ((child->GetRight() <= ctx->origRect.left || child->GetLeft() >= ctx->origRect.right) &&
        child->GetID() != cTSToolTipManager::kCustomAnchorId) {
        return true;
    }
    const int32_t top = child->GetTop();
    const int32_t left = child->GetLeft();
    child->MoveTo(left, top + ctx->deltaY);
    return true;
}

// 0x741a0c: sizes textWin to fit its text; if it grew, expands container's bottom edge and shifts siblings below it.
void __cdecl FitTextAndShiftSiblings(cIGZWin *container, cIGZWin *textWin)
{
    cRZAutoRefCount<cIGZWinText> text;
    if (!textWin->QueryInterface(cIGZWinText::kIID, text.AsPPVoid())) return;

    cGZRect origRect{};
    text->GetWindow()->GetArea(&origRect.left);
    text->SizeToText(false, false);

    cGZRect newRect{};
    text->GetWindow()->GetArea(&newRect.left);
    if (newRect.bottom - newRect.top < origRect.bottom - origRect.top) {
        text->GetWindow()->SetAreaRect(&origRect.left);
        return;
    }

    ShiftSiblingContext ctx{newRect.bottom - origRect.bottom, origRect};
    const int32_t bottom = container->GetBottom();
    const int32_t right = container->GetRight();
    const int32_t top = container->GetTop();
    const int32_t left = container->GetLeft();
    container->SetArea(left, top, right, bottom + ctx.deltaY);
    container->VisitChildren(cIGZWin::kIid, &ShiftSiblingCallback, &ctx);
}

// 0xb6e230: sets uint32 property propId on win, creating a new cRZVariant when the property does not yet exist.
bool __cdecl SetWindowUint32Property(cIGZWin *win, uint32_t propId, uint32_t value)
{
    if (!win) return false;
    cRZAutoRefCount<ifaces::cIGZVariant> variant;
    if (!win->GetProperty(propId, variant.AsOut())) {
        variant = As<ifaces::cIGZVariant>(new cRZVariant(value));
    } else {
        variant->SetValUint32(value);
    }
    return win->SetProperty(propId, variant.Get());
}

const void *cTSToolTipManager::OwnVTable() { return &ts2_cTSToolTipManager_vftable; }

// 0x7cce38
cTSToolTipManager::cTSToolTipManager() = default;

// 0x7cce9f
cTSToolTipManager::~cTSToolTipManager() noexcept { Shutdown(); }

// Folded 0x7ce06f (shared with cGZWinToolTipMgr; never hooked).
bool cTSToolTipManager::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cIGZWinToolTipMgr::kIID || riid == 1u) {
        *ppv = this;
        AddRef();
        return true;
    }
    return false;
}

// Folded 0x148fb0.
uint32_t cTSToolTipManager::AddRef() { return ++mRefCount; }

// 0x7ce093
uint32_t cTSToolTipManager::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

// 0x7ce1c2: show timer callback.
void __cdecl cTSToolTipManager::OnShowTimer(void *)
{
    cGZMessage msg{kMsgShowTimer, 0, 0, 0};
    GetMessageServer()->MessagePost(&msg, false);
}

// 0x7ce1da: hide timer callback.
void __cdecl cTSToolTipManager::OnHideTimer(void *)
{
    cGZMessage msg{kMsgHideAll, 0, 0, 0};
    GetMessageServer()->MessagePost(&msg, false);
}

// 0x7cdb4e
bool cTSToolTipManager::Init(cIGZFont *, int8_t, int8_t)
{
    if (mInitialized) return true;

    cIGZWinMgr *const winMgr = WinMgr();
    if (!winMgr) return true;

    if (cIGZMessageServer *const msgServer = GetMessageServer()) {
        msgServer->AddNotification(this, kMsgShowTimer);
        msgServer->AddNotification(this, kMsgShow);
        msgServer->AddNotification(this, kMsgUpdate);
        msgServer->AddNotification(this, kMsgHide);
        msgServer->AddNotification(this, kMsgHideAll);
        msgServer->AddNotification(this, kMsgSetTextColor);
        msgServer->AddNotification(this, kMsgSetBgColor);
    }

    GZCOM()->GetClassObject(cTSWinCalloutBox::kClassId, cITSWinCalloutBox::kIid, mCalloutBox.AsPPVoid());
    mCalloutBox->SetTextFontId(kBodyFontId);
    mCalloutBox->SetTitleFontId(kTitleFontId);
    mCalloutBox->AsIGZWin()->Hide();
    if (ui_image::LoadUIImageResource(kCalloutBgInstanceId, cIGZBuffer::kIid, mCalloutBgImage.AsPPVoid(),
                                      kImageGroupId)) {
        mCalloutBox->SetBackgroundImage(mCalloutBgImage.Get(), 8, 6);
    }
    static_cast<cIGZWin *>(winMgr->GetMainWindow())->InsertChild(As<ifaces::cIGZWin>(mCalloutBox->AsIGZWin()));
    SetWindowUint32Property(mCalloutBox->AsIGZWin(), kCalloutPropId, 1);

    mShowTimer.SetPeriod(kInitShowDelayMs);
    mShowTimer.SetUnidentified10(kInitShowDelayMs);
    mShowTimer.SetCallback(&OnShowTimer, nullptr);

    mHideTimer.SetPeriod(kHideDelayMs);
    mHideTimer.SetUnidentified10(kHideDelayMs);
    mHideTimer.SetCallback(&OnHideTimer, nullptr);

    GZCOM()->GetClassObject(cIGZWinGen::kClassID, cIGZWinGen::kIID, mPanelWin.AsPPVoid());
    mPanelWin->GetWindow()->Hide();
    mPanelWin->GetWindow()->SetFlag(0x8000u, false);
    mPanelWin->GetWindow()->SetFlag(0x80000u, true);
    mPanelWin->GetWindow()->SetFlag(0x10000u, false);
    mPanelWin->GetWindow()->SetFlag(0x4u, true);
    mPanelWin->SetGenFlag(cIGZWinGen::kFlagCloseVisible, false);
    mPanelWin->SetGenFlag(cIGZWinGen::kFlagGoBackVisible, false);
    mPanelWin->SetGenFlag(cIGZWinGen::kFlagMinMaxVisible, false);
    mPanelWin->SetGenFlag(cIGZWinGen::kFlagNoTitleBar, true);
    mPanelWin->SetGenFlag(cIGZWinGen::kFlagDefaultKeys, false);
    mPanelWin->SetGenFlag(cIGZWinGen::kFlagNoOutline, true);

    cRZAutoRefCount<cIGZBuffer> panelBg;
    if (ui_image::LoadUIImageResource(kPanelBgInstanceId, cIGZBuffer::kIid, panelBg.AsPPVoid(), kImageGroupId)) {
        mPanelWin->SetBackImage(cIGZWinGen::kBackImageEdge, reinterpret_cast<cIGZLegacyImage *>(panelBg.Get()));
    }
    static_cast<cIGZWin *>(winMgr->GetMainWindow())->InsertChild(As<ifaces::cIGZWin>(mPanelWin->GetWindow()));

    cIGZWinCtrlMgr *const ctrlMgr = WinCtrlMgr();
    {
        cRZString empty;
        *static_cast<cIGZWinText **>(mTitleWin.AsOut()) =
            static_cast<cIGZWinText *>(ctrlMgr->CreateText(kControlIdDefault, &empty));
    }
    mTitleWin->SetFontID(kTitleFontId);
    mTitleWin->SetAlignment(0);
    mTitleWin->SetColorRGB(0, kPanelTextColor);
    mTitleWin->SetStyle(cIGZWinText::kStyleWrap, true);
    mTitleWin->GetWindow()->SetFlag(0x4u, true);
    mPanelWin->GetWindow()->InsertChild(As<ifaces::cIGZWin>(mTitleWin->GetWindow()));

    {
        cRZString empty;
        *static_cast<cIGZWinText **>(mBodyWin.AsOut()) =
            static_cast<cIGZWinText *>(ctrlMgr->CreateText(kControlIdDefault, &empty));
    }
    mBodyWin->SetAlignment(0);
    mBodyWin->SetFontID(kBodyFontId);
    mBodyWin->SetColorRGB(0, kPanelTextColor);
    mBodyWin->SetStyle(cIGZWinText::kStyleWrap, true);
    mBodyWin->GetWindow()->SetFlag(0x4u, true);
    mPanelWin->GetWindow()->InsertChild(As<ifaces::cIGZWin>(mBodyWin->GetWindow()));

    *static_cast<cIGZWinBitmap **>(mLeftIconWin.AsOut()) =
        static_cast<cIGZWinBitmap *>(ctrlMgr->CreateBitmap(kControlIdLeftIcon, nullptr, false));
    static_cast<cIGZWin *>(mLeftIconWin->GetWindow())->SetFlag(0x4u, true);
    mPanelWin->GetWindow()->InsertChild(As<ifaces::cIGZWin>(mLeftIconWin->GetWindow()));

    *static_cast<cIGZWinBitmap **>(mRightIconWin.AsOut()) =
        static_cast<cIGZWinBitmap *>(ctrlMgr->CreateBitmap(kControlIdDefault, nullptr, false));
    static_cast<cIGZWin *>(mRightIconWin->GetWindow())->SetFlag(0x4u, true);
    mPanelWin->GetWindow()->InsertChild(As<ifaces::cIGZWin>(mRightIconWin->GetWindow()));

    mInitialized = true;
    return true;
}

// 0x7ce0ba
bool cTSToolTipManager::Shutdown()
{
    if (!mInitialized) return true;

    mShowTimer.Stop();
    mHideTimer.Stop();

    if (cIGZMessageServer *const msgServer = GetMessageServer()) {
        msgServer->RemoveNotification(this, kMsgShowTimer);
        msgServer->RemoveNotification(this, kMsgShow);
        msgServer->RemoveNotification(this, kMsgHide);
        msgServer->RemoveNotification(this, kMsgHideAll);
        msgServer->RemoveNotification(this, kMsgUpdate);
        msgServer->RemoveNotification(this, kMsgSetTextColor);
        msgServer->RemoveNotification(this, kMsgSetBgColor);
    }

    if (cIGZWinMgr *const winMgr = WinMgr()) {
        cIGZWin *const mainWin = static_cast<cIGZWin *>(winMgr->GetMainWindow());
        if (mCalloutBox) {
            mainWin->DestroyWindow(As<ifaces::cIGZWin>(mCalloutBox->AsIGZWin()));
        }
        if (mPanelWin) {
            mainWin->DestroyWindow(As<ifaces::cIGZWin>(mPanelWin->GetWindow()));
        }
        mCalloutBox = nullptr;
        mPanelWin = nullptr;
    }

    mCalloutBgImage = nullptr;
    mInitialized = false;
    return true;
}

// 0x7ccf7c
bool cTSToolTipManager::DoMessage(cGZMessage *message)
{
    if (message->mId == kMsgShow || message->mId == kMsgUpdate) {
        auto *const req = static_cast<GZWinTooltipRequest *>(message->mData1Ptr);
        if (!req->text) return true;

        cRZString remaining(*req->text);
        cRZString title;
        cRZString body;
        cRZString extra;
        cRZString imageToken;
        cRZString modeToken;

        uint32_t leftImageId = 0;
        uint32_t rightImageId = 0;
        uint32_t customScriptId = 0;

        const auto pipeCount = std::count(remaining.mString.begin(), remaining.mString.end(), '|');
        SplitPipeToken(remaining, title);
        SplitPipeToken(remaining, body);
        if (pipeCount == 5) {
            SplitPipeToken(remaining, extra);
        }
        if (SplitPipeToken(remaining, imageToken)) {
            sscanf_s(imageToken.ToChar(), "%x", &leftImageId);
        }
        if (SplitPipeToken(remaining, imageToken)) {
            sscanf_s(imageToken.ToChar(), "%x", &rightImageId);
        }

        mMode = kModeCallout;
        if (SplitPipeToken(remaining, modeToken)) {
            if (modeToken.IsEqual("L", static_cast<uint32_t>(-1), true)) {
                mMode = kModePanel;
            } else if (sscanf_s(modeToken.ToChar(), "%x", &customScriptId) == 1) {
                mMode = kModeCustomScript;
            }
        }

        if (mMode == kModeCustomScript) {
            cIGZUnknown *const mainWin = WinMgr()->GetMainWindow();
            LoadUIScript(customScriptId, mainWin, nullptr, mCustomScriptSet.AsOut(), true);
            if (mCustomScriptSet) {
                auto *const root = static_cast<cIGZWin *>(mCustomScriptSet->GetWindowAt(0));
                if (root) {
                    root->SetFlag(0x20u, true);
                    root->Hide();
                }
                if (auto *const titleChild = static_cast<cIGZWin *>(mCustomScriptSet->FindWindowById(0xa1u))) {
                    titleChild->SetCaption(&title);
                    FitTextAndShiftSiblings(root, titleChild);
                }
                if (auto *const bodyChild = static_cast<cIGZWin *>(mCustomScriptSet->FindWindowById(0xa2u))) {
                    bodyChild->SetCaption(&body);
                    FitTextAndShiftSiblings(root, bodyChild);
                    if (!extra.IsEmpty()) {
                        if (auto *const extraChild = static_cast<cIGZWin *>(mCustomScriptSet->FindWindowById(0xa3u))) {
                            extraChild->SetCaption(&extra);
                            FitTextAndShiftSiblings(root, extraChild);
                            cGZRect bodyRect{};
                            cGZRect extraRect{};
                            bodyChild->GetArea(&bodyRect.left);
                            extraChild->GetArea(&extraRect.left);
                            extraRect.top = bodyRect.bottom;
                            extraRect.bottom = extraRect.top + extraChild->GetHeight();
                            extraChild->SetAreaRect(&extraRect.left);
                            extraChild->SetVisible(1);
                        }
                    }
                }
                ApplyCustomTooltipIcon(mCustomScriptSet.Get(), 0xb4u, leftImageId);
                ApplyCustomTooltipIcon(mCustomScriptSet.Get(), 0xb5u, rightImageId);
            }
        } else if (mMode == kModePanel) {
            cRZAutoRefCount<cIGZBuffer> leftImg;
            cRZAutoRefCount<cIGZBuffer> rightImg;
            cGZRect titleRect{0, 0, 0, 0};
            cGZRect bodyRect{0, 0, 0, 0};
            int32_t leftOffset = 16;
            int32_t rightPad = 16;
            uint32_t contentHeight = 0;

            if (mTitleWin) {
                auto *const font = static_cast<cIGZFont *>(WinCtrlMgr()->GetFont(kTitleFontId));
                mTitleWin->SetFont(font);
                mTitleWin->SetCaption(&title);
                if (font) {
                    font->FitRect(title.ToChar(), title.Strlen(), &titleRect, 0, 320, 480);
                    titleRect.right += 2;
                }
            }
            if (mBodyWin) {
                auto *const font = static_cast<cIGZFont *>(WinCtrlMgr()->GetFont(kBodyFontId));
                mBodyWin->SetFont(font);
                mBodyWin->SetCaption(&body);
                if (font) {
                    font->FitRect(body.ToChar(), body.Strlen(), &bodyRect, 0, 320, 480);
                    bodyRect.right += 2;
                }
            }
            if (leftImageId != 0 &&
                ui_image::LoadUIImageResource(leftImageId, cIGZBuffer::kIid, leftImg.AsPPVoid(), kImageGroupId)) {
                leftOffset = static_cast<int32_t>(leftImg->GetWidth()) + 22;
            }
            if (rightImageId != 0 &&
                ui_image::LoadUIImageResource(rightImageId, cIGZBuffer::kIid, rightImg.AsPPVoid(), kImageGroupId)) {
                rightPad = static_cast<int32_t>(rightImg->GetWidth()) + 22;
            }

            const int32_t titleWidth = titleRect.right - titleRect.left;
            const int32_t bodyWidth = bodyRect.right - bodyRect.left;
            const int32_t textWidth = titleWidth < bodyWidth ? bodyWidth : titleWidth;
            const int32_t textRight = textWidth + leftOffset;

            if (title.Strlen() == 0) {
                mTitleWin->GetWindow()->Hide();
            } else {
                const int32_t titleHeight = titleRect.bottom - titleRect.top;
                mTitleWin->GetWindow()->SetArea(leftOffset, 16, textRight, titleHeight + 16);
                mTitleWin->GetWindow()->SetVisible(true);
                contentHeight = static_cast<uint32_t>(
                    bodyRect.bottom <= bodyRect.top ? titleHeight : titleHeight + 6);
            }

            if (body.Strlen() == 0) {
                mBodyWin->GetWindow()->Hide();
            } else {
                const int32_t bodyHeight = bodyRect.bottom - bodyRect.top;
                const int32_t bodyTop = static_cast<int32_t>(contentHeight) + 16;
                mBodyWin->GetWindow()->SetArea(leftOffset, bodyTop, textRight, bodyTop + bodyHeight);
                contentHeight += static_cast<uint32_t>(bodyHeight);
                mBodyWin->GetWindow()->SetVisible(true);
            }

            if (leftImg && contentHeight < leftImg->GetHeight()) {
                contentHeight = leftImg->GetHeight();
            }
            if (rightImg && contentHeight < rightImg->GetHeight()) {
                contentHeight = rightImg->GetHeight();
            }

            if (!leftImg) {
                static_cast<cIGZWin *>(mLeftIconWin->GetWindow())->Hide();
            } else {
                const int32_t iconY = static_cast<int32_t>((contentHeight - leftImg->GetHeight()) >> 1) + 16;
                auto *const iconWin = static_cast<cIGZWin *>(mLeftIconWin->GetWindow());
                const int32_t h = static_cast<int32_t>(leftImg->GetHeight());
                const int32_t w = static_cast<int32_t>(leftImg->GetWidth());
                iconWin->SetArea(16, iconY, 16 + w, iconY + h);
                static_cast<cIGZWin *>(mLeftIconWin->GetWindow())->SetVisible(true);
                mLeftIconWin->SetImage(reinterpret_cast<cIGZLegacyImage *>(leftImg.Get()));
            }

            if (!rightImg) {
                static_cast<cIGZWin *>(mRightIconWin->GetWindow())->Hide();
            } else {
                const int32_t iconY = static_cast<int32_t>((contentHeight - rightImg->GetHeight()) >> 1) + 16;
                auto *const iconWin = static_cast<cIGZWin *>(mRightIconWin->GetWindow());
                const int32_t h = static_cast<int32_t>(rightImg->GetHeight());
                const int32_t w = static_cast<int32_t>(rightImg->GetWidth());
                const int32_t iconX = textRight + 6;
                iconWin->SetArea(iconX, iconY, iconX + w, iconY + h);
                static_cast<cIGZWin *>(mRightIconWin->GetWindow())->SetVisible(true);
                mRightIconWin->SetImage(reinterpret_cast<cIGZLegacyImage *>(rightImg.Get()));
            }

            mPanelWin->GetWindow()->SetArea(0, 0, textWidth + rightPad + leftOffset,
                                            static_cast<int32_t>(contentHeight) + 32);
        } else {
            cRZAutoRefCount<cIGZBuffer> iconImg;
            if (leftImageId != 0) {
                ui_image::LoadUIImageResource(leftImageId, cIGZBuffer::kIid, iconImg.AsPPVoid(), kImageGroupId);
            }
            mCalloutBox->SetTextFontId(kBodyFontId);
            mCalloutBox->SetTitleFontId(kTitleFontId);
            mCalloutBox->SetTitle(&title);
            mCalloutBox->SetText(&body);
            mCalloutBox->SetIconImage(iconImg.Get());

            cGZRect bounds{};
            static_cast<cIGZWin *>(WinMgr()->GetMainWindow())->GetArea(&bounds.left);
            bounds.left += 16;
            bounds.top += 16;
            bounds.right -= 16;
            bounds.bottom -= 16;
            mCalloutBox->SetBoundsRect(&bounds);

            const cGZRect anchorOffset{-8, -8, 8, 8};
            mCalloutBox->SetAnchorOffsetRect(&anchorOffset);

            const cGZPoint anchor{(req->area[0] + req->area[2]) / 2, (req->area[1] + req->area[3]) / 2};
            mCalloutBox->SetAnchorPoint(&anchor);
        }

        mShowTimer.Stop();
        mHideTimer.Stop();
        req->id = 1;
        mShowTimer.SetPeriod(kShowDelayMs);
        mShowTimer.StartOnce(0, nullptr);
        if (mMode == kModeCallout && (req->flags & 2u) == 0) {
            mHideTimer.StartOnce(0, nullptr);
        }
        mPendingShow = true;
        return true;
    }

    if (message->mId == kMsgHide || message->mId == kMsgHideAll) {
        mShowTimer.Stop();
        mHideTimer.Stop();
        if (mCalloutBox->AsIGZWin()->IsVisible()) {
            mCalloutBox->AsIGZWin()->Hide();
            mCalloutBox->AsIGZWin()->Invalidate();
        }
        if (mPanelWin->GetWindow()->IsVisible()) {
            mPanelWin->GetWindow()->Hide();
            mPanelWin->GetWindow()->Invalidate();
        }
        mCustomScriptSet = nullptr;
        mPendingShow = false;
        return true;
    }

    if (message->mId != kMsgShowTimer) return false;

    if (mPendingShow) {
        if (mMode == kModeCustomScript && mCustomScriptSet) {
            cGZMessage notify{kMsgCustomShowNotify, 0, 0, 0};
            GetMessageServer()->MessagePost(&notify, false);
            auto *const root = static_cast<cIGZWin *>(mCustomScriptSet->GetWindowAt(0));
            if (root) {
                AnchorWindowToControl(root, nullptr, kCustomAnchorId);
                root->SetVisible(true);
            }
        } else if (mMode == kModePanel) {
            cIGZWin *const panelWin = mPanelWin->GetWindow();
            cIGZWin *const mainWin = static_cast<cIGZWin *>(WinMgr()->GetMainWindow());
            if (ifaces::cIGZWin *const ucpBar = mainWin->GetChildWindowFromIDRecursive(kUcpBarId)) {
                cGZRect barRect{};
                ucpBar->GetScreenArea(&barRect.left);
                if (auto *const ucpChild =
                        static_cast<ifaces::cIGZWin *>(ucpBar->GetChildWindowFromIDRecursive(kUcpAnchorChildId))) {
                    cGZRect childRect{};
                    ucpChild->GetScreenArea(&childRect.left);
                    const int32_t panelH = panelWin->GetHeight();
                    const int32_t panelW = panelWin->GetWidth();
                    panelWin->MoveTo(barRect.right - panelW, childRect.top - panelH - 6);
                }
            }
            panelWin->BringToFront();
            if (!panelWin->IsVisible()) panelWin->SetVisible(true);
        } else {
            // DEVIATION(dead): 0x7ccf7c calls WinMgr()->GetCursorPos() and discards both coordinates; omitted.
            mCalloutBox->AsIGZWin()->BringToFront();
            if (!mCalloutBox->AsIGZWin()->IsVisible()) mCalloutBox->AsIGZWin()->SetVisible(true);
        }
    }
    return true;
}
