// cTSWinProcSimBioPopup (src/ui/cTSWinProcSimBioPopup.h). Built /O1 as the game's.
#include "ui/cTSWinProcSimBioPopup.h"

#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinText.h"
#include "ifaces/cITSCatalogResource.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"
#include "ui/VacationDialogParts.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSMainToolbar.h"

#pragma comment(linker, "/alternatename:_cTSWinProcSimBioPopup_Constructor=??0cTSWinProcSimBioPopup@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcSimBioPopup_Destructor=??1cTSWinProcSimBioPopup@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSimBioPopup_vftable=??_7cTSWinProcSimBioPopup@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSimBioPopup_popup_vftable=??_7cTSWinProcSimBioPopup@@6BcITSWinProcPopup@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSimBioPopup_face_vftable=??_7cTSWinProcSimBioPopup@@6B@")

namespace {

using vacation_ui::TableText;

struct TextId {
    uint16_t mTable, mEntry;
    uint32_t mGroup;
};
constexpr TextId kTitleFormat = {0x83, 0x24, 0x7f96c284}; // takes the Sim's name
constexpr TextId kHumanPrompt = {0x83, 0x25, 0x7f96c284};
constexpr TextId kPetPrompt = {0x97, 5, 0x7f549c7f};
constexpr uint32_t kHumanBody = 1; // cITSPerson::BodyKind

// cGZWinTextEdit::kStyleNotifyFocusGained; 0x780682 takes it off while it sets the text
constexpr uint32_t kNotifyFocusGained = 0x20000;
constexpr uint32_t kTextEnd = 0xffffffff;

} // namespace

cTSWinProcSimBioPopup::cTSWinProcSimBioPopup() {}

cTSWinProcSimBioPopup::~cTSWinProcSimBioPopup() noexcept {}

bool cTSWinProcSimBioPopup::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcSimBioPopup::kIid) return cTSWinProcPopup::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcSimBioPopup *>(this);
    AddRef();
    return true;
}

bool cTSWinProcSimBioPopup::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == kMsgTextChanged) {
        cIGZWinTextEdit *const edit = static_cast<cIGZWinTextEdit *>(message->object);
        if (edit && mPersonInfo && !mShowsPrompt && mPersonInfo->GetCatalogResource()) {
            cRZString text(edit->GetInitialValue());
            rzini::TrimBoth(text);
            mPersonInfo->GetCatalogResource()->SetText(&text);
            if (cITSMainToolbar *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB()))
                toolbar->MarkModified();
        }
        return true;
    }
    if (message->id == kMsgTextFocused) {
        if (cIGZWinTextEdit *const edit = static_cast<cIGZWinTextEdit *>(message->object)) {
            if (mShowsPrompt) {
                const cRZString nothing;
                edit->SetText(&nothing, false);
            }
            mShowsPrompt = false;
        }
        return true;
    }
    return cTSWinProcPopup::DoWinProcMessage(window, message);
}

void cTSWinProcSimBioPopup::OnBeforeShow()
{
    if (!PopupWindow() || !mPersonInfo) return;
    ShowTitle();
    ShowBiography();
    UpdateLayout();
    UnionAvoidRect(PopupWindow()->GetScreenAreaPtr());
}

void cTSWinProcSimBioPopup::ShowTitle()
{
    cRZAutoRefCount<cIGZWinText> title;
    if (!PopupWindow()->GetChildInterface(kTitle, cIGZWinText::kIID, title.AsPPVoid())) return;
    const TableText format(kTitleFormat.mTable, kTitleFormat.mEntry, kTitleFormat.mGroup);
    cRZString name;
    mPersonInfo->CopyCatalogName(&name);
    cRZString text;
    text.Sprintf(format.ToChar(), name.ToChar());
    title->SetCaption(&text);
}

void cTSWinProcSimBioPopup::ShowBiography()
{
    cRZAutoRefCount<cIGZWinTextEdit> edit;
    if (!PopupWindow()->GetChildInterface(kBiography, cIGZWinTextEdit::kIID, edit.AsPPVoid())) return;
    cRZString text;
    mPersonInfo->CopyCatalogText(&text);
    rzini::TrimBoth(text);
    mShowsPrompt = text.IsEmpty();
    if (mShowsPrompt) {
        const TextId &prompt = mPerson->BodyKind() == kHumanBody ? kHumanPrompt : kPetPrompt;
        text.Copy(*TableText(prompt.mTable, prompt.mEntry, prompt.mGroup).AsInterface());
    }
    edit->ClearFlagBits(kNotifyFocusGained);
    edit->SetText(&text, false);
    edit->ScrollToTop();
    edit->SetSelection(0, 0);
    edit->SetInsertIndex(kTextEnd);
    // The popup takes the focus, or the text would have it and the prompt would be gone at once.
    if (PopupWindow()->GetWinMgr()) As<cIGZWinMgr>(PopupWindow()->GetWinMgr())->SetFocus(PopupWindow());
    edit->SetFlagBits(kNotifyFocusGained);
}

void cTSWinProcSimBioPopup::SetPerson(cITSPerson *person)
{
    if (!person) {
        mPersonInfo = nullptr;
        return;
    }
    mPerson = person;
    mPersonInfo = person->GetSimObject()->GetObjectInfo();
}

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcSimBioPopupAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}
uint32_t __fastcall Adapters::GetScriptInstance(Self *self) { return self->Self::GetScriptInstance(); }
void __fastcall Adapters::OnBeforeShow(Self *self) { self->Self::OnBeforeShow(); }
void __fastcall Adapters::SetPerson(cITSWinProcSimBioPopup *face, void *, cITSPerson *person)
{
    static_cast<Self *>(face)->Self::SetPerson(person);
}
