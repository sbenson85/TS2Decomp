// cTSWinProcReputationDialog (src/ui/cTSWinProcReputationDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcReputationDialog.h"

#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinText.h"
#include "rz/StaticGetters.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"
#include "ui/VacationDialogParts.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSUICommandManager.h"

#include <cstdio>

#pragma comment(linker, "/alternatename:_cTSWinProcReputationDialog_Constructor=??0cTSWinProcReputationDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcReputationDialog_Destructor=??1cTSWinProcReputationDialog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcReputationDialog_vftable=??_7cTSWinProcReputationDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcReputationDialog_popup_vftable=??_7cTSWinProcReputationDialog@@6BcITSWinProcPopup@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcReputationDialog_face_vftable=??_7cTSWinProcReputationDialog@@6B@")

namespace {

using vacation_ui::TableText;

constexpr uint16_t kTexts = 0x333;
constexpr uint32_t kTextGroup = 0x7f96c284;
constexpr uint16_t kPersonFormat = 3; // takes the Sim's name
// The words for a reputation, from the worst to the best: each entry is the word, a separator and the value its level
// begins at. A level below 0 reaches down from its value, the others 20 up from it.
constexpr uint16_t kFirstLevel = 4;
constexpr int kLevels = 11;
constexpr int32_t kLevelWidth = 20;
constexpr char kLevelSeparator[] = "|";

constexpr int32_t kBestReputation = 100;
constexpr uint32_t kBarOrientation = 1;
constexpr uint32_t kGoodBarStyle = 2;
constexpr uint32_t kBadBarStyle = 3;

void AttachBar(cIGZWin *window, uint32_t control, uint32_t style, cRZAutoRefCount<cITSWinProcFillBar> &bar)
{
    cRZAutoRefCount<cIGZWinGen> host;
    if (!window->GetChildInterfaceRecursive(control, cIGZWinGen::kIID, host.AsPPVoid())) return;
    if (!static_cast<uint8_t>(
            GZCOM()->GetClassObject(cITSWinProcFillBar::kClassId, cITSWinProcFillBar::kIid, bar.AsPPVoid())))
        return;
    bar->SetOrientation(kBarOrientation);
    bar->SetMin(0);
    bar->SetMax(kBestReputation);
    bar->SetLowerLimit(0);
    bar->SetUpperLimit(kBestReputation);
    bar->SetStyle(style);
    host->SetWinProc(bar->AsWinProc());
}

} // namespace

cTSWinProcReputationDialog::cTSWinProcReputationDialog() { mWindowMessages.mIds.insert(kMsgPersonChanged); }

cTSWinProcReputationDialog::~cTSWinProcReputationDialog() noexcept {}

bool cTSWinProcReputationDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcReputationDialog::kIid) return cTSWinProcPopup::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcReputationDialog *>(this);
    AddRef();
    return true;
}

bool cTSWinProcReputationDialog::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id != kMsgPersonChanged) return cTSWinProcPopup::DoWinProcMessage(window, message);
    if (IsWindowVisibleInHierarchy(As<cIGZWin>(window))) Update();
    return true;
}

bool cTSWinProcReputationDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcPopup::OnGenMessage5(window, message)) return false;
    if (window) {
        mWindowMessages.AddNotifications(nullptr, As<cIGZUnknown>(window));
        AttachBar(As<cIGZWin>(window), kGoodBar, kGoodBarStyle, mGoodBar);
        AttachBar(As<cIGZWin>(window), kBadBar, kBadBarStyle, mBadBar);
    }
    return true;
}

bool cTSWinProcReputationDialog::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mWindowMessages.RemoveNotifications(nullptr, As<cIGZUnknown>(window));
    mGoodBar = nullptr;
    mBadBar = nullptr;
    return cTSWinProcPopup::OnGenMessage6(window, message);
}

void cTSWinProcReputationDialog::SetPerson(cITSPerson *person)
{
    if (!person) {
        mPersonInfo = nullptr;
        return;
    }
    mPerson = person;
    mPersonInfo = person->GetSimObject()->GetObjectInfo();
}

void cTSWinProcReputationDialog::Update()
{
    if (!PopupWindow() || !mPersonInfo) return;
    ShowText(kTitleText, 1);
    ShowText(kExplanationText, 2);
    ShowPersonText();
    const int16_t reputation = static_cast<int16_t>(mPerson->GetPersonData(kReputationData, 1));
    ShowLevelText(reputation);
    ShowBars(reputation);
    if (PopupWindow()->GetWinMgr()) As<cIGZWinMgr>(PopupWindow()->GetWinMgr())->SetFocus(PopupWindow());
    UpdateLayout();
    UnionAvoidRect(PopupWindow()->GetScreenAreaPtr());
}

void cTSWinProcReputationDialog::ShowText(uint32_t control, uint16_t entry)
{
    cRZAutoRefCount<cIGZWinText> label;
    if (!PopupWindow()->GetChildInterface(control, cIGZWinText::kIID, label.AsPPVoid())) return;
    label->SetCaption(TableText(kTexts, entry, kTextGroup).AsInterface());
}

void cTSWinProcReputationDialog::ShowPersonText()
{
    cRZAutoRefCount<cIGZWinText> label;
    if (!PopupWindow()->GetChildInterface(kPersonText, cIGZWinText::kIID, label.AsPPVoid())) return;
    const TableText format(kTexts, kPersonFormat, kTextGroup);
    cRZString name;
    mPersonInfo->CopyCatalogName(&name);
    cRZString text;
    text.Sprintf(format.ToChar(), name.ToChar());
    label->SetCaption(&text);
}

void cTSWinProcReputationDialog::ShowLevelText(int16_t reputation)
{
    cRZAutoRefCount<cIGZWinText> label;
    if (!PopupWindow()->GetChildInterface(kLevelText, cIGZWinText::kIID, label.AsPPVoid())) return;
    for (int level = 0; level < kLevels; ++level) {
        const TableText text(kTexts, static_cast<uint16_t>(kFirstLevel + level), kTextGroup);
        cRZString value(text.mString);
        cRZString word;
        rzini::SplitOff(value, kLevelSeparator, word);
        int32_t scanned = 0; // DEVIATION(init): the game leaves it unset for a text without a number
        std::sscanf(value.ToChar(), "%d", &scanned);
        const int16_t start = static_cast<int16_t>(scanned);
        const bool reached = start < 0 ? reputation <= start : reputation < start + kLevelWidth || level == kLevels - 1;
        if (!reached) continue;
        label->SetCaption(&word);
        return;
    }
}

void cTSWinProcReputationDialog::ShowBars(int16_t reputation)
{
    if (!mBadBar || !mGoodBar) return;
    if (reputation > 0) {
        mBadBar->SetValue(0, false, false);
        mGoodBar->SetValue(reputation, false, false);
    } else {
        mGoodBar->SetValue(0, false, false);
        mBadBar->SetValue(-reputation, false, false);
    }
}

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcReputationDialogAdapters;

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
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
uint32_t __fastcall Adapters::GetScriptInstance(Self *self) { return self->Self::GetScriptInstance(); }
void __fastcall Adapters::OnBeforeHide(Self *self) { self->Self::OnBeforeHide(); }
void __fastcall Adapters::SetPerson(cITSWinProcReputationDialog *face, void *, cITSPerson *person)
{
    static_cast<Self *>(face)->Self::SetPerson(person);
}
void __fastcall Adapters::Update(Self *self) { self->Self::Update(); }
