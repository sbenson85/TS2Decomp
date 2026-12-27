#include "ui/cGZWinGenTitleBar.h"

#include <bit>

#include "game/vtable.h"
#include "gz/cGZGraphicSystem.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZBuffer.h"
#include "gz/cRZCursor.h"
#include "ifaces/cIGZWin.h"
#include "misc/UtilitiesC.h"
#include "rz/cRZIniFile.h"

#pragma comment(linker, "/alternatename:_cGZWinGenTitleBar_Constructor=??0cGZWinGenTitleBar@@QAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cGZWinGenTitleBar_vftable=??_7cGZWinGenTitleBar@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinGenTitleBar_cIGZWinFlatRect_vftable=??_7cGZWinGenTitleBar@@6BcGZWinFlatRectFace@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinGenTitleBar_cIGZWinGenTitleBar_vftable=??_7cGZWinGenTitleBar@@6B@")

namespace {

constexpr uint32_t kBufferLockFlags = 0x8001;
constexpr uint32_t kFallbackSheetSize = 0x40;

void ReleaseButton(cIGZWinBtn *&button)
{
    if (button) {
        button->Release();
        button = nullptr;
    }
}

} // namespace

// 0x937be9
cGZWinGenTitleBar::cGZWinGenTitleBar()
    : mTitleFlags(0), mFont(nullptr), mTextColor(0), mDisplayCaption(), mCaptionX(0), mCaptionY(0), mCaptionRight(0),
      mCloseButton(nullptr), mMinMaxButton(nullptr), mGoBackButton(nullptr)
{
    mDisplayCaption = new cRZString();
}

// 0x937cd3 (deleting: slot 170, 0x937d2e)
cGZWinGenTitleBar::~cGZWinGenTitleBar() noexcept
{
    cGZWinGenTitleBar::Teardown();
}

// 0x938d2f (+0xf8 adjustor thunk 0x938d68, +0x110 adjustor thunk 0x938d5d)
bool cGZWinGenTitleBar::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cIGZWinGenTitleBar::kIID) {
        *ppv = static_cast<cIGZWinGenTitleBar *>(this);
        AddRef();
        return true;
    }
    return cGZWinFlatRect::QueryInterface(riid, ppv);
}

// 0x93893c: acquires title font & button sheet, creates close/go-back/min-max buttons, and activates cGZWin.
bool cGZWinGenTitleBar::Activate()
{
    if (IsActivated()) return true;

    ServiceQueryHolder service;
    service.QueryWithIdsC();
    if (!service.mObject) {
        service.ReleaseObject();
        return false;
    }

    auto *ctrlMgr = static_cast<cIGZWinCtrlMgr *>(service.mObject);
    auto *font = static_cast<cIGZFont *>(ctrlMgr->GetFont(kTitleFontId));
    if (!font) font = static_cast<cIGZFont *>(ctrlMgr->GetFont(cGZWinCtrlMgr::kDefaultFont));
    SetFont(font);

    bool ok = false;
    cRZAutoRefCount<cIGZBuffer> buttonSheet;
    buttonSheet = static_cast<cIGZBuffer *>(ctrlMgr->GetImage(kButtonSheetId));

    if (!buttonSheet) {
        ScopedRef gfxHolder;
        AcquireGraphicSystem(&gfxHolder);
        auto *gfx = static_cast<nGZGraphic4::cIGZGraphicSystem *>(gfxHolder.mObject);
        void *rawBufferPtr = nullptr;
        gfx->CreateBuffer(&rawBufferPtr);
        auto *rawBuffer = static_cast<cIGZBuffer *>(rawBufferPtr);
        buttonSheet = rawBuffer;
        // ORIGINAL-BUG: 0x9389db calls Release() on CreateBuffer's result without checking null.
        rawBuffer->Release();

        bool sheetReady = false;
        if (buttonSheet) {
            cGZColorType colorType{};
            gfx->GetScreenColorType(&colorType);
            if (buttonSheet->Init(kFallbackSheetSize, kFallbackSheetSize, colorType.format, colorType.bits) &&
                buttonSheet->Lock(kBufferLockFlags)) {
                buttonSheet->Fill(0xffffffffu, nullptr);
                buttonSheet->Unlock(kBufferLockFlags);
                sheetReady = true;
            }
        }
        gfxHolder.ReleaseObject();
        if (!sheetReady) {
            buttonSheet = nullptr;
            service.ReleaseObject();
            return false;
        }
    }

    const int32_t rowHeight = static_cast<int32_t>(buttonSheet->GetHeight() >> 2);
    cGZRect srcRect{0, 0, static_cast<int32_t>(buttonSheet->GetWidth()), rowHeight};

    auto setupButton = [&](cIGZWinBtn *&slot, uint32_t id, uint32_t visibleFlag, uint32_t disabledFlag) -> bool {
        ReleaseButton(slot);
        if (!CreateButton(id, buttonSheet.Get(), &srcRect, &slot)) return false;
        slot->GetWindow()->SetFlag(kFlagVisible, IsTitleFlagSet(visibleFlag));
        slot->GetWindow()->SetFlag(kFlagEnabled, !IsTitleFlagSet(disabledFlag));
        return true;
    };

    if (setupButton(mCloseButton, kCloseButtonId, kButtonCloseVisible, kButtonCloseDisabled)) {
        srcRect.top += rowHeight;
        srcRect.bottom += rowHeight;
        if (setupButton(mGoBackButton, kGoBackButtonId, kButtonGoBackVisible, kButtonGoBackDisabled)) {
            srcRect.top += rowHeight;
            srcRect.bottom += rowHeight;
            if (setupButton(mMinMaxButton, kMinMaxButtonId, kButtonMinMaxVisible, kButtonMinMaxDisabled)) {
                cGZWin::Activate();
                ok = true;
            }
        }
    }

    buttonSheet = nullptr;
    service.ReleaseObject();
    return ok;
}

// 0x939582
bool cGZWinGenTitleBar::Teardown()
{
    if (IsActivated()) {
        ReleaseButton(mCloseButton);
        ReleaseButton(mMinMaxButton);
        ReleaseButton(mGoBackButton);
        mDisplayCaption = nullptr;
        Hide();
        SetFont(nullptr);
        cGZWin::Teardown();
    }
    return true;
}

// 0x938fc0
void cGZWinGenTitleBar::SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    const bool sizeChanged = (right - left != GetWidth()) || (bottom - top != GetHeight());
    cGZWin::SetArea(left, top, right, bottom);
    if (sizeChanged) LayoutButtons();
}

// 0x9390a5
bool cGZWinGenTitleBar::SetCaption(const cIGZString *text)
{
    cGZWin::SetCaption(text);
    return UpdateDisplayCaption();
}

// 0x938609
bool cGZWinGenTitleBar::Draw()
{
    cGZWinFlatRect::Draw();
    if (mFont) {
        const uint32_t color = IsTitleFlagSet(kFlagCustomTextColor) ? mTextColor : kFontDefaultColor;
        const std::string &text = mDisplayCaption->mString;
        mFont->DrawText(mTargetBuffer, mLocalArea[0] + mCaptionX, mLocalArea[1] + mCaptionY, text.c_str(),
                        static_cast<uint32_t>(text.size()), color, kFontDefaultColor, nullptr, nullptr);
    }
    return true;
}

// 0x937f0d (+0xf8 slot 17)
bool cGZWinGenTitleBar::FitToArea(const cGZRect *area)
{
    if (!mFont) return false;

    int32_t minW = 0;
    int32_t minH = 0;
    GetMinSize(&minW, &minH);
    cGZWinFlatRect::FitToArea(area);
    if (GetHeight() < minH) SetHeight(minH);

    mCaptionX = kMargin;
    const int32_t lineHeight = static_cast<int32_t>(mFont->GetLineHeight(0, 0));
    mCaptionY = (GetHeight() - lineHeight) / 2;
    return true;
}

// 0x9386d5 (+0x110 slot 3)
bool cGZWinGenTitleBar::GetDisplayCaption(cIGZString **out)
{
    if (!mDisplayCaption) return false;
    *out = mDisplayCaption.Get();
    mDisplayCaption->AddRef();
    return true;
}

// 0x93873a (+0x110 slot 4)
bool cGZWinGenTitleBar::GetMargins(int32_t *left, int32_t *top, int32_t *right, int32_t *bottom)
{
    *left = kMargin;
    *top = kMargin;
    *right = kMargin;
    *bottom = kMargin;
    return true;
}

// 0x6279f7 (+0x110 slot 5, folded shared_vf_6279f7)
bool cGZWinGenTitleBar::GetFontInterface(uint32_t iid, void **out)
{
    if (!mFont) return false;
    return mFont->QueryInterface(iid, out);
}

// 0x93875a
bool cGZWinGenTitleBar::GetMinSize(int32_t *minWidth, int32_t *minHeight)
{
    *minWidth = kMinWidth;
    *minHeight = 2 * kMargin;
    if (mFont) {
        const int32_t fontMin = static_cast<int32_t>(mFont->GetLineHeight(0, 0)) + 2 * kMargin;
        if (*minHeight < fontMin) *minHeight = fontMin;
    }
    if (mCloseButton) {
        const int32_t btnMin = mCloseButton->GetWindow()->GetHeight() + 2;
        if (*minHeight < btnMin) *minHeight = btnMin;
    }
    return true;
}

// 0x93910d
bool cGZWinGenTitleBar::SetButtonFlags(uint32_t flag, bool on)
{
    cIGZWinBtn *button = nullptr;
    bool visibilityFlag = false;

    switch (flag) {
    case kButtonCloseVisible:
        button = mCloseButton;
        visibilityFlag = true;
        break;
    case kButtonMinMaxVisible:
        button = mMinMaxButton;
        visibilityFlag = true;
        break;
    case kButtonGoBackVisible:
        button = mGoBackButton;
        visibilityFlag = true;
        break;
    case kButtonCloseDisabled:
        button = mCloseButton;
        break;
    case kButtonMinMaxDisabled:
        button = mMinMaxButton;
        break;
    case kButtonGoBackDisabled:
        button = mGoBackButton;
        break;
    default:
        break;
    }

    if (button) {
        if (visibilityFlag) {
            button->GetWindow()->SetFlag(kFlagVisible, on);
            LayoutButtons();
        } else {
            button->GetWindow()->SetFlag(kFlagEnabled, !on);
        }
    }

    if (on)
        mTitleFlags |= flag;
    else
        mTitleFlags &= ~flag;
    return true;
}

// 0x9391c9
bool cGZWinGenTitleBar::SetFont(cIGZFont *font)
{
    if (mFont != font) {
        if (font) font->AddRef();
        if (mFont) mFont->Release();
        mFont = font;
        Invalidate();
    }
    return true;
}

// 0x93962a: copies the window caption into mDisplayCaption and clips it with ellipsis to fit mCaptionRight - mCaptionX.
bool cGZWinGenTitleBar::UpdateDisplayCaption()
{
    mDisplayCaption->Copy(*GetCaption());
    if (!mFont) {
        mDisplayCaption->mString.erase(0);
        return false;
    }

    std::string &text = mDisplayCaption->mString;
    const uint32_t length = static_cast<uint32_t>(text.size());
    if (length == 0 || length == 1) return true;

    const int32_t availWidth = mCaptionRight - mCaptionX;
    if (availWidth <= 0) {
        text.erase(0);
        return true;
    }

    const uint32_t fitCount = mFont->FitChars(text.c_str(), length, static_cast<uint32_t>(availWidth), nullptr);
    if (fitCount == 0) {
        text.erase(0);
        return true;
    }
    if (fitCount >= length) return true;

    ServiceQueryHolder service;
    service.QueryWithIdsC();
    cRZString fallbackEllipsis("...");
    cIGZString *ellipsis = &fallbackEllipsis;
    if (service.mObject) {
        // The control manager's string 0x5377be31 is the localized ellipsis (cTSUIServiceManager::SetUpUIControls sets
        // it).
        if (auto *localized = static_cast<cIGZString *>(
                static_cast<cIGZWinCtrlMgr *>(service.mObject)->GetUnidentified8C(kEllipsisStringId))) {
            ellipsis = localized;
        }
    }

    const int32_t ellipsisWidth = static_cast<int32_t>(mFont->GetWidth(ellipsis->Data(), ellipsis->Strlen()));
    if (ellipsisWidth < availWidth) {
        const uint32_t kept =
            mFont->FitChars(text.c_str(), length, static_cast<uint32_t>(availWidth - ellipsisWidth), nullptr);
        text.erase(kept);
        rzini::TrimTrailing(*mDisplayCaption.Get());
        text.append(ellipsis->Data(), ellipsis->Strlen());
    } else {
        text.erase(0);
    }

    service.ReleaseObject();
    return true;
}

// 0x9399f2
bool cGZWinGenTitleBar::CreateButton(uint32_t buttonId, cIGZBuffer *image, cGZRect *imageRect, cIGZWinBtn **outBtn)
{
    cRZString emptyCaption;
    ServiceQueryHolder service;
    service.QueryWithIdsC();

    bool ok = false;
    if (service.mObject && image) {
        auto *ctrlMgr = static_cast<cIGZWinCtrlMgr *>(service.mObject);
        int32_t rect[4] = {imageRect->left, imageRect->top, imageRect->right, imageRect->bottom};
        auto *button = static_cast<cIGZWinBtn *>(ctrlMgr->CreateButton(2, buttonId, &emptyCaption, image, rect, 0));
        *outBtn = button;
        if (button) {
            cIGZWin *win = button->GetWindow();
            if (InsertChild(As<ifaces::cIGZWin>(win))) {
                win->SetUserData(std::bit_cast<uint32_t>(mParent));
                button->SetStyle(cIGZWinBtn::kStyleCaption, 0);
                ok = true;
            } else {
                // ORIGINAL-BUG: 0x939a59 releases *outBtn on InsertChild failure without clearing *outBtn.
                (*outBtn)->Release();
            }
        }
    }

    service.ReleaseObject();
    return ok;
}

// 0x93a1e9: right-aligns visible buttons (close, go-back, min/max) and updates mCaptionRight / display caption.
bool cGZWinGenTitleBar::LayoutButtons()
{
    int32_t rightEdge = GetWidth() - kMargin;
    cIGZWin *win = nullptr;

    auto placeVisibleButton = [&](cIGZWinBtn *button) {
        if (button) win = button->GetWindow();
        if (win && win->IsFlagSet(kFlagVisible)) {
            const int32_t y = (GetHeight() - win->GetHeight()) / 2;
            win->MoveTo(rightEdge - win->GetWidth(), y);
            win->SetFlag(kFlagRaisable, true);
            MoveChildToEnd(As<ifaces::cIGZWin>(win));
            win->SetFlag(kFlagRaisable, false);
            rightEdge = win->GetLeft();
            win = nullptr;
        }
    };

    placeVisibleButton(mCloseButton);
    placeVisibleButton(mGoBackButton);
    placeVisibleButton(mMinMaxButton);

    const int32_t prevRight = mCaptionRight;
    mCaptionRight = rightEdge;
    if (rightEdge > 0 && rightEdge != prevRight) UpdateDisplayCaption();
    return true;
}
