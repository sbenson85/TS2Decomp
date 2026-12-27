#pragma once
#include "audio/cTSAudioSoundPlaylist.h"
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZString.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"
#include "ui/VacationDialogParts.h" // vacation_ui::ListColors
#include "ui/cTSUIPropertyTable.h"

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

class cIGZLegacyImage;
class cIGZScriptableControlSet;
class cIGZWinBtn;
class cIGZWinTextEdit;
class cITSWinListBox;
class cITSWinProcSongTrack;

namespace ifaces {
class cIGZWin;
}

// The dialog's own face (iid 0xb3c6a7d7): no slots of its own.
class cITSWinProcEditCustomPlaylistDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xb3c6a7d7;
};

// cTSWinProcEditCustomPlaylistDialog (0x118 bytes; RVAs 1.18.0.187): the dialog in which the player puts a radio station
// of their own together: the game's stations and their songs on one side, the playlist and its name on the other.
//   +0x00 cRZWinProc4 (game vtable 0xdf2cac, 27 slots)
//   +0x08 cITSWinProcEditCustomPlaylistDialog (0xdf2d1c, 3 slots)
//   +0x0c cIGZMessageTarget2 (0xdf2d2c, 4 slots)
//
// LoadWindow builds the window and Show runs it: the caller holds the control set between the two.
class cTSWinProcEditCustomPlaylistDialog : public cRZWinProc4,
                                           public cITSWinProcEditCustomPlaylistDialog,
                                           public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x118;
    static constexpr uint32_t kOriginalVTable = 0xdf2cac;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf2d1c;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xdf2d2c;

    static constexpr uint32_t kScriptInstance = 0x0bb40024;
    static constexpr uint32_t kMaxTracks = 100; // no more can be added above it: 101 fit

    static constexpr uint32_t kCommandStopTrack = 0x0d12745b; // param2 the sound
    static constexpr uint32_t kCommandPlayTrack = 0x6ced9114; // param2 and param3 the sound's id

    // The controls of the script.
    static constexpr uint32_t kFirstStationButton = 0x201; // the script's own one; one more id for every station
    static constexpr uint32_t kStationsUpButton = 0x2aa;
    static constexpr uint32_t kStationsDownButton = 0x2bb;
    static constexpr uint32_t kPlayButton = 0x2cc;
    static constexpr uint32_t kStopButton = 0x2dd;
    static constexpr uint32_t kMoveDownButton = 0x2ee;
    static constexpr uint32_t kMoveUpButton = 0x2ff;
    static constexpr uint32_t kStationHeader = 0x999;
    static constexpr uint32_t kAddButton = 0x2000;
    static constexpr uint32_t kNameEdit = 0x2002;
    static constexpr uint32_t kTrackList = 0x6000;
    static constexpr uint32_t kAcceptButton = 0xa6002;
    static constexpr uint32_t kSongTrackHost = 0x0cc3ba9b;

    // A track of the playlist (0x18 bytes, vtable 0xdf2c9c).
    class cTSTrackEntry : public cIGZUnknown {
    public:
        static constexpr uint32_t kSize = 0x18;
        static constexpr uint32_t kOriginalVTable = 0xdf2c9c;
        static const void *OwnVTable();

        cTSTrackEntry();  // 0x7179f0: with an empty name
        ~cTSTrackEntry(); // 0x717ccf
        cTSTrackEntry(const cTSTrackEntry &) = delete;
        cTSTrackEntry &operator=(const cTSTrackEntry &) = delete;

        bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0 (folded 0x1a849d): cIGZUnknown only
        uint32_t AddRef() override { return ++mRefCount; }       // slot 1 (folded 0x146a40)
        uint32_t Release() override;                             // slot 2, 0x7195a7

        cRZAutoRefCount<cIGZString> mName; // +0x04
        uint64_t mTrack = 0;               // +0x08
        // DEVIATION(init): 0x7179f0 leaves the count as it was, so whether the entry is ever freed is chance.
        uint32_t mRefCount = 0;            // +0x10
    };
    static_assert(sizeof(cTSTrackEntry) == cTSTrackEntry::kSize, "size");

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMsgTargetVTable();

    cTSWinProcEditCustomPlaylistDialog(); // 0x717b81: for a new playlist
    cTSWinProcEditCustomPlaylistDialog(cITSAudioSoundPlaylist *playlist, cIGZString *name); // 0x717a35: for this one
    ~cTSWinProcEditCustomPlaylistDialog() noexcept override; // 0x717d0e (deleting 0x717f64)
    cTSWinProcEditCustomPlaylistDialog(const cTSWinProcEditCustomPlaylistDialog &) = delete;
    cTSWinProcEditCustomPlaylistDialog &operator=(const cTSWinProcEditCustomPlaylistDialog &) = delete;

    static cITSWinProcEditCustomPlaylistDialog *__cdecl Create(); // 0x7184c5: a new one's own face, not counted

    // cIGZUnknown (every face)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x719466
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x718411
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x719d30: fills the window
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x71a074
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x719efe

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x719e25
    virtual bool LoadWindow(cIGZScriptableControlSet **controls);                // slot 26, 0x7189c0

    // cIGZMessageTarget2 (+0xc)
    bool DoMessage(void *message) override; // slot 3, 0x7183a8

    bool Show(); // 0x71977e: runs the dialog modally

    // The window
    void LoadListStyle();                                     // 0x718891: from the script's properties
    void LoadListFont();                                      // 0x71872a
    void FindControls();                                      // 0x718154
    bool SetUpListBox(uint32_t id, uint32_t iid, void **out); // 0x71850b
    bool HideWindow();                                        // 0x718710
    void Close();                                             // 0x718385

    // The stations
    void MakeSongTrack();                         // 0x7187a6: the list of the station's songs
    void MakeStationButtons();                    // 0x718a80: one for every station with songs
    void OnStationClick(WindowMessage *message);  // 0x718347
    void SelectStationButton(uint32_t id);        // 0x719aa1
    void LayOutStationButtons();                  // 0x719b2e
    void ScrollStationsDown();                    // 0x719640: and selects the next one
    void ScrollStationsUp();                      // 0x7196df: and selects the one before
    void ShowStation();                           // 0x718fd1: the selected one's songs

    // The playlist
    void FillFromPlaylist();                                             // 0x718d83
    void RefillList();                                                   // 0x7194b3
    void AddActiveTrack();                                               // 0x717f86: the song picked in the station
    void RemoveTrack();                                                  // 0x7195c8: the selected one
    void MoveTrackDown();                                                // 0x719036
    void MoveTrackUp();                                                  // 0x7190fa
    bool OnRowSelected(ifaces::cIGZWin *window, WindowMessage *message); // 0x71861d
    void Save();                                                         // 0x7191be
    void UpdateAcceptButton();                                           // 0x719c5b
    static bool __stdcall IsNameValid(cIGZWinTextEdit *edit);            // 0x719c9e: true without an edit

    // Listening to a track
    void SetPreviewActive(bool active);                            // 0x7193eb: pauses the game's music; no caller ends it
    void PlaySelectedTrack();                                      // 0x719882
    void StartTrack(uint32_t low, uint32_t high, uint32_t sound);  // 0x7199ea: stops the one before
    void StopTrack(uint32_t sound);                                // 0x719a4e: if it is the one playing

    cRZAutoRefCount<ifaces::cIGZWin> mWindow;             // +0x10
    cRZAutoRefCount<cIGZWinBtn> mAcceptButton;            // +0x14
    // +0x18: never set: only the ctors (null) and the destructor touch it
    cRZAutoRefCount<cIGZUnknown> mUnidentified18;
    cRZAutoRefCount<cIGZWinBtn> mAddButton;               // +0x1c
    cRZAutoRefCount<cIGZWinBtn> mRemoveButton;            // +0x20
    cRZAutoRefCount<cIGZWinBtn> mMoveUpButton;            // +0x24
    cRZAutoRefCount<cIGZWinBtn> mMoveDownButton;          // +0x28
    cRZAutoRefCount<cIGZWinBtn> mPlayButton;              // +0x2c
    cRZAutoRefCount<cIGZWinBtn> mStopButton;              // +0x30
    cRZAutoRefCount<cIGZWinBtn> mStationsDownButton;      // +0x34
    cRZAutoRefCount<cIGZWinBtn> mStationsUpButton;        // +0x38
    cRZAutoRefCount<cIGZUnknown> mFont;                   // +0x3c
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarContainer; // +0x40
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarArrows;    // +0x44
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarThumb;     // +0x48
    cRZAutoRefCount<cITSWinListBox> mList;                // +0x4c
    cRZAutoRefCount<cIGZUnknown> mUnidentified50;         // +0x50: the three likewise never set
    cRZAutoRefCount<cIGZUnknown> mUnidentified54;         // +0x54
    cRZAutoRefCount<cIGZUnknown> mUnidentified58;         // +0x58
    cRZAutoRefCount<cIGZWinTextEdit> mNameEdit;           // +0x5c
    bool mShowing = false;                                // +0x60
    // +0x64 is unused: no method of cTSWinProcEditCustomPlaylistDialog (0x717a35 to 0x71a074) reads or writes it.
    // DEVIATION(init): the constructors leave it, the row height, the selected row and the station numbers as they
    // were.
    uint32_t mUnidentified64 = 0;
    cTSUIPropertyTable mProperties;                       // +0x68
    vacation_ui::ListColors mColors;                      // +0x8c
    uint32_t mRowHeight = 0;                              // +0xa0
    std::vector<cRZAutoRefCount<cTSTrackEntry>> mTracks;  // +0xa4: the list's rows
    int32_t mSelectedRow = 0;                             // +0xb0
    cRZAutoRefCount<cITSAudioSoundPlaylist> mPlaylist;    // +0xb4: null for a new one
    cRZAutoRefCount<cIGZWinBtn> mStationTemplate;         // +0xb8
    cRZAutoRefCount<cIGZWinBtn> mStationHeader;           // +0xbc
    cRZAutoRefCount<cITSWinProcSongTrack> mSongTrack;     // +0xc0
    cRZAutoRefCount<cIGZString> mName;                    // +0xc4
    uint32_t mStationTitleCount = 0;                      // +0xc8: with the stations that have no songs
    uint32_t mStationCount = 0;                           // +0xcc: the ones shown
    std::unordered_map<uint32_t, uint64_t> mStations;     // +0xd0: ids by number
    uint64_t mFirstStation = 0;                           // +0xf0
    int32_t mSelectedStation = 0;                         // +0xf8
    uint32_t mFirstVisibleButton = 0;                     // +0xfc
    int32_t mScrollOffset = 0;                            // +0x100
    uint32_t mTrackSpacingY = 5;                          // +0x104
    uint32_t mVisibleStations = 0;                        // +0x108
    uint32_t mPlayingSound = 0;                           // +0x10c
    bool mPreviewActive = false;                          // +0x110
    bool mEditing = false;                                // +0x111: an existing playlist, which Save replaces
};

static_assert(sizeof(cTSWinProcEditCustomPlaylistDialog) == cTSWinProcEditCustomPlaylistDialog::kSize, "size");
static_assert(offsetof(cTSWinProcEditCustomPlaylistDialog, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcEditCustomPlaylistDialog, mList) == 0x4c, "layout");
static_assert(offsetof(cTSWinProcEditCustomPlaylistDialog, mShowing) == 0x60, "layout");
static_assert(offsetof(cTSWinProcEditCustomPlaylistDialog, mProperties) == 0x68, "layout");
static_assert(offsetof(cTSWinProcEditCustomPlaylistDialog, mColors) == 0x8c, "layout");
static_assert(offsetof(cTSWinProcEditCustomPlaylistDialog, mTracks) == 0xa4, "layout");
static_assert(offsetof(cTSWinProcEditCustomPlaylistDialog, mName) == 0xc4, "layout");
static_assert(offsetof(cTSWinProcEditCustomPlaylistDialog, mStations) == 0xd0, "layout");
static_assert(offsetof(cTSWinProcEditCustomPlaylistDialog, mFirstStation) == 0xf0, "layout");
static_assert(offsetof(cTSWinProcEditCustomPlaylistDialog, mPlayingSound) == 0x10c, "layout");
static_assert(offsetof(cTSWinProcEditCustomPlaylistDialog, mEditing) == 0x111, "layout");

extern "C" const uint8_t cTSWinProcEditCustomPlaylistDialog_Constructor;     // 0x717b81
extern "C" const uint8_t cTSWinProcEditCustomPlaylistDialog_EditConstructor; // 0x717a35
extern "C" const uint8_t cTSWinProcEditCustomPlaylistDialog_Destructor;      // 0x717d0e
extern "C" const uint8_t cTSWinProcEditCustomPlaylistDialog_cTSTrackEntry_Constructor; // 0x7179f0
extern "C" const uint8_t cTSWinProcEditCustomPlaylistDialog_cTSTrackEntry_Destructor;  // 0x717ccf

extern "C" const OwnedVTable ts2_cTSWinProcEditCustomPlaylistDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcEditCustomPlaylistDialog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcEditCustomPlaylistDialog_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcEditCustomPlaylistDialog_cTSTrackEntry_vftable;
inline const void *cTSWinProcEditCustomPlaylistDialog::OwnVTable()
{
    return &ts2_cTSWinProcEditCustomPlaylistDialog_vftable;
}
inline const void *cTSWinProcEditCustomPlaylistDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcEditCustomPlaylistDialog_face_vftable;
}
inline const void *cTSWinProcEditCustomPlaylistDialog::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcEditCustomPlaylistDialog_msgtarget_vftable;
}
inline const void *cTSWinProcEditCustomPlaylistDialog::cTSTrackEntry::OwnVTable()
{
    return &ts2_cTSWinProcEditCustomPlaylistDialog_cTSTrackEntry_vftable;
}

struct cTSWinProcEditCustomPlaylistDialogAdapters {
    using Self = cTSWinProcEditCustomPlaylistDialog;
    using Entry = Self::cTSTrackEntry;
    using Window = ifaces::cIGZWin;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static bool __fastcall DoWinProcMessage(Self *self, void *, Window *window, WindowMessage *message);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall OnButtonClick(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall LoadWindow(Self *self, void *, cIGZScriptableControlSet **controls);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
    static bool __fastcall Show(Self *self);
    static void __fastcall LoadListStyle(Self *self);
    static void __fastcall LoadListFont(Self *self);
    static void __fastcall FindControls(Self *self);
    static bool __fastcall SetUpListBox(Self *self, void *, uint32_t id, uint32_t iid, void **out);
    static bool __fastcall HideWindow(Self *self);
    static void __fastcall Close(Self *self);
    static void __fastcall MakeSongTrack(Self *self);
    static void __fastcall MakeStationButtons(Self *self);
    static void __fastcall OnStationClick(Self *self, void *, WindowMessage *message);
    static void __fastcall SelectStationButton(Self *self, void *, uint32_t id);
    static void __fastcall LayOutStationButtons(Self *self);
    static void __fastcall ScrollStationsDown(Self *self);
    static void __fastcall ScrollStationsUp(Self *self);
    static void __fastcall ShowStation(Self *self);
    static void __fastcall FillFromPlaylist(Self *self);
    static void __fastcall RefillList(Self *self);
    static void __fastcall AddActiveTrack(Self *self);
    static void __fastcall RemoveTrack(Self *self);
    static void __fastcall MoveTrackDown(Self *self);
    static void __fastcall MoveTrackUp(Self *self);
    static bool __fastcall OnRowSelected(Self *self, void *, Window *window, WindowMessage *message);
    static void __fastcall Save(Self *self);
    static void __fastcall UpdateAcceptButton(Self *self);
    static void __fastcall SetPreviewActive(Self *self, void *, bool active);
    static void __fastcall PlaySelectedTrack(Self *self);
    static void __fastcall StartTrack(Self *self, void *, uint32_t low, uint32_t high, uint32_t sound);
    static void __fastcall StopTrack(Self *self, void *, uint32_t sound);
    static uint32_t __fastcall ReleaseEntry(Entry *self); // 0x7195a7
};
