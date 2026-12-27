#pragma once
#include "game/owned.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"
#include "ui/cIGZWinBitmap.h"

#include <cstddef>
#include <cstdint>

class cIGZString;
namespace ifaces {
class cIGZWin;
}

// cTSWinProcGridThumbnail (iid 0x11670ab9, 0x14 bytes, vtable 0xddfc1c, 30 slots; RVAs 1.18.0.187): the window procedure
// of one cell of a cTSWinProcGrid2: a picture and the button over it. A click on the button posts the grid's window (the
// window two above the button's) kMsgItemSelected with the item's id and the modifier keys held down. Abstract: each
// kind of grid has a thumbnail class of its own that knows its item (GetItemId).
//
// A real class. The constructor and the destructor are hooked to ours for the thumbnail classes that are still the
// game's; QueryInterface (0x75dc5b) stays hooked in rz/QueryInterfaces.cpp while our tables carry our own override.
class cTSWinProcGridThumbnail : public cRZWinProc4 {
public:
    static constexpr uint32_t kIID = 0x11670ab9;
    static constexpr uint32_t kSize = 0x14;
    static constexpr uint32_t kOriginalVTable = 0xddfc1c;

    static constexpr uint32_t kCommandButtonClick = 0x287259f6; // param2 is the button's window id

    static const void *OwnVTable();

    cTSWinProcGridThumbnail();                    // 0x601bcb
    ~cTSWinProcGridThumbnail() noexcept override; // 0x601da0 (deleting: 0x601ef9)

    cTSWinProcGridThumbnail(const cTSWinProcGridThumbnail &) = delete;
    cTSWinProcGridThumbnail &operator=(const cTSWinProcGridThumbnail &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override;                      // slot 0, 0x75dc5b
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x75dd0a: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x75de32: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x75dd91

    virtual uint32_t GetItemId() = 0;             // slot 25: as the grid counts its items
    virtual uint32_t GetItemData() { return 0; }  // slot 26, folded: kMsgItemSelected's third value
    virtual void SetSelected(bool selected);      // slot 27, 0x75dcbd (folded within the thumbnail classes)
    virtual uint32_t GetPictureId() { return 2; } // slot 28, folded 0x6021f7: the picture's window id
    virtual uint32_t GetButtonId() { return 3; }  // slot 29, 0x6021ed: the button's

    bool SetTooltip(const cIGZString *text); // 0x75dcea: false without a button
    void FindButton();                       // 0x75dc85: again, for a thumbnail whose GetButtonId changed

    cRZAutoRefCount<ifaces::cIGZWin> mWindow; // +0x08
    cRZAutoRefCount<cIGZWinBitmap> mPicture;  // +0x0c
    cRZAutoRefCount<cIGZWinBtn> mButton;      // +0x10
};

static_assert(sizeof(cTSWinProcGridThumbnail) == cTSWinProcGridThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcGridThumbnail, mWindow) == 0x08, "layout");
static_assert(offsetof(cTSWinProcGridThumbnail, mPicture) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcGridThumbnail, mButton) == 0x10, "layout");

extern "C" const uint8_t cTSWinProcGridThumbnail_Constructor; // 0x601bcb
extern "C" const uint8_t cTSWinProcGridThumbnail_Destructor;  // 0x601da0
extern "C" const OwnedVTable ts2_cTSWinProcGridThumbnail_vftable;
inline const void *cTSWinProcGridThumbnail::OwnVTable() { return &ts2_cTSWinProcGridThumbnail_vftable; }

struct cTSWinProcGridThumbnailAdapters {
    using Self = cTSWinProcGridThumbnail;
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall SetTooltip(Self *self, void *, const cIGZString *text);
};
