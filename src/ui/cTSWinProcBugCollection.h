#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ui/cITSWinProcFillBar.h"
#include "ui/cTSWinProcBaseObjectDialog.h"

#include <cstddef>
#include <cstdint>

namespace ifaces {
class cIGZWin;
class cTSObject;
} // namespace ifaces

// cITSWinProcBugCollection (iid 0x94038f23): the +8 face, without slots of its own.
class cITSWinProcBugCollection : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x94038f23;
};

// cTSWinProcBugCollection (0x5c bytes; RVAs 1.18.0.187): the modal dialog that shows which of the thirty bugs a Sim has
// caught, on three pages, each bug as its picture or as an empty place, with a bar for how many there are. The script names
// the Sim, by their neighbour id, in the target object's argument 0.
//   +0x00 cRZWinProc4 (vtable 0xdf2994, 31 slots)
//   +0x08 cITSWinProcBugCollection (0xdf2a14, 3 slots)
//   +0x0c cITSObjectDialog (0xdf2a24, 13 slots)
//
// Standalone shape: every instance comes from the COM factory (Create), which is hooked. Bodies the linker folded with
// other classes' are overridden here (docs/subsystems/ui-game.md).
class cTSWinProcBugCollection : public cRZWinProc4, public cITSWinProcBugCollection, public cITSObjectDialog {
public:
    static constexpr uint32_t kSize = 0x5c;
    static constexpr uint32_t kOriginalVTable = 0xdf2994;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf2a14;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdf2a24;

    static constexpr uint32_t kScript = 0x0bb40019;
    static constexpr int32_t kBugCount = 30;
    static constexpr int32_t kPageCount = 3;

    // The dialog's children. Bug i (from 0) has two buttons on one of the pages: 2 * i + 1 is its empty place, 2 * i + 2
    // its picture.
    enum Control : uint32_t {
        kNameText = 0x1000,
        kPreviousButton = 0x1004,
        kNextButton = 0x1005,
        kCountText = 0x2000,
        kCountBar = 0x3000,
        kFirstPage = 0xa001,
        kAcceptButton = 0xaaaa,
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnObjectDialogVTable();
    static cITSWinProcBugCollection *__cdecl Create(); // 0x71544c: a new dialog's +8 face, not counted

    cTSWinProcBugCollection();                    // 0x715271
    ~cTSWinProcBugCollection() noexcept override; // 0x7152e5 (deleting: 0x7153ed)

    cTSWinProcBugCollection(const cTSWinProcBugCollection &) = delete;
    cTSWinProcBugCollection &operator=(const cTSWinProcBugCollection &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7155fb
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x715420
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x715994: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x71602c: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, folded 0x5d6cc9

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x715e7c
    // Answers false (folded 0x1474b0): the dialogs with sliders hear them in this slot, and this one has none.
    virtual bool UnidentifiedSlot26(ifaces::cIGZWin *, WindowMessage *) { return false; } // slot 26
    virtual bool AcceptDialog(); // slot 27, 0x7155d7
    virtual bool CancelDialog(); // slot 28, 0x7155b3
    virtual bool LoadDialog();   // slot 29, 0x7154e9
    virtual void ShowTexts();    // slot 30, 0x715731: whose collection it is, and how many of the bugs are in it

    // cITSObjectDialog
    void UnidentifiedObjectDialog3(uint32_t) override {}
    void UnidentifiedObjectDialog4(uint32_t) override {}
    void SetTarget(cTSObject *target) override; // slot 5, 0x715666
    // slot 6, 0x715674: takes the Sim from the target's argument 0, and clears that for the answer.
    void Bind(cITSObjectHandle *object, const void *parameters) override;
    uint32_t GetState() override { return mState; } // slot 7, folded
    bool Show() override;                           // slot 8, 0x71585e
    void Accept() override;                         // slot 9, 0x71540c: cancels the dialog and closes
    void MarkClosed() override;                     // slot 10, 0x71565e
    cRZString &GetName() override;                  // slot 11, 0x71548f: an empty string
    cTSObject *GetTarget() override;                // slot 12, folded

    bool IsFound(int32_t bug) const;

    cRZAutoRefCount<ifaces::cIGZWin> mWindow;             // +0x10
    cRZAutoRefCount<cIGZWinBtn> mAcceptBtn;               // +0x14
    cRZAutoRefCount<cIGZWinBtn> mPreviousBtn;             // +0x18
    cRZAutoRefCount<cIGZWinBtn> mNextBtn;                 // +0x1c
    cRZAutoRefCount<cIGZWinText> mNameText;               // +0x20
    cRZAutoRefCount<cIGZWinText> mCountText;              // +0x24
    // Never set: only the constructor (0x715271: null) and the destructor (0x7152e5) touch this counted reference.
    cRZAutoRefCount<cIGZUnknown> mUnidentified28;         // +0x28
    uint32_t mScriptInstance = kScript;                   // +0x2c
    bool mShowing = false;                                // +0x30
    cRZAutoRefCount<cITSWinProcFillBar> mCountBar;        // +0x34
    cRZAutoRefCount<ifaces::cIGZWin> mPages[kPageCount];  // +0x38
    // DEVIATION(init): 0x715271 leaves everything from here on unset.
    int32_t mFoundCount = 0;                              // +0x44
    int32_t mNeighborId = 0;                              // +0x48
    uint16_t mFoundBits[2] = {};                          // +0x4c: person data 0xe2 and 0xe3
    uint32_t mState = kIdle;                              // +0x50
    ifaces::cTSObject *mTarget = nullptr;                 // +0x54
    // Unused: nothing in the class writes or reads it, not even 0x715271 and 0x7152e5.
    uint32_t mUnidentified58 = 0;                         // +0x58

private:
    void LoadFoundBits();
    void ShowBug(int32_t bug, bool found);
    void CreateCountBar();
    void ShowPage(int32_t page);
    bool IsPageShown(int32_t page) const;
};

static_assert(sizeof(cTSWinProcBugCollection) == cTSWinProcBugCollection::kSize, "size");
static_assert(offsetof(cTSWinProcBugCollection, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcBugCollection, mCountText) == 0x24, "layout");
static_assert(offsetof(cTSWinProcBugCollection, mShowing) == 0x30, "layout");
static_assert(offsetof(cTSWinProcBugCollection, mPages) == 0x38, "layout");
static_assert(offsetof(cTSWinProcBugCollection, mFoundCount) == 0x44, "layout");
static_assert(offsetof(cTSWinProcBugCollection, mState) == 0x50, "layout");

extern "C" const uint8_t cTSWinProcBugCollection_Constructor; // 0x715271
extern "C" const uint8_t cTSWinProcBugCollection_Destructor;  // 0x7152e5

extern "C" const OwnedVTable ts2_cTSWinProcBugCollection_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcBugCollection_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcBugCollection_object_dialog_vftable;
inline const void *cTSWinProcBugCollection::OwnVTable() { return &ts2_cTSWinProcBugCollection_vftable; }
inline const void *cTSWinProcBugCollection::OwnFaceVTable() { return &ts2_cTSWinProcBugCollection_face_vftable; }
inline const void *cTSWinProcBugCollection::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcBugCollection_object_dialog_vftable;
}
