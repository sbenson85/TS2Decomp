#pragma once
// cTSUICASComponentSkinTone: Create-a-Sim's panel of skin tones. RVAs are 1.18.0.187.
#include "cas/cTSCASSystem.h" // CASItem
#include "cas/cTSSkinToneEntry.h"
#include "ui/cIGZWinGrid.h"
#include "ui/cTSUICASComponent.h"

#include <cstddef>
#include <cstdint>
#include <unordered_map>

namespace nTSUICAS {

class cITSUICASComponentSkinTone : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x0d123d4e;

    virtual cITSUICASComponent *GetComponent() = 0; // slot 3
};

// cTSUICASComponentSkinTone (0x2bc bytes; vtables +0 0xddf2e0, +0xf8 0xddf5c0, +0x168 0xddf5d8, +0x16c 0xddf634, +0x290
// 0xddf648). The COM director makes the panel through Create (src/rz/COMDirectorData.cpp has the class id).
class cTSUICASComponentSkinTone : public cTSUICASComponent, public cITSUICASComponentSkinTone {
public:
    static constexpr uint32_t kSize = 0x2bc;
    static constexpr uint32_t kOriginalVTable = 0xddf2e0;
    static constexpr uint32_t kOriginalHandlerVTable = 0xddf5c0;
    static constexpr uint32_t kOriginalComponentVTable = 0xddf5d8;
    static constexpr uint32_t kOriginalFilterVTable = 0xddf634;
    static constexpr uint32_t kOriginalSkinToneVTable = 0xddf648;
    static const void *OwnVTable();
    static const void *OwnHandlerVTable();
    static const void *OwnComponentVTable();
    static const void *OwnFilterVTable();
    static const void *OwnSkinToneVTable();
    static cITSUICASComponent *__cdecl Create(); // 0x5ff0d7: the director's factory

    // The controls of the panel's script.
    static constexpr uint32_t kGridWindow = 0x4011;
    static constexpr uint32_t kPreviousPageButton = 0x4008;
    static constexpr uint32_t kNextPageButton = 0x4009;
    static constexpr uint32_t kPageScrollbar = 0xec8d06ff;
    static constexpr uint32_t kCancelButton = 0x2c6ca64e;
    static constexpr uint32_t kAcceptButton = 0x4c6ca66d;
    static constexpr uint32_t kSettings = 0xaca52919; // the child whose captions hold them
    // The thumbnails' windows: this with the item's number in it.
    static constexpr uint32_t kFirstItemId = 0x20000000;

    cTSUICASComponentSkinTone();                    // 0x5fea37
    ~cTSUICASComponentSkinTone() noexcept override; // 0x5feabf (deleting: slot 170, 0x5feb4a)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x5ff548 (+0x290 thunk 0x5ff596)
    uint32_t AddRef() override { return cTSUICASComponent::AddRef(); }
    uint32_t Release() override { return cTSUICASComponent::Release(); }
    void RefreshItems() override { Open(); } // slot 175 (folded 0x5ec867)

    // cITSUICASComponent
    bool Init(cITSUISimEditor *editor) override;             // slot 3, 0x5ff41d
    bool Shutdown() override;                                // slot 4, 0x5ff5ac
    bool Update(uint32_t time) override;                     // slot 5 (folded 0x5efa3e)
    bool Open() override;                                    // slot 6, 0x5feb6c
    bool Close() override;                                   // slot 7, 0x5ff0be: hides the window
    void NotifyPanels(uint32_t event) override;              // slot 8, 0x5ff5cf
    bool GetSelectedKey(cGZPersistResourceKey *key) override; // slot 13, 0x5ff120: the skin tone's, if it is on the page

    // cITSUICASComponentSkinTone
    cITSUICASComponent *GetComponent() override { return this; } // slot 3 (folded 0x5f2c13)

    // The buttons' handlers.
    void OnPageButton(uint32_t buttonId); // 0x5ff25c
    void Cancel(uint32_t buttonId);       // 0x5ff1e5: the Sim has the skin tone again it had before one was picked
    void Accept(uint32_t buttonId);       // 0x5ff22e
    void OnItemButton(uint32_t buttonId); // 0x5ff292: the edited Sim gets the skin tone

    cRZAutoRefCount<cIGZWinGrid> mGrid;                       // +0x294
    std::unordered_map<uint32_t, nTSCASCore::CASItem> mItems; // +0x298 by the thumbnail's id
    // DEVIATION(init): 0x5fea37 leaves it unset; Init clears it.
    bool mHasPicked = false; // +0x2b8 a skin tone since the panel was opened

private:
    void ListItems();
    void ShowItem(uint32_t id, int32_t column, int32_t row, bool showsHidden);
    nTSCASCore::cITSSkinToneEntry *FindTone(uint32_t id) const; // not counted
    bool IsEdited(nTSCASCore::cITSSkinToneEntry *tone); // whether the edited Sim has it
};
static_assert(sizeof(cTSUICASComponentSkinTone) == cTSUICASComponentSkinTone::kSize, "layout");
static_assert(offsetof(cTSUICASComponentSkinTone, mGrid) == 0x294, "layout");
static_assert(offsetof(cTSUICASComponentSkinTone, mItems) == 0x298, "layout");
static_assert(offsetof(cTSUICASComponentSkinTone, mHasPicked) == 0x2b8, "layout");

// The game's RVA of slot 0 (src/hook/tables/TSUICAS.cpp).
struct cTSUICASComponentSkinToneAdapters {
    static bool __fastcall QueryInterface(cTSUICASComponentSkinTone *self, void *, uint32_t riid, void **ppv);
};

} // namespace nTSUICAS
