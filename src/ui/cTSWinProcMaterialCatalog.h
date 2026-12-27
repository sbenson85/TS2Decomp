#pragma once
#include "cas/cTSModelMaterialEntry.h"
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ts/cTSObject.h"
#include "ui/cTSWinProcGrid.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cIGZString;
class cITSObjectSelector;
struct ServiceRefVector;

// cITSWinProcMaterialCatalog (iid 0x2c58baaf, 14 slots): the materials to choose from for one part (subset) of an object.
class cITSWinProcMaterialCatalog : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x2c58baaf;

    virtual bool Show() = 0;                                   // slot 3: false without a window
    virtual bool Hide() = 0;                                   // slot 4: the same
    virtual bool IsVisible() = 0;                              // slot 5
    virtual ifaces::cIGZWin *GetWindow() = 0;                  // slot 6
    virtual cITSModelMaterialEntry *GetSelectedMaterial() = 0; // slot 7: null for none
    // slot 8: selects the first entry that is the same material, and goes to its page; false when it isn't here.
    virtual bool SelectMaterial(cITSModelMaterialEntry *material) = 0;
    // slot 9: SetMaterials for the kind of object that `object` is; false for an object without a definition.
    virtual bool SetObject(cITSObject *object, const cIGZString *modelName, const cIGZString *subsetName) = 0;
    // slot 10: lists the materials of the subset, with none selected: by the model's name, or by the object's GUID when
    // that is empty. False when there are none; none are looked for without a subset.
    virtual bool SetMaterials(cITSObjectSelector *selector, const cIGZString *modelName, const cIGZString *subsetName) = 0;
    virtual void SetSize(uint32_t rows, uint32_t columns) = 0;             // slot 11: before the window is attached
    virtual uint32_t GetMaterialCount() = 0;                               // slot 12
    virtual cITSModelMaterialEntry *GetMaterialAt(uint32_t index) = 0;     // slot 13: null past the end
};

// cTSWinProcMaterialCatalog (0x188 bytes; RVAs 1.18.0.187): the grid of an object's materials in the design dialogs and in
// the catalogue's description callout. Custom materials can be hidden by a setting and removed with a button. The window
// that is its own window's user data is told about changes.
//   +0x000 cTSWinProcGrid (the game's vtable 0xe00e20, 46 slots; +0x08 0xe00edc, +0x0c 0xe00ef0)
//   +0x160 cITSWinProcMaterialCatalog (0xe00f04, 14 slots)
//
// A real class. Its constructor is hooked for the game's dialogs (0x6eb783, 0x7b9691, 0x7c77d3), so nothing reaches the
// game's own tables.
class cTSWinProcMaterialCatalog : public cTSWinProcGrid, public cITSWinProcMaterialCatalog {
public:
    static constexpr uint32_t kSize = 0x188;
    static constexpr uint32_t kOriginalVTable = 0xe00e20;
    static constexpr uint32_t kOriginalGridVTable = 0xe00edc;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xe00ef0;
    static constexpr uint32_t kOriginalCatalogVTable = 0xe00f04;

    static constexpr uint32_t kThumbnailScript = 0x3c605f86;
    static constexpr int32_t kRemoveButton = 10;
    static constexpr uint32_t kNoSelection = 0xffffffff;

    // What it tells its window's user data: a command with the window's id, or a message with the material.
    static constexpr int32_t kCommandSelectionChanged = static_cast<int32_t>(0xec58ba86);
    static constexpr uint32_t kMsgMaterialRemoved = 0x6ddac4a9;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnCatalogVTable();

    cTSWinProcMaterialCatalog();                    // 0x7c2132
    ~cTSWinProcMaterialCatalog() noexcept override; // 0x7c21fa (deleting: 0x7c22fc)

    // cIGZUnknown (all four faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7c2a42
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cTSWinProcGrid
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, folded 0x6e10d0: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7c347e: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x7c3378
    uint32_t GetItemCount() override { return static_cast<uint32_t>(mMaterials.size()); } // slot 25, folded 0x77f9e3
    bool PopulateCell(GridCell *cell, uint32_t index) override;                           // slot 27, 0x7c2f45
    bool CreateCell(ifaces::cIGZWin *parent, GridCell *cell) override;                    // slot 28, 0x7c233d
    void HideCell(GridCell *cell) override;                                               // slot 35, 0x7c24a9
    bool OnGridCommand(ifaces::cIGZWin *window, const WindowMessage *message) override;   // slot 39, 0x7c302c

    // cITSWinProcMaterialCatalog
    bool Show() override;                                            // slot 3, 0x7c3001
    bool Hide() override;                                            // slot 4, 0x7c2491
    bool IsVisible() override;                                       // slot 5, folded 0x661f79
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); }  // slot 6, folded 0x5da154
    cITSModelMaterialEntry *GetSelectedMaterial() override;          // slot 7, 0x7c2473
    bool SelectMaterial(cITSModelMaterialEntry *material) override;  // slot 8, 0x7c2db0
    bool SetObject(cITSObject *object, const cIGZString *modelName, const cIGZString *subsetName) override; // slot 9, 0x7c2511
    bool SetMaterials(cITSObjectSelector *selector, const cIGZString *modelName,
                      const cIGZString *subsetName) override;        // slot 10, 0x7c255b
    void SetSize(uint32_t rows, uint32_t columns) override;          // slot 11, folded 0x6e067c
    uint32_t GetMaterialCount() override { return GetItemCount(); }  // slot 12 (thunk 0x7c244b)
    cITSModelMaterialEntry *GetMaterialAt(uint32_t index) override;  // slot 13, 0x7c2456

    uint32_t mRowCount = 1;    // +0x164
    uint32_t mColumnCount = 5; // +0x168
    // DEVIATION(init): 0x7c2132 leaves these two unset. SetMaterials sets the first; UpdateRemoveButton the second before
    // it shows the button.
    uint32_t mSelectedIndex = kNoSelection; // +0x16c
    bool mIsMaterialInUse = false;          // +0x170: an object in the game wears the selected custom material
    std::vector<cRZAutoRefCount<cITSModelMaterialEntry>> mMaterials; // +0x174
    cRZAutoRefCount<cITSObjectSelector> mSelector;                   // +0x180
    cRZAutoRefCount<cITSObject> mObject;                             // +0x184: only for SetObject's callers

private:
    void AddMaterials(const ServiceRefVector &entries, const cIGZString *subsetName, bool allowsCustomContent,
                      uint32_t kind);
    void Select(uint32_t index, bool forcePage); // 0x7c2e2b
    void UpdateRemoveButton();                   // 0x7c299b
    void AskToRemove(cITSModelMaterialEntry *material);
    void ForgetRemoved(cITSModelMaterialEntry *material);
    void TellOwner(int32_t command);
};
static_assert(sizeof(cTSWinProcMaterialCatalog) == cTSWinProcMaterialCatalog::kSize, "size");
static_assert(offsetof(cTSWinProcMaterialCatalog, mRowCount) == 0x164, "layout");
static_assert(offsetof(cTSWinProcMaterialCatalog, mColumnCount) == 0x168, "layout");
static_assert(offsetof(cTSWinProcMaterialCatalog, mSelectedIndex) == 0x16c, "layout");
static_assert(offsetof(cTSWinProcMaterialCatalog, mIsMaterialInUse) == 0x170, "layout");
static_assert(offsetof(cTSWinProcMaterialCatalog, mMaterials) == 0x174, "layout");
static_assert(offsetof(cTSWinProcMaterialCatalog, mSelector) == 0x180, "layout");
static_assert(offsetof(cTSWinProcMaterialCatalog, mObject) == 0x184, "layout");

extern "C" const uint8_t cTSWinProcMaterialCatalog_Constructor; // 0x7c2132

extern "C" const OwnedVTable ts2_cTSWinProcMaterialCatalog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcMaterialCatalog_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcMaterialCatalog_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcMaterialCatalog_catalog_vftable;
inline const void *cTSWinProcMaterialCatalog::OwnVTable() { return &ts2_cTSWinProcMaterialCatalog_vftable; }
inline const void *cTSWinProcMaterialCatalog::OwnGridVTable() { return &ts2_cTSWinProcMaterialCatalog_grid_vftable; }
inline const void *cTSWinProcMaterialCatalog::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcMaterialCatalog_msgtarget_vftable;
}
inline const void *cTSWinProcMaterialCatalog::OwnCatalogVTable() { return &ts2_cTSWinProcMaterialCatalog_catalog_vftable; }
