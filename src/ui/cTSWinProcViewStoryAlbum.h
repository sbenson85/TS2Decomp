#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSAlbumLoader.h" // cIAlbum
#include "ui/cTSWinProcAlbumBlogBin.h"
#include "ui/cTSWinProcAlbumShotsBin.h"
#include "ui/cTSWinProcSnapshotBin.h"

#include <cstddef>
#include <cstdint>

namespace nTSUI {

class cIAlbumManager;

// cITSWinProcViewStoryAlbum (iid 0x4c8004f0, 11 slots): the album viewer, as the album manager has it. RVAs are
// 1.18.0.187.
class cITSWinProcViewStoryAlbum : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4c8004f0;

    // What the viewer's window has on it.
    enum Mode : uint32_t {
        kAlbumMode = 1,     // one entry, large, with its text
        kBlogMode = 2,      // the entries below each other
        kSnapshotsMode = 3, // the snapshots to add
    };

    virtual void SetMode(uint32_t mode) = 0;            // slot 3 (folded 0x47fc80): Mode; the window stays as it is
    virtual uint32_t GetMode() = 0;                     // slot 4 (folded 0x148ba0)
    virtual bool CreateViewWindow(void **controls) = 0; // slot 5, 0x60fa67: the UI script's control set, counted
    virtual bool Hide() = 0;                            // slot 6, 0x60fa4d: true
    virtual bool Show() = 0;                            // slot 7, 0x6101cc: runs the window modally; true
    virtual bool SetUnidentified64(uint32_t value) = 0; // slot 8 (folded 0x6101c0): true; no caller found
    virtual ifaces::cIGZWin *GetWindow() = 0;           // slot 9 (folded 0x46390)
    // slot 10 (0x60f295, a body the neighbourhood's welcome window shares): takes the window out of its parent.
    virtual bool RemoveWindow() = 0;
};

// nTSUI::cTSWinProcViewStoryAlbum (0x74 bytes): the storytelling album's window, with the current album's entries as an
// album or as a blog, and the snapshots the player can add to it.
//   +0x00 cRZWinProc4 (game vtable 0xde145c, 25 slots)
//   +0x08 cITSWinProcViewStoryAlbum (game vtable 0xde14c4, 11 slots)
//   +0x0c cIGZMessageTarget2 (game vtable 0xde14f4, 4 slots)
class cTSWinProcViewStoryAlbum : public cRZWinProc4, public cITSWinProcViewStoryAlbum, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x74;
    static constexpr uint32_t kOriginalVTable = 0xde145c;
    static constexpr uint32_t kOriginalFaceVTable = 0xde14c4;
    static constexpr uint32_t kOriginalMsgTarget2VTable = 0xde14f4;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMsgTarget2VTable();

    // Whose album it is.
    enum OwnerKind : uint32_t {
        kFamilyAlbum = 0,
        kNeighborhoodAlbum = 1,
        kNoOwner = 2, // until Show
    };

    // The pages of the snapshot bins, by the buttons that turn to them.
    enum SnapshotPage : uint32_t {
        kNoPage = 0,
        kAllPage = 0x2d6be6d1,
        kFamilyPage = 0x4c86a43c,       // the album's own; one of these two is there
        kNeighborhoodPage = 0x4c86a436,
        kOthersPage = 0x2d6be6d2,       // by where they were taken
    };

    cTSWinProcViewStoryAlbum();                    // 0x60e7b8
    ~cTSWinProcViewStoryAlbum() noexcept override; // 0x60e8a7 (deleting destructor 0x60e9df)
    cTSWinProcViewStoryAlbum(const cTSWinProcViewStoryAlbum &) = delete;
    cTSWinProcViewStoryAlbum &operator=(const cTSWinProcViewStoryAlbum &) = delete;

    static cITSWinProcViewStoryAlbum *__cdecl Create(); // 0x60f904

    // cIGZUnknown (all faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x60fb29
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x60f44d
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x61141f
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x611af7
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x611ad9

    // cITSWinProcViewStoryAlbum (+0x08)
    void SetMode(uint32_t mode) override { mMode = mode; }
    uint32_t GetMode() override { return mMode; }
    bool CreateViewWindow(void **controls) override;
    bool Hide() override;
    bool Show() override;
    bool SetUnidentified64(uint32_t value) override
    {
        mUnidentified64 = value;
        return true;
    }
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); }
    bool RemoveWindow() override;

    // cIGZMessageTarget2 (+0x0c)
    bool DoMessage(void *message) override; // 0x60f2c0

    void Close(); // 0x60edae: hides the window, ends its modal run and tells the manager
    bool OnButton(ifaces::cIGZWin *window, uint32_t button); // 0x611812

    // What the window shows.
    void Refresh();       // 0x610bb4: the snapshots' panel, with everything on it
    void ShowAlbumPage(); // 0x610465: the album's panel
    void ShowBlogPage();  // 0x6103cd: the blog's panel
    void ShowTitle();     // 0x61051c: the album's title, or one made of its owner's name
    void ShowBlog();      // 0x610337
    void ShowShot();      // 0x610692: the selected entry's picture and text, and the buttons it needs
    void ShowShotPicture(const cRZString &path);       // 0x61098b
    void ShowPreview();                                // 0x610d1a: the picked snapshot
    void UpdatePreview();                              // 0x610c77: that, and the buttons that need one
    void RefillShots();                                // 0x61050f
    void ShowSnapshots(uint32_t page, bool readAgain); // 0x610eff: SnapshotPage
    uint32_t CurrentPage() const;                      // 0x60f947: SnapshotPage, by the pressed button
    uint32_t PictureKinds() const;                     // 0x60f9a5: SnapshotKind bits, by the pressed buttons

    void AddToAlbum();     // 0x60e9fe: a new entry of the picked snapshot, copied from its album when it is another's
    void RemoveShot();     // 0x60fb76: takes the selected entry out, after asking
    void DeleteSnapshot(); // 0x60f023: deletes the snapshot selected in the bin, after asking

    // A thumbnail's file name made its snapshot's, and back (0x60ee43, 0x60ef33). With `inAlbumDirectory` the album
    // directory is put in front.
    static void ThumbnailToSnapshot(cRZString *name, bool inAlbumDirectory);
    static void SnapshotToThumbnail(cRZString *name, bool inAlbumDirectory);

    cRZAutoRefCount<ifaces::cIGZWin> mWindow;           // +0x10
    cRZAutoRefCount<cIAlbumManager> mManager;           // +0x14
    cRZAutoRefCount<cIAlbum> mAlbum;                    // +0x18
    bool mIsShowing = false;                            // +0x1c: inside Show
    uint32_t mMode = 0;                                 // +0x20
    uint32_t mOwnerKind = kNoOwner;                     // +0x24
    cRZString mPicture;                                 // +0x28: the picked snapshot's path; empty without one
    uint32_t mPickedSnapshot = 0;                       // +0x48: its index in the bin
    cRZAutoRefCount<cITSWinProcSnapshotBin> mBin;       // +0x4c: the album's own snapshots, or all
    cRZAutoRefCount<cITSWinProcSnapshotBin> mOthersBin; // +0x50: the ones by where they were taken, with fewer rows
    cRZAutoRefCount<cITSWinProcSnapshotBin> mShownBin;  // +0x54: one of the two
    cRZAutoRefCount<cITSWinProcAlbumShotsBin> mShots;   // +0x58
    MessageIdSet mHeardMessages;                        // +0x5c
    uint32_t mUnidentified64 = 0;                       // +0x64
    cRZAutoRefCount<cIGZWinTextEdit> mTitleEdit;        // +0x68
    cRZAutoRefCount<cIGZWinTextEdit> mTextEdit;         // +0x6c: the shown entry's text
    cRZAutoRefCount<cITSWinProcAlbumBlogBin> mBlog;     // +0x70

private:
    void OnEscape();
    void OnEditLeft(const void *edit);
    void OnEditChanged(const void *edit);
    void OnEditEntered(const void *edit);
    // A title for an album that has none, of its neighbourhood's or family's name; empty without either. False without a
    // game to ask.
    bool MakeTitle(cRZString &title) const;
    void ShowOwnerTooltip() const;
    void ShowSnapshotCount(uint32_t page);

    // The window's controls by their ids.
    void ShowControl(uint32_t id, bool shown) const;
    void PressButton(uint32_t id, bool pressed) const;
    void EnableControl(uint32_t id, bool enabled) const;
    void TakeFocus() const;
};

static_assert(sizeof(cTSWinProcViewStoryAlbum) == cTSWinProcViewStoryAlbum::kSize, "size");
static_assert(offsetof(cTSWinProcViewStoryAlbum, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcViewStoryAlbum, mPicture) == 0x28, "layout");
static_assert(offsetof(cTSWinProcViewStoryAlbum, mPickedSnapshot) == 0x48, "layout");
static_assert(offsetof(cTSWinProcViewStoryAlbum, mShots) == 0x58, "layout");
static_assert(offsetof(cTSWinProcViewStoryAlbum, mHeardMessages) == 0x5c, "layout");
static_assert(offsetof(cTSWinProcViewStoryAlbum, mTitleEdit) == 0x68, "layout");
static_assert(offsetof(cTSWinProcViewStoryAlbum, mBlog) == 0x70, "layout");

} // namespace nTSUI

extern "C" const uint8_t nTSUI_cTSWinProcViewStoryAlbum_Constructor; // 0x60e7b8
extern "C" const uint8_t nTSUI_cTSWinProcViewStoryAlbum_Destructor;  // 0x60e8a7
extern "C" const OwnedVTable ts2_nTSUI_cTSWinProcViewStoryAlbum_vftable;
extern "C" const OwnedVTable ts2_nTSUI_cTSWinProcViewStoryAlbum_face_vftable;
extern "C" const OwnedVTable ts2_nTSUI_cTSWinProcViewStoryAlbum_msgtarget2_vftable;

namespace nTSUI {

inline const void *cTSWinProcViewStoryAlbum::OwnVTable() { return &ts2_nTSUI_cTSWinProcViewStoryAlbum_vftable; }
inline const void *cTSWinProcViewStoryAlbum::OwnFaceVTable() { return &ts2_nTSUI_cTSWinProcViewStoryAlbum_face_vftable; }
inline const void *cTSWinProcViewStoryAlbum::OwnMsgTarget2VTable()
{
    return &ts2_nTSUI_cTSWinProcViewStoryAlbum_msgtarget2_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcDeferredWidgets.cpp).
struct cTSWinProcViewStoryAlbumAdapters {
    using Self = cTSWinProcViewStoryAlbum;
    using Face = cITSWinProcViewStoryAlbum;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall CreateViewWindow(Face *face, void *, void **controls);
    static bool __fastcall Hide(Face *face, void *);
    static bool __fastcall Show(Face *face, void *);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
    static void __fastcall Close(Self *self, void *);
    static bool __fastcall OnButton(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall Refresh(Self *self, void *);
    static void __fastcall ShowAlbumPage(Self *self, void *);
    static void __fastcall ShowBlogPage(Self *self, void *);
    static void __fastcall ShowTitle(Self *self, void *);
    static void __fastcall ShowBlog(Self *self, void *);
    static void __fastcall ShowShot(Self *self, void *);
    static void __fastcall ShowShotPicture(Self *self, void *, const cRZString *path);
    static void __fastcall ShowPreview(Self *self, void *);
    static void __fastcall UpdatePreview(Self *self, void *);
    static void __fastcall RefillShots(Self *self, void *);
    static void __fastcall ShowSnapshots(Self *self, void *, uint32_t page, bool readAgain);
    static uint32_t __fastcall CurrentPage(Self *self, void *);
    static uint32_t __fastcall PictureKinds(Self *self, void *);
    static void __fastcall AddToAlbum(Self *self, void *);
    static void __fastcall RemoveShot(Self *self, void *);
    static void __fastcall DeleteSnapshot(Self *self, void *);
    static void __fastcall ThumbnailToSnapshot(Self *self, void *, cRZString *name, bool inAlbumDirectory);
    static void __fastcall SnapshotToThumbnail(Self *self, void *, cRZString *name, bool inAlbumDirectory);
};

} // namespace nTSUI
