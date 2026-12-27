#pragma once
#include "game/owned.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cITSWinReiaPlayer.h"

#include <cstddef>
#include <cstdint>

namespace ifaces {
class cIGZWin;
}

// cITSWinProcNeighborhoodThumbnail (iid 0xacaba588, 8 slots): one neighbourhood of the chooser's grid.
class cITSWinProcNeighborhoodThumbnail : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xacaba588;

    // slot 3: the picture and the tooltip the cell shows for "make a new one"
    virtual void SetNewNeighborhoodLook(uint32_t imageId, const cIGZString *tooltip) = 0;
    virtual void SetInfo(cITSNeighborhoodInfo *info) = 0; // slot 4: shows it; null hides the cell
    virtual cITSNeighborhoodInfo *GetInfo() = 0;          // slot 5
    virtual void SetIndex(uint32_t index) = 0;            // slot 6
    virtual void SetSelected(bool selected) = 0;          // slot 7
    virtual void Refresh() = 0;                           // slot 8
    virtual uint32_t GetIndex() = 0;                      // slot 9
    virtual ifaces::cIGZWin *GetWindow() = 0;             // slot 10
};

// cTSWinProcNeighborhoodThumbnail (0x64 bytes; RVAs 1.18.0.187): a button with a neighbourhood's name, which can be
// edited in place, over its picture or, for one whose folder holds a movie, that movie. The last cell of the grid is no
// neighbourhood but the button that makes a new one: its info has the number kNewNeighborhood. A click tells the grid.
//   +0x00 cRZWinProc4 (vtable 0xdf949c, 25 slots)
//   +0x08 cITSWinProcNeighborhoodThumbnail (0xdf9504, 11 slots)
class cTSWinProcNeighborhoodThumbnail : public cRZWinProc4, public cITSWinProcNeighborhoodThumbnail {
public:
    static constexpr uint32_t kSize = 0x64;
    static constexpr uint32_t kOriginalVTable = 0xdf949c;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf9504;

    static constexpr int32_t kNewNeighborhood = static_cast<int32_t>(0xadc03eb8);
    static constexpr uint32_t kCommandCellClicked = 0x2cabcdd1; // to the grid: the cell's index
    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kMsgNeighborhoodRenamed = 0xedb60de4;

    enum Control : uint32_t {
        kPicture = 0xa1,
        kButton = 0xa2,
        kName = 0xa5,
        kFrame = 0xb3,
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcNeighborhoodThumbnail();                    // 0x7665c3
    ~cTSWinProcNeighborhoodThumbnail() noexcept override; // 0x7667c9 (deleting: 0x766956)

    cTSWinProcNeighborhoodThumbnail(const cTSWinProcNeighborhoodThumbnail &) = delete;
    cTSWinProcNeighborhoodThumbnail &operator=(const cTSWinProcNeighborhoodThumbnail &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x768280
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x766f9e: the name edited
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x76966c: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x769c6c: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x769ab7
    bool OnTick(ifaces::cIGZWin *window) override;                                   // slot 24, 0x769d36: loops the movie

    void SetNewNeighborhoodLook(uint32_t imageId, const cIGZString *tooltip) override; // slot 3, 0x768999
    void SetInfo(cITSNeighborhoodInfo *info) override;                                 // slot 4, 0x768738
    cITSNeighborhoodInfo *GetInfo() override { return mInfo.Get(); }                   // slot 5, folded
    void SetIndex(uint32_t index) override { mIndex = index; }                         // slot 6, folded
    void SetSelected(bool selected) override;                                          // slot 7, 0x768770
    void Refresh() override;                                                           // slot 8, 0x76839d
    uint32_t GetIndex() override { return mIndex; }                                    // slot 9, folded 0x1dff70
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); }                    // slot 10, folded 0x147a30

    // 0x767185: plays the movie the neighbourhood's folder holds under its file's name in place of the picture. False,
    // and no player, when there is none.
    bool PlayMovie();

    cRZAutoRefCount<ifaces::cIGZWin> mWindow;    // +0x0c
    cRZAutoRefCount<cITSNeighborhoodInfo> mInfo; // +0x10
    cRZAutoRefCount<cIGZWinTextEdit> mName;      // +0x14
    cRZAutoRefCount<cIGZWinBtn> mButton;         // +0x18
    cRZAutoRefCount<cIGZWinBitmap> mPicture;     // +0x1c
    cRZAutoRefCount<cIGZWinBitmap> mFrame;       // +0x20
    cRZAutoRefCount<cIGZBuffer> mDefaultPicture; // +0x24: only ever rescaled; nothing sets it
    cRZAutoRefCount<cITSWinReiaPlayer> mPlayer;  // +0x28
    cGZPersistResourceKey mMovieKey{};           // +0x2c
    // DEVIATION(init): 0x7665c3 leaves mNewImageId and mIndex unset.
    uint32_t mNewImageId = 0; // +0x3c
    cRZString mNewTooltip;    // +0x40
    uint32_t mIndex = 0;      // +0x60: in the grid's neighbourhoods

private:
    void ShowNewNeighborhood(cIGZWinBtn *button);
    void ShowPicture(cIGZBuffer *picture);
    bool FindMovie(cGZPersistResourceKey *key, cRZAutoRefCount<class cIGZPersistDBSegmentDirectoryFiles> &folder);
};

static_assert(sizeof(cTSWinProcNeighborhoodThumbnail) == cTSWinProcNeighborhoodThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcNeighborhoodThumbnail, mWindow) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodThumbnail, mInfo) == 0x10, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodThumbnail, mName) == 0x14, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodThumbnail, mButton) == 0x18, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodThumbnail, mPicture) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodThumbnail, mFrame) == 0x20, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodThumbnail, mDefaultPicture) == 0x24, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodThumbnail, mPlayer) == 0x28, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodThumbnail, mMovieKey) == 0x2c, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodThumbnail, mNewImageId) == 0x3c, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodThumbnail, mNewTooltip) == 0x40, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodThumbnail, mIndex) == 0x60, "layout");

extern "C" const uint8_t cTSWinProcNeighborhoodThumbnail_Constructor; // 0x7665c3
extern "C" const uint8_t cTSWinProcNeighborhoodThumbnail_Destructor;  // 0x7667c9

extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodThumbnail_face_vftable;
inline const void *cTSWinProcNeighborhoodThumbnail::OwnVTable()
{
    return &ts2_cTSWinProcNeighborhoodThumbnail_vftable;
}
inline const void *cTSWinProcNeighborhoodThumbnail::OwnFaceVTable()
{
    return &ts2_cTSWinProcNeighborhoodThumbnail_face_vftable;
}
