#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"
#include "ts/cTSFamilyManager.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIThumbnailService.h"

#include <cstddef>
#include <cstdint>

// cITSWinProcFamilyThumbnail (iid 0xac8d4d7c, 8 slots): the +8 face, through which the family catalog fills its cells.
class cITSWinProcFamilyThumbnail : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xac8d4d7c;

    virtual void SetFamily(uint32_t familyId) = 0; // slot 3: an id without a family hides the cell
    virtual void SetSelected(bool selected) = 0;   // slot 4
    virtual uint32_t GetFamilyId() = 0;            // slot 5
    virtual bool IsSelected() = 0;                 // slot 6
    virtual cIGZWin *GetWindow() = 0;              // slot 7
};

// cTSWinProcFamilyThumbnail (0x30 bytes; RVAs 1.18.0.187): one family of the family catalog: its picture on a button,
// with the name as the tooltip. A click tells the catalog, and everyone who listens for kFamilyClicked.
//   +0x00 cRZWinProc4 (the game's vtable 0xddafd8, 25 slots)
//   +0x08 cITSWinProcFamilyThumbnail (0xddb040, 8 slots)
class cTSWinProcFamilyThumbnail : public cRZWinProc4, public cITSWinProcFamilyThumbnail {
public:
    static constexpr uint32_t kSize = 0x30;
    static constexpr uint32_t kOriginalVTable = 0xddafd8;
    static constexpr uint32_t kOriginalFaceVTable = 0xddb040;

    static constexpr uint32_t kScript = 0x49001006;
    static constexpr uint32_t kButtonClicked = 0x287259f6; // WindowMessage::kCommand, param1; param2 the button
    // The command to the catalog (param2 the cell's window id, param3 the family) and the type of the message posted.
    static constexpr uint32_t kFamilyClicked = 0xac8fc235;

    enum Control : uint32_t {
        kFrame = 1, // its image has the shape the picture is cut to
        kPicture = 2,
        kButton = 3,
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcFamilyThumbnail();                    // 0x5d6e70
    ~cTSWinProcFamilyThumbnail() noexcept override; // 0x5d7016 (deleting: 0x5d71b2)
    cTSWinProcFamilyThumbnail(const cTSWinProcFamilyThumbnail &) = delete;
    cTSWinProcFamilyThumbnail &operator=(const cTSWinProcFamilyThumbnail &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0 (folded 0x5d7ba4)
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x5d8665: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x5d8ed0: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x5d8d15

    // cITSWinProcFamilyThumbnail
    void SetFamily(uint32_t familyId) override;             // slot 3, 0x5d8015
    void SetSelected(bool selected) override;               // slot 4, 0x5d8145
    uint32_t GetFamilyId() override { return mFamilyId; }   // slot 5 (folded 0x147a30)
    bool IsSelected() override { return mSelected; }        // slot 6 (folded 0x1480a0)
    cIGZWin *GetWindow() override { return mWindow.Get(); } // slot 7 (folded 0x145770)

    // DEVIATION(init): 0x5d6e70 sets neither of these two.
    uint32_t mFamilyId = 0;                                // +0x0c
    bool mSelected = false;                                // +0x10
    cRZAutoRefCount<cIGZWin> mWindow;                      // +0x14
    cRZAutoRefCount<cITSUIThumbnailService> mThumbnails;   // +0x18
    cRZAutoRefCount<cIGZWinBitmap> mPicture;               // +0x1c
    cRZAutoRefCount<cIGZWinBitmap> mFrame;                 // +0x20
    cRZAutoRefCount<cIGZBuffer> mMask;                     // +0x24: the frame's image
    cRZAutoRefCount<cIGZWinBtn> mButton;                   // +0x28
    cRZAutoRefCount<cITSFamilyManager> mFamilies;          // +0x2c

private:
    void ShowPicture();
};
static_assert(sizeof(cTSWinProcFamilyThumbnail) == cTSWinProcFamilyThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcFamilyThumbnail, mFamilyId) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcFamilyThumbnail, mSelected) == 0x10, "layout");
static_assert(offsetof(cTSWinProcFamilyThumbnail, mWindow) == 0x14, "layout");
static_assert(offsetof(cTSWinProcFamilyThumbnail, mThumbnails) == 0x18, "layout");
static_assert(offsetof(cTSWinProcFamilyThumbnail, mPicture) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcFamilyThumbnail, mFrame) == 0x20, "layout");
static_assert(offsetof(cTSWinProcFamilyThumbnail, mMask) == 0x24, "layout");
static_assert(offsetof(cTSWinProcFamilyThumbnail, mButton) == 0x28, "layout");
static_assert(offsetof(cTSWinProcFamilyThumbnail, mFamilies) == 0x2c, "layout");

extern "C" const uint8_t cTSWinProcFamilyThumbnail_Constructor; // 0x5d6e70
extern "C" const uint8_t cTSWinProcFamilyThumbnail_Destructor;  // 0x5d7016

extern "C" const OwnedVTable ts2_cTSWinProcFamilyThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcFamilyThumbnail_face_vftable;
inline const void *cTSWinProcFamilyThumbnail::OwnVTable() { return &ts2_cTSWinProcFamilyThumbnail_vftable; }
inline const void *cTSWinProcFamilyThumbnail::OwnFaceVTable() { return &ts2_cTSWinProcFamilyThumbnail_face_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcFamilyCatalog.cpp): each runs the member qualified.
struct cTSWinProcFamilyThumbnailAdapters {
    using Self = cTSWinProcFamilyThumbnail;
    using Face = cITSWinProcFamilyThumbnail;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall SetFamily(Face *face, void *, uint32_t familyId);
    static void __fastcall SetSelected(Face *face, void *, bool selected);
};
