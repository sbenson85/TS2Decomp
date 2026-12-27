// cTSWinProcClothingTryOnGrid (src/ui/cTSWinProcClothingTryOnGrid.h). Built /O1 as the game's.
#include "ui/cTSWinProcClothingTryOnGrid.h"

#include "gz/LoadUIScript.h"

#include <algorithm>
#include <iterator>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcClothingTryOnGrid_vftable=??_7cTSWinProcClothingTryOnGrid@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcClothingTryOnGrid_grid_vftable=??_7cTSWinProcClothingTryOnGrid@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcClothingTryOnGrid_msgtarget_vftable=??_7cTSWinProcClothingTryOnGrid@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcClothingTryOnGrid_face_vftable=??_7cTSWinProcClothingTryOnGrid@@6B@")
#pragma comment(linker, "/alternatename:_cTSWinProcClothingTryOnGrid_Constructor=??0cTSWinProcClothingTryOnGrid@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcClothingTryOnGrid_Destructor=??1cTSWinProcClothingTryOnGrid@@UAE@XZ")

using namespace clothing;
using nTSCASCore::cITSSkinEntryBase;
using nTSCASCore::kCategoryTryOn;
using Window = ifaces::cIGZWin;

cTSWinProcClothingTryOnGrid::cTSWinProcClothingTryOnGrid() {}

cTSWinProcClothingTryOnGrid::~cTSWinProcClothingTryOnGrid() noexcept {}

bool cTSWinProcClothingTryOnGrid::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != cITSWinProcClothingTryOnGrid::kIid) return cTSWinProcGrid::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcClothingTryOnGrid *>(this);
    AddRef();
    return true;
}

bool cTSWinProcClothingTryOnGrid::OnGenMessage5(Window *window, WindowMessage *message)
{
    const bool taken = cTSWinProcGrid::OnGenMessage5(window, message);
    SetFlags(kFlagsOff, false);
    return taken;
}

bool cTSWinProcClothingTryOnGrid::OnGenMessage6(Window *window, WindowMessage *message)
{
    mThumbnails.clear();
    mSelected.clear();
    mShown.clear();
    mKeys.clear();
    return cTSWinProcGrid::OnGenMessage6(window, message);
}

bool cTSWinProcClothingTryOnGrid::OnCommand(Window *window, WindowMessage *message)
{
    if (message->param1 != cTSWinProcClothingTryOnThumbnail::kCommandThumbnailClick || message->param2 >= mShown.size()) {
        return cTSWinProcGrid::OnCommand(window, message);
    }
    const Key key = mShown[message->param2];
    if (message->param3 == 1) {
        mSelected.insert(key);
        if (!mMultiSelect) DeselectOthersOfPart(key);
    } else if (mAllowDeselect) {
        mSelected.erase(key);
    }
    SyncThumbnails();
    if (mOwner != nullptr) mOwner->SelectionChanged(false);
    return true;
}

// A top stays selected with a bottom; whatever covers all of the grid's part does not.
void cTSWinProcClothingTryOnGrid::DeselectOthersOfPart(const Key &selected)
{
    for (const Key &other : mShown) {
        if (mSelected.count(other) == 0) continue;
        SkinEntryRef skin;
        if (!LoadSkin(other, skin) || SameKey(selected, other)) continue;
        if ((skin->GetSkinEntryBase()->GetParts() & mPart) == mPart) mSelected.erase(other);
    }
}

void cTSWinProcClothingTryOnGrid::SyncThumbnails()
{
    for (const auto &[key, thumbnail] : mThumbnails) {
        if (thumbnail == nullptr) continue;
        const bool selected = mSelected.count(*thumbnail->GetKey()) != 0;
        if (thumbnail->IsSelected() != selected) thumbnail->SetSelected(selected);
    }
}

bool cTSWinProcClothingTryOnGrid::PopulateCell(GridCell *cell, uint32_t index)
{
    if (!cell->mWinProc || index >= GetItemCount()) return false;
    cRZAutoRefCount<cITSWinProcClothingTryOnThumbnail> thumbnail;
    if (!cell->mWinProc->QueryInterface(cITSWinProcClothingTryOnThumbnail::kIid, thumbnail.AsPPVoid())) return false;
    thumbnail->SetIndex(index);
    if (index < mShown.size()) thumbnail->SetKey(&mShown[index]);
    mThumbnails[*thumbnail->GetKey()] = thumbnail.Get();
    if (mSelectWorn && IsWorn(thumbnail->GetKey())) mSelected.insert(*thumbnail->GetKey());
    thumbnail->SetSelected(mSelected.count(*thumbnail->GetKey()) != 0);
    return true;
}

bool cTSWinProcClothingTryOnGrid::CreateCell(Window *window, GridCell *cell)
{
    const cRZAutoRefCount<cITSWinProcClothingTryOnThumbnail> thumbnail(new cTSWinProcClothingTryOnThumbnail);
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (!thumbnail->QueryInterface(cIGZWinProc::kIid, procedure.AsPPVoid())) return false;
    thumbnail->SetOwner(mOwner);
    auto *parent = reinterpret_cast<::cIGZWin *>(window);
    if (mThumbnailScript == 0 || !LoadUIScript(mThumbnailScript, parent, procedure.Get(), nullptr, true)) return false;
    cell->mWindow = thumbnail->GetWindow();
    if (cell->mWindow) {
        mCellWidth = cell->mWindow->GetWidth();
        mCellHeight = cell->mWindow->GetHeight();
    }
    thumbnail->QueryInterface(1, cell->mWinProc.AsPPVoid());
    return cell->mWindow && cell->mWinProc;
}

bool cTSWinProcClothingTryOnGrid::IsWorn(const Key *key)
{
    if (mOwner == nullptr || mOwner->GetOutfit() == nullptr) return false;
    const KeyVector *worn = mOwner->GetOutfit()->FindPartKeys(mPart, kCategoryTryOn);
    return worn != nullptr && Contains(*worn, *key);
}

void cTSWinProcClothingTryOnGrid::GetKeys(KeyVector *out, uint32_t parts, uint32_t ages, uint32_t genders)
{
    out->clear();
    for (const Key &key : mKeys) {
        SkinEntryRef skin;
        if (!LoadSkin(key, skin)) continue;
        cITSSkinEntryBase *entry = skin->GetSkinEntryBase();
        if ((parts & entry->GetParts()) != 0 && (ages & entry->GetAge()) != 0 && (genders & entry->GetGender()) != 0) {
            out->push_back(key);
        }
    }
}

void cTSWinProcClothingTryOnGrid::AddKey(const Key *key)
{
    if (!Contains(mKeys, *key)) mKeys.push_back(*key);
}

void cTSWinProcClothingTryOnGrid::RemoveKey(const Key *key)
{
    const auto found = std::find_if(mKeys.begin(), mKeys.end(), [key](const Key &other) { return SameKey(other, *key); });
    if (found != mKeys.end()) mKeys.erase(found);
    mSelected.erase(*key);
}

void cTSWinProcClothingTryOnGrid::GetSelected(KeyVector *out) { out->insert(out->end(), mSelected.begin(), mSelected.end()); }

void cTSWinProcClothingTryOnGrid::SelectKeys(const KeyVector *keys)
{
    mSelected.insert(keys->begin(), keys->end());
    SyncThumbnails();
}

void cTSWinProcClothingTryOnGrid::SetLayout(uint32_t rows, uint32_t columns)
{
    mThumbMarginX[0] = 0;
    mThumbMarginY[0] = 0;
    mRows[0] = rows;
    mMaxCells[0] = rows * columns;
}

void cTSWinProcClothingTryOnGrid::Refresh()
{
    mThumbnails.clear();
    for (GridCell &cell : mCells) DestroyCell(&cell);
    mCurrentPage = 0;
    mCells.clear();
    mSelected.clear();
    if (Outfit *outfit = mOwner != nullptr ? mOwner->GetOutfit() : nullptr) {
        mShown.clear();
        std::copy_if(mKeys.begin(), mKeys.end(), std::back_inserter(mShown),
                     [this, outfit](const Key &key) { return IsForOutfit(outfit, key); });
    }
    MeasureCell();
    MeasureLayoutMargins(mWindow.Get(), kThumbArea, 0);
    LayoutCells();
}

// Whether a skin can be put on the outfit. With mShowAll the part, age and gender do not matter.
bool cTSWinProcClothingTryOnGrid::IsForOutfit(Outfit *outfit, const Key &key)
{
    SkinEntryRef skin;
    if (!LoadSkin(key, skin)) return false;
    cITSSkinEntryBase *entry = skin->GetSkinEntryBase();
    if (!mShowAll && ((entry->GetAge() & outfit->GetAges()) == 0 || (entry->GetGender() & outfit->GetGenders()) == 0)) {
        return false;
    }
    if ((entry->GetSpecies() & outfit->GetSpecies()) == 0) return false;
    const Key &skinTone = *skin->GetSkinTone();
    if (!IsZeroKey(skinTone) && !SameKey(skinTone, *outfit->GetSkinTone())) return false;
    const Key &hairTone = *skin->GetHairTone();
    if (!IsZeroKey(hairTone) && !SameKey(hairTone, *outfit->GetHairTone())) return false;
    return mShowAll || entry->GetParts() == mPart;
}

// A cell made and thrown away for the size of its window (CreateCell).
void cTSWinProcClothingTryOnGrid::MeasureCell()
{
    GridCell cell;
    if (CreateCell(mWindow.Get(), &cell)) DestroyCell(&cell);
}
