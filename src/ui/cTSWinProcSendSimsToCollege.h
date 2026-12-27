#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ui/VacationDialogParts.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSUIStudentInfo.h"
#include "ui/cTSWinListBox.h"

#include <cstddef>
#include <cstdint>
#include <map>

class cIGZBuffer;
class cIGZLegacyImage;
namespace ifaces {
class cIGZWin;
class cITSNeighbor;
} // namespace ifaces

// The dialog a university neighbourhood sends for its students with. RVAs are 1.18.0.187.

// cITSWinProcSendSimsToCollege (iid 0xcea64459, 4 slots): the dialog's face (+8).
class cITSWinProcSendSimsToCollege : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xcea64459;

    // slot 3, 0x7bede6: runs the dialog and moves the chosen Sims. Whether the player accepted.
    virtual bool ShowModal() = 0;
};

// cTSWinProcSendSimsToCollege (0xa4 bytes): the dialog.
//   +0x00 cRZWinProc4 (game vtable 0xe004e8, 26 slots)
//   +0x08 cITSWinProcSendSimsToCollege (0xe00554, 4 slots)
//   +0x0c cIGZMessageTarget (0xe00568, 4 slots)
//
// The player moves Sims from the list of the teenagers who may go to the list of those who will, and names the family they
// become. What they bring along (a scholarship for each and what each has won) is the family's money.
class cTSWinProcSendSimsToCollege : public cRZWinProc4, public cITSWinProcSendSimsToCollege, public cIGZMessageTarget {
public:
    static constexpr uint32_t kSize = 0xa4;
    static constexpr uint32_t kOriginalVTable = 0xe004e8;
    static constexpr uint32_t kOriginalFaceVTable = 0xe00554;
    static constexpr uint32_t kOriginalTargetVTable = 0xe00568;

    static constexpr uint32_t kScriptInstance = 0x49000018;
    static constexpr uint32_t kMaxStudents = 8;

    enum Control : uint32_t { // children of the window
        kTakeBackButton = 0x1000,
        kAddButton = 0x2000,
        kAvailableList = 0x5000,
        kChosenList = 0x6000,
        kPortraitFrame = 0x9000,
        kPrompt = 0xa000,
        kAcceptButton = 0xaaaa,
        kCancelButton = 0xbbbb,
        kStudentScholarship = 0xd001,
        kTotalScholarship = 0xe001,
        kFamilyNameField = 0x6c6ae0bd,
        kStudentName = 0x6ed2c712,
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnTargetVTable();

    cTSWinProcSendSimsToCollege();                    // 0x7bdd34
    ~cTSWinProcSendSimsToCollege() noexcept override; // 0x7bde22 (deleting destructor 0x7bdf59)
    cTSWinProcSendSimsToCollege(const cTSWinProcSendSimsToCollege &) = delete;
    cTSWinProcSendSimsToCollege &operator=(const cTSWinProcSendSimsToCollege &) = delete;

    // cIGZUnknown (all faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7bed89
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x7be838: the escape key
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x7bf5eb: takes the window
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x7bfe72: lets go of it
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x7bfd67
    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message);     // slot 25, 0x7bfbfb

    // cITSWinProcSendSimsToCollege (+8)
    bool ShowModal() override;

    // cIGZMessageTarget (+0xc)
    bool DoMessage(cGZMessage *message) override; // slot 3, 0x7be802: the family's name was edited

    bool Accept();                                      // 0x7bed1c
    bool Cancel();                                      // 0x7bed04
    bool CanSend(bool tellWhyNot);                      // 0x7be131
    bool SendStudents();                                // 0x7be9ce: makes them a family of their own
    void ListStudents();                                // 0x7be39a
    cITSUIStudentInfo *FindStudent(uint32_t id);        // 0x7be970: null for none
    bool SetUpListBox(uint32_t id, uint32_t iid, void **out); // 0x7be864
    bool AddToAvailable(uint32_t id);                   // 0x7bdf7b
    bool AddToChosen(uint32_t id);                      // 0x7be056
    void ShowStudent();                                 // 0x7bf0da: the selected one's name and portrait
    void ShowScholarships();                            // 0x7bf43f
    // 0x7be98f: the order of both lists. The rows' data is the dialog, their keys the students.
    static int8_t __cdecl CompareRows(uint32_t dialogA, uint32_t dialogB, uint32_t studentA, uint32_t studentB, bool ascending);

    cRZAutoRefCount<ifaces::cIGZWin> mWindow;                         // +0x10
    cTSUIPropertyTable mProperties;                                   // +0x14
    vacation_ui::ListColors mColors;                                  // +0x38
    // DEVIATION(init): 0x7bdd34 leaves this and the last two as the block had them. OnGenMessage5 and SendStudents set them
    // before anything reads them.
    uint32_t mRowHeight = 0;                                          // +0x4c
    cRZAutoRefCount<cIGZUnknown> mFont;                               // +0x50
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarContainer;             // +0x54
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarArrows;                // +0x58
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarThumb;                 // +0x5c
    cRZAutoRefCount<cIGZBuffer> mPlumbob;                             // +0x60: marks the Sims the player has played
    cRZAutoRefCount<cIGZWinBtn> mAddBtn;                              // +0x64
    cRZAutoRefCount<cIGZWinBtn> mTakeBackBtn;                         // +0x68
    cRZAutoRefCount<cITSWinListBox> mAvailableList;                   // +0x6c
    cRZAutoRefCount<cITSWinListBox> mChosenList;                      // +0x70
    std::map<uint32_t, cRZAutoRefCount<cITSUIStudentInfo>> mStudents; // +0x74: by person data id
    cRZString mFamilyName;                                            // +0x7c
    uint32_t mNewFamilyId = 0;                                        // +0x9c
    uint32_t mBaseScholarship = 0;                                    // +0xa0: what everybody gets

private:
    void LoadListStyle();
    void SetUpList(uint32_t id, cRZAutoRefCount<cITSWinListBox> &list);
    void FillAvailableList();
    void ShowPrompt();
    void SetUpNameField();
    bool AddStudent(cITSWinListBox *list, uint32_t id);
    void AddStudentInfo(ifaces::cITSNeighbor *neighbor, bool isTownie);
    int32_t GetScholarship(ifaces::cITSNeighbor *neighbor);
    bool MoveSelected(cITSWinListBox *from, cITSWinListBox *to);
    void FocusNameField();
    uint32_t GetSelectedStudent();
    void AnnounceNewFamily();
};
static_assert(sizeof(cTSWinProcSendSimsToCollege) == cTSWinProcSendSimsToCollege::kSize, "size");
static_assert(offsetof(cTSWinProcSendSimsToCollege, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcSendSimsToCollege, mProperties) == 0x14, "layout");
static_assert(offsetof(cTSWinProcSendSimsToCollege, mColors) == 0x38, "layout");
static_assert(offsetof(cTSWinProcSendSimsToCollege, mRowHeight) == 0x4c, "layout");
static_assert(offsetof(cTSWinProcSendSimsToCollege, mFont) == 0x50, "layout");
static_assert(offsetof(cTSWinProcSendSimsToCollege, mScrollbarContainer) == 0x54, "layout");
static_assert(offsetof(cTSWinProcSendSimsToCollege, mScrollbarArrows) == 0x58, "layout");
static_assert(offsetof(cTSWinProcSendSimsToCollege, mScrollbarThumb) == 0x5c, "layout");
static_assert(offsetof(cTSWinProcSendSimsToCollege, mPlumbob) == 0x60, "layout");
static_assert(offsetof(cTSWinProcSendSimsToCollege, mAddBtn) == 0x64, "layout");
static_assert(offsetof(cTSWinProcSendSimsToCollege, mTakeBackBtn) == 0x68, "layout");
static_assert(offsetof(cTSWinProcSendSimsToCollege, mAvailableList) == 0x6c, "layout");
static_assert(offsetof(cTSWinProcSendSimsToCollege, mChosenList) == 0x70, "layout");
static_assert(offsetof(cTSWinProcSendSimsToCollege, mStudents) == 0x74, "layout");
static_assert(offsetof(cTSWinProcSendSimsToCollege, mFamilyName) == 0x7c, "layout");
static_assert(offsetof(cTSWinProcSendSimsToCollege, mNewFamilyId) == 0x9c, "layout");
static_assert(offsetof(cTSWinProcSendSimsToCollege, mBaseScholarship) == 0xa0, "layout");

// The compiler's symbols under plain names, for the hooks and the tests.
extern "C" const uint8_t cTSWinProcSendSimsToCollege_Constructor; // 0x7bdd34
extern "C" const uint8_t cTSWinProcSendSimsToCollege_Destructor;  // 0x7bde22

extern "C" const OwnedVTable ts2_cTSWinProcSendSimsToCollege_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSendSimsToCollege_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSendSimsToCollege_target_vftable;
inline const void *cTSWinProcSendSimsToCollege::OwnVTable() { return &ts2_cTSWinProcSendSimsToCollege_vftable; }
inline const void *cTSWinProcSendSimsToCollege::OwnFaceVTable() { return &ts2_cTSWinProcSendSimsToCollege_face_vftable; }
inline const void *cTSWinProcSendSimsToCollege::OwnTargetVTable() { return &ts2_cTSWinProcSendSimsToCollege_target_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcDialogManagerDialogsA.cpp): each runs the member qualified; the calls inside
// stay virtual, as the original's.
struct cTSWinProcSendSimsToCollegeAdapters {
    using Self = cTSWinProcSendSimsToCollege;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall ShowModal(cITSWinProcSendSimsToCollege *face);
    static bool __fastcall DoMessage(cIGZMessageTarget *face, void *, cGZMessage *message);
};
