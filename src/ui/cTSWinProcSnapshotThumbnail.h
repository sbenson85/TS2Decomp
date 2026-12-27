#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ui/cIGZWinBitmap.h"

#include <cstddef>
#include <cstdint>

class cITSSimulator;
namespace ifaces {
class cIGZWin;
}

// cITSWinProcSnapshotThumbnail (iid 0x0c856aa6, 14 slots). RVAs are 1.18.0.187.
class cITSWinProcSnapshotThumbnail : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x0c856aa6;

    virtual void Hide() = 0;                                         // slot 3 (folded 0x761dd3)
    virtual void Show() = 0;                                         // slot 4 (folded 0x76264c)
    virtual void SetSelected(bool selected) = 0;                     // slot 5, 0x763c3f
    virtual void SetHighlighted(bool highlighted) = 0;               // slot 6, 0x763c21: the mouse is over it
    virtual void SetAvailable(bool available) = 0;                   // slot 7, 0x763be9
    virtual bool SetPicture(const char *name, uint32_t index) = 0;   // slot 8, 0x763d32
    virtual ifaces::cIGZWin *GetWindow() = 0;                        // slot 9 (folded 0x147a30)
    virtual void SetIndex(uint32_t index) = 0;                       // slot 10 (folded 0x1e5370): of the picture in the bin
    virtual uint32_t GetIndex() = 0;                                 // slot 11 (folded 0x1e0950)
    virtual void SetCell(uint32_t cell) = 0;                         // slot 12 (folded 0x55a5e0): of the bin's page
    virtual uint32_t GetCell() = 0;                                  // slot 13 (folded 0x16e970)
};

// cTSWinProcSnapshotThumbnail (0x60 bytes): a snapshot in cTSWinProcSnapshotBin: a frame that shows whether it is selected or
// under the mouse, the picture, a badge for each holiday destination and a button.
//   +0x00 cRZWinProc4 (game vtable 0xdf8ea0, 25 slots)
//   +0x08 cITSWinProcSnapshotThumbnail (game vtable 0xdf8f08, 14 slots)
class cTSWinProcSnapshotThumbnail : public cRZWinProc4, public cITSWinProcSnapshotThumbnail {
public:
    static constexpr uint32_t kSize = 0x60;
    static constexpr uint32_t kOriginalVTable = 0xdf8ea0;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf8f08;

    // What the bin is told (commands to the parent window).
    static constexpr uint32_t kCommandPicked = 0x8c854934;     // the index and the cell
    static constexpr uint32_t kCommandMouseEnter = 0x8c854938; // the index
    static constexpr uint32_t kCommandMouseLeave = 0x8c85493b; // the window's id

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcSnapshotThumbnail();                    // 0x762f3a
    ~cTSWinProcSnapshotThumbnail() noexcept override; // 0x763022 (deleting destructor 0x763108)
    cTSWinProcSnapshotThumbnail(const cTSWinProcSnapshotThumbnail &) = delete;
    cTSWinProcSnapshotThumbnail &operator=(const cTSWinProcSnapshotThumbnail &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x763af2
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x764594
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7 (folded 0x6322b6)
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x764b58

    // cITSWinProcSnapshotThumbnail (+8)
    void Hide() override;
    void Show() override;
    void SetSelected(bool selected) override;
    void SetHighlighted(bool highlighted) override;
    void SetAvailable(bool available) override;
    bool SetPicture(const char *name, uint32_t index) override;
    ifaces::cIGZWin *GetWindow() override { return mWindow; }
    void SetIndex(uint32_t index) override { mIndex = index; }
    uint32_t GetIndex() override { return mIndex; }
    void SetCell(uint32_t cell) override { mCell = cell; }
    uint32_t GetCell() override { return mCell; }

    bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // 0x7648fc: selects it and tells the bin
    void OnMouseEnter();                                                 // 0x76494d
    void OnMouseLeave();                                                 // 0x764996

    enum FrameImage : uint32_t { kFrameUnavailable, kFramePlain, kFrameSelected, kFrameHighlighted };
    void ShowFrame(FrameImage frame); // 0x763b4c: one of the four pictures side by side in the frame's image

    ifaces::cIGZWin *mWindow = nullptr;            // +0x0c: not counted
    cITSSimulator *mSimulator = nullptr;           // +0x10: fetched and not used
    uint32_t mUnidentified14 = 0;                  // +0x14: not used; the original leaves it as it was
    cRZAutoRefCount<cIGZWinBitmap> mFrame;         // +0x18
    cRZAutoRefCount<cIGZWinBitmap> mPicture;       // +0x1c
    cRZAutoRefCount<cIGZWinBtn> mButton;           // +0x20
    cRZAutoRefCount<cIGZBuffer> mMask;             // +0x24: the script's picture, whose alpha the snapshots get
    cRZAutoRefCount<cIGZWinBitmap> mTropicalBadge; // +0x28
    cRZAutoRefCount<cIGZWinBitmap> mMountainBadge; // +0x2c
    cRZAutoRefCount<cIGZWinBitmap> mFarEastBadge;  // +0x30
    cRZString mName;                               // +0x34: the thumbnail's file name
    bool mAvailable = false;                       // +0x54
    bool mSelected = false;                        // +0x55
    uint32_t mIndex = 0;                           // +0x58
    uint32_t mCell = 0;                            // +0x5c: the original leaves it as it was

private:
    cRZString OwnerName() const;
};

static_assert(sizeof(cTSWinProcSnapshotThumbnail) == cTSWinProcSnapshotThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcSnapshotThumbnail, mWindow) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcSnapshotThumbnail, mFrame) == 0x18, "layout");
static_assert(offsetof(cTSWinProcSnapshotThumbnail, mMask) == 0x24, "layout");
static_assert(offsetof(cTSWinProcSnapshotThumbnail, mName) == 0x34, "layout");
static_assert(offsetof(cTSWinProcSnapshotThumbnail, mAvailable) == 0x54, "layout");
static_assert(offsetof(cTSWinProcSnapshotThumbnail, mIndex) == 0x58, "layout");

extern "C" const uint8_t cTSWinProcSnapshotThumbnail_Constructor; // 0x762f3a
extern "C" const uint8_t cTSWinProcSnapshotThumbnail_Destructor;  // 0x763022
extern "C" const OwnedVTable ts2_cTSWinProcSnapshotThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSnapshotThumbnail_face_vftable;
inline const void *cTSWinProcSnapshotThumbnail::OwnVTable() { return &ts2_cTSWinProcSnapshotThumbnail_vftable; }
inline const void *cTSWinProcSnapshotThumbnail::OwnFaceVTable() { return &ts2_cTSWinProcSnapshotThumbnail_face_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcDeferredWidgets.cpp): each runs the member qualified; the calls inside stay
// virtual, as the original's.
struct cTSWinProcSnapshotThumbnailAdapters {
    using Self = cTSWinProcSnapshotThumbnail;
    using Face = cITSWinProcSnapshotThumbnail;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall OnMouseEnter(Self *self, void *);
    static void __fastcall OnMouseLeave(Self *self, void *);
    static void __fastcall ShowFrame(Self *self, void *, uint32_t frame);
    static void __fastcall SetSelected(Face *face, void *, bool selected);
    static void __fastcall SetHighlighted(Face *face, void *, bool highlighted);
    static void __fastcall SetAvailable(Face *face, void *, bool available);
    static bool __fastcall SetPicture(Face *face, void *, const char *name, uint32_t index);
};
