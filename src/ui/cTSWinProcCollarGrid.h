#pragma once
#include "cas/cTSMeshOverlayEntry.h"
#include "game/owned.h"
#include "ui/cTSWinProcGrid2.h"
#include "ui/cTSWinProcGridThumbnail.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cIGZBuffer;
namespace jewelry {
class cITSShoppingCart;
}

// The collars of the pet shop: Create-a-Sim mesh overlays.
using CollarRef = cRZAutoRefCount<nTSCASCore::cITSMeshOverlayEntry>;
using CollarVector = std::vector<CollarRef>;

// cTSWinProcCollarThumbnail (iid 0xd19c0dd2, 0x24 bytes, game vtable 0xe0134c, 30 slots; RVAs 1.18.0.187): one collar in
// a cTSWinProcCollarGrid: its picture, and the marks of one that is in the cart or that the pet has.
class cTSWinProcCollarThumbnail : public cTSWinProcGridThumbnail {
public:
    static constexpr uint32_t kIID = 0xd19c0dd2;
    static constexpr uint32_t kSize = 0x24;
    static constexpr uint32_t kOriginalVTable = 0xe0134c;

    static constexpr uint32_t kInCartMark = 7; // windows of the script
    static constexpr uint32_t kOwnedMark = 8;

    static const void *OwnVTable();

    cTSWinProcCollarThumbnail();                    // inline in cTSWinProcCollarGrid::CreateThumbnail
    ~cTSWinProcCollarThumbnail() noexcept override; // 0x7c57a8 (deleting: 0x7c580e)

    bool QueryInterface(uint32_t riid, void **ppv) override;                      // slot 0, 0x7c59cb
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7c5bcf
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7c5c56
    uint32_t GetItemId() override { return mIndex; }                              // slot 25, folded 0x149d00

    void SetCart(jewelry::cITSShoppingCart *cart) { mCart = cart; }           // folded 0x458280
    void SetCollar(uint32_t index, nTSCASCore::cITSMeshOverlayEntry *collar); // 0x7c5b01
    void Refresh();                                                           // 0x7c59f5

    uint32_t mIndex = 0;                                 // +0x14: in the grid's collars
    nTSCASCore::cITSMeshOverlayEntry *mCollar = nullptr; // +0x18: not counted
    cRZAutoRefCount<cIGZBuffer> mMask;                   // +0x1c: the script's picture, the shape of ours
    jewelry::cITSShoppingCart *mCart = nullptr;          // +0x20: not counted
};

static_assert(sizeof(cTSWinProcCollarThumbnail) == cTSWinProcCollarThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcCollarThumbnail, mIndex) == 0x14, "layout");
static_assert(offsetof(cTSWinProcCollarThumbnail, mCollar) == 0x18, "layout");
static_assert(offsetof(cTSWinProcCollarThumbnail, mMask) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcCollarThumbnail, mCart) == 0x20, "layout");

// cTSWinProcCollarGrid (iid 0xb19c0cb3, 0x168 bytes; game vtables 0xe01264, +0x08 0xe01324, +0x0c 0xe01338): a grid of
// collars, the ones for sale or the ones picked. An item's id is its place in the vector.
class cTSWinProcCollarGrid : public cTSWinProcGrid2 {
public:
    static constexpr uint32_t kIID = 0xb19c0cb3;
    static constexpr uint32_t kSize = 0x168;
    static constexpr uint32_t kOriginalVTable = 0xe01264;
    static constexpr uint32_t kOriginalGridVTable = 0xe01324;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xe01338;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();

    // 0x7c5733: on `window` straight away, when there is one.
    explicit cTSWinProcCollarGrid(ifaces::cIGZWinGen *window);
    ~cTSWinProcCollarGrid() noexcept override; // 0x7c578f (deleting: 0x7c57ec)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7c598d
    uint32_t GetItemCount() override;                        // slot 25, folded 0x77c12d
    bool PopulateCell(GridCell *cell, uint32_t index) override; // slot 27, 0x7c5b3d
    cTSWinProcGridThumbnail *CreateThumbnail() override;        // slot 46, 0x7c582d

    void SetCollars(const CollarVector *collars);                  // 0x7c5b17: kept by address, and shown
    nTSCASCore::cITSMeshOverlayEntry *GetSelectedCollar() const;   // 0x7c587a: null without one
    bool GetSelectedKey(cGZPersistResourceKey *key) const;         // 0x7c589b: of its skin entry; false without one
    void GetSelectedCollars(CollarVector *out);                    // 0x7c58e2: added to `out`

    const CollarVector *mCollars = nullptr; // +0x160: the dialog's
    jewelry::cITSShoppingCart *mCart = nullptr;    // +0x164: the dialog's; its thumbnails are given it
};

static_assert(sizeof(cTSWinProcCollarGrid) == cTSWinProcCollarGrid::kSize, "size");
static_assert(offsetof(cTSWinProcCollarGrid, mCollars) == 0x160, "layout");
static_assert(offsetof(cTSWinProcCollarGrid, mCart) == 0x164, "layout");

extern "C" const uint8_t cTSWinProcCollarThumbnail_Destructor; // 0x7c57a8
extern "C" const uint8_t cTSWinProcCollarGrid_Constructor;     // 0x7c5733
extern "C" const uint8_t cTSWinProcCollarGrid_Destructor;      // 0x7c578f

extern "C" const OwnedVTable ts2_cTSWinProcCollarThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCollarGrid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCollarGrid_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCollarGrid_msgtarget_vftable;
inline const void *cTSWinProcCollarThumbnail::OwnVTable() { return &ts2_cTSWinProcCollarThumbnail_vftable; }
inline const void *cTSWinProcCollarGrid::OwnVTable() { return &ts2_cTSWinProcCollarGrid_vftable; }
inline const void *cTSWinProcCollarGrid::OwnGridVTable() { return &ts2_cTSWinProcCollarGrid_grid_vftable; }
inline const void *cTSWinProcCollarGrid::OwnMsgTargetVTable() { return &ts2_cTSWinProcCollarGrid_msgtarget_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcPetDialogs.cpp): each runs the member qualified; the calls inside stay
// virtual, as the original's.
struct cTSWinProcCollarThumbnailAdapters {
    using Self = cTSWinProcCollarThumbnail;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall SetCollar(Self *self, void *, uint32_t index, nTSCASCore::cITSMeshOverlayEntry *collar);
    static void __fastcall Refresh(Self *self);
};

struct cTSWinProcCollarGridAdapters {
    using Self = cTSWinProcCollarGrid;
    using GridCell = cTSWinProcGrid::GridCell;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall PopulateCell(Self *self, void *, GridCell *cell, uint32_t index);
    static cTSWinProcGridThumbnail *__fastcall CreateThumbnail(Self *self);
    static void __fastcall SetCollars(Self *self, void *, const CollarVector *collars);
    static nTSCASCore::cITSMeshOverlayEntry *__fastcall GetSelectedCollar(Self *self);
    static bool __fastcall GetSelectedKey(Self *self, void *, cGZPersistResourceKey *key);
    static void __fastcall GetSelectedCollars(Self *self, void *, CollarVector *out);
};
