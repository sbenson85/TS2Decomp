#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/cRZWinProc4.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSTutorialParser.h" // cITSTutorialEpisodeInfo
#include "ui/cTSWinProcFamilyThumbnail.h"
#include "ui/cTSWinProcGrid.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// How far the player got with an episode (cITSTutorialEpisodeInfo::GetUnidentified90), as the dialog shows it.
namespace tutorial_ui {
constexpr uint32_t kEpisodeComplete = 2;
constexpr uint32_t kEpisodeLocked = 4; // an episode before it is not complete
inline bool IsPlayable(cITSTutorialEpisodeInfo *episode)
{
    return episode->GetUnidentified90() != kEpisodeComplete && episode->GetUnidentified90() != kEpisodeLocked;
}
} // namespace tutorial_ui

// cITSWinProcTutorialEpisodeThumbnail (iid 0xac8d4d7c, 10 slots): one cell of the episode catalog. The original gave it the
// id of cITSWinProcFamilyThumbnail, a family catalog's cell, though the two have other slots (0xe0352c and 0xddb040).
class cITSWinProcTutorialEpisodeThumbnail : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = cITSWinProcFamilyThumbnail::kIid;

    // Slot 3: drawn by the next Refresh.
    // eax-ignored: 0x7db381 tail-calls the reference's assignment (0x142080); its callers 0x7db3aa and 0x7daf89 drop it.
    virtual void SetEpisode(cITSTutorialEpisodeInfo *episode) = 0;
    virtual void SetSelected(bool selected) = 0;                   // slot 4
    virtual bool IsSelected() = 0;                                 // slot 5
    virtual void SetIndex(uint32_t index) = 0;                     // slot 6
    virtual uint32_t GetIndex() = 0;                               // slot 7
    virtual void Refresh() = 0;                                    // slot 8
    virtual ifaces::cIGZWin *GetWindow() = 0;                      // slot 9
};

// cTSWinProcTutorialEpisodeThumbnail (0x28 bytes; RVAs 1.18.0.187): a button with an episode's picture, the title as its
// tooltip and a mark on an episode that is complete or locked. A click selects the cell in the catalog, the user data of
// its window.
//   +0x00 cRZWinProc4 (vtable 0xe034c4, 25 slots)
//   +0x08 cITSWinProcTutorialEpisodeThumbnail (0xe0352c, 10 slots)
class cTSWinProcTutorialEpisodeThumbnail : public cRZWinProc4, public cITSWinProcTutorialEpisodeThumbnail {
public:
    static constexpr uint32_t kSize = 0x28;
    static constexpr uint32_t kOriginalVTable = 0xe034c4;
    static constexpr uint32_t kOriginalFaceVTable = 0xe0352c;

    static constexpr uint32_t kCommandButtonClick = 0x287259f6;

    enum Control : uint32_t {
        kUnplayableFrame = 0xa1, // its image has the shape the picture is cut to
        kPlayableFrame = 0xa2,
        kPicture = 0xa3,
        kCompleteMark = 0xa4,
        kLockedMark = 0xa5,
        kButton = 0xa6,
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcTutorialEpisodeThumbnail();                    // 0x7dad06
    ~cTSWinProcTutorialEpisodeThumbnail() noexcept override; // 0x7dad84 (deleting: 0x7dae43)

    cTSWinProcTutorialEpisodeThumbnail(const cTSWinProcTutorialEpisodeThumbnail &) = delete;
    cTSWinProcTutorialEpisodeThumbnail &operator=(const cTSWinProcTutorialEpisodeThumbnail &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, folded 0x5d7ba4
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7db4be: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7db6e7: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x7db691

    void SetEpisode(cITSTutorialEpisodeInfo *episode) override; // slot 3, 0x7db381
    void SetSelected(bool selected) override;                   // slot 4, 0x7db389
    bool IsSelected() override { return mSelected; }            // slot 5, folded 0x1458b0
    void SetIndex(uint32_t index) override { mIndex = index; }  // slot 6, folded 0x14a260
    uint32_t GetIndex() override { return mIndex; }             // slot 7, folded 0x46390
    void Refresh() override;                                    // slot 8, 0x7db1a4
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); } // slot 9, folded 0x145770

    // DEVIATION(init): 0x7dad06 sets neither of these two.
    bool mSelected = false;                            // +0x0c
    uint32_t mIndex = 0;                               // +0x10: in the catalog's episodes
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;          // +0x14
    cRZAutoRefCount<cIGZWinBitmap> mPicture;           // +0x18
    cRZAutoRefCount<cIGZBuffer> mMask;                 // +0x1c: the frame's image
    cRZAutoRefCount<cIGZWinBtn> mButton;               // +0x20
    cRZAutoRefCount<cITSTutorialEpisodeInfo> mEpisode; // +0x24

private:
    void ShowPicture();
};

static_assert(sizeof(cTSWinProcTutorialEpisodeThumbnail) == cTSWinProcTutorialEpisodeThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcTutorialEpisodeThumbnail, mSelected) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcTutorialEpisodeThumbnail, mWindow) == 0x14, "layout");
static_assert(offsetof(cTSWinProcTutorialEpisodeThumbnail, mEpisode) == 0x24, "layout");

// cITSWinProcTutorialEpisodeCatalog (iid 0x2cd9a0b0, 10 slots): the grid of episodes as the tutorial dialog uses it.
class cITSWinProcTutorialEpisodeCatalog : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x2cd9a0b0;

    // Slot 3: shows the episodes of this group, with the first one that can be played chosen.
    virtual void ShowEpisodes(uint32_t group) = 0;
    virtual void Show() = 0;                                  // slot 4
    virtual void Hide() = 0;                                  // slot 5
    virtual bool IsShown() = 0;                               // slot 6: with a window only
    virtual ifaces::cIGZWin *GetWindow() = 0;                 // slot 7
    virtual void SetSize(uint32_t rows, uint32_t columns) = 0; // slot 8: before the window is attached
    virtual cITSTutorialEpisodeInfo *GetChosenEpisode() = 0;  // slot 9: null for none
};

// cTSWinProcTutorialEpisodeCatalog (0x17c bytes; RVAs 1.18.0.187): the episodes of the tutorial dialog as a paged grid. It
// tells the user data of its window, the dialog's window, when another one is chosen.
//   +0x000 cTSWinProcGrid (vtable 0xe03388, 46 slots; +0x08 0xe03444, +0x0c 0xe03458)
//   +0x160 cITSWinProcTutorialEpisodeCatalog (0xe0346c, 10 slots)
//
// Seven bodies are folded with those of other grid classes; they are overridden here and not hooked
// (docs/subsystems/ui-game/neighbourhood-dialogs.md).
class cTSWinProcTutorialEpisodeCatalog : public cTSWinProcGrid, public cITSWinProcTutorialEpisodeCatalog {
public:
    static constexpr uint32_t kSize = 0x17c;
    static constexpr uint32_t kOriginalVTable = 0xe03388;
    static constexpr uint32_t kOriginalGridVTable = 0xe03444;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xe03458;
    static constexpr uint32_t kOriginalFaceVTable = 0xe0346c;

    static constexpr uint32_t kThumbnailScript = 0xed0aa721;
    static constexpr uint32_t kCommandCellClicked = 0xccd9a149;   // from a cell; param2 is its index
    static constexpr uint32_t kCommandEpisodeChosen = 0xccdaf715; // to the dialog

    static constexpr uint32_t kNoEpisode = 0xffffffff;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnFaceVTable();

    cTSWinProcTutorialEpisodeCatalog();                    // 0x7dacab
    ~cTSWinProcTutorialEpisodeCatalog() noexcept override; // 0x7dad50 (deleting: 0x7dae21)

    cTSWinProcTutorialEpisodeCatalog(const cTSWinProcTutorialEpisodeCatalog &) = delete;
    cTSWinProcTutorialEpisodeCatalog &operator=(const cTSWinProcTutorialEpisodeCatalog &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7db149
    uint32_t AddRef() override { return cTSWinProcGrid::AddRef(); }
    uint32_t Release() override { return cTSWinProcGrid::Release(); }

    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7db475
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, folded 0x6e158e
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x7db5ad
    uint32_t GetItemCount() override;                                             // slot 25, folded 0x6e0088
    bool PopulateCell(GridCell *cell, uint32_t index) override;                   // slot 27, 0x7db3aa
    bool CreateCell(ifaces::cIGZWin *parent, GridCell *cell) override;            // slot 28, 0x7dae62
    void HideCell(GridCell *cell) override;                                       // slot 35, 0x7daf89

    void ShowEpisodes(uint32_t group) override;             // slot 3, 0x7daff0
    void Show() override;                                   // slot 4, folded 0x5db0a4
    void Hide() override;                                   // slot 5, folded 0x5da161
    bool IsShown() override;                                // slot 6, folded 0x5da1f2
    ifaces::cIGZWin *GetWindow() override;                  // slot 7, folded 0x5da154
    void SetSize(uint32_t rows, uint32_t columns) override; // slot 8, folded 0x6e067c
    cITSTutorialEpisodeInfo *GetChosenEpisode() override;   // slot 9, 0x7daf70

    uint32_t mRowCount = 1;                                         // +0x164
    uint32_t mColumnCount = 1;                                      // +0x168
    uint32_t mChosen = kNoEpisode;                                  // +0x16c. DEVIATION(init): 0x7dacab leaves it unset
    std::vector<cRZAutoRefCount<cITSTutorialEpisodeInfo>> mEpisodes; // +0x170

private:
    void NotifyEpisodeChosen();
};

static_assert(sizeof(cTSWinProcTutorialEpisodeCatalog) == cTSWinProcTutorialEpisodeCatalog::kSize, "size");
static_assert(offsetof(cTSWinProcTutorialEpisodeCatalog, mRowCount) == 0x164, "layout");
static_assert(offsetof(cTSWinProcTutorialEpisodeCatalog, mEpisodes) == 0x170, "layout");

extern "C" const uint8_t cTSWinProcTutorialEpisodeCatalog_Constructor;   // 0x7dacab
extern "C" const uint8_t cTSWinProcTutorialEpisodeCatalog_Destructor;    // 0x7dad50
extern "C" const uint8_t cTSWinProcTutorialEpisodeThumbnail_Constructor; // 0x7dad06
extern "C" const uint8_t cTSWinProcTutorialEpisodeThumbnail_Destructor;  // 0x7dad84

extern "C" const OwnedVTable ts2_cTSWinProcTutorialEpisodeCatalog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcTutorialEpisodeCatalog_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcTutorialEpisodeCatalog_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcTutorialEpisodeCatalog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcTutorialEpisodeThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcTutorialEpisodeThumbnail_face_vftable;
inline const void *cTSWinProcTutorialEpisodeCatalog::OwnVTable()
{
    return &ts2_cTSWinProcTutorialEpisodeCatalog_vftable;
}
inline const void *cTSWinProcTutorialEpisodeCatalog::OwnGridVTable()
{
    return &ts2_cTSWinProcTutorialEpisodeCatalog_grid_vftable;
}
inline const void *cTSWinProcTutorialEpisodeCatalog::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcTutorialEpisodeCatalog_msgtarget_vftable;
}
inline const void *cTSWinProcTutorialEpisodeCatalog::OwnFaceVTable()
{
    return &ts2_cTSWinProcTutorialEpisodeCatalog_face_vftable;
}
inline const void *cTSWinProcTutorialEpisodeThumbnail::OwnVTable()
{
    return &ts2_cTSWinProcTutorialEpisodeThumbnail_vftable;
}
inline const void *cTSWinProcTutorialEpisodeThumbnail::OwnFaceVTable()
{
    return &ts2_cTSWinProcTutorialEpisodeThumbnail_face_vftable;
}

// The game's slot RVAs (src/hook/tables/cTSWinProcTutorialDialog.cpp): `this`, or for the slots of the class's own
// interface that face, in ecx. Each runs the member qualified.
struct cTSWinProcTutorialEpisodeCatalogAdapters {
    using Self = cTSWinProcTutorialEpisodeCatalog;
    using Face = cITSWinProcTutorialEpisodeCatalog;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall PopulateCell(Self *self, void *, Self::GridCell *cell, uint32_t index);
    static bool __fastcall CreateCell(Self *self, void *, ifaces::cIGZWin *parent, Self::GridCell *cell);
    static void __fastcall HideCell(Self *self, void *, Self::GridCell *cell);
    static void __fastcall ShowEpisodes(Face *face, void *, uint32_t group);
    static cITSTutorialEpisodeInfo *__fastcall GetChosenEpisode(Face *face);
};
struct cTSWinProcTutorialEpisodeThumbnailAdapters {
    using Self = cTSWinProcTutorialEpisodeThumbnail;
    using Face = cITSWinProcTutorialEpisodeThumbnail;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall SetEpisode(Face *face, void *, cITSTutorialEpisodeInfo *episode); // eax-ignored: as the slot
    static void __fastcall SetSelected(Face *face, void *, bool selected);
    static void __fastcall Refresh(Face *face);
};
