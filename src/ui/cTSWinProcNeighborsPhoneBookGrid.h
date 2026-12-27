#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIPhoneBookEntryNeighbor.h"
#include "ui/cTSWinProcGrid.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cIGZBuffer;
namespace ifaces {
class cIGZWin;
}

// cITSWinProcNeighborsPhoneBookGridThumbnail (iid 0xad2111fd, 7 slots): one cell of the phone book's grid of portraits.
class cITSWinProcNeighborsPhoneBookGridThumbnail : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xad2111fd;

    virtual void SetEntry(cITSUIPhoneBookEntryNeighbor *entry, uint32_t index) = 0; // slot 3: shows the entry; null for none
    virtual void SetSelected(bool selected) = 0;                                    // slot 4
    virtual uint32_t GetIndex() = 0;                                                // slot 5
    virtual ifaces::cIGZWin *GetWindow() = 0;                                       // slot 6
};

// cTSWinProcNeighborsPhoneBookGridThumbnail (0x24 bytes; RVAs 1.18.0.187): a button with a Sim's portrait, the name as its
// tooltip and icons for what the Sim is to the caller. A click selects the cell in the grid, the user data of its window.
//   +0x00 cRZWinProc4 (vtable 0xdee690, 25 slots)
//   +0x08 cITSWinProcNeighborsPhoneBookGridThumbnail (0xdee6f8, 7 slots)
class cTSWinProcNeighborsPhoneBookGridThumbnail : public cRZWinProc4, public cITSWinProcNeighborsPhoneBookGridThumbnail {
public:
    static constexpr uint32_t kSize = 0x24;
    static constexpr uint32_t kOriginalVTable = 0xdee690;
    static constexpr uint32_t kOriginalFaceVTable = 0xdee6f8;

    static constexpr uint32_t kCommandButtonClick = 0x287259f6;

    enum Control : uint32_t {
        kPicture = 1,
        kButton = 2,
        kFriendIcon = 3,
        kEnemyIcon = 4,
        kLoveIcon = 5,
        kCrushIcon = 6,
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcNeighborsPhoneBookGridThumbnail();                    // 0x6dfcda
    ~cTSWinProcNeighborsPhoneBookGridThumbnail() noexcept override; // 0x6dfdc4 (deleting: 0x6dfef0)

    cTSWinProcNeighborsPhoneBookGridThumbnail(const cTSWinProcNeighborsPhoneBookGridThumbnail &) = delete;
    cTSWinProcNeighborsPhoneBookGridThumbnail &operator=(const cTSWinProcNeighborsPhoneBookGridThumbnail &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6e02b5
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6e1117: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x6e15af: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x6e149f

    void SetEntry(cITSUIPhoneBookEntryNeighbor *entry, uint32_t index) override; // slot 3, 0x6e0355
    void SetSelected(bool selected) override;                                    // slot 4, 0x6e0ae5
    uint32_t GetIndex() override { return mIndex; }                              // slot 5, folded
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); }              // slot 6, folded

    // DEVIATION(init): 0x6dfcda leaves mIndex unset.
    uint32_t mIndex = 0;                                  // +0x0c: in the grid's entries
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;             // +0x10
    cRZAutoRefCount<cIGZWinBitmap> mPicture;              // +0x14
    cRZAutoRefCount<cIGZBuffer> mMask;                    // +0x18: the picture's own image, which cuts the portraits
    cRZAutoRefCount<cIGZWinBtn> mButton;                  // +0x1c
    cRZAutoRefCount<cITSUIPhoneBookEntryNeighbor> mEntry; // +0x20
};

static_assert(sizeof(cTSWinProcNeighborsPhoneBookGridThumbnail) == cTSWinProcNeighborsPhoneBookGridThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcNeighborsPhoneBookGridThumbnail, mIndex) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcNeighborsPhoneBookGridThumbnail, mEntry) == 0x20, "layout");

// cITSWinProcNeighborsPhoneBookGrid (iid 0xcd210f10, 6 slots): the phone book's grid of portraits.
class cITSWinProcNeighborsPhoneBookGrid : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xcd210f10;

    using EntryList = std::vector<cRZAutoRefCount<cITSUIPhoneBookEntryNeighbor>>;

    // slot 3: shows these entries, with the Sim with this person data id (or else the first) selected.
    virtual void SetEntries(const EntryList &entries, uint32_t selectedPersonDataId) = 0;
    virtual void SetSize(uint32_t rows, uint32_t columns) = 0;     // slot 4: before the window is attached
    virtual cITSUIPhoneBookEntryNeighbor *GetSelectedEntry() = 0;  // slot 5: null for none
};

// cTSWinProcNeighborsPhoneBookGrid (0x17c bytes; RVAs 1.18.0.187): the Sims of the phone book as a paged grid of portraits.
// It tells the user data of its window, the dialog's window, when the selection changes.
//   +0x000 cTSWinProcGrid (vtable 0xdee570, 46 slots; +0x08 0xdee62c, +0x0c 0xdee640)
//   +0x160 cITSWinProcNeighborsPhoneBookGrid (0xdee654, 6 slots)
//
// Four bodies are folded with those of other grid classes; they are overridden here and not hooked
// (docs/subsystems/ui-game.md).
class cTSWinProcNeighborsPhoneBookGrid : public cTSWinProcGrid, public cITSWinProcNeighborsPhoneBookGrid {
public:
    static constexpr uint32_t kSize = 0x17c;
    static constexpr uint32_t kOriginalVTable = 0xdee570;
    static constexpr uint32_t kOriginalGridVTable = 0xdee62c;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xdee640;
    static constexpr uint32_t kOriginalFaceVTable = 0xdee654;

    static constexpr uint32_t kThumbnailScript = 0x8c159245;
    static constexpr uint32_t kCommandCellClicked = 0xcd21120b;    // from a cell; param2 is its index
    static constexpr uint32_t kCommandSelectionChanged = 0x2d210f7a; // to the dialog

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnFaceVTable();

    cTSWinProcNeighborsPhoneBookGrid();                    // 0x6dfc7f
    ~cTSWinProcNeighborsPhoneBookGrid() noexcept override; // 0x6dfd90 (deleting: 0x6dfece)

    cTSWinProcNeighborsPhoneBookGrid(const cTSWinProcNeighborsPhoneBookGrid &) = delete;
    cTSWinProcNeighborsPhoneBookGrid &operator=(const cTSWinProcNeighborsPhoneBookGrid &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6e025a
    uint32_t AddRef() override { return cTSWinProcGrid::AddRef(); }
    uint32_t Release() override { return cTSWinProcGrid::Release(); }

    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, folded 0x6e10d0
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, folded 0x6e158e
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x6e13bb
    uint32_t GetItemCount() override;                                             // slot 25, folded 0x6e0088
    bool PopulateCell(GridCell *cell, uint32_t index) override;                   // slot 27, 0x6e1002
    bool CreateCell(ifaces::cIGZWin *parent, GridCell *cell) override;            // slot 28, 0x6dff31
    void HideCell(GridCell *cell) override;                                       // slot 35, 0x6e00d2

    void SetEntries(const EntryList &entries, uint32_t selectedPersonDataId) override; // slot 3, 0x6e0558
    void SetSize(uint32_t rows, uint32_t columns) override;                            // slot 4, folded 0x6e067c
    cITSUIPhoneBookEntryNeighbor *GetSelectedEntry() override;                         // slot 5, 0x6e0098

    static constexpr uint32_t kNoSelection = 0xffffffff;

    uint32_t mRowCount = 1;                // +0x164
    uint32_t mColumnCount = 1;             // +0x168
    uint32_t mSelectedIndex = kNoSelection; // +0x16c. DEVIATION(init): 0x6dfc7f leaves it unset
    EntryList mEntries;                    // +0x170

private:
    void NotifySelectionChanged();
};

static_assert(sizeof(cTSWinProcNeighborsPhoneBookGrid) == cTSWinProcNeighborsPhoneBookGrid::kSize, "size");
static_assert(offsetof(cTSWinProcNeighborsPhoneBookGrid, mRowCount) == 0x164, "layout");
static_assert(offsetof(cTSWinProcNeighborsPhoneBookGrid, mEntries) == 0x170, "layout");

extern "C" const uint8_t cTSWinProcNeighborsPhoneBookGrid_Constructor;          // 0x6dfc7f
extern "C" const uint8_t cTSWinProcNeighborsPhoneBookGrid_Destructor;           // 0x6dfd90
extern "C" const uint8_t cTSWinProcNeighborsPhoneBookGridThumbnail_Constructor; // 0x6dfcda
extern "C" const uint8_t cTSWinProcNeighborsPhoneBookGridThumbnail_Destructor;  // 0x6dfdc4

extern "C" const OwnedVTable ts2_cTSWinProcNeighborsPhoneBookGrid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborsPhoneBookGrid_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborsPhoneBookGrid_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborsPhoneBookGrid_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborsPhoneBookGridThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborsPhoneBookGridThumbnail_face_vftable;
inline const void *cTSWinProcNeighborsPhoneBookGrid::OwnVTable()
{
    return &ts2_cTSWinProcNeighborsPhoneBookGrid_vftable;
}
inline const void *cTSWinProcNeighborsPhoneBookGrid::OwnGridVTable()
{
    return &ts2_cTSWinProcNeighborsPhoneBookGrid_grid_vftable;
}
inline const void *cTSWinProcNeighborsPhoneBookGrid::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcNeighborsPhoneBookGrid_msgtarget_vftable;
}
inline const void *cTSWinProcNeighborsPhoneBookGrid::OwnFaceVTable()
{
    return &ts2_cTSWinProcNeighborsPhoneBookGrid_face_vftable;
}
inline const void *cTSWinProcNeighborsPhoneBookGridThumbnail::OwnVTable()
{
    return &ts2_cTSWinProcNeighborsPhoneBookGridThumbnail_vftable;
}
inline const void *cTSWinProcNeighborsPhoneBookGridThumbnail::OwnFaceVTable()
{
    return &ts2_cTSWinProcNeighborsPhoneBookGridThumbnail_face_vftable;
}

// The game's slot RVAs (src/hook/tables/cTSWinProcPhoneBookDialog.cpp): `this`, or for the slots of the class's own
// interface that face, in ecx.
struct cTSWinProcNeighborsPhoneBookGridAdapters {
    using Self = cTSWinProcNeighborsPhoneBookGrid;
    using Face = cITSWinProcNeighborsPhoneBookGrid;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall PopulateCell(Self *self, void *, Self::GridCell *cell, uint32_t index);
    static bool __fastcall CreateCell(Self *self, void *, ifaces::cIGZWin *parent, Self::GridCell *cell);
    static void __fastcall HideCell(Self *self, void *, Self::GridCell *cell);
    static void __fastcall SetEntries(Face *face, void *, const Self::EntryList &entries, uint32_t selectedPersonDataId);
    static cITSUIPhoneBookEntryNeighbor *__fastcall GetSelectedEntry(Face *face);
};

struct cTSWinProcNeighborsPhoneBookGridThumbnailAdapters {
    using Self = cTSWinProcNeighborsPhoneBookGridThumbnail;
    using Face = cITSWinProcNeighborsPhoneBookGridThumbnail;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall SetEntry(Face *face, void *, cITSUIPhoneBookEntryNeighbor *entry, uint32_t index);
    static void __fastcall SetSelected(Face *face, void *, bool selected);
};
