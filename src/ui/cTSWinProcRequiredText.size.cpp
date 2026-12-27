// cTSWinProcRequiredText (src/ui/cTSWinProcRequiredText.h). Built /O1 as the game's.
#include "ui/cTSWinProcRequiredText.h"

#include "game/vtable.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cGZTimerService.h"
#include "gz/cGZWin.h"
#include "gz/cGZWinMgrW32.h"
#include "ifaces/cIGZWin.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZIniFile.h" // rzini::TrimBoth
#include "ts/cTSString.h"
#include "ui/UIQueries.h"
#include "ui/cGZWinGen.h"
#include "ui/cGZWinTextEdit.h"

#include <new>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcRequiredText_vftable=??_7cTSWinProcRequiredText@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcRequiredText_face_vftable=??_7cTSWinProcRequiredText@@6BcITSWinProcRequiredText@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcRequiredText_filter_vftable=??_7cTSWinProcRequiredText@@6BcIGZWinMessageFilter@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcRequiredText_Constructor=??0cTSWinProcRequiredText@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcRequiredText_Destructor=??1cTSWinProcRequiredText@@UAE@XZ")

using Window = ifaces::cIGZWin;

namespace {

// The field's windows: the edit, and the mark beside it as it looks unlit and lit.
constexpr uint32_t kEdit = 1, kUnlitMark = 2, kLitMark = 3;

// The script's properties.
constexpr const char *kOnTimeProperty = "kBlinkOnTime";
constexpr const char *kOffTimeProperty = "kBlinkOffTime";

constexpr uint32_t kCaptionKeyProperty = 0x0b31771a; // a window property: the caption's key in the string tables

constexpr uint32_t kCommandTakeFocus = 0x6d2c773a; // the field's to itself

constexpr uint32_t kNoMaxText = uint32_t(-1), kNoMaxGlyphs = 0;

// A service of the framework, counted while the reference lives.
template <class T, uint32_t kService, uint32_t kIid> cRZAutoRefCount<T> GetService()
{
    cRZAutoRefCount<T> service;
    QueryServiceInto<kService, kIid>(service.AsPPVoid());
    return service;
}
cRZAutoRefCount<cIGZWinMgr> WindowManager()
{
    return GetService<cIGZWinMgr, cGZWinMgrW32::kServiceId, cIGZWinMgr::kIid>();
}
cRZAutoRefCount<cIGZTimerService> TimerService()
{
    return GetService<cIGZTimerService, cGZTimerService::kServiceId, cIGZTimerService::kIid>();
}

} // namespace

cTSWinProcRequiredText::cTSWinProcRequiredText() {}

cTSWinProcRequiredText::~cTSWinProcRequiredText() noexcept {}

cITSWinProcRequiredText *__cdecl cTSWinProcRequiredText::Create()
{
    return new (std::nothrow) cTSWinProcRequiredText;
}

bool cTSWinProcRequiredText::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSWinProcRequiredText::kIid) {
        *ppv = static_cast<cITSWinProcRequiredText *>(this);
        AddRef();
        return true;
    }
    return cRZWinProc4::QueryInterface(riid, ppv);
}

Window *cTSWinProcRequiredText::EditWindow() const { return As<Window>(mEdit->GetWindow()); }

void cTSWinProcRequiredText::LimitText(uint32_t maxText, uint32_t maxGlyphs)
{
    mEdit->SetMaxText(maxText);
    mEdit->SetMaxGlyphs(maxGlyphs);
}

// ---- The window -----------------------------------------------------------------------------------------------------

bool cTSWinProcRequiredText::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;

    mProperties.LoadFromChild(As<::cIGZWin>(mWindow.Get()), mWindow->GetID());
    if (mProperties.Has(kOnTimeProperty)) mOnTime = mProperties.GetNumber(kOnTimeProperty, false);
    if (mProperties.Has(kOffTimeProperty)) mOffTime = mProperties.GetNumber(kOffTimeProperty, false);

    mWindow->GetChildInterfaceRecursive(kEdit, cIGZWinTextEdit::kIID, mEdit.AsPPVoid());
    if (!mEdit) return false;
    mMaxText = uint32_t(mEdit->GetMaxText());
    mMaxGlyphs = uint32_t(mEdit->GetMaxGlyphs());
    LimitText(kNoMaxText, kNoMaxGlyphs);

    // The hint is the caption the script gives the edit: the text of its key, where it has one.
    Window *const edit = EditWindow();
    mHint = *static_cast<cIGZString *>(edit->GetCaption());
    cGZPersistResourceKey captionKey{};
    if (GetWindowKeyProperty(edit, kCaptionKeyProperty, &captionKey)) {
        cTSString caption;
        caption.Construct(captionKey);
        mHint.mString = caption.mString.mString;
        edit->SetCaption(&mHint);
    }

    mEdit->SetFlagBits(cGZWinTextEdit::kStyleNotifyChange);
    mEdit->SetFlagBits(cGZWinTextEdit::kStyleNotifyFocusGained);
    mEdit->SetFlagBits(cGZWinTextEdit::kStyleNotifyFocusLost);
    edit->SetUserData(reinterpret_cast<uint32_t>(mWindow.Get())); // who the edit's messages go to
    edit->AddMessageHook(static_cast<cIGZWinMessageFilter *>(this));
    return true;
}

bool cTSWinProcRequiredText::OnGenMessage6(Window *, WindowMessage *)
{
    mWindow = nullptr;
    mTarget = nullptr;
    if (mEdit) {
        EditWindow()->RemoveMessageHook(static_cast<cIGZWinMessageFilter *>(this));
        mEdit = nullptr;
    }
    mProperties.mProperties.clear();
    return true;
}

bool cTSWinProcRequiredText::DoWinProcMessage(Window *window, WindowMessage *message)
{
    switch (message->id) {
    case cGZWinGen::kPaintMessage:
        if (mWindow) {
            if (mTakesFocus && mEdit) PostTakeFocus();
            Blink();
        }
        break;
    case WindowMessage::kCommand:
        if (uint32_t(message->param1) == kCommandTakeFocus && mEdit) FocusEdit();
        break;
    case cGZWinTextEdit::kNotifyTextChanged: TellTarget(*message, kCommandTextChanged); break;
    case cGZWinTextEdit::kNotifyFocusLost: TellTarget(*message, kCommandFocusLost); break;
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

// The focus is not taken while the window is drawn: a command to itself comes back when that is over.
void cTSWinProcRequiredText::PostTakeFocus()
{
    const cIGZWinMgr::WinMessage message{WindowMessage::kCommand, kCommandTakeFocus, 0, 0};
    WindowManager()->PostWinMessageStruct(As<cIGZUnknown>(mWindow.Get()), &message);
    mTakesFocus = false;
}

void cTSWinProcRequiredText::FocusEdit()
{
    WindowManager()->SetFocus(As<cIGZUnknown>(EditWindow()));
    mEdit->ScrollToTop();
    mEdit->SetSelection(0, mEdit->GetTextLength());
}

// The mark blinks while the field shows its hint, or is empty without being typed into.
void cTSWinProcRequiredText::Blink()
{
    cRZString text;
    GetText(&text);
    const bool focused = mEdit && WindowManager()->GetFocus() == As<cIGZUnknown>(mEdit->GetWindow());

    bool lit = false;
    if (text.IsEmpty() ? !focused : !mHasText) {
        const auto timer = TimerService();
        if (mLastBlink == 0) mLastBlink = timer->GetTime();
        const uint32_t elapsed = timer->GetTime() - mLastBlink;
        auto *const litMark = As<Window>(mWindow->GetChildWindowFromIDRecursive(kLitMark));
        lit = litMark && litMark->IsVisible();
        if (elapsed > (lit ? mOnTime : mOffTime)) {
            mLastBlink = timer->GetTime();
            lit = !lit;
        }
    }
    ShowMark(kUnlitMark, !lit);
    ShowMark(kLitMark, lit);
}

void cTSWinProcRequiredText::ShowMark(uint32_t windowId, bool shown)
{
    auto *const mark = As<Window>(mWindow->GetChildWindowFromIDRecursive(windowId));
    if (!mark || mark->IsFlagSet(cGZWin::kFlagVisible) == shown) return;
    mark->SetFlag(cGZWin::kFlagVisible, shown);
    mark->Invalidate();
}

// Hands a notice of the text edit on.
void cTSWinProcRequiredText::TellTarget(const WindowMessage &notice, uint32_t command)
{
    if (!mEdit || notice.object != mEdit.Get() || !mTarget || !mWindow) return;
    WindowMessage message{WindowMessage::kCommand, int32_t(command), int32_t(mWindow->GetID()),
                          reinterpret_cast<uint32_t>(static_cast<cITSWinProcRequiredText *>(this))};
    mTarget->DoMessage(AsTargetMessage(&message));
}

// ---- cITSWinProcRequiredText ----------------------------------------------------------------------------------------

void cTSWinProcRequiredText::SetBlinkTimes(uint32_t onTime, uint32_t offTime)
{
    mOnTime = onTime;
    mOffTime = offTime;
}

void cTSWinProcRequiredText::ShowHint()
{
    if (!mEdit) return;
    mHasText = false;
    LimitText(kNoMaxText, kNoMaxGlyphs);
    EditWindow()->SetCaption(&mHint);
    mEdit->ScrollToTop();
}

void cTSWinProcRequiredText::GetText(cIGZString *text)
{
    if (mEdit) *text = *static_cast<cIGZString *>(EditWindow()->GetCaption());
}

void cTSWinProcRequiredText::SetText(const cIGZString *text)
{
    if (!mEdit || static_cast<cIGZString *>(EditWindow()->GetCaption())->IsEqual(*text, true)) return;
    LimitText(mMaxText, mMaxGlyphs);
    EditWindow()->SetCaption(const_cast<cIGZString *>(text));
    mHasText = true;
}

bool cTSWinProcRequiredText::QueryEdit(uint32_t riid, void **ppv) { return mEdit && mEdit->QueryInterface(riid, ppv); }

bool cTSWinProcRequiredText::HasText()
{
    return mEdit && mHasText && static_cast<cIGZString *>(EditWindow()->GetCaption())->Strlen() != 0;
}

void cTSWinProcRequiredText::TakeFocus() { mTakesFocus = true; }

// ---- cIGZWinMessageFilter -------------------------------------------------------------------------------------------

bool cTSWinProcRequiredText::FilterMessage(Window *window, WindowMessage *message)
{
    if (!window) return false;
    switch (message->id) {
    case WindowMessage::kFocusLost:
        if (window == EditWindow()) {
            cRZString text(*static_cast<cIGZString *>(window->GetCaption()));
            rzini::TrimBoth(text);
            window->SetCaption(&text);
        }
        break;
    case WindowMessage::kMouseDown:
    case WindowMessage::kKeyDown:
        if (window == EditWindow() && !mHasText) {
            mHasText = true;
            cRZString empty;
            window->SetCaption(&empty);
            LimitText(mMaxText, mMaxGlyphs);
        }
        break;
    }
    return false;
}

// ---- The hooks' entry points ----------------------------------------------------------------------------------------

using Adapters = cTSWinProcRequiredTextAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
void __fastcall Adapters::SetBlinkTimes(Face *face, void *, uint32_t onTime, uint32_t offTime)
{
    static_cast<Self *>(face)->Self::SetBlinkTimes(onTime, offTime);
}
void __fastcall Adapters::ShowHint(Face *face) { static_cast<Self *>(face)->Self::ShowHint(); }
void __fastcall Adapters::GetText(Face *face, void *, cIGZString *text) { static_cast<Self *>(face)->Self::GetText(text); }
void __fastcall Adapters::SetText(Face *face, void *, const cIGZString *text)
{
    static_cast<Self *>(face)->Self::SetText(text);
}
bool __fastcall Adapters::QueryEdit(Face *face, void *, uint32_t riid, void **ppv)
{
    return static_cast<Self *>(face)->Self::QueryEdit(riid, ppv);
}
bool __fastcall Adapters::HasText(Face *face) { return static_cast<Self *>(face)->Self::HasText(); }
void __fastcall Adapters::TakeFocus(Face *face) { static_cast<Self *>(face)->Self::TakeFocus(); }
bool __fastcall Adapters::FilterMessage(cIGZWinMessageFilter *face, void *, Window *window, WindowMessage *message)
{
    return static_cast<Self *>(face)->Self::FilterMessage(window, message);
}
