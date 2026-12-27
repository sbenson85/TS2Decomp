#pragma once
#include "game/vtable.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinProc.h"
#include "gz/cRZAutoRefCount.h"
#include "gz/LoadUIScript.h"
#include "ifaces/cIGZWin.h"
#include "ts/cITSProduct.h"
#include "ui/cITSWinProcProductDescriptionPopup.h"
#include "ui/cTSWinProcGrid.h"

#include <cstdint>
#include <vector>

class cIGZWinBitmap;

// What the career and the aspiration rewards catalogs do alike, and their thumbnails. The game has each of these compiled
// into both classes, so none has an RVA of its own.
namespace rewards_catalog {

constexpr int32_t kButtonClicked = 0x287259f6; // WindowMessage::kCommand, param1

// The windows of a thumbnail's script.
enum ThumbnailControl : uint32_t {
    kFrame = 0xa001, // disabled while the reward can't be had
    kPicture = 0xa002,
    kButton = 0xa003,
    kAvailableMask = 0xa004, // their images have the shape the picture is cut to
    kUnavailableMask = 0xa005,
    kCareerIcon = 0xa006, // the career thumbnail's only
};

using ProductList = std::vector<cRZAutoRefCount<cITSProduct>>;
using DescriptionRef = cRZAutoRefCount<cITSWinProcProductDescriptionPopup>;

// ---- the thumbnails --------------------------------------------------------------------------------------------------

// The image of the window's bitmap `control` into `mask`, which stays as it is when there is no such bitmap.
void LoadMask(cIGZWin *window, uint32_t control, cRZAutoRefCount<cIGZBuffer> &mask);

// The product's picture in the size of `control`, grayed while the product can't be had, and cut to the mask for that
// state. Hides the control when there is no picture.
void ShowProductPicture(cIGZWinBitmap *control, cITSProduct *product, bool available, cIGZBuffer *availableMask,
                        cIGZBuffer *unavailableMask);

// ---- the catalogs ----------------------------------------------------------------------------------------------------

// Fills an empty list with the catalogue's objects that `isListed` takes.
void LoadProducts(ProductList &products, bool(__cdecl *isListed)(cITSProduct *));

// Asks for the callout of a product beside the grid, pointing at `cell`; makes it first when there is none.
void ShowDescription(cTSWinProcGrid &grid, DescriptionRef &description, cITSProduct *product, bool available,
                     uint32_t cell);
void HideDescription(const DescriptionRef &description);

// Tells the grid's parent which object the product selected in the grid sells.
void ReportSelection(cTSWinProcGrid &grid, cITSProduct *product, bool available);

// The cell's thumbnail by its interface, null for a cell without one.
template <class Thumbnail> cRZAutoRefCount<Thumbnail> ThumbnailOf(const cTSWinProcGrid::GridCell &cell)
{
    cRZAutoRefCount<Thumbnail> thumbnail;
    if (cell.mWinProc) cell.mWinProc->QueryInterface(Thumbnail::kIID, thumbnail.AsPPVoid());
    return thumbnail;
}

// Makes a thumbnail with the window of script `script` in `parent`.
template <class ThumbnailClass>
bool CreateThumbnail(ifaces::cIGZWin *parent, uint32_t script, cTSWinProcGrid::GridCell *cell)
{
    const cRZAutoRefCount<ThumbnailClass> thumbnail(new ThumbnailClass);
    if (!LoadUIScript(script, As<cIGZUnknown>(parent), thumbnail.Get(), nullptr, true)) return false;
    cell->mWindow = As<ifaces::cIGZWin>(thumbnail->GetWindow());
    cell->mWinProc = thumbnail.Get();
    return cell->mWindow && cell->mWinProc;
}

template <class Thumbnail>
void SetCellIndex(const cTSWinProcGrid::GridCell &cell, uint32_t index)
{
    if (cell.mWindow) cell.mWindow->SetID(index);
    if (const auto thumbnail = ThumbnailOf<Thumbnail>(cell)) thumbnail->SetCellIndex(index);
}

// Presses the button of the shown cell with the item `selected`, and releases the others'.
template <class Thumbnail> void ShowSelection(const cTSWinProcGrid &grid, int32_t selected)
{
    for (uint32_t i = 0; i < grid.mVisibleCellCount; ++i) {
        if (const auto thumbnail = ThumbnailOf<Thumbnail>(grid.mCells[i]))
            thumbnail->SetSelected(static_cast<int32_t>(thumbnail->GetProductIndex()) == selected);
    }
}

} // namespace rewards_catalog
