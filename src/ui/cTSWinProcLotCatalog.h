#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "ts/cTSLotCatalog.h"
#include "ui/cTSWinProcGrid.h"
#include "ui/cTSWinProcLotDescription.h"
#include "ui/cTSWinProcLotThumbnail.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cITSGlobals;

// cITSWinProcLotCatalog (iid 0x0c8e6ac0, 9 slots): the +0x160 face, through which the neighbourhood panel's lot pages use the
// grid. The game gives cITSWinProcFamilyCatalog, another interface (6 slots), the same id (compared here at 0x5da551).
class cITSWinProcLotCatalog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x0c8e6ac0;

    enum List : uint32_t {
        kAllLots = 0, // those that go into the neighbourhood, of the player's own
        kOccupiedLots = 1,
        kEmptyLots = 2,
        kPermanentLots = 3, // the catalogue's second list
    };

    virtual void ListLots(List list) = 0;        // slot 3
    virtual bool HasLots(List list) = 0;         // slot 4
    virtual void Show() = 0;                     // slot 5
    virtual void Hide() = 0;                     // slot 6
    virtual bool IsShown() = 0;                  // slot 7
    virtual ifaces::cIGZWin *GetWindow() = 0;    // slot 8
};

// cTSWinProcLotCatalog (0x18c bytes; RVAs 1.18.0.187): the neighbourhood view's grid of the lots of the lot catalogue
// (cTSLotCatalog) that go into the neighbourhood. The selected one goes to the tool that places lots; one button removes
// it from the catalogue for good, unless it is a permanent one.
//   +0x000 cRZWinProc4 (the game's vtable 0xddb290, 46 slots)
//   +0x008 cITSWinProcGrid (0xddb34c, 4 slots)
//   +0x00c cIGZMessageTarget (0xddb360, 4 slots)
//   +0x160 cITSWinProcLotCatalog (0xddb374, 9 slots)
//   +0x164 cIGZMessageTarget2 (0xddb39c, 4 slots)
class cTSWinProcLotCatalog : public cTSWinProcGrid, public cITSWinProcLotCatalog, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x18c;
    static constexpr uint32_t kOriginalVTable = 0xddb290;
    static constexpr uint32_t kOriginalGridVTable = 0xddb34c;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xddb360;
    static constexpr uint32_t kOriginalFaceVTable = 0xddb374;
    static constexpr uint32_t kOriginalMsgTarget2VTable = 0xddb39c;

    static constexpr int32_t kNoLot = -1;

    // The messages it listens to (mMessageIds).
    static constexpr uint32_t kMsgToolChanged = 0x6d6ac01f; // the selection goes when the tool is not the placing one
    // The dialog that names a lot sends it (cTSWinProcNameLotDialog). Data 1: 1 disables the remove button, another
    // number enables it (DoMessage, 0x5d9e6a).
    static constexpr uint32_t kMsgAllowRemoving = 0x2dfbac2b;
    // Asks the toolbar for a tool: data 1 is the class id of the one that moves families in. Sent (0x5db836) once the
    // player was asked whether to remove a lot, whatever the answer.
    static constexpr uint32_t kMsgAskedToRemove = 0xac4dffc4;

    static constexpr uint32_t kSizeChanged = 0x8c8ffdc6; // the command to the window in the grid window's user data
    static constexpr uint32_t kRemoveLotButton = 0xc;
    static constexpr uint32_t kTrackImage = 0xa9600365;
    static constexpr uint32_t kThumbImage = 0xa9600360;
    static constexpr uint32_t kCellScript = 0x49001006;
    static constexpr uint32_t kDescriptionDelayMs = 500;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMsgTarget2VTable();

    cTSWinProcLotCatalog();                    // 0x5d90ca
    ~cTSWinProcLotCatalog() noexcept override; // 0x5d926b (deleting: 0x5d9482)
    cTSWinProcLotCatalog(const cTSWinProcLotCatalog &) = delete;
    cTSWinProcLotCatalog &operator=(const cTSWinProcLotCatalog &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x5da542
    uint32_t AddRef() override { return cTSWinProcGrid::AddRef(); }
    uint32_t Release() override { return cTSWinProcGrid::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x5db3a2: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x5dbcbc: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x5dbbe0
    bool OnTick(ifaces::cIGZWin *window) override; // slot 24, 0x5dbead: hands a new selection to the tool

    // cTSWinProcGrid
    uint32_t GetItemCount() override { return static_cast<uint32_t>(mLots.size()); }    // slot 25 (folded 0x5da144)
    bool PopulateCell(GridCell *cell, uint32_t index) override;                         // slot 27, 0x5dafd9
    bool CreateCell(ifaces::cIGZWin *window, GridCell *cell) override;                  // slot 28, 0x5d9d5c
    void HideCell(GridCell *cell) override;                                             // slot 35, 0x5da18b
    bool OnGridCommand(ifaces::cIGZWin *window, const WindowMessage *message) override; // slot 39, 0x5db836
    void OnSizeChanged() override;                                                      // slot 41, 0x5dbddc
    uint32_t GetScrollbarTrackImageId() override { return kTrackImage; }                // slot 42 (folded 0x5d77aa)
    uint32_t GetScrollbarThumbImageId() override { return kThumbImage; }                // slot 43 (folded 0x5d77b0)

    // cITSWinProcLotCatalog
    void ListLots(List list) override;                              // slot 3, 0x5da200
    bool HasLots(List list) override;                               // slot 4, 0x5d9504
    void Show() override;                                           // slot 5 (folded 0x5db0a4)
    void Hide() override;                                           // slot 6 (folded 0x5da161)
    bool IsShown() override;                                        // slot 7 (folded 0x5da1f2)
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); } // slot 8 (folded 0x5da154)

    // cIGZMessageTarget (+0x00c, which does nothing) and cIGZMessageTarget2
    using cTSWinProcGrid::DoMessage;
    bool DoMessage(void *message) override; // slot 3, 0x5d9e6a

    // 0x5db0b9: shows the popup for this lot over the grid, once the mouse has rested on the cell or, when there is no such
    // cell, at once. Hides it when there is no such lot.
    void ShowDescription(uint32_t index, uint32_t cellIndex);
    void SelectLot(int32_t index);     // 0x5daf4d
    void ShowSelection();              // 0x5da942: in the cells

    // DEVIATION(init): 0x5d90ca leaves this one, mSelected and mList as the block had them.
    bool mSelectionChanged = false;                       // +0x168: OnTick is to hand it to the tool
    bool mListsPermanentLots = false;                     // +0x169
    std::vector<cRZAutoRefCount<cITSLotCatalogEntry>> mLots; // +0x16c
    int32_t mSelected = 0;                                // +0x178: in mLots
    List mList = kAllLots;                                // +0x17c
    cRZAutoRefCount<cITSWinProcLotDescription> mDescription; // +0x180: made when first shown
    MessageIdSet mMessageIds;                             // +0x184

private:
    static cRZAutoRefCount<cITSWinProcLotThumbnail> ThumbnailOf(const GridCell &cell);
    bool HasSelection() const { return mSelected >= 0 && static_cast<uint32_t>(mSelected) < mLots.size(); }
    void EnableRemoveButtons(bool enabled);
    void PlaceDescription();
    void HideDescription();
    void RemoveSelectedLot();
};
static_assert(sizeof(cTSWinProcLotCatalog) == cTSWinProcLotCatalog::kSize, "size");
static_assert(offsetof(cTSWinProcLotCatalog, mSelectionChanged) == 0x168, "layout");
static_assert(offsetof(cTSWinProcLotCatalog, mListsPermanentLots) == 0x169, "layout");
static_assert(offsetof(cTSWinProcLotCatalog, mLots) == 0x16c, "layout");
static_assert(offsetof(cTSWinProcLotCatalog, mSelected) == 0x178, "layout");
static_assert(offsetof(cTSWinProcLotCatalog, mList) == 0x17c, "layout");
static_assert(offsetof(cTSWinProcLotCatalog, mDescription) == 0x180, "layout");
static_assert(offsetof(cTSWinProcLotCatalog, mMessageIds) == 0x184, "layout");

extern "C" const uint8_t cTSWinProcLotCatalog_Constructor; // 0x5d90ca
extern "C" const uint8_t cTSWinProcLotCatalog_Destructor;  // 0x5d926b

extern "C" const OwnedVTable ts2_cTSWinProcLotCatalog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLotCatalog_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLotCatalog_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLotCatalog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLotCatalog_msgtarget2_vftable;
inline const void *cTSWinProcLotCatalog::OwnVTable() { return &ts2_cTSWinProcLotCatalog_vftable; }
inline const void *cTSWinProcLotCatalog::OwnGridVTable() { return &ts2_cTSWinProcLotCatalog_grid_vftable; }
inline const void *cTSWinProcLotCatalog::OwnMsgTargetVTable() { return &ts2_cTSWinProcLotCatalog_msgtarget_vftable; }
inline const void *cTSWinProcLotCatalog::OwnFaceVTable() { return &ts2_cTSWinProcLotCatalog_face_vftable; }
inline const void *cTSWinProcLotCatalog::OwnMsgTarget2VTable() { return &ts2_cTSWinProcLotCatalog_msgtarget2_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcLotCatalog.cpp): each runs the member qualified.
struct cTSWinProcLotCatalogAdapters {
    using Self = cTSWinProcLotCatalog;
    using Face = cITSWinProcLotCatalog;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnTick(Self *self, void *, ifaces::cIGZWin *window);
    static bool __fastcall PopulateCell(Self *self, void *, Self::GridCell *cell, uint32_t index);
    static bool __fastcall CreateCell(Self *self, void *, ifaces::cIGZWin *window, Self::GridCell *cell);
    static void __fastcall HideCell(Self *self, void *, Self::GridCell *cell);
    static bool __fastcall OnGridCommand(Self *self, void *, ifaces::cIGZWin *window, const WindowMessage *message);
    static void __fastcall OnSizeChanged(Self *self);
    static void __fastcall ListLots(Face *face, void *, Face::List list);
    static bool __fastcall HasLots(Face *face, void *, Face::List list);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
};
