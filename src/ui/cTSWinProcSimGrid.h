#pragma once
#include "game/owned.h"
#include "ui/cTSWinProcGrid2.h"
#include "ui/cTSWinProcGridThumbnail.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

class cIGZBuffer;

// cTSWinProcSimGridThumbnail (iid 0xd170d949, 0x24 bytes, game vtable 0xe01590, 30 slots; RVAs 1.18.0.187): one sim or
// pet in a cTSWinProcSimGrid: its picture, its name as the tooltip, and the windows that mark its gender.
class cTSWinProcSimGridThumbnail : public cTSWinProcGridThumbnail {
public:
    static constexpr uint32_t kIID = 0xd170d949;
    static constexpr uint32_t kSize = 0x24;
    static constexpr uint32_t kOriginalVTable = 0xe01590;

    static constexpr uint32_t kGender0Mark = 0xdd; // shown for a neighbour that IsGender0
    static constexpr uint32_t kGender1Mark = 0xee;

    static const void *OwnVTable();

    cTSWinProcSimGridThumbnail();                    // 0x7c6d96
    ~cTSWinProcSimGridThumbnail() noexcept override; // 0x7c6e13 (deleting: 0x7c6e88)

    bool QueryInterface(uint32_t riid, void **ppv) override;                      // slot 0, 0x7da88c
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7daa57
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7daaf6
    uint32_t GetItemId() override { return static_cast<uint32_t>(mNeighborId); }  // slot 25, folded 0x15e550

    void SetNeighbor(int32_t neighborId, bool refresh); // 0x7daa41
    void Refresh();                                     // 0x7da8b6
    void FindMark(uint32_t windowId);                   // 0x7da813: into mMarks, when the script has the window

    cRZAutoRefCount<cIGZBuffer> mMask;                            // +0x14: the script's picture, the shape of ours
    std::map<uint32_t, cRZAutoRefCount<ifaces::cIGZWin>> mMarks;  // +0x18: by window id
    int32_t mNeighborId = 0;                                      // +0x20
};

static_assert(sizeof(cTSWinProcSimGridThumbnail) == cTSWinProcSimGridThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcSimGridThumbnail, mMask) == 0x14, "layout");
static_assert(offsetof(cTSWinProcSimGridThumbnail, mMarks) == 0x18, "layout");
static_assert(offsetof(cTSWinProcSimGridThumbnail, mNeighborId) == 0x20, "layout");

// cTSWinProcSimGrid (iid 0x91709039, 0x170 bytes; game vtables 0xe014a8, +0x08 0xe01568, +0x0c 0xe0157c): a grid of
// neighbours, by neighbour id: the pets up for adoption.
class cTSWinProcSimGrid : public cTSWinProcGrid2 {
public:
    static constexpr uint32_t kIID = 0x91709039;
    static constexpr uint32_t kSize = 0x170;
    static constexpr uint32_t kOriginalVTable = 0xe014a8;
    static constexpr uint32_t kOriginalGridVTable = 0xe01568;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xe0157c;

    using IdVector = std::vector<int32_t>;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();

    cTSWinProcSimGrid();                    // 0x7c6d56
    ~cTSWinProcSimGrid() noexcept override; // 0x7c6de9 (deleting: 0x7c6e66)

    bool QueryInterface(uint32_t riid, void **ppv) override;                      // slot 0, 0x7c6f80
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7c7095
    uint32_t GetItemCount() override;                                             // slot 25, 0x7c6f3a
    bool PopulateCell(GridCell *cell, uint32_t index) override;                   // slot 27, 0x7c7015
    uint32_t GetItemIndex(uint32_t itemId) override;                              // slot 31, 0x7c6f05
    bool IsValidItemId(uint32_t itemId) override;                                 // slot 32, 0x7c6ea7
    cTSWinProcGridThumbnail *CreateThumbnail() override;                          // slot 46, 0x7c6ed3

    // 0x7c6fd0: what the grid shows: the caller's own vector, kept by address, or a `copy` of it (none for null).
    void SetIds(const IdVector *ids, bool copy, bool refresh);
    void CopyIds(const IdVector *ids, bool refresh); // 0x7c6d11
    int32_t GetNeighborId(uint32_t index);           // 0x7c6f53: 0 past the end
    void SelectNeighbor(int32_t neighborId);         // 0x7c6fbe: it alone, scrolled into view

    const IdVector *mSharedIds = nullptr; // +0x160: the caller's
    IdVector mOwnIds;                     // +0x164: used without it

private:
    const IdVector &Ids() const { return mSharedIds != nullptr ? *mSharedIds : mOwnIds; }
};

static_assert(sizeof(cTSWinProcSimGrid) == cTSWinProcSimGrid::kSize, "size");
static_assert(offsetof(cTSWinProcSimGrid, mSharedIds) == 0x160, "layout");
static_assert(offsetof(cTSWinProcSimGrid, mOwnIds) == 0x164, "layout");

extern "C" const uint8_t cTSWinProcSimGridThumbnail_Constructor; // 0x7c6d96
extern "C" const uint8_t cTSWinProcSimGridThumbnail_Destructor;  // 0x7c6e13
extern "C" const uint8_t cTSWinProcSimGrid_Constructor;          // 0x7c6d56
extern "C" const uint8_t cTSWinProcSimGrid_Destructor;           // 0x7c6de9

extern "C" const OwnedVTable ts2_cTSWinProcSimGridThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSimGrid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSimGrid_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSimGrid_msgtarget_vftable;
inline const void *cTSWinProcSimGridThumbnail::OwnVTable() { return &ts2_cTSWinProcSimGridThumbnail_vftable; }
inline const void *cTSWinProcSimGrid::OwnVTable() { return &ts2_cTSWinProcSimGrid_vftable; }
inline const void *cTSWinProcSimGrid::OwnGridVTable() { return &ts2_cTSWinProcSimGrid_grid_vftable; }
inline const void *cTSWinProcSimGrid::OwnMsgTargetVTable() { return &ts2_cTSWinProcSimGrid_msgtarget_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcPetDialogs.cpp): each runs the member qualified; the calls inside stay
// virtual, as the original's.
struct cTSWinProcSimGridThumbnailAdapters {
    using Self = cTSWinProcSimGridThumbnail;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall SetNeighbor(Self *self, void *, int32_t neighborId, bool refresh);
    static void __fastcall Refresh(Self *self);
    static void __fastcall FindMark(Self *self, void *, uint32_t windowId);
};

struct cTSWinProcSimGridAdapters {
    using Self = cTSWinProcSimGrid;
    using GridCell = cTSWinProcGrid::GridCell;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static uint32_t __fastcall GetItemCount(Self *self);
    static bool __fastcall PopulateCell(Self *self, void *, GridCell *cell, uint32_t index);
    static uint32_t __fastcall GetItemIndex(Self *self, void *, uint32_t itemId);
    static bool __fastcall IsValidItemId(Self *self, void *, uint32_t itemId);
    static cTSWinProcGridThumbnail *__fastcall CreateThumbnail(Self *self);
    static void __fastcall SetIds(Self *self, void *, const Self::IdVector *ids, bool copy, bool refresh);
    static void __fastcall CopyIds(Self *self, void *, const Self::IdVector *ids, bool refresh);
    static int32_t __fastcall GetNeighborId(Self *self, void *, uint32_t index);
    static void __fastcall SelectNeighbor(Self *self, void *, int32_t neighborId);
};
