#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ui/cTSAlbumLoader.h" // cIAlbum
#include "ui/cTSWinProcGrid.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// cITSWinProcAlbumShotsBin (iid 0x4debd8b7, 15 slots). RVAs are 1.18.0.187.
class cITSWinProcAlbumShotsBin : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4debd8b7;

    virtual void SetAlbumId(uint32_t id) = 0;             // slot 3 (folded 0x149c60)
    virtual void SetAlbum(nTSUI::cIAlbum *album) = 0;     // slot 4, 0x7624b4
    virtual uint32_t GetAlbumId() = 0;                    // slot 5 (folded 0x145770)
    virtual void Refill() = 0;                            // slot 6, 0x76265e: reads the album's entries again
    virtual void Show() = 0;                              // slot 7 (folded 0x5db0a4)
    virtual void Hide() = 0;                              // slot 8 (folded 0x5da161)
    virtual bool IsVisible() = 0;                         // slot 9 (folded 0x661f79)
    virtual ifaces::cIGZWin *GetWindow() = 0;             // slot 10 (folded 0x5da154)
    virtual uint32_t GetCount() = 0;                      // slot 11 (0x761da2: the grid's GetItemCount)
    virtual int32_t GetSelected() = 0;                    // slot 12 (folded 0x46390): the entry's index; -1 for none
    virtual void Select(int32_t index) = 0;               // slot 13, 0x762513
    virtual void GetSelectedThumbnail(cIGZString *out) = 0; // slot 14, 0x761dad: its file name; `out` left alone without one
};

// cTSWinProcAlbumShotsBin (0x1a4 bytes): the album's entries as thumbnails, with buttons that move the selected one.
//   +0x000 cTSWinProcGrid (game vtables 0xdf8d20, 46 slots; +0x08 0xdf8ddc; +0x0c 0xdf8df0)
//   +0x160 cITSWinProcAlbumShotsBin (game vtable 0xdf8e04, 15 slots)
//   +0x164 cIGZMessageTarget2 (game vtable 0xdf8e44, 4 slots)
class cTSWinProcAlbumShotsBin : public cTSWinProcGrid, public cITSWinProcAlbumShotsBin, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x1a4;
    static constexpr uint32_t kOriginalVTable = 0xdf8d20;
    static constexpr uint32_t kOriginalGridVTable = 0xdf8ddc;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xdf8df0;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf8e04;
    static constexpr uint32_t kOriginalMsgTarget2VTable = 0xdf8e44;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMsgTarget2VTable();

    cTSWinProcAlbumShotsBin();                         // 0x76194a: kEditLayout
    explicit cTSWinProcAlbumShotsBin(uint32_t layout); // 0x76187a
    ~cTSWinProcAlbumShotsBin() noexcept override; // 0x761a64 (deleting destructor 0x761bbc)
    cTSWinProcAlbumShotsBin(const cTSWinProcAlbumShotsBin &) = delete;
    cTSWinProcAlbumShotsBin &operator=(const cTSWinProcAlbumShotsBin &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x761fb5
    uint32_t AddRef() override { return cTSWinProcGrid::AddRef(); }
    uint32_t Release() override { return cTSWinProcGrid::Release(); }

    // cTSWinProcGrid
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;       // slot 6, 0x7626ee
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;       // slot 7, 0x762b0c
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;           // slot 13, 0x762a02
    uint32_t GetItemCount() override { return uint32_t(mEntries.size()); }              // slot 25 (folded 0x65ef9e)
    void SetPage(uint32_t page) override;                                               // slot 26, 0x762481
    bool PopulateCell(GridCell *cell, uint32_t index) override;                         // slot 27, 0x7625af
    bool CreateCell(ifaces::cIGZWin *window, GridCell *cell) override;                  // slot 28, 0x761bfd
    void SetCellIndex(GridCell *cell, uint32_t index) override;                         // slot 30, 0x762543
    bool OnGridCommand(ifaces::cIGZWin *window, const WindowMessage *message) override; // slot 39, 0x762900

    // cITSWinProcAlbumShotsBin (+0x160)
    void SetAlbumId(uint32_t id) override { mAlbumId = id; }
    void SetAlbum(nTSUI::cIAlbum *album) override;
    uint32_t GetAlbumId() override { return mAlbumId; }
    void Refill() override;
    void Show() override;
    void Hide() override;
    bool IsVisible() override;
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); }
    uint32_t GetCount() override { return GetItemCount(); }
    int32_t GetSelected() override { return mSelected; }
    void Select(int32_t index) override;
    void GetSelectedThumbnail(cIGZString *out) override;

    // cIGZMessageTarget2 (+0x164)
    bool DoMessage(void *message) override; // 0x761d0b
    using cTSWinProcGrid::DoMessage;

    void ReadEntries();             // 0x761de3
    void Highlight(int32_t index);  // 0x76297a: shows the thumbnail as the selected one, on this page
    void UpdateMoveButtons();       // 0x762699
    void Move(int32_t by);          // 0x761ed7: moves the selected entry in the album

    static constexpr int32_t kNoSelection = -1;
    int32_t mSelected = kNoSelection;                      // +0x168
    uint32_t mAlbumId = 0;                                 // +0x16c
    // Only the constructors set it.
    enum Layout : uint32_t {
        kEditLayout = 0, // five rows, a scroll bar and the buttons that move a shot
        kViewLayout = 1, // three rows, as wide as the window: the photo album's viewer
    };
    uint32_t mLayout = kEditLayout;                        // +0x170
    cRZAutoRefCount<nTSUI::cIAlbum> mAlbum;                // +0x174: the manager's current one when null
    std::vector<cRZAutoRefCount<nTSUI::cIAlbumEntry>> mEntries; // +0x178
    cRZString mUnidentified184;                            // +0x184: made, freed and not used
};

static_assert(sizeof(cTSWinProcAlbumShotsBin) == cTSWinProcAlbumShotsBin::kSize, "size");
static_assert(offsetof(cTSWinProcAlbumShotsBin, mSelected) == 0x168, "layout");
static_assert(offsetof(cTSWinProcAlbumShotsBin, mAlbum) == 0x174, "layout");
static_assert(offsetof(cTSWinProcAlbumShotsBin, mEntries) == 0x178, "layout");
static_assert(offsetof(cTSWinProcAlbumShotsBin, mUnidentified184) == 0x184, "layout");

extern "C" const uint8_t cTSWinProcAlbumShotsBin_Constructor;       // 0x76194a
extern "C" const uint8_t cTSWinProcAlbumShotsBin_LayoutConstructor; // 0x76187a
extern "C" const uint8_t cTSWinProcAlbumShotsBin_Destructor;        // 0x761a64
extern "C" const OwnedVTable ts2_cTSWinProcAlbumShotsBin_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcAlbumShotsBin_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcAlbumShotsBin_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcAlbumShotsBin_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcAlbumShotsBin_msgtarget2_vftable;
inline const void *cTSWinProcAlbumShotsBin::OwnVTable() { return &ts2_cTSWinProcAlbumShotsBin_vftable; }
inline const void *cTSWinProcAlbumShotsBin::OwnGridVTable() { return &ts2_cTSWinProcAlbumShotsBin_grid_vftable; }
inline const void *cTSWinProcAlbumShotsBin::OwnMsgTargetVTable() { return &ts2_cTSWinProcAlbumShotsBin_msgtarget_vftable; }
inline const void *cTSWinProcAlbumShotsBin::OwnFaceVTable() { return &ts2_cTSWinProcAlbumShotsBin_face_vftable; }
inline const void *cTSWinProcAlbumShotsBin::OwnMsgTarget2VTable() { return &ts2_cTSWinProcAlbumShotsBin_msgtarget2_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcDeferredWidgets.cpp).
struct cTSWinProcAlbumShotsBinAdapters {
    using Self = cTSWinProcAlbumShotsBin;
    using Face = cITSWinProcAlbumShotsBin;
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
    static bool __fastcall OnGridCommand(Self *self, void *, ifaces::cIGZWin *window, const WindowMessage *message);
    static void __fastcall SetAlbum(Face *face, void *, nTSUI::cIAlbum *album);
    static void __fastcall Refill(Face *face, void *);
    static void __fastcall Select(Face *face, void *, int32_t index);
    static void __fastcall GetSelectedThumbnail(Face *face, void *, cIGZString *out);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
    static void __fastcall ReadEntries(Self *self, void *);
    static void __fastcall Highlight(Self *self, void *, int32_t index);
    static void __fastcall UpdateMoveButtons(Self *self, void *);
    static void __fastcall Move(Self *self, void *, int32_t by);
};
