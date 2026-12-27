// cTSWinProcJewelryGrid (src/ui/cTSWinProcJewelryGrid.h). Built /O1 as the game's.
#include "ui/cTSWinProcJewelryGrid.h"

#include "gz/LoadUIScript.h"
#include "ts/cTSSimDNA.h" // SkinKeyToText

#include <algorithm>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcJewelryGrid_vftable=??_7cTSWinProcJewelryGrid@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcJewelryGrid_grid_vftable=??_7cTSWinProcJewelryGrid@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcJewelryGrid_msgtarget_vftable=??_7cTSWinProcJewelryGrid@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcJewelryGrid_face_vftable=??_7cTSWinProcJewelryGrid@@6B@")
#pragma comment(linker, "/alternatename:_cTSWinProcJewelryGrid_Constructor=??0cTSWinProcJewelryGrid@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcJewelryGrid_Destructor=??1cTSWinProcJewelryGrid@@UAE@XZ")

using namespace clothing;
using jewelry::cITSWinProcJewelryGrid;
using nTSCASCore::cITSMeshOverlayEntry;
using nTSCASCore::cITSSkinEntryBase;
using nTSCASCore::kPartAccessory;
using OverlayRef = cRZAutoRefCount<cITSMeshOverlayEntry>;
using Window = ifaces::cIGZWin;

namespace {

bool LoadOverlay(const Key &key, OverlayRef &overlay)
{
    // Whether it was read is the answer's low byte.
    return static_cast<uint8_t>(PersistSystem()->GetResource(&key.type, cITSMeshOverlayEntry::kInterfaceId,
                                                             overlay.AsPPVoid(), 0, 0)) != 0;
}

bool FindOverlay(const Key &key, OverlayRef &overlay)
{
    return SkinCatalog()->ApplyEntry(AsSkinKey(&key), cITSMeshOverlayEntry::kInterfaceId, overlay.AsPPVoid());
}

// A tone of zeros goes with any.
bool TonesMatch(const Key &tone, const Key &outfitTone) { return IsZeroKey(tone) || SameKey(tone, outfitTone); }

} // namespace

cTSWinProcJewelryGrid::cTSWinProcJewelryGrid() {}

cTSWinProcJewelryGrid::~cTSWinProcJewelryGrid() noexcept {}

bool cTSWinProcJewelryGrid::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != cITSWinProcJewelryGrid::kIid) return cTSWinProcGrid::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcJewelryGrid *>(this);
    AddRef();
    return true;
}

bool cTSWinProcJewelryGrid::OnGenMessage5(Window *window, WindowMessage *message)
{
    mWindow = window;
    const bool taken = cTSWinProcGrid::OnGenMessage5(window, message);
    SetFlags(kFlagsOff, false);
    return taken;
}

bool cTSWinProcJewelryGrid::OnGenMessage6(Window *window, WindowMessage *message)
{
    mThumbnails.clear();
    mSelected.clear();
    mShown.clear();
    mKeys.clear();
    mSelectedNames.clear();
    return cTSWinProcGrid::OnGenMessage6(window, message);
}

bool cTSWinProcJewelryGrid::OnCommand(Window *window, WindowMessage *message)
{
    if (message->param1 != cTSWinProcJewelryThumbnail::kCommandThumbnailClick || message->param2 >= mShown.size()) {
        return cTSWinProcGrid::OnCommand(window, message);
    }
    const Key key = mShown[message->param2];
    if (message->param3 == 1) {
        mSelected.insert(key);
        RememberFamily(key);
        if (!mMultiSelect) DeselectOtherAccessories(key);
    } else if (mAllowDeselect) {
        mSelected.erase(key);
    }
    SyncThumbnails();
    if (mDialog != nullptr) mDialog->OnSelectionChanged();
    return true;
}

void cTSWinProcJewelryGrid::RememberFamily(const Key &key)
{
    OverlayRef overlay;
    if (!LoadOverlay(key, overlay)) return;
    GZServiceString family;
    nTSCASCore::SkinKeyToText(overlay->GetFamily(), &family);
    mSelectedNames = family;
}

void cTSWinProcJewelryGrid::DeselectOtherAccessories(const Key &selected)
{
    for (const Key &other : mShown) {
        if (mSelected.count(other) == 0) continue;
        OverlayRef overlay;
        if (!LoadOverlay(other, overlay) || SameKey(selected, other)) continue;
        if ((overlay->GetSkinEntryBase()->GetParts() & kPartAccessory) != 0) mSelected.erase(other);
    }
}

void cTSWinProcJewelryGrid::SyncThumbnails()
{
    for (const auto &[key, thumbnail] : mThumbnails) {
        if (thumbnail == nullptr) continue;
        const bool selected = mSelected.count(*thumbnail->GetKey()) != 0;
        if (thumbnail->IsSelected() != selected) thumbnail->SetSelected(selected);
    }
}

bool cTSWinProcJewelryGrid::PopulateCell(GridCell *cell, uint32_t index)
{
    if (!cell->mWinProc || index >= GetItemCount()) return false;
    cRZAutoRefCount<cITSWinProcJewelryThumbnail> thumbnail;
    if (!cell->mWinProc->QueryInterface(cITSWinProcJewelryThumbnail::kIid, thumbnail.AsPPVoid())) return false;
    thumbnail->SetIndex(index);
    if (index < mShown.size()) thumbnail->SetKey(&mShown[index]);
    mThumbnails[*thumbnail->GetKey()] = thumbnail.Get();
    if (mSelectWorn && IsWorn(thumbnail->GetKey())) mSelected.insert(*thumbnail->GetKey());
    thumbnail->SetSelected(mSelected.count(*thumbnail->GetKey()) != 0);
    return true;
}

bool cTSWinProcJewelryGrid::CreateCell(Window *window, GridCell *cell)
{
    const cRZAutoRefCount<cITSWinProcJewelryThumbnail> thumbnail(new cTSWinProcJewelryThumbnail);
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (!thumbnail->QueryInterface(cIGZWinProc::kIid, procedure.AsPPVoid())) return false;
    thumbnail->SetOwner(mDialog);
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

bool cTSWinProcJewelryGrid::IsWorn(const Key *key)
{
    if (mDialog == nullptr || mDialog->GetOutfit() == nullptr) return false;
    const Keys *worn = mDialog->GetOutfit()->FindPartKeys(kPartAccessory, 0);
    return worn != nullptr && Contains(*worn, *key);
}

void cTSWinProcJewelryGrid::GetItems(Keys *out, uint32_t ages, uint32_t genders)
{
    out->clear();
    for (const Key &key : mKeys) {
        OverlayRef overlay;
        if (!FindOverlay(key, overlay)) continue;
        cITSSkinEntryBase *entry = overlay->GetSkinEntryBase();
        if ((ages & entry->GetAge()) != 0 && (genders & entry->GetGender()) != 0) out->push_back(key);
    }
}

void cTSWinProcJewelryGrid::AddItem(const Key *key)
{
    if (!Contains(mKeys, *key)) mKeys.push_back(*key);
}

void cTSWinProcJewelryGrid::RemoveItem(const Key *key)
{
    const auto found = std::find_if(mKeys.begin(), mKeys.end(), [key](const Key &other) { return SameKey(other, *key); });
    if (found != mKeys.end()) mKeys.erase(found);
    mSelected.erase(*key);
}

void cTSWinProcJewelryGrid::GetSelected(Keys *out) { out->insert(out->end(), mSelected.begin(), mSelected.end()); }

void cTSWinProcJewelryGrid::Select(const Keys *keys)
{
    mSelected.insert(keys->begin(), keys->end());
    SyncThumbnails();
}

void cTSWinProcJewelryGrid::SetPageSize(uint32_t rows, uint32_t columns)
{
    mThumbMarginX[0] = 0;
    mThumbMarginY[0] = 0;
    mRows[0] = rows;
    mMaxCells[0] = rows * columns;
}

void cTSWinProcJewelryGrid::Refill(bool allBins)
{
    mThumbnails.clear();
    for (GridCell &cell : mCells) DestroyCell(&cell);
    mCurrentPage = 0;
    mCells.clear();
    mSelected.clear();
    if (Outfit *outfit = mDialog != nullptr ? mDialog->GetOutfit() : nullptr) ChooseShown(outfit, allBins);
    if (!mWindow) return;
    MeasureCell();
    MeasureLayoutMargins(mWindow.Get(), kThumbArea, 0);
    LayoutCells();
}

void cTSWinProcJewelryGrid::ChooseShown(Outfit *outfit, bool allBins)
{
    mShown.clear();
    for (const Key &key : mKeys) {
        OverlayRef overlay;
        if (!FindOverlay(key, overlay)) continue;
        if (!allBins && mDialog->GetBins().count(overlay->GetBin()) == 0) continue;
        if (IsForOutfit(outfit, overlay.Get())) mShown.push_back(overlay->GetSkinEntryBase()->GetKey());
    }
}

// Whether a piece of jewelry can be put on the outfit. With mShowAll its age, gender and part do not matter.
bool cTSWinProcJewelryGrid::IsForOutfit(Outfit *outfit, cITSMeshOverlayEntry *overlay)
{
    cITSSkinEntryBase *entry = overlay->GetSkinEntryBase();
    if (!mShowAll && ((entry->GetAge() & outfit->GetAges()) == 0 || (entry->GetGender() & outfit->GetGenders()) == 0)) {
        return false;
    }
    if ((entry->GetSpecies() & outfit->GetSpecies()) == 0) return false;
    if (!TonesMatch(*overlay->GetSkinTone(), *outfit->GetSkinTone())) return false;
    if (!TonesMatch(*overlay->GetHairTone(), *outfit->GetHairTone())) return false;
    return mShowAll || entry->GetParts() == kPartAccessory;
}

// A cell made and thrown away for the size of its window (CreateCell).
void cTSWinProcJewelryGrid::MeasureCell()
{
    GridCell cell;
    if (CreateCell(mWindow.Get(), &cell)) DestroyCell(&cell);
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcJewelryGridAdapters;

namespace {

cTSWinProcJewelryGrid *Whole(cITSWinProcJewelryGrid *face) { return static_cast<cTSWinProcJewelryGrid *>(face); }

} // namespace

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
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnCommand(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
uint32_t __fastcall Adapters::GetItemCount(Self *self) { return self->Self::GetItemCount(); }
bool __fastcall Adapters::PopulateCell(Self *self, void *, GridCell *cell, uint32_t index)
{
    return self->Self::PopulateCell(cell, index);
}
bool __fastcall Adapters::CreateCell(Self *self, void *, Window *window, GridCell *cell)
{
    return self->Self::CreateCell(window, cell);
}
bool __fastcall Adapters::IsWorn(Self *self, void *, const Key *key) { return self->Self::IsWorn(key); }
void __fastcall Adapters::GetItems(Face *face, void *, Keys *out, uint32_t ages, uint32_t genders)
{
    Whole(face)->Self::GetItems(out, ages, genders);
}
void __fastcall Adapters::AddItem(Face *face, void *, const Key *key) { Whole(face)->Self::AddItem(key); }
void __fastcall Adapters::RemoveItem(Face *face, void *, const Key *key) { Whole(face)->Self::RemoveItem(key); }
void __fastcall Adapters::GetSelected(Face *face, void *, Keys *out) { Whole(face)->Self::GetSelected(out); }
void __fastcall Adapters::Select(Face *face, void *, const Keys *keys) { Whole(face)->Self::Select(keys); }
void __fastcall Adapters::SetMultiSelect(Face *face, void *, bool multiSelect)
{
    Whole(face)->Self::SetMultiSelect(multiSelect);
}
void __fastcall Adapters::Refill(Face *face, void *, bool allBins) { Whole(face)->Self::Refill(allBins); }
GZServiceString *__fastcall Adapters::GetSelectedNames(Face *face, void *, GZServiceString *out)
{
    return new (out) GZServiceString(Whole(face)->Self::GetSelectedNames());
}
