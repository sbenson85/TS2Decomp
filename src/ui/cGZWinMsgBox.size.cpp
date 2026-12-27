#include "ui/cGZWinMsgBox.h"

#include <bit>
#include <new>

#include "gz/cGZDrawContext.h"
#include "gz/cGZWinCtrlMgr.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/MiscHelpersB.h"
#include "ui/GZWinHelpers.h"
#include "ui/cGZWinBtn.h"
#include "ui/cGZWinText.h"

#pragma comment(linker, "/alternatename:_ts2_cGZWinMsgBox_vftable=??_7cGZWinMsgBox@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinMsgBox_cIGZWinDlg_vftable=??_7cGZWinMsgBox@@6BcIGZWinDlg@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinMsgBox_cIGZWinMsgBox_vftable=??_7cGZWinMsgBox@@6B@")
#pragma comment(linker, "/alternatename:_cGZWinMsgBox_Constructor=??0cGZWinMsgBox@@QAE@XZ")

namespace {

constexpr uint32_t kInputEventEndModal = 0xf;
constexpr uint32_t kKeyReturn = 0xd;
constexpr uint32_t kKeyEscape = 0x1b;
constexpr uint32_t kKeyF4 = 0x73;
constexpr uint32_t kModifierAlt = 0x4;

constexpr uint8_t kDefaultBgRed = 0x7c;
constexpr uint8_t kDefaultBgGreen = 0x90;
constexpr uint8_t kDefaultBgBlue = 0xff;
constexpr uint32_t kDefaultBevelLight = 0xffffffffu;
constexpr uint32_t kDefaultBevelShadow = 0xff808080u;

constexpr int32_t kButtonWidth = 100;
constexpr int32_t kButtonGap = 8;
constexpr int32_t kMargin = 8;
constexpr int32_t kButtonRowTopPad = 24;
constexpr int32_t kMinBoxWidth = 200;

cIGZWinCtrlMgr *ControlManager()
{
    return static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB());
}

cGZRect MakeRect(const int32_t (&a)[4])
{
    return {a[0], a[1], a[2], a[3]};
}

} // namespace

// 0x92f7de
cGZWinMsgBox *__cdecl cGZWinMsgBox::Create() { return new (std::nothrow) cGZWinMsgBox; }

// 0x952874 (118 bytes)
cGZWinMsgBox::cGZWinMsgBox()
    : mBoxStyle(0), mCaptionBgColor(0), mFirstButton(nullptr), mLastButton(nullptr), mCaptionLabel(nullptr),
      mMessageLabel(nullptr), mBackgroundBuffer(nullptr), mBevelLightColor(0), mBevelShadowColor(0)
{
    mCaptionBgColor = cGZWin::ConvertRGBToNative(kDefaultBgRed, kDefaultBgGreen, kDefaultBgBlue);
}

// 0x9528ea (65 bytes; deleting destructor 0x95294d)
cGZWinMsgBox::~cGZWinMsgBox() noexcept
{
    Teardown();
}

// 0x9533a9 (46 bytes; +0xf8 thunk 0x9533d7, +0xfc thunk 0x9533e2)
bool cGZWinMsgBox::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cIGZWinMsgBox::kIID) {
        *ppv = static_cast<cIGZWinMsgBox *>(this);
        AddRef();
        return true;
    }
    return cGZWinDlg::QueryInterface(riid, ppv);
}

// 0x9529b5 (48 bytes): sets the message text and style, resetting all child pointers and caption background colour.
bool cGZWinMsgBox::InitText(const cIGZString *text, uint32_t style)
{
    mMessageText = *text;
    mBoxStyle = style;
    mFirstButton = nullptr;
    mLastButton = nullptr;
    mCaptionLabel = nullptr;
    mMessageLabel = nullptr;
    mCaptionBgColor = 0;
    mBackgroundBuffer = nullptr;
    return true;
}

// 0x952976 (63 bytes): sets the message text, window caption, and style, resetting child pointers (keeps mCaptionBgColor).
bool cGZWinMsgBox::InitTextAndCaption(const cIGZString *text, const cIGZString *caption, uint32_t style)
{
    mMessageText = *text;
    SetCaption(caption);
    mBoxStyle = style;
    mFirstButton = nullptr;
    mLastButton = nullptr;
    mCaptionLabel = nullptr;
    mMessageLabel = nullptr;
    mBackgroundBuffer = nullptr;
    return true;
}

// 0x9533ed (36 bytes): converts RGB to native via this window's ConvertRGBToNative and stores mCaptionBgColor.
void cGZWinMsgBox::SetCaptionBackgroundColorRGB(uint8_t red, uint8_t green, uint8_t blue)
{
    mCaptionBgColor = ConvertRGBToNative(red, green, blue);
}

// 0x952a1a (58 bytes): Enter activates OK; Escape or Alt+F4 activates Cancel.
bool cGZWinMsgBox::OnKeyDown(uint32_t key, uint32_t modifiers)
{
    if (key == kKeyReturn) {
        OnCommand(kCommandButtonClick, kButtonOK);
    } else if (key == kKeyEscape || (key == kKeyF4 && (modifiers & kModifierAlt) != 0)) {
        OnCommand(kCommandButtonClick, kButtonCancel);
    }
    return true;
}

// 0x952a54 (46 bytes): starts dragging the message box from (x, y).
bool cGZWinMsgBox::OnMouseDown(int32_t x, int32_t y, uint32_t)
{
    SetDragOrigin(x, y);
    SetFlag(kFlagDragging, 1);
    SetCapture();
    return true;
}

// 0x952abc (53 bytes): stops dragging if active, releasing mouse capture.
bool cGZWinMsgBox::OnMouseUp(int32_t, int32_t, uint32_t)
{
    const bool dragging = IsFlagSet(kFlagDragging);
    if (dragging) {
        ReleaseCapture();
        SetFlag(kFlagDragging, 0);
    }
    return dragging;
}

// 0x952a82 (58 bytes): moves the message box while dragging.
bool cGZWinMsgBox::OnMouseMove(int32_t x, int32_t y, uint32_t)
{
    if (IsFlagSet(kFlagDragging)) {
        const int32_t dx = static_cast<int32_t>(static_cast<uint32_t>(x) - static_cast<uint32_t>(mDragOrigin[0]));
        const int32_t dy = static_cast<int32_t>(static_cast<uint32_t>(y) - static_cast<uint32_t>(mDragOrigin[1]));
        MoveBy(dx, dy);
    }
    return true;
}

// 0x9529f0 (42 bytes): ends the modal loop when a message-box button is clicked.
bool cGZWinMsgBox::OnCommand(uint32_t commandId, uint32_t buttonId)
{
    if (commandId == kCommandButtonClick) {
        GetWinMgr()->SendInputEvent(kInputEventEndModal, std::bit_cast<uint32_t>(static_cast<cIGZWin *>(this)),
                                    buttonId);
        return true;
    }
    return false;
}

// 0x952af1 (131 bytes): fills the background (texture buffer or solid background colour) and draws the bevel border.
bool cGZWinMsgBox::Draw()
{
    const cGZRect localArea = MakeRect(mLocalArea);
    if (mBackgroundBuffer) {
        mDrawContext->DrawTextureClipped(mBackgroundBuffer, mBackgroundBuffer->GetBoundsPtr(), &localArea, 0, 0);
    } else {
        mDrawContext->SetColor(GetBackgroundColor());
        mDrawContext->FillRect(&localArea);
    }
    GZWinDrawBevelRect(mDrawContext, &localArea, mBevelLightColor, mBevelShadowColor);
    return true;
}

// 0x953411 (123 bytes): releases its four child pointers, hides the window, deactivates its buffer chain, and tears down.
bool cGZWinMsgBox::Teardown()
{
    if (mFirstButton) {
        mFirstButton->Release();
        mFirstButton = nullptr;
    }
    if (mLastButton) {
        mLastButton->Release();
        mLastButton = nullptr;
    }
    if (mCaptionLabel) {
        mCaptionLabel->Release();
        mCaptionLabel = nullptr;
    }
    if (mMessageLabel) {
        mMessageLabel->Release();
        mMessageLabel = nullptr;
    }
    SetFlag(kFlagVisible, 0);
    SetActiveChain(false);
    return cGZWin::Teardown();
}

// 0x95348c (703 bytes): creates a standard message-box button with localised label (or standard Win32 English fallback),
// colours it red/green/yellow by role, sizes it to 100 px wide, and inserts it as a child.
cIGZWinBtn *cGZWinMsgBox::CreateButton(uint32_t buttonId)
{
    constexpr uint8_t kChannel = 192;
    const uint32_t redColor = ConvertRGBToNative(kChannel, 0, 0);
    const uint32_t greenColor = ConvertRGBToNative(0, kChannel, 0);
    const uint32_t yellowColor = ConvertRGBToNative(kChannel, kChannel, 0);

    cIGZWinCtrlMgr *const ctrlMgr = ControlManager();
    // 0x95348c: cGZWinCtrlMgr slot +0x8c returns the localized button caption string for buttonId.
    cIGZString *const localizedLabel = ctrlMgr ? static_cast<cIGZString *>(ctrlMgr->GetUnidentified8C(buttonId)) : nullptr;

    cRZString emptyCaption;
    cIGZWinBtn *button = nullptr;
    if (ctrlMgr) {
        button = static_cast<cIGZWinBtn *>(ctrlMgr->CreateButtonKind2(buttonId, &emptyCaption, nullptr, nullptr, 0));
    }
    if (!button) {
        button = new cGZWinBtn();
        button->AddRef();
        button->SetImage(2, nullptr, nullptr);
        button->GetWindow()->SetID(buttonId);
    }

    cIGZWin *const btnWin = button->GetWindow();
    const char *fallbackText = nullptr;
    uint32_t buttonColor = 0;
    switch (buttonId) {
    case kButtonAbort:
        fallbackText = "Abort";
        buttonColor = redColor;
        break;
    case kButtonCancel:
        fallbackText = "Cancel";
        buttonColor = redColor;
        break;
    case kButtonIgnore:
        fallbackText = "Ignore";
        buttonColor = yellowColor;
        break;
    case kButtonNo:
        fallbackText = "No";
        buttonColor = redColor;
        break;
    case kButtonOK:
        fallbackText = "OK";
        buttonColor = greenColor;
        break;
    case kButtonRetry:
        fallbackText = "Retry";
        buttonColor = greenColor;
        break;
    case kButtonYes:
        fallbackText = "Yes";
        buttonColor = greenColor;
        break;
    default:
        GetWinMgr()->DestroyWindow(btnWin);
        button->Release();
        return nullptr;
    }

    if (localizedLabel) {
        btnWin->SetCaption(localizedLabel);
    } else {
        const cRZString fallbackCaption(fallbackText);
        btnWin->SetCaption(&fallbackCaption);
    }
    btnWin->SetNativeBackgroundColor(buttonColor);
    button->SizeToFit();
    button->SetStyle(cIGZWinBtn::kStyleSizeToFit, 0);
    btnWin->SetWidth(kButtonWidth);

    if (!InsertChild(As<ifaces::cIGZWin>(btnWin))) {
        GetWinMgr()->DestroyWindow(btnWin);
        button->Release();
        return nullptr;
    }
    return button;
}

// 0x952b74 (2,090 bytes): builds the caption label, message label, and style-selected buttons, lays out and centres
// the box in the main window, applies default colours/ID, and activates.
bool cGZWinMsgBox::Activate()
{
    if (IsActivated()) return true;

    const uint16_t style = static_cast<uint16_t>(mBoxStyle);
    cIGZWinCtrlMgr *const ctrlMgr = ControlManager();

    int32_t buttonsWidth = kMinBoxWidth;
    int32_t contentWidth = kMinBoxWidth;
    switch (style) {
    case kStyleOK:
        buttonsWidth = kButtonWidth;
        contentWidth = kMinBoxWidth;
        break;
    case kStyleOKCancel:
    case kStyleRetryCancel:
    case kStyleYesNo:
        buttonsWidth = 2 * kButtonWidth + kButtonGap; // 208
        contentWidth = buttonsWidth;
        break;
    case kStyleYesNoCancel:
    case kStyleAbortRetryIgnore:
        buttonsWidth = 3 * kButtonWidth + 2 * kButtonGap; // 316
        contentWidth = buttonsWidth;
        break;
    default:
        buttonsWidth = kMinBoxWidth;
        contentWidth = kMinBoxWidth;
        break;
    }

    cIGZWin *captionWin = nullptr;
    int32_t captionMinWidth = 0;
    if (GetCaption()->Strlen() != 0) {
        cRZString captionCopy(*GetCaption());
        if (ctrlMgr) {
            mCaptionLabel = static_cast<cIGZWinText *>(ctrlMgr->CreateText(0, &captionCopy));
        }
        if (!mCaptionLabel) {
            mCaptionLabel = new cGZWinText();
            mCaptionLabel->SetCaption(&captionCopy);
            mCaptionLabel->AddRef();
        }
        captionWin = mCaptionLabel->GetWindow();
        mCaptionLabel->SetFill(true);
        captionWin->SetNativeBackgroundColor(mCaptionBgColor);
        mCaptionLabel->SetStyle(cIGZWinText::kStyleNotify, true);
        if (!InsertChild(As<ifaces::cIGZWin>(captionWin))) {
            GetWinMgr()->DestroyWindow(captionWin);
            return false;
        }
        mCaptionLabel->SizeToText(false, false);
        captionMinWidth = captionWin->GetWidth() + 2 * kMargin;
    }
    if (contentWidth < captionMinWidth) {
        contentWidth = captionMinWidth;
    }

    if (ctrlMgr) {
        mMessageLabel = static_cast<cIGZWinText *>(ctrlMgr->CreateText(0, &mMessageText));
    }
    if (!mMessageLabel) {
        mMessageLabel = new cGZWinText();
        mMessageLabel->SetCaption(&mMessageText);
        mMessageLabel->AddRef();
    }
    cIGZWin *const msgWin = mMessageLabel->GetWindow();
    mMessageLabel->SetAlignment(cIGZWinText::kAlignCenter);
    mMessageLabel->SetStyle(cIGZWinText::kStyleWrap, true);
    mMessageLabel->SetStyle(cIGZWinText::kStyleFill, false);
    if (!InsertChild(As<ifaces::cIGZWin>(msgWin))) {
        GetWinMgr()->DestroyWindow(msgWin);
        return false;
    }

    for (;;) {
        msgWin->SetWidth(contentWidth);
        mMessageLabel->SizeToText(false, false);
        if (msgWin->GetHeight() * 2 < contentWidth) break;
        contentWidth += 16;
    }

    int32_t textHeight = 0;
    if (GetCaption()->Strlen() != 0) {
        textHeight = captionWin->GetHeight() + msgWin->GetHeight();
    } else {
        textHeight = msgWin->GetHeight();
    }

    int32_t buttonX = (contentWidth - buttonsWidth) / 2 + kMargin;
    const int32_t buttonY = textHeight + kButtonRowTopPad;
    int32_t totalHeight = 0;

    auto placeFirstAndLast = [&](uint32_t firstId, uint32_t middleId, uint32_t lastId) -> bool {
        cIGZWinBtn *const firstBtn = CreateButton(firstId);
        if (!firstBtn) return false;
        cIGZWin *const firstWin = firstBtn->GetWindow();
        firstWin->MoveTo(buttonX, buttonY);
        mFirstButton = firstBtn;
        buttonX += firstWin->GetWidth() + kButtonGap;

        if (middleId != 0) {
            cIGZWinBtn *const midBtn = CreateButton(middleId);
            if (!midBtn) return false;
            cIGZWin *const midWin = midBtn->GetWindow();
            midWin->MoveTo(buttonX, buttonY);
            buttonX += midWin->GetWidth() + kButtonGap;
            midBtn->Release();
        }

        cIGZWinBtn *const lastBtn = CreateButton(lastId);
        if (!lastBtn) return false;
        cIGZWin *const lastWin = lastBtn->GetWindow();
        lastWin->MoveTo(buttonX, buttonY);
        mLastButton = lastBtn;
        totalHeight = lastWin->GetHeight() + buttonY;
        if (contentWidth < buttonX + lastWin->GetWidth()) {
            contentWidth = buttonX + lastWin->GetWidth();
        }
        return true;
    };

    switch (style) {
    case kStyleOK: {
        cIGZWinBtn *const okBtn = CreateButton(kButtonOK);
        if (!okBtn) return false;
        cIGZWin *const okWin = okBtn->GetWindow();
        okWin->MoveTo(buttonX, buttonY);
        mFirstButton = okBtn;
        mLastButton = okBtn;
        okBtn->AddRef();
        totalHeight = okWin->GetHeight() + buttonY;
        if (contentWidth < buttonX + okWin->GetWidth()) {
            contentWidth = buttonX + okWin->GetWidth();
        }
        break;
    }
    case kStyleOKCancel:
        if (!placeFirstAndLast(kButtonOK, 0, kButtonCancel)) return false;
        break;
    case kStyleRetryCancel:
        if (!placeFirstAndLast(kButtonRetry, 0, kButtonCancel)) return false;
        break;
    case kStyleYesNo:
        if (!placeFirstAndLast(kButtonYes, 0, kButtonNo)) return false;
        break;
    case kStyleYesNoCancel:
        if (!placeFirstAndLast(kButtonYes, kButtonNo, kButtonCancel)) return false;
        break;
    case kStyleAbortRetryIgnore:
        if (!placeFirstAndLast(kButtonAbort, kButtonRetry, kButtonIgnore)) return false;
        break;
    default:
        return false;
    }

    SetArea(0, 0, contentWidth + kMargin, totalHeight + kMargin);
    if (GetCaption()->Strlen() != 0) {
        captionWin->SetWidth(GetWidth() - 2 * kMargin);
        captionWin->MoveTo(kMargin, kMargin);
    }
    msgWin->SetWidth(GetWidth() - 2 * kMargin);
    const int32_t msgY = (GetCaption()->Strlen() != 0) ? (captionWin->GetBottom() + kMargin) : kMargin;
    msgWin->MoveTo(kMargin, msgY);

    SetActiveChain(true);
    ifaces::cIGZWin *const mainWin = GetMainWindow();
    if (!mainWin) return false;

    const int32_t centerY = (mainWin->GetHeight() - GetHeight()) / 2;
    const int32_t centerX = (mainWin->GetWidth() - GetWidth()) / 2;
    MoveTo(centerX, centerY);

    SetNativeBackgroundColor(ConvertRGBToNative(kDefaultBgRed, kDefaultBgGreen, kDefaultBgBlue));
    mBevelLightColor = kDefaultBevelLight;
    mBevelShadowColor = kDefaultBevelShadow;
    SetID(kWindowId);
    return cGZWin::Activate();
}

// ---- cGZWinMsgBoxAdapters ----

cGZWinMsgBox *__fastcall cGZWinMsgBoxAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cGZWinMsgBox();
}
