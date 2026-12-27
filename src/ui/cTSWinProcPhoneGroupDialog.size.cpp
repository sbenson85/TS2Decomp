// cTSWinProcPhoneGroupDialog (src/ui/cTSWinProcPhoneGroupDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcPhoneGroupDialog.h"

#include "gz/cIGZBuffer.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinText.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cITSNeighborManager.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSObject.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinListBox.h"

#include <bit>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPhoneGroupDialog_vftable=??_7cTSWinProcPhoneGroupDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPhoneGroupDialog_face_vftable=??_7cTSWinProcPhoneGroupDialog@@6BcITSWinProcManageGroups@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPhoneGroupDialog_object_vftable=??_7cTSWinProcPhoneGroupDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPhoneGroupDialog_phone_vftable=??_7cTSWinProcPhoneGroupDialog@@6B@")
#pragma comment(linker, "/alternatename:_cTSWinProcPhoneGroupDialog_Constructor=??0cTSWinProcPhoneGroupDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcPhoneGroupDialog_Destructor=??1cTSWinProcPhoneGroupDialog@@UAE@XZ")

namespace {

constexpr uint32_t kPortraitSize = 40;
constexpr uint32_t kRowHeight = kPortraitSize + 2;
constexpr uint32_t kPortraitColumnWidth = kPortraitSize;
constexpr uint32_t kIconColumnWidth = 15;
constexpr uint32_t kNameColumn = 2;

constexpr uint32_t kAnswerArgument = 0; // of the caller: the group's id
constexpr uint32_t kNoGroup = 0;

// The Sim's picture; null when there is none.
void LoadPortrait(uint32_t personDataId, cRZAutoRefCount<cIGZBuffer> &portrait)
{
    const nhood_preview::UIServicesRef services;
    if (!services) return;
    if (auto *const thumbnails = As<cITSUIThumbnailService>(services->GetService3()))
        thumbnails->GetScaledSimThumbnail(personDataId, kPortraitSize, kPortraitSize, cIGZBuffer::kIid,
                                          portrait.AsPPVoid(), true, true);
}

} // namespace

cITSWinProcPhoneGroupDialog *__cdecl cTSWinProcPhoneGroupDialog::Create() { return new cTSWinProcPhoneGroupDialog; }

cTSWinProcPhoneGroupDialog::cTSWinProcPhoneGroupDialog()
{
    mScriptInstance = kPhoneScript;
    mCanSelect = false;
}

cTSWinProcPhoneGroupDialog::~cTSWinProcPhoneGroupDialog() noexcept {}

bool cTSWinProcPhoneGroupDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcPhoneGroupDialog::kIid) return cTSWinProcManageGroups::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcPhoneGroupDialog *>(this);
    AddRef();
    return true;
}

void cTSWinProcPhoneGroupDialog::Bind(cITSObjectHandle *object, const void *parameters)
{
    cTSWinProcManageGroups::Bind(object, parameters);
    if (!mTarget || !object) return;
    cITSGlobals *const globals = TSGlobals();
    if (ifaces::GscObjectTable *const objects = globals ? globals->GetObjectTable() : nullptr)
        mStackObject = As<cTSObject>(objects->FindObject(object->GetObjectId()));
}

bool cTSWinProcPhoneGroupDialog::AcceptGroups()
{
    if (!cTSWinProcManageGroups::AcceptGroups() || !mStackObject) return false;
    if (mTarget) mTarget->SetArgument(kAnswerArgument, kNoGroup);
    TSObjectWordArray *const answer = mStackObject->GetCinematicTarget(0);
    if (!answer) return true;
    answer->clear();
    if (!mGroup) return true;
    ifaces::cITSNeighborManager *const neighbors = TSGlobals()->GetNeighborManager();
    for (const int32_t personDataId : mGroup->GetMembers()) {
        if (auto *const member = As<cITSNeighbor>(neighbors->FindNeighborByKey(static_cast<uint32_t>(personDataId))))
            answer->push_back(static_cast<int16_t>(member->GetId()));
    }
    if (mTarget) mTarget->SetArgument(kAnswerArgument, static_cast<uint32_t>(mGroup->GetId()));
    return true;
}

void cTSWinProcPhoneGroupDialog::SetUpMemberList()
{
    if (!mMemberList) return;
    cIGZWin *const window = mMemberList->AsIGZWin();
    mMemberList->SetRowHeight(kRowHeight);
    mMemberList->SetVisibleRowCount(static_cast<uint32_t>(window->GetHeight()) / mMemberList->GetRowHeight());
    mMemberList->SetSelectedBgColor(mTextColors[0], false);
    mMemberList->SetHoverBgColor(mTextColors[0], false);
    mMemberList->SetNormalBgColor(mTextColors[0], false);
    mMemberList->SetDisabledBgColor(mTextColors[0], false);
    mMemberList->AddColumn(kPortraitColumnWidth);
    mMemberList->AddColumn(kIconColumnWidth);
    mMemberList->AddColumn(static_cast<uint32_t>(window->GetWidth()) - kPortraitColumnWidth - kIconColumnWidth);
    mMemberList->AddSortCriterion(kNameColumn, true, CompareNeighbors);
}

bool cTSWinProcPhoneGroupDialog::AddMemberRow(uint32_t personDataId)
{
    if (!mMemberList) return false;
    cTSUIGroupNeighborInfo *const neighbor = FindNeighbor(personDataId);
    if (!neighbor) return false;
    // The list's sort functions get the dialog back from the cells' data.
    const uint32_t cellData = std::bit_cast<uint32_t>(static_cast<cTSWinProcManageGroups *>(this));
    const cRZString empty;

    cRZAutoRefCount<cIGZBuffer> portrait;
    if (neighbor->GetPersonDataId() != 0) LoadPortrait(neighbor->GetPersonDataId(), portrait);
    if (portrait) {
        mMemberList->AddImageRow(portrait.Get(), cellData, neighbor->GetPersonDataId(), false);
    } else {
        mMemberList->AddTextRow(&empty, nullptr, cellData, neighbor->GetPersonDataId());
    }

    const uint32_t row = mMemberList->GetRowCount() - 1;
    if (mPlayableIcon && !neighbor->IsUnplayable()) {
        mMemberList->AddImageCell(row, mPlayableIcon.Get(), cellData, true);
    } else {
        mMemberList->AddTextCell(row, &empty, nullptr, cellData);
    }

    // They cannot be selected, so they look the same in every state.
    const uint32_t colors[4] = {mTextColors[0], mTextColors[0], mTextColors[0], mTextColors[0]};
    mMemberList->AddTextCellWithColors(row, neighbor->GetFullName(), colors, nullptr, cellData);
    return true;
}

void cTSWinProcPhoneGroupDialog::UpdateCapacityText()
{
    if (mCapacityText) As<ifaces::cIGZWin>(mCapacityText->GetWindow())->Hide();
}
