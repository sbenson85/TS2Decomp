#pragma once
// The list of a pet's coat layers in Create-a-Sim's panel of coats (cTSUICASComponentPetCoatColors): the layers, their
// grid and its thumbnails. RVAs are 1.18.0.187.
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"
#include "ui/cTSWinProcGrid2.h"
#include "ui/cTSWinProcGridThumbnail.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nTSUICAS {

class cTSUICASComponentPetCoatColors;

// One layer of a coat (0x94 bytes, vtable 0xde0028): a texture (the coat itself, or a marking's colour) and, on every
// layer but the first, the mask that says where it is. Both are families of overlays, by their GUIDs' texts.
class cTSUICASComponentPetCoatLayerEntry : public cRZUnknown {
public:
    static constexpr uint32_t kIid = 0xf15b2506;
    static constexpr uint32_t kSize = 0x94;
    static constexpr uint32_t kOriginalVTable = 0xde0028;
    static constexpr uint32_t kFullMask = 0xff;
    static const void *OwnVTable();

    explicit cTSUICASComponentPetCoatLayerEntry(cTSUICASComponentPetCoatColors *panel); // 0x601ac8: null for no names
    ~cTSUICASComponentPetCoatLayerEntry() override; // 0x601ce1 (deleting: slot 3, 0x601e74)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x602f64

    virtual const cRZString &GetTextureName();               // slot 6, 0x602245: what players know the family by
    virtual const cRZString &GetMaskName();                  // slot 7, 0x60220e
    virtual const cRZString &GetTexture() { return mTexture; } // slot 8 (folded 0x3ec390)
    virtual void SetTexture(const cRZString &texture);       // slot 10, 0x60305a
    virtual void SetTexture(const char *texture);            // slot 9, 0x603088
    virtual const cRZString &GetMask() { return mMask; }     // slot 11, 0x60220a
    virtual void SetMask(const cRZString &mask);             // slot 13, 0x60317f
    virtual void SetMask(const char *mask);                  // slot 12, 0x6031ad
    virtual uint32_t GetMaskAmount() { return mMaskAmount; } // slot 14 (folded 0x1e0950): up to kFullMask
    virtual void SetMaskAmount(uint32_t amount) { mMaskAmount = amount; } // slot 15 (folded 0x1e5370)

    cTSUICASComponentPetCoatColors *mPanel; // +0x08 not counted
    cRZString mTextureName;                 // +0x0c
    cRZString mMaskName;                    // +0x2c
    bool mHasTextureName = false;           // +0x4c looked up since the texture was set
    bool mHasMaskName = false;              // +0x4d
    uint32_t mMaskAmount = kFullMask;       // +0x50
    cRZString mTexture;                     // +0x54
    cRZString mMask;                        // +0x74
};
static_assert(sizeof(cTSUICASComponentPetCoatLayerEntry) == cTSUICASComponentPetCoatLayerEntry::kSize, "layout");
static_assert(offsetof(cTSUICASComponentPetCoatLayerEntry, mTextureName) == 0x0c, "layout");
static_assert(offsetof(cTSUICASComponentPetCoatLayerEntry, mHasTextureName) == 0x4c, "layout");
static_assert(offsetof(cTSUICASComponentPetCoatLayerEntry, mTexture) == 0x54, "layout");
static_assert(offsetof(cTSUICASComponentPetCoatLayerEntry, mMask) == 0x74, "layout");

using PetCoatLayerVector = std::vector<cRZAutoRefCount<cTSUICASComponentPetCoatLayerEntry>>;

// A row of the list (0x20 bytes, vtable 0xde0154): the layer's names on a button, with a frame while it is selected.
class cTSUICASComponentPetCoatLayerThumbnail : public cTSWinProcGridThumbnail {
public:
    static constexpr uint32_t kIid = 0x115b2117;
    static constexpr uint32_t kSize = 0x20;
    static constexpr uint32_t kOriginalVTable = 0xde0154;
    static constexpr uint32_t kSelectionFrame = 0xaa; // the frame's id in the thumbnail's window
    static const void *OwnVTable();

    cTSUICASComponentPetCoatLayerThumbnail();                    // 0x601b17
    ~cTSUICASComponentPetCoatLayerThumbnail() noexcept override; // 0x601d25 (deleting: slot 5, 0x601e96)

    bool QueryInterface(uint32_t riid, void **ppv) override;                      // slot 0, 0x602f92
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x603b5a: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x603b9f: detached
    uint32_t GetItemId() override { return mIndex; }  // slot 25 (folded 0x149d00)
    void SetSelected(bool selected) override;         // slot 27, 0x603041
    uint32_t GetPictureId() override { return 0xbb; } // slot 28, 0x6021f1
    uint32_t GetButtonId() override { return 0xcc; }  // slot 29, 0x6021e7

    void SetLayer(cTSUICASComponentPetCoatLayerEntry *layer, uint32_t index); // 0x6030b3: null for an empty row

    uint32_t mIndex = 0;                                       // +0x14 the layer's in the coat
    cRZAutoRefCount<cIGZWinBtn> mSelectionFrame;               // +0x18
    cRZAutoRefCount<cTSUICASComponentPetCoatLayerEntry> mLayer; // +0x1c
};
static_assert(sizeof(cTSUICASComponentPetCoatLayerThumbnail) == cTSUICASComponentPetCoatLayerThumbnail::kSize, "layout");
static_assert(offsetof(cTSUICASComponentPetCoatLayerThumbnail, mSelectionFrame) == 0x18, "layout");
static_assert(offsetof(cTSUICASComponentPetCoatLayerThumbnail, mLayer) == 0x1c, "layout");

// The list (0x164 bytes; vtables +0 0xde006c, +0x08 0xde012c, +0x0c 0xde0140): one layer is selected at a time.
class cTSUICASComponentPetCoatLayersGrid : public cTSWinProcGrid2 {
public:
    static constexpr uint32_t kSize = 0x164;
    static constexpr uint32_t kOriginalVTable = 0xde006c;
    static constexpr uint32_t kOriginalGridVTable = 0xde012c;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xde0140;
    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();

    explicit cTSUICASComponentPetCoatLayersGrid(const PetCoatLayerVector *layers); // 0x601b4d
    ~cTSUICASComponentPetCoatLayersGrid() noexcept override; // 0x601d82 (deleting: slot 5, 0x601eb5)

    uint32_t GetItemCount() override { return static_cast<uint32_t>(mLayers->size()); } // slot 25, 0x6021fb
    bool PopulateCell(GridCell *cell, uint32_t index) override;                         // slot 27, 0x6031d8
    cTSWinProcGridThumbnail *CreateThumbnail() override;                                // slot 46, 0x602092

    // 0x602fd0: `atPageStart` for the grid's own scrolling, which puts the layer's page in view; without it the list moves on
    // only as far as it must to show the layer.
    void SelectLayer(uint32_t index, bool atPageStart);

    const PetCoatLayerVector *mLayers; // +0x160 the panel's
};
static_assert(sizeof(cTSUICASComponentPetCoatLayersGrid) == cTSUICASComponentPetCoatLayersGrid::kSize, "layout");
static_assert(offsetof(cTSUICASComponentPetCoatLayersGrid, mLayers) == 0x160, "layout");

// The game's RVAs of the slots 0 (src/hook/tables/TSUICAS.cpp).
struct PetCoatLayersAdapters {
    static bool __fastcall QueryEntry(cTSUICASComponentPetCoatLayerEntry *self, void *, uint32_t riid, void **ppv);
    static bool __fastcall QueryThumbnail(cTSUICASComponentPetCoatLayerThumbnail *self, void *, uint32_t riid, void **ppv);
};

} // namespace nTSUICAS
