#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "ts/cTSWantSimulator.h" // WantRefList
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSWinProcGrid.h"

#include <cstddef>
#include <cstdint>

class cITSWantInstance;

// The wants an aspiration brings, as the aspiration dialog lists them: a grid (cTSWinProcWantsCatalog) of thumbnails, one
// per want or fear. RVAs are 1.18.0.187.

// cITSWinProcWantsCatalogThumbnail (iid 0xcda224f3, 5 slots).
class cITSWinProcWantsCatalogThumbnail : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xcda224f3;

    virtual ifaces::cIGZWin *GetWindow() = 0;         // slot 3
    virtual void SetWant(cITSWantInstance *want) = 0; // slot 4: null hides the thumbnail
};

// cTSWinProcWantsCatalogThumbnail (0x1c bytes): a want's window. Its script has a frame each for a want, a fear and a want
// of the highest level, two pictures and a button, whose tooltip describes the want.
//   +0x00 cRZWinProc4 (game vtable 0xe00b20, 25 slots)
//   +0x08 cITSWinProcWantsCatalogThumbnail (game vtable 0xe00b88, 5 slots)
class cTSWinProcWantsCatalogThumbnail : public cRZWinProc4, public cITSWinProcWantsCatalogThumbnail {
public:
    static constexpr uint32_t kSize = 0x1c;
    static constexpr uint32_t kOriginalVTable = 0xe00b20;
    static constexpr uint32_t kOriginalFaceVTable = 0xe00b88;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcWantsCatalogThumbnail();                    // 0x7c03a6
    ~cTSWinProcWantsCatalogThumbnail() noexcept override; // 0x7c0421 (deleting destructor 0x7c04e2)
    cTSWinProcWantsCatalogThumbnail(const cTSWinProcWantsCatalogThumbnail &) = delete;
    cTSWinProcWantsCatalogThumbnail &operator=(const cTSWinProcWantsCatalogThumbnail &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7c0711
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7c0b8d
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7c0c43: keeps the button

    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); }
    void SetWant(cITSWantInstance *want) override; // 0x7c07ea

    cRZAutoRefCount<ifaces::cIGZWin> mWindow; // +0x0c
    cRZAutoRefCount<cIGZBuffer> mMask;        // +0x10: the script's picture, whose alpha the want's gets
    cRZAutoRefCount<cIGZWinBitmap> mPicture;  // +0x14
    cRZAutoRefCount<cIGZWinBtn> mButton;      // +0x18

private:
    void ShowKind(cITSWantInstance *want);
    void ShowPrimaryPicture(cITSWantInstance *want);
    void ShowSecondaryPicture(cITSWantInstance *want);
};

static_assert(sizeof(cTSWinProcWantsCatalogThumbnail) == cTSWinProcWantsCatalogThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcWantsCatalogThumbnail, mWindow) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcWantsCatalogThumbnail, mMask) == 0x10, "layout");
static_assert(offsetof(cTSWinProcWantsCatalogThumbnail, mPicture) == 0x14, "layout");
static_assert(offsetof(cTSWinProcWantsCatalogThumbnail, mButton) == 0x18, "layout");

// cITSWinProcWantsCatalog (iid 0x8da223b2, 5 slots).
class cITSWinProcWantsCatalog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x8da223b2;

    virtual ifaces::cIGZWin *GetWindow() = 0;             // slot 3
    virtual void ShowAspiration(uint32_t aspiration) = 0; // slot 4
};

// cTSWinProcWantsCatalog (0x170 bytes): the grid.
//   +0x000 cTSWinProcGrid (game vtables 0xe00a0c, 46 slots; +0x08 0xe00ac8; +0x0c 0xe00adc)
//   +0x160 cITSWinProcWantsCatalog (game vtable 0xe00af0, 5 slots)
class cTSWinProcWantsCatalog : public cTSWinProcGrid, public cITSWinProcWantsCatalog {
public:
    static constexpr uint32_t kSize = 0x170;
    static constexpr uint32_t kOriginalVTable = 0xe00a0c;
    static constexpr uint32_t kOriginalGridVTable = 0xe00ac8;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xe00adc;
    static constexpr uint32_t kOriginalFaceVTable = 0xe00af0;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnFaceVTable();

    cTSWinProcWantsCatalog();                    // 0x7c0358
    ~cTSWinProcWantsCatalog() noexcept override; // 0x7c03ed (deleting destructor 0x7c04c0)
    cTSWinProcWantsCatalog(const cTSWinProcWantsCatalog &) = delete;
    cTSWinProcWantsCatalog &operator=(const cTSWinProcWantsCatalog &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7c06b6
    uint32_t AddRef() override { return cTSWinProcGrid::AddRef(); }
    uint32_t Release() override { return cTSWinProcGrid::Release(); }

    // cTSWinProcGrid
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7c0b53
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7c0c22
    uint32_t GetItemCount() override { return mWants.Size(); }                    // slot 25 (folded 0x669e54)
    bool PopulateCell(GridCell *cell, uint32_t index) override;                   // slot 27, 0x7c0756
    bool CreateCell(ifaces::cIGZWin *window, GridCell *cell) override;            // slot 28, 0x7c0501
    void HideCell(GridCell *cell) override;                                       // slot 35, 0x7c060f

    // cITSWinProcWantsCatalog (+0x160)
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); } // folded 0x5da154
    void ShowAspiration(uint32_t aspiration) override;              // 0x7c0676

    WantRefList mWants; // +0x164
};

static_assert(sizeof(cTSWinProcWantsCatalog) == cTSWinProcWantsCatalog::kSize, "size");
static_assert(offsetof(cTSWinProcWantsCatalog, mWants) == 0x164, "layout");

extern "C" const uint8_t cTSWinProcWantsCatalog_Constructor;          // 0x7c0358
extern "C" const uint8_t cTSWinProcWantsCatalog_Destructor;           // 0x7c03ed
extern "C" const uint8_t cTSWinProcWantsCatalogThumbnail_Constructor; // 0x7c03a6
extern "C" const uint8_t cTSWinProcWantsCatalogThumbnail_Destructor;  // 0x7c0421

extern "C" const OwnedVTable ts2_cTSWinProcWantsCatalog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcWantsCatalog_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcWantsCatalog_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcWantsCatalog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcWantsCatalogThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcWantsCatalogThumbnail_face_vftable;
inline const void *cTSWinProcWantsCatalog::OwnVTable() { return &ts2_cTSWinProcWantsCatalog_vftable; }
inline const void *cTSWinProcWantsCatalog::OwnGridVTable() { return &ts2_cTSWinProcWantsCatalog_grid_vftable; }
inline const void *cTSWinProcWantsCatalog::OwnMsgTargetVTable() { return &ts2_cTSWinProcWantsCatalog_msgtarget_vftable; }
inline const void *cTSWinProcWantsCatalog::OwnFaceVTable() { return &ts2_cTSWinProcWantsCatalog_face_vftable; }
inline const void *cTSWinProcWantsCatalogThumbnail::OwnVTable() { return &ts2_cTSWinProcWantsCatalogThumbnail_vftable; }
inline const void *cTSWinProcWantsCatalogThumbnail::OwnFaceVTable()
{
    return &ts2_cTSWinProcWantsCatalogThumbnail_face_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcDeferredWidgets.cpp): each runs the member qualified; the calls inside stay
// virtual, as the original's.
struct cTSWinProcWantsCatalogAdapters {
    using Self = cTSWinProcWantsCatalog;
    using GridCell = cTSWinProcGrid::GridCell;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall PopulateCell(Self *self, void *, GridCell *cell, uint32_t index);
    static bool __fastcall CreateCell(Self *self, void *, ifaces::cIGZWin *window, GridCell *cell);
    static void __fastcall HideCell(Self *self, void *, GridCell *cell);
    static void __fastcall ShowAspiration(cITSWinProcWantsCatalog *face, void *, uint32_t aspiration);
};

struct cTSWinProcWantsCatalogThumbnailAdapters {
    using Self = cTSWinProcWantsCatalogThumbnail;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall SetWant(cITSWinProcWantsCatalogThumbnail *face, void *, cITSWantInstance *want);
};
