#pragma once
// cTSUICASComponentPetCoatColors: Create-a-Sim's panel of a pet's coat, a list of layers with a panel of textures and one of
// masks for the layer that is selected. RVAs are 1.18.0.187.
#include "ui/ClothingDialogShared.h" // KeyLess
#include "ui/cITSUICASComponentOverlays.h"
#include "ui/cTSUICASComponent.h"
#include "ui/cTSUICASComponentPetCoatLayers.h"

#include <cstddef>
#include <cstdint>
#include <map>

namespace nTSUICAS {

// What the panel of coats is asked for. Only its own QueryInterface (0x602f00) names the id: nothing in the program
// asks for it.
class cITSUICASComponentPetCoatColors : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x713ba27b;

    virtual cITSUICASComponent *GetComponent() = 0; // slot 3: this panel, not counted
};

// cTSUICASComponentPetCoatColors (0x2b8 bytes; vtables +0 0xddfcac, +0xf8 0xddff8c, +0x168 0xddffa4, +0x16c 0xde0000, +0x290
// 0xde0014). The COM director makes the panel through Create (src/rz/COMDirectorData.cpp has the class id).
class cTSUICASComponentPetCoatColors : public cTSUICASComponent, public cITSUICASComponentPetCoatColors {
public:
    using Key = cGZPersistResourceKey;
    static constexpr uint32_t kSize = 0x2b8;
    static constexpr uint32_t kOriginalVTable = 0xddfcac;
    static constexpr uint32_t kOriginalHandlerVTable = 0xddff8c;
    static constexpr uint32_t kOriginalComponentVTable = 0xddffa4;
    static constexpr uint32_t kOriginalFilterVTable = 0xde0000;
    static constexpr uint32_t kOriginalCoatColorsVTable = 0xde0014;
    static const void *OwnVTable();
    static const void *OwnHandlerVTable();
    static const void *OwnComponentVTable();
    static const void *OwnFilterVTable();
    static const void *OwnCoatColorsVTable();
    static cITSUICASComponent *__cdecl Create(); // 0x60219e: the director's factory

    // The windows of the panel's script.
    static constexpr uint32_t kTexturesPanel = 0xd13bbec9;
    static constexpr uint32_t kMasksPanel = 0x713bb275;       // shown for a layer that lies on another
    static constexpr uint32_t kFirstLayerWindow = 0xb15c6b84; // shown in its place for the first layer
    static constexpr uint32_t kLayersWindow = 0xf13bb2f7;
    static constexpr uint32_t kMoveDownButton = 0xb15ba250; // towards the end of the layers
    static constexpr uint32_t kMoveUpButton = 0x713bc472;
    static constexpr uint32_t kAddButton = 0xb13bc4a0;
    static constexpr uint32_t kRemoveButton = 0xb13bc4b2;
    static constexpr uint32_t kCloseButton = 0xb1aed266;
    static constexpr uint32_t kDogFlagsWindow = 0x91ccc218;
    static constexpr uint32_t kCatFlagsWindow = 0x91ccc219;
    // The command the close button sends the window that handles the parent: param2 is the panel's id.
    static constexpr uint32_t kCloseRequested = 0x91af9d8c;

    cTSUICASComponentPetCoatColors();                    // 0x601a1c
    ~cTSUICASComponentPetCoatColors() noexcept override; // 0x601c29 (deleting: slot 170, 0x601e52)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x602f00
    uint32_t AddRef() override { return cTSUICASComponent::AddRef(); }
    uint32_t Release() override { return cTSUICASComponent::Release(); }

    bool DoMessage(cGZMessage *message) override; // slot 3, 0x6020c9
    void RefreshItems() override { Open(); }      // slot 175 (folded 0x5ec867)

    // cITSUICASComponent
    bool Init(cITSUISimEditor *editor) override; // slot 3, 0x602a84
    bool Shutdown() override;                    // slot 4, 0x603270
    bool Update(uint32_t time) override;         // slot 5, 0x602ed3: the edited pet gets the layers when they have changed
    bool Open() override;                        // slot 6, 0x601f18: the edited pet's layers
    void NotifyPanels(uint32_t event) override;  // slot 8, 0x6038d9: SimEditorChange bits

    // cITSUICASComponentPetCoatColors
    cITSUICASComponent *GetComponent() override { return this; } // slot 3 (folded 0x5f2c13)

    // 0x603904: what players know the family of overlays with the GUID `family` by, in `out`; empty for one that is none.
    void GetFamilyName(const cRZString &family, cRZString *out);

    // The buttons' handlers.
    void OnAdd(uint32_t buttonId);      // 0x60226b
    void OnRemove(uint32_t buttonId);   // 0x602403
    void OnMoveUp(uint32_t buttonId);   // 0x602485
    void OnMoveDown(uint32_t buttonId); // 0x602588
    void OnClose(uint32_t buttonId);    // 0x602686
    void OnCoatFlag(uint32_t buttonId); // 0x602358: one of kCoatFlagButtons

    cRZAutoRefCount<cITSUICASComponentOverlays> mTextures;     // +0x294
    cRZAutoRefCount<cITSUICASComponentOverlays> mMasks;        // +0x298
    cRZAutoRefCount<cTSUICASComponentPetCoatLayersGrid> mGrid; // +0x29c
    std::map<Key, cRZString, clothing::KeyLess> mFamilyNames;  // +0x2a0 made when first asked for
    PetCoatLayerVector mLayers;                                // +0x2a8 the first one covers the pet
    bool mLayersChanged = false;                               // +0x2b4 since the pet got them

private:
    using LayerEntry = cTSUICASComponentPetCoatLayerEntry;

    uint32_t GetSelectedIndex() const;    // 0x602234: past the layers when none is
    LayerEntry *GetSelectedLayer() const; // null when none is
    void ReadLayers();
    void ApplyLayers();                         // 0x6037a3
    void ShowLayer();                           // 0x603599: the selected one, in the two panels
    void OnLayerSelected();                     // 0x602864
    void OnTextureChosen(uint32_t panelId);     // 0x60270b; the id is not used, here and below
    void OnMaskChosen(uint32_t panelId);        // 0x60292b
    void OnMaskAmountChanged(uint32_t panelId); // 0x60287b
    void UpdateLayerButtons();                  // 0x603486
    void UpdateMasksPanel();                    // 0x60341f
    void UpdateFlagButtons();                   // 0x6032c1
    void SwapLayers(uint32_t from, uint32_t to, bool atPageStart);
    void RefreshBody();
    void ReadFamilyNames();
};
static_assert(sizeof(cTSUICASComponentPetCoatColors) == cTSUICASComponentPetCoatColors::kSize, "layout");
static_assert(offsetof(cTSUICASComponentPetCoatColors, mTextures) == 0x294, "layout");
static_assert(offsetof(cTSUICASComponentPetCoatColors, mFamilyNames) == 0x2a0, "layout");
static_assert(offsetof(cTSUICASComponentPetCoatColors, mLayers) == 0x2a8, "layout");
static_assert(offsetof(cTSUICASComponentPetCoatColors, mLayersChanged) == 0x2b4, "layout");

// The game's RVA of slot 0 (src/hook/tables/TSUICAS.cpp).
struct cTSUICASComponentPetCoatColorsAdapters {
    static bool __fastcall QueryInterface(cTSUICASComponentPetCoatColors *self, void *, uint32_t riid, void **ppv);
};

} // namespace nTSUICAS
