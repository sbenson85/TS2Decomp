#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"
#include "ts/cTSLotCatalog.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIThumbnailService.h"

#include <cstddef>
#include <cstdint>

// cITSWinProcLotThumbnail (iid 0xac8d4d7c, 10 slots): the +8 face, through which the lot catalog fills its cells. The game
// gives cITSWinProcFamilyThumbnail, another interface (8 slots), the same id (asked for here at 0x5db01d).
class cITSWinProcLotThumbnail : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xac8d4d7c;

    virtual void SetSelected(bool selected) = 0;         // slot 3
    virtual bool IsSelected() = 0;                       // slot 4
    virtual void SetEntry(cITSLotCatalogEntry *lot) = 0; // slot 5: shown at the next Update (eax-ignored: 0x5dafd9)
    virtual void SetIndex(int32_t index) = 0;            // slot 6: the lot's place in the catalog's list
    virtual int32_t GetIndex() = 0;                      // slot 7
    virtual void Update() = 0;                           // slot 8: shows the lot
    virtual cIGZWin *GetWindow() = 0;                    // slot 9
};

// cTSWinProcLotThumbnail (0x30 bytes; RVAs 1.18.0.187): one lot of the lot catalog: its picture on a button, with the lot's
// name, after the family's when one lives there, as the tooltip, and the badge of the pack the lot needs. A click tells the
// catalog.
//   +0x00 cRZWinProc4 (the game's vtable 0xddb3dc, 25 slots)
//   +0x08 cITSWinProcLotThumbnail (0xddb444, 10 slots)
class cTSWinProcLotThumbnail : public cRZWinProc4, public cITSWinProcLotThumbnail {
public:
    static constexpr uint32_t kSize = 0x30;
    static constexpr uint32_t kOriginalVTable = 0xddb3dc;
    static constexpr uint32_t kOriginalFaceVTable = 0xddb444;

    static constexpr uint32_t kButtonClicked = 0x287259f6; // WindowMessage::kCommand, param1; param2 the button
    static constexpr uint32_t kLotClicked = 0x8c8ffdc1;    // the command to the catalog: param2 the index, param3 the cell's id

    enum Control : uint32_t {
        kFrame = 1, // its image has the shape the picture is cut to
        kPicture = 2,
        kButton = 3,
        kCustomContentBadge = 0x100, // the custom content icon; always hidden (0x5db28b)
        kPackBadge = 0x102,
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcLotThumbnail();                    // 0x5d91b1
    ~cTSWinProcLotThumbnail() noexcept override; // 0x5d9348 (deleting: 0x5d94c6)
    cTSWinProcLotThumbnail(const cTSWinProcLotThumbnail &) = delete;
    cTSWinProcLotThumbnail &operator=(const cTSWinProcLotThumbnail &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0 (folded 0x5d7ba4)
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x5db4c2: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x5dbd1c: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x5dbc2c

    // cITSWinProcLotThumbnail
    void SetSelected(bool selected) override;                       // slot 3, 0x5daf2f
    bool IsSelected() override { return mSelected; }                // slot 4 (folded 0x1458b0)
    void SetEntry(cITSLotCatalogEntry *lot) override { mLot = lot; } // slot 5, 0x5dabb0
    void SetIndex(int32_t index) override { mIndex = index; }       // slot 6 (folded 0x14a260)
    int32_t GetIndex() override { return mIndex; }                  // slot 7 (folded 0x46390)
    void Update() override;                                         // slot 8, 0x5da671
    cIGZWin *GetWindow() override { return mWindow.Get(); }         // slot 9 (folded 0x145770)

    void ShowBadges(); // 0x5db24d

    // DEVIATION(init): 0x5d91b1 sets neither of these two.
    bool mSelected = false;                              // +0x0c
    int32_t mIndex = 0;                                  // +0x10
    cRZAutoRefCount<cIGZWin> mWindow;                    // +0x14
    cRZAutoRefCount<cITSUIThumbnailService> mThumbnails; // +0x18: held and never asked
    cRZAutoRefCount<cIGZWinBitmap> mPicture;             // +0x1c
    cRZAutoRefCount<cIGZWinBitmap> mFrame;               // +0x20
    cRZAutoRefCount<cIGZBuffer> mMask;                   // +0x24: the frame's image
    cRZAutoRefCount<cIGZWinBtn> mButton;                 // +0x28
    cRZAutoRefCount<cITSLotCatalogEntry> mLot;           // +0x2c

private:
    void ShowTooltip();
    void ShowPicture();
};
static_assert(sizeof(cTSWinProcLotThumbnail) == cTSWinProcLotThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcLotThumbnail, mSelected) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcLotThumbnail, mIndex) == 0x10, "layout");
static_assert(offsetof(cTSWinProcLotThumbnail, mWindow) == 0x14, "layout");
static_assert(offsetof(cTSWinProcLotThumbnail, mPicture) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcLotThumbnail, mMask) == 0x24, "layout");
static_assert(offsetof(cTSWinProcLotThumbnail, mLot) == 0x2c, "layout");

extern "C" const uint8_t cTSWinProcLotThumbnail_Constructor; // 0x5d91b1
extern "C" const uint8_t cTSWinProcLotThumbnail_Destructor;  // 0x5d9348

extern "C" const OwnedVTable ts2_cTSWinProcLotThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLotThumbnail_face_vftable;
inline const void *cTSWinProcLotThumbnail::OwnVTable() { return &ts2_cTSWinProcLotThumbnail_vftable; }
inline const void *cTSWinProcLotThumbnail::OwnFaceVTable() { return &ts2_cTSWinProcLotThumbnail_face_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcLotCatalog.cpp): each runs the member qualified.
struct cTSWinProcLotThumbnailAdapters {
    using Self = cTSWinProcLotThumbnail;
    using Face = cITSWinProcLotThumbnail;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall SetSelected(Face *face, void *, bool selected);
    static void __fastcall Update(Face *face);
};
