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

// Which snapshots a bin lists (cITSWinProcSnapshotBin::Fill): bits, together. Without either of the first two every
// snapshot in the album's directory, of any album, is listed.
enum SnapshotKind : uint32_t {
    kSnapshotsOfAlbum = 0x02,   // the album's own that none of its entries shows
    kSnapshotsAtHome = 0x04,    // with kSnapshotsOfAlbum: the ones without a kind letter
    kSnapshotsTropical = 0x08,  // taken on a holiday of the kind
    kSnapshotsFarEast = 0x10,
    kSnapshotsMountain = 0x20,
    kSnapshotsElsewhere = 0x40, // with a letter, but not of a holiday destination
    kSnapshotsOfOthers = 0x80,  // of other albums
};

// cITSWinProcSnapshotBin (iid 0x0c856a97, 18 slots). RVAs are 1.18.0.187.
class cITSWinProcSnapshotBin : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x0c856a97;

    virtual void SetAlbumId(uint32_t id) = 0;                 // slot 3 (folded 0x149c60)
    virtual void SetAlbum(nTSUI::cIAlbum *album) = 0;         // slot 4, 0x763b25
    virtual uint32_t GetAlbumId() = 0;                        // slot 5 (folded 0x145770)
    virtual void Fill(uint32_t kinds) = 0;                    // slot 6, 0x7633fd: SnapshotKind bits
    virtual void Show() = 0;                                  // slot 7 (folded 0x5db0a4)
    virtual void Hide() = 0;                                  // slot 8 (folded 0x5da161)
    virtual bool IsVisible() = 0;                             // slot 9 (folded 0x661f79)
    virtual ifaces::cIGZWin *GetWindow() = 0;                 // slot 10 (folded 0x5da154)
    virtual uint32_t GetPictureCount() = 0;                   // slot 11 (0x761da2: the grid's GetItemCount)
    virtual const char *GetPictureName(uint32_t index) = 0;   // slot 12, 0x764539: the thumbnail's file name; null past the end
    virtual uint32_t GetCount() = 0;                          // slot 13, 0x763a6c
    virtual void Clear() = 0;                                 // slot 14, 0x763127
    virtual void SelectByName(const char *name) = 0;          // slot 15, 0x763c7c
    virtual void ShowIndex(uint32_t index) = 0;               // slot 16, 0x763d12: turns to the page the picture is on
    virtual bool GetSelectedName(cIGZString *out) = 0;        // slot 17, 0x7633d3: false without a selection
};

// cTSWinProcSnapshotBin (0x1a4 bytes): the snapshots the player can put in the album, in a grid, newest first.
//   +0x000 cTSWinProcGrid (game vtables 0xdf8f90, 46 slots; +0x08 0xdf904c; +0x0c 0xdf9060)
//   +0x160 cITSWinProcSnapshotBin (game vtable 0xdf9074, 18 slots)
//   +0x164 cIGZMessageTarget2 (game vtable 0xdf90c0, 4 slots)
class cTSWinProcSnapshotBin : public cTSWinProcGrid, public cITSWinProcSnapshotBin, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x1a4;
    static constexpr uint32_t kOriginalVTable = 0xdf8f90;
    static constexpr uint32_t kOriginalGridVTable = 0xdf904c;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xdf9060;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf9074;
    static constexpr uint32_t kOriginalMsgTarget2VTable = 0xdf90c0;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMsgTarget2VTable();

    cTSWinProcSnapshotBin();                    // 0x762e8a: four rows
    explicit cTSWinProcSnapshotBin(uint32_t rows); // 0x762dd9
    ~cTSWinProcSnapshotBin() noexcept override; // 0x762fa1 (deleting destructor 0x7630e6)
    cTSWinProcSnapshotBin(const cTSWinProcSnapshotBin &) = delete;
    cTSWinProcSnapshotBin &operator=(const cTSWinProcSnapshotBin &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x763a89
    uint32_t AddRef() override { return cTSWinProcGrid::AddRef(); }
    uint32_t Release() override { return cTSWinProcGrid::Release(); }

    // cTSWinProcGrid
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;       // slot 6, 0x76455b
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;       // slot 7, 0x764ba4
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;           // slot 13, 0x764af7
    uint32_t GetItemCount() override { return uint32_t(mNames.size()); }                // slot 25 (folded 0x65ef9e)
    bool PopulateCell(GridCell *cell, uint32_t index) override;                         // slot 27, 0x76447d
    bool CreateCell(ifaces::cIGZWin *window, GridCell *cell) override;                  // slot 28, 0x76313e
    void SetCellIndex(GridCell *cell, uint32_t index) override;                         // slot 30, 0x764406
    bool OnGridCommand(ifaces::cIGZWin *window, const WindowMessage *message) override; // slot 39, 0x764793
    void OnSizeChanged() override;                                                      // slot 41, 0x764c18

    // cITSWinProcSnapshotBin (+0x160)
    void SetAlbumId(uint32_t id) override { mAlbumId = id; }
    void SetAlbum(nTSUI::cIAlbum *album) override;
    uint32_t GetAlbumId() override { return mAlbumId; }
    void Fill(uint32_t kinds) override;
    void Show() override;
    void Hide() override;
    bool IsVisible() override;
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); }
    uint32_t GetPictureCount() override { return GetItemCount(); }
    const char *GetPictureName(uint32_t index) override;
    uint32_t GetCount() override { return uint32_t(mNames.size()); }
    void Clear() override;
    void SelectByName(const char *name) override;
    void ShowIndex(uint32_t index) override;
    bool GetSelectedName(cIGZString *out) override;

    // cIGZMessageTarget2 (+0x164)
    bool DoMessage(void *message) override; // 0x76324c: takes none
    using cTSWinProcGrid::DoMessage;

    void Reset();                              // 0x763a76: the first page, nothing selected
    void Pick(uint32_t index, uint32_t cell);  // 0x7649de: a thumbnail was clicked
    // 0x763292: whether Fill lists the thumbnail `name`: it has `pattern` in it, after a letter `kinds` asks for.
    bool IsWanted(cRZString name, cRZString pattern, uint32_t kinds) const;

    static constexpr uint32_t kNoSelection = 0xffffffff;
    uint32_t mSelected = kNoSelection;              // +0x168
    uint32_t mAlbumId = 0;                          // +0x16c
    uint32_t mGridRows = 4;                         // +0x170
    cRZAutoRefCount<nTSUI::cIAlbum> mAlbum;         // +0x174: the manager's current one when null
    std::vector<cRZAutoRefCount<cRZString>> mNames; // +0x178: the thumbnails' file names
    cRZString mUnidentified184;                     // +0x184: made, freed and not used
};

static_assert(sizeof(cTSWinProcSnapshotBin) == cTSWinProcSnapshotBin::kSize, "size");
static_assert(offsetof(cTSWinProcSnapshotBin, mSelected) == 0x168, "layout");
static_assert(offsetof(cTSWinProcSnapshotBin, mAlbum) == 0x174, "layout");
static_assert(offsetof(cTSWinProcSnapshotBin, mNames) == 0x178, "layout");
static_assert(offsetof(cTSWinProcSnapshotBin, mUnidentified184) == 0x184, "layout");

extern "C" const uint8_t cTSWinProcSnapshotBin_Constructor;     // 0x762e8a
extern "C" const uint8_t cTSWinProcSnapshotBin_RowsConstructor; // 0x762dd9
extern "C" const uint8_t cTSWinProcSnapshotBin_Destructor;      // 0x762fa1
extern "C" const OwnedVTable ts2_cTSWinProcSnapshotBin_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSnapshotBin_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSnapshotBin_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSnapshotBin_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSnapshotBin_msgtarget2_vftable;
inline const void *cTSWinProcSnapshotBin::OwnVTable() { return &ts2_cTSWinProcSnapshotBin_vftable; }
inline const void *cTSWinProcSnapshotBin::OwnGridVTable() { return &ts2_cTSWinProcSnapshotBin_grid_vftable; }
inline const void *cTSWinProcSnapshotBin::OwnMsgTargetVTable() { return &ts2_cTSWinProcSnapshotBin_msgtarget_vftable; }
inline const void *cTSWinProcSnapshotBin::OwnFaceVTable() { return &ts2_cTSWinProcSnapshotBin_face_vftable; }
inline const void *cTSWinProcSnapshotBin::OwnMsgTarget2VTable() { return &ts2_cTSWinProcSnapshotBin_msgtarget2_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcDeferredWidgets.cpp).
struct cTSWinProcSnapshotBinAdapters {
    using Self = cTSWinProcSnapshotBin;
    using Face = cITSWinProcSnapshotBin;
    using GridCell = cTSWinProcGrid::GridCell;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall PopulateCell(Self *self, void *, GridCell *cell, uint32_t index);
    static bool __fastcall CreateCell(Self *self, void *, ifaces::cIGZWin *window, GridCell *cell);
    static void __fastcall SetCellIndex(Self *self, void *, GridCell *cell, uint32_t index);
    static bool __fastcall OnGridCommand(Self *self, void *, ifaces::cIGZWin *window, const WindowMessage *message);
    static void __fastcall OnSizeChanged(Self *self, void *);
    static void __fastcall SetAlbum(Face *face, void *, nTSUI::cIAlbum *album);
    static void __fastcall Fill(Face *face, void *, uint32_t kinds);
    static const char *__fastcall GetPictureName(Face *face, void *, uint32_t index);
    static uint32_t __fastcall GetCount(Face *face, void *);
    static void __fastcall Clear(Face *face, void *);
    static void __fastcall SelectByName(Face *face, void *, const char *name);
    static void __fastcall ShowIndex(Face *face, void *, uint32_t index);
    static bool __fastcall GetSelectedName(Face *face, void *, cIGZString *out);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
    static void __fastcall Reset(Self *self, void *);
    static void __fastcall Pick(Self *self, void *, uint32_t index, uint32_t cell);
    static bool __fastcall IsWanted(Self *self, void *, cRZString name, cRZString pattern, uint32_t kinds);
};
