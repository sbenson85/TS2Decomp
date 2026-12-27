#pragma once
#include "game/owned.h"
#include "ui/cTSWinProcGrid2.h"
#include "ui/cTSWinProcGridThumbnail.h"
#include "ui/cTSWinProcMaterialCatalog.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cITSObject;
class cITSObjectSelector;

// cTSWinProcPetThumbnail (iid 0x71c8efe7, 0x18 bytes, game vtable 0xe0197c, 30 slots; RVAs 1.18.0.187): one look a pet in
// a cage or a bowl can have.
class cTSWinProcPetThumbnail : public cTSWinProcGridThumbnail {
public:
    static constexpr uint32_t kIID = 0x71c8efe7;
    static constexpr uint32_t kSize = 0x18;
    static constexpr uint32_t kOriginalVTable = 0xe0197c;

    static const void *OwnVTable();

    cTSWinProcPetThumbnail();                    // inline in the grid's CreateThumbnail
    ~cTSWinProcPetThumbnail() noexcept override; // cTSWinProcGridThumbnail's 0x601da0 (deleting: 0x7c7792)

    bool QueryInterface(uint32_t riid, void **ppv) override;                      // slot 0, 0x7c7a95
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7c7d86
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x7c7dc4
    uint32_t GetItemId() override { return mIndex; }                              // slot 25, folded 0x149d00

    // 0x7c7b24: the picture of the pet in this material; the developers' cheat adds the material's names.
    void SetMaterial(uint32_t index, cITSObjectSelector *selector, cITSModelMaterialEntry *material);

    uint32_t mIndex = ~0u; // +0x14: in the grid's materials
};

static_assert(sizeof(cTSWinProcPetThumbnail) == cTSWinProcPetThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcPetThumbnail, mIndex) == 0x14, "layout");

// cTSWinProcPurchaseContainedPetGrid (iid 0x71c8efd9, 0x178 bytes; game vtables 0xe01894, +0x08 0xe01954, +0x0c
// 0xe01968): the looks a contained pet can be bought in: the materials its object can wear.
class cTSWinProcPurchaseContainedPetGrid : public cTSWinProcGrid2 {
public:
    static constexpr uint32_t kIID = 0x71c8efd9;
    static constexpr uint32_t kSize = 0x178;
    static constexpr uint32_t kOriginalVTable = 0xe01894;
    static constexpr uint32_t kOriginalGridVTable = 0xe01954;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xe01968;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();

    // 0x7c766e: on `window` straight away, when there is one.
    cTSWinProcPurchaseContainedPetGrid(cITSObject *buyer, cITSObject *pet, ifaces::cIGZWinGen *window);
    ~cTSWinProcPurchaseContainedPetGrid() noexcept override; // 0x7c7700 (deleting: 0x7c77b1)

    bool QueryInterface(uint32_t riid, void **ppv) override;                      // slot 0, 0x7c7abf
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7c7d9b
    uint32_t GetItemCount() override;                                             // slot 25, 0x7c7a61
    bool PopulateCell(GridCell *cell, uint32_t index) override;                   // slot 27, 0x7c7cea
    cTSWinProcGridThumbnail *CreateThumbnail() override;                          // slot 46, 0x7c7a1c
    void UpdateLayout() override;                                                 // +0x08 slot 3, 0x7c7afd

    bool LoadMaterials();                          // 0x7c77d3: once; false without a buyer or a pet
    cITSModelMaterialEntry *GetSelectedMaterial(); // 0x7c7a6c: null without one

    cRZAutoRefCount<cITSObject> mBuyer;                              // +0x160
    cRZAutoRefCount<cITSObject> mPet;                                // +0x164
    cRZAutoRefCount<cITSWinProcMaterialCatalog> mCatalog;            // +0x168: never shown; it finds the materials
    std::vector<cRZAutoRefCount<cITSModelMaterialEntry>> mPetsOwn;   // +0x16c: what the pet wears as the dialog opens

private:
    void FillCatalog();
};

static_assert(sizeof(cTSWinProcPurchaseContainedPetGrid) == cTSWinProcPurchaseContainedPetGrid::kSize, "size");
static_assert(offsetof(cTSWinProcPurchaseContainedPetGrid, mBuyer) == 0x160, "layout");
static_assert(offsetof(cTSWinProcPurchaseContainedPetGrid, mPet) == 0x164, "layout");
static_assert(offsetof(cTSWinProcPurchaseContainedPetGrid, mCatalog) == 0x168, "layout");
static_assert(offsetof(cTSWinProcPurchaseContainedPetGrid, mPetsOwn) == 0x16c, "layout");

extern "C" const uint8_t cTSWinProcPurchaseContainedPetGrid_Constructor; // 0x7c766e
extern "C" const uint8_t cTSWinProcPurchaseContainedPetGrid_Destructor;  // 0x7c7700

extern "C" const OwnedVTable ts2_cTSWinProcPetThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPurchaseContainedPetGrid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPurchaseContainedPetGrid_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPurchaseContainedPetGrid_msgtarget_vftable;
inline const void *cTSWinProcPetThumbnail::OwnVTable() { return &ts2_cTSWinProcPetThumbnail_vftable; }
inline const void *cTSWinProcPurchaseContainedPetGrid::OwnVTable()
{
    return &ts2_cTSWinProcPurchaseContainedPetGrid_vftable;
}
inline const void *cTSWinProcPurchaseContainedPetGrid::OwnGridVTable()
{
    return &ts2_cTSWinProcPurchaseContainedPetGrid_grid_vftable;
}
inline const void *cTSWinProcPurchaseContainedPetGrid::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcPurchaseContainedPetGrid_msgtarget_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcPetDialogs.cpp): each runs the member qualified; the calls inside stay
// virtual, as the original's.
struct cTSWinProcPetThumbnailAdapters {
    using Self = cTSWinProcPetThumbnail;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall SetMaterial(Self *self, void *, uint32_t index, cITSObjectSelector *selector,
                                       cITSModelMaterialEntry *material);
};

struct cTSWinProcPurchaseContainedPetGridAdapters {
    using Self = cTSWinProcPurchaseContainedPetGrid;
    using GridCell = cTSWinProcGrid::GridCell;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static uint32_t __fastcall GetItemCount(Self *self);
    static bool __fastcall PopulateCell(Self *self, void *, GridCell *cell, uint32_t index);
    static cTSWinProcGridThumbnail *__fastcall CreateThumbnail(Self *self);
    static void __fastcall UpdateLayout(cITSWinProcGrid *face);
    static bool __fastcall LoadMaterials(Self *self);
    static cITSModelMaterialEntry *__fastcall GetSelectedMaterial(Self *self);
};
