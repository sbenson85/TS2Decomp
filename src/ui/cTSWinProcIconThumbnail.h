#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/cRZWinProc4.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUICollectionsSupport.h"

#include <cstddef>
#include <cstdint>

// cITSWinProcIconThumbnail (iid 0x4cad05dd, 8 slots): the +8 face, by which the collection dialog fills a cell.
class cITSWinProcIconThumbnail : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4cad05dd;

    virtual void SetIconIndex(uint32_t index) = 0;  // slot 3: which of the collections support's icons
    virtual uint32_t GetIconIndex() = 0;            // slot 4
    virtual void SetSelected(bool selected) = 0;    // slot 5
    virtual void Refresh() = 0;                     // slot 6: the picture again
    virtual ifaces::cIGZWin *GetWindow() = 0;       // slot 7
};

// cTSWinProcIconThumbnail (0x24 bytes; RVAs 1.18.0.187): one cell of cTSWinProcCollectionDialog: a toggle button with one
// of the pictures that a collection can have.
//   +0x00 cRZWinProc4 (the game's vtable 0xdfffd4, 25 slots)
//   +0x08 cITSWinProcIconThumbnail (0xe0003c, 8 slots)
//
// A real class. Only the dialog's CreateCell makes one, so nothing of the game's own tables is reached.
class cTSWinProcIconThumbnail : public cRZWinProc4, public cITSWinProcIconThumbnail {
public:
    static constexpr uint32_t kSize = 0x24;
    static constexpr uint32_t kOriginalVTable = 0xdfffd4;
    static constexpr uint32_t kOriginalFaceVTable = 0xe0003c;

    static constexpr uint32_t kCommandPicked = 0x4cad05e3; // to the parent: the icon's index

    enum Control : uint32_t { kButton = 1, kPicture = 2 };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcIconThumbnail();                    // 0x7b9ba6
    ~cTSWinProcIconThumbnail() noexcept override; // 0x7b9c76 (deleting: 0x7b9d35)
    cTSWinProcIconThumbnail(const cTSWinProcIconThumbnail &) = delete;
    cTSWinProcIconThumbnail &operator=(const cTSWinProcIconThumbnail &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7ba179
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7ba61a: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7ba9cd: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x7ba963

    // cITSWinProcIconThumbnail
    void SetIconIndex(uint32_t index) override;                     // slot 3, 0x7ba33e
    uint32_t GetIconIndex() override { return mIndex; }             // slot 4, folded 0x148ba0
    void SetSelected(bool selected) override;                       // slot 5, folded 0x75dcbd
    void Refresh() override;                                        // slot 6, 0x7ba1be
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); } // slot 7, folded 0x147a30

    cRZAutoRefCount<ifaces::cIGZWin> mWindow;               // +0x0c
    cRZAutoRefCount<cIGZWinBitmap> mPicture;                // +0x10
    cRZAutoRefCount<cIGZBuffer> mPictureImage;              // +0x14: in the size of the picture's window
    cRZAutoRefCount<cIGZWinBtn> mButton;                    // +0x18
    cRZAutoRefCount<cITSUICollectionsSupport> mCollections; // +0x1c: has the icons
    uint32_t mIndex = 0;                                    // +0x20

private:
    void MakePictureImage();
};
static_assert(sizeof(cTSWinProcIconThumbnail) == cTSWinProcIconThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcIconThumbnail, mWindow) == 0xc, "layout");
static_assert(offsetof(cTSWinProcIconThumbnail, mPictureImage) == 0x14, "layout");
static_assert(offsetof(cTSWinProcIconThumbnail, mCollections) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcIconThumbnail, mIndex) == 0x20, "layout");

extern "C" const uint8_t cTSWinProcIconThumbnail_Constructor; // 0x7b9ba6
extern "C" const OwnedVTable ts2_cTSWinProcIconThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcIconThumbnail_face_vftable;
inline const void *cTSWinProcIconThumbnail::OwnVTable() { return &ts2_cTSWinProcIconThumbnail_vftable; }
inline const void *cTSWinProcIconThumbnail::OwnFaceVTable() { return &ts2_cTSWinProcIconThumbnail_face_vftable; }
