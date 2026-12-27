#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/cRZWinProc4.h"

#include <cstddef>
#include <cstdint>

class cITSModelMaterialEntry;
class cITSObjectSelector;

// cITSWinProcMaterialThumbnail (iid 0xec58bb6b, 8 slots): one cell of the grid of an object's materials.
class cITSWinProcMaterialThumbnail : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xec58bb6b;

    virtual ifaces::cIGZWin *GetWindow() = 0;    // slot 3
    virtual void SetSelected(bool selected) = 0; // slot 4
    // slot 5: shows the object in that material; what is shown stays when either is null.
    virtual void SetMaterial(cITSObjectSelector *selector, cITSModelMaterialEntry *material) = 0;
    virtual void SetIndex(uint32_t index) = 0; // slot 6
    virtual uint32_t GetIndex() = 0;           // slot 7: of the material in the catalog
};

// cTSWinProcMaterialThumbnail (0x20 bytes; RVAs 1.18.0.187): a button with a picture of the object in one of its materials,
// and a mark on a material that came as custom content. It tells its window's parent about clicks.
//   +0x00 cRZWinProc4 (the game's vtable 0xe00f64, 25 slots)
//   +0x08 cITSWinProcMaterialThumbnail (0xe00fcc, 8 slots)
//
// A real class. Only the material catalog makes one (0x7c233d).
class cTSWinProcMaterialThumbnail : public cRZWinProc4, public cITSWinProcMaterialThumbnail {
public:
    static constexpr uint32_t kSize = 0x20;
    static constexpr uint32_t kOriginalVTable = 0xe00f64;
    static constexpr uint32_t kOriginalFaceVTable = 0xe00fcc;

    // The windows of the thumbnail's script.
    enum Control : uint32_t {
        kButton = 1, // stays pressed while the material is the selected one
        kPicture = 2,
        kCustomContentMark = 3,
    };
    // The commands (WindowMessage::kCommand, param1) it sends its window's parent, with its index as param2.
    static constexpr int32_t kCommandClicked = 0x0c58bb8c;
    static constexpr int32_t kCommandPictureRemoved = 0x0fb2d407;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcMaterialThumbnail();           // 0x7c21b3
    ~cTSWinProcMaterialThumbnail() noexcept override; // 0x7c2280 (deleting: 0x7c231e)

    // cIGZUnknown (both faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7c2a9d
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7c301b: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7c34b9: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x7c33eb

    // cITSWinProcMaterialThumbnail
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); }                               // slot 3, folded 0x145770
    void SetSelected(bool selected) override;                                                     // slot 4, 0x7c2d9c
    void SetMaterial(cITSObjectSelector *selector, cITSModelMaterialEntry *material) override;    // slot 5, 0x7c2ae2
    void SetIndex(uint32_t index) override { mIndex = index; }                                    // slot 6, folded 0x20daf0
    uint32_t GetIndex() override { return mIndex; }                                               // slot 7, folded 0x149d00

    cRZAutoRefCount<cITSObjectSelector> mSelector;     // +0x0c
    cRZAutoRefCount<cITSModelMaterialEntry> mMaterial; // +0x10
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;          // +0x14
    cRZAutoRefCount<cIGZBuffer> mMask;                 // +0x18: the picture's shape, from the script's own image
    // DEVIATION(init): 0x7c21b3 leaves it unset; the catalog sets it before anything reads it.
    uint32_t mIndex = 0; // +0x1c

private:
    bool OnButton(ifaces::cIGZWin *window, const WindowMessage *message); // 0x7c333a
    bool RedrawPicture();
    void ShowTooltip();
    void ShowPicture();
    void TellParent(int32_t command);
};
static_assert(sizeof(cTSWinProcMaterialThumbnail) == cTSWinProcMaterialThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcMaterialThumbnail, mSelector) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcMaterialThumbnail, mMaterial) == 0x10, "layout");
static_assert(offsetof(cTSWinProcMaterialThumbnail, mWindow) == 0x14, "layout");
static_assert(offsetof(cTSWinProcMaterialThumbnail, mMask) == 0x18, "layout");
static_assert(offsetof(cTSWinProcMaterialThumbnail, mIndex) == 0x1c, "layout");

extern "C" const uint8_t cTSWinProcMaterialThumbnail_Constructor; // 0x7c21b3

extern "C" const OwnedVTable ts2_cTSWinProcMaterialThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcMaterialThumbnail_face_vftable;
inline const void *cTSWinProcMaterialThumbnail::OwnVTable() { return &ts2_cTSWinProcMaterialThumbnail_vftable; }
inline const void *cTSWinProcMaterialThumbnail::OwnFaceVTable() { return &ts2_cTSWinProcMaterialThumbnail_face_vftable; }
