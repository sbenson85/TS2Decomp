// cTSWinProcMaterialCatalog (src/ui/cTSWinProcMaterialCatalog.h). Built /O1 as the game's.
#include "ui/cTSWinProcMaterialCatalog.h"

#include "cas/cTSMaterialCatalog.h"
#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "ifaces/cITSObjectDefinition.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "ts/cTSCustomContentSupport.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSUserToolUndoManager.h"
#include "ui/BoolSettings.h"
#include "ui/CustomContentService.h"
#include "ui/VacationDialogParts.h" // TableText
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUICommandTargetWindow.h" // SendWindowMessageValues
#include "ui/cTSWinProcMaterialThumbnail.h"

#include <algorithm>
#include <string>

#pragma comment(linker, "/alternatename:_cTSWinProcMaterialCatalog_Constructor=??0cTSWinProcMaterialCatalog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMaterialCatalog_vftable=??_7cTSWinProcMaterialCatalog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMaterialCatalog_grid_vftable=??_7cTSWinProcMaterialCatalog@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMaterialCatalog_msgtarget_vftable=??_7cTSWinProcMaterialCatalog@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMaterialCatalog_catalog_vftable=??_7cTSWinProcMaterialCatalog@@6B@")

namespace {

using vacation_ui::TableText;

// The texts of the question before a material is removed.
constexpr uint32_t kTextGroup = 0x7fa7dc7c;
constexpr uint16_t kTextTable = 0x16;
constexpr uint16_t kRemoveTitle = 0xf;
constexpr uint16_t kInUseText = 0x10;
constexpr uint16_t kRemoveText = 0x11;

// cITSMainToolbar::ShowDialog's flags and answer.
constexpr uint32_t kYesNoDialog = 3;
constexpr uint32_t kNoticeDialog = 0x10000;
constexpr uint32_t kAnswerYes = 0x5301814c;

// cITSModelMaterialEntry::GetMaterialStateFlags.
// UNKNOWN: what the two bits say of a material (the "materialStateFlags" of its resource). 0x7c255b, their only reader
// in the game, never offers a material with the second, and prefers those with the first for an object whose definition
// has kUnidentifiedDefinitionFlag.
constexpr uint32_t kUnidentifiedPreferred = 1;
constexpr uint32_t kUnidentifiedNeverOffered = 2;
constexpr uint32_t kUnidentifiedDefinitionField = 0x66;
constexpr int32_t kUnidentifiedDefinitionFlag = 1;

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

cRZAutoRefCount<cITSWinProcMaterialThumbnail> ThumbnailOf(const cTSWinProcGrid::GridCell &cell)
{
    cRZAutoRefCount<cITSWinProcMaterialThumbnail> thumbnail;
    if (cell.mWinProc) cell.mWinProc->QueryInterface(cITSWinProcMaterialThumbnail::kIID, thumbnail.AsPPVoid());
    return thumbnail;
}

} // namespace

cTSWinProcMaterialCatalog::cTSWinProcMaterialCatalog() {}

cTSWinProcMaterialCatalog::~cTSWinProcMaterialCatalog() noexcept {}

bool cTSWinProcMaterialCatalog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcMaterialCatalog::kIID) return cTSWinProcGrid::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcMaterialCatalog *>(this);
    AddRef();
    return true;
}

// ---- the grid --------------------------------------------------------------------------------------------------------

bool cTSWinProcMaterialCatalog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    for (int layout = 0; layout < 2; ++layout) {
        mRows[layout] = mRowCount;
        mMaxCells[layout] = mRowCount * mColumnCount;
        mThumbMarginX[layout] = 0;
        mThumbMarginY[layout] = 0;
    }
    SetFlags(kFlagAllowHorizontalResizing | kFlagAllowVerticalResizing, false);
    return cTSWinProcGrid::OnGenMessage5(window, message);
}

bool cTSWinProcMaterialCatalog::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mMaterials.clear();
    mObject = nullptr;
    mSelector = nullptr;
    return cTSWinProcGrid::OnGenMessage6(window, message);
}

bool cTSWinProcMaterialCatalog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    switch (message->param1) {
    case cTSWinProcMaterialThumbnail::kCommandClicked:
        Select(static_cast<uint32_t>(message->param2), false);
        return true;
    case cTSWinProcMaterialThumbnail::kCommandPictureRemoved:
        TellOwner(cTSWinProcMaterialThumbnail::kCommandPictureRemoved);
        return true;
    default:
        return cTSWinProcGrid::OnCommand(window, message);
    }
}

bool cTSWinProcMaterialCatalog::OnGridCommand(ifaces::cIGZWin *window, const WindowMessage *message)
{
    if (message->param2 != kRemoveButton) return cTSWinProcGrid::OnGridCommand(window, message);
    const cRZAutoRefCount<cITSModelMaterialEntry> material(GetSelectedMaterial());
    if (material) AskToRemove(material.Get());
    return true;
}

bool cTSWinProcMaterialCatalog::PopulateCell(GridCell *cell, uint32_t index)
{
    if (index >= mMaterials.size()) return false;
    const auto thumbnail = ThumbnailOf(*cell);
    if (!thumbnail) return false;
    thumbnail->SetMaterial(mSelector.Get(), mMaterials[index].Get());
    thumbnail->SetIndex(index);
    thumbnail->SetSelected(index == mSelectedIndex);
    return true;
}

bool cTSWinProcMaterialCatalog::CreateCell(ifaces::cIGZWin *parent, GridCell *cell)
{
    const cRZAutoRefCount<cTSWinProcMaterialThumbnail> thumbnail(new cTSWinProcMaterialThumbnail);
    if (!LoadUIScript(kThumbnailScript, As<cIGZUnknown>(parent), thumbnail.Get(), nullptr, true)) return false;
    cell->mWindow = thumbnail->GetWindow();
    cell->mWinProc = thumbnail.Get();
    return cell->mWindow && cell->mWinProc;
}

void cTSWinProcMaterialCatalog::HideCell(GridCell *cell)
{
    if (cell->mWindow) cell->mWindow->Hide();
    if (const auto thumbnail = ThumbnailOf(*cell)) thumbnail->SetMaterial(nullptr, nullptr);
}

// ---- the catalog -----------------------------------------------------------------------------------------------------

bool cTSWinProcMaterialCatalog::Show()
{
    if (!mWindow) return false;
    mWindow->SetVisible(1);
    return true;
}

bool cTSWinProcMaterialCatalog::Hide()
{
    if (!mWindow) return false;
    mWindow->Hide();
    return true;
}

bool cTSWinProcMaterialCatalog::IsVisible() { return mWindow && mWindow->IsVisible(); }

void cTSWinProcMaterialCatalog::SetSize(uint32_t rows, uint32_t columns)
{
    mRowCount = rows;
    mColumnCount = columns;
}

cITSModelMaterialEntry *cTSWinProcMaterialCatalog::GetMaterialAt(uint32_t index)
{
    return index < mMaterials.size() ? mMaterials[index].Get() : nullptr;
}

cITSModelMaterialEntry *cTSWinProcMaterialCatalog::GetSelectedMaterial()
{
    return mSelectedIndex < mMaterials.size() ? mMaterials[mSelectedIndex].Get() : nullptr;
}

bool cTSWinProcMaterialCatalog::SetObject(cITSObject *object, const cIGZString *modelName, const cIGZString *subsetName)
{
    if (!object) return false;
    mObject = object;
    cITSObjectSelector *const selector = mObject->GetObjectInfo();
    cITSObjectSelector *const master = selector ? selector->GetMaster() : nullptr;
    return master && SetMaterials(master, modelName, subsetName);
}

bool cTSWinProcMaterialCatalog::SetMaterials(cITSObjectSelector *selector, const cIGZString *modelName,
                                             const cIGZString *subsetName)
{
    mMaterials.clear();
    mSelectedIndex = kNoSelection;
    mCurrentPage = 0;
    if (subsetName->Strlen() != 0) {
        mSelector = selector;
        bool allowsCustomContent = true;
        ReadBoolSetting("allowCustomContent", &allowsCustomContent);
        auto *const catalog = CachedService<cITSMaterialCatalog, ts2_rva_10faf7c, cTSMaterialCatalog::kServiceId,
                                            cTSMaterialCatalog::kIid>();
        if (selector && catalog) {
            MaterialList entries{};
            if (modelName->Strlen() != 0) {
                const std::string subset(subsetName->ToChar());
                catalog->GetByName(&entries, modelName->ToChar(), &subset, nullptr);
            } else {
                catalog->GetByGroup(&entries, static_cast<uint32_t>(selector->GetGUID()), nullptr, nullptr, nullptr);
            }
            if (selector->GetDefinition()->GetWordField(kUnidentifiedDefinitionField) & kUnidentifiedDefinitionFlag)
                AddMaterials(entries, subsetName, allowsCustomContent, kUnidentifiedPreferred);
            if (mMaterials.empty()) AddMaterials(entries, subsetName, allowsCustomContent, 0);
            entries.ReleaseAndFree();
        }
    }
    static_cast<cITSWinProcGrid *>(this)->UpdateLayout();
    UpdateRemoveButton();
    return !mMaterials.empty();
}

// Adds the subset's materials of a kind: with kUnidentifiedPreferred or, for 0, without it.
void cTSWinProcMaterialCatalog::AddMaterials(const ServiceRefVector &entries, const cIGZString *subsetName,
                                             bool allowsCustomContent, uint32_t kind)
{
    const CustomContentRef customContent;
    for (void **entry = entries.mFirst; entry != entries.mLast; ++entry) {
        auto *const material = static_cast<cITSModelMaterialEntry *>(*entry);
        if (!material || _stricmp(subsetName->ToChar(), material->GetSubsetName().c_str()) != 0) continue;
        const uint32_t flags = material->GetMaterialStateFlags();
        if ((flags & kUnidentifiedNeverOffered) != 0 || (flags & kUnidentifiedPreferred) != kind) continue;
        if (!allowsCustomContent && customContent && customContent->IsRegistered(material)) continue;
        mMaterials.emplace_back(material);
    }
}

bool cTSWinProcMaterialCatalog::SelectMaterial(cITSModelMaterialEntry *material)
{
    if (!material) return false;
    const auto found = std::find_if(mMaterials.begin(), mMaterials.end(),
                                    [material](const auto &entry) { return entry && entry->MatchesMaterial(material); });
    if (found == mMaterials.end()) return false;
    mSelectedIndex = static_cast<uint32_t>(found - mMaterials.begin());
    if (mVisibleCellCount != 0) SetPage(mSelectedIndex / mVisibleCellCount);
    UpdateRemoveButton();
    return true;
}

// An index past the end selects nothing. `forcePage`: also fill the page anew when it is the one shown.
void cTSWinProcMaterialCatalog::Select(uint32_t index, bool forcePage)
{
    mSelectedIndex = index < mMaterials.size() ? index : kNoSelection;
    const bool hasPage = mVisibleCellCount != 0 && mSelectedIndex != kNoSelection;
    const uint32_t page = hasPage ? mSelectedIndex / mVisibleCellCount : 0;
    if (page != mCurrentPage || forcePage) {
        SetPage(page);
    } else {
        for (uint32_t i = 0; i < mVisibleCellCount; ++i) {
            if (const auto thumbnail = ThumbnailOf(mCells[i])) thumbnail->SetSelected(thumbnail->GetIndex() == mSelectedIndex);
        }
    }
    UpdateRemoveButton();
    TellOwner(kCommandSelectionChanged);
}

void cTSWinProcMaterialCatalog::TellOwner(int32_t command)
{
    if (!mWindow || !mWindow->GetUserData()) return;
    SendWindowMessageValues(reinterpret_cast<ifaces::cIGZWin *>(mWindow->GetUserData()), WindowMessage::kCommand, command,
                            static_cast<int32_t>(mWindow->GetID()), 0);
}

// ---- removing custom materials ---------------------------------------------------------------------------------------

// Shown for a custom material, unless it came in the same package as the object itself.
void cTSWinProcMaterialCatalog::UpdateRemoveButton()
{
    auto *const button = mWindow ? static_cast<ifaces::cIGZWin *>(mWindow->GetChildWindowFromIDRecursive(kRemoveButton)) : nullptr;
    if (!button) return;
    button->Hide();
    cITSModelMaterialEntry *const material = GetSelectedMaterial();
    if (!material) return;
    const CustomContentRef customContent;
    if (!customContent || !customContent->IsRegistered(material)) return;
    bool isInObjectsPackage = false;
    customContent->MaterialInUse(mSelector.Get(), material, &mIsMaterialInUse, &isInObjectsPackage);
    if (!isInObjectsPackage) button->SetVisible(1);
}

void cTSWinProcMaterialCatalog::AskToRemove(cITSModelMaterialEntry *material)
{
    const CustomContentRef customContent;
    if (!customContent) return;
    const TableText title(kTextTable, kRemoveTitle, kTextGroup);
    if (mIsMaterialInUse) {
        const TableText text(kTextTable, kInUseText, kTextGroup);
        Toolbar()->ShowDialog(text.AsInterface(), title.AsInterface(), kNoticeDialog, 0, nullptr);
        return;
    }
    const TableText question(kTextTable, kRemoveText, kTextGroup);
    if (Toolbar()->ShowDialog(question.AsInterface(), title.AsInterface(), kYesNoDialog, 0, nullptr) != kAnswerYes) return;
    if (customContent->RemoveMaterial(material)) ForgetRemoved(material);
}

void cTSWinProcMaterialCatalog::ForgetRemoved(cITSModelMaterialEntry *material)
{
    const auto removed = std::find_if(mMaterials.begin(), mMaterials.end(),
                                      [material](const auto &entry) { return material->MatchesMaterial(entry.Get()); });
    if (removed != mMaterials.end()) mMaterials.erase(removed);
    Select(mSelectedIndex < mMaterials.size() ? mSelectedIndex : mSelectedIndex - 1, true);
    if (cITSUserToolUndoManager *const undo = Toolbar()->GetUndoManager()) undo->ClearAll();
    if (mWindow && mWindow->GetUserData()) {
        WindowMessage message{};
        message.id = kMsgMaterialRemoved;
        message.object = material;
        SendMessageToWindow(reinterpret_cast<ifaces::cIGZWin *>(mWindow->GetUserData()), &message);
    }
}
