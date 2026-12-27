#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ui/cITSWinProcFillBar.h"
#include "ui/cTSUISkillsCtrl.h"
#include "ui/cTSWinListBox.h"
#include "ui/cTSWinProcBaseObjectDialog.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cITSNeighbor;
class cTSUIPropertyTable;

// The dialog's own face (+0xc, iid 0xf4fcbb4b, 4 slots).
class cITSWinProcFindRoommateDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xf4fcbb4b;
    static constexpr uint32_t kClassId = 0xf4fcbb38;

    virtual cITSObjectDialog *AsObjectDialog() = 0; // slot 3
};

// cTSWinProcFindRoommateDialog (0xb4 bytes; RVAs 1.18.0.187): the modal dialog where the player picks a roommate from the
// Sims a script offers, by name, job, personality and skills. The script puts their ids in the stack object's first array
// and gets the chosen one's in the target's first argument.
//   +0x00 cRZWinProc4 (game vtable 0xdf31f8, 27 slots)
//   +0x08 cITSObjectDialog (0xdf3268, 13 slots)
//   +0x0c cITSWinProcFindRoommateDialog (0xdf32a0, 4 slots)
//
// Much of it is as in cTSWinProcHireEmployeesDialog. Standalone shape: every instance comes from the COM factory 0x71ecbe,
// which is hooked.
class cTSWinProcFindRoommateDialog : public cRZWinProc4, public cITSObjectDialog, public cITSWinProcFindRoommateDialog {
public:
    static constexpr uint32_t kSize = 0xb4;
    static constexpr uint32_t kOriginalVTable = 0xdf31f8;
    static constexpr uint32_t kOriginalObjectVTable = 0xdf3268;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf32a0;

    static constexpr uint32_t kScriptId = 0xc11f0006;

    enum Control : uint32_t {
        kNameText = 0x1000,
        kJobText = 0x1002, // with a place for the job
        kRefreshButton = 0x3001,
        kSimList = 0x7000,
        kPortraitFrame = 0x9000,
        kAcceptButton = 0xaaaa,
        kCancelButton = 0xbbbb,
        kPropertyHost = 0xcccc,
        kOutgoingMeter = 0x4bdeff00,
        kNiceMeter = 0x4bdeff01,
        kPlayfulMeter = 0x4bdeff02,
        kNeatMeter = 0x4bdeff03,
        kActiveMeter = 0x4bdeff04,
        kSkillBars = 0x50983300,
    };

    static const void *OwnVTable();
    static const void *OwnObjectVTable();
    static const void *OwnFaceVTable();
    static cITSWinProcFindRoommateDialog *__cdecl Create(); // 0x71ecbe: a new dialog's own face, not counted

    cTSWinProcFindRoommateDialog();                    // 0x71e9e9
    ~cTSWinProcFindRoommateDialog() noexcept override; // 0x71eab6 (deleting: 0x71eb74)

    // cIGZUnknown (every face)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x71f49a
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x71fb15: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x71fc85: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x71fc19

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x71fbd9
    virtual bool UnidentifiedSlot26(ifaces::cIGZWin *, WindowMessage *) { return false; } // folded 0x1474b0; never called

    // cITSObjectDialog
    void UnidentifiedObjectDialog3(uint32_t) override {}
    void UnidentifiedObjectDialog4(uint32_t) override {}
    void SetTarget(cTSObject *target) override;                           // slot 5, 0x71f56c
    void Bind(cITSObjectHandle *object, const void *parameters) override; // slot 6, 0x71f580
    uint32_t GetState() override { return mState; }                       // slot 7 (folded 0x22fa70)
    bool Show() override;                                                 // slot 8, 0x71f5ee: runs the dialog modally
    void Accept() override;                                               // slot 9, 0x71eb96: cancels
    void MarkClosed() override { mState = kClosed; }                      // slot 10 (folded 0x6e90f5)
    cRZString &GetName() override;                                        // slot 11, 0x71ed04: an empty static
    cTSObject *GetTarget() override { return mTarget; }                   // slot 12 (folded 0x24bda0)

    // cITSWinProcFindRoommateDialog
    cITSObjectDialog *AsObjectDialog() override { return this; } // slot 3 (folded 0x1490a0)

    // ---- the window -------------------------------------------------------------------------------------------------
    bool LoadWindow();      // 0x71f33a: false when it has one already, or when there is none to have
    bool AttachSkillBars(); // folded 0x6ecca6
    // 0x71f1de: puts a bar for a personality trait in the child `hostId`. False when it could not.
    bool MakeMeter(ifaces::cIGZWin *window, uint32_t hostId, uint32_t meter);
    bool SetUpList();       // 0x71ed81
    void LoadCandidates();  // 0x71f737: from the stack object's array
    void ListCandidates();  // 0x71ebad

    bool Refresh();         // 0x71f42e: the job and the buttons
    bool AcceptRoommate();  // 0x71f441: hands the selected Sim to the target and closes with 1
    bool Cancel();          // 0x71f407: closes with 0

    // ---- the selected Sim -------------------------------------------------------------------------------------------
    void Select(int32_t neighborId);              // 0x71f4f6
    bool GetSelectedName(cIGZString *name) const; // 0x71ed5e
    void UpdateName();                            // 0x71f854
    void UpdateJob();                             // 0x71f779
    void UpdatePortrait();                        // 0x71f966
    void UpdatePersonality();                     // 0x71f8ab
    void UpdateSkills();                          // 0x71f94d
    void UpdateButtons();                         // 0x71f724: the player can always accept

    enum Meter : uint32_t { kPlayful = 0, kNice = 1, kActive = 2, kOutgoing = 3, kNeat = 4, kMeterCount = 5 };

    bool mShowing = false;                    // +0x10
    cRZAutoRefCount<ifaces::cIGZWin> mWindow; // +0x14
    cRZAutoRefCount<cITSWinListBox> mList;    // +0x18
    // The colours of a row's text, by its state (normal, selected, highlighted, disabled); and that of a marked row, of
    // which this dialog has none.
    uint32_t mTextColors[4] = {0xff000000, 0xff000000, 0xff000000, 0xff000000}; // +0x1c
    uint32_t mMarkedTextColor = 0xff000000;   // +0x2c
    cTSUISkillsCtrl mSkills;                  // +0x30
    cRZAutoRefCount<cITSWinProcStepFillBar> mMeters[kMeterCount]; // +0x5c
    cRZAutoRefCount<cIGZBuffer> mMarkedIcon;  // +0x70: only its width counts
    cRZString mJobFormat;                     // +0x74
    uint32_t mState = kIdle;                  // +0x94
    cTSObject *mTarget = nullptr;             // +0x98, not counted
    cTSObject *mStackObject = nullptr;        // +0x9c, not counted
    std::vector<int32_t> mCandidateIds;       // +0xa0
    cRZAutoRefCount<cITSNeighbor> mSelected;  // +0xac
    // +0xb0: unused: 0x71f580 puts the target's argument 0 here, and nothing reads it
    int32_t mUnidentifiedCount = -1;

private:
    void LoadTextColors(cTSUIPropertyTable &properties);
};
static_assert(sizeof(cTSWinProcFindRoommateDialog) == cTSWinProcFindRoommateDialog::kSize, "size");
static_assert(offsetof(cTSWinProcFindRoommateDialog, mWindow) == 0x14, "layout");
static_assert(offsetof(cTSWinProcFindRoommateDialog, mTextColors) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcFindRoommateDialog, mSkills) == 0x30, "layout");
static_assert(offsetof(cTSWinProcFindRoommateDialog, mMeters) == 0x5c, "layout");
static_assert(offsetof(cTSWinProcFindRoommateDialog, mJobFormat) == 0x74, "layout");
static_assert(offsetof(cTSWinProcFindRoommateDialog, mState) == 0x94, "layout");
static_assert(offsetof(cTSWinProcFindRoommateDialog, mCandidateIds) == 0xa0, "layout");
static_assert(offsetof(cTSWinProcFindRoommateDialog, mSelected) == 0xac, "layout");
static_assert(offsetof(cTSWinProcFindRoommateDialog, mUnidentifiedCount) == 0xb0, "layout");

extern "C" const uint8_t cTSWinProcFindRoommateDialog_Constructor; // 0x71e9e9
extern "C" const uint8_t cTSWinProcFindRoommateDialog_Destructor;  // 0x71eab6
extern "C" const OwnedVTable ts2_cTSWinProcFindRoommateDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcFindRoommateDialog_object_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcFindRoommateDialog_face_vftable;
inline const void *cTSWinProcFindRoommateDialog::OwnVTable() { return &ts2_cTSWinProcFindRoommateDialog_vftable; }
inline const void *cTSWinProcFindRoommateDialog::OwnObjectVTable()
{
    return &ts2_cTSWinProcFindRoommateDialog_object_vftable;
}
inline const void *cTSWinProcFindRoommateDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcFindRoommateDialog_face_vftable;
}
