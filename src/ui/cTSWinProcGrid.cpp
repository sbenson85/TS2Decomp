// cTSWinProcGrid (src/ui/cTSWinProcGrid.h).
#include "ui/cTSWinProcGrid.h"

#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinGen.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cRZCursorManager.h"
#include "ifaces/cTSWinProcGridThumbnail.h"
#include "misc/UtilitiesC.h"       // GetCachedServiceObjectD
#include "misc/UtilitiesE.h"       // PostWindowMessageWords
#include "rz/StaticGetters2.h"     // GetCachedSingletonB (cITSMainToolbar)
#include "rz/StringKeyParser.h"    // ParseNumber
#include "rz/cRZString.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIPaintingService.h" // ui_image::LoadUIImageResource
#include "ui/cTSUIPropertyTable.h"

#include <cstring>
#include <new>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGrid_vftable=??_7cTSWinProcGrid@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGrid_grid_vftable=??_7cTSWinProcGrid@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGrid_msgtarget_vftable=??_7cTSWinProcGrid@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcGrid_Constructor=??0cTSWinProcGrid@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcGrid_Destructor=??1cTSWinProcGrid@@UAE@XZ")

namespace {

constexpr uint32_t kWinIid = 0x22ba0121;
constexpr uint32_t kThumbnailIid = 0x11670ab9;
constexpr uint32_t kWaitCursorId = 0xf;
constexpr uint32_t kFlagVisible = 1;
constexpr uint32_t kFlagEnabled = 2;
constexpr uint32_t kFlagBlended = 4;

constexpr uint32_t kPropRootId = 0x3000;
constexpr uint32_t kOverlayWinId = 0x4000;

// Control IDs for the standard (0x1000/0x2000) and alternate (0x3300/0x5500) layouts.
constexpr uint32_t kStdCollapsedBase = 0x1000;
constexpr uint32_t kStdExpandedBase = 0x2000;
constexpr uint32_t kAltCollapsedBase = 0x3300;
constexpr uint32_t kAltExpandedBase = 0x5500;

constexpr uint32_t kCtrlContainer = 0x0;
constexpr uint32_t kCtrlLeftBg = 0x1;
constexpr uint32_t kCtrlMidBg = 0x2;
constexpr uint32_t kCtrlRightBg = 0x3;
constexpr uint32_t kCtrlPrevBtn = 0x4;
constexpr uint32_t kCtrlNextBtn = 0x5;
constexpr uint32_t kCtrlThumbArea = 0x6;
constexpr uint32_t kCtrlHeader = 0x7;
constexpr uint32_t kCtrlScrollbar = 0x8;
constexpr uint32_t kCtrlExpandBtn = 0x9;
constexpr uint32_t kCtrlCorner = 0xa;

ifaces::cIGZWin *AsWin(void *p) { return static_cast<ifaces::cIGZWin *>(p); }
ifaces::cIGZWinMgr *WinMgr() { return static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD()); }

ifaces::cIGZWin *FindChild(ifaces::cIGZWin *root, uint32_t id)
{
    return AsWin(root->GetChildWindowFromIDRecursive(id));
}

// Visitor callback matching 0x74499a: parses "key=value" captions into a cTSUIPropertyTable.
bool __cdecl VisitPropertyChild(void *, uint32_t, void *childObj, void *context)
{
    if (childObj == nullptr || context == nullptr) return false;
    auto *const table = static_cast<cTSUIPropertyTable *>(context);
    auto *const child = AsWin(childObj);
    cRZString text(*static_cast<const cIGZString *>(child->GetCaption()));
    if (text.mString.find("=") < text.Strlen()) {
        cRZString key;
        text.SplitAt('=', key);
        table->SetProperty(key.ToChar(), text.ToChar());
    }
    return true;
}

// Mirrors 0x744e87 -> 0x744e65: loads child properties under `childId` into `table`.
bool LoadPropertyTableFromChild(cTSUIPropertyTable &table, ifaces::cIGZWin *root, uint32_t childId)
{
    if (root == nullptr) return false;
    ifaces::cIGZWin *const holder = FindChild(root, childId);
    if (holder == nullptr) return false;
    return holder->VisitChildren(kWinIid, reinterpret_cast<void *>(&VisitPropertyChild), &table);
}

// Mirrors 0x744cd6: looks up `key` in `table`.
const char *FindPropertyValue(const cTSUIPropertyTable &table, const char *key)
{
    if (key == nullptr) return nullptr;
    auto it = table.mProperties.find(key);
    if (it == table.mProperties.end()) return nullptr;
    return it->second.ToChar();
}

// Mirrors 0x744ac0: parses a numeric property into `*out`.
bool ReadPropertyUint(const cTSUIPropertyTable &table, const char *key, uint32_t *out)
{
    const char *const text = FindPropertyValue(table, key);
    if (text == nullptr) return false;
    *out = StringKeyParser::ParseNumber(text);
    return true;
}

bool ReadPropertyInt(const cTSUIPropertyTable &table, const char *key, int32_t *out)
{
    uint32_t val = 0;
    if (!ReadPropertyUint(table, key, &val)) return false;
    *out = static_cast<int32_t>(val);
    return true;
}

// Mirrors 0x744b39: parses a case-insensitive "true" boolean property into `*out`.
bool ReadPropertyBool(const cTSUIPropertyTable &table, const char *key, bool *out)
{
    const char *const text = FindPropertyValue(table, key);
    if (text == nullptr) return false;
    *out = _stricmp(text, "true") == 0;
    return true;
}

} // namespace

// 0x74644d: initializes members and containers (DEVIATION(init): default-initializes mCellWidth, mCellHeight, and the
// seven MarginPair arrays that the original ctor leaves untouched).
cTSWinProcGrid::cTSWinProcGrid()
{
    mFlags = kDefaultFlags;
}

// 0x74668e: members and containers destroy automatically in reverse order, then cRZWinProc4.
cTSWinProcGrid::~cTSWinProcGrid() noexcept
{
}

bool cTSWinProcGrid::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSWinProcGrid::kIID) {
        *ppv = static_cast<cITSWinProcGrid *>(this);
        AddRef();
        return true;
    }
    if (riid == cIGZMessageTarget::kIid) {
        *ppv = static_cast<cIGZMessageTarget *>(this);
        AddRef();
        return true;
    }
    return cRZWinProc4::QueryInterface(riid, ppv);
}

// slot 3, 0x746d79
bool cTSWinProcGrid::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == kMsgScrollbarChanged) {
        cIGZWinScrollbar2 *const sb = mScrollbar[mExpanded].Get();
        if (sb != nullptr) {
            int32_t value = sb->Value();
            if (HasFlags(kFlagReverseScrollbar, false)) {
                int32_t maxVal = 0;
                if (sb->GetMaxValue(&maxVal)) value = maxVal - 1 - value;
            }
            SetPage(static_cast<uint32_t>(value));
        }
        return true;
    }
    if (message->id == kMsgItemSelected) {
        if (OnItemSelected(window, message)) {
            const uint32_t itemId = static_cast<uint32_t>(message->param1);
            ifaces::cIGZWin *const win = mWindow.Get();
            const bool selected = IsItemSelected(itemId);
            const uint32_t winId = win->GetID();
            auto *const parent = static_cast<::cIGZWin *>(win->GetParent());
            PostWindowMessageWords(parent, kMsgSelectionChanged, itemId, selected ? 1u : 0u, winId);
        }
        return true;
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

// slot 6, 0x74892f
bool cTSWinProcGrid::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow.Assign(window);
    if (!mWindow) return false;

    cTSUIPropertyTable props;
    if (LoadPropertyTableFromChild(props, mWindow.Get(), kPropRootId)) {
        ReadPropertyUint(props, "kExpandedRows", &mRows[1]);
        ReadPropertyUint(props, "kCollapsedRows", &mRows[0]);
        if (ReadPropertyUint(props, "kExpandedColumns", &mMaxCells[1])) mMaxCells[1] *= mRows[1];
        if (ReadPropertyUint(props, "kCollapsedColumns", &mMaxCells[0])) mMaxCells[0] *= mRows[0];
        ReadPropertyInt(props, "kExpandedThumbMarginX", &mThumbMarginX[1]);
        ReadPropertyInt(props, "kCollapsedThumbMarginX", &mThumbMarginX[0]);
        ReadPropertyInt(props, "kExpandedThumbMarginY", &mThumbMarginY[1]);
        ReadPropertyInt(props, "kCollapsedThumbMarginY", &mThumbMarginY[0]);

        bool flag = true;
        if (ReadPropertyBool(props, "kAllowHorizontalResizing", &flag)) SetFlags(kFlagAllowHorizontalResizing, flag);
        if (ReadPropertyBool(props, "kAllowVerticalResizing", &flag)) SetFlags(kFlagAllowVerticalResizing, flag);
        if (ReadPropertyBool(props, "kIgnoreKeyModsOnSelection", &flag)) {
            SetFlags(kFlagIgnoreKeyModsOnSelection, flag);
        }
        ReadPropertyUint(props, "kThumbnailScriptID", &mThumbnailScriptId);
    }

    BindStandardControls();
    mOverlayWin.Assign(FindChild(mWindow.Get(), kOverlayWinId));
    SetFlags(kFlagAlternateControls, false);
    SetExpanded(0, false);
    return true;
}

// slot 7, 0x748c31
bool cTSWinProcGrid::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    for (size_t i = 0; i < mCells.size(); ++i) {
        DestroyCell(&mCells[i]);
    }
    mCells.clear();
    mActiveCommands.clear();
    mSelectedIds.clear();
    mWindow.Assign(nullptr);
    return true;
}

// slot 13, 0x748b8a
bool cTSWinProcGrid::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 != static_cast<int32_t>(kCommandGrid)) return false;
    const uint32_t cmdId = static_cast<uint32_t>(message->param2);
    auto it = mActiveCommands.find(cmdId);
    if (it != mActiveCommands.end() && it->second) return false;
    mActiveCommands[cmdId] = true;
    const bool handled = OnGridCommand(window, message);
    mActiveCommands[cmdId] = false;
    return handled;
}

// slot 26, 0x7479f0
void cTSWinProcGrid::SetPage(uint32_t page)
{
    if (!mWindow) return;
    auto *const cursorMgr = static_cast<ifaces::cRZCursorManager *>(WinMgr()->GetCursorManager());
    cursorMgr->PushAutoCursor(kWaitCursorId);

    const uint32_t itemCount = GetItemCount();
    uint32_t step = mScrollStep;
    if (step == 0) step = mVisibleCellCount;

    uint32_t startIndex = step * page;
    while (startIndex != 0 && startIndex >= itemCount) {
        --page;
        startIndex -= step;
    }

    uint32_t itemIdx = startIndex;
    for (uint32_t i = 0; i < mVisibleCellCount; ++i, ++itemIdx) {
        GridCell *const cell = &mCells[i];
        if (itemIdx < itemCount && PopulateCell(cell, itemIdx)) {
            SyncCellSelection(cell);
            ShowCell(cell);
        } else {
            HideCell(cell);
        }
    }

    if (mPrevBtn[mExpanded]) {
        const uint32_t canPrev = page != 0 ? 1u : 0u;
        mPrevBtn[mExpanded]->SetFlag(kFlagEnabled, canPrev);
        if (HasFlags(kFlagHideDisabledNavButtons, false)) {
            mPrevBtn[mExpanded]->SetFlag(kFlagVisible, canPrev);
        }
    }

    if (mNextBtn[mExpanded]) {
        const uint32_t canNext = (startIndex + mVisibleCellCount < itemCount) ? 1u : 0u;
        mNextBtn[mExpanded]->SetFlag(kFlagEnabled, canNext);
        if (HasFlags(kFlagHideDisabledNavButtons, false)) {
            mNextBtn[mExpanded]->SetFlag(kFlagVisible, canNext);
        }
    }

    cIGZWinScrollbar2 *const sb = mScrollbar[mExpanded].Get();
    if (sb != nullptr) {
        uint32_t pageCount = 1;
        bool validRange = false;
        if (mVisibleCellCount == 0) {
            validRange = true;
        } else if (itemCount != 0 && itemCount >= mVisibleCellCount) {
            const uint32_t excess = itemCount - mVisibleCellCount;
            const uint32_t q = excess / step;
            pageCount = (excess % step == 0) ? (q + 1) : (q + 2);
            validRange = true;
        }

        if (validRange && pageCount > 1) {
            const uint32_t sbValue = HasFlags(kFlagReverseScrollbar, false) ? (pageCount - page - 1) : page;
            sb->SetMinValue(0, false);
            mScrollbar[mExpanded]->SetMaxValue(static_cast<int32_t>(pageCount), false);
            mScrollbar[mExpanded]->SetVisibleRange(1, false);
            mScrollbar[mExpanded]->SetValue(static_cast<int32_t>(sbValue), false);
            AsWin(mScrollbar[mExpanded]->GetWindow())->SetFlag(kFlagEnabled, 1);
            if (HasFlags(kFlagHideDisabledScrollbar, false)) {
                AsWin(mScrollbar[mExpanded]->GetWindow())->SetVisible(1);
            }
        } else {
            sb->SetMinValue(0, false);
            mScrollbar[mExpanded]->SetMaxValue(0, false);
            mScrollbar[mExpanded]->SetVisibleRange(0, false);
            mScrollbar[mExpanded]->SetValue(0, false);
            AsWin(mScrollbar[mExpanded]->GetWindow())->SetFlag(kFlagEnabled, 0);
            if (HasFlags(kFlagHideDisabledScrollbar, false)) {
                AsWin(mScrollbar[mExpanded]->GetWindow())->Hide();
            }
        }
    }

    mCurrentPage = page;
    SyncAllCellSelections();
    static_cast<ifaces::cRZCursorManager *>(WinMgr()->GetCursorManager())->PopAutoCursor();
}

// slot 29, 0x746d50
void cTSWinProcGrid::DestroyCell(GridCell *cell)
{
    ifaces::cIGZWin *const win = cell->mWindow.Get();
    if (win != nullptr && win->GetParent() != nullptr) {
        AsWin(win->GetParent())->DestroyWindow(win);
    }
}

// slot 30, 0x747fb5
void cTSWinProcGrid::SetCellIndex(GridCell *cell, uint32_t index)
{
    ifaces::cIGZWin *const win = cell->mWindow.Get();
    if (win != nullptr) win->SetID(index);
}

// slot 32, 0x746c39
bool cTSWinProcGrid::IsValidItemId(uint32_t itemId)
{
    return itemId < GetItemCount();
}

// slot 33, 0x746f3d
int32_t cTSWinProcGrid::GetAvailableWidth()
{
    if (HasFlags(kFlagAllowHorizontalResizing, false)) {
        if (WinMgr() != nullptr && mWindow) {
            ifaces::cIGZWin *const mainWin = AsWin(WinMgr()->GetMainWindow());
            if (mainWin != nullptr) {
                const int32_t *const area = mWindow->GetScreenAreaPtr();
                return mainWin->GetWidth() - area[0];
            }
        }
    } else if (mWindow) {
        return mWindow->GetWidth();
    }
    return 0;
}

// slot 34, folded 0x7486ac (never hooked)
void cTSWinProcGrid::ShowCell(GridCell *cell)
{
    if (cell->mWindow) cell->mWindow->SetVisible(1);
}

// slot 35, folded 0x74704a (never hooked)
void cTSWinProcGrid::HideCell(GridCell *cell)
{
    if (cell->mWindow) cell->mWindow->Hide();
}

// slot 36, 0x7470d4
void cTSWinProcGrid::PrevPage()
{
    if (mCurrentPage != 0) SetPage(mCurrentPage - 1);
}

// slot 37, 0x7470e3
void cTSWinProcGrid::NextPage()
{
    const uint32_t nextPage = mCurrentPage + 1;
    if (mVisibleCellCount * nextPage < GetItemCount()) SetPage(nextPage);
}

// slot 38, 0x746819
void cTSWinProcGrid::ResetAndRefresh(bool rebuildLayout)
{
    mCurrentPage = 0;
    ClearSelection();
    if (rebuildLayout) UpdateLayout();
}

// slot 39, 0x748af4
bool cTSWinProcGrid::OnGridCommand(ifaces::cIGZWin *, const WindowMessage *message)
{
    switch (static_cast<uint32_t>(message->param2)) {
    case kStdCollapsedBase + kCtrlPrevBtn:
    case kStdExpandedBase + kCtrlPrevBtn:
    case kAltCollapsedBase + kCtrlPrevBtn:
    case kAltExpandedBase + kCtrlPrevBtn:
        SetPage(mCurrentPage - 1);
        return true;
    case kStdCollapsedBase + kCtrlNextBtn:
    case kStdExpandedBase + kCtrlNextBtn:
    case kAltCollapsedBase + kCtrlNextBtn:
    case kAltExpandedBase + kCtrlNextBtn:
        SetPage(mCurrentPage + 1);
        return true;
    case kStdCollapsedBase + kCtrlExpandBtn:
    case kAltCollapsedBase + kCtrlExpandBtn:
        SetExpanded(1, true);
        UpdateLayout();
        return true;
    case kStdExpandedBase + kCtrlExpandBtn:
    case kAltExpandedBase + kCtrlExpandBtn:
        SetExpanded(0, true);
        UpdateLayout();
        return true;
    default:
        return false;
    }
}

// slot 40, 0x748c8f
bool cTSWinProcGrid::OnItemSelected(ifaces::cIGZWin *, const WindowMessage *message)
{
    const uint32_t itemId = static_cast<uint32_t>(message->param1);
    const uint32_t keyMods = HasFlags(kFlagIgnoreKeyModsOnSelection, false) ? 0u : static_cast<uint32_t>(message->param2);
    const bool wasSelected = IsItemSelected(itemId);
    const uint8_t mode = GetSelectionMode();
    switch (mode) {
    case 0:
        ClearSelection();
        break;
    case 1:
        SetItemSelected(itemId, (keyMods & 2u) != 0 ? !wasSelected : true, false, false);
        break;
    case 2: {
        const bool ctrlHeld = (keyMods & 2u) != 0;
        SetItemSelected(itemId, ctrlHeld ? !wasSelected : true, ctrlHeld, false);
        break;
    }
    case 3:
        SetItemSelected(itemId, !wasSelected, true, false);
        break;
    default:
        break;
    }
    return IsItemSelected(itemId) != wasSelected;
}

// slot 42, 0x74703e
uint32_t cTSWinProcGrid::GetScrollbarTrackImageId() { return kDefaultTrackImageId; }

// slot 43, 0x747044
uint32_t cTSWinProcGrid::GetScrollbarThumbImageId() { return kDefaultThumbImageId; }

// slot 44, 0x7467e0
void cTSWinProcGrid::SetExpandButtonVisible(bool visible)
{
    SetFlags(kFlagHideExpandButton, !visible);
}

// slot 45, 0x747ecc
void cTSWinProcGrid::SetExpanded(uint32_t expanded, bool savePreference)
{
    mExpanded = expanded;
    if (savePreference) mPreferredExpanded = expanded;

    if (mContainerWin[0]) mContainerWin[0]->SetFlag(kFlagVisible, expanded == 0 ? 1u : 0u);
    if (mContainerWin[1]) mContainerWin[1]->SetFlag(kFlagVisible, expanded == 1 ? 1u : 0u);

    if (mHeaderWin[0]) {
        void *const parent = mHeaderWin[0]->GetParent();
        if (expanded == 1) {
            if (parent != nullptr) {
                mHeaderParent[0].Assign(AsWin(mHeaderWin[0]->GetParent()));
                mHeaderParent[0]->RemoveChild(mHeaderWin[0].Get());
            }
        } else if (parent == nullptr && mHeaderParent[0]) {
            mHeaderParent[0]->InsertChild(mHeaderWin[0].Get());
        }
    }

    if (mHeaderWin[1]) {
        void *const parent = mHeaderWin[1]->GetParent();
        if (expanded == 0) {
            if (parent != nullptr) {
                mHeaderParent[1].Assign(AsWin(mHeaderWin[1]->GetParent()));
                mHeaderParent[1]->RemoveChild(mHeaderWin[1].Get());
            }
        } else if (parent == nullptr && mHeaderParent[1]) {
            mHeaderParent[1]->InsertChild(mHeaderWin[1].Get());
        }
    }
}

// cITSWinProcGrid slot 3, 0x747151
void cTSWinProcGrid::UpdateLayout()
{
    if (!mWindow) return;

    PruneInvalidSelections();

    const bool wantAlt = IsAlternateToolbarMode();
    if (wantAlt != HasFlags(kFlagAlternateControls, false)) {
        if (mHeaderWin[0] && mHeaderWin[0]->GetParent() == nullptr && mHeaderParent[0]) {
            mHeaderParent[0]->InsertChild(mHeaderWin[0].Get());
        }
        if (mHeaderWin[1] && mHeaderWin[1]->GetParent() == nullptr && mHeaderParent[1]) {
            mHeaderParent[1]->InsertChild(mHeaderWin[1].Get());
        }
        const bool bound = wantAlt ? BindAlternateControls() : BindStandardControls();
        if (bound) {
            SetFlags(kFlagAlternateControls, wantAlt);
            SetExpanded(mPreferredExpanded, false);
        }
    }

    const int32_t oldWidth = mWindow->GetWidth();
    const int32_t oldHeight = mWindow->GetHeight();
    const uint32_t itemCount = GetItemCount();

    uint32_t cellCount = ComputeVisibleCellCount(0);
    UpdateExpandButton(itemCount > cellCount);
    if (mExpanded != 0) cellCount = ComputeVisibleCellCount(mExpanded);

    if (mCells.size() < cellCount) {
        const size_t needed = cellCount - mCells.size();
        for (size_t i = 0; i < needed; ++i) {
            GridCell cell;
            if (CreateCell(mWindow.Get(), &cell)) mCells.push_back(cell);
        }
    }

    for (size_t i = 0; i < mCells.size(); ++i) {
        HideCell(&mCells[i]);
    }

    const uint32_t rows = mRows[mExpanded];
    const uint32_t cols = cellCount / rows;
    mVisibleCellCount = cellCount;

    uint32_t centerOffsetX = 0;
    if (!HasFlags(kFlagAllowHorizontalResizing, false)) {
        const int32_t gridSpan = (mCellWidth + mThumbMarginX[mExpanded]) * static_cast<int32_t>(cols) - mThumbMarginX[mExpanded];
        const int32_t availWidth = GetAvailableWidth();
        const int32_t leftover = (availWidth - mGridMargins[mExpanded].second - mGridMargins[mExpanded].first) - gridSpan;
        centerOffsetX = static_cast<uint32_t>(leftover) >> 1;
    }

    int32_t curX = mGridOrigin[mExpanded].first + static_cast<int32_t>(centerOffsetX);
    int32_t curY = mGridOrigin[mExpanded].second;

    if (mThumbArea[mExpanded]) {
        if (HasFlags(kFlagResizeThumbArea, false)) {
            int32_t rect[4];
            rect[0] = curX;
            rect[1] = curY;
            rect[2] = curX + (mCellWidth + mThumbMarginX[mExpanded]) * static_cast<int32_t>(cols) - mThumbMarginX[mExpanded];
            rect[3] = curY + (mCellHeight + mThumbMarginY[mExpanded]) * static_cast<int32_t>(mRows[mExpanded]) - mThumbMarginY[mExpanded];
            mThumbArea[mExpanded]->SetAreaRect(rect);
        }
        mThumbArea[mExpanded]->Hide();
    }

    if (HasFlags(kFlagBottomToTop, false)) {
        const int32_t startY = curY + (mCellHeight + mThumbMarginY[mExpanded]) * static_cast<int32_t>(mVisibleCellCount - 1);
        curY = startY;
        for (uint32_t idx = 1; idx <= mVisibleCellCount; ++idx) {
            GridCell *const cell = &mCells[idx - 1];
            ifaces::cIGZWin *const cellWin = cell->mWindow.Get();
            if (cellWin != nullptr) {
                SetCellIndex(cell, idx - 1);
                cellWin->MoveTo(curX, curY);
                if (HasFlags(kFlagRowMajor, false)) {
                    if (idx == cols || idx % cols == 0) {
                        curY -= cellWin->GetHeight() + mThumbMarginY[mExpanded];
                        curX = mGridOrigin[mExpanded].first + static_cast<int32_t>(centerOffsetX);
                    } else {
                        curX += cellWin->GetWidth() + mThumbMarginX[mExpanded];
                    }
                } else {
                    const uint32_t r = mRows[mExpanded];
                    if (idx == r || idx % r == 0) {
                        curY = startY;
                        curX += cellWin->GetWidth() + mThumbMarginX[mExpanded];
                    } else {
                        curY -= cellWin->GetHeight() + mThumbMarginY[mExpanded];
                    }
                }
            }
        }
    } else {
        for (uint32_t idx = 1; idx <= mVisibleCellCount; ++idx) {
            GridCell *const cell = &mCells[idx - 1];
            ifaces::cIGZWin *const cellWin = cell->mWindow.Get();
            if (cellWin != nullptr) {
                SetCellIndex(cell, idx - 1);
                cellWin->MoveTo(curX, curY);
                if (HasFlags(kFlagRowMajor, false)) {
                    if (idx == cols || idx % cols == 0) {
                        curY += cellWin->GetHeight() + mThumbMarginY[mExpanded];
                        curX = mGridOrigin[mExpanded].first + static_cast<int32_t>(centerOffsetX);
                    } else {
                        curX += cellWin->GetWidth() + mThumbMarginX[mExpanded];
                    }
                } else {
                    const uint32_t r = mRows[mExpanded];
                    if (idx == r || idx % r == 0) {
                        curY = mGridOrigin[mExpanded].second;
                        curX += cellWin->GetWidth() + mThumbMarginX[mExpanded];
                    } else {
                        curY += cellWin->GetHeight() + mThumbMarginY[mExpanded];
                    }
                }
            }
        }
    }

    int32_t newWidth = oldWidth;
    if (HasFlags(kFlagAllowHorizontalResizing, false)) {
        newWidth = (mCellWidth + mThumbMarginX[mExpanded]) * static_cast<int32_t>(cols) +
                   mGridMargins[mExpanded].second + mGridMargins[mExpanded].first - mThumbMarginX[mExpanded];
        mWindow->SetWidth(newWidth);

        if (mPrevBtn[mExpanded]) {
            const int32_t y = mPrevBtn[mExpanded]->GetTop();
            mPrevBtn[mExpanded]->MoveTo(mNavButtonOffsets[mExpanded].first, y);
        }
        if (mNextBtn[mExpanded]) {
            const int32_t y = mNextBtn[mExpanded]->GetTop();
            mNextBtn[mExpanded]->MoveTo(newWidth - mNavButtonOffsets[mExpanded].second, y);
        }
        if (mExpandBtn[mExpanded]) {
            const int32_t y = mExpandBtn[mExpanded]->GetTop();
            mExpandBtn[mExpanded]->MoveTo(newWidth - mExpandBtnOffsets[mExpanded].first, y);
        }
        if (mLeftBgWin[mExpanded]) {
            const int32_t y = mLeftBgWin[mExpanded]->GetTop();
            mLeftBgWin[mExpanded]->MoveTo(0, y);
        }
        if (mRightBgWin[mExpanded]) {
            const int32_t y = mRightBgWin[mExpanded]->GetTop();
            const int32_t w = mRightBgWin[mExpanded]->GetWidth();
            mRightBgWin[mExpanded]->MoveTo(newWidth - w, y);
        }
        if (mMidBgWin[mExpanded]) {
            uint32_t leftEdge = 0;
            uint32_t rightEdge = 0;
            if (mLeftBgWin[mExpanded]) leftEdge = static_cast<uint32_t>(mLeftBgWin[mExpanded]->GetRight());
            if (mRightBgWin[mExpanded]) rightEdge = static_cast<uint32_t>(mRightBgWin[mExpanded]->GetLeft());
            if (leftEdge < rightEdge) {
                const int32_t bottom = mMidBgWin[mExpanded]->GetBottom();
                const int32_t top = mMidBgWin[mExpanded]->GetTop();
                mMidBgWin[mExpanded]->SetArea(static_cast<int32_t>(leftEdge), top, static_cast<int32_t>(rightEdge), bottom);
                mMidBgWin[mExpanded]->SetVisible(1);
            } else {
                mMidBgWin[mExpanded]->Hide();
            }
        }
        if (mHeaderWin[mExpanded]) {
            const int32_t y = mHeaderWin[mExpanded]->GetTop();
            mHeaderWin[mExpanded]->MoveTo(newWidth - mHeaderOffsets[mExpanded].first, y);
        }
        if (mCornerWin[mExpanded]) {
            const int32_t y = mCornerWin[mExpanded]->GetTop();
            mCornerWin[mExpanded]->MoveTo(newWidth - mCornerOffsets[mExpanded].first, y);
        }
        if (mScrollbar[mExpanded]) {
            ifaces::cIGZWin *const sbWin1 = AsWin(mScrollbar[mExpanded]->GetWindow());
            ifaces::cIGZWin *const sbWin2 = AsWin(mScrollbar[mExpanded]->GetWindow());
            const int32_t sbLeft = sbWin1->GetLeft();
            sbWin2->SetWidth((newWidth - mScrollbarMargins[mExpanded].second) - sbLeft);
        }
    }

    int32_t newHeight = oldHeight;
    if (HasFlags(kFlagAllowVerticalResizing, false)) {
        if (mContainerWin[mExpanded]) {
            mContainerWin[mExpanded]->SetWidth(newWidth);
            mContainerWin[mExpanded]->MoveTo(0, 0);
            newHeight = mContainerWin[mExpanded]->GetHeight();
            mWindow->SetHeight(newHeight);
        }
        mWindow->MoveBy(0, oldHeight - newHeight);
    }

    if (mOverlayWin) {
        mOverlayWin->MoveTo(0, 0);
        const int32_t h = mWindow->GetHeight();
        const int32_t w = mWindow->GetWidth();
        mOverlayWin->SetSize(w, h);
    }

    if (newWidth != oldWidth || newHeight != oldHeight) OnSizeChanged();
    SetPage(mCurrentPage);
}

// ---- Non-virtual helpers ----

// 0x7467f7
bool cTSWinProcGrid::HasFlags(uint32_t mask, bool all) const
{
    const uint32_t masked = mFlags & mask;
    return all ? (masked == mask) : (masked != 0);
}

// 0x746838
uint32_t cTSWinProcGrid::ComputeVisibleCellCount(uint32_t layoutMode)
{
    const uint32_t itemCount = GetItemCount();
    const uint32_t limit = itemCount >= mMaxCells[layoutMode] ? itemCount : mMaxCells[layoutMode];
    const int32_t availWidth = GetAvailableWidth();
    const uint32_t strideX = static_cast<uint32_t>(mThumbMarginX[layoutMode] + mCellWidth);
    uint32_t count = 0;
    if (strideX != 0) {
        const uint32_t inner = static_cast<uint32_t>(availWidth - mGridMargins[layoutMode].second - mGridMargins[layoutMode].first);
        count = (inner / strideX) * mRows[layoutMode];
        if (count > limit) count = limit;
    }
    const uint32_t rows = mRows[layoutMode];
    const uint32_t rem = count % rows;
    if (rem != 0) count += rows - rem;
    return count;
}

// 0x74689f
void cTSWinProcGrid::MeasureLayoutMargins(ifaces::cIGZWin *container, uint32_t thumbAreaId, uint32_t mode)
{
    ifaces::cIGZWin *const area = FindChild(container, thumbAreaId);
    if (area == nullptr) {
        mGridOrigin[mode] = {0, 0};
        mGridMargins[mode] = {0, 0};
        mNavButtonOffsets[mode] = {0, 0};
        mExpandBtnOffsets[mode] = {0, 0};
        mHeaderOffsets[mode] = {0, 0};
        mCornerOffsets[mode] = {0, 0};
        return;
    }

    mGridOrigin[mode].first = area->GetLeft();
    mGridOrigin[mode].second = area->GetTop();
    const int32_t marginY = mThumbMarginY[mode];
    const int32_t areaHeight = area->GetHeight();
    const int32_t totalCellsH = (mCellHeight + marginY) * static_cast<int32_t>(mRows[mode]) - marginY;
    mGridOrigin[mode].second += (areaHeight - totalCellsH) / 2;

    mGridMargins[mode].first = area->GetLeft();
    const int32_t areaRight = area->GetRight();
    mGridMargins[mode].second = container->GetWidth() - areaRight;

    if (mPrevBtn[mode]) mNavButtonOffsets[mode].first = mPrevBtn[mode]->GetLeft();
    if (mNextBtn[mode]) {
        const int32_t containerW = container->GetWidth();
        mNavButtonOffsets[mode].second = containerW - mNextBtn[mode]->GetLeft();
    }
    if (mExpandBtn[mode]) {
        const int32_t expandLeft = mExpandBtn[mode]->GetLeft();
        mExpandBtnOffsets[mode].first = container->GetWidth() - expandLeft;
    }
    if (mHeaderWin[mode]) {
        const int32_t headerLeft = mHeaderWin[mode]->GetLeft();
        mHeaderOffsets[mode].first = container->GetWidth() - headerLeft;
    }
    if (mScrollbar[mode]) {
        mScrollbarMargins[mode].first = AsWin(mScrollbar[mode]->GetWindow())->GetLeft();
        const int32_t sbRight = AsWin(mScrollbar[mode]->GetWindow())->GetRight();
        mScrollbarMargins[mode].second = container->GetWidth() - sbRight;
    }
    if (mCornerWin[mode]) {
        const int32_t containerW = container->GetWidth();
        mCornerOffsets[mode].first = containerW - mCornerWin[mode]->GetLeft();
    }
}

// 0x746af3
bool cTSWinProcGrid::BindScrollbar(ifaces::cIGZWin *root, uint32_t controlId, uint32_t iid, void **out)
{
    cRZAutoRefCount<cIGZWinScrollbar2> sb;
    if (!root->GetChildInterfaceRecursive(controlId, cIGZWinScrollbar2::kIID, sb.AsPPVoid())) return false;

    AsWin(sb->GetWindow())->SetFlag(kFlagBlended, 1);
    sb->SetVertical(HasFlags(kFlagVerticalScrollbar, false) ? 1u : 0u);

    if (sb->GetContainerImage() == nullptr) {
        cRZAutoRefCount<cIGZUnknown> img;
        if (ui_image::LoadUIImageResource(GetScrollbarTrackImageId(), kBufferIid, img.AsPPVoid(), kScrollbarImageGroup)) {
            sb->SetContainerImage(reinterpret_cast<cIGZLegacyImage *>(img.Get()));
        }
    }
    if (sb->GetThumbImage() == nullptr) {
        cRZAutoRefCount<cIGZUnknown> img;
        if (ui_image::LoadUIImageResource(GetScrollbarThumbImageId(), kBufferIid, img.AsPPVoid(), kScrollbarImageGroup)) {
            sb->SetThumbImage(reinterpret_cast<cIGZLegacyImage *>(img.Get()));
        }
    }
    return sb->QueryInterface(iid, out);
}

// 0x746d19
bool __cdecl cTSWinProcGrid::IsAlternateToolbarMode()
{
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (toolbar->PanelMode() == 3 || toolbar->PanelMode() == 4) {
        if (toolbar->SeasonView() == 2) return true;
    }
    return false;
}

// 0x746e3d
void cTSWinProcGrid::UpdateExpandButton(bool canExpand)
{
    if (mExpanded == 1) {
        SetExpanded(canExpand ? mPreferredExpanded : 0u, false);
    } else if (canExpand) {
        SetExpanded(mPreferredExpanded, false);
    }

    if (mExpandBtn[0]) {
        mExpandBtn[0]->SetFlag(kFlagEnabled, canExpand ? 1u : 0u);
        if (HasFlags(kFlagHideDisabledExpandButton, false)) {
            const uint32_t visible = (canExpand && !HasFlags(kFlagHideExpandButton, false)) ? 1u : 0u;
            mExpandBtn[0]->SetFlag(kFlagVisible, visible);
        }
    }
}

// 0x746ebb
void cTSWinProcGrid::ScrollToFirstSelected()
{
    ScrollToItemId(GetFirstSelectedId());
}

// 0x746ecd
void cTSWinProcGrid::ScrollToItemId(uint32_t itemId)
{
    ScrollToIndex(GetItemIndex(itemId));
}

// 0x746ee5
void cTSWinProcGrid::ScrollToIndex(uint32_t index)
{
    if (index >= GetItemCount() || mVisibleCellCount == 0) return;
    if (mScrollStep == 0) {
        const uint32_t page = index / mVisibleCellCount;
        if (page != mCurrentPage) SetPage(page);
    } else if (!IsIndexVisible(index)) {
        SetPage(index / mScrollStep);
    }
}

// 0x746fa0
uint32_t cTSWinProcGrid::GetWindowId() const
{
    return mWindow ? mWindow->GetID() : 0u;
}

// 0x746fb2
uint32_t cTSWinProcGrid::GetFirstSelectedIndex()
{
    return GetItemIndex(GetFirstSelectedId());
}

// 0x746fc6
uint32_t cTSWinProcGrid::GetFirstSelectedId() const
{
    return mSelectedIds.empty() ? 0xffffffffu : *mSelectedIds.begin();
}

// 0x746fdf
uint32_t cTSWinProcGrid::GetFirstSelectedCellIndex()
{
    const uint32_t idx = GetFirstSelectedIndex();
    if (idx == 0xffffffffu) return 0xffffffffu;
    return idx % mVisibleCellCount;
}

// 0x746ff7
uint8_t cTSWinProcGrid::GetSelectionMode() const
{
    if (HasFlags(kFlagSelectionMask, true)) return 3;
    if (HasFlags(kFlagSelectionMulti, true)) return 2;
    return HasFlags(kFlagSelectionSingle, true) ? 1 : 0;
}

// 0x74705f
bool cTSWinProcGrid::AttachToWindow(ifaces::cIGZWinGen *window, uint32_t scriptId)
{
    if (window == nullptr) return false;
    if (scriptId != 0) mThumbnailScriptId = scriptId;
    window->SetWinProc(static_cast<cIGZWinProc *>(this));
    return true;
}

// 0x74708e
bool cTSWinProcGrid::IsIndexVisible(uint32_t index) const
{
    const uint32_t step = mScrollStep != 0 ? mScrollStep : mVisibleCellCount;
    const uint32_t start = mCurrentPage * step;
    return index >= start && index < start + mVisibleCellCount;
}

// 0x7470b8
bool cTSWinProcGrid::IsItemSelected(uint32_t itemId) const
{
    return mSelectedIds.find(itemId) != mSelectedIds.end();
}

// 0x747d0e
void cTSWinProcGrid::SetFlags(uint32_t mask, bool value)
{
    const uint32_t selBits = mask & kFlagSelectionMask;
    if (selBits != 0) {
        if (!value) {
            SetSelectionMode(0);
        } else if (selBits == kFlagSelectionSingle) {
            SetSelectionMode(1);
        } else if (selBits == kFlagSelectionMulti) {
            SetSelectionMode(2);
        } else if (selBits == kFlagSelectionMask) {
            SetSelectionMode(3);
        }
        mask &= ~kFlagSelectionMask;
    }
    if (value) mFlags |= mask;
    else mFlags &= ~mask;
}

// 0x747d75
void cTSWinProcGrid::SetScrollbarOrientation(int32_t orientation)
{
    SetFlags(kFlagVerticalScrollbar, orientation == 1);
}

// 0x747d8b
bool cTSWinProcGrid::SetItemSelected(uint32_t itemId, bool selected, bool keepExisting, bool scrollIntoView)
{
    const uint8_t mode = GetSelectionMode();
    if (!IsValidItemId(itemId) || mode == 0) return false;

    auto it = mSelectedIds.find(itemId);
    if (!selected) {
        if (it != mSelectedIds.end()) mSelectedIds.erase(it);
    } else if (it == mSelectedIds.end()) {
        if (mode == 1 || !keepExisting) mSelectedIds.clear();
        mSelectedIds.insert(itemId);
    }

    if (scrollIntoView) ScrollToFirstSelected();
    SyncAllCellSelections();
    return true;
}

// 0x747e1c
void cTSWinProcGrid::SetSelectionMode(uint32_t mode)
{
    if (GetSelectionMode() == mode) return;
    switch (mode) {
    case 0:
        ClearSelection();
        mFlags &= ~kFlagSelectionMask;
        break;
    case 1:
        if (mSelectedIds.size() > 1) {
            const uint32_t first = *mSelectedIds.begin();
            mSelectedIds.clear();
            mSelectedIds.insert(first);
            SyncAllCellSelections();
        }
        mFlags = (mFlags & ~kFlagSelectionMulti) | kFlagSelectionSingle;
        break;
    case 2:
        mFlags = (mFlags & ~kFlagSelectionSingle) | kFlagSelectionMulti;
        break;
    case 3:
        mFlags |= kFlagSelectionMask;
        break;
    default:
        break;
    }
}

// 0x747fce
bool cTSWinProcGrid::BindStandardControls()
{
    ifaces::cIGZWin *const root = mWindow.Get();
    BindScrollbar(root, kStdCollapsedBase + kCtrlScrollbar, cIGZWinScrollbar2::kIID, mScrollbar[0].AsPPVoid());
    BindScrollbar(root, kStdExpandedBase + kCtrlScrollbar, cIGZWinScrollbar2::kIID, mScrollbar[1].AsPPVoid());

    GridCell sampleCell;
    if (CreateCell(root, &sampleCell)) {
        if (sampleCell.mWindow) {
            mCellWidth = sampleCell.mWindow->GetWidth();
            mCellHeight = sampleCell.mWindow->GetHeight();
        }
        DestroyCell(&sampleCell);
    }

    mPrevBtn[0].Assign(FindChild(root, kStdCollapsedBase + kCtrlPrevBtn));
    mPrevBtn[1].Assign(FindChild(root, kStdExpandedBase + kCtrlPrevBtn));
    mNextBtn[0].Assign(FindChild(root, kStdCollapsedBase + kCtrlNextBtn));
    mNextBtn[1].Assign(FindChild(root, kStdExpandedBase + kCtrlNextBtn));
    mMidBgWin[0].Assign(FindChild(root, kStdCollapsedBase + kCtrlMidBg));
    mMidBgWin[1].Assign(FindChild(root, kStdExpandedBase + kCtrlMidBg));
    mRightBgWin[0].Assign(FindChild(root, kStdCollapsedBase + kCtrlRightBg));
    mRightBgWin[1].Assign(FindChild(root, kStdExpandedBase + kCtrlRightBg));
    mLeftBgWin[0].Assign(FindChild(root, kStdCollapsedBase + kCtrlLeftBg));
    mLeftBgWin[1].Assign(FindChild(root, kStdExpandedBase + kCtrlLeftBg));
    mHeaderWin[0].Assign(FindChild(root, kStdCollapsedBase + kCtrlHeader));
    mHeaderWin[1].Assign(FindChild(root, kStdExpandedBase + kCtrlHeader));
    mExpandBtn[0].Assign(FindChild(root, kStdCollapsedBase + kCtrlExpandBtn));
    mExpandBtn[1].Assign(FindChild(root, kStdExpandedBase + kCtrlExpandBtn));

    if (mContainerWin[0]) mContainerWin[0]->SetFlag(kFlagVisible, 0);
    if (mContainerWin[1]) mContainerWin[1]->SetFlag(kFlagVisible, 0);
    mContainerWin[0].Assign(FindChild(root, kStdCollapsedBase + kCtrlContainer));
    mContainerWin[1].Assign(FindChild(root, kStdExpandedBase + kCtrlContainer));
    mCornerWin[0].Assign(FindChild(root, kStdCollapsedBase + kCtrlCorner));
    mCornerWin[1].Assign(FindChild(root, kStdExpandedBase + kCtrlCorner));
    mThumbArea[0].Assign(FindChild(root, kStdCollapsedBase + kCtrlThumbArea));
    mThumbArea[1].Assign(FindChild(root, kStdExpandedBase + kCtrlThumbArea));
    mOverlayWin.Assign(FindChild(root, kOverlayWinId));

    ifaces::cIGZWin *const collapsedRoot = mContainerWin[0] ? mContainerWin[0].Get() : root;
    ifaces::cIGZWin *const expandedRoot = mContainerWin[1] ? mContainerWin[1].Get() : root;
    MeasureLayoutMargins(collapsedRoot, kStdCollapsedBase + kCtrlThumbArea, 0);
    MeasureLayoutMargins(expandedRoot, kStdExpandedBase + kCtrlThumbArea, 1);
    return true;
}

// 0x748347
bool cTSWinProcGrid::BindAlternateControls()
{
    ifaces::cIGZWin *const root = mWindow.Get();
    BindScrollbar(root, kAltCollapsedBase + kCtrlScrollbar, cIGZWinScrollbar2::kIID, mScrollbar[0].AsPPVoid());
    if (!mScrollbar[0]) {
        BindScrollbar(root, kStdCollapsedBase + kCtrlScrollbar, cIGZWinScrollbar2::kIID, mScrollbar[0].AsPPVoid());
        return false;
    }

    BindScrollbar(root, kAltExpandedBase + kCtrlScrollbar, cIGZWinScrollbar2::kIID, mScrollbar[1].AsPPVoid());

    GridCell sampleCell;
    if (CreateCell(root, &sampleCell)) {
        if (sampleCell.mWindow) {
            mCellWidth = sampleCell.mWindow->GetWidth();
            mCellHeight = sampleCell.mWindow->GetHeight();
        }
        DestroyCell(&sampleCell);
    }

    mPrevBtn[0].Assign(FindChild(root, kAltCollapsedBase + kCtrlPrevBtn));
    mPrevBtn[1].Assign(FindChild(root, kAltExpandedBase + kCtrlPrevBtn));
    mNextBtn[0].Assign(FindChild(root, kAltCollapsedBase + kCtrlNextBtn));
    mNextBtn[1].Assign(FindChild(root, kAltExpandedBase + kCtrlNextBtn));
    mMidBgWin[0].Assign(FindChild(root, kAltCollapsedBase + kCtrlMidBg));
    mMidBgWin[1].Assign(FindChild(root, kAltExpandedBase + kCtrlMidBg));
    mRightBgWin[0].Assign(FindChild(root, kAltCollapsedBase + kCtrlRightBg));
    mRightBgWin[1].Assign(FindChild(root, kAltExpandedBase + kCtrlRightBg));
    mLeftBgWin[0].Assign(FindChild(root, kAltCollapsedBase + kCtrlLeftBg));
    mLeftBgWin[1].Assign(FindChild(root, kAltExpandedBase + kCtrlLeftBg));
    mHeaderWin[0].Assign(FindChild(root, kAltCollapsedBase + kCtrlHeader));
    mHeaderWin[1].Assign(FindChild(root, kAltExpandedBase + kCtrlHeader));
    mExpandBtn[0].Assign(FindChild(root, kAltCollapsedBase + kCtrlExpandBtn));
    mExpandBtn[1].Assign(FindChild(root, kAltExpandedBase + kCtrlExpandBtn));

    if (mContainerWin[0]) mContainerWin[0]->SetFlag(kFlagVisible, 0);
    if (mContainerWin[1]) mContainerWin[1]->SetFlag(kFlagVisible, 0);
    mContainerWin[0].Assign(FindChild(root, kAltCollapsedBase + kCtrlContainer));
    mContainerWin[1].Assign(FindChild(root, kAltExpandedBase + kCtrlContainer));
    mCornerWin[0].Assign(FindChild(root, kAltCollapsedBase + kCtrlCorner));
    mCornerWin[1].Assign(FindChild(root, kAltExpandedBase + kCtrlCorner));
    mThumbArea[0].Assign(FindChild(root, kAltCollapsedBase + kCtrlThumbArea));
    mThumbArea[1].Assign(FindChild(root, kAltExpandedBase + kCtrlThumbArea));

    MeasureLayoutMargins(mContainerWin[0].Get(), kAltCollapsedBase + kCtrlThumbArea, 0);
    MeasureLayoutMargins(mContainerWin[1].Get(), kAltExpandedBase + kCtrlThumbArea, 1);
    return true;
}

// 0x7486c3
void cTSWinProcGrid::ClearSelection()
{
    if (!mSelectedIds.empty()) {
        mSelectedIds.clear();
        SyncAllCellSelections();
    }
}

// 0x7486e4
void cTSWinProcGrid::SyncCellSelection(const GridCell *cell)
{
    if (!cell->mWindow || !cell->mWinProc) return;
    cRZAutoRefCount<ifaces::cTSWinProcGridThumbnail> thumb;
    if (cell->mWinProc->QueryInterface(kThumbnailIid, thumb.AsPPVoid())) {
        const uint32_t itemId = thumb->GetItemId();
        thumb->SetSelected(IsItemSelected(itemId));
    }
}

// 0x748759
void cTSWinProcGrid::SyncAllCellSelections()
{
    for (const GridCell &cell : mCells) {
        SyncCellSelection(&cell);
    }
}

// 0x748775
void cTSWinProcGrid::PruneInvalidSelections()
{
    if (mSelectedIds.empty()) return;
    if (mSelectedIds.size() == 1) {
        if (!IsValidItemId(*mSelectedIds.begin())) mSelectedIds.clear();
        return;
    }

    std::vector<uint32_t> invalid;
    for (uint32_t id : mSelectedIds) {
        if (!IsValidItemId(id)) invalid.push_back(id);
    }
    for (uint32_t id : invalid) {
        mSelectedIds.erase(id);
    }
}

// ---- Adapters ----

using Adapters = cTSWinProcGridAdapters;

cTSWinProcGrid *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~cTSWinProcGrid();
    if ((flags & 1u) != 0) ::operator delete(self, Self::kSize);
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
bool __fastcall Adapters::OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
void __fastcall Adapters::SetPage(Self *self, void *, uint32_t page) { self->Self::SetPage(page); }
void __fastcall Adapters::DestroyCell(Self *self, void *, Self::GridCell *cell) { self->Self::DestroyCell(cell); }
void __fastcall Adapters::SetCellIndex(Self *self, void *, Self::GridCell *cell, uint32_t index)
{
    self->Self::SetCellIndex(cell, index);
}
bool __fastcall Adapters::IsValidItemId(Self *self, void *, uint32_t itemId) { return self->Self::IsValidItemId(itemId); }
int32_t __fastcall Adapters::GetAvailableWidth(Self *self) { return self->Self::GetAvailableWidth(); }
void __fastcall Adapters::PrevPage(Self *self) { self->Self::PrevPage(); }
void __fastcall Adapters::NextPage(Self *self) { self->Self::NextPage(); }
void __fastcall Adapters::ResetAndRefresh(Self *self, void *, bool rebuildLayout) { self->Self::ResetAndRefresh(rebuildLayout); }
bool __fastcall Adapters::OnGridCommand(Self *self, void *, ifaces::cIGZWin *window, const WindowMessage *message)
{
    return self->Self::OnGridCommand(window, message);
}
bool __fastcall Adapters::OnItemSelected(Self *self, void *, ifaces::cIGZWin *window, const WindowMessage *message)
{
    return self->Self::OnItemSelected(window, message);
}
uint32_t __fastcall Adapters::GetScrollbarTrackImageId(Self *self) { return self->Self::GetScrollbarTrackImageId(); }
uint32_t __fastcall Adapters::GetScrollbarThumbImageId(Self *self) { return self->Self::GetScrollbarThumbImageId(); }
void __fastcall Adapters::SetExpandButtonVisible(Self *self, void *, bool visible)
{
    self->Self::SetExpandButtonVisible(visible);
}
void __fastcall Adapters::SetExpanded(Self *self, void *, uint32_t expanded, bool savePreference)
{
    self->Self::SetExpanded(expanded, savePreference);
}
void __fastcall Adapters::UpdateLayout(cITSWinProcGrid *face) { static_cast<Self *>(face)->Self::UpdateLayout(); }

bool __fastcall Adapters::HasFlags(Self *self, void *, uint32_t mask, bool all) { return self->HasFlags(mask, all); }
uint32_t __fastcall Adapters::ComputeVisibleCellCount(Self *self, void *, uint32_t layoutMode)
{
    return self->ComputeVisibleCellCount(layoutMode);
}
void __fastcall Adapters::MeasureLayoutMargins(Self *self, void *, ifaces::cIGZWin *container, uint32_t thumbAreaId,
                                               uint32_t mode)
{
    self->MeasureLayoutMargins(container, thumbAreaId, mode);
}
bool __fastcall Adapters::BindScrollbar(Self *self, void *, ifaces::cIGZWin *root, uint32_t controlId, uint32_t iid,
                                        void **out)
{
    return self->BindScrollbar(root, controlId, iid, out);
}
void __fastcall Adapters::UpdateExpandButton(Self *self, void *, bool canExpand) { self->UpdateExpandButton(canExpand); }
void __fastcall Adapters::ScrollToFirstSelected(Self *self) { self->ScrollToFirstSelected(); }
void __fastcall Adapters::ScrollToItemId(Self *self, void *, uint32_t itemId) { self->ScrollToItemId(itemId); }
void __fastcall Adapters::ScrollToIndex(Self *self, void *, uint32_t index) { self->ScrollToIndex(index); }
uint32_t __fastcall Adapters::GetWindowId(Self *self) { return self->GetWindowId(); }
uint32_t __fastcall Adapters::GetFirstSelectedIndex(Self *self) { return self->GetFirstSelectedIndex(); }
uint32_t __fastcall Adapters::GetFirstSelectedId(Self *self) { return self->GetFirstSelectedId(); }
uint32_t __fastcall Adapters::GetFirstSelectedCellIndex(Self *self) { return self->GetFirstSelectedCellIndex(); }
uint8_t __fastcall Adapters::GetSelectionMode(Self *self) { return self->GetSelectionMode(); }
bool __fastcall Adapters::AttachToWindow(Self *self, void *, ifaces::cIGZWinGen *window, uint32_t scriptId)
{
    return self->AttachToWindow(window, scriptId);
}
bool __fastcall Adapters::IsIndexVisible(Self *self, void *, uint32_t index) { return self->IsIndexVisible(index); }
bool __fastcall Adapters::IsItemSelected(Self *self, void *, uint32_t itemId) { return self->IsItemSelected(itemId); }
void __fastcall Adapters::SetFlags(Self *self, void *, uint32_t mask, bool value) { self->SetFlags(mask, value); }
void __fastcall Adapters::SetScrollbarOrientation(Self *self, void *, int32_t orientation)
{
    self->SetScrollbarOrientation(orientation);
}
bool __fastcall Adapters::SetItemSelected(Self *self, void *, uint32_t itemId, bool selected, bool keepExisting,
                                          bool scrollIntoView)
{
    return self->SetItemSelected(itemId, selected, keepExisting, scrollIntoView);
}
void __fastcall Adapters::SetSelectionMode(Self *self, void *, uint32_t mode) { self->SetSelectionMode(mode); }
bool __fastcall Adapters::BindStandardControls(Self *self) { return self->BindStandardControls(); }
bool __fastcall Adapters::BindAlternateControls(Self *self) { return self->BindAlternateControls(); }
void __fastcall Adapters::ClearSelection(Self *self) { self->ClearSelection(); }
void __fastcall Adapters::SyncCellSelection(Self *self, void *, const Self::GridCell *cell)
{
    self->SyncCellSelection(cell);
}
void __fastcall Adapters::SyncAllCellSelections(Self *self) { self->SyncAllCellSelections(); }
void __fastcall Adapters::PruneInvalidSelections(Self *self) { self->PruneInvalidSelections(); }
