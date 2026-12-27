#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

struct CollectionItemId;
namespace ifaces {
class cIGZWin;
}
namespace nTSCASCore {
class cITSBinInfo;
}

// cITSWinProcCollectionsCatalog (iid 0xccacf467): the +0x160 face of the grid of the player's collections, through which the
// build and buy panels, the spell book, the Sim editor and the dialog that picks a collection use it. `notify`: the grid's
// parent is told that another collection is selected (cTSWinProcCollectionsCatalog::kSelectionChanged).
class cITSWinProcCollectionsCatalog : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xccacf467;

    virtual ifaces::cIGZWin *GetWindow() = 0;                      // slot 3
    virtual void Refresh() = 0;                                    // slot 4: lists the collections again
    virtual void SetGridSize(uint32_t rows, uint32_t columns) = 0; // slot 5: before the window is loaded
    virtual void SetTypeMask(uint32_t types) = 0;                  // slot 6: of nTSCASCore's bin types
    virtual void SetItem(const CollectionItemId *item) = 0;        // slot 7: collections that have it can't be picked
    virtual void SetShowsHidden(bool shows) = 0;                   // slot 8
    virtual void SelectFirstWithoutItem(bool notify) = 0;          // slot 9: the first collection when there is no item
    virtual void Deselect(bool notify) = 0;                        // slot 10
    virtual void SetResizable(bool resizable) = 0;                 // slot 11
    virtual void SetThumbnailMargins(int32_t x, int32_t y) = 0;    // slot 12
    virtual void SetThumbnailScript(uint32_t script) = 0;          // slot 13
    virtual uint32_t GetSelectedTypeMask() = 0;                    // slot 14: 0 with none selected
    virtual uint32_t GetTypeMask() = 0;                            // slot 15
    // Slots 16 and 17 have the same body; not counted, null with none selected.
    virtual nTSCASCore::cITSBinInfo *GetSelectedBin() = 0;
    virtual nTSCASCore::cITSBinInfo *GetSelectedCollection() = 0;
    virtual uint32_t GetCollectionCount() = 0;                     // slot 18
};
