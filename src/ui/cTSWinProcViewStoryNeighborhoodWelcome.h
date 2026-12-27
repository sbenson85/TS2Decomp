#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ui/cITSWinProcViewStoryNeighborhoodWelcome.h"

#include <cstddef>
#include <cstdint>

class cIGZBuffer;
class cIGZScriptableControlSet;
class cIGZWinText;

namespace nTSUI {

class cIAlbum;
class cIAlbumEntry;
class cIAlbumManager;

// nTSUI::cTSWinProcViewStoryNeighborhoodWelcome (0xac bytes): the window that welcomes the player to a neighbourhood with
// its story: one entry of the neighbourhood's album at a time, its picture and its text, which can be typed over.
//   +0x00 cRZWinProc4 (game vtable 0xde1564, 25 slots)
//   +0x08 cITSWinProcViewStoryNeighborhoodWelcome (game vtable 0xde15cc, 11 slots)
//   +0x0c cIGZMessageTarget2 (game vtable 0xde15fc, 4 slots)
class cTSWinProcViewStoryNeighborhoodWelcome : public cRZWinProc4,
                                               public cITSWinProcViewStoryNeighborhoodWelcome,
                                               public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0xac;
    static constexpr uint32_t kOriginalVTable = 0xde1564;
    static constexpr uint32_t kOriginalFaceVTable = 0xde15cc;
    static constexpr uint32_t kOriginalMsgTarget2VTable = 0xde15fc;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMsgTarget2VTable();

    cTSWinProcViewStoryNeighborhoodWelcome();                    // 0x611be4
    ~cTSWinProcViewStoryNeighborhoodWelcome() noexcept override; // 0x611cc1 (deleting destructor 0x611e19)
    cTSWinProcViewStoryNeighborhoodWelcome(const cTSWinProcViewStoryNeighborhoodWelcome &) = delete;
    cTSWinProcViewStoryNeighborhoodWelcome &operator=(const cTSWinProcViewStoryNeighborhoodWelcome &) = delete;

    static cITSWinProcViewStoryNeighborhoodWelcome *__cdecl Create(); // 0x611f7e

    // cIGZUnknown (all faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x61220f
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x611f55
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x612b77
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x612c80
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x612c62

    // cITSWinProcViewStoryNeighborhoodWelcome (+0x08)
    bool Init() override;
    bool Shutdown() override;
    bool Hide() override;
    bool Show() override;
    bool Refresh() override;
    bool SelectEntry(int32_t index) override;
    ifaces::cIGZWin *GetWindow() override { return mScriptWindow.Get(); }
    bool OnAlbumClosed() override;

    // cIGZMessageTarget2 (+0x0c)
    bool DoMessage(void *message) override; // 0x611e54

    void Close();                                                   // 0x611e3b: hides the window and ends its modal run
    bool OnButton(ifaces::cIGZWin *window, WindowMessage *message); // 0x612b83: the button is param2

    ifaces::cIGZWin *mWindow = nullptr;                // +0x10: the window this is the procedure of; not counted
    bool mUnidentified14 = false;                      // +0x14 DEVIATION(init): 0x611be4 leaves it as the block had it
    bool mUnidentified15 = true;                       // +0x15: unused: only the ctor (0x611c29) touches it
    bool mIsShowing = false;                           // +0x16
    cIAlbum *mAlbum = nullptr;                         // +0x18: the album mEntryIndex is of; not counted
    int32_t mEntryIndex = 0;                           // +0x1c: -1 for an album without entries
    cRZString mUnidentified20;                         // +0x20: unused: only 0x611be4 and 0x611cc1 make and free it
    cRZAutoRefCount<cIAlbumManager> mManager;          // +0x40
    cRZAutoRefCount<cIGZUnknown> mUnidentified44;      // +0x44: never set: only ever let go (0x611cc1)
    cRZAutoRefCount<cIGZUnknown> mUnidentified48;      // +0x48: never set: only ever let go (0x611cc1)
    cRZAutoRefCount<cIGZBuffer> mPictureMask;          // +0x4c: the image the script gives the picture's window
    cRZAutoRefCount<ifaces::cIGZWin> mScriptWindow;    // +0x50: the window the script made, mWindow once it is up
    cRZAutoRefCount<cIGZUnknown> mUnidentified54;      // +0x54: never set: only ever let go (0x611cc1)
    cRZAutoRefCount<cIGZScriptableControlSet> mControls; // +0x58
    cRZAutoRefCount<cIGZWinText> mPageLabel;           // +0x5c: "entry n of m"
    cRZString mPageFormat;                             // +0x60: the script's caption of it
    cRZAutoRefCount<cIGZWinText> mTitleLabel;          // +0x80
    cRZString mTitleFormat;                            // +0x84: the script's caption of it, with a place for the neighbourhood's name
    MessageIdSet mHeardMessages;                       // +0xa4

private:
    void ShowPageNumber(int32_t entryCount);
    void ShowTitle(cIAlbum *album);
    void ShowEntryText(cIAlbumEntry *entry, bool hasEntries);
    void ShowEntryPicture(cIAlbumEntry *entry);
    void EnablePageButton(uint32_t button, bool enabled);
    void FindLabel(uint32_t id, cRZAutoRefCount<cIGZWinText> &label, cRZString &format);
};

static_assert(sizeof(cTSWinProcViewStoryNeighborhoodWelcome) == cTSWinProcViewStoryNeighborhoodWelcome::kSize, "size");
static_assert(offsetof(cTSWinProcViewStoryNeighborhoodWelcome, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcViewStoryNeighborhoodWelcome, mIsShowing) == 0x16, "layout");
static_assert(offsetof(cTSWinProcViewStoryNeighborhoodWelcome, mEntryIndex) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcViewStoryNeighborhoodWelcome, mManager) == 0x40, "layout");
static_assert(offsetof(cTSWinProcViewStoryNeighborhoodWelcome, mPictureMask) == 0x4c, "layout");
static_assert(offsetof(cTSWinProcViewStoryNeighborhoodWelcome, mScriptWindow) == 0x50, "layout");
static_assert(offsetof(cTSWinProcViewStoryNeighborhoodWelcome, mPageLabel) == 0x5c, "layout");
static_assert(offsetof(cTSWinProcViewStoryNeighborhoodWelcome, mTitleLabel) == 0x80, "layout");
static_assert(offsetof(cTSWinProcViewStoryNeighborhoodWelcome, mHeardMessages) == 0xa4, "layout");

} // namespace nTSUI

extern "C" const uint8_t nTSUI_cTSWinProcViewStoryNeighborhoodWelcome_Constructor; // 0x611be4
extern "C" const uint8_t nTSUI_cTSWinProcViewStoryNeighborhoodWelcome_Destructor;  // 0x611cc1
extern "C" const OwnedVTable ts2_nTSUI_cTSWinProcViewStoryNeighborhoodWelcome_vftable;
extern "C" const OwnedVTable ts2_nTSUI_cTSWinProcViewStoryNeighborhoodWelcome_face_vftable;
extern "C" const OwnedVTable ts2_nTSUI_cTSWinProcViewStoryNeighborhoodWelcome_msgtarget2_vftable;

namespace nTSUI {

inline const void *cTSWinProcViewStoryNeighborhoodWelcome::OwnVTable()
{
    return &ts2_nTSUI_cTSWinProcViewStoryNeighborhoodWelcome_vftable;
}
inline const void *cTSWinProcViewStoryNeighborhoodWelcome::OwnFaceVTable()
{
    return &ts2_nTSUI_cTSWinProcViewStoryNeighborhoodWelcome_face_vftable;
}
inline const void *cTSWinProcViewStoryNeighborhoodWelcome::OwnMsgTarget2VTable()
{
    return &ts2_nTSUI_cTSWinProcViewStoryNeighborhoodWelcome_msgtarget2_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcViewStoryNeighborhoodWelcome.cpp).
struct cTSWinProcViewStoryNeighborhoodWelcomeAdapters {
    using Self = cTSWinProcViewStoryNeighborhoodWelcome;
    using Face = cITSWinProcViewStoryNeighborhoodWelcome;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall Init(Face *face, void *);
    static bool __fastcall Shutdown(Face *face, void *);
    static bool __fastcall Hide(Face *face, void *);
    static bool __fastcall Show(Face *face, void *);
    static bool __fastcall Refresh(Face *face, void *);
    static bool __fastcall SelectEntry(Face *face, void *, int32_t index);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
    static void __fastcall Close(Self *self, void *);
    static bool __fastcall OnButton(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
};

} // namespace nTSUI
