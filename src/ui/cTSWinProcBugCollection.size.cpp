// cTSWinProcBugCollection (src/ui/cTSWinProcBugCollection.h). Built /O1 as the game's.
#include "ui/cTSWinProcBugCollection.h"

#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZWin.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/PersonOnLot.h"
#include "ts/cITSGlobals.h"
#include "ui/NeighborLookup.h"
#include "ui/StandaloneDialogParts.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSWinProcGradientFillBar.h"

#pragma comment(linker, "/alternatename:_cTSWinProcBugCollection_Constructor=??0cTSWinProcBugCollection@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcBugCollection_Destructor=??1cTSWinProcBugCollection@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcBugCollection_vftable=??_7cTSWinProcBugCollection@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcBugCollection_face_vftable=??_7cTSWinProcBugCollection@@6BcITSWinProcBugCollection@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcBugCollection_object_dialog_vftable=??_7cTSWinProcBugCollection@@6BcITSObjectDialog@@@")

namespace {

using standalone_dialog::kFlagEnabled;
using standalone_dialog::kFlagVisible;
using vacation_ui::TableText;

constexpr uint32_t kTextGroup = 0x7fa7dc7c;
constexpr uint16_t kTextTable = 0xc0;
constexpr uint16_t kCountFormatText = 1; // the bugs found and all there are
constexpr uint16_t kNameFormatText = 2;  // the Sim's name

constexpr uint32_t kFoundBitsData[2] = {0xe2, 0xe3}; // of a Sim's person data

constexpr int32_t kLastPage = cTSWinProcBugCollection::kPageCount - 1;

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cITSWinProcBugCollection *__cdecl cTSWinProcBugCollection::Create() { return new cTSWinProcBugCollection; }

cTSWinProcBugCollection::cTSWinProcBugCollection() {}

cTSWinProcBugCollection::~cTSWinProcBugCollection() noexcept {}

bool cTSWinProcBugCollection::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cITSWinProcBugCollection::kIID) {
        *ppv = static_cast<cITSWinProcBugCollection *>(this);
    } else if (riid == cITSObjectDialog::kIID) {
        *ppv = static_cast<cITSObjectDialog *>(this);
    } else {
        return cRZWinProc4::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

// ---- the window's messages -------------------------------------------------------------------------------------------

bool cTSWinProcBugCollection::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == WindowMessage::kKeyDown && message->param1 == standalone_dialog::kKeyEscape)
        return CancelDialog();
    if (message->id == WindowMessage::kFocusGained) return true;
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcBugCollection::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mWindow->GetChildInterfaceRecursive(kAcceptButton, cIGZWinBtn::kIID, mAcceptBtn.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kPreviousButton, cIGZWinBtn::kIID, mPreviousBtn.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kNextButton, cIGZWinBtn::kIID, mNextBtn.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kNameText, cIGZWinText::kIID, mNameText.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kCountText, cIGZWinText::kIID, mCountText.AsPPVoid());
    for (int32_t page = 0; page < kPageCount; ++page)
        mWindow->GetChildInterfaceRecursive(kFirstPage + page, cIGZWin::kIid, mPages[page].AsPPVoid());
    ShowPage(0);

    mFoundCount = 0;
    for (int32_t bug = 0; bug < kBugCount; ++bug) {
        const bool found = IsFound(bug);
        if (found) ++mFoundCount;
        ShowBug(bug, found);
    }
    ShowTexts();
    CreateCountBar();
    return true;
}

// The original keeps the third page, the texts and the bar.
bool cTSWinProcBugCollection::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mAcceptBtn = nullptr;
    mPreviousBtn = nullptr;
    mNextBtn = nullptr;
    mPages[0] = nullptr;
    mPages[1] = nullptr;
    mFoundCount = 0;
    mFoundBits[0] = 0;
    mFoundBits[1] = 0;
    return true;
}

bool cTSWinProcBugCollection::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    return message->param1 == static_cast<int32_t>(standalone_dialog::kCommandButtonClick) &&
           OnButtonClick(window, message);
}

bool cTSWinProcBugCollection::OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!window) return false;
    switch (message->param2) {
    case kAcceptButton: return AcceptDialog();
    case kPreviousButton: ShowPage(IsPageShown(kLastPage) ? 1 : 0); return true;
    case kNextButton: ShowPage(IsPageShown(0) ? 1 : kLastPage); return true;
    default: return false;
    }
}

// ---- the pages -------------------------------------------------------------------------------------------------------

bool cTSWinProcBugCollection::IsPageShown(int32_t page) const { return mPages[page]->IsFlagSet(kFlagVisible); }

void cTSWinProcBugCollection::ShowPage(int32_t page)
{
    for (int32_t i = 0; i < kPageCount; ++i) mPages[i]->SetFlag(kFlagVisible, i == page);
    mPreviousBtn->GetWindow()->SetFlag(kFlagEnabled, page != 0);
    mNextBtn->GetWindow()->SetFlag(kFlagEnabled, page != kLastPage);
}

// Where the dialog's thirty bugs are among the bits: ten and five in the second word from bit 5 and from bit 0, the
// others in the first word from bit 10 and from bit 0.
bool cTSWinProcBugCollection::IsFound(int32_t bug) const
{
    if (bug < 10) return mFoundBits[1] >> (bug + 5) & 1;
    if (bug < 15) return mFoundBits[0] >> bug & 1;
    if (bug < 20) return mFoundBits[1] >> (bug - 15) & 1;
    return mFoundBits[0] >> (bug - 20) & 1;
}

// The bug's two buttons are on the same page; one of them shows.
void cTSWinProcBugCollection::ShowBug(int32_t bug, bool found)
{
    const uint32_t emptyPlace = 2 * bug + 1;
    const uint32_t picture = 2 * bug + 2;
    int32_t page = 0;
    while (page < kLastPage && !(mPages[page]->HasChildWithID(emptyPlace) && mPages[page]->HasChildWithID(picture)))
        ++page;

    const auto show = [this, page](uint32_t id, bool visible) {
        cRZAutoRefCount<cIGZWinBtn> button;
        mPages[page]->GetChildInterfaceRecursive(id, cIGZWinBtn::kIID, button.AsPPVoid());
        button->GetWindow()->SetFlag(kFlagVisible, visible);
    };
    show(emptyPlace, !found);
    show(picture, found);
}

void cTSWinProcBugCollection::CreateCountBar()
{
    cRZAutoRefCount<cIGZWinGen> window;
    if (!mWindow->GetChildInterfaceRecursive(kCountBar, cIGZWinGen::kIID, window.AsPPVoid())) return;
    GZCOM()->GetClassObject(cITSWinProcFillBar::kClassId, cTSWinProcGradientFillBar::kIid, mCountBar.AsPPVoid());
    if (!mCountBar) return;
    mCountBar->SetOrientation(cITSWinProcFillBar::kHorizontal);
    mCountBar->SetMin(0);
    mCountBar->SetMax(kBugCount);
    mCountBar->SetLowerLimit(0);
    mCountBar->SetUpperLimit(kBugCount);
    mCountBar->SetEditable(false);
    mCountBar->SetHostWindow(mWindow.Get());
    window->SetWinProc(mCountBar->AsWinProc());
    mCountBar->SetValue(mFoundCount, false, false);
    mCountBar->SetChanged(false);
}

void cTSWinProcBugCollection::ShowTexts()
{
    const TableText countFormat(kTextTable, kCountFormatText, kTextGroup);
    const TableText nameFormat(kTextTable, kNameFormatText, kTextGroup);
    cRZString count;
    count.Sprintf(countFormat.ToChar(), mFoundCount, kBugCount);
    cRZString title;
    if (auto *const neighbor = As<ifaces::cITSNeighbor>(NeighborById(mNeighborId))) {
        cRZString name;
        neighbor->GetDisplayName(&name);
        title.Sprintf(nameFormat.ToChar(), name.ToChar());
    } else {
        title.Copy(nameFormat.mString);
    }
    mCountText->SetCaption(&count);
    mNameText->SetCaption(&title);
}

// ---- the dialog ------------------------------------------------------------------------------------------------------

bool cTSWinProcBugCollection::AcceptDialog()
{
    if (!standalone_dialog::EndModal(mWindow.Get(), 1)) return false;
    mState = kCommandA;
    return true;
}

bool cTSWinProcBugCollection::CancelDialog()
{
    if (!standalone_dialog::EndModal(mWindow.Get(), 0)) return false;
    mState = kCommandB;
    return true;
}

bool cTSWinProcBugCollection::LoadDialog()
{
    if (!mWindow) vacation_ui::LoadScriptWindow(mScriptInstance, this);
    return static_cast<bool>(mWindow);
}

// ---- cITSObjectDialog ------------------------------------------------------------------------------------------------

void cTSWinProcBugCollection::SetTarget(cTSObject *target)
{
    mState = kIdle;
    mTarget = As<ifaces::cTSObject>(target);
}

cTSObject *cTSWinProcBugCollection::GetTarget() { return As<cTSObject>(mTarget); }

void cTSWinProcBugCollection::Bind(cITSObjectHandle *object, const void *)
{
    if (!mTarget || !object) return;
    cITSGlobals *const globals = TSGlobals();
    if (!globals || !globals->GetObjectTable()) return;
    mNeighborId = static_cast<int16_t>(mTarget->GetArgument(0));
    LoadFoundBits();
    mTarget->SetArgument(0, 0);
    mState = kIdle;
}

// From the Sim on the lot, or else from their neighbour.
void cTSWinProcBugCollection::LoadFoundBits()
{
    ifaces::cITSPerson *const person = FindPersonOnLot(mNeighborId);
    auto *const neighbor = As<ifaces::cITSNeighbor>(NeighborById(mNeighborId));
    if (person) {
        for (int32_t i = 0; i < 2; ++i)
            mFoundBits[i] = static_cast<uint16_t>(person->GetPersonData(kFoundBitsData[i], 1));
    } else if (neighbor) {
        for (int32_t i = 0; i < 2; ++i) mFoundBits[i] = neighbor->GetAttribute(kFoundBitsData[i]);
    } else {
        mFoundBits[1] = 0; // ORIGINAL-BUG: 0x715717 clears only the second word
    }
}

// mShowing stays set, so a dialog shows once.
bool cTSWinProcBugCollection::Show()
{
    if (!LoadDialog() || !mWindow || mShowing) return false;
    return standalone_dialog::RunPaused(mWindow.Get(), [this](ifaces::cIGZWinMgr *manager) {
        mShowing = true;
        if (mWindow) manager->DoModal(mWindow.Get());
        if (mWindow) mWindow->Teardown();
    });
}

void cTSWinProcBugCollection::Accept()
{
    CancelDialog();
    mState = kClosed;
}

void cTSWinProcBugCollection::MarkClosed() { mState = kClosed; }

cRZString &cTSWinProcBugCollection::GetName()
{
    static cRZString name;
    return name;
}
