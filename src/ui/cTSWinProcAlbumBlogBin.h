#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cTSAlbumLoader.h" // cIAlbumEntry
#include "ui/cTSWinProcGrid.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// cITSWinProcAlbumBlogBin (iid 0x6dee469c, 11 slots). RVAs are 1.18.0.187.
class cITSWinProcAlbumBlogBin : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x6dee469c;

    virtual void Refill() = 0;                // slot 3, 0x765996: reads the album's entries again
    virtual void Show() = 0;                  // slot 4, 0x765984
    virtual void Hide() = 0;                  // slot 5, 0x76525a
    virtual bool IsVisible() = 0;             // slot 6, 0x76526a
    virtual ifaces::cIGZWin *GetWindow() = 0; // slot 7 (folded 0x148ba0)
    virtual uint32_t GetCount() = 0;          // slot 8, 0x76524f
    virtual int32_t GetSelected() = 0;        // slot 9 (folded 0x46390): the entry's index; -1 for none
    virtual void Select(int32_t index) = 0;   // slot 10, 0x765840
};

// cTSWinProcAlbumBlogBin (0x17c bytes): the album's entries as a blog, a picture and its text each.
//   +0x000 cTSWinProcGrid (game vtables 0xdf9124, 46 slots; +0x08 0xdf91e0; +0x0c 0xdf91f4)
//   +0x160 cITSWinProcAlbumBlogBin (game vtable 0xdf9208, 11 slots)
//   +0x164 cIGZMessageTarget2 (game vtable 0xdf9238, 4 slots)
class cTSWinProcAlbumBlogBin : public cTSWinProcGrid, public cITSWinProcAlbumBlogBin, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x17c;
    static constexpr uint32_t kOriginalVTable = 0xdf9124;
    static constexpr uint32_t kOriginalGridVTable = 0xdf91e0;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xdf91f4;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf9208;
    static constexpr uint32_t kOriginalMsgTarget2VTable = 0xdf9238;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMsgTarget2VTable();

    cTSWinProcAlbumBlogBin();                    // 0x764c4f
    ~cTSWinProcAlbumBlogBin() noexcept override; // 0x764d3d (deleting destructor 0x764e4b)
    cTSWinProcAlbumBlogBin(const cTSWinProcAlbumBlogBin &) = delete;
    cTSWinProcAlbumBlogBin &operator=(const cTSWinProcAlbumBlogBin &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7653f1
    uint32_t AddRef() override { return cTSWinProcGrid::AddRef(); }
    uint32_t Release() override { return cTSWinProcGrid::Release(); }

    // cTSWinProcGrid
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7659cb
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x765ca9
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x765b97
    uint32_t GetItemCount() override { return uint32_t(mEntries.size()); }        // slot 25 (folded 0x5da144)
    void SetPage(uint32_t page) override;                                         // slot 26, 0x765770
    bool PopulateCell(GridCell *cell, uint32_t index) override;                   // slot 27, 0x7658e7
    bool CreateCell(ifaces::cIGZWin *window, GridCell *cell) override;            // slot 28, 0x764e8c
    void SetCellIndex(GridCell *cell, uint32_t index) override;                   // slot 30, 0x76587b

    // cITSWinProcAlbumBlogBin (+0x160)
    void Refill() override;
    void Show() override;
    void Hide() override;
    bool IsVisible() override;
    ifaces::cIGZWin *GetWindow() override { return mBinWindow.Get(); }
    uint32_t GetCount() override { return uint32_t(mEntries.size()); }
    int32_t GetSelected() override { return mSelected; }
    void Select(int32_t index) override;

    // cIGZMessageTarget2 (+0x164)
    bool DoMessage(void *message) override; // 0x764f9a
    using cTSWinProcGrid::DoMessage;

    void ReadEntries();            // 0x76527c
    void Highlight(int32_t index); // 0x765366: shows the thumbnail as the selected one, on this page

    static constexpr int32_t kNoSelection = -1;
    int32_t mSelected = kNoSelection;                           // +0x168
    std::vector<cRZAutoRefCount<nTSUI::cIAlbumEntry>> mEntries; // +0x16c
    cRZAutoRefCount<ifaces::cIGZWin> mBinWindow;                // +0x178: the grid's window again
};

static_assert(sizeof(cTSWinProcAlbumBlogBin) == cTSWinProcAlbumBlogBin::kSize, "size");
static_assert(offsetof(cTSWinProcAlbumBlogBin, mSelected) == 0x168, "layout");
static_assert(offsetof(cTSWinProcAlbumBlogBin, mEntries) == 0x16c, "layout");
static_assert(offsetof(cTSWinProcAlbumBlogBin, mBinWindow) == 0x178, "layout");

extern "C" const uint8_t cTSWinProcAlbumBlogBin_Constructor; // 0x764c4f
extern "C" const uint8_t cTSWinProcAlbumBlogBin_Destructor;  // 0x764d3d
extern "C" const OwnedVTable ts2_cTSWinProcAlbumBlogBin_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcAlbumBlogBin_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcAlbumBlogBin_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcAlbumBlogBin_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcAlbumBlogBin_msgtarget2_vftable;
inline const void *cTSWinProcAlbumBlogBin::OwnVTable() { return &ts2_cTSWinProcAlbumBlogBin_vftable; }
inline const void *cTSWinProcAlbumBlogBin::OwnGridVTable() { return &ts2_cTSWinProcAlbumBlogBin_grid_vftable; }
inline const void *cTSWinProcAlbumBlogBin::OwnMsgTargetVTable() { return &ts2_cTSWinProcAlbumBlogBin_msgtarget_vftable; }
inline const void *cTSWinProcAlbumBlogBin::OwnFaceVTable() { return &ts2_cTSWinProcAlbumBlogBin_face_vftable; }
inline const void *cTSWinProcAlbumBlogBin::OwnMsgTarget2VTable() { return &ts2_cTSWinProcAlbumBlogBin_msgtarget2_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcDeferredWidgets.cpp).
struct cTSWinProcAlbumBlogBinAdapters {
    using Self = cTSWinProcAlbumBlogBin;
    using Face = cITSWinProcAlbumBlogBin;
    using GridCell = cTSWinProcGrid::GridCell;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall SetPage(Self *self, void *, uint32_t page);
    static bool __fastcall PopulateCell(Self *self, void *, GridCell *cell, uint32_t index);
    static bool __fastcall CreateCell(Self *self, void *, ifaces::cIGZWin *window, GridCell *cell);
    static void __fastcall SetCellIndex(Self *self, void *, GridCell *cell, uint32_t index);
    static void __fastcall Refill(Face *face, void *);
    static void __fastcall Show(Face *face, void *);
    static void __fastcall Hide(Face *face, void *);
    static bool __fastcall IsVisible(Face *face, void *);
    static uint32_t __fastcall GetCount(Face *face, void *);
    static void __fastcall Select(Face *face, void *, int32_t index);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
    static void __fastcall ReadEntries(Self *self, void *);
    static void __fastcall Highlight(Self *self, void *, int32_t index);
};
