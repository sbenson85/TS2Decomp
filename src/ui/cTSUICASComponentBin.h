#pragma once
// cTSUICASComponentBin: the panel of a sim editor that shows the ready-made Sims of a bin, whole or only their heads, and
// puts the one that is clicked on the edited Sim until it is accepted or taken back. RVAs are 1.18.0.187.
//
// A real class, hooked at its RVAs too: the panel of pets (cTSUICASComponentPetBin) is still the game's and derives from it.
#include "cas/cTSBinInfo.h"
#include "cas/cTSCASSystem.h" // CASItem
#include "cas/cTSSimOutfitData.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cIGZWinGrid.h"
#include "ui/cITSUICASComponentBin.h"
#include "ui/cTSUICASComponent.h"

#include <cstddef>
#include <cstdint>
#include <unordered_map>

namespace nTSCASCore {
class cITSSimFragment;
} // namespace nTSCASCore

namespace nTSUICAS {

// cTSUICASComponentBin (0x2c8 bytes; vtables +0 0xddea70, +0xf8 0xdded60, +0x168 0xdded78, +0x16c 0xddedd4, +0x290 0xddede8).
class cTSUICASComponentBin : public cTSUICASComponent, public cITSUICASComponentBin {
public:
    static constexpr uint32_t kSize = 0x2c8;
    static constexpr uint32_t kOriginalVTable = 0xddea70;
    static constexpr uint32_t kOriginalHandlerVTable = 0xdded60;
    static constexpr uint32_t kOriginalComponentVTable = 0xdded78;
    static constexpr uint32_t kOriginalFilterVTable = 0xddedd4;
    static constexpr uint32_t kOriginalBinVTable = 0xddede8;
    static const void *OwnVTable();
    static const void *OwnHandlerVTable();
    static const void *OwnComponentVTable();
    static const void *OwnFilterVTable();
    static const void *OwnBinVTable();
    static cITSUICASComponent *__cdecl Create(); // 0x5fc8ce: the director's factory

    using Outfit = nTSCASCore::cITSSimOutfitData;

    // The controls of the panel's script.
    static constexpr uint32_t kGridWindow = 0x4011;
    static constexpr uint32_t kNextPageButton = 0x4009;
    static constexpr uint32_t kPreviousPageButton = 0x4008;
    static constexpr uint32_t kPageScrollbar = 0xec8d06ff;
    static constexpr uint32_t kAcceptButton = 0x4c6ca66d;
    static constexpr uint32_t kCancelButton = 0x2c6ca64e;
    // The id of an item's thumbnail: this and the item's place in the bin.
    static constexpr uint32_t kFirstItemId = 0x20000000;
    // The panel's flags (SetFlags).
    static constexpr uint32_t kFlagHidesProduct = 0x1;    // no badge of the pack on the thumbnails
    static constexpr uint32_t kFlagOnlyOutfitParts = 0x2; // the Sims are drawn without the parts their outfits lack

    cTSUICASComponentBin();                    // 0x5fc01a
    ~cTSUICASComponentBin() noexcept override; // 0x5fc0c6 (deleting: slot 170, 0x5fc18d)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x5fcc7a
    uint32_t AddRef() override { return cTSUICASComponent::AddRef(); }
    uint32_t Release() override { return cTSUICASComponent::Release(); }

    // cTSUICASComponent
    void RefreshItems() override { Open(); } // slot 175 (folded 0x5ec867)

    virtual void SelectOutfit(Outfit *outfit); // slot 183, 0x5fccde: puts it on the edited Sim; nothing for null
    virtual void Accept(uint32_t buttonId);    // slot 184, 0x5fca39: the button's handler
    virtual void Cancel(uint32_t buttonId);    // slot 185, 0x5fc9e4: likewise; takes a whole Sim back
    virtual bool ChooseBin() { return false; } // slot 186 (folded 0x147480): asked for a bin (SetBin) when there is none

    // cITSUICASComponent
    bool Init(cITSUISimEditor *editor) override;                // slot 3, 0x5fcb47
    bool Shutdown() override;                                   // slot 4, 0x5fcdd3
    bool Open() override;                                       // slot 6, 0x5fc1af: also to show the items again
    bool Close() override;                                      // slot 7, 0x5fc857
    void NotifyPanels(uint32_t event) override;                 // slot 8, 0x5fcf79: SimEditorChange bits
    bool GetSelectedKey(cGZPersistResourceKey *key) override;   // slot 13, 0x5fc917: false when it is on another page
    bool SelectItem(const cGZPersistResourceKey *key) override; // slot 14, 0x5fcd6b: an outfit's key

    // cITSUICASComponentBin
    void SetShowsWholeSims(bool whole) override;                             // slot 3, 0x5fcd54
    void SetBin(nTSCASCore::cITSBinInfo *bin) override { mBin.Assign(bin); } // slot 4 (0x210999)
    cITSUICASComponent *GetComponent() override { return this; }             // slot 5 (folded 0x5f2c13)

    Outfit *FindOutfit(const cGZPersistResourceKey *key); // 0x5fc880: of all items; null without one
    void OnPageButton(uint32_t buttonId);                 // 0x5fca85
    void OnItemButton(uint32_t buttonId);                 // 0x5fcabb
    void UpdateAcceptButton();                            // 0x5fce03: only with something picked can it be accepted
    void UpdateToggles();                                 // 0x5fce2d: the selected item's button stays down

    cRZAutoRefCount<cIGZWinGrid> mGrid;                       // +0x294
    std::unordered_map<uint32_t, nTSCASCore::CASItem> mItems; // +0x298 by the thumbnail's id
    cRZAutoRefCount<Outfit> mSelectedOutfit;                  // +0x2b8
    cRZAutoRefCount<nTSCASCore::cITSBinInfo> mBin;            // +0x2bc
    bool mShowsWholeSims = true;                              // +0x2c0
    bool mHasPicked = false; // +0x2c1: since the panel opened. DEVIATION(init): 0x5fc01a leaves it as the memory had it
    bool mPrefersCollection = false;                          // +0x2c2: the catalog's collection, when there is one, over mBin
    uint32_t mBinType = nTSCASCore::kBinGameSim;              // +0x2c4: what to list without a bin

private:
    Outfit *FindItemOutfit(uint32_t id) const; // null when `id` is no item's
    bool IsSelected(Outfit *outfit) const;
    void ListItems();
    void ShowPage();
    void ShowItem(const cRZString &name, uint32_t id, int32_t column, int32_t row, bool showsHidden);
};
static_assert(sizeof(cTSUICASComponentBin) == cTSUICASComponentBin::kSize, "layout");
static_assert(offsetof(cTSUICASComponentBin, mGrid) == 0x294, "layout");
static_assert(offsetof(cTSUICASComponentBin, mSelectedOutfit) == 0x2b8, "layout");
static_assert(offsetof(cTSUICASComponentBin, mBinType) == 0x2c4, "layout");

// ---- free helpers of the panels --------------------------------------------------------------------------------------

// 0x74c6ed: a copy of `outfit` with what is on the Sim's head alone, worn as everyday clothes, asked for `iid`. False
// without an outfit.
bool __cdecl CopyHeadOfOutfit(nTSCASCore::cITSSimOutfitData *outfit, uint32_t iid, void **out);

// 0x74ddd5: the description of an outfit's picture, asked for `iid`: the face when it has no clothes, else all of the Sim.
// `isLotOutfit`: the picture is kept with the lot, under the outfit's key. False without an outfit.
bool __cdecl CreateOutfitThumbnailContext(nTSCASCore::cITSSimOutfitData *outfit, uint32_t iid, void **out, bool isLotOutfit,
                                          nTSCASCore::cITSSimFragment *fragment);

// 0x74e83d: the name of a sim fragment, and with `details` what DescribeFragment says of it. `out` stays without a fragment.
void __cdecl GetFragmentTooltip(nTSCASCore::cITSSimFragment *fragment, cIGZString *out, bool details);
// 0xb60ed0: for testers, the keys of a sim fragment and what its bin is, appended to `out`; nothing without a fragment.
void __cdecl DescribeFragment(nTSCASCore::cITSSimFragment *fragment, cIGZString *out);
// 0xb60c40: for testers, the name of a bin's type (nTSCASCore::BinType).
cRZString __cdecl BinTypeName(uint32_t type);

// How AppendKey writes a word of a key: decimal without kKeyHex.
enum KeyFormat : uint32_t {
    kKeyHex = 0x1,          // 0x and the digits
    kKeyPadded = 0x2,       // eight of them
    kKeyUpperCase = 0x4,
    kKeyWithResource = 0x8, // the resource after the type, the group and the instance
};
// 0x9ccc5b: a resource key's words, with `separator` between them, appended to `out`.
void __cdecl AppendKey(const cGZPersistResourceKey *key, cIGZString *out, uint32_t format, const char *separator);

// 0xb5d160: the resource group of what players made.
uint32_t __cdecl CustomContentGroup();

// The constructor and destructor as C names for their hook rows (cTSUICASComponentBin.cpp, /alternatename).
extern "C" const uint8_t cTSUICASComponentBin_Constructor; // 0x5fc01a
extern "C" const uint8_t cTSUICASComponentBin_Destructor;  // 0x5fc0c6

extern "C" const OwnedVTable ts2_cTSUICASComponentBin_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentBin_handler_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentBin_component_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentBin_filter_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentBin_bin_vftable;
inline const void *cTSUICASComponentBin::OwnVTable() { return &ts2_cTSUICASComponentBin_vftable; }
inline const void *cTSUICASComponentBin::OwnHandlerVTable() { return &ts2_cTSUICASComponentBin_handler_vftable; }
inline const void *cTSUICASComponentBin::OwnComponentVTable() { return &ts2_cTSUICASComponentBin_component_vftable; }
inline const void *cTSUICASComponentBin::OwnFilterVTable() { return &ts2_cTSUICASComponentBin_filter_vftable; }
inline const void *cTSUICASComponentBin::OwnBinVTable() { return &ts2_cTSUICASComponentBin_bin_vftable; }

// The game's RVAs (src/hook/tables/cTSUICASComponentBin.cpp): the panel, or the face the slot belongs to, in ecx.
struct cTSUICASComponentBinAdapters {
    using Self = cTSUICASComponentBin;
    using Face = cITSUICASComponent;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static void __fastcall SelectOutfit(Self *self, void *, Self::Outfit *outfit);
    static void __fastcall Accept(Self *self, void *, uint32_t buttonId);
    static void __fastcall Cancel(Self *self, void *, uint32_t buttonId);
    static bool __fastcall Init(Face *face, void *, cITSUISimEditor *editor);
    static bool __fastcall Shutdown(Face *face);
    static bool __fastcall Open(Face *face);
    static bool __fastcall Close(Face *face);
    static void __fastcall NotifyPanels(Face *face, void *, uint32_t event);
    static bool __fastcall GetSelectedKey(Face *face, void *, cGZPersistResourceKey *key);
    static bool __fastcall SelectItem(Face *face, void *, const cGZPersistResourceKey *key);
    static void __fastcall SetShowsWholeSims(cITSUICASComponentBin *face, void *, bool whole);
    static Self::Outfit *__fastcall FindOutfit(Self *self, void *, const cGZPersistResourceKey *key);
    static void __fastcall OnPageButton(Self *self, void *, uint32_t buttonId);
    static void __fastcall OnItemButton(Self *self, void *, uint32_t buttonId);
    static void __fastcall UpdateAcceptButton(Self *self);
    static void __fastcall UpdateToggles(Self *self);
};

} // namespace nTSUICAS
