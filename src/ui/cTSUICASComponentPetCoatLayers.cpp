// The list of a pet's coat layers (src/ui/cTSUICASComponentPetCoatLayers.h).
#include "ui/cTSUICASComponentPetCoatLayers.h"

#include "ui/cTSUICASComponentPetCoatColors.h"

#pragma comment(linker, "/alternatename:_ts2_PetCoatLayerEntry_vftable=??_7cTSUICASComponentPetCoatLayerEntry@nTSUICAS@@6B@")
#pragma comment(linker, "/alternatename:_ts2_PetCoatLayerThumbnail_vftable=??_7cTSUICASComponentPetCoatLayerThumbnail@nTSUICAS@@6B@")
#pragma comment(linker, "/alternatename:_ts2_PetCoatLayersGrid_vftable=??_7cTSUICASComponentPetCoatLayersGrid@nTSUICAS@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_PetCoatLayersGrid_grid_vftable=??_7cTSUICASComponentPetCoatLayersGrid@nTSUICAS@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_PetCoatLayersGrid_msgtarget_vftable=??_7cTSUICASComponentPetCoatLayersGrid@nTSUICAS@@6BcIGZMessageTarget@@@")

extern "C" const OwnedVTable ts2_PetCoatLayerEntry_vftable;
extern "C" const OwnedVTable ts2_PetCoatLayerThumbnail_vftable;
extern "C" const OwnedVTable ts2_PetCoatLayersGrid_vftable;
extern "C" const OwnedVTable ts2_PetCoatLayersGrid_grid_vftable;
extern "C" const OwnedVTable ts2_PetCoatLayersGrid_msgtarget_vftable;

namespace nTSUICAS {

const void *cTSUICASComponentPetCoatLayerEntry::OwnVTable() { return &ts2_PetCoatLayerEntry_vftable; }
const void *cTSUICASComponentPetCoatLayerThumbnail::OwnVTable() { return &ts2_PetCoatLayerThumbnail_vftable; }
const void *cTSUICASComponentPetCoatLayersGrid::OwnVTable() { return &ts2_PetCoatLayersGrid_vftable; }
const void *cTSUICASComponentPetCoatLayersGrid::OwnGridVTable() { return &ts2_PetCoatLayersGrid_grid_vftable; }
const void *cTSUICASComponentPetCoatLayersGrid::OwnMsgTargetVTable() { return &ts2_PetCoatLayersGrid_msgtarget_vftable; }

// ---- cTSUICASComponentPetCoatLayerEntry ------------------------------------------------------------------------------

cTSUICASComponentPetCoatLayerEntry::cTSUICASComponentPetCoatLayerEntry(cTSUICASComponentPetCoatColors *panel) : mPanel(panel) {}

cTSUICASComponentPetCoatLayerEntry::~cTSUICASComponentPetCoatLayerEntry() {}

bool cTSUICASComponentPetCoatLayerEntry::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIid) return cRZUnknown::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

const cRZString &cTSUICASComponentPetCoatLayerEntry::GetTextureName()
{
    if (!mHasTextureName && mPanel) {
        mPanel->GetFamilyName(mTexture, &mTextureName);
        mHasTextureName = true;
    }
    return mTextureName;
}

const cRZString &cTSUICASComponentPetCoatLayerEntry::GetMaskName()
{
    if (!mHasMaskName && mPanel) {
        mPanel->GetFamilyName(mMask, &mMaskName);
        mHasMaskName = true;
    }
    return mMaskName;
}

void cTSUICASComponentPetCoatLayerEntry::SetTexture(const cRZString &texture)
{
    if (texture.mString == mTexture.mString) return;
    mTexture.mString = texture.mString;
    mHasTextureName = false;
}

void cTSUICASComponentPetCoatLayerEntry::SetTexture(const char *texture)
{
    if (mTexture.mString == texture) return;
    mTexture.mString = texture;
    mHasTextureName = false;
}

void cTSUICASComponentPetCoatLayerEntry::SetMask(const cRZString &mask)
{
    if (mask.mString == mMask.mString) return;
    mMask.mString = mask.mString;
    mHasMaskName = false;
}

void cTSUICASComponentPetCoatLayerEntry::SetMask(const char *mask)
{
    if (mMask.mString == mask) return;
    mMask.mString = mask;
    mHasMaskName = false;
}

// ---- cTSUICASComponentPetCoatLayerThumbnail --------------------------------------------------------------------------

cTSUICASComponentPetCoatLayerThumbnail::cTSUICASComponentPetCoatLayerThumbnail() {}

cTSUICASComponentPetCoatLayerThumbnail::~cTSUICASComponentPetCoatLayerThumbnail() noexcept {}

bool cTSUICASComponentPetCoatLayerThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIid) return cTSWinProcGridThumbnail::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

bool cTSUICASComponentPetCoatLayerThumbnail::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcGridThumbnail::OnGenMessage5(window, message)) return false;
    mWindow->GetChildInterfaceRecursive(kSelectionFrame, cIGZWinBtn::kIID, mSelectionFrame.AsPPVoid());
    return true;
}

bool cTSUICASComponentPetCoatLayerThumbnail::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mSelectionFrame.Assign(nullptr);
    mLayer.Assign(nullptr);
    return cTSWinProcGridThumbnail::OnGenMessage6(window, message);
}

void cTSUICASComponentPetCoatLayerThumbnail::SetSelected(bool selected)
{
    if (mSelectionFrame) mSelectionFrame->GetWindow()->SetVisible(selected);
}

void cTSUICASComponentPetCoatLayerThumbnail::SetLayer(cTSUICASComponentPetCoatLayerEntry *layer, uint32_t index)
{
    mLayer.Assign(layer);
    mIndex = index;
    SetSelected(false);
    cRZString caption;
    if (mLayer) {
        if (mLayer->GetMask().IsEmpty())
            caption.Sprintf("%s", mLayer->GetTextureName().ToChar());
        else
            caption.Sprintf("%s, %s", mLayer->GetTextureName().ToChar(), mLayer->GetMaskName().ToChar());
    }
    if (mButton) mButton->SetCaption(&caption);
}

// ---- cTSUICASComponentPetCoatLayersGrid ------------------------------------------------------------------------------

cTSUICASComponentPetCoatLayersGrid::cTSUICASComponentPetCoatLayersGrid(const PetCoatLayerVector *layers) : mLayers(layers)
{
    mScrollStep = 1;
    // The first layer, which the others lie on, is at the bottom.
    SetFlags(kFlagVerticalScrollbar | kFlagBottomToTop | kFlagReverseScrollbar, true);
}

cTSUICASComponentPetCoatLayersGrid::~cTSUICASComponentPetCoatLayersGrid() noexcept {}

bool cTSUICASComponentPetCoatLayersGrid::PopulateCell(GridCell *cell, uint32_t index)
{
    if (!cell->mWinProc || index >= mLayers->size()) return false;
    cRZAutoRefCount<cTSUICASComponentPetCoatLayerThumbnail> thumbnail;
    if (!cell->mWinProc->QueryInterface(cTSUICASComponentPetCoatLayerThumbnail::kIid, thumbnail.AsPPVoid())) return false;
    thumbnail->SetLayer((*mLayers)[index].Get(), index);
    return true;
}

cTSWinProcGridThumbnail *cTSUICASComponentPetCoatLayersGrid::CreateThumbnail() { return new cTSUICASComponentPetCoatLayerThumbnail; }

void cTSUICASComponentPetCoatLayersGrid::SelectLayer(uint32_t index, bool atPageStart)
{
    ClearSelection();
    UpdateLayout();
    SetItemSelected(index, true, false, atPageStart);
    if (atPageStart || IsIndexVisible(index)) return;
    const uint32_t step = mScrollStep != 0 ? mScrollStep : mVisibleCellCount;
    SetPage(index < mVisibleCellCount ? 0 : (index - mVisibleCellCount + 1) / step);
}

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

bool __fastcall PetCoatLayersAdapters::QueryEntry(cTSUICASComponentPetCoatLayerEntry *self, void *, uint32_t riid, void **ppv)
{
    return self->cTSUICASComponentPetCoatLayerEntry::QueryInterface(riid, ppv);
}
bool __fastcall PetCoatLayersAdapters::QueryThumbnail(cTSUICASComponentPetCoatLayerThumbnail *self, void *, uint32_t riid,
                                                      void **ppv)
{
    return self->cTSUICASComponentPetCoatLayerThumbnail::QueryInterface(riid, ppv);
}

} // namespace nTSUICAS
