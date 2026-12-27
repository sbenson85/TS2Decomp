#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/GameAllocator.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ts/cTSBadge.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSWinProcBadgePopup.h"
#include "ui/cTSWinProcGrid.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cITSObjectSelector;

// 0x77e871 (__cdecl): the GUID of the badge with this place in the texts' table; 0 from kBadgeKinds on.
constexpr uint32_t kBadgeKinds = 11;
uint32_t __cdecl GetBadgeGuid(uint32_t kind);

// 0x77e7b6 (__cdecl): the name of the badge with its level; empty without a badge or a level, or for an unknown GUID.
cRZString __cdecl GetBadgeTitle(cITSBadge *badge);

// 0x77e5cc (the first list in ecx): whether two lists have the same badges in the same order.
bool SameBadges(const BadgeList &a, const BadgeList &b);

// ---- cTSWinProcBadgeThumbnail ----------------------------------------------------------------------------------------

// cITSWinProcBadgeThumbnail (iid 0x3071b94f, 6 slots): the +8 face, through which the grid fills its cells.
class cITSWinProcBadgeThumbnail : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x3071b94f;

    virtual void SetBadge(cITSBadge *badge) = 0;    // slot 3
    virtual void Update() = 0;                      // slot 4: shows the badge that was set
    virtual ifaces::cIGZWin *GetWindow() = 0;       // slot 5
};

// cTSWinProcBadgeThumbnail (0x24 bytes; in the original an unnamed namespace's): one badge of the grid, a button with the
// badge's picture.
//   +0x00 cRZWinProc4 (the game's vtable 0xdfc96c, 25 slots)
//   +0x08 cITSWinProcBadgeThumbnail (0xdfc9d4, 6 slots)
class cTSWinProcBadgeThumbnail : public cRZWinProc4, public cITSWinProcBadgeThumbnail {
public:
    static constexpr uint32_t kSize = 0x24;
    static constexpr uint32_t kOriginalVTable = 0xdfc96c;
    static constexpr uint32_t kOriginalFaceVTable = 0xdfc9d4;

    static constexpr int32_t kCommandButtonClick = 0x287259f6;
    // What the parent window is told of a click: the badge and the window clicked.
    static constexpr uint32_t kCommandBadge = 0x108d4a6f;

    enum Control : uint32_t { kMask = 1, kIcon = 2, kButton = 3 };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcBadgeThumbnail();                    // 0x77e3b7
    ~cTSWinProcBadgeThumbnail() noexcept override; // 0x77e4f9 (deleting: 0x77e67b)
    cTSWinProcBadgeThumbnail(const cTSWinProcBadgeThumbnail &) = delete;
    cTSWinProcBadgeThumbnail &operator=(const cTSWinProcBadgeThumbnail &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x77e984
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x77f187: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x77f2e4: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x77f26e

    // cITSWinProcBadgeThumbnail
    void SetBadge(cITSBadge *badge) override { mBadge = badge; }      // slot 3, folded 0x607543
    void Update() override;                                           // slot 4, 0x77e9c9
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); }   // slot 5, folded 0x147a30

    cRZAutoRefCount<ifaces::cIGZWin> mWindow;    // +0x0c
    cRZAutoRefCount<cIGZWinBitmap> mIcon;        // +0x10
    cRZAutoRefCount<cIGZWinBitmap> mMaskPicture; // +0x14
    cRZAutoRefCount<cIGZBuffer> mMask;           // +0x18: mMaskPicture's image, the shape the icon is cut to
    cRZAutoRefCount<cIGZWinBtn> mButton;         // +0x1c
    cRZAutoRefCount<cITSBadge> mBadge;           // +0x20
};
static_assert(sizeof(cTSWinProcBadgeThumbnail) == cTSWinProcBadgeThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcBadgeThumbnail, mWindow) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcBadgeThumbnail, mIcon) == 0x10, "layout");
static_assert(offsetof(cTSWinProcBadgeThumbnail, mMask) == 0x18, "layout");
static_assert(offsetof(cTSWinProcBadgeThumbnail, mButton) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcBadgeThumbnail, mBadge) == 0x20, "layout");

// ---- cTSWinProcBadgeGrid ---------------------------------------------------------------------------------------------

// cITSWinProcBadgeGrid (iid 0x307220f9, 7 slots): the +0x160 face, for the panels that show a Sim's badges.
class cITSWinProcBadgeGrid : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x307220f9;

    // slot 3: makes the grid the window's procedure, with this script for its cells. False without a window.
    virtual bool Attach(ifaces::cIGZWinGen *window, uint32_t thumbnailScriptId) = 0;
    virtual void SetBadges(const BadgeList *badges) = 0; // slot 4: and shows them; the page stays if they are the same
    virtual void Show() = 0;                             // slot 5
    virtual void Clear() = 0;                            // slot 6
};

// cTSWinProcBadgeGrid (0x174 bytes; RVAs 1.18.0.187): the grid of a Sim's talent badges, and the popup about the one clicked.
//   +0x000 cTSWinProcGrid (the game's vtables 0xdfc774, 46 slots; +0x08 0xdfc830; +0x0c 0xdfc844)
//   +0x160 cITSWinProcBadgeGrid (0xdfc858, 7 slots)
class cTSWinProcBadgeGrid : public cTSWinProcGrid, public cITSWinProcBadgeGrid {
public:
    static constexpr uint32_t kSize = 0x174;
    static constexpr uint32_t kOriginalVTable = 0xdfc774;
    static constexpr uint32_t kOriginalGridVTable = 0xdfc830;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xdfc844;
    static constexpr uint32_t kOriginalFaceVTable = 0xdfc858;

    static constexpr uint32_t kHeader = 0x1007; // the child the popup points at

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnFaceVTable();

    cTSWinProcBadgeGrid();                    // 0x77e2fa
    ~cTSWinProcBadgeGrid() noexcept override; // 0x77e404 (deleting: 0x77e637)

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x77e929
    uint32_t AddRef() override { return cTSWinProcGrid::AddRef(); }
    uint32_t Release() override { return cTSWinProcGrid::Release(); }

    // cTSWinProcGrid
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x77f2af: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x77f245
    uint32_t GetItemCount() override { return static_cast<uint32_t>(mBadges.size()); } // slot 25, folded 0x669e54
    bool PopulateCell(GridCell *cell, uint32_t index) override;                   // slot 27, 0x77ee77
    bool CreateCell(ifaces::cIGZWin *window, GridCell *cell) override;            // slot 28, 0x77e6bf

    // cITSWinProcBadgeGrid
    bool Attach(ifaces::cIGZWinGen *window, uint32_t thumbnailScriptId) override; // slot 3, 0x77e8fb
    void SetBadges(const BadgeList *badges) override;                             // slot 4, 0x77f0ce
    void Show() override;                                                         // slot 5, folded 0x5db0a4
    void Clear() override;                                                        // slot 6, 0x77e69a

    // 0x77eefc: the popup about `badge`, beside `window` (the grid when null); hidden without a badge or the header.
    void ShowPopup(cITSBadge *badge, ifaces::cIGZWin *window);

    BadgeList mBadges;                            // +0x164
    cRZAutoRefCount<cTSWinProcBadgePopup> mPopup; // +0x170
};
static_assert(sizeof(cTSWinProcBadgeGrid) == cTSWinProcBadgeGrid::kSize, "size");
static_assert(offsetof(cTSWinProcBadgeGrid, mBadges) == 0x164, "layout");
static_assert(offsetof(cTSWinProcBadgeGrid, mPopup) == 0x170, "layout");

extern "C" const uint8_t cTSWinProcBadgeThumbnail_Constructor; // 0x77e3b7
extern "C" const uint8_t cTSWinProcBadgeThumbnail_Destructor;  // 0x77e4f9
extern "C" const uint8_t cTSWinProcBadgeGrid_Constructor;      // 0x77e2fa
extern "C" const uint8_t cTSWinProcBadgeGrid_Destructor;       // 0x77e404

extern "C" const OwnedVTable ts2_cTSWinProcBadgeThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcBadgeThumbnail_face_vftable;
inline const void *cTSWinProcBadgeThumbnail::OwnVTable() { return &ts2_cTSWinProcBadgeThumbnail_vftable; }
inline const void *cTSWinProcBadgeThumbnail::OwnFaceVTable() { return &ts2_cTSWinProcBadgeThumbnail_face_vftable; }

extern "C" const OwnedVTable ts2_cTSWinProcBadgeGrid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcBadgeGrid_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcBadgeGrid_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcBadgeGrid_face_vftable;
inline const void *cTSWinProcBadgeGrid::OwnVTable() { return &ts2_cTSWinProcBadgeGrid_vftable; }
inline const void *cTSWinProcBadgeGrid::OwnGridVTable() { return &ts2_cTSWinProcBadgeGrid_grid_vftable; }
inline const void *cTSWinProcBadgeGrid::OwnMsgTargetVTable() { return &ts2_cTSWinProcBadgeGrid_msgtarget_vftable; }
inline const void *cTSWinProcBadgeGrid::OwnFaceVTable() { return &ts2_cTSWinProcBadgeGrid_face_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcBusinessRewardsBadges.cpp): each runs the member qualified.
struct cTSWinProcBadgeThumbnailAdapters {
    using Self = cTSWinProcBadgeThumbnail;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall Update(cITSWinProcBadgeThumbnail *face);
};

struct cTSWinProcBadgeGridAdapters {
    using Self = cTSWinProcBadgeGrid;
    using Face = cITSWinProcBadgeGrid;
    static bool __fastcall SameBadges(const BadgeList *list, void *, const BadgeList *other);
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall PopulateCell(Self *self, void *, Self::GridCell *cell, uint32_t index);
    static bool __fastcall CreateCell(Self *self, void *, ifaces::cIGZWin *window, Self::GridCell *cell);
    static bool __fastcall Attach(Face *face, void *, ifaces::cIGZWinGen *window, uint32_t thumbnailScriptId);
    static void __fastcall SetBadges(Face *face, void *, const BadgeList *badges);
    static void __fastcall Clear(Face *face);
    static void __fastcall ShowPopup(Self *self, void *, cITSBadge *badge, ifaces::cIGZWin *window);
};
