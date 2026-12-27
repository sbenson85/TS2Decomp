// cTSWinProcGoOnHoneymoonDialog (src/ui/cTSWinProcGoOnHoneymoonDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcGoOnHoneymoonDialog.h"

#include "game/vtable.h"
#include "gz/cIGZWin.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cTSBehavior.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeStackElem.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZCmdLine.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ui/DialogPrimitiveParameters.h"
#include "ui/StandaloneDialogParts.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSWinProcVacationCollection.h" // TokenizeRZString

#include <cstdlib>
#include <iterator>

#pragma comment(linker, "/alternatename:_cTSWinProcGoOnHoneymoonDialog_Constructor=??0cTSWinProcGoOnHoneymoonDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcGoOnHoneymoonDialog_Destructor=??1cTSWinProcGoOnHoneymoonDialog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGoOnHoneymoonDialog_vftable=??_7cTSWinProcGoOnHoneymoonDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGoOnHoneymoonDialog_face_vftable=??_7cTSWinProcGoOnHoneymoonDialog@@6BcITSWinProcGoOnHoneymoonDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGoOnHoneymoonDialog_object_dialog_vftable=??_7cTSWinProcGoOnHoneymoonDialog@@6BcITSObjectDialog@@@")

namespace {

using vacation_ui::TableText;

// The durations, among the vacation dialog's texts.
constexpr uint32_t kVacationTextGroup = 0x7fa7dc7c;
constexpr uint16_t kVacationTextTable = 0x258;
constexpr uint16_t kDurationFormatText = 10; // the days and the nights
constexpr uint16_t kDurationCountsText = 11; // the durations on offer
constexpr char kCountDelimiter[] = ",";

constexpr uint16_t kDialogTextTable = 0x12d; // the dialog primitive's private strings
constexpr uint32_t kMarginColumnWidth = 3;

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cITSWinProcGoOnHoneymoonDialog *__cdecl cTSWinProcGoOnHoneymoonDialog::Create()
{
    return new cTSWinProcGoOnHoneymoonDialog;
}

cTSWinProcGoOnHoneymoonDialog::cTSWinProcGoOnHoneymoonDialog() {}

cTSWinProcGoOnHoneymoonDialog::~cTSWinProcGoOnHoneymoonDialog() noexcept {}

bool cTSWinProcGoOnHoneymoonDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cITSObjectDialog::kIID) {
        *ppv = static_cast<cITSObjectDialog *>(this);
    } else if (riid == cITSWinProcGoOnHoneymoonDialog::kIID) {
        *ppv = static_cast<cITSWinProcGoOnHoneymoonDialog *>(this);
    } else {
        return cRZWinProc4::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

// ---- the window's messages -------------------------------------------------------------------------------------------

bool cTSWinProcGoOnHoneymoonDialog::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == WindowMessage::kKeyDown && message->param1 == standalone_dialog::kKeyEscape) return CancelTrip();
    if (message->id == WindowMessage::kFocusGained) return true;
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcGoOnHoneymoonDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mWindow->GetChildInterfaceRecursive(kAcceptButton, cIGZWinBtn::kIID, mAcceptBtn.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kCancelButton, cIGZWinBtn::kIID, mCancelBtn.AsPPVoid());
    if (!mProperties.LoadFromChild(As<cIGZWin>(mWindow.Get()), kPropertyHost)) return true;

    using vacation_ui::LoadPropertyImage;
    LoadPropertyImage(mProperties, "kListBoxScrollbarThumb", mScrollbarThumb);
    LoadPropertyImage(mProperties, "kListBoxScrollbarArrows", mScrollbarArrows);
    LoadPropertyImage(mProperties, "kListBoxScrollbarContainer", mScrollbarContainer);
    mColors.Load(mProperties);
    vacation_ui::LoadListFont(mProperties, mFont);
    mRowHeight = mProperties.GetNumber("kListBoxRowHeight", false);

    if (InitListBox(kDurationList, cITSWinListBox::kIid, mDurationList.AsPPVoid())) {
        mDurationList->AddColumn(kMarginColumnWidth);
        mDurationList->AddColumn(static_cast<uint32_t>(mDurationList->AsIGZWin()->GetWidth()) - kMarginColumnWidth);
        mDurationList->SetColumnAlignment(1, 2);
    }
    FillDurationList();
    return true;
}

bool cTSWinProcGoOnHoneymoonDialog::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mAcceptBtn = nullptr;
    mCancelBtn = nullptr;
    mFont = nullptr;
    mScrollbarContainer = nullptr;
    mScrollbarArrows = nullptr;
    mScrollbarThumb = nullptr;
    return true;
}

bool cTSWinProcGoOnHoneymoonDialog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    return message->param1 == static_cast<int32_t>(standalone_dialog::kCommandButtonClick) &&
           OnButtonClick(window, message);
}

bool cTSWinProcGoOnHoneymoonDialog::OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!window) return false;
    switch (message->param2) {
    case kAcceptButton: return AcceptTrip();
    case kCancelButton: return CancelTrip();
    default: return false;
    }
}

// ---- the dialog ------------------------------------------------------------------------------------------------------

bool cTSWinProcGoOnHoneymoonDialog::AcceptTrip()
{
    if (!mWindow) return false;
    mTarget->SetArgument(0, mDurationList->GetFirstSelectedRowKey());
    standalone_dialog::EndModal(mWindow.Get(), 1);
    mState = kCommandA;
    return true;
}

bool cTSWinProcGoOnHoneymoonDialog::CancelTrip()
{
    if (!standalone_dialog::EndModal(mWindow.Get(), 0)) return false;
    mState = kCommandB;
    return true;
}

bool cTSWinProcGoOnHoneymoonDialog::OnAfterModal()
{
    if (mWindow) mWindow->Teardown();
    return true;
}

bool cTSWinProcGoOnHoneymoonDialog::LoadDialog()
{
    if (!mWindow) vacation_ui::LoadScriptWindow(mScriptInstance, this);
    return static_cast<bool>(mWindow);
}

void cTSWinProcGoOnHoneymoonDialog::SetAcceptEnabled(uint32_t enabled)
{
    if (mAcceptBtn) mAcceptBtn->GetWindow()->SetFlag(standalone_dialog::kFlagEnabled, enabled);
}

bool cTSWinProcGoOnHoneymoonDialog::InitListBox(uint32_t id, uint32_t iid, void **out)
{
    const vacation_ui::ListStyle style{mFont.Get(),
                                       mRowHeight,
                                       mScrollbarArrows.Get(),
                                       mScrollbarContainer.Get(),
                                       mScrollbarThumb.Get(),
                                       mColors.mSelectedRow};
    return vacation_ui::SetUpListBox(mWindow.Get(), id, style, iid, out);
}

void cTSWinProcGoOnHoneymoonDialog::FillDurationList()
{
    const TableText format(kVacationTextTable, kDurationFormatText, kVacationTextGroup);
    const TableText counts(kVacationTextTable, kDurationCountsText, kVacationTextGroup);
    cRZStringVector tokens{nullptr, nullptr, nullptr};
    TokenizeRZString(counts.AsInterface(), nullptr, kCountDelimiter, &tokens);
    const cRZString margin;
    for (int32_t i = 0; i < tokens.Count(); ++i) {
        const auto days = static_cast<int32_t>(std::strtol(tokens.mFirst[i].ToChar(), nullptr, 0));
        cRZString text;
        text.Sprintf(format.ToChar(), days, days - 1);
        mDurationList->AddTextRow(&margin, nullptr, 0, static_cast<uint32_t>(days));
        mDurationList->AddTextCellWithColors(mDurationList->GetRowCount() - 1, &text, mColors.mText, nullptr, 0);
    }
    tokens.Tidy();
    mDurationList->SelectRow(0, true, true, false);
}

// ---- cITSObjectDialog ------------------------------------------------------------------------------------------------

void cTSWinProcGoOnHoneymoonDialog::SetTarget(cTSObject *target)
{
    mState = kIdle;
    mTarget = As<ifaces::cTSObject>(target);
}

cTSObject *cTSWinProcGoOnHoneymoonDialog::GetTarget() { return As<cTSObject>(mTarget); }

void cTSWinProcGoOnHoneymoonDialog::Bind(cITSObjectHandle *object, const void *parameters)
{
    mState = kIdle;
    if (!mTarget || !object) return;
    cITSGlobals *const globals = TSGlobals();
    if (!globals) return;
    if (ifaces::GscObjectTable *const objects = globals->GetObjectTable())
        mStackObject = As<ifaces::cTSObject>(objects->FindObject(object->GetObjectId()));
    for (cRZString &text : mTexts) text.mString.clear();

    ifaces::GscObjectDefTable *const definitions = globals->GetObjectDefTable();
    if (!definitions) return;
    auto *const frame = As<ifaces::cTSTreeStackElem>(object);
    const uint32_t ownerId = As<ifaces::cTSBehavior>(frame->GetOwner())->GetOwner();
    auto *const record = As<cITSObjectSelector>(definitions->FindRecord(ownerId));
    if (!record) return;
    const auto &dialog = *static_cast<const DialogPrimitiveParameters *>(parameters);
    cITSObjectFileRef *source = record->GetSourceFileRef();
    if (dialog.HasFlag(DialogPrimitiveParameters::kTextsFromObjectFile)) {
        source = record->GetFileRef();
    } else if (dialog.HasFlag(DialogPrimitiveParameters::kTextsFromGlobals)) {
        source = As<cITSObjectFileRef>(definitions->GetConstantsSegment());
    }
    if (!source) return;

    const uint32_t group = source->GetGroup();
    const uint16_t entries[] = {dialog.mTitle, dialog.mMessage, dialog.mFirstLabel, dialog.mSecondLabel};
    for (size_t i = 0; i < std::size(entries); ++i)
        mTexts[i].Copy(TableText(kDialogTextTable, entries[i], group).mString);
    for (cRZString &text : mTexts)
        mTarget->ExpandStringTokens(&text, frame->GetStackObjectId(), object, nullptr, nullptr);
}

bool cTSWinProcGoOnHoneymoonDialog::Show()
{
    if (!LoadDialog() || !mWindow || mShowing) {
        mShowing = false;
        return false;
    }
    const bool shown = standalone_dialog::RunPaused(mWindow.Get(), [this](ifaces::cIGZWinMgr *manager) {
        mShowing = true;
        mState = kOpen;
        OnBeforeModal();
        manager->DoModal(mWindow.Get());
        OnAfterModal();
    });
    mShowing = false;
    return shown;
}

void cTSWinProcGoOnHoneymoonDialog::Accept()
{
    CancelTrip();
    mState = kClosed;
}

void cTSWinProcGoOnHoneymoonDialog::MarkClosed() { mState = kClosed; }

cRZString &cTSWinProcGoOnHoneymoonDialog::GetName()
{
    static cRZString name;
    return name;
}
