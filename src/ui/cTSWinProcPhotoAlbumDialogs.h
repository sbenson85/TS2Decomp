#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ui/cTSAlbumLoader.h" // cIAlbum
#include "ui/cTSWinProcAlbumShotsBin.h"
#include "ui/cTSWinProcBaseObjectDialog.h" // cITSObjectDialog
#include "ui/cTSWinProcSnapshotBin.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cITSObject;
namespace nTSUI {
class cIAlbumManager;
}
namespace ifaces {
class cIGZWin;
class cIGZWinMgr;
}

// The two dialogs about pictures a sim's family has of its own: in one the player turns snapshots into a photo album, or
// one of them into a painting; the other shows such an album. A behaviour script opens them and talks to them by the
// arguments of the object it gives them as target. RVAs are 1.18.0.187.

// Both dialogs' own interfaces have this one slot.
class cITSWinProcCreatePhotoAlbum : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xb349c0bc;

    virtual cITSObjectDialog *AsObjectDialog() = 0; // slot 3, folded 0x709921
};
class cITSWinProcViewPhotoAlbum : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x7353ee03;

    virtual cITSObjectDialog *AsObjectDialog() = 0; // slot 3, folded 0x709921
};

// What the two dialogs do alike (0x48 bytes):
//   +0x00 cRZWinProc4 (25 slots)
//   +0x08 cIGZMessageTarget2 (4 slots)
//   +0x0c cITSObjectDialog (13 slots)
//   +0x10 Face (4 slots)
template <class Face>
class PhotoAlbumDialog : public cRZWinProc4, public cIGZMessageTarget2, public cITSObjectDialog, public Face {
public:
    static constexpr uint32_t kCancelled = 3; // a State of these two dialogs only

    // cIGZUnknown (all four faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x70a0aa, 0x70b53c
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cITSObjectDialog
    void UnidentifiedObjectDialog3(uint32_t) override {}
    void UnidentifiedObjectDialog4(uint32_t) override {}
    cRZString &GetName() override; // slot 11, 0x709cb0, 0x70b416: an empty string

    // Face
    cITSObjectDialog *AsObjectDialog() override { return this; }

    cRZAutoRefCount<ifaces::cIGZWin> mWindow;        // +0x14
    cRZAutoRefCount<nTSUI::cIAlbumManager> mManager; // +0x18
    cRZAutoRefCount<nTSUI::cIAlbum> mAlbum;          // +0x1c
    bool mIsShowing = false;                         // +0x20: inside Show
    // DEVIATION(init): +0x24 is left as the heap had it by the constructors (0x7091f5, 0x70b168); ours is 0.
    // Unused: no function of the two classes (0x7091f5 to 0x70bb34) reads or writes it.
    uint32_t mUnidentified24 = 0;
    cRZString mPicture;                              // +0x28: the path of the snapshot shown large; empty without one

protected:
    PhotoAlbumDialog();
    ~PhotoAlbumDialog() noexcept override;

    // 0x709fde, 0x70b470: makes the window of the UI script, unless there is one. False when that fails.
    bool LoadWindow(uint32_t script);
    void RunModally(ifaces::cIGZWinMgr *windows); // shows the window with the game paused, until Close
    void Attach(ifaces::cIGZWin *window, MessageIdSet &heard);
    void Detach(MessageIdSet &heard);
    void Hide();        // 0x709d84
    void Close();       // 0x70992d: hides the window and ends its modal run
    void ShowPicture(); // 0x70a802, 0x70b78f: mPicture in the frame, if it loads
};

extern template class PhotoAlbumDialog<cITSWinProcCreatePhotoAlbum>;
extern template class PhotoAlbumDialog<cITSWinProcViewPhotoAlbum>;

// cTSWinProcCreatePhotoAlbum (0xf8 bytes): snapshots on one side, the new album's shots on the other. The player makes a
// painting of the picked snapshot while the album is empty, or the album once it has a shot, if the family can pay for it.
// What the script reads from the target's arguments afterwards: 0 whether it is a painting (1), 1 and 2 the album's id
// (low, high), 4 and 5 the painting's.
class cTSWinProcCreatePhotoAlbum : public PhotoAlbumDialog<cITSWinProcCreatePhotoAlbum> {
public:
    static constexpr uint32_t kSize = 0xf8;
    static constexpr uint32_t kOriginalVTable = 0xdf1cb0;
    static constexpr uint32_t kOriginalMsgTarget2VTable = 0xdf1d18;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdf1d2c;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf1d64;

    static const void *OwnVTable();
    static const void *OwnMsgTarget2VTable();
    static const void *OwnObjectDialogVTable();
    static const void *OwnFaceVTable();
    static cITSWinProcCreatePhotoAlbum *__cdecl Create(); // 0x709c6a: the COM factory

    cTSWinProcCreatePhotoAlbum();                    // 0x7091f5
    ~cTSWinProcCreatePhotoAlbum() noexcept override; // 0x7092ff (slot 5, the deleting destructor 0x709436)
    cTSWinProcCreatePhotoAlbum(const cTSWinProcCreatePhotoAlbum &) = delete;
    cTSWinProcCreatePhotoAlbum &operator=(const cTSWinProcCreatePhotoAlbum &) = delete;

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x709b82
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x70ac65: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x70b0d4: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x70b0b6

    // cIGZMessageTarget2 (+0x08)
    bool DoMessage(void *message) override; // slot 3, 0x709a23

    // cITSObjectDialog (+0x0c)
    void SetTarget(cTSObject *target) override;                           // slot 5, 0x70a576
    void Bind(cITSObjectHandle *object, const void *parameters) override; // slot 6, 0x70a584: what the painting goes on
    uint32_t GetState() override { return mState; }                       // slot 7, folded 0x1dff70
    bool Show() override;                                                 // slot 8, 0x70a5cd
    void Accept() override { mState = kClosed; }                          // slot 9, 0x709458
    void MarkClosed() override { mState = kClosed; }                      // slot 10, 0x709458
    cTSObject *GetTarget() override;                                      // slot 12, folded 0x229b60

    uint32_t mPickedSnapshot = 0;                     // +0x48: its index in the bin
    cRZAutoRefCount<cITSWinProcSnapshotBin> mBin;     // +0x4c
    cRZAutoRefCount<cITSWinProcAlbumShotsBin> mShots; // +0x50
    MessageIdSet mHeardMessages;                      // +0x54
    uint32_t mUnidentified5c = 0;                     // +0x5c. Unused: only the constructor (0x70926d) touches it
    cRZAutoRefCount<cIGZBuffer> mPainting;            // +0x60: the picture as it will be on the object
    // DEVIATION(init): 0x7091f5 leaves these three as the heap had them until SetTarget and Bind; ours start idle.
    uint32_t mState = kIdle;                          // +0x64
    cITSObject *mTarget = nullptr;                    // +0x68
    cITSObject *mObject = nullptr;                    // +0x6c
    uint32_t mBackground = 0;                         // +0x70: a colour
    uint32_t mPictureId = 0;                          // +0x74: 0 until the names are chosen
    cRZString mPictureName;                           // +0x78: of the texture and the material
    cRZString mMaterialName;                          // +0x98: the same with the lot's group
    cRZString mTemplateMaterial;                      // +0xb8: the object's own material that is copied
    cRZString mSubset;                                // +0xd8: the part of the object's model that shows the picture

private:
    bool OnButton(ifaces::cIGZWin *window, WindowMessage *message); // 0x70b038
    void Cancel();                  // throws the new album away
    void MakePainting();            // 0x709d61
    void MakeAlbum();               // 0x709d0a
    void AddToAlbum();              // 0x709460: a new shot of the picked snapshot, copied from its album
    void RemoveShot();              // 0x70a116: takes the selected shot out

    // What the window shows.
    void ShowSnapshots(bool readAgain); // 0x70aabc
    void RefillShots();                 // 0x70a768
    void UpdateButtons();               // 0x70a785: those of the bins, and the picture
    void UpdateMakeButtons();           // 0x70a9d8

    // The painting.
    void CreatePainting(); // 0x709f11: a buffer of the frame's size
    void SavePainting();   // 0x7098f9
    void ChooseNames();    // 0x709d9e: once
    bool SaveTexture();    // 0x70999e
    bool SaveMaterial();   // 0x709943
    bool ShowOnObject();   // 0x709851
};

static_assert(sizeof(cTSWinProcCreatePhotoAlbum) == cTSWinProcCreatePhotoAlbum::kSize, "size");
static_assert(offsetof(cTSWinProcCreatePhotoAlbum, mWindow) == 0x14, "layout");
static_assert(offsetof(cTSWinProcCreatePhotoAlbum, mIsShowing) == 0x20, "layout");
static_assert(offsetof(cTSWinProcCreatePhotoAlbum, mPicture) == 0x28, "layout");
static_assert(offsetof(cTSWinProcCreatePhotoAlbum, mPickedSnapshot) == 0x48, "layout");
static_assert(offsetof(cTSWinProcCreatePhotoAlbum, mHeardMessages) == 0x54, "layout");
static_assert(offsetof(cTSWinProcCreatePhotoAlbum, mPainting) == 0x60, "layout");
static_assert(offsetof(cTSWinProcCreatePhotoAlbum, mState) == 0x64, "layout");
static_assert(offsetof(cTSWinProcCreatePhotoAlbum, mPictureName) == 0x78, "layout");
static_assert(offsetof(cTSWinProcCreatePhotoAlbum, mSubset) == 0xd8, "layout");

// cTSWinProcViewPhotoAlbum (0x78 bytes): the album's shots, and the selected one large. The album's id is in the target's
// arguments 0 (low) and 1 (high).
class cTSWinProcViewPhotoAlbum : public PhotoAlbumDialog<cITSWinProcViewPhotoAlbum> {
public:
    static constexpr uint32_t kSize = 0x78;
    static constexpr uint32_t kOriginalVTable = 0xdf1da8;
    static constexpr uint32_t kOriginalMsgTarget2VTable = 0xdf1e10;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdf1e24;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf1e5c;

    static const void *OwnVTable();
    static const void *OwnMsgTarget2VTable();
    static const void *OwnObjectDialogVTable();
    static const void *OwnFaceVTable();
    static cITSWinProcViewPhotoAlbum *__cdecl Create(); // 0x70b3d3: the COM factory

    cTSWinProcViewPhotoAlbum();                    // 0x70b168
    ~cTSWinProcViewPhotoAlbum() noexcept override; // 0x70b219 (slot 5, the deleting destructor 0x70b2ed)
    cTSWinProcViewPhotoAlbum(const cTSWinProcViewPhotoAlbum &) = delete;
    cTSWinProcViewPhotoAlbum &operator=(const cTSWinProcViewPhotoAlbum &) = delete;

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x70b393
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x70b9ce: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x70bb34: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x70bb16

    // cIGZMessageTarget2 (+0x08)
    bool DoMessage(void *message) override; // slot 3, 0x70b30c

    // cITSObjectDialog (+0x0c)
    void SetTarget(cTSObject *target) override;                           // slot 5, folded 0x6cb580
    void Bind(cITSObjectHandle *object, const void *parameters) override; // slot 6, 0x70b5a0
    uint32_t GetState() override { return mState; }                       // slot 7, folded 0x230120
    bool Show() override;                                                 // slot 8, 0x70b5e9
    void Accept() override { mState = kClosed; }                          // slot 9, folded 0x6cb578
    void MarkClosed() override { mState = kClosed; }                      // slot 10, folded 0x6cb578
    cTSObject *GetTarget() override;                                      // slot 12, folded 0x22fca0

    uint32_t mUnidentified48 = 0; // +0x48. Unused: only the constructor (0x70b1d2) touches it
    MessageIdSet mHeardMessages;  // +0x4c
    uint32_t mUnidentified54 = 0; // +0x54. Unused, likewise (0x70b1da)
    cRZAutoRefCount<cITSWinProcAlbumShotsBin> mShots; // +0x58
    // +0x5c and +0x60 are unused: 0x70b168 and 0x70b219 make and free them, and no other function of the class touches
    // them.
    cRZAutoRefCount<cIGZUnknown> mUnidentified5c;              // +0x5c
    std::vector<cRZAutoRefCount<cIGZUnknown>> mUnidentified60; // +0x60
    // DEVIATION(init): 0x70b168 leaves these three as the heap had them until SetTarget and Bind; ours start idle.
    uint32_t mState = kIdle;       // +0x6c
    cITSObject *mTarget = nullptr; // +0x70
    cITSObject *mObject = nullptr; // +0x74

private:
    bool OnButton(ifaces::cIGZWin *window, WindowMessage *message); // 0x70bae4
    void Cancel();
    void RefillShots();      // 0x70b772
    void ShowSelectedShot(); // 0x70b78f
};

static_assert(sizeof(cTSWinProcViewPhotoAlbum) == cTSWinProcViewPhotoAlbum::kSize, "size");
static_assert(offsetof(cTSWinProcViewPhotoAlbum, mHeardMessages) == 0x4c, "layout");
static_assert(offsetof(cTSWinProcViewPhotoAlbum, mShots) == 0x58, "layout");
static_assert(offsetof(cTSWinProcViewPhotoAlbum, mUnidentified60) == 0x60, "layout");
static_assert(offsetof(cTSWinProcViewPhotoAlbum, mState) == 0x6c, "layout");
static_assert(offsetof(cTSWinProcViewPhotoAlbum, mObject) == 0x74, "layout");

extern "C" const uint8_t cTSWinProcCreatePhotoAlbum_Constructor; // 0x7091f5
extern "C" const uint8_t cTSWinProcCreatePhotoAlbum_Destructor;  // 0x7092ff
extern "C" const OwnedVTable ts2_cTSWinProcCreatePhotoAlbum_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCreatePhotoAlbum_msgtarget2_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCreatePhotoAlbum_objectdialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCreatePhotoAlbum_face_vftable;
inline const void *cTSWinProcCreatePhotoAlbum::OwnVTable() { return &ts2_cTSWinProcCreatePhotoAlbum_vftable; }
inline const void *cTSWinProcCreatePhotoAlbum::OwnMsgTarget2VTable()
{
    return &ts2_cTSWinProcCreatePhotoAlbum_msgtarget2_vftable;
}
inline const void *cTSWinProcCreatePhotoAlbum::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcCreatePhotoAlbum_objectdialog_vftable;
}
inline const void *cTSWinProcCreatePhotoAlbum::OwnFaceVTable() { return &ts2_cTSWinProcCreatePhotoAlbum_face_vftable; }

extern "C" const uint8_t cTSWinProcViewPhotoAlbum_Constructor; // 0x70b168
extern "C" const uint8_t cTSWinProcViewPhotoAlbum_Destructor;  // 0x70b219
extern "C" const OwnedVTable ts2_cTSWinProcViewPhotoAlbum_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcViewPhotoAlbum_msgtarget2_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcViewPhotoAlbum_objectdialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcViewPhotoAlbum_face_vftable;
inline const void *cTSWinProcViewPhotoAlbum::OwnVTable() { return &ts2_cTSWinProcViewPhotoAlbum_vftable; }
inline const void *cTSWinProcViewPhotoAlbum::OwnMsgTarget2VTable()
{
    return &ts2_cTSWinProcViewPhotoAlbum_msgtarget2_vftable;
}
inline const void *cTSWinProcViewPhotoAlbum::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcViewPhotoAlbum_objectdialog_vftable;
}
inline const void *cTSWinProcViewPhotoAlbum::OwnFaceVTable() { return &ts2_cTSWinProcViewPhotoAlbum_face_vftable; }
