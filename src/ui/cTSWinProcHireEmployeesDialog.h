#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ui/cITSBusinessObject.h"
#include "ui/cTSUISkillsCtrl.h"
#include "ui/cTSWinListBox.h"
#include "ui/cTSWinProcBadgeGrid.h"
#include "ui/cTSWinProcBaseObjectDialog.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <set>
#include <vector>

class cIGZBuffer;
class cITSNeighbor;
class cTSUIPropertyTable;
namespace ifaces {
class cIGZWin;
class cTSObject;
} // namespace ifaces

// cITSWinProcHireEmployeesDialog (iid 0x1069f498, 4 slots).
class cITSWinProcHireEmployeesDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x1069f498;

    virtual cITSObjectDialog *AsObjectDialog() = 0; // slot 3
};

// cTSWinProcHireEmployeesDialog (0x110 bytes; RVAs 1.18.0.187): the modal dialog where the owner of a business picks new
// employees from the Sims a script offers. The script puts their ids in the stack object's first array and gets back there
// those who were hired.
//   +0x00 cRZWinProc4 (vtable 0xdef140, 27 slots)
//   +0x08 cITSObjectDialog (vtable 0xdef1b0, 13 slots)
//   +0x0c cITSWinProcHireEmployeesDialog (vtable 0xdef1e8, 4 slots)
//
// Standalone shape: every instance comes from the COM factory 0x6ec66a, which is hooked.
class cTSWinProcHireEmployeesDialog : public cRZWinProc4,
                                      public cITSObjectDialog,
                                      public cITSWinProcHireEmployeesDialog {
public:
    static constexpr uint32_t kSize = 0x110;
    static constexpr uint32_t kOriginalVTable = 0xdef140;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdef1b0;
    static constexpr uint32_t kOriginalFaceVTable = 0xdef1e8;

    static constexpr uint32_t kScriptInstance = 0xabba4000;
    static constexpr int32_t kNoLimit = -1;

    enum Control : uint32_t {
        kNameText = 0x1000,
        kWageText = 0x1001,
        kJobText = 0x1002,
        kBadgesHost = 0x2000,
        kHireButton = 0x3001,
        kDismissButton = 0x3002, // takes the place of the hire button
        kSimList = 0x7000,
        kPortraitFrame = 0x9000,
        kAcceptButton = 0xaaaa,
        kCancelButton = 0xbbbb,
        kPropertyHost = 0xcccc,
        kJobsLeftText = 0x30c646ee,
        kSkillBars = 0x50983300,
        kNoBadgesText = 0xb0a441da,
    };

    // By address, as the script gets them.
    struct NeighborOrder {
        bool operator()(const cRZAutoRefCount<cITSNeighbor> &a, const cRZAutoRefCount<cITSNeighbor> &b) const
        {
            return std::less<>{}(a.Get(), b.Get());
        }
    };

    static const void *OwnVTable();
    static const void *OwnObjectDialogVTable();
    static const void *OwnFaceVTable();
    static cITSWinProcHireEmployeesDialog *__cdecl Create(); // 0x6ec66a: a new dialog's +0xc face, not counted

    cTSWinProcHireEmployeesDialog();                    // 0x6ec2e1
    ~cTSWinProcHireEmployeesDialog() noexcept override; // 0x6ec40d (deleting: 0x6ec520)

    // cIGZUnknown (all three faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x6ed125
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6edbd6: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x6edd4a: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x6edcde

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x6edc95
    virtual bool UnidentifiedSlot26(ifaces::cIGZWin *, WindowMessage *) { return false; } // folded 0x1474b0; never called

    // cITSObjectDialog
    void UnidentifiedObjectDialog3(uint32_t) override {}
    void UnidentifiedObjectDialog4(uint32_t) override {}
    void SetTarget(cTSObject *target) override; // slot 5, 0x6ed209
    // slot 6, 0x6ed21d: the frame's stack object, and the lot number in the local the primitive's 16th byte names.
    void Bind(cITSObjectHandle *object, const void *parameters) override;
    uint32_t GetState() override { return mState; } // slot 7, folded 0x418b80
    bool Show() override;                           // slot 8, 0x6ed324
    void Accept() override;                         // slot 9, 0x6ec542: closes it as the cancel button does
    void MarkClosed() override { mState = kClosed; } // slot 10, 0x6ed181
    cRZString &GetName() override;                  // slot 11, 0x6ec6b0: an empty string
    cTSObject *GetTarget() override;                // slot 12, folded 0x142870

    // cITSWinProcHireEmployeesDialog
    cITSObjectDialog *AsObjectDialog() override { return this; } // folded 0x1490a0

    // ---- the window -------------------------------------------------------------------------------------------------
    bool LoadWindow();              // 0x6eccc4: false when it has one already, or when there is none to have
    bool CreateBadgeGrid();         // 0x6ec799
    bool AttachSkillBars();         // 0x6ecca6
    bool SetUpList();               // 0x6ec849
    void LoadCandidates();          // 0x6ed4de: from the stack object's array
    void ListCandidates();          // 0x6ec559
    void MarkSelectedRow();         // 0x6ed5a1: another colour and an icon for one who is hired

    bool Hire();                    // 0x6ece9d
    bool Dismiss();                 // 0x6ed0d2
    bool AcceptHired();             // 0x6ecee0: false when the player goes back to those who have a job already
    bool Cancel();                  // 0x6ece76
    int32_t CountHiredWithJob() const; // 0x6ec71c

    // ---- the selected Sim -------------------------------------------------------------------------------------------
    void Select(int32_t neighborId); // 0x6ed18c
    bool IsSelectedHired() const;    // 0x6ecd91
    bool GetSelectedName(cIGZString *name) const; // 0x6ec761
    int32_t GetSelectedWage() const; // 0x6ec784
    void UpdateName();               // 0x6ed82a
    void UpdateWage();               // 0x6ed881
    void UpdateJob();                // 0x6ed74b
    void UpdatePortrait();           // 0x6ed911
    void UpdateBadges();             // 0x6ed60f
    void UpdateSkills();             // 0x6ed8f8
    void UpdateButtons();            // 0x6ed45a
    void UpdateJobsLeft();           // 0x6ed520
    int32_t GetLotNumber() const;    // 0x6ec70a: the business's; 0 without one

    bool mShowing = false;                 // +0x10
    cRZAutoRefCount<ifaces::cIGZWin> mWindow; // +0x14
    cRZAutoRefCount<cITSWinListBox> mList; // +0x18
    // The colours of a row's text, by its state (normal, selected, highlighted, disabled); and the normal one of a Sim who
    // is hired.
    uint32_t mTextColors[4] = {0xff000000, 0xff000000, 0xff000000, 0xff000000}; // +0x1c
    uint32_t mHiredTextColor = 0xff000000; // +0x2c
    cTSUISkillsCtrl mSkills;               // +0x30
    cRZAutoRefCount<cITSWinProcBadgeGrid> mBadges; // +0x5c
    cRZAutoRefCount<cIGZBuffer> mHiredIcon; // +0x60
    // The texts the script gives, with a place for what is shown in them.
    cRZString mWageFormat;                 // +0x64
    cRZString mJobFormat;                  // +0x84
    cRZString mNoBadgesFormat;             // +0xa4
    cRZString mJobsLeftFormat;             // +0xc4
    uint32_t mState = kIdle;               // +0xe4
    ifaces::cTSObject *mTarget = nullptr;  // +0xe8
    ifaces::cTSObject *mStackObject = nullptr; // +0xec
    std::vector<int32_t> mCandidateIds;    // +0xf0
    cRZAutoRefCount<cITSNeighbor> mSelected; // +0xfc
    std::set<cRZAutoRefCount<cITSNeighbor>, NeighborOrder> mHired; // +0x100
    cRZAutoRefCount<cITSBusinessObject> mBusiness; // +0x108
    int32_t mJobCount = kNoLimit;          // +0x10c: how many can be hired

private:
    void LoadColors(cTSUIPropertyTable &properties);
    void OnHiredChanged();
};
static_assert(sizeof(cTSWinProcHireEmployeesDialog) == cTSWinProcHireEmployeesDialog::kSize, "size");
static_assert(offsetof(cTSWinProcHireEmployeesDialog, mWindow) == 0x14, "layout");
static_assert(offsetof(cTSWinProcHireEmployeesDialog, mSkills) == 0x30, "layout");
static_assert(offsetof(cTSWinProcHireEmployeesDialog, mWageFormat) == 0x64, "layout");
static_assert(offsetof(cTSWinProcHireEmployeesDialog, mState) == 0xe4, "layout");
static_assert(offsetof(cTSWinProcHireEmployeesDialog, mSelected) == 0xfc, "layout");
static_assert(offsetof(cTSWinProcHireEmployeesDialog, mJobCount) == 0x10c, "layout");

extern "C" const uint8_t cTSWinProcHireEmployeesDialog_Constructor; // 0x6ec2e1
extern "C" const uint8_t cTSWinProcHireEmployeesDialog_Destructor;  // 0x6ec40d
extern "C" const OwnedVTable ts2_cTSWinProcHireEmployeesDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcHireEmployeesDialog_objectdialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcHireEmployeesDialog_face_vftable;
inline const void *cTSWinProcHireEmployeesDialog::OwnVTable() { return &ts2_cTSWinProcHireEmployeesDialog_vftable; }
inline const void *cTSWinProcHireEmployeesDialog::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcHireEmployeesDialog_objectdialog_vftable;
}
inline const void *cTSWinProcHireEmployeesDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcHireEmployeesDialog_face_vftable;
}
