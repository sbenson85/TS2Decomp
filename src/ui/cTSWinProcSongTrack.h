#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"
#include "ui/cTSWinProcTrackItem.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cIGZWinScrollbar2;

namespace ifaces {
class cIGZWin;
}

// The song list's own face (iid 0x6cc39f29, 11 slots).
class cITSWinProcSongTrack : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x6cc39f29;

    virtual void ClearTracks() = 0;                      // 3
    virtual void SetStation(uint64_t station) = 0;       // 4: lists its tracks; nothing when it is the one shown
    virtual void SetLeft(int32_t left) = 0;              // 5: moves the list sideways
    virtual void Refresh() = 0;                          // 6: lays the rows out and fills them again
    virtual void SetActiveTrack(int32_t index) = 0;      // 7: the one with the play button, -1 for none
    virtual void SetTrackSpacingY(uint32_t spacing) = 0; // 8
    virtual cTSTrackInfo GetActiveTrack() = 0;           // 9: an empty one when there is none
    virtual void SetHidePlay(bool hide) = 0;             // 10: for the rows without a check box
};

// cTSWinProcSongTrack (0x78 bytes; RVAs 1.18.0.187): the list of a radio station's songs in the sound options and in the
// dialog that edits a custom playlist. A page of cTSWinProcTrackItem rows, turned by a scroll bar.
//   +0x00 cRZWinProc4 (game vtable 0xdfc174, 40 slots)
//   +0x08 cITSWinProcSongTrack (0xdfc218, 11 slots)
//   +0x0c cIGZMessageTarget (0xdfc248, 4 slots)
class cTSWinProcSongTrack : public cRZWinProc4, public cITSWinProcSongTrack, public cIGZMessageTarget {
public:
    static constexpr uint32_t kSize = 0x78;
    static constexpr uint32_t kOriginalVTable = 0xdfc174;
    static constexpr uint32_t kOriginalFaceVTable = 0xdfc218;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xdfc248;

    static constexpr uint32_t kMsgScrollbarValueChanged = 0x4b42dcc7;
    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kCommandTrackToggled = 0x2cc4761f; // param2 1 for on, param3 the track's index

    static constexpr uint32_t kRowContainer = 0x297;
    static constexpr uint32_t kScrollbar = 0x299;

    // A row: its window and its window procedure.
    struct Cell {
        cRZAutoRefCount<ifaces::cIGZWin> mWindow;
        cRZAutoRefCount<cIGZUnknown> mWinProc;
    };
    static_assert(sizeof(Cell) == 8, "layout");

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMsgTargetVTable();

    cTSWinProcSongTrack();                    // 0x779a94
    ~cTSWinProcSongTrack() noexcept override; // 0x779c14 (deleting 0x779dea)
    cTSWinProcSongTrack(const cTSWinProcSongTrack &) = delete;
    cTSWinProcSongTrack &operator=(const cTSWinProcSongTrack &) = delete;

    // cIGZUnknown (every face)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x77a3c1
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x77a0f4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x77ab97: builds the rows
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x77b247
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x77b16e

    virtual void AddTrack(cTSTrackInfo track);                        // slot 25, 0x779e53
    virtual cTSTrackInfo GetTrack(uint32_t index);                    // slot 26, 0x77a199
    virtual bool CreateCell(ifaces::cIGZWin *parent, Cell *cell);     // slot 27, 0x779fbd: from the row's UI script
    virtual uint32_t GetTrackCount();                                 // slot 28, 0x77a1b6
    virtual void ShowCell(Cell *cell);                                // slot 29 (folded 0x7486ac)
    virtual void HideCell(Cell *cell);                                // slot 30 (folded 0x74704a)
    virtual bool PopulateCell(Cell *cell, uint32_t index);            // slot 31, 0x77a8a9
    virtual uint32_t GetScrollbarTrackImageId() { return 0xe9f50525; } // slot 32, 0x77a18d
    virtual uint32_t GetScrollbarThumbImageId() { return 0xe9f50520; } // slot 33, 0x77a193
    virtual ifaces::cIGZWin *GetWindow() { return mWindow; }          // slot 34 (folded 0x149cf0)
    virtual void Show();                                              // slot 35 (folded 0x62bb67)
    virtual void Hide();                                              // slot 36 (folded 0x62b2ea)
    virtual bool IsVisible();                                         // slot 37 (folded 0x77a218)
    virtual void SetPage(uint32_t page);                              // slot 38, 0x77a4eb
    virtual bool OnButtonClick(ifaces::cIGZWin *, WindowMessage *) { return false; } // slot 39 (folded 0x1474b0)

    // cITSWinProcSongTrack (+8)
    void ClearTracks() override { mTracks.clear(); }                                 // slot 3, 0x779e8a
    void SetStation(uint64_t station) override;                                      // slot 4, 0x77a22a
    void SetLeft(int32_t left) override;                                             // slot 5, 0x77a980
    void Refresh() override;                                                         // slot 6, 0x77a444
    void SetActiveTrack(int32_t index) override { mActiveTrack = index; }            // slot 7 (folded 0x230ec0)
    void SetTrackSpacingY(uint32_t spacing) override { mTrackSpacingY = spacing; }   // slot 8 (folded 0x1fc130)
    cTSTrackInfo GetActiveTrack() override;                                          // slot 9, 0x77a12e
    void SetHidePlay(bool hide) override { mHidePlay = hide; }                       // slot 10, 0x77a1c0

    // cIGZMessageTarget (+0xc)
    bool DoMessage(cGZMessage *) override { return true; } // slot 3 (folded 0x148260)

    // 0x779e92: the scroll bar `id` below `root`, asked for `iid`; it gets the default images if the script gave it none.
    bool BindScrollbar(ifaces::cIGZWin *root, uint32_t id, uint32_t iid, void **out);

    ifaces::cIGZWin *mWindow = nullptr; // +0x10: not counted
    std::vector<cTSTrackInfo> mTracks;  // +0x14
    std::vector<Cell> mCells;           // +0x20
    uint32_t mPage = 0;                 // +0x2c
    uint32_t mVisibleCells = 6;         // +0x30: rows on a page
    // +0x34..+0x47 are unused: nothing in the class reads or writes them. DEVIATION(init): 0x779a94 leaves them as they
    // were.
    uint32_t mUnidentified34[5] = {};
    cRZAutoRefCount<cIGZWinScrollbar2> mScrollbar;       // +0x48
    // +0x4c: never set: only the ctor (null) and the destructor touch it
    cRZAutoRefCount<cIGZUnknown> mUnidentified4c;
    cRZAutoRefCount<ifaces::cIGZWin> mRowContainer;      // +0x50: hidden; it only marks where the rows go
    cRZAutoRefCount<cIGZUnknown> mUnidentified54;        // +0x54: the three likewise never set
    cRZAutoRefCount<cIGZUnknown> mUnidentified58;        // +0x58
    cRZAutoRefCount<cIGZUnknown> mUnidentified5c;        // +0x5c
    uint32_t mTrackSpacingY = 5;                         // +0x60
    int32_t mActiveTrack = 0;                            // +0x64
    uint64_t mStation = 0;                               // +0x68
    bool mHidePlay = false;                              // +0x70
};

static_assert(sizeof(cTSWinProcSongTrack) == cTSWinProcSongTrack::kSize, "cTSWinProcSongTrack size");
static_assert(offsetof(cTSWinProcSongTrack, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcSongTrack, mTracks) == 0x14, "layout");
static_assert(offsetof(cTSWinProcSongTrack, mCells) == 0x20, "layout");
static_assert(offsetof(cTSWinProcSongTrack, mPage) == 0x2c, "layout");
static_assert(offsetof(cTSWinProcSongTrack, mScrollbar) == 0x48, "layout");
static_assert(offsetof(cTSWinProcSongTrack, mRowContainer) == 0x50, "layout");
static_assert(offsetof(cTSWinProcSongTrack, mTrackSpacingY) == 0x60, "layout");
static_assert(offsetof(cTSWinProcSongTrack, mStation) == 0x68, "layout");
static_assert(offsetof(cTSWinProcSongTrack, mHidePlay) == 0x70, "layout");

extern "C" const uint8_t cTSWinProcSongTrack_Constructor; // 0x779a94
extern "C" const uint8_t cTSWinProcSongTrack_Destructor;  // 0x779c14

extern "C" const OwnedVTable ts2_cTSWinProcSongTrack_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSongTrack_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSongTrack_msgtarget_vftable;
inline const void *cTSWinProcSongTrack::OwnVTable() { return &ts2_cTSWinProcSongTrack_vftable; }
inline const void *cTSWinProcSongTrack::OwnFaceVTable() { return &ts2_cTSWinProcSongTrack_face_vftable; }
inline const void *cTSWinProcSongTrack::OwnMsgTargetVTable() { return &ts2_cTSWinProcSongTrack_msgtarget_vftable; }

struct cTSWinProcSongTrackAdapters {
    using Self = cTSWinProcSongTrack;
    using Face = cITSWinProcSongTrack;
    using Window = ifaces::cIGZWin;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static bool __fastcall DoWinProcMessage(Self *self, void *, Window *window, WindowMessage *message);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, Window *window, WindowMessage *message);
    static void __fastcall AddTrack(Self *self, void *, cTSTrackInfo track);
    static cTSTrackInfo *__fastcall GetTrack(Self *self, void *, cTSTrackInfo *out, uint32_t index);
    static bool __fastcall CreateCell(Self *self, void *, Window *parent, Self::Cell *cell);
    static uint32_t __fastcall GetTrackCount(Self *self);
    static bool __fastcall PopulateCell(Self *self, void *, Self::Cell *cell, uint32_t index);
    static uint32_t __fastcall GetScrollbarTrackImageId(Self *self);
    static uint32_t __fastcall GetScrollbarThumbImageId(Self *self);
    static void __fastcall SetPage(Self *self, void *, uint32_t page);
    static void __fastcall ClearTracks(Face *face);
    static void __fastcall SetStation(Face *face, void *, uint64_t station);
    static void __fastcall SetLeft(Face *face, void *, int32_t left);
    static void __fastcall Refresh(Face *face);
    static cTSTrackInfo *__fastcall GetActiveTrack(Face *face, void *, cTSTrackInfo *out);
    static void __fastcall SetHidePlay(Face *face, void *, bool hide);
    static bool __fastcall BindScrollbar(Self *self, void *, Window *root, uint32_t id, uint32_t iid, void **out);
};
