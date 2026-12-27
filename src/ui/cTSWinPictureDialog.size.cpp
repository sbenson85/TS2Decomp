#include "ui/cTSWinPictureDialog.h"
#include "ui/cGZWinTextEdit.h" // before the headers that bring in the Windows FindText macro

#include <algorithm>
#include <bit>
#include <cctype>
#include <new>

#include "gz/cDraw2D.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cGZWinGrid.h" // wingrid::IsRectEmpty
#include "gz/cIGZFont.h"
#include "gz/cRZCursor.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/MiscHelpersB.h"   // GetCachedServiceObjectB
#include "rz/StaticGetters.h"  // GZCOM
#include "rz/StaticGetters2.h" // GetUIServiceManager
#include "rz/TopCallersA.h"    // SetWindowEnabled
#include "rz/cRZString.h"
#include "ts/cTSSimSystem.h" // GetCachedWinMgr
#include "ts/cTSString.h"
#include "ui/GZWinHelpers.h"
#include "ui/cTSToolTipManager.h" // SetWindowUint32Property
#include "ui/cTSUICommandManager.h"
#include "ui/cTSUICommandTargetWindow.h"
#include "ui/cTSUIPaintingService.h" // LoadUIImageResource
#include "ui/cTSUIServiceManager.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinPictureDialog_vftable=??_7cTSWinPictureDialog@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinPictureDialog_dialog_vftable=??_7cTSWinPictureDialog@@6BcITSWinPictureDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinPictureDialog_msgbox_vftable=??_7cTSWinPictureDialog@@6BcIGZWinMsgBox@@@")

namespace {

using MsgBox = cGZWinMsgBox;

// The control manager's class ids.
constexpr uint32_t kControlText = 0x48963e33;
constexpr uint32_t kControlButton = 0x88963e15;
constexpr uint32_t kControlTextEdit = 0x68963e45;

constexpr uint32_t kTextColor = 0xff050671;
constexpr uint32_t kTextBackgroundColor = 0x44440000; // a colour id
constexpr uint32_t kMessageFont = 0x8d2a495c;
constexpr uint32_t kTitleFont = 0x4a809916;
constexpr uint32_t kButtonFont = 0x4a809919;
constexpr uint32_t kMessageWindowId = 0x279b12b8;

constexpr uint32_t kUIImageGroup = 0x499db772;
constexpr uint32_t kBackgroundImage = 0xa9500615;
constexpr uint32_t kButtonImage = 0xa9500630;
constexpr uint32_t kCloseBoxImage = 0x11110002;

constexpr uint32_t kOpaqueProperty = 0x300d422; // sg/cDisplayListDynamicRenderStrategy.cpp
constexpr uint32_t kFlagModal = 0x1000;         // keys go no further, and closing ends the modal loop
constexpr uint32_t kInputEventEndModal = 0xf;
constexpr uint32_t kMessageCommand = 3;
constexpr uint32_t kKeyReturn = 0xd;
constexpr uint32_t kKeyEscape = 0x1b;

// Ids callers give buttons, besides the message box's.
constexpr uint32_t kChoiceYes = 2, kChoiceNo = 3, kChoiceCancel = 4;

constexpr uint32_t kSaveGameDialog = 0x8c3512b2;
constexpr uint32_t kQuitGameDialog = 0x8c3512b6;
constexpr uint32_t kObjectDialog = 0xec360e31;

// Layout, in pixels.
constexpr int32_t kMinWidth = 0x80;
constexpr int32_t kSideMargin = 0x1a;
constexpr int32_t kTextMargin = 5; // the labels' own
constexpr int32_t kPictureGap = 8; // between the picture and the message
constexpr int32_t kTopWithoutTitle = 0x12;
constexpr int32_t kTitleLeft = 0x15, kTitleTop = 0xd;
constexpr int32_t kTitleWrapWidth = 750;
constexpr int32_t kTextStep = 0x20;
constexpr int32_t kFirstTextHeight = 0x40;
constexpr int32_t kTallestText = 500;
constexpr int32_t kWidestText = 700;
constexpr int32_t kButtonGap = 12;
constexpr int32_t kButtonPadding = 0x10;
constexpr uint32_t kMinButtonWidth = 0x52;
constexpr uint32_t kButtonWidthSpread = 0x14;
constexpr int32_t kButtonHeight = 0x22;
constexpr int32_t kTextEditGap = 8;
constexpr int32_t kAnchorGap = 5;

ifaces::cIGZWin *Child(cIGZWin *window) { return As<ifaces::cIGZWin>(window); }
cIGZWin *WindowOf(cIGZWinTextEdit *edit) { return static_cast<cIGZWin *>(edit->GetWindow()); }

const cGZRect &AreaOf(ifaces::cIGZWin *window)
{
    return *reinterpret_cast<const cGZRect *>(window->GetAreaPtr());
}

cIGZFont *Font(uint32_t id)
{
    return static_cast<cIGZFont *>(static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB())->GetFont(id));
}

cITSUICommandManager *CommandManager()
{
    cITSUIServiceManager *const services = GetUIServiceManager();
    return services ? static_cast<cITSUICommandManager *>(services->GetService4()) : nullptr;
}

// The name the UI commands know a button by.
const char *ButtonCommandName(uint32_t buttonId)
{
    switch (buttonId) {
    case kChoiceYes:
    case MsgBox::kButtonYes:
        return "Yes";
    case kChoiceNo:
    case MsgBox::kButtonNo:
        return "No";
    case kChoiceCancel:
    case MsgBox::kButtonCancel:
        return "Cancel";
    case MsgBox::kButtonAbort:
        return "Abort";
    case MsgBox::kButtonIgnore:
        return "Ignore";
    case MsgBox::kButtonOK:
        return "Ok";
    case MsgBox::kButtonRetry:
        return "Retry";
    default:
        return "Click Button";
    }
}

// The name the UI commands know a dialog by.
const char *DialogCommandName(uint32_t windowId)
{
    switch (windowId) {
    case kSaveGameDialog:
        return "SaveGameDialog";
    case kQuitGameDialog:
        return "QuitGameDialog";
    case kObjectDialog:
        return "ObjectDialog";
    default:
        return "StandardDialog";
    }
}

// Where the message box's button labels are.
constexpr uint16_t kLabelTable = 0x8e;
constexpr uint32_t kLabelGroup = 0x7fa7dc7c;
enum Label : uint16_t {
    kLabelOK = 1,
    kLabelCancel = 2,
    kLabelYes = 3,
    kLabelNo = 4,
    kLabelRetry = 5,
    kLabelAbort = 0xb,
    kLabelIgnore = 0xc,
};

// Two message box styles cGZWinMsgBox does not have: the yes and no buttons with labels of another table, and cancel.
constexpr uint16_t kStyleOtherYesNoCancel = 6;
constexpr uint16_t kStyleOtherYesNo2Cancel = 7;
constexpr uint16_t kOtherLabelTable = 0xf0;
constexpr uint32_t kOtherLabelGroup = 0x7f96c284;
constexpr uint16_t kOtherLabelYes = 2, kOtherLabelNo = 3, kOtherLabelNo2 = 9;

} // namespace

// ---- life cycle ----

// 0x5c62be
cITSWinPictureDialog *__cdecl cTSWinPictureDialog::Create()
{
    return new cTSWinPictureDialog;
}

// 0x5c457c
// DEVIATION(init): 0x5c457c leaves mAnchor as the memory was (SetPlacement stores it before it is read), and without a
// control manager (0x5c46ed) mUnidentified19c and mPressCount too (LayoutAndPlace clears the count).
cTSWinPictureDialog::cTSWinPictureDialog()
    : mTextValidator(nullptr), mValidatedButton(0), mPictureSource{}, mTimeoutDelay(0), mTimeoutButton(0),
      mUnidentified158(0), mModeless(false), mPlacement(kPlaceCentered), mAnchor{}, mUnidentified19c(0), mPressCount(0)
{
    cIGZWinCtrlMgr *const controls = GetCachedWinCtrlMgr();
    if (!controls) return;

    cRZAutoRefCount<cIGZWinText> label;
    const auto createLabel = [&] {
        if (!controls->CreateControl(kControlText, cIGZWinText::kIID, label.AsPPVoid())) return false;
        label->GetWindow()->SetFlag(kFlagBlended, 1);
        label->GetWindow()->SetID(kMessageWindowId);
        label->SetFontID(kMessageFont);
        label->SetColorRGB(0, kTextColor);
        label->SetStyle(cIGZWinText::kStyleWrap, true);
        label->SetAlignment(0);
        label->SetMargins(kTextMargin, kTextMargin);
        label->GetWindow()->SetNativeBackgroundColor(controls->GetColor(kTextBackgroundColor));
        return true;
    };
    if (createLabel()) mMessage = label;
    if (createLabel()) {
        label->GetWindow()->Hide();
        mOverflow = label;
    }

    cRZAutoRefCount<cITSUICommandTargetWindow> target;
    if (static_cast<uint8_t>(GZCOM()->GetClassObject(cTSUICommandTargetWindow::kClassId, cITSUICommandTargetWindow::kIID,
                                                     target.AsPPVoid())) &&
        target->SetWindow(this, false)) {
        mCommandTarget = target->AsCommandTarget();
    }

    mUnidentified19c = 2.0f;
    cGZWin::SetFlag(kFlagBlended, 1);
    SetWindowUint32Property(this, kOpaqueProperty, 1);
    mKeyButtons[kKeyEscape] = MsgBox::kButtonCancel;
    mKeyButtons[kKeyReturn] = MsgBox::kButtonOK;
}

// 0x5c4a8b (deleting: 0x5c4bf6)
cTSWinPictureDialog::~cTSWinPictureDialog() noexcept {}

// 0x5c6a21
bool cTSWinPictureDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cIGZWinMsgBox::kIID && riid != cITSWinPictureDialog::kIID) return cGZWin::QueryInterface(riid, ppv);
    if (!ppv) return false;
    if (riid == cIGZWinMsgBox::kIID) {
        *ppv = static_cast<cIGZWinMsgBox *>(this);
    } else {
        *ppv = static_cast<cITSWinPictureDialog *>(this);
    }
    AddRef();
    return true;
}

// 0x5c6694
bool cTSWinPictureDialog::Activate()
{
    if (!IsActivated()) {
        // The scripts' winflag_moveable.
        SetFlag(0x100, 1);
        cIGZWinCtrlMgr *const controls = GetCachedWinCtrlMgr();
        if (controls) {
            ui_image::LoadUIImageResource(kBackgroundImage, cIGZBuffer::kIid, mBackground.AsPPVoid(), kUIImageGroup);
            ui_image::LoadUIImageResource(kButtonImage, cIGZBuffer::kIid, mButtonImage.AsPPVoid(), kUIImageGroup);
        }
        SetCursor(GetCursorManager()->GetCursor(cRZCursorManager::kArrow), true);
        if (mMessage) {
            InsertChild(Child(mMessage->GetWindow()));
            mMessage->SetFontID(kMessageFont);
        }
        if (mOverflow) {
            InsertChild(Child(mOverflow->GetWindow()));
            mOverflow->SetFontID(kMessageFont);
        }
        mUnidentified14c = nullptr;
        if (controls) mUnidentified14c = controls->GetImage(0x11110001);

        if (IsFlagSet(kFlagModal)) {
            LayoutAndPlace();
        } else {
            Layout();
        }

        if (mTimeoutButton != 0 && mTimeoutDelay != 0) {
            mTimeout.SetCallback(&OnTimeout, this);
            mTimeout.StartOnce(mTimeoutDelay, GetWindow());
        }
        if (mTextEdit) {
            static_cast<ifaces::cIGZWinMgr *>(GetCachedWinMgr())->SetFocus(mTextEdit->GetWindow());
            CheckText();
        }
        if (mCommandTarget) {
            mCommandTarget->SetName(cRZString(DialogCommandName(GetID())));
            mCommandTarget->SetDescription(cRZString("Standard Dialog"));
            mCommandTarget->SetTargetId(GetID());
            if (cITSUICommandManager *const commands = CommandManager()) commands->RegisterTarget(mCommandTarget.Get());
        }
    }
    return cGZWin::Activate();
}

// 0x5c6d49
bool cTSWinPictureDialog::Teardown()
{
    if (IsActivated()) {
        mPicture = nullptr;
        mTimeout.Stop();
        mPictureButton = nullptr;
        if (mTextEdit) {
            WindowOf(mTextEdit.Get())->Teardown();
            mTextEdit = nullptr;
        }
        for (cRZAutoRefCount<cIGZWinText> *const label : {&mTitle, &mMessage, &mOverflow}) {
            if (!*label) continue;
            (*label)->GetWindow()->Teardown();
            *label = nullptr;
        }
        mUnidentified14c = nullptr;
        mBackground = nullptr;
        if (mCommandTarget) {
            if (cITSUICommandManager *const commands = CommandManager()) {
                commands->UnregisterTarget(mCommandTarget.Get());
            }
            mCommandTarget = nullptr;
        }
    }
    return cGZWin::Teardown();
}

// ---- messages ----

// Part of DoMessage and Activate: the button is enabled only while the caller's check accepts the typed text.
__forceinline void cTSWinPictureDialog::CheckText()
{
    if (!mTextEdit || !mTextValidator) return;
    cRZString text;
    mTextEdit->GetText(text);
    SetWindowEnabled(Self(), mValidatedButton, mTextValidator(&text));
}

// 0x5c5d8a
bool cTSWinPictureDialog::DoMessage(cGZMessage *message)
{
    if (AsWindowMessage(message)->id == cGZWinTextEdit::kNotifyTextChanged) {
        CheckText();
        return true;
    }
    return cGZWin::DoMessage(message);
}

// 0x5c6368
bool cTSWinPictureDialog::OnKeyDown(uint32_t key, uint32_t modifiers)
{
    if (modifiers != 0) return false;
    const auto button = mKeyButtons.find(key);
    if (button == mKeyButtons.end() || !HasChildWithID(button->second)) return false;
    return OnCommand(MsgBox::kCommandButtonClick, button->second);
}

// 0x5c63b1
bool cTSWinPictureDialog::OnFocusGained(ifaces::cIGZWin *previous)
{
    if (mTextEdit) static_cast<ifaces::cIGZWinMgr *>(GetCachedWinMgr())->SetFocus(mTextEdit->GetWindow());
    return cGZWin::OnFocusGained(previous);
}

// 0x5c634b
bool cTSWinPictureDialog::OnCommand(uint32_t commandId, uint32_t buttonId)
{
    return commandId == MsgBox::kCommandButtonClick && PressButton(buttonId);
}

// 0x5c5228: the first press closes the dialog: a dialog in the main window through the input queue, one in another window
// through a message to that window.
bool cTSWinPictureDialog::PressButton(uint32_t buttonId)
{
    if (!HasChildWithID(buttonId)) return false;
    if (++mPressCount == 1) {
        // An input event carries its window as one of its two 32-bit words.
        const uint32_t self = std::bit_cast<uint32_t>(static_cast<cIGZWin *>(this));
        if (GetParent() == GetMainWindow()) {
            mWinMgr->SendInputEvent(kInputEventEndModal, self, buttonId);
        } else {
            mWinMgr->SendWinMessage(GetParent(), kInputEventEndModal, self, buttonId, 0);
        }
    }
    return true;
}

// 0x5c70b3
void __cdecl cTSWinPictureDialog::OnTimeout(void *dialog)
{
    if (auto *const self = static_cast<cTSWinPictureDialog *>(dialog)) {
        self->PostWindowMessage(self->Self(), kMessageCommand, MsgBox::kCommandButtonClick, self->mTimeoutButton, 0);
    }
}

// ---- area and drawing ----

// 0x5c6acd
void cTSWinPictureDialog::SetAreaRect(const int32_t *rect)
{
    if (!(*reinterpret_cast<const cGZRect *>(rect) == *reinterpret_cast<const cGZRect *>(GetAreaPtr()))) {
        cGZWin::SetAreaRect(rect);
    }
}

// 0x5c6af5
void cTSWinPictureDialog::SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    const cGZRect area{left, top, right, bottom};
    if (!(area == *reinterpret_cast<const cGZRect *>(GetAreaPtr()))) cGZWin::SetArea(left, top, right, bottom);
}

// 0x5c63ed
bool cTSWinPictureDialog::Draw()
{
    cIGZDrawContext *const context = GetDrawContext();
    if (mBackground) {
        cGZRect corner = *mBackground->GetBoundsPtr();
        corner.right /= 3;
        corner.bottom /= 3;
        GZWinDraw9SliceImage(context, mBackground.Get(), &corner, reinterpret_cast<const cGZRect *>(mLocalArea), true);
    }
    if (mPicture) {
        Size title;
        MeasureTitle(&title);
        const int32_t top = title.height != 0 ? title.height + 0x1c : 0x14;
        const cGZRect target{kSideMargin, top, kSideMargin + (mPictureSource.right - mPictureSource.left),
                             top + (mPictureSource.bottom - mPictureSource.top)};
        context->SetBlendMode(1);
        context->SetPremultipliedAlpha(0);
        context->DrawTextureStretched(mPicture.Get(), &mPictureSource, &target);
    }
    return true;
}

// ---- layout ----

// 0x5c701b: the size of the title's text, without its margins; zeros for no title or an empty one.
bool cTSWinPictureDialog::MeasureTitle(Size *size)
{
    *size = {};
    if (mTitle && mTitle->GetWindow()->GetCaption()->Strlen() != 0) {
        mTitle->GetWindow()->SetWidth(kTitleWrapWidth);
        mTitle->SizeToText(false, false);
        size->width = mTitle->GetWindow()->GetWidth() - 2 * kTextMargin;
        size->height = mTitle->GetWindow()->GetHeight() - 2 * kTextMargin;
    }
    return true;
}

// 0x5c6e51: gives the buttons their widths and measures their row. Widths a little apart are evened out: from the widest
// down, a button less than kButtonWidthSpread narrower gets the wider one's width, and none stays under kMinButtonWidth.
bool cTSWinPictureDialog::LayoutButtons(Size *size)
{
    GetMainWindow()->GetWidth(); // not used
    *size = {};
    if (mButtons.empty()) return true;

    std::vector<uint32_t> widths(mButtons.size());
    for (size_t i = 0; i < mButtons.size(); ++i) {
        widths[i] = mButtons[i]->GetWindow()->GetWidth() + kButtonPadding;
        size->height = std::max(size->height, mButtons[i]->GetWindow()->GetHeight());
    }

    int32_t rowWidth = 0;
    uint32_t limit = 0xffffffff;
    for (;;) {
        uint32_t widest = 0;
        for (const uint32_t width : widths) {
            if (width < limit) widest = std::max(widest, width);
        }
        if (widest == 0) break;

        limit = std::max(widest, kMinButtonWidth);
        const uint32_t narrowest = widest >= kMinButtonWidth ? widest - kButtonWidthSpread : 0;
        rowWidth = 0;
        for (size_t i = 0; i < widths.size(); ++i) {
            if (widths[i] < limit && widths[i] > narrowest) widths[i] = limit;
            if (i != 0) rowWidth += kButtonGap;
            rowWidth += widths[i];
        }
    }
    size->width = rowWidth;
    for (size_t i = 0; i < mButtons.size(); ++i) mButtons[i]->GetWindow()->SetWidth(widths[i]);
    return true;
}

// 0x7432c8
uint32_t __cdecl ui_text::LongestWordWidth(const cIGZString *text, uint32_t fontId)
{
    const cRZString copy(*text);
    cIGZFont *const font = Font(fontId);
    if (!font) return 0;

    const char *const chars = copy.ToChar();
    const uint32_t length = copy.Strlen();
    uint32_t longest = 0;
    uint32_t start = 0;
    for (uint32_t i = 0; i < length; ++i) {
        const uint8_t c = static_cast<uint8_t>(chars[i]);
        if (c >= 0x80 || std::isspace(c)) {
            if (i > start) longest = std::max(longest, font->GetWidth(chars + start, i - start));
            start = i + 1;
        }
    }
    if (length > start) longest = std::max(longest, font->GetWidth(chars + start, length - start));
    return longest;
}

// 0x5c5790: sizes the dialog to its title, message, picture, text edit and buttons, places them in it and centres it in
// the main window. The message is widened a step at a time until it is no taller than a limit that grows with it.
void cTSWinPictureDialog::Layout()
{
    Size title;
    MeasureTitle(&title);
    int32_t width = kMinWidth;
    if (title.width != 0) width = std::max(width, title.width + 2 * kSideMargin);

    const cRZString message(*mMessage->GetWindow()->GetCaption());
    for (const auto &button : mButtons) button->SetImageResource(mButtonImage.Get());
    Size buttons;
    LayoutButtons(&buttons);
    width = std::max(width, buttons.width + 2 * kSideMargin);

    // The message is at least as wide as the title, its own longest word and the buttons, less the picture beside it.
    uint32_t messageFont = 0;
    mMessage->GetFontID(&messageFont);
    int32_t textWidth = std::max(kMinWidth, title.width);
    textWidth = std::max<uint32_t>(textWidth, ui_text::LongestWordWidth(&message, messageFont) + 8);
    textWidth = std::max<uint32_t>(textWidth, buttons.width);
    int32_t pictureWidth = 0;
    int32_t pictureHeight = 0;
    int32_t textLeft = kSideMargin;
    if (mPicture) {
        pictureWidth = mPictureSource.right - mPictureSource.left;
        pictureHeight = mPictureSource.bottom - mPictureSource.top;
        textWidth = std::max(kMinWidth, textWidth - pictureWidth - kPictureGap);
        textLeft = kSideMargin + pictureWidth + kPictureGap;
    }

    cIGZFont *const font = Font(kMessageFont);
    const int32_t lineHeight = font->GetLineSpacing();
    int32_t tallest = kFirstTextHeight;
    int32_t lines;
    int32_t textHeight;
    for (;;) {
        lines = font->CountLines(message.ToChar(), message.Strlen(), textWidth);
        textHeight = lines * lineHeight;
        if (lines <= 1) {
            textWidth = font->GetWidth(message.ToChar(), message.Strlen()) + 1;
            break;
        }
        if (textHeight <= tallest || textWidth > kWidestText) break;
        textWidth += kTextStep;
        tallest = std::min(tallest + kTextStep, kTallestText);
    }

    int32_t textTop = kTopWithoutTitle;
    if (title.width != 0) {
        mTitle->GetWindow()->MoveTo(kTitleLeft, kTitleTop);
        textTop = title.height + 0x1a;
    }
    int32_t contentHeight = textHeight;
    int32_t linesBeside = 0;
    if (mPicture) {
        contentHeight = std::max(textHeight, pictureHeight);
        linesBeside = (pictureHeight + 4) / lineHeight + 1;
    }
    width = std::max(width, textLeft + textWidth + kSideMargin);

    if (linesBeside > 0 && lines > linesBeside + 2) {
        // The lines beside the picture stay in the message; the rest goes on below, over the dialog's whole width.
        const char *rest = message.ToChar();
        uint32_t remaining = message.Strlen();
        for (int32_t line = 0; line < linesBeside; ++line) {
            const uint32_t taken = font->BreakLine(rest, remaining, textWidth, nullptr, 2);
            if (taken == 0) break;
            rest += taken;
            remaining -= taken;
        }
        const int32_t besideHeight = font->GetLineSpacing() * linesBeside;
        const cRZString beside(message.ToChar(), static_cast<uint32_t>(rest - message.ToChar()));
        mMessage->GetWindow()->SetCaption(&beside);
        const cRZString below(rest, remaining);
        mOverflow->GetWindow()->SetCaption(&below);
        mOverflow->GetWindow()->SetVisible(1);

        const int32_t linesBelow = font->CountLines(rest, remaining, width - 0x39);
        contentHeight = linesBelow * font->GetLineSpacing() + besideHeight;
        mMessage->GetWindow()->SetArea(textLeft - kTextMargin, textTop - kTextMargin, textLeft + textWidth + kTextMargin,
                                       textTop + besideHeight + kTextMargin);
        mOverflow->GetWindow()->SetArea(kTitleLeft, textTop - kTextMargin + besideHeight, width - kTitleLeft,
                                        textTop + contentHeight + kTextMargin);
    } else {
        mMessage->GetWindow()->SetArea(textLeft - kTextMargin, textTop - kTextMargin, textLeft + textWidth + kTextMargin,
                                       textTop + textHeight + kTextMargin);
    }

    int32_t top = std::max<uint32_t>(textTop + contentHeight + 12, 0x76 - buttons.height);
    const int32_t editTop = top;
    if (mTextEdit) top += WindowOf(mTextEdit.Get())->GetHeight() + kTextEditGap;
    int32_t left = (width - buttons.width) / 2;
    for (const auto &button : mButtons) {
        button->GetWindow()->MoveTo(left, top);
        left += button->GetWindow()->GetWidth() + kButtonGap;
    }

    const int32_t height = top + buttons.height + 0xe;
    const cGZRect screen = AreaOf(static_cast<ifaces::cIGZWin *>(mWinMgr->GetMainWindow()));
    const int32_t dialogLeft = (screen.left + screen.right - width) >> 1;
    const int32_t dialogTop = (screen.top + screen.bottom - height) >> 1;
    SetArea(dialogLeft, dialogTop, dialogLeft + width, dialogTop + height);
    if (mTextEdit) {
        WindowOf(mTextEdit.Get())->SetArea(kSideMargin, editTop, width - kSideMargin,
                                           editTop + WindowOf(mTextEdit.Get())->GetHeight());
    }
}

// Part of LayoutAndPlace: the dialog's area with one corner on the anchor's same corner, the corner of the quarter of the
// main window that holds the most of the anchor.
__forceinline cGZRect cTSWinPictureDialog::CornerPlacement()
{
    const cGZRect screen = AreaOf(GetMainWindow());
    const int32_t middleX = (screen.left + screen.right) / 2;
    const int32_t middleY = (screen.top + screen.bottom) / 2;
    const cGZRect area = *reinterpret_cast<const cGZRect *>(GetAreaPtr());

    enum { kNone = -1, kTopLeft, kTopRight, kBottomLeft, kBottomRight, kQuarters };
    cGZRect quarters[kQuarters] = {{0, 0, middleX, middleY},
                                   {middleX, 0, screen.right, middleY},
                                   {0, middleY, middleX, screen.bottom},
                                   {middleX, middleY, screen.right, screen.bottom}};
    int32_t best = kNone;
    int32_t bestSize = 0;
    for (int32_t i = 0; i < kQuarters; ++i) {
        cGZRect &part = quarters[i];
        nGZGraphic4::cDraw2D::Intersect(&part, &mAnchor, &part);
        if (wingrid::IsRectEmpty(part)) continue;
        const int32_t size = (part.right - part.left) * (part.bottom - part.top);
        if (best == kNone || size > bestSize) {
            best = i;
            bestSize = size;
        }
    }

    const bool atRight = best == kTopRight || best == kBottomRight;
    const bool atBottom = best == kBottomLeft || best == kBottomRight;
    const int32_t dx = atRight ? mAnchor.right - area.right : mAnchor.left - area.left;
    const int32_t dy = atBottom ? mAnchor.bottom - area.bottom : mAnchor.top - area.top;
    return {area.left + dx, area.top + dy, area.right + dx, area.bottom + dy};
}

// Part of LayoutAndPlace: the dialog's area, already centred, moved above the anchor or else below it. With room for
// neither it goes to the edge of the main window where the anchor leaves more of it clear.
__forceinline cGZRect cTSWinPictureDialog::AboveOrBelowPlacement()
{
    cGZRect area = *reinterpret_cast<const cGZRect *>(GetAreaPtr());
    const int32_t height = GetHeight();
    const auto bottomEdge = [this] { return AreaOf(GetMainWindow()).bottom - kAnchorGap; };
    if (mAnchor.top - height - 2 * kAnchorGap >= 0) {
        area.top = mAnchor.top - height - kAnchorGap;
    } else if (mAnchor.bottom + kAnchorGap + height < bottomEdge()) {
        area.top = mAnchor.bottom + kAnchorGap;
    } else {
        const float width = static_cast<float>(area.right - area.left);
        const int32_t lowest = bottomEdge();
        const int32_t clearAbove = std::min(height + kAnchorGap, mAnchor.top) - kAnchorGap;
        const int32_t clearBelow = lowest - std::max(lowest - height, mAnchor.bottom);
        const bool above = static_cast<float>(clearAbove) * width > static_cast<float>(clearBelow) * width;
        area.top = above ? kAnchorGap : bottomEdge() - height;
    }
    area.bottom = area.top + height;
    return area;
}

// 0x5c5e1a
void cTSWinPictureDialog::LayoutAndPlace()
{
    mPressCount = 0;
    if (mModeless) SetFlag(kFlagModal, 0);
    Layout();
    if (mPlacement == kPlaceCentered) {
        CenterIn(&AreaOf(GetMainWindow()).left);
    } else if (mPlacement == kPlaceAtCorner) {
        const cGZRect area = CornerPlacement();
        SetAreaRect(&area.left);
    } else if (mPlacement == kPlaceAboveOrBelow) {
        CenterIn(&AreaOf(GetMainWindow()).left);
        const cGZRect area = AboveOrBelowPlacement();
        SetAreaRect(&area.left);
    }
}

// 0x5c6bbe: without an anchor the dialog is centred.
void cTSWinPictureDialog::SetPlacement(uint32_t placement, const cGZRect *anchor)
{
    mPlacement = placement;
    if (anchor) {
        mAnchor = *anchor;
    } else if (placement == kPlaceAtCorner || placement == kPlaceAboveOrBelow) {
        mPlacement = kPlaceCentered;
    }
}

// ---- cITSWinPictureDialog ----

// 0x5c6667
bool cTSWinPictureDialog::GetEditText(uint32_t id, cIGZString *text)
{
    cIGZWinTextEdit *const edit = GetTextEdit(id);
    if (!edit) return false;
    edit->GetText(*text);
    return true;
}

// 0x5c4c18
void cTSWinPictureDialog::AddButton(const cIGZString *label, int32_t buttonId)
{
    cIGZWinCtrlMgr *const controls = GetCachedWinCtrlMgr();
    if (!controls) return;
    cRZAutoRefCount<cIGZWinBtn> button;
    if (!controls->CreateControl(kControlButton, cIGZWinBtn::kIID, button.AsPPVoid())) return;

    button->GetWindow()->SetID(buttonId);
    button->GetWindow()->SetCaption(label);
    button->GetWindow()->SetFlag(kFlagBlended, 1);
    button->SetStyle(cIGZWinBtn::kStyleSizeToFit, 0);
    button->SetColorRGB(0, kTextColor);
    button->SetColorRGB(2, kTextColor);
    button->SetFontID(kButtonFont);
    button->SetSound(2, ts2_rva_10de524);
    int32_t limits[4]; // least width and height, most width and height
    button->GetSizeLimits(limits);
    button->GetWindow()->SetArea(0, 0, limits[0] + kButtonPadding, kButtonHeight);
    InsertChild(Child(button->GetWindow()));
    mButtons.push_back(button);
    if (mCommandTarget) {
        mCommandTarget->CreateCommand(cTSUICommandTargetWindow::kCmdClickWindow, buttonId, nullptr,
                                      cRZString(ButtonCommandName(buttonId)), *label);
    }
}

// 0x5c4e6b
void cTSWinPictureDialog::AddPictureButton(uint32_t buttonId, uint32_t imageId)
{
    if (mPictureButton) return;
    cIGZWinCtrlMgr *const controls = GetCachedWinCtrlMgr();
    if (!controls) return;
    const cRZAutoRefCount<cIGZLegacyImage> image(static_cast<cIGZLegacyImage *>(controls->GetImage(imageId)));
    if (!image) return;
    cRZAutoRefCount<cIGZWinBtn> button;
    if (!controls->CreateControl(kControlButton, cIGZWinBtn::kIID, button.AsPPVoid())) return;

    button->GetWindow()->SetID(buttonId);
    button->SetImageResource(image.Get());
    mPictureButton = button;
    InsertChild(Child(button->GetWindow()));
    if (mCommandTarget) {
        mCommandTarget->CreateCommand(cTSUICommandTargetWindow::kCmdClickWindow, buttonId, nullptr,
                                      cRZString("Click Close Box Button"), cRZString("Close box to close the dialog"));
    }
}

// 0x5c4e5a
void cTSWinPictureDialog::AddCloseBox(uint32_t buttonId)
{
    AddPictureButton(buttonId, kCloseBoxImage);
}

// 0x5c4fda
void cTSWinPictureDialog::AddTextEdit(const cIGZString *initialText, uint32_t id)
{
    if (mTextEdit) return;
    cIGZWinCtrlMgr *const controls = GetCachedWinCtrlMgr();
    if (!controls) return;
    cRZAutoRefCount<cIGZWinTextEdit> edit;
    if (!controls->CreateControl(kControlTextEdit, cIGZWinTextEdit::kIID, edit.AsPPVoid())) return;

    WindowOf(edit.Get())->SetID(id);
    edit->SetText(initialText, false);
    edit->SetMaxText(0x40);
    edit->SetFlagBits(cGZWinTextEdit::kStyleNotifyChange);
    // The text edit reads the window it notifies from its user data, a 32-bit word.
    WindowOf(edit.Get())->SetUserData(std::bit_cast<uint32_t>(static_cast<cIGZWin *>(this)));
    edit->SetGutterX(2);
    edit->SetGutterY(2);
    edit->SetColorRGB(0, kTextColor);
    edit->SetColorRGB(1, 0xffccd6ff);
    edit->SetColorRGB(7, 0xff0000ff);
    edit->SetColorRGB(4, 0xffffffff);
    edit->SetColorRGB(8, kTextColor);
    if (!InsertChild(Child(WindowOf(edit.Get())))) {
        edit->Teardown();
        return;
    }
    mTextEdit = edit;
    if (mCommandTarget) {
        mCommandTarget->CreateCommand(cTSUICommandTargetWindow::kCmdSetText, id, nullptr, cRZString("String"),
                                      *initialText);
    }
}

// 0x5c51a1
void cTSWinPictureDialog::SetTextValidator(DialogTextValidator validator, uint32_t buttonId)
{
    mTextValidator = validator;
    mValidatedButton = buttonId;
}

// 0x5c6b7d
void cTSWinPictureDialog::SetPicture(cIGZBuffer *picture, const cGZRect *source)
{
    mPicture = picture;
    mPictureSource = *source;
}

// 0x5c6b57
void cTSWinPictureDialog::SetWholePicture(cIGZBuffer *picture)
{
    mPicture = picture;
    mPictureSource = *picture->GetBoundsPtr();
}

// 0x5c6bf7
void cTSWinPictureDialog::SetTimeout(uint32_t buttonId, uint32_t delay)
{
    mTimeoutButton = buttonId;
    mTimeoutDelay = delay;
}

// 0x5c6c08
// ORIGINAL-BUG: 0x5c6c20 allows for a missing control manager when it looks up the fonts, and 0x5c6c45 then asks that
// manager for the title's control.
void cTSWinPictureDialog::SetTitle(const cIGZString *title)
{
    cIGZWinCtrlMgr *const controls = GetCachedWinCtrlMgr();
    // Two fonts are looked up and not used: the title's is kTitleFont.
    if (controls && !controls->GetFont(0x28963c70)) controls->GetFont(cGZWinCtrlMgr::kDefaultFont);

    cRZAutoRefCount<cIGZWinText> label;
    if (controls->CreateControl(kControlText, cIGZWinText::kIID, label.AsPPVoid())) {
        label->GetWindow()->SetFlag(kFlagBlended, 1);
        label->SetColorRGB(0, kTextColor);
        mTitle = label;
    }
    if (mTitle) {
        mTitle->GetWindow()->SetID(0xffffffff);
        mTitle->SetCaption(title);
        mTitle->SetStyle(cIGZWinText::kStyleWrap, false);
        mTitle->SetAlignment(0);
        mTitle->SetFill(false);
        mTitle->SetMargins(kTextMargin, kTextMargin);
        mTitle->SizeToText(false, false);
        InsertChild(Child(mTitle->GetWindow()));
        mTitle->SetFontID(kTitleFont);
    }
}

// ---- cIGZWinMsgBox ----

// 0x5c5742
bool cTSWinPictureDialog::InitText(const cIGZString *text, uint32_t style)
{
    const cRZString noCaption;
    return InitTextAndCaption(text, &noCaption, style);
}

// Part of InitTextAndCaption: a button labelled from a string table.
void cTSWinPictureDialog::AddLabelledButton(uint16_t table, uint16_t entry, uint32_t group, uint32_t buttonId)
{
    cTSString label;
    label.Construct(table, entry, group, cTSString::kStringTableType);
    AddButton(label.AsInterface(), buttonId);
}

// 0x5c529a
bool cTSWinPictureDialog::InitTextAndCaption(const cIGZString *text, const cIGZString *caption, uint32_t style)
{
    SetTitle(caption);
    SetMessage(text);
    const auto add = [this](Label label, uint32_t buttonId) {
        AddLabelledButton(kLabelTable, label, kLabelGroup, buttonId);
    };
    switch (static_cast<uint16_t>(style)) {
    case MsgBox::kStyleOK:
        add(kLabelOK, MsgBox::kButtonOK);
        SetKeyForButton(MsgBox::kButtonOK, kKeyEscape);
        break;
    case MsgBox::kStyleOKCancel:
        add(kLabelOK, MsgBox::kButtonOK);
        add(kLabelCancel, MsgBox::kButtonCancel);
        break;
    case MsgBox::kStyleRetryCancel:
        add(kLabelRetry, MsgBox::kButtonRetry);
        add(kLabelCancel, MsgBox::kButtonCancel);
        break;
    case MsgBox::kStyleYesNo:
        add(kLabelYes, MsgBox::kButtonYes);
        add(kLabelNo, MsgBox::kButtonNo);
        SetKeyForButton(MsgBox::kButtonNo, kKeyEscape);
        break;
    case MsgBox::kStyleYesNoCancel:
        add(kLabelYes, MsgBox::kButtonYes);
        add(kLabelNo, MsgBox::kButtonNo);
        add(kLabelCancel, MsgBox::kButtonCancel);
        break;
    case MsgBox::kStyleAbortRetryIgnore:
        add(kLabelAbort, MsgBox::kButtonAbort);
        add(kLabelRetry, MsgBox::kButtonRetry);
        add(kLabelIgnore, MsgBox::kButtonIgnore);
        break;
    case kStyleOtherYesNoCancel:
        AddLabelledButton(kOtherLabelTable, kOtherLabelYes, kOtherLabelGroup, MsgBox::kButtonYes);
        AddLabelledButton(kOtherLabelTable, kOtherLabelNo, kOtherLabelGroup, MsgBox::kButtonNo);
        add(kLabelCancel, MsgBox::kButtonCancel);
        break;
    case kStyleOtherYesNo2Cancel:
        AddLabelledButton(kOtherLabelTable, kOtherLabelYes, kOtherLabelGroup, MsgBox::kButtonYes);
        AddLabelledButton(kOtherLabelTable, kOtherLabelNo2, kOtherLabelGroup, MsgBox::kButtonNo);
        add(kLabelCancel, MsgBox::kButtonCancel);
        break;
    }
    return true;
}

// 0x5c6562: the button that agrees, else the only one.
cIGZWinBtn *cTSWinPictureDialog::GetFirstButton()
{
    cRZAutoRefCount<cIGZWinBtn> button;
    for (const uint32_t id : {MsgBox::kButtonOK, MsgBox::kButtonYes, MsgBox::kButtonAbort, MsgBox::kButtonRetry}) {
        if (GetChildInterfaceRecursive(id, cIGZWinBtn::kIID, button.AsPPVoid())) return button.Get();
    }
    return mButtons.size() == 1 ? mButtons.front().Get() : nullptr;
}

// 0x5c64d7: the button that declines.
cIGZWinBtn *cTSWinPictureDialog::GetLastButton()
{
    cRZAutoRefCount<cIGZWinBtn> button;
    for (const uint32_t id : {MsgBox::kButtonCancel, MsgBox::kButtonNo}) {
        if (GetChildInterfaceRecursive(id, cIGZWinBtn::kIID, button.AsPPVoid())) return button.Get();
    }
    return nullptr;
}

// ---- adapters ----

cTSWinPictureDialog *__fastcall cTSWinPictureDialogAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSWinPictureDialog;
}

void __fastcall cTSWinPictureDialogAdapters::Layout(cTSWinPictureDialog *self, void *)
{
    self->Layout();
}

bool __fastcall cTSWinPictureDialogAdapters::MeasureTitle(cTSWinPictureDialog *self, void *, int32_t *size)
{
    return self->MeasureTitle(reinterpret_cast<cTSWinPictureDialog::Size *>(size));
}

bool __fastcall cTSWinPictureDialogAdapters::LayoutButtons(cTSWinPictureDialog *self, void *, int32_t *size)
{
    return self->LayoutButtons(reinterpret_cast<cTSWinPictureDialog::Size *>(size));
}

void __cdecl cTSWinPictureDialogAdapters::OnTimeout(void *dialog)
{
    cTSWinPictureDialog::OnTimeout(dialog);
}
